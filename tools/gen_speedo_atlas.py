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
W, H = 1024 * S, 1024 * S  # the lower half (2026-12-20): the navigation banner's art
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


N_HEADS, HEAD = 72, 24 * S  # navigation: the small heading arrow in 72 directions (5 degrees apart)
HEAD_SHAPE = [(0.0, -0.36), (0.28, 0.30), (0.0, 0.15), (-0.28, 0.30)]
ICON = 64 * S               # turn symbols in the badge and on the right of the banner
CAP_W, CAP_H, CAP_M = 160 * S, 64 * S, 8 * S   # the banner capsule (stretched in the middle) and its glow margin
BADGE_D, BADGE_M = 84 * S, 10 * S              # the round badge on its left end, with a mint ring and glow
BAR_W, BAR_H = 32 * S, 8 * S                   # progress bar pieces (white track, mint fill), stretched


def poly_dist(x: float, y: float, pts) -> float:
    """Signed distance to a polygon: positive inside."""
    d = min(seg_dist(x, y, *pts[i], *pts[(i + 1) % len(pts)]) for i in range(len(pts)))
    inside = False
    for i in range(len(pts)):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % len(pts)]
        if (y0 > y) != (y1 > y) and x < x0 + (y - y0) * (x1 - x0) / (y1 - y0):
            inside = not inside
    return d if inside else -d


def head(x0: int, y0: int, deg: float) -> None:
    """The small heading arrow: mint with a dark rim and a soft shadow, readable on bright sky and dark street."""
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    pts = [(HEAD / 2 + (px * c - py * s) * HEAD, HEAD / 2 + (px * s + py * c) * HEAD) for px, py in HEAD_SHAPE]
    rim, soft = 1.6 * S, 3.0 * S
    for yy in range(HEAD):
        for xx in range(HEAD):
            d = poly_dist(xx + 0.5, yy + 0.5, pts)
            if d < -(rim + soft):
                continue
            i = (y0 + yy) * W + x0 + xx
            over(i, 0.0, 0.0, 0.0, 0.35 * max(0.0, min(1.0, (d + rim + soft) / soft)))
            over(i, 0.03, 0.05, 0.08, 0.9 * cov(d + rim))
            over(i, *MINT, cov(d))


def capsule(x0: int, y0: int) -> None:
    """The banner: dark glass capsule, a thin light rim and a faint mint glow, inside a CAP_M margin."""
    w, h, r = CAP_W, CAP_H, CAP_H / 2
    for yy in range(h + 2 * CAP_M):
        for xx in range(w + 2 * CAP_M):
            x, y = xx + 0.5 - CAP_M, yy + 0.5 - CAP_M
            cx = min(max(x, r), w - r)
            d = r - math.hypot(x - cx, y - r)  # inside distance
            i = (y0 + yy) * W + x0 + xx
            if d < 0:
                over(i, *MINT, 0.10 * max(0.0, 1.0 + d / CAP_M) ** 2)
                continue
            base = mix((26 / 255, 32 / 255, 42 / 255), (10 / 255, 13 / 255, 18 / 255), y / h)
            over(i, *base, 0.72 * cov(d))
            over(i, 1.0, 1.0, 1.0, 0.16 * cov(1.2 * S - abs(d - 1.0 * S)))


def badge(x0: int, y0: int) -> None:
    """The round badge: dark glass, a bright mint ring and a soft mint glow around it."""
    size = BADGE_D + 2 * BADGE_M
    R = BADGE_D / 2
    for yy in range(size):
        for xx in range(size):
            dist = math.hypot(xx + 0.5 - size / 2, yy + 0.5 - size / 2)
            d = R - dist
            i = (y0 + yy) * W + x0 + xx
            if d < 0:
                over(i, *MINT, 0.42 * max(0.0, 1.0 + d / BADGE_M) ** 2)
                continue
            over(i, 0.04, 0.06, 0.08, 0.86 * cov(d))
            over(i, *MINT, 0.22 * max(0.0, 1.0 - abs(d - 6 * S) / (5 * S)))      # inner glow
            over(i, *MINT, cov(2.2 * S - abs(d - 3.0 * S)))                       # the ring


