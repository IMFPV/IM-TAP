/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Copyright (C) 2026 IMFPV - Ivan Molè
 * Part of IM-TAP: https://github.com/IMFPV/IM-TAP (see LICENSE). */
// dump_ffs: legge un file (che cresce/ruota) e lo manda sul FunctionFS /dev/usb-ffs/bulk6
// (interfaccia vendor 0xff/0x48/0x4f "HaloOS video" come mdc_tap).
// Uso: dump_ffs <pattern_glob>    (es. /blackbox/codec_debug_hub/vc8000d_*/dump_1/stream_*.bin)
// riapre da byte 0 l'ultimo file quando ne appare uno nuovo (mai chiude ep0).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdint.h>
#include <errno.h>
#include <glob.h>
#include <sys/stat.h>
#include <signal.h>
#include <sys/syscall.h>
#include <pthread.h>

#define FFS_DIR "/dev/usb-ffs/bulk6"

#ifndef FALLOC_FL_KEEP_SIZE
#define FALLOC_FL_KEEP_SIZE 0x01
#endif
#ifndef FALLOC_FL_PUNCH_HOLE
#define FALLOC_FL_PUNCH_HOLE 0x02
#endif

// libera i byte gia' letti (sparse hole): il file non riempie il disco
static int punch(int fd, off_t off, off_t len) {
    int r = syscall(SYS_fallocate, fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, off, len);
    if (r != 0) fprintf(stderr, "punch fallito (%s) off=%lld len=%lld\n", strerror(errno), (long long)off, (long long)len);
    return r;
}

// stato condiviso col thread del punch (cosi' lettura e invio USB non aspettano mai)
static volatile int g_fd = -1;
static volatile off_t g_read_off = 0;
static volatile off_t g_punched = 0;
// protegge punch + cambio file (mai tenuto durante lettura/invio normali)
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static void *punch_thread(void *arg) {
    (void)arg;
    for (;;) {
        usleep(100000);
        pthread_mutex_lock(&g_lock);
        int fd = g_fd;
        off_t ro = g_read_off;
        off_t pu = g_punched;
        if (fd >= 0 && ro - pu >= 8 * 1024 * 1024) {
            off_t start = pu > 1024 * 1024 ? pu : 1024 * 1024;
            off_t end = ro & ~(off_t)4095;
            if (end > start) {
                punch(fd, start, end - start);
                g_punched = end;
            }
        }
        pthread_mutex_unlock(&g_lock);
    }
    return NULL;
}

// trova il file che cresce: mtime piu' recente, a parita' il piu' grande (dimensione)
static int find_latest(const char *pattern, char *out, size_t outsz) {
    glob_t g;
    if (glob(pattern, 0, NULL, &g) != 0) return -1;
    const char *latest = NULL;
    long long latest_mtime = -1;
    long long latest_size = -1;
    for (size_t i = 0; i < g.gl_pathc; i++) {
        struct stat st;
        if (stat(g.gl_pathv[i], &st) != 0) continue;
        long long m = (long long)st.st_mtime;
        long long s = (long long)st.st_size;
        if (!latest || m > latest_mtime || (m == latest_mtime && s > latest_size)) {
            latest = g.gl_pathv[i];
            latest_mtime = m;
            latest_size = s;
        }
    }
    if (latest && outsz > 0) snprintf(out, outsz, "%s", latest);
    globfree(&g);
    return latest ? 0 : -1;
}

// invia la testa del file (VPS/SPS/PPS + primo IRAP) fino alla prima slice non-IRAP.
// H.265: NAL header 2 byte, tipo = (h[0] >> 1) & 0x3f; slice non-IRAP = tipo 0..9.
static long send_head(int fd, int ep) {
    unsigned char *buf = malloc(262144);
    if (!buf) return 0;
    ssize_t n = read(fd, buf, 262144);
    if (n <= 0) { free(buf); return 0; }
    long head_end = n;
    for (long i = 0; i + 4 < n; i++) {
        if (buf[i]==0 && buf[i+1]==0 && buf[i+2]==0 && buf[i+3]==1) {
            int type = (buf[i+4] >> 1) & 0x3f;
            if (type <= 9) { head_end = i; break; }   // prima slice non-IRAP
        }
    }
    long w = 0;
    while (w < head_end) {
        ssize_t k = write(ep, buf + w, head_end - w);
        if (k > 0) w += k; else break;
    }
    free(buf);
    return w;
}

