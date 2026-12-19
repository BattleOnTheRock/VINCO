"""Renders the README showcase of the in-game HUD (2026-12-19): docs/images/hud-speedometer.webp, 1600 x 900.

The speedometer and the weather widget are composed from the same atlas the menu draws in game
(assets/brand/VINCO_Speedo.png, menu/speedo_atlas.h) with the same layout numbers as menu/game_state.inc and the same
font as ViceHook's overlay (Segoe UI Semibold), on a plain dusk background; the values are a sample drive
(148 kph on a 240 scale, fuel 62 %, repair 86 %, nitrous burning, cruise control at 150 kph).

Usage: python -P -E tools/render_hud_showcase.py   (needs Pillow; with Python 3.15 set PYTHON_JIT=0 if it crashes)
"""
import math
import pathlib
import re

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "images" / "hud-speedometer.webp"  # not docs/gallery: render_gallery.py empties that folder
W, H = 1600, 900
FONT = "C:/Windows/Fonts/seguisb.ttf"
SYMBOL = "C:/Windows/Fonts/seguisym.ttf"


def rgba(c: int):
    return (c >> 24 & 255, c >> 16 & 255, c >> 8 & 255, c & 255)


def tables():
    hdr = (ROOT / "menu" / "speedo_atlas.h").read_text(encoding="utf-8")
    def seg(name):
        body = hdr.split(f"constexpr Seg {name}[")[1].split("};")[0]
        return [tuple(map(int, m)) for m in re.findall(r"\{(-?\d+), (-?\d+), (-?\d+), (-?\d+)\}", body)]
    def quad(name):
        return tuple(map(int, re.search(name + r"\[4\] = \{(\d+), (\d+), (\d+), (\d+)\}", hdr).groups()))
    dial, cell = (int(re.search(n + r" = (\d+)", hdr).group(1)) for n in ("kDial", "kCell"))
    return seg("kMain"), seg("kFuel"), seg("kRepair"), quad("kCruisePill"), quad("kNosActive"), quad("kPanel"), dial, cell


def background() -> Image.Image:
    img = Image.new("RGBA", (W, H))
    px = img.load()
    for y in range(H):
        t = y / H
        top, bottom = (18, 26, 44), (52, 36, 58)
        row = tuple(round(a + (b - a) * t) for a, b in zip(top, bottom))
        for x in range(W):
            px[x, y] = (*row, 255)
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(glow)
    for cx, cy, r, c in ((300, 760, 260, (255, 120, 90, 70)), (820, 640, 180, (90, 200, 255, 55)),
                         (1180, 300, 220, (255, 170, 80, 45)), (520, 220, 160, (124, 240, 180, 35))):
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=c)
    glow = glow.filter(ImageFilter.GaussianBlur(90))
    img.alpha_composite(glow)
    road = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(road).polygon([(0, H), (W, H), (W * 0.62, H * 0.58), (W * 0.48, H * 0.58)], fill=(8, 10, 16, 120))
    img.alpha_composite(road.filter(ImageFilter.GaussianBlur(6)))
    return img


