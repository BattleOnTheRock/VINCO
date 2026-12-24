"""Renders the README showcase of the in-game HUD (2026-12-19): docs/images/hud-speedometer.webp, 1600 x 900.

The speedometer, the navigation banner (2026-12-20) and the weather widget are composed from the same atlas the menu draws in game
(assets/brand/VINCO_Speedo.png, menu/speedo_atlas.h) with the same layout numbers as menu/game_state.inc and the same
font as VINCOHook's overlay (Segoe UI Semibold), on a plain dusk background; the values are a sample drive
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

    # ---- the weather widget, top right: the layout of game_state.inc drawWidget at 1.2 x a 1080p screen
    k = 1080 * 1.2                        # pixels per screen height
    kx = k * 16 / 9                       # pixels per screen width
    ww, wh = 0.135 * kx, 0.108 * k
    wx, wy = W - ww - 40, 40
    put(atlas, panel_p, wx, wy, ww, wh)
    inset = 0.0105 * kx
    text("\u2600", wx + inset, wy + 0.010 * k, 0.036 * k, 0xFFD54AFF, "la", ImageFont.truetype(SYMBOL, round(0.036 * k)))
    text("27 \u00b0C", wx + ww - inset, wy + 0.012 * k, 0.031 * k, 0xF2F5F8FF, "ra")
    text("Clear sky", wx + inset, wy + 0.0535 * k, 0.0155 * k, 0xF2F5F8FF, "la")
    text("\u2192 Partly cloudy  35 %", wx + inset, wy + 0.0705 * k, 0.0125 * k, 0xAEB6C2FF, "la")
    text("18:40  \u00b7  wind 12 kph", wx + inset, wy + 0.0850 * k, 0.0115 * k, 0x8C95A3FF, "la")

    # ---- the navigation banner, top centre: game_state.inc drawNav at the same 1.2 x 1080p scale
    hdr = (ROOT / "menu" / "speedo_atlas.h").read_text(encoding="utf-8")
    def quad4(name):
        return tuple(map(int, re.search(name + r"\[4\] = \{(\d+), (\d+), (\d+), (\d+)\}", hdr).groups()))
    def num(name):
        return int(re.search(name + r" = (\d+)", hdr).group(1))
    cap, badge, track, fillp = quad4("kCap"), quad4("kBadge"), quad4("kBarTrack"), quad4("kBarFill")
    capM, capR, badgeM, ICON, HEAD = num("kCapMargin"), num("kCapRadius"), num("kBadgeMargin"), num("kIcon"), num("kHead")
    icons = [tuple(map(int, m)) for m in re.findall(r"\{(\d+), (\d+)\}", hdr.split("kIconAt")[1].split(";")[0])]
    heads = [tuple(map(int, m)) for m in re.findall(r"\{(\d+), (\d+)\}", hdr.split("kHeadAt")[1].split(";")[0])]
    navW, navH = 0.235, 0.066
    Dn, Hn = navH * 1.16, navH
    nx, ny = (W / kx - navW) / 2, 40 / k
    ncy = ny + Dn / 2
    def nput(box, x, y, w, h, opacity=1.0):
        put(atlas, box, x * kx, y * k, w * kx, h * k, opacity)
    sc = Hn / (cap[3] - 2 * capM); m = capM * sc; end = (capM + capR) * sc * 9 / 16
    x0, x1 = nx + Dn * 0.12 * 9 / 16 - m * 9 / 16, nx + navW + m * 9 / 16
    top, hh, glass = ncy - Hn / 2 - m, Hn + 2 * m, 0.62
    nput((cap[0], cap[1], capM + capR, cap[3]), x0, top, end, hh, glass)
    nput((cap[0] + capM + capR, cap[1], cap[2] - 2 * (capM + capR), cap[3]), x0 + end, top, x1 - x0 - 2 * end, hh, glass)
    nput((cap[0] + cap[2] - capM - capR, cap[1], capM + capR, cap[3]), x1 - end, top, end, hh, glass)
    bs = Dn / (badge[3] - 2 * badgeM); outer = badge[3] * bs; bcx = nx + Dn / 2 * 9 / 16
    nput(badge, bcx - outer / 2 * 9 / 16, ncy - outer / 2, outer * 9 / 16, outer, 0.42)
    ih = Dn * 0.58
    nput(icons[2] + (ICON, ICON), bcx - ih * 9 / 32, ncy - ih / 2, ih * 9 / 16, ih)  # turn right
    div = bcx + (Dn / 2 + 0.012) * 9 / 16
    draw.rectangle((div * kx, (ncy - Hn * 0.27) * k, (div + 0.0011) * kx, (ncy + Hn * 0.27) * k), fill=(255, 255, 255, 64))
    tx, row1, row2, hs = div + 0.011, ncy - Hn * 0.43, ncy + Hn * 0.08, Hn * 0.30
    nput(heads[3] + (HEAD, HEAD), tx, row1 + Hn * 0.05, hs * 9 / 16, hs)
    text("180 m", (tx + hs * 9 / 16 + 0.005) * kx, row1 * k + 1.079 * Hn * 0.40 * k, Hn * 0.40 * k, 0xF4F7FAFF, "ls")
    text("Turn right  \u00b7  3.1 km left", tx * kx, row2 * k + 1.079 * Hn * 0.205 * k, Hn * 0.205 * k, 0xE6EBF1FF, "ls")
    rx = nx + navW - 0.016
    text("4 min", rx * kx, (row1 + Hn * 0.07) * k + 1.079 * Hn * 0.22 * k, Hn * 0.22 * k, 0xC9D1DBFF, "rs")
    bh, bx, byb = Hn * 0.085, rx - 0.052, row2 + Hn * 0.07
    nput(track, bx, byb, 0.052, bh, 0.22)
    nput(fillp, bx, byb, 0.052 * 0.6, bh)

    # ---- caption, left
    text("VINC\u00d8  \u00b7  in-game HUD", 90, 250, 26, 0x7CF0B4FF, "la")
    text("Speedometer &", 90, 292, 64, 0xF2F5F8FF, "la")
    text("cruise control", 90, 362, 64, 0xF2F5F8FF, "la")
    lines = ["Glass dial, speed ring up to the car's top speed",
             "Fuel and repair arcs, NOS badge while it burns",
             "Cruise control: NUM 9, NUM + / NUM \u2212, trip computer: NUM 3",
             "Navigation banner: next turn from the game's own route",
             "Weather widget in the same rounded glass",
             "Drag and resize them anywhere on the screen"]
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
