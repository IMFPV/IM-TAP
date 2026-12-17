/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Copyright (C) 2026 IMFPV - Ivan Molè
 * Based on the drone video tap of OpenG3 (https://github.com/LeZed97/OpenG3),
 * Copyright (C) 2026 OpenG3 contributors, AGPL-3.0-or-later.
 * Part of IM-TAP: https://github.com/IMFPV/IM-TAP (see LICENSE). */
/*
 * mod_drone_tap.c — IM-TAP tap del flusso RAW del drone (Annex-B H.264).
 * Port di OpenG3's studio tap per fw 01.00.1600 (il flusso è "gradual intra
 * refresh, no IDR"): cache SPS/PPS per slot e invio atomico su unix socket
 * SOCK_SEQPACKET. Un frame = un messaggio = {uint32_le len + data}.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

#define EXPORT __attribute__((visibility("default")))
#define LOG_PATH "/data/local/tmp/odji/drone-tap.log"
#define SOCK_NAME "imtap_drone"
#define MAX_FRAME (8u << 20)
#define MAX_SLOTS 4
#define PS_MAX 512

typedef long (*dump_fn)(void *, const void *, unsigned);

EXPORT long wl_codec_vdec_recv_dump(void *obj, const void *data, unsigned len);

static dump_fn real_dump;
static int resolved;
static int lfd = -1, cfd = -1;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned long frames = 0, dropped = 0;

/* parameter-set cache per decoder slot (H.264 SPS/PPS) */
static void *slot_obj[MAX_SLOTS];
static uint8_t ps_sps[MAX_SLOTS][PS_MAX], ps_pps[MAX_SLOTS][PS_MAX];
static unsigned ps_sps_len[MAX_SLOTS], ps_pps_len[MAX_SLOTS];
static uint32_t slot_seq[MAX_SLOTS];

static void logf_(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void logf_(const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof buf - 1) n = (int)sizeof buf - 1;
    int fd = open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (fd >= 0) { (void)!write(fd, buf, (size_t)n); close(fd); }
}

static dump_fn resolve(void) {
    dump_fn f = (dump_fn)dlsym(RTLD_NEXT, "wl_codec_vdec_recv_dump");
    if (!f || f == wl_codec_vdec_recv_dump) {
        void *h = dlopen("libwl_codec.so", RTLD_NOW | RTLD_NOLOAD);
        f = h ? (dump_fn)dlsym(h, "wl_codec_vdec_recv_dump") : NULL;
        if (f == wl_codec_vdec_recv_dump) f = NULL;
    }
    return f;
}

__attribute__((constructor)) static void tap_init(void) {
    unsetenv("LD_PRELOAD");
    lfd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (lfd < 0) { logf_("drone-tap: socket failed\n"); return; }
    struct sockaddr_un a;
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    a.sun_path[0] = '\0';
    strncpy(a.sun_path + 1, SOCK_NAME, sizeof a.sun_path - 2);
    if (bind(lfd, (struct sockaddr *)&a, sizeof a) != 0) { logf_("drone-tap: bind failed\n"); return; }
    if (listen(lfd, 1) != 0) { logf_("drone-tap: listen failed\n"); return; }
    logf_("drone-tap: socket \"%s\" listening\n", SOCK_NAME);
}

/* slot of a decoder instance (by order of appearance, like OpenG3) */
static int slot_of(void *obj) {
    for (int i = 0; i < MAX_SLOTS; i++)
        if (slot_obj[i] == obj) return i;
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (!slot_obj[i]) {
            slot_obj[i] = obj;
            ps_sps_len[i] = ps_pps_len[i] = 0;
            slot_seq[i] = 0;
            logf_("drone-tap: decoder %p -> slot %d\n", obj, i);
            return i;
        }
    }
    return 0; /* more than 4 instances: reuse slot 0 (should not happen) */
}

