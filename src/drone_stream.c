/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Copyright (C) 2026 IMFPV - Ivan Molè
 * Keyframe request idea from OpenG3 (https://github.com/LeZed97/OpenG3), AGPL-3.0-or-later.
 * Part of IM-TAP: https://github.com/IMFPV/IM-TAP (see LICENSE). */
/*
 * drone_stream.c — TCP streamer for the drone's raw Annex-B H.264 frames.
 *
 * Connects to the "imtap_drone" unix socket (written by mod_drone_tap.so as one
 * atomic message per frame: uint32_le len + Annex-B data), caches SPS/PPS, and
 * forwards the Annex-B data to clients on 127.0.0.1:<port> (default 5901).
 *
 * SPS/PPS are sent to every new client AND re-injected every second (so a late
 * joiner or a decoder that lost sync can recover immediately).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <time.h>
#include <signal.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "grey_idr.h"

#define DEFAULT_PORT 5901
#define SOCK_NAME "imtap_drone"

static unsigned char ps_sps[512], ps_pps[512];
static unsigned ps_sps_len, ps_pps_len;

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + ts.tv_nsec / 1000000u;
}

static int open_listener(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = htons((unsigned short)port);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0) { close(fd); return -1; }
    if (listen(fd, 4) != 0) { close(fd); return -1; }
    return fd;
}

static int connect_tap(void) {
    int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    struct sockaddr_un a;
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    a.sun_path[0] = '\0';
    strncpy(a.sun_path + 1, SOCK_NAME, sizeof a.sun_path - 2);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) { close(fd); return -1; }
    return fd;
}

/* Ask the drone/encoder for a full picture (IDR) by toggling the media
 * server's workmode via test_binder — the same "Start picture" the goggles do
 * when they lose packets (OpenG3's capture::resync). Run in a child so the
 * streamer never waits. */
static void request_keyframe(void) {
    pid_t p = fork();
    if (p != 0) return;
    execl("/system/bin/sh", "sh", "-c",
          "( printf 'm\\n0\\n'; sleep 1; printf 'm\\n1\\n'; sleep 2; printf 'x\\n' ) | test_binder >/dev/null 2>&1",
          (char *)NULL);
    _exit(0);
}

/* scan a frame for SPS/PPS; cache them with start codes */
static void cache_ps(const unsigned char *d, unsigned len) {
    for (unsigned i = 0; i + 4 < len; i++) {
        if (d[i] || d[i + 1] || d[i + 2] != 1) continue;
        unsigned s = i + 3;
        unsigned e = s + 1;
        while (e + 3 <= len && !(d[e] == 0 && d[e + 1] == 0 && (d[e + 2] == 1 || (d[e + 2] == 0 && e + 3 < len && d[e + 3] == 1))))
            e++;
        if (e + 3 > len) e = len;
        unsigned t = d[s] & 0x1f;
        unsigned n = e - s;
        if (t == 7 && n + 4 <= sizeof ps_sps) {
            static const unsigned char sc[4] = {0, 0, 0, 1};
            memcpy(ps_sps, sc, 4); memcpy(ps_sps + 4, d + s, n);
            ps_sps_len = n + 4;
        } else if (t == 8 && n + 4 <= sizeof ps_pps) {
            static const unsigned char sc[4] = {0, 0, 0, 1};
            memcpy(ps_pps, sc, 4); memcpy(ps_pps + 4, d + s, n);
            ps_pps_len = n + 4;
        }
        i = e - 1;
    }
}

/* true when the frame carries an IDR slice (NAL type 5) — the safe resync point */
static int is_idr(const unsigned char *d, unsigned len) {
    for (unsigned i = 0; i + 4 < len; i++) {
        if (d[i] || d[i + 1] || d[i + 2] != 1) continue;
        unsigned t = d[i + 3] & 0x1f;
        if (t == 5) return 1;
        if (t == 1 || t == 6 || t == 7 || t == 8) i += 3; /* skip this NAL quickly */
    }
    return 0;
}

int main(int argc, char **argv) {
    int port = argc >= 2 ? atoi(argv[1]) : DEFAULT_PORT;
    signal(SIGPIPE, SIG_IGN);

    int lfd = open_listener(port);
    if (lfd < 0) { perror("listen"); return 1; }
    fprintf(stderr, "drone_stream: listening 127.0.0.1:%d\n", port);

    int tap = -1;
    while (tap < 0) {
        tap = connect_tap();
        if (tap < 0) { fprintf(stderr, "drone_stream: tap socket not ready, retrying...\n"); usleep(500000); }
    }
    fprintf(stderr, "drone_stream: connected to %s, waiting for client\n", SOCK_NAME);

    /* a grey I_PCM IDR "start picture" (its own SPS/PPS) so a late joiner's
     * decoder starts immediately instead of holding back on a GDR stream */
    static unsigned char grey[4u << 20];
    size_t grey_len = grey_idr(1440, 1080, grey, sizeof grey);
    fprintf(stderr, "drone_stream: grey IDR %zu bytes\n", grey_len);

    uint64_t last_ps = 0;
    uint64_t last_ok = 0;   /* last time a client write actually made progress */

    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0) { perror("accept"); continue; }
        fprintf(stderr, "drone_stream: client connected\n");
        last_ok = now_ms();

        int one = 1;
        setsockopt(cfd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof one);
        /* enlarge the send buffer: the grey IDR (2.36 MB) must fit whole,
         * otherwise the client's decoder never gets a start picture */
        int sz = 8 << 20;
        setsockopt(cfd, SOL_SOCKET, SO_SNDBUF, &sz, sizeof sz);
        struct timeval tv = { 0, 200000 }; /* 200ms: drop on a slow (Wi-Fi) client */
        setsockopt(cfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);

        /* late joiner: grey IDR first (decoder start), then the real SPS/PPS.
         * Send in chunks; drop the frame if the client lags (EAGAIN), never
         * close it (a slow Wi-Fi client must not kill the stream). */
        uint32_t goff = 0;
        while (goff < grey_len) {
            ssize_t w = send(cfd, grey + goff, grey_len - goff, MSG_NOSIGNAL);
            if (w < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                goto client_gone;
            }
            if (w == 0) break;
            goff += (uint32_t)w;
        }
        if (ps_sps_len) {
            ssize_t w = send(cfd, ps_sps, ps_sps_len, MSG_NOSIGNAL);
            if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK) goto client_gone;
        }
        if (ps_pps_len) {
            ssize_t w = send(cfd, ps_pps, ps_pps_len, MSG_NOSIGNAL);
            if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK) goto client_gone;
        }
        last_ps = now_ms();

        /* ask for a real IDR so the next frames after the grey start picture
         * are a full picture (fixes the "blocks until an IDR arrives" issue) */
        request_keyframe();

        /* one frame = one atomic message: uint32_le len + Annex-B data */
        for (;;) {
            static unsigned char buf[8u << 20];
            ssize_t r = recv(tap, buf, sizeof buf, 0);
            if (r <= 0) { usleep(100000); continue; }
            if (r < 4) continue;

            uint32_t len;
            memcpy(&len, buf, 4);
            unsigned char *frame = buf + 4;
            if (len == 0 || len > sizeof buf - 4 || (ssize_t)len != r - 4) continue;
            cache_ps(frame, len);

            /* periodic parameter-set reinjection (every second) */
            if (now_ms() - last_ps >= 1000) {
                if (ps_sps_len) {
                    ssize_t w = send(cfd, ps_sps, ps_sps_len, MSG_NOSIGNAL);
                    if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK) goto client_gone;
                }
                if (ps_pps_len) {
                    ssize_t w = send(cfd, ps_pps, ps_pps_len, MSG_NOSIGNAL);
                    if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK) goto client_gone;
                }
                last_ps = now_ms();
            }

            /* forward the frame; on a stalled send drop ONLY this frame and
             * resume with the next one + fresh SPS/PPS (the GDR stream repairs
             * the picture by itself in under a second — never wait for an IDR) */
            uint32_t off = 0;
            while (off < len) {
                ssize_t w = send(cfd, frame + off, len - off, MSG_NOSIGNAL);
                if (w < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        last_ps = 0; /* force SPS/PPS reinjection with the next frame */
                        request_keyframe();
                        /* a client that stopped reading must not block us forever:
                         * after 3 s without any write progress, drop it and accept
                         * the next one (about-to-die phone/app, dead adb forward). */
                        if (now_ms() - last_ok > 3000) {
                            fprintf(stderr, "drone_stream: client stalled >3s, dropping\n");
                            goto client_gone;
                        }
                        break;
                    }
                    goto client_gone;
                }
                if (w == 0) break;
                off += (uint32_t)w;
                last_ok = now_ms();
            }
        }
client_gone:
        fprintf(stderr, "drone_stream: client gone\n");
        close(cfd);
    }
    return 0;
}