// interfaccia (9) + endpoint bulk IN (7)
static const unsigned char descs[] = {
    0x09, 0x04, 0x00, 0x00, 0x01, 0xff, 0x48, 0x4f, 0x01,
    0x07, 0x05, 0x87, 0x02, 0x00, 0x02, 0x00,
};

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: %s <pattern_glob>\n", argv[0]); return 1; }
    const char *pattern = argv[1];
    signal(SIGPIPE, SIG_IGN);

    int ep0 = open(FFS_DIR "/ep0", O_RDWR);
    if (ep0 < 0) { perror("ep0"); return 1; }
    fprintf(stderr, "ep0 ok\n");

    unsigned char blob[128];
    uint32_t *h = (uint32_t*)blob;
    // head identico a mdc_tap: magic 3, length 78, flags 7 (FS+HS+SS), fs=2 hs=2 ss=3
    h[0] = 3;                       // FUNCTIONFS_DESCRIPTORS_MAGIC_V2
    h[1] = 78;                      // length del chunk intero
    h[2] = 7;                       // flags: FS | HS | SS
    h[3] = 2;                       // fs_count (interfaccia + endpoint)
    h[4] = 2;                       // hs_count
    h[5] = 3;                       // ss_count (interfaccia + endpoint + SS companion)
    int off = 24;
    memcpy(blob + off, descs, sizeof(descs)); off += sizeof(descs);       // fs
    memcpy(blob + off, descs, sizeof(descs)); off += sizeof(descs);       // hs
    memcpy(blob + off, descs, sizeof(descs)); off += sizeof(descs);       // ss (interface+endpoint)
    unsigned char sscomp[6] = {0x06, 0x30, 0x00, 0x00, 0x00, 0x00};
    memcpy(blob + off, sscomp, 6); off += 6;                             // ss endpoint companion
    if (write(ep0, blob, off) != (ssize_t)off) { perror("descs"); return 1; }
    fprintf(stderr, "descs ok\n");

    // strings: "HaloOS video" (indice 1, per iInterface=1)
    static const char *s = "HaloOS video";
    int slen = strlen(s);
    unsigned char sblob[64];
    uint32_t *sh = (uint32_t*)sblob;
    sh[0] = 2;                       // FUNCTIONFS_STRINGS_MAGIC
    sh[1] = 16 + 2 + slen + 1;       // head (16) + lang (2) + str + NUL
    sh[2] = 1;                       // str_count
    sh[3] = 1;                       // lang_count
    sblob[16] = 0x09; sblob[17] = 0x04;  // lang 0x0409 (LE16)
    memcpy(sblob + 18, s, slen + 1);
    if (write(ep0, sblob, sh[1]) != (ssize_t)sh[1]) { perror("strings"); return 1; }
    fprintf(stderr, "strings ok\n");

    // eventi da ep0: struct usb_functionfs_event = 12 byte, type all'offset 8; esci solo con ENABLE(2)
    unsigned char evbuf[128];
    int enabled = 0;
    for (int i = 0; i < 100 && !enabled; i++) {
        memset(evbuf, 0, sizeof(evbuf));
        ssize_t r = read(ep0, evbuf, sizeof(evbuf));
        if (r > 0) {
            for (int k = 0; k + 12 <= r; k += 12) {
                if (evbuf[k + 8] == 2) { enabled = 1; break; }   // ENABLE
            }
        } else {
            usleep(100000);
        }
    }
    if (!enabled) { fprintf(stderr, "event enable NON arrivato\n"); return 1; }
    fprintf(stderr, "event enable\n");

    // ep1 appare quando il gadget si bind; poll
    int ep = -1;
    for (int i = 0; i < 100; i++) {
        ep = open(FFS_DIR "/ep1", O_RDWR);
        if (ep >= 0) break;
        usleep(100000);
    }
    if (ep < 0) { perror("ep1"); return 1; }
    fprintf(stderr, "ep1 ok\n");

    char latest[512];
    int fd = -1;
    // aspetta un dump che CRESCE (non il vecchio del link precedente, che sarebbe tutto zeri)
    while (fd < 0) {
        if (find_latest(pattern, latest, sizeof(latest)) == 0) {
            struct stat st1, st2;
            if (stat(latest, &st1) == 0) {
                usleep(200000);  // 200 ms: se e' il dump attivo, la dimensione cresce
                if (stat(latest, &st2) == 0 && st2.st_size > st1.st_size) {
                    fd = open(latest, O_RDWR);
                    if (fd >= 0) fprintf(stderr, "file: %s\n", latest);
                }
            }
        }
        if (fd < 0) usleep(1000000);
    }

    char buf[16384];
    int eofc = 0;
    g_fd = fd;
    g_read_off = 0;
    g_punched = 0;
    pthread_t pt;
    pthread_create(&pt, NULL, punch_thread, NULL);
    for (;;) {
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n > 0) {
            eofc = 0;
            ssize_t w = 0;
            while (w < n) {
                ssize_t k = write(ep, buf + w, n - w);
                if (k > 0) { w += k; continue; }
                // write error: unbind/rebind -> riapri ep1
                close(ep);
                ep = -1;
                for (int j = 0; j < 100 && ep < 0; j++) {
                    ep = open(FFS_DIR "/ep1", O_RDWR);
                    if (ep < 0) usleep(100000);
                }
                if (ep < 0) { fprintf(stderr, "ep1 riopen fallito\n"); return 1; }
            }
            g_read_off += n;
        } else {
            // EOF: il file e' uno snapshot; quando ne appare uno nuovo, riaprilo da byte 0
            if (++eofc > 200) {
                eofc = 0;
                char nl[512];
                if (find_latest(pattern, nl, sizeof(nl)) == 0 && strcmp(nl, latest) != 0) {
                    pthread_mutex_lock(&g_lock);
                    close(fd);
                    strcpy(latest, nl);
                    fd = open(latest, O_RDWR);
                    if (fd >= 0) {
                        g_fd = fd;
                        g_read_off = 0;
                        g_punched = 0;
                        fprintf(stderr, "ruotato: %s\n", latest);
                    } else { perror("file riaperto"); }
                    pthread_mutex_unlock(&g_lock);
                }
            }
            if (eofc % 1000 == 0) fprintf(stderr, "loop vivo eofc=%d\n", eofc);
            usleep(1000);
        }
    }
    return 0;
}