/* cache SPS/PPS (H.264 NAL types 7/8) with start codes */
static void scan_ps(int slot, const uint8_t *d, unsigned len) {
    for (unsigned i = 0; i + 4 < len; i++) {
        if (d[i] || d[i + 1] || d[i + 2] != 1) continue;
        unsigned s = i + 3;
        unsigned e = s + 1;
        while (e + 3 <= len && !(d[e] == 0 && d[e + 1] == 0 && (d[e + 2] == 1 || (d[e + 2] == 0 && e + 3 < len && d[e + 3] == 1))))
            e++;
        if (e + 3 > len) e = len;
        unsigned t = d[s] & 0x1f;
        unsigned n = e - s;
        static const uint8_t sc[4] = {0, 0, 0, 1};
        if (t == 7 && n + 4 <= PS_MAX) {
            memcpy(ps_sps[slot], sc, 4); memcpy(ps_sps[slot] + 4, d + s, n);
            ps_sps_len[slot] = n + 4;
        } else if (t == 8 && n + 4 <= PS_MAX) {
            memcpy(ps_pps[slot], sc, 4); memcpy(ps_pps[slot] + 4, d + s, n);
            ps_pps_len[slot] = n + 4;
        }
        i = e - 1;
    }
}

/* send the cached SPS/PPS of a slot to the reader */
static int send_ps(int slot) {
    int r = 0;
    if (ps_sps_len[slot]) {
        uint32_t l = ps_sps_len[slot];
        struct iovec iov[2] = { { &l, 4 }, { ps_sps[slot], l } };
        struct msghdr m; memset(&m, 0, sizeof m);
        m.msg_iov = iov; m.msg_iovlen = 2;
        if (sendmsg(cfd, &m, MSG_DONTWAIT | MSG_NOSIGNAL) < 0) r = -1;
    }
    if (ps_pps_len[slot]) {
        uint32_t l = ps_pps_len[slot];
        struct iovec iov[2] = { { &l, 4 }, { ps_pps[slot], l } };
        struct msghdr m; memset(&m, 0, sizeof m);
        m.msg_iov = iov; m.msg_iovlen = 2;
        if (sendmsg(cfd, &m, MSG_DONTWAIT | MSG_NOSIGNAL) < 0) r = -1;
    }
    return r;
}

/* one frame = one atomic message {uint32_le len + data}; drop on lag */
static void send_frame(const void *data, unsigned len) {
    uint32_t l = len;
    struct iovec iov[2] = { { &l, 4 }, { (void *)data, len } };
    struct msghdr m;
    memset(&m, 0, sizeof m);
    m.msg_iov = iov;
    m.msg_iovlen = 2;
    if (sendmsg(cfd, &m, MSG_DONTWAIT | MSG_NOSIGNAL) >= 0) {
        frames++;
        if (frames % 120 == 0) logf_("drone-tap: %lu frames\n", frames);
        return;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS || errno == EMSGSIZE) {
        dropped++;
        return;
    }
    /* reader gone */
    close(cfd);
    cfd = -1;
    dropped++;
}

static void tap(void *obj, const void *data, unsigned len) {
    pthread_mutex_lock(&lock);
    int slot = slot_of(obj);
    slot_seq[slot]++;
    scan_ps(slot, (const uint8_t *)data, len);

    if (cfd < 0) {
        int c = accept4(lfd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (c < 0) { pthread_mutex_unlock(&lock); return; }
        int sz = 8 << 20;
        if (setsockopt(c, SOL_SOCKET, SO_SNDBUFFORCE, &sz, sizeof sz) < 0)
            setsockopt(c, SOL_SOCKET, SO_SNDBUF, &sz, sizeof sz);
        cfd = c;
        logf_("drone-tap: reader connected\n");
        /* cached parameter sets first, so the reader can decode from now */
        for (int s = 0; s < MAX_SLOTS; s++)
            if (send_ps(s) < 0) { close(cfd); cfd = -1; pthread_mutex_unlock(&lock); return; }
    }

    send_frame(data, len);
    pthread_mutex_unlock(&lock);
}

EXPORT long wl_codec_vdec_recv_dump(void *obj, const void *data, unsigned len) {
    if (!__atomic_load_n(&resolved, __ATOMIC_ACQUIRE)) {
        dump_fn r = resolve();
        __atomic_store_n(&real_dump, r, __ATOMIC_RELEASE);
        __atomic_store_n(&resolved, 1, __ATOMIC_RELEASE);
        logf_("drone-tap: original wl_codec_vdec_recv_dump %s\n", r ? "found" : "NOT FOUND");
    }
    dump_fn f = __atomic_load_n(&real_dump, __ATOMIC_ACQUIRE);

    if (data && len > 0 && len <= MAX_FRAME)
        tap(obj, data, len);
    return f ? f(obj, data, len) : 0;
}
