"""Renders the speedometer atlas (2026-12-19): assets/brand/VINCO_Speedo.png and menu/speedo_atlas.h.

The game overlay draws only rectangles, text and image tiles, so the round parts of the gauge are drawn here once,
anti-aliased by exact coverage (signed distances), and the menu draws tiles of this atlas:

- the dial: a dark glass disc with a thin rim, the track of the speed ring, ticks and the tracks of the two small
  gauges in the bottom gap (fuel on the left, repair on the right);
- 80 segments of the speed ring (mint to white to red), each with a soft glow; a segment overlaps the one before by a
  pixel and has a smooth front edge, so a full ring shows no seams and a part-filled one ends cleanly;
- 12 segments each for fuel and repair, in their normal and their low colour;
- three pills (cruise control, nitrous active / fitted);
- the rounded glass panel of the weather widget (drawn at about 260 x 106 on a 1080p screen).

Everything at twice its 1080p size (S = 2), so the tiles are drawn smaller, never larger, up to 4K.

Pure Python (zlib + struct), no image library. Run: python -I tools/gen_speedo_atlas.py
(Python 3.15's JIT crashed once on it: set PYTHON_JIT=0 if it does.)
"""
from __future__ import annotations

import math
import pathlib
import struct
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_PNG = ROOT / "assets" / "brand" / "VINCO_Speedo.png"
OUT_H = ROOT / "menu" / "speedo_atlas.h"

S = 2                # twice the size it has on a 1080p screen: sharp on 1440p and 4K too
W, H = 1024 * S, 512 * S
DIAL = 384 * S       # dial tile, its centre in its middle
C = DIAL / 2
RC = 170.0 * S       # centre line of the rings
MAIN_HALF = 7.0 * S  # half thickness of the speed ring
SUB_HALF = 3.6 * S   # half thickness of the small rings
GLOW = 5.0 * S
MAIN_FROM, MAIN_SWEEP = 210.0, 240.0          # degrees, clockwise from bottom left to bottom right
FUEL_FROM, FUEL_TO = 264.0, 216.0              # fills from the bottom up the left side
REPAIR_FROM, REPAIR_TO = 276.0, 324.0          # fills from the bottom up the right side
N_MAIN, N_SUB, CELL = 80, 12, 32 * S

px = [[0.0, 0.0, 0.0, 0.0] for _ in range(W * H)]  # straight-alpha RGBA, 0..1


def over(i: int, r: float, g: float, b: float, a: float) -> None:
    if a <= 0.0:
        return
    d = px[i]
    da = d[3]
    oa = a + da * (1.0 - a)
    if oa <= 0.0:
        return
    for k, s in enumerate((r, g, b)):
        d[k] = (s * a + d[k] * da * (1.0 - a)) / oa
    d[3] = oa


def cov(d: float) -> float:
    """Coverage of a pixel whose centre is d pixels inside an edge (negative: outside)."""
    return max(0.0, min(1.0, d + 0.5))


def ang(x: float, y: float) -> float:
    """Angle in degrees, 0 to the right, 90 up (screen y grows down)."""
    return math.degrees(math.atan2(-y, x)) % 360.0


def progress(a: float, a_from: float, a_to: float) -> float:
    """Degrees travelled from a_from towards a_to (either direction) to reach angle a; negative just before the start."""
    sweep = abs(a_to - a_from)
    d = ((a_from - a) if a_to < a_from else (a - a_from)) % 360.0
    return d - 360.0 if d > sweep + (360.0 - sweep) / 2 else d


def arc_dist(x: float, y: float, a0: float, a1: float, rc: float) -> float:
    """Distance from (x, y) (dial centre at 0, 0) to an arc of radius rc from a0 to a1 (either direction), round ends."""
    p = progress(ang(x, y), a0, a1)
    if 0.0 <= p <= abs(a1 - a0):
        return abs(math.hypot(x, y) - rc)
    return min(math.hypot(x - rc * math.cos(math.radians(e)), y + rc * math.sin(math.radians(e))) for e in (a0, a1))


