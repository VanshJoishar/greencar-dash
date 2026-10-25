#!/usr/bin/env python3
"""Pre-render the text easter-egg screens into src/ui/easter_egg_data.h.

Each screen is 800x480 RGB565, run-length encoded as (count, color) pairs, so a
mostly flat screen costs only a few KB of flash. Uses Arial Black from Windows
(any bold TTF works: pass --font). Run from the project folder:
    python tools/build_easter_eggs.py
"""
import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

W, H = 800, 480
ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "src" / "ui" / "easter_egg_data.h"
RUNNER_OUT = ROOT / "src" / "ui" / "runner_sprite_data.h"
SAVER_OUT = ROOT / "src" / "ui" / "screensaver_data.h"

RED = (215, 0, 0)
WHITE = (255, 255, 255)
BLACK = (0, 0, 0)


def fitted_font(path, text, max_w, start_size):
    size = start_size
    while size > 10:
        f = ImageFont.truetype(path, size)
        if f.getlength(text) <= max_w:
            return f
        size -= 2
    return ImageFont.truetype(path, size)


def danger_frame(font_path, bg, fg):
    """'DANGER TO MANIFOLD' warning screen, movie style."""
    im = Image.new("RGB", (W, H), bg)
    d = ImageDraw.Draw(im)
    big = fitted_font(font_path, "DANGER", W - 80, 190)
    small = fitted_font(font_path, "TO MANIFOLD", W - 80, 110)
    d.text((W // 2, 205), "DANGER", font=big, fill=fg, anchor="ms")
    d.text((W // 2, 345), "TO MANIFOLD", font=small, fill=fg, anchor="ms")
    d.rectangle([20, 20, W - 21, H - 21], outline=fg, width=8)   # warning border
    return im


def vtec_frame(font_path):
    """'VTEC JUST KICKED IN, YO' meme screen: red VTEC badge text on black."""
    im = Image.new("RGB", (W, H), BLACK)
    d = ImageDraw.Draw(im)
    big = fitted_font(font_path, "VTEC", W - 140, 230)
    small = fitted_font(font_path, "JUST KICKED IN, YO", W - 80, 72)
    d.text((W // 2, 245), "VTEC", font=big, fill=RED, anchor="ms")
    d.rectangle([110, 275, W - 111, 283], fill=RED)                  # badge underline
    d.text((W // 2, 385), "JUST KICKED IN, YO", font=small, fill=WHITE, anchor="ms")
    return im


# Same cone pixel art as src/ui/dino.cpp ('#' orange, 'w' white, 'b' dark base).
CONE_ART = ["    ##    ", "    ##    ", "   #ww#   ", "   #ww#   ", "   ####   ", "  ######  ",
            "  #wwww#  ", "  #wwww#  ", "  ######  ", " ######## ", " ######## ", "bbbbbbbbbb", "bbbbbbbbbb"]
CONE_COLORS = {"#": (255, 110, 0), "w": (255, 255, 255), "b": (60, 60, 60)}


def draw_cone(d, x, y, scale):
    for r, row in enumerate(CONE_ART):
        for c, ch in enumerate(row):
            if ch in CONE_COLORS:
                d.rectangle([x + c * scale, y + r * scale, x + (c + 1) * scale - 1, y + (r + 1) * scale - 1],
                            fill=CONE_COLORS[ch])


def scaled_sprite(path, height):
    """Baxter cutout resized to `height`, with hard (0/255) alpha for a crisp edge."""
    with Image.open(path) as src:
        im = src.convert("RGBA")
    im = im.resize((round(im.width * height / im.height), height), Image.LANCZOS)
    alpha = im.getchannel("A").point(lambda a: 255 if a >= 128 else 0)
    im.putalpha(alpha)
    return im


def dino_title_frame(font_path, baxter_path):
    """Title card for Bearcat Runner, with Baxter and a cone baked in. The firmware
    only draws the best score (y ~300) on top of this."""
    dash_bg, green, muted = (5, 7, 10), (52, 219, 155), (149, 161, 177)
    im = Image.new("RGB", (W, H), dash_bg)
    d = ImageDraw.Draw(im)
    title = fitted_font(font_path, "BEARCAT RUNNER", W - 120, 80)
    d.text((W // 2, 100), "BEARCAT RUNNER", font=title, fill=WHITE, anchor="ms")
    baxter = scaled_sprite(baxter_path, 170)
    im.paste(baxter, (W // 2 - 20 - baxter.width, 118), baxter)
    draw_cone(d, W // 2 + 40, 288 - 13 * 6, 6)
    d.text((W // 2, 375), "HOLD TO PLAY", font=fitted_font(font_path, "HOLD TO PLAY", W, 48), fill=green, anchor="ms")
    hint = "IN GAME:  TAP = JUMP   HOLD = EXIT"
    d.text((W // 2, 420), hint, font=fitted_font(font_path, hint, W - 160, 22), fill=muted, anchor="ms")
    return im


def rle565(im):
    px = im.load()
    out, run, cur = [], 0, None
    for y in range(H):
        for x in range(W):
            r, g, b = px[x, y]
            c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            if c == cur and run < 0xFFFF:
                run += 1
            else:
                if cur is not None:
                    out += [run, cur]
                cur, run = c, 1
    out += [run, cur]
    return out


def emit(name, words):
    lines = [f"const uint16_t {name}[] PROGMEM = {{"]
    for i in range(0, len(words), 16):
        lines.append("  " + ",".join(f"0x{v:04X}" for v in words[i:i + 16]) + ",")
    lines.append("};")
    lines.append(f"constexpr size_t {name}_LEN = sizeof({name}) / sizeof({name}[0]);")
    return lines


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", default="C:/Windows/Fonts/ariblk.ttf")
    ap.add_argument("--preview", type=Path, help="also save PNG previews into this folder")
    ap.add_argument("--baxter", type=Path, default=ROOT / "assets" / "baxter_cutout.png",
                    help="transparent PNG of the runner (see tools/cutout_white_bg.py)")
    ap.add_argument("--runner-height", type=int, default=80, help="in-game runner height in pixels")
    ap.add_argument("--logo", type=Path, default=ROOT / "assets" / "team_logo.png",
                    help="logo for the bouncing screensaver")
    ap.add_argument("--logo-width", type=int, default=130,
                    help="screensaver logo width (width x height must stay under ~14000 px)")
    args = ap.parse_args()

    # Screensaver logo: 5-bit brightness per pixel (0 = transparent), tinted in firmware
    # with a new colour on every wall hit, like the old DVD logo.
    with Image.open(args.logo) as src:
        logo = src.convert("RGBA")
    logo = logo.resize((args.logo_width, round(logo.height * args.logo_width / logo.width)), Image.LANCZOS)
    levels = []
    for y in range(logo.height):
        for x in range(logo.width):
            r, g, b, a = logo.getpixel((x, y))
            v = max(r, g, b) * a // 255            # brightest channel: coloured parts stay bright
            levels.append(0 if a < 128 or v < 24 else max(1, v * 31 // 255))
    saver = ["#pragma once",
             "// AUTO-GENERATED by tools/build_easter_eggs.py. Do not edit.",
             "#include <Arduino.h>",
             "namespace screensaver_asset {",
             f"constexpr int W = {logo.width};",
             f"constexpr int H = {logo.height};",
             "// brightness 0..31 per pixel, 0 = transparent",
             "const uint8_t DATA[] PROGMEM = {"]
    for i in range(0, len(levels), 32):
        saver.append("  " + ",".join(map(str, levels[i:i + 32])) + ",")
    saver += ["};", "}"]
    SAVER_OUT.write_text("\n".join(saver) + "\n", encoding="ascii")
    print(f"Wrote {SAVER_OUT.relative_to(ROOT)} ({logo.width}x{logo.height})")

    frames = {
        "DANGER_ON": danger_frame(args.font, RED, WHITE),
        "DANGER_OFF": danger_frame(args.font, BLACK, RED),
        "VTEC": vtec_frame(args.font),
        "DINO_TITLE": dino_title_frame(args.font, args.baxter),
    }
    body = ["#pragma once",
            "// AUTO-GENERATED by tools/build_easter_eggs.py. Do not edit.",
            "#include <Arduino.h>",
            "namespace easter_egg_asset {",
            f"constexpr int WIDTH = {W};",
            f"constexpr int HEIGHT = {H};"]
    for name, im in frames.items():
        words = rle565(im)
        body += emit(name, words)
        print(f"{name}: {len(words) * 2 // 1024} KB")
        if args.preview:
            args.preview.mkdir(parents=True, exist_ok=True)
            im.save(args.preview / f"{name.lower()}.png")

    # In-game runner sprite: raw RGB565, KEY colour = transparent.
    KEY = 0xF81F
    sprite = scaled_sprite(args.baxter, args.runner_height)
    words = []
    for r, g, b, a in (sprite.getpixel((x, y)) for y in range(sprite.height) for x in range(sprite.width)):
        c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        words.append(KEY if a == 0 else (c ^ 0x0020 if c == KEY else c))  # nudge real magenta
    # Separate header, included only by the game (src/ui/dino.cpp).
    runner = ["#pragma once",
              "// AUTO-GENERATED by tools/build_easter_eggs.py. Do not edit.",
              "#include <Arduino.h>",
              "namespace runner_asset {",
              f"constexpr uint16_t KEY = 0x{KEY:04X};   // transparent",
              f"constexpr int W = {sprite.width};",
              f"constexpr int H = {sprite.height};"]
    runner += emit("DATA", words)
    runner.append("}")
    RUNNER_OUT.write_text("\n".join(runner) + "\n", encoding="ascii")
    print(f"Wrote {RUNNER_OUT.relative_to(ROOT)} ({sprite.width}x{sprite.height})")

    body.append("}")
    OUT.write_text("\n".join(body) + "\n", encoding="ascii")
    print(f"Wrote {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