def pill_bar(x0: int, y0: int, colour) -> None:
    r = BAR_H / 2
    for yy in range(BAR_H):
        for xx in range(BAR_W):
            x, y = xx + 0.5, yy + 0.5
            cx = min(max(x, r), BAR_W - r)
            over((y0 + yy) * W + x0 + xx, *colour, cov(r - math.hypot(x - cx, y - r)))


def stroke_dist(x, y, path, half):
    segs = [i for i in range(len(path) - 1) if path[i] != path[i + 1]]
    return half - min(seg_dist(x, y, *path[i], *path[i + 1]) for i in segs)


def arc(cx, cy, r, a0, a1, n=8):
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * k / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]


def icon(x0: int, y0: int, kind: str) -> None:
    """A white turn symbol (unit square, y down): a rounded stroke ending in an arrowhead, with a soft shadow."""
    def flip(pts):
        return [(1 - x, y) for x, y in pts]
    paths, heads = [], []  # heads: (tip x, tip y, direction degrees: 0 = right, 90 = down)
    if kind in ("right", "left"):
        p = [(0.36, 0.86), (0.36, 0.56)] + arc(0.50, 0.56, 0.14, 180, 270) + [(0.62, 0.42)]
        paths, heads = [p], [(0.86, 0.42, 0)]
    elif kind == "straight":
        paths, heads = [[(0.5, 0.86), (0.5, 0.36)]], [(0.5, 0.12, 270)]
    elif kind in ("slight_right", "slight_left"):
        p = [(0.40, 0.86), (0.40, 0.58)] + arc(0.62, 0.58, 0.22, 180, 225)
        paths, heads = [p + [(0.60, 0.36)]], [(0.76, 0.20, 315)]
    elif kind in ("sharp_right", "sharp_left"):
        p = [(0.36, 0.86), (0.36, 0.40)] + arc(0.50, 0.40, 0.14, 180, 315)
        paths, heads = [p + [(0.60, 0.50)]], [(0.78, 0.68, 45)]
    elif kind == "uturn":
        p = [(0.64, 0.86), (0.64, 0.44)] + arc(0.50, 0.44, 0.14, 0, -180) + [(0.36, 0.56)]
        paths, heads = [p], [(0.36, 0.84, 90)]
    if kind.endswith("left"):
        paths = [flip(q) for q in paths]
        heads = [(1 - x, y, 180 - a) for x, y, a in heads]
    half = 0.075
    tris = []
    for tx, ty, a in heads:
        dx, dy = math.cos(math.radians(a)), math.sin(math.radians(a))
        bx, by = tx - dx * 0.26, ty - dy * 0.26
        tris.append([(tx, ty), (bx - dy * 0.19, by + dx * 0.19), (bx + dy * 0.19, by - dx * 0.19)])
    for yy in range(ICON):
        for xx in range(ICON):
            x, y = (xx + 0.5) / ICON, (yy + 0.5) / ICON
            if kind == "arrive":  # a map pin: a ring on a point
                d1 = 0.22 - math.hypot(x - 0.5, y - 0.40)
                d2 = poly_dist(x, y, [(0.31, 0.48), (0.69, 0.48), (0.5, 0.88)])
                d = max(d1, d2)
                hole = 0.085 - math.hypot(x - 0.5, y - 0.40)
                d = min(d, -hole)
            else:
                d = max([stroke_dist(x, y, q, half) for q in paths] + [poly_dist(x, y, tr) for tr in tris])
            dp = d * ICON  # in pixels
            i = (y0 + yy) * W + x0 + xx
            over(i, 0.0, 0.0, 0.0, 0.45 * max(0.0, min(1.0, (dp + 5 * S) / (5 * S))))  # shadow
            over(i, 0.97, 0.98, 0.99, cov(dp))