def seg_dist(x, y, x0, y0, x1, y1):
    dx, dy = x1 - x0, y1 - y0
    t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
    return math.hypot(x - (x0 + t * dx), y - (y0 + t * dy))


def mix(c0, c1, t):
    return tuple(a + (b - a) * t for a, b in zip(c0, c1))


MINT, WHITE, RED = (124 / 255, 240 / 255, 180 / 255), (240 / 255, 245 / 255, 250 / 255), (1.0, 90 / 255, 90 / 255)
AMBER, BLUE = (245 / 255, 200 / 255, 120 / 255), (90 / 255, 170 / 255, 1.0)


def main_colour(p: float):
    if p < 0.55:
        return MINT
    if p < 0.8:
        return mix(MINT, WHITE, (p - 0.55) / 0.25)
    if p < 0.88:
        return WHITE
    return mix(WHITE, RED, min(1.0, (p - 0.88) / 0.06))


# ---- the dial
def dial() -> None:
    ticks = []
    for k in range(33):  # 8 major steps, 4 minor steps each
        p = k / 32
        a = math.radians(MAIN_FROM - MAIN_SWEEP * p)
        major = k % 4 == 0
        r0, r1 = ((145.0 * S, 157.0 * S) if major else (151.0 * S, 157.0 * S))
        ticks.append((r0 * math.cos(a), -r0 * math.sin(a), r1 * math.cos(a), -r1 * math.sin(a),
                      (1.15 if major else 0.7) * S, 0.55 if major else 0.26))
    for yy in range(DIAL):
        for xx in range(DIAL):
            x, y = xx + 0.5 - C, yy + 0.5 - C
            r = math.hypot(x, y)
            i = yy * W + xx
            disc = cov(189.0 * S - r)
            if disc <= 0.0:
                continue
            t = min(1.0, r / (189.0 * S))
            base = mix((22 / 255, 28 / 255, 38 / 255), (8 / 255, 11 / 255, 16 / 255), t * t)
            over(i, *base, 0.74 * disc)
            over(i, 1.0, 1.0, 1.0, 0.20 * cov(1.0 * S - abs(r - 186.5 * S)))            # rim
            over(i, 1.0, 1.0, 1.0, 0.06 * cov(0.8 * S - abs(r - 118.0 * S)))            # inner line
            over(i, 1.0, 1.0, 1.0, 0.09 * cov(MAIN_HALF - arc_dist(x, y, MAIN_FROM, MAIN_FROM - MAIN_SWEEP, RC)))
            for a0, a1 in ((FUEL_FROM, FUEL_TO), (REPAIR_FROM, REPAIR_TO)):
                over(i, 1.0, 1.0, 1.0, 0.09 * cov(SUB_HALF - arc_dist(x, y, a0, a1, RC)))
            for x0, y0, x1, y1, half, alpha in ticks:
                d = seg_dist(x, y, x0, y0, x1, y1)
                if d < half + 1.0:
                    over(i, 1.0, 1.0, 1.0, alpha * cov(half - d))


# ---- segments
cells = []  # (kind, index, cell x, cell y, offset x, offset y)


