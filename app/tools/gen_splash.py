#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""UMBRAL: the first screen's picture, from splash_source.png to splash_img.h.

  python3 app/tools/gen_splash.py [--preview out.png]

The picture is cropped so the name fills the screen's width, its small line is taken out (at 240 pixels it would be four
pixels tall: app_splash writes it with the instrument's own font), and what is left is packed without loss: eight bits a
colour, G first, then R-G and B-G, each pixel guessed from its neighbours and the misses Rice coded."""
import argparse, os, sys
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
SIZE = 1090                                      # the crop's side, of 1254
X0, Y0 = 633 - SIZE // 2, 74
SUB = (850, 892)                                 # the small line's rows
N = 240


def picture():
    im = Image.open(os.path.join(HERE, "splash_source.png")).convert("RGB")
    px = im.load()
    a, b = SUB
    for x in range(im.width):                    # from the row over it to the row under it
        p = [sum(px[x, a - 1 - k][c] for k in range(6)) / 6 for c in range(3)]
        q = [sum(px[x, b + k][c] for k in range(6)) / 6 for c in range(3)]
        for y in range(a, b):
            t = (y - a + 0.5) / (b - a)
            px[x, y] = tuple(round(p[c] + t * (q[c] - p[c])) for c in range(3))
    return im.crop((X0, Y0, X0 + SIZE, Y0 + SIZE)).resize((N, N), Image.LANCZOS)


def guess(p, x, y):                              # the median of left, up and their plane (as in JPEG-LS)
    a = p[y][x - 1] if x else (p[y - 1][0] if y else 0)
    b = p[y - 1][x] if y else a
    c = p[y - 1][x - 1] if x and y else b
    return min(a, b) if c >= max(a, b) else max(a, b) if c <= min(a, b) else a + b - c


def pack(im):
    px = im.load()
    pl = [[[0] * N for _ in range(N)] for _ in range(3)]
    for y in range(N):
        for x in range(N):
            r, g, b = px[x, y]
            pl[0][y][x], pl[1][y][x], pl[2][y][x] = g, r - g, b - g
    bits, mean = [], [32, 32, 32]                # (a running mean of the misses, sixteenths: it sets the parameter)
    for y in range(N):
        for c in range(3):
            for x in range(N):
                e = pl[c][y][x] - guess(pl[c], x, y)
                u = 2 * e if e >= 0 else -2 * e - 1
                k = 0
                while (16 << k) < mean[c] and k < 7:
                    k += 1
                h = u >> k
                if h < 20:
                    bits += [1] * h + [0]
                    bits += [(u >> i) & 1 for i in range(k - 1, -1, -1)]
                else:
                    bits += [1] * 20 + [(u >> i) & 1 for i in range(9, -1, -1)]
                mean[c] += u - (mean[c] >> 4)
    bits += [0] * (-len(bits) % 8)
    return bytes(int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--preview")
    a = ap.parse_args()
    im = picture()
    if a.preview:
        im.save(a.preview)
    d = pack(im)
    with open(os.path.join(HERE, "..", "splash_img.h"), "w") as f:
        f.write("/* made by tools/gen_splash.py from splash_source.png: do not edit */\n#pragma once\n#include <stdint.h>\n")
        f.write("static const uint8_t SPLASH_IMG[%d] = {\n" % len(d))
        for i in range(0, len(d), 24):
            f.write("    " + ",".join(map(str, d[i:i + 24])) + ",\n")
        f.write("};\n")
    print(len(d), "bytes")


main()
