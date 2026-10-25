#!/usr/bin/env python3
"""Remove a light studio background from a photo and save a transparent PNG.

Only background connected to the image border (plus any --seed points, for
enclosed gaps like between legs) is removed, so white clothing survives.
Then a light fringe left around fur/edges is trimmed.

    python tools/cutout_white_bg.py in.jpg out.png --seed 255,540
"""
import argparse
from collections import deque

from PIL import Image


def lum(c):
    return (c[0] + c[1] + c[2]) / 3


def sat(c):
    return max(c[:3]) - min(c[:3])


def is_bg_like(c, min_lum, max_sat):
    return lum(c) > min_lum and sat(c) < max_sat


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--tol", type=float, default=2.5, help="max brightness step while flooding")
    ap.add_argument("--seed", action="append", default=[], help="x,y inside an enclosed background gap")
    ap.add_argument("--fringe", type=int, default=2, help="passes of light-edge trimming")
    args = ap.parse_args()

    im = Image.open(args.src).convert("RGB")
    W, H = im.size
    px = im.load()
    bg = bytearray(W * H)
    q = deque()
    starts = [(x, y) for x in range(W) for y in (0, H - 1)] + [(x, y) for y in range(H) for x in (0, W - 1)]
    starts += [tuple(int(v) for v in s.split(",")) for s in args.seed]
    for x, y in starts:
        bg[y * W + x] = 1
        q.append((x, y))

    # Flood: light, grey pixels whose brightness changes only gently step to step,
    # so it follows the soft studio gradient and shadow but stops at real edges.
    while q:
        x, y = q.popleft()
        c = px[x, y]
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= nx < W and 0 <= ny < H and not bg[ny * W + nx]:
                n = px[nx, ny]
                if is_bg_like(n, 150, 25) and abs(lum(n) - lum(c)) < args.tol:
                    bg[ny * W + nx] = 1
                    q.append((nx, ny))

    # Trim the light halo: remove light, grey pixels touching the background.
    for _ in range(args.fringe):
        kill = []
        for y in range(H):
            for x in range(W):
                if bg[y * W + x] or not is_bg_like(px[x, y], 175, 30):
                    continue
                for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if 0 <= nx < W and 0 <= ny < H and bg[ny * W + nx]:
                        kill.append(y * W + x)
                        break
        for i in kill:
            bg[i] = 1

    out = im.convert("RGBA")
    a = out.load()
    for y in range(H):
        for x in range(W):
            if bg[y * W + x]:
                a[x, y] = (0, 0, 0, 0)
    out = out.crop(out.getbbox())   # trim empty margins
    out.save(args.out)
    print(f"Wrote {args.out} ({out.width}x{out.height})")


if __name__ == "__main__":
    main()