def segment(kind: str, index: int, a_from: float, a_to: float, n: int, half: float, colour, first: bool, last: bool):
    """Segment `index` of n on the arc from a_from to a_to (degrees, either direction), drawn into the next free cell."""
    slot = len(cells)
    cx0 = DIAL + (slot % 20) * CELL
    cy0 = (slot // 20) * CELL
    step = (a_to - a_from) / n
    s0, s1 = a_from + step * index, a_from + step * (index + 1)
    mid = math.radians((s0 + s1) / 2)
    mx, my = RC * math.cos(mid), -RC * math.sin(mid)  # segment centre, dial coordinates (centre 0, 0)
    ox, oy = round(mx) - CELL // 2, round(my) - CELL // 2
    sweep = abs(a_to - a_from)
    for yy in range(CELL):
        for xx in range(CELL):
            x, y = ox + xx + 0.5, oy + yy + 0.5
            r = math.hypot(x, y)
            a = ang(x, y)
            # progress along this arc, in pixels along the centre line, from the arc's start
            along = math.radians(progress(a, a_from, a_to)) * RC
            p0 = math.radians(abs(s0 - a_from)) * RC
            p1 = math.radians(abs(s1 - a_from)) * RC
            back = (along - p0 + 1.0 * S) if index > 0 else None    # hard back edge, a pixel over the previous segment
            front = p1 - along                                   # smooth front edge
            if first and index == 0:
                back_cov = 1.0
            else:
                back_cov = 1.0 if back is not None and back >= 0.0 else 0.0
            if last and index == n - 1:
                front_cov = 1.0
            else:
                front_cov = cov(front / S)
            ang_cov = back_cov * front_cov
            if first and index == 0 and along < p0:  # round start
                ex, ey = RC * math.cos(math.radians(a_from)), -RC * math.sin(math.radians(a_from))
                core = cov(half - math.hypot(x - ex, y - ey))
                ang_cov = 1.0
            elif last and index == n - 1 and along > p1:  # round end
                ex, ey = RC * math.cos(math.radians(a_to)), -RC * math.sin(math.radians(a_to))
                core = cov(half - math.hypot(x - ex, y - ey))
                ang_cov = 1.0
            else:
                core = cov(half - abs(r - RC))
                if along < -2.0 * S or along > math.radians(sweep) * RC + 2.0 * S:
                    core = 0.0
            glow = 0.0
            dr = abs(r - RC) - half
            if dr > 0:
                glow = 0.30 * max(0.0, 1.0 - dr / GLOW) ** 2
            # The core overlaps the previous segment by a pixel (same colour, no seam); the glow meets it with
            # complementary soft edges instead, so no bright line shows where two glows would add up.
            if glow > core and index > 0 and not (first and index == 0):
                glow_cov = cov((along - p0) / S) * front_cov
                a_total = glow_cov * glow
            else:
                a_total = ang_cov * max(core, glow)
            if a_total > 0:
                over(cy0 * W + cx0 + yy * W + xx, *colour, a_total)
    cells.append((kind, index, cx0, cy0, ox, oy))


def pill(x0: int, y0: int, w: int, h: int, fill, fill_a: float, edge, edge_a: float) -> None:
    rad = h / 2
    for yy in range(h):
        for xx in range(w):
            x, y = xx + 0.5, yy + 0.5
            cx = min(max(x, rad), w - rad)
            d = rad - math.hypot(x - cx, y - rad)  # inside distance
            a = cov(d)
            if a <= 0:
                continue
            i = (y0 + yy) * W + x0 + xx
            over(i, *fill, fill_a * a)
            over(i, *edge, edge_a * cov(1.0 * S - abs(d - 0.8 * S)))


def panel(x0: int, y0: int, w: int, h: int, rad: float) -> None:
    for yy in range(h):
        for xx in range(w):
            x, y = xx + 0.5, yy + 0.5
            qx = max(abs(x - w / 2) - (w / 2 - rad), 0.0)
            qy = max(abs(y - h / 2) - (h / 2 - rad), 0.0)
            d = rad - math.hypot(qx, qy)  # inside distance of a rounded rectangle
            a = cov(d)
            if a <= 0:
                continue
            i = (y0 + yy) * W + x0 + xx
            base = mix((24 / 255, 30 / 255, 40 / 255), (10 / 255, 13 / 255, 18 / 255), y / h)
            over(i, *base, 0.58 * a)
            over(i, 1.0, 1.0, 1.0, 0.13 * cov(1.4 * S - abs(d - 1.2 * S)))


def write_png(path: pathlib.Path) -> None:
    raw = bytearray()
    for yy in range(H):
        raw.append(0)
        for xx in range(W):
            r, g, b, a = px[yy * W + xx]
            raw += bytes((round(r * 255), round(g * 255), round(b * 255), round(a * 255)))
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b"")
    path.write_bytes(png)


