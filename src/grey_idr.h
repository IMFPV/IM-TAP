/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Copyright (C) 2026 IMFPV - Ivan Molè
 * Same idea as grey_idr() in OpenG3 (https://github.com/LeZed97/OpenG3), AGPL-3.0-or-later.
 * Part of IM-TAP: https://github.com/IMFPV/IM-TAP (see LICENSE). */
/*
 * grey_idr.h — generate a grey I_PCM IDR (H.264) "start picture" so a player
 * can join a gradual-intra-refresh stream mid-flight. Reimplementation (MIT)
 * of the same idea in OpenG3's h264.rs grey_idr() (AGPL-3.0).
 */
#ifndef GREY_IDR_H
#define GREY_IDR_H

#include <stddef.h>

#define GREY_IDR_RBSP_MAX (3u << 20)

typedef struct {
    unsigned char *p;
    size_t cap, len;
    unsigned cur;
    int n;
} bw_t;

static void bw_u(bw_t *b, unsigned val, int bits) {
    for (int i = bits - 1; i >= 0; i--) {
        b->cur = (b->cur << 1) | ((val >> i) & 1u);
        b->n++;
        if (b->n == 8) {
            if (b->len < b->cap) b->p[b->len++] = (unsigned char)b->cur;
            b->cur = 0;
            b->n = 0;
        }
    }
}
static void bw_ue(bw_t *b, unsigned val) {
    unsigned x = val + 1;
    int len = 0;
    for (unsigned t = x; t; t >>= 1) len++;
    bw_u(b, 0, len - 1);
    bw_u(b, x, len);
}
static void bw_se(bw_t *b, int val) {
    bw_ue(b, val > 0 ? (unsigned)(2 * val - 1) : (unsigned)(-2 * val));
}
static void bw_align(bw_t *b) { while (b->n != 0) bw_u(b, 0, 1); }
static void bw_trailing(bw_t *b) { bw_u(b, 1, 1); bw_align(b); }

static void put_nal(unsigned char *out, size_t *olen, size_t cap,
                    unsigned char hdr, const unsigned char *rbsp, size_t n) {
    const unsigned char sc[4] = {0, 0, 0, 1};
    for (int i = 0; i < 4 && *olen < cap; i++) out[(*olen)++] = sc[i];
    if (*olen < cap) out[(*olen)++] = hdr;
    int zeros = 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char b = rbsp[i];
        if (zeros >= 2 && b <= 3) {
            if (*olen < cap) out[(*olen)++] = 3;
            zeros = 0;
        }
        if (*olen < cap) out[(*olen)++] = b;
        zeros = (b == 0) ? zeros + 1 : 0;
    }
}

/* Writes a grey I_PCM IDR (SPS + PPS + IDR) for w x h into out (>= ~2.4 MB for
 * 1440x1080). Returns the total bytes written, or 0 on invalid size. */
static size_t grey_idr(int w, int h, unsigned char *out, size_t cap) {
    if (w <= 0 || h <= 0 || (w & 1) || (h & 1)) return 0;
    int mb_w = (w + 15) / 16, mb_h = (h + 15) / 16;
    size_t olen = 0;
    static unsigned char small[256];

    bw_t s = { small, sizeof small, 0, 0, 0 };
    bw_u(&s, 66, 8); bw_u(&s, 0xc0, 8); bw_u(&s, 51, 8);
    bw_ue(&s, 0); bw_ue(&s, 0); bw_ue(&s, 2); bw_ue(&s, 1);
    bw_u(&s, 0, 1);
    bw_ue(&s, (unsigned)(mb_w - 1));
    bw_ue(&s, (unsigned)(mb_h - 1));
    bw_u(&s, 1, 1); bw_u(&s, 1, 1);
    int crop_r = (mb_w * 16 - w) / 2, crop_b = (mb_h * 16 - h) / 2;
    if (crop_r > 0 || crop_b > 0) {
        bw_u(&s, 1, 1);
        bw_ue(&s, 0); bw_ue(&s, (unsigned)crop_r); bw_ue(&s, 0); bw_ue(&s, (unsigned)crop_b);
    } else {
        bw_u(&s, 0, 1);
    }
    bw_u(&s, 0, 1);
    bw_trailing(&s);
    put_nal(out, &olen, cap, 0x67, small, s.len);

    bw_t p = { small, sizeof small, 0, 0, 0 };
    bw_ue(&p, 0); bw_ue(&p, 0); bw_u(&p, 0, 2);
    bw_ue(&p, 0); bw_ue(&p, 0); bw_ue(&p, 0);
    bw_u(&p, 0, 3);
    bw_se(&p, 0); bw_se(&p, 0); bw_se(&p, 0);
    bw_u(&p, 0b100, 3);
    bw_trailing(&p);
    put_nal(out, &olen, cap, 0x68, small, p.len);

    static unsigned char rbsp[GREY_IDR_RBSP_MAX];
    bw_t sl = { rbsp, sizeof rbsp, 0, 0, 0 };
    bw_ue(&sl, 0); bw_ue(&sl, 7); bw_ue(&sl, 0);
    bw_u(&sl, 0, 4); bw_ue(&sl, 0); bw_u(&sl, 0, 2);
    bw_se(&sl, 0); bw_ue(&sl, 1);
    for (int mb = 0; mb < mb_w * mb_h; mb++) {
        bw_ue(&sl, 25);
        bw_align(&sl);
        for (int j = 0; j < 384 && sl.len < sl.cap; j++) rbsp[sl.len++] = 0x80;
    }
    bw_trailing(&sl);
    put_nal(out, &olen, cap, 0x65, rbsp, sl.len);
    return olen;
}

#endif