ICONS = ["straight", "slight_right", "right", "sharp_right", "uturn", "slight_left", "left", "sharp_left", "arrive"]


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
    # The weather panel in the widget's own aspect (0.135 x 0.108 of a 16:9 screen = 2.22 : 1), so its corners stay
    # round circles when drawn; a tile of another aspect is stretched and the corners turn into ellipses.
    PN = (DIAL, py + 48 * S, 480 * S, 216 * S)
    pill(*CP, (14 / 255, 58 / 255, 38 / 255), 0.86, MINT, 0.7)
    pill(*NA, (24 / 255, 70 / 255, 140 / 255), 0.92, BLUE, 0.9)
    pill(*NF, (40 / 255, 46 / 255, 58 / 255), 0.65, (1.0, 1.0, 1.0), 0.25)
    assert PN[1] + PN[3] <= H and PN[0] + PN[2] <= W
    panel(*PN, 30.0 * S)
    # The lower half (2026-12-20): the navigation banner - capsule, badge, bar pieces, turn symbols, heading arrows.
    NY = 512 * S
    CAPT = (0, NY, CAP_W + 2 * CAP_M, CAP_H + 2 * CAP_M)
    capsule(CAPT[0], CAPT[1])
    BADGET = (CAPT[2] + 8 * S, NY, BADGE_D + 2 * BADGE_M, BADGE_D + 2 * BADGE_M)
    badge(BADGET[0], BADGET[1])
    BARW = (BADGET[0] + BADGET[2] + 8 * S, NY, BAR_W, BAR_H)
    BARM = (BARW[0], NY + BAR_H + 4 * S, BAR_W, BAR_H)
    pill_bar(BARW[0], BARW[1], (1.0, 1.0, 1.0))
    pill_bar(BARM[0], BARM[1], MINT)
    IY = NY + BADGET[3] + 8 * S
    IC = []
    for n, kind in enumerate(ICONS):
        icon(n * ICON, IY, kind)
        IC.append((n * ICON, IY))
    HY = IY + ICON + 8 * S
    HD = []
    per = W // HEAD
    for n in range(N_HEADS):
        hx, hy = (n % per) * HEAD, HY + (n // per) * HEAD
        assert hy + HEAD <= H
        head(hx, hy, n * 360.0 / N_HEADS)
        HD.append((hx, hy))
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
        "// The navigation banner (2026-12-20): x, y, w, h of each piece; the capsule has a glow margin of kCapMargin.\n"
        "constexpr int kCap[4] = {" + ", ".join(map(str, CAPT)) + f"}}, kCapMargin = {CAP_M}, kCapRadius = {CAP_H // 2};\n"
        "constexpr int kBadge[4] = {" + ", ".join(map(str, BADGET)) + f"}}, kBadgeMargin = {BADGE_M};\n"
        "constexpr int kBarTrack[4] = {" + ", ".join(map(str, BARW)) + "}, kBarFill[4] = {" + ", ".join(map(str, BARM)) + "};\n"
        f"constexpr int kIcon = {ICON};  // turn symbols: " + ", ".join(ICONS) + "\n"
        f"constexpr int kIconAt[{len(ICONS)}][2] = {{" + ", ".join(f"{{{x}, {y}}}" for x, y in IC) + "};\n"
        f"constexpr int kHead = {HEAD}, kHeads = {N_HEADS};  // heading arrows, clockwise from straight up\n"
        f"constexpr int kHeadAt[{N_HEADS}][2] = {{" + ", ".join(f"{{{x}, {y}}}" for x, y in HD) + "};\n"
        "}  // namespace vhspeedo\n",
        encoding="utf-8", newline="\n")
    print(f"{OUT_PNG.relative_to(ROOT)}: {W}x{H}, {len(cells)} segments; {OUT_H.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