def main() -> None:
    dial()
    for i in range(N_MAIN):
        segment("main", i, MAIN_FROM, MAIN_FROM - MAIN_SWEEP, N_MAIN, MAIN_HALF, main_colour((i + 0.5) / N_MAIN), True, True)
    for colour in (AMBER, RED):
        for i in range(N_SUB):
            segment("fuel", i, FUEL_FROM, FUEL_TO, N_SUB, SUB_HALF, colour, True, True)
    for colour in (MINT, RED):
        for i in range(N_SUB):
            segment("repair", i, REPAIR_FROM, REPAIR_TO, N_SUB, SUB_HALF, colour, True, True)
    py = ((len(cells) + 19) // 20) * CELL + 8 * S
    CP = (DIAL, py, 240 * S, 40 * S)
    NA = (DIAL + 250 * S, py, 84 * S, 30 * S)
    NF = (DIAL + 340 * S, py, 84 * S, 30 * S)
    PN = (DIAL, py + 48 * S, 588 * S, 200 * S)
    pill(*CP, (14 / 255, 58 / 255, 38 / 255), 0.86, MINT, 0.7)
    pill(*NA, (24 / 255, 70 / 255, 140 / 255), 0.92, BLUE, 0.9)
    pill(*NF, (40 / 255, 46 / 255, 58 / 255), 0.65, (1.0, 1.0, 1.0), 0.25)
    assert PN[1] + PN[3] <= H and PN[0] + PN[2] <= W
    panel(*PN, 30.0 * S)
    OUT_PNG.parent.mkdir(parents=True, exist_ok=True)
    write_png(OUT_PNG)

    def table(kind):
        rows = [c for c in cells if c[0] == kind]
        return ",\n".join(f"    {{{cx}, {cy}, {ox}, {oy}}}" for _, _, cx, cy, ox, oy in rows)
    OUT_H.write_text(
        "// Generated by tools/gen_speedo_atlas.py - do not edit. Tiles of assets/brand/VINCO_Speedo.png (VINCO_Speedo.png\n"
        "// beside ViceHook.dll): the dial and the segments of the speedometer. A segment: atlas x, y (kCell x kCell) and its\n"
        "// top left relative to the dial centre, in dial pixels (the dial is 384 x 384).\n"
        "#pragma once\n\n"
        "namespace vhspeedo {\n"
        f"constexpr int kAtlasW = {W}, kAtlasH = {H}, kDial = {DIAL}, kCell = {CELL}, kMainSegments = {N_MAIN}, kSubSegments = {N_SUB};\n"
        f"constexpr float kRingRadius = {RC}f, kMainFrom = {MAIN_FROM}f, kMainSweep = {MAIN_SWEEP}f;\n"
        "struct Seg { int sx, sy, ox, oy; };\n"
        f"constexpr Seg kMain[{N_MAIN}] = {{\n{table('main')}}};\n"
        f"constexpr Seg kFuel[{2 * N_SUB}] = {{  // normal colour, then low\n{table('fuel')}}};\n"
        f"constexpr Seg kRepair[{2 * N_SUB}] = {{  // normal colour, then low\n{table('repair')}}};\n"
        f"constexpr int kPillY = {py};\n"
        "constexpr int kCruisePill[4] = {" + ", ".join(map(str, CP)) + "};\n"
        "constexpr int kNosActive[4] = {" + ", ".join(map(str, NA)) + "};\n"
        "constexpr int kNosFitted[4] = {" + ", ".join(map(str, NF)) + "};\n"
        "constexpr int kPanel[4] = {" + ", ".join(map(str, PN)) + "};  // the weather widget's glass panel\n"
        "}  // namespace vhspeedo\n",
        encoding="utf-8", newline="\n")
    print(f"{OUT_PNG.relative_to(ROOT)}: {W}x{H}, {len(cells)} segments; {OUT_H.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
