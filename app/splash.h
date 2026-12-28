/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL: the first screen: an eclipse on the cross of its own light, and the name under it. A picture (splash_img.h, made
 * by tools/gen_splash.py, which tells how it is packed), unpacked once at the start, a line at a time. */
#pragma once
#include "splash_img.h"

static uint32_t spl_at;                          /* the next bit */
static uint32_t spl_bit(void)
{
    uint32_t b = SPLASH_IMG[spl_at >> 3] >> (7u - (spl_at & 7u)) & 1u;
    spl_at++;
    return b;
}
static int32_t spl_miss(int32_t *mean)           /* how far the guess was off */
{
    uint32_t h = 0, k = 0, n, u;
    while ((16 << k) < *mean && k < 7u)
        k++;
    while (h < 20u && spl_bit())
        h++;
    n = h < 20u ? k : 10u;
    u = h < 20u ? h : 0u;
    while (n--)
        u = u << 1 | spl_bit();
    *mean += (int32_t)u - (*mean >> 4);
    return u & 1u ? -(int32_t)((u + 1u) >> 1) : (int32_t)(u >> 1);
}
static void spl_line(int16_t *p, int32_t *mean, int32_t first)      /* p: the line above, and then this one */
{
    int32_t x, a = 0, b, c = 0, lo, hi, g;
    for (x = 0; x < 240; x++) {
        b = p[x];
        if (x == 0)
            a = c = first ? 0 : b;
        if (first)
            b = c = a;
        lo = a < b ? a : b;
        hi = a < b ? b : a;
        g = c >= hi ? lo : c <= lo ? hi : a + b - c;
        c = b;
        p[x] = (int16_t)(a = g + spl_miss(mean));
    }
}

void app_splash(void)
{
    static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    static const char SUB[] = "MELODIC TECHNO GROOVEBOX";
    static int16_t p[3][240];                    /* green, and how far red and blue are from it */
    int32_t mean[3] = {32, 32, 32}, x, y, at, w = -2, q, r, g, b;
    uint32_t i;
    char t[2] = {0, 0};
    spl_at = 0;
    for (i = 0; SUB[i]; i++) {
        t[0] = SUB[i];
        w += text_w(&FONT_XS, t) + 2;
    }
    for (y = 0; y < 240; y += 60) {
        cv_begin(240, 60, C_BLACK);
        for (at = 0; at < 60; at++) {
            for (i = 0; i < 3u; i++)
                spl_line(p[i], &mean[i], y + at == 0);
            for (x = 0; x < 240; x++) {          /* eight bits a colour to five or six, dithered */
                q = 2 * BAYER[at & 3][x & 3] + 1;                                /* 1..31 of 32 */
                g = p[0][x];
                r = ((g + p[1][x]) * 31 * 32 / 255 + q) >> 5;
                b = ((g + p[2][x]) * 31 * 32 / 255 + q) >> 5;
                g = (g * 63 * 32 / 255 + q) >> 5;
                cv_pset(x, at, (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b)));
            }
        }
        for (i = 0, x = (241 - w) / 2; SUB[i]; i++) {          /* spaced out, one letter at a time */
            t[0] = SUB[i];
            cv_text(x, 173 - y, &FONT_XS, t, RGB(168, 136, 138));
            x += text_w(&FONT_XS, t) + 2;
        }
        cv_blit(0, (uint32_t)y);
    }
}