def main() -> None:
    atlas = Image.open(ROOT / "assets" / "brand" / "VINCO_Speedo.png").convert("RGBA")
    main_s, fuel_s, rep_s, cruise_p, nos_p, panel_p, DIAL, CELL = tables()
    img = background()
    draw = ImageDraw.Draw(img)

    def font(px):
        return ImageFont.truetype(FONT, max(8, round(px)))

    def text(s, x, y, size_px, colour, anchor="ma", f=None):
        draw.text((x, y), s, font=f or font(size_px), fill=rgba(colour), anchor=anchor)

    def put(src, box, x, y, w, h, opacity=1.0):
        tile = atlas.crop((box[0], box[1], box[0] + box[2], box[1] + box[3])).resize((max(1, round(w)), max(1, round(h))), Image.LANCZOS)
        if opacity < 1.0:
            a = tile.getchannel("A").point(lambda v: round(v * opacity))
            tile.putalpha(a)
        img.alpha_composite(tile, (round(x), round(y)))

    # ---- the gauge, large, in the right half (game_state.inc layout scaled by s)
    D = 560
    s = D / DIAL
    vh = D / 0.215          # the "screen height" this dial size stands for: text sizes follow the game's fractions
    cx, cy = 1150, 560
    # The dial with its lit segments is laid out at the atlas' own size, every tile on whole pixels, then scaled down
    # once (as the game's GPU draws the tiles at exact float positions).
    speed, scale, fuel, repair = 148.0, 240.0, 0.62, 0.86
    layer = atlas.crop((0, 0, DIAL, DIAL))
    def tile(seg, opacity):
        part = atlas.crop((seg[0], seg[1], seg[0] + CELL, seg[1] + CELL))
        if opacity < 1.0:
            part.putalpha(part.getchannel("A").point(lambda v: round(v * opacity)))
        layer.alpha_composite(part, (DIAL // 2 + seg[2], DIAL // 2 + seg[3]))
    lit = speed / scale * len(main_s)
    for i, seg in enumerate(main_s):
        if i >= lit:
            break
        tile(seg, min(1.0, lit - i))
    for arr, f in ((fuel_s, fuel), (rep_s, repair)):
        n = f * 12
        for i in range(12):
            if i >= n:
                break
            tile(arr[i], min(1.0, n - i))
    img.alpha_composite(layer.resize((D, D), Image.LANCZOS), (cx - D // 2, cy - D // 2))
    for i in range(9):
        f = i / 8
        a = math.radians(210 - 240 * f)
        text(f"{scale * f / 10:.0f}", cx + math.cos(a) * 0.328 * D, cy - math.sin(a) * 0.328 * D - 0.0062 * vh, 0.0105 * vh,
             0xF2F5F8FF if f * scale <= speed else 0x8C95A3FF)
    text(f"{speed:.0f}", cx, cy - 0.034 * vh, 0.046 * vh, 0xF2F5F8FF)
    text("kph  \u00b7  x10", cx, cy + 0.014 * vh, 0.0110 * vh, 0xAEB6C2FF)
    bw, bh, by = nos_p[2] * s, nos_p[3] * s, cy - 0.064 * vh
    put(atlas, nos_p, cx - bw / 2, by, bw, bh)
    text("NOS", cx, by + bh / 2 - 0.0058 * vh, 0.0095 * vh, 0xFFFFFFFF)
    text(f"FUEL {fuel * 100:.0f}%", cx - D * 0.17, cy + D * 0.285, 0.0090 * vh, 0xAEB6C2FF)
    text(f"CAR {repair * 100:.0f}%", cx + D * 0.17, cy + D * 0.285, 0.0090 * vh, 0xAEB6C2FF)
    ph = 0.0165 * vh                      # inside the dial, under the speed (game_state.inc drawCruise)
    pw = ph * cruise_p[2] / cruise_p[3]
    py = cy + 0.031 * vh
    put(atlas, cruise_p, cx - pw / 2, py, pw, ph)
    text("CRUISE  150 kph", cx, py + ph / 2 - 0.0095 * 0.58 * vh, 0.0095 * vh, 0x7CF0B4FF)

    # ---- the weather widget, top right, at the same scale
    ww, wh = 0.135 * 16 / 9 * vh * 0.5, 0.098 * vh * 0.5   # half size: it is a small corner card in game
    wx, wy = W - ww - 40, 40
    put(atlas, panel_p, wx, wy, ww, wh)
    k = wh / 0.098
    draw.rectangle((wx + 0.004 * k / 0.5625 * 0.5625, wy + 0.020 * k, wx + 0.004 * k + 0.0022 * k, wy + wh - 0.020 * k), fill=rgba(0xFFD54AFF))
    text("\u2600", wx + 0.012 * k, wy + 0.008 * k, 0.040 * k, 0xFFD54AFF, "la", ImageFont.truetype(SYMBOL, round(0.040 * k)))
    text("27 \u00b0C", wx + ww - 0.010 * k, wy + 0.006 * k, 0.030 * k, 0xF2F5F8FF, "ra")
    text("Clear sky", wx + 0.012 * k, wy + 0.050 * k, 0.015 * k, 0xF2F5F8FF, "la")
    text("\u2192 Partly cloudy  35 %", wx + 0.012 * k, wy + 0.066 * k, 0.013 * k, 0xAEB6C2FF, "la")
    text("18:40  \u00b7  wind 12 kph", wx + 0.012 * k, wy + 0.081 * k, 0.012 * k, 0x8C95A3FF, "la")

    # ---- caption, left
    text("VINC\u00d8  \u00b7  in-game HUD", 90, 250, 26, 0x7CF0B4FF, "la")
    text("Speedometer &", 90, 292, 64, 0xF2F5F8FF, "la")
    text("cruise control", 90, 362, 64, 0xF2F5F8FF, "la")
    lines = ["Glass dial, speed ring up to the car's top speed",
             "Fuel and repair arcs, NOS badge while it burns",
             "Cruise control: NUM 9, NUM + / NUM \u2212",
             "kph or mph, three positions, the old line as an option",
             "Weather widget in the same rounded glass"]
    for i, line in enumerate(lines):
        y = 470 + i * 44
        draw.ellipse((92, y + 10, 102, y + 20), fill=rgba(0x7CF0B4FF))
        text(line, 118, y, 24, 0xD6DCE5FF, "la")
    text("Rendered from the menu's own art; values of a sample drive.", 90, 820, 17, 0x8C95A3FF, "la")

    OUT.parent.mkdir(parents=True, exist_ok=True)
    img.convert("RGB").save(OUT, "WEBP", quality=92, method=6)
    print(f"{OUT.relative_to(ROOT)}: {W}x{H}")


if __name__ == "__main__":
    main()
