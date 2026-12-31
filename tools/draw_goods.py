#!/usr/bin/env python3
"""Draws our own pictures of goods for the thumbnail atlas: food, drinks and small things that no model of the game shows.

  python -I tools/draw_goods.py --out <folder>                 every picture, as good__<name>.png
  python -I tools/draw_goods.py --out <folder> --only soup,muffin --scale 2     single ones, faster and coarser
  python -I tools/draw_goods.py --list                         the names

Ours: every shape and every surface is worked out below, nothing is taken from the game, from a photograph or from the web, and nothing
carries a name or a sign of a maker. A thing is a few round shapes; each point of the picture follows a ray to the first of them (sphere
tracing) and is lit like the rendered pictures of the atlas: a lamp above at the left, sky from above, no floor. Glass is a second layer, a
drink is coloured by how far the light goes through it. The pictures are cut-outs on transparency; tools/append_thumbs.py --goods puts them
into the atlas (tools/goods_pictures.tsv says which good gets which). Needs Pillow, no other package.
"""
from __future__ import annotations

import argparse
import math
import pathlib
from concurrent import futures

from PIL import Image

TILE_W, TILE_H, PAD = 240, 135, 6
FAR = 12.0
sqrt, sin, cos = math.sqrt, math.sin, math.cos


# ---- shapes: each answers how far a point is from its surface; below 0 is inside ---------------------------------------------------
def ball(cx, cy, cz, r):
    return (lambda x, y, z: sqrt((x - cx) ** 2 + (y - cy) ** 2 + (z - cz) ** 2) - r), (cx, cy, cz, r)
def egg(cx, cy, cz, a, b, c):
    m = min(a, b, c)
    def f(x, y, z):
        x, y, z = (x - cx) / a, (y - cy) / b, (z - cz) / c
        k = sqrt(x * x + y * y + z * z)
        g = sqrt((x / a) ** 2 + (y / b) ** 2 + (z / c) ** 2)
        return k * (k - 1) / g if g > 1e-6 else -m
    return f, (cx, cy, cz, max(a, b, c))
def box(cx, cy, cz, a, b, c, r=0.03):
    a, b, c = a - r, b - r, c - r
    def f(x, y, z):
        x, y, z = abs(x - cx) - a, abs(y - cy) - b, abs(z - cz) - c
        u, v, w = max(x, 0.0), max(y, 0.0), max(z, 0.0)
        return sqrt(u * u + v * v + w * w) + min(max(x, y, z), 0.0) - r
    return f, (cx, cy, cz, sqrt((a + r) ** 2 + (b + r) ** 2 + (c + r) ** 2))
def rod(p, q, r, r2=None):
    """From P to Q, as thick as R at P and as R2 at Q."""
    r2 = r if r2 is None else r2
    px, py, pz = p
    dx, dy, dz = q[0] - px, q[1] - py, q[2] - pz
    n = dx * dx + dy * dy + dz * dz
    def f(x, y, z):
        x, y, z = x - px, y - py, z - pz
        t = min(1.0, max(0.0, (x * dx + y * dy + z * dz) / n))
        return sqrt((x - dx * t) ** 2 + (y - dy * t) ** 2 + (z - dz * t) ** 2) - (r + (r2 - r) * t)
    return f, (px + dx / 2, py + dy / 2, pz + dz / 2, sqrt(n) / 2 + max(r, r2))
def disc(cx, cy, cz, r, h, e=0.03):
    """A standing cylinder, h: half its height."""
    def f(x, y, z):
        a, b = sqrt((x - cx) ** 2 + (z - cz) ** 2) - r + e, abs(y - cy) - h + e
        u, v = max(a, 0.0), max(b, 0.0)
        return min(max(a, b), 0.0) + sqrt(u * u + v * v) - e
    return f, (cx, cy, cz, sqrt(r * r + h * h))
def ring(cx, cy, cz, r, t):
    def f(x, y, z):
        a = sqrt((x - cx) ** 2 + (z - cz) ** 2) - r
        return sqrt(a * a + (y - cy) ** 2) - t
    return f, (cx, cy, cz, r + t)
def turned(points, r=0.0, cx=0.0, cz=0.0):
    """What a lathe makes: POINTS (distance from the middle, height), a closed outline."""
    e = []
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
        dx, dy = bx - ax, by - ay
        e.append((ax, ay, by, dx, dy, dx * dx + dy * dy or 1e-9))
    def f(x, y, z):
        q = sqrt((x - cx) ** 2 + (z - cz) ** 2)
        best, inside = 1e9, False
        for ax, ay, by, dx, dy, n in e:
            u, v = q - ax, y - ay
            t = (u * dx + v * dy) / n
            t = 0.0 if t < 0 else 1.0 if t > 1 else t
            u, w = u - dx * t, v - dy * t
            d = u * u + w * w
            if d < best: best = d
            if (ay > y) != (by > y) and q < dx * (y - ay) / dy + ax: inside = not inside
        d = sqrt(best)
        return (-d if inside else d) - r
    low, high, far = min(p[1] for p in points), max(p[1] for p in points), max(p[0] for p in points)
    return f, (cx, (low + high) / 2, cz, sqrt(far * far + ((high - low) / 2) ** 2) + r)
def prism(points, h, r=0.03):
    """An outline (x, z), as thick as 2h, lying."""
    e = []
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
        dx, dy = bx - ax, by - ay
        e.append((ax, ay, by, dx, dy, dx * dx + dy * dy or 1e-9))
    def f(x, y, z):
        best, inside = 1e9, False
        for ax, ay, by, dx, dy, n in e:
            u, v = x - ax, z - ay
            t = (u * dx + v * dy) / n
            t = 0.0 if t < 0 else 1.0 if t > 1 else t
            u, w = u - dx * t, v - dy * t
            d = u * u + w * w
            if d < best: best = d
            if (ay > z) != (by > z) and x < dx * (z - ay) / dy + ax: inside = not inside
        a = (-sqrt(best) if inside else sqrt(best)) + r
        b = abs(y) - h + r
        u, v = max(a, 0.0), max(b, 0.0)
        return min(max(a, b), 0.0) + sqrt(u * u + v * v) - r
    return f, (0, 0, 0, max(sqrt(a * a + b * b) for a, b in points) + h)


# ---- shapes made of shapes ---------------------------------------------------------------------------------------------------------
def spin(shape, ax=0.0, ay=0.0, az=0.0, at=(0.0, 0.0, 0.0)):
    """Turned by so many degrees around x, then y, then z, and moved to AT."""
    f, b = shape
    rows = ((1, 0, 0), (0, 1, 0), (0, 0, 1))
    for a, (i, j) in ((ax, (1, 2)), (ay, (2, 0)), (az, (0, 1))):
        c, s = cos(math.radians(a)), sin(math.radians(a))
        r = [list(v) for v in rows]
        r[i] = [c * rows[i][k] - s * rows[j][k] for k in range(3)]
        r[j] = [s * rows[i][k] + c * rows[j][k] for k in range(3)]
        rows = r
    (a, d, g), (b_, e, h), (c_, k, l) = rows
    tx, ty, tz = at
    def out(x, y, z):
        x, y, z = x - tx, y - ty, z - tz
        return f(a * x + b_ * y + c_ * z, d * x + e * y + k * z, g * x + h * y + l * z)
    x, y, z, r = b
    return out, (a * x + d * y + g * z + tx, b_ * x + e * y + h * z + ty, c_ * x + k * y + l * z + tz, r)
def around(shapes):
    x, y, z = (sum(s[1][i] for s in shapes) / len(shapes) for i in range(3))
    return x, y, z, max(sqrt((s[1][0] - x) ** 2 + (s[1][1] - y) ** 2 + (s[1][2] - z) ** 2) + s[1][3] for s in shapes)
def melt(k, *shapes):
    fs = [s[0] for s in shapes]
    def f(x, y, z):
        d = fs[0](x, y, z)
        for g in fs[1:]:
            e = g(x, y, z)
            h = max(k - abs(d - e), 0.0) / k
            d = min(d, e) - h * h * k / 4
        return d
    return f, around(shapes)
def without(shape, *others):
    f, gs = shape[0], [o[0] for o in others]
    return (lambda x, y, z: max(f(x, y, z), *(-g(x, y, z) for g in gs))), shape[1]
def within(*shapes):
    fs = [s[0] for s in shapes]
    return (lambda x, y, z: max(g(x, y, z) for g in fs)), shapes[0][1]
def rough(shape, by, size, much=0.7):
    """An uneven surface."""
    f, (x, y, z, r) = shape
    def g(x, y, z):
        d = f(x, y, z)
        return (d - by * (noise(x * size, y * size, z * size) - 0.5) * 2) * much if d < 0.25 else d - by
    return g, (x, y, z, r + by)
def bent(shape, by):
    """Its ends go up (by > 0) along x."""
    f, (x, y, z, r) = shape
    return (lambda x, y, z: f(x, y - by * x * x, z) * 0.8), (x, y, z, r + abs(by) * r * r)


def _h(i, j, k):
    n = (i * 374761393 + j * 668265263 + k * 1274126177) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0
def noise(x, y, z):
    i, j, k = math.floor(x), math.floor(y), math.floor(z)
    x, y, z = x - i, y - j, z - k
    x, y, z = x * x * (3 - 2 * x), y * y * (3 - 2 * y), z * z * (3 - 2 * z)
    a = _h(i, j, k) * (1 - x) + _h(i + 1, j, k) * x
    b = _h(i, j + 1, k) * (1 - x) + _h(i + 1, j + 1, k) * x
    c = _h(i, j, k + 1) * (1 - x) + _h(i + 1, j, k + 1) * x
    d = _h(i, j + 1, k + 1) * (1 - x) + _h(i + 1, j + 1, k + 1) * x
    return (a * (1 - y) + b * y) * (1 - z) + (c * (1 - y) + d * y) * z
def fine(x, y, z, s): return 0.6 * noise(x * s, y * s, z * s) + 0.4 * noise(x * s * 2.3 + 7, y * s * 2.3, z * s * 2.3)


# ---- surfaces ----------------------------------------------------------------------------------------------------------------------
def rgb(h): return tuple((int(h[i:i + 2], 16) / 255.0) ** 2.2 for i in (0, 2, 4))
def mix(a, b, t):
    t = 0.0 if t < 0 else 1.0 if t > 1 else t
    return a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t
class Skin:
    def __init__(self, colour, gloss=20, shine=0.12, soft=0.25, metal=False):
        self.colour = colour if callable(colour) else (lambda x, y, z, c=rgb(colour): c)
        self.gloss, self.shine, self.soft, self.metal = gloss, shine, soft, metal
def speckled(a, b, s, at=0.5, edge=0.12):
    a, b = rgb(a), rgb(b)
    return lambda x, y, z: mix(a, b, (fine(x, y, z, s) - at) / edge + 0.5)
class Drink:
    """Coloured by how deep it is: SHALLOW where the light goes through a little of it, DEEP in the middle."""
    def __init__(self, shallow, deep, k=1.6, top=None):
        self.shallow, self.deep, self.k, self.top = rgb(shallow), rgb(deep), k, rgb(top) if top else None

WHITE = Skin("ECECE8", 40, 0.25)
CHINA = Skin("E8E9E6", 70, 0.4)
STEEL = Skin("AEB4B8", 50, 0.6, metal=True)
GOLD = Skin("E2A93A", 40, 0.9, metal=True)


class Scene:
    def __init__(self, pitch=20.0, yaw=28.0):
        self.solid, self.glass, self.drinks, self.pitch, self.yaw = [], [], [], pitch, yaw
        self.tint, self.clear = rgb("CFE0E8"), 0.05
    def add(self, shape, skin):
        self.solid.append((shape[0], *shape[1], skin))
        return self
    def pour(self, shape, drink):
        self.drinks.append((shape[0], *shape[1], drink))
        return self
    def pane(self, shape):
        self.glass.append((shape[0], *shape[1], None))
        return self


# ---- the picture -------------------------------------------------------------------------------------------------------------------
def _near(parts, x, y, z):
    best, skin = FAR, None
    for f, cx, cy, cz, r, s in parts:
        q = sqrt((x - cx) ** 2 + (y - cy) ** 2 + (z - cz) ** 2) - r
        if q >= best: continue
        d = f(x, y, z) if q < 0.35 else q
        if d < best: best, skin = d, s
    return best, skin
def _march(parts, o, d, t, end, eps=0.0016):
    for _ in range(110):
        h, skin = _near(parts, o[0] + d[0] * t, o[1] + d[1] * t, o[2] + d[2] * t)
        if h < eps: return t, skin
        t += h * 0.95
        if t > end: break
    return None, None
def _inside(parts, o, d, t, end):
    """How far it is through, from the surface at T on."""
    a = t + 0.012
    for _ in range(70):
        h, _s = _near(parts, o[0] + d[0] * a, o[1] + d[1] * a, o[2] + d[2] * a)
        if h > -0.002 and a > t + 0.02: break
        a += max(0.012, -h * 0.9)
        if a > end: break
    return a
def _normal(parts, x, y, z, e=0.004):
    n = lambda a, b, c: _near(parts, a, b, c)[0]
    a, b, c, d = n(x + e, y - e, z - e), n(x - e, y - e, z + e), n(x - e, y + e, z - e), n(x + e, y + e, z + e)
    u, v, w = a - b - c + d, -a - b + c + d, -a + b - c + d
    q = sqrt(u * u + v * v + w * w) or 1.0
    return u / q, v / q, w / q
def _unit(v):
    q = sqrt(sum(a * a for a in v))
    return tuple(a / q for a in v)


def draw(scene, across):
    """RGBA as wide as the thing needs it: ACROSS points for its longest side that the tile allows."""
    p, w = math.radians(scene.pitch), math.radians(scene.yaw)
    back = (sin(w) * cos(p), sin(p), cos(w) * cos(p))            # from the thing to the eye
    right = (cos(w), 0.0, -sin(w))
    up = (back[1] * right[2] - back[2] * right[1], back[2] * right[0] - back[0] * right[2], back[0] * right[1] - back[1] * right[0])
    d = (-back[0], -back[1], -back[2])
    lamp = _unit(tuple(-0.55 * right[i] + 0.75 * (up[i] if i != 1 else 1.0) + 0.75 * back[i] for i in range(3)))
    half = _unit(tuple(lamp[i] + back[i] for i in range(3)))
    fill = _unit(tuple(0.9 * right[i] + 0.25 * up[i] + 0.35 * back[i] for i in range(3)))
    parts = scene.solid + scene.drinks + scene.glass
    lo, hi = [1e9, 1e9], [-1e9, -1e9]
    for part in parts:
        c, r = part[1:4], part[4]
        for i, axis in enumerate((right, up)):
            v = sum(c[k] * axis[k] for k in range(3))
            lo[i], hi[i] = min(lo[i], v - r), max(hi[i], v + r)
    def ray(u, v): return tuple(u * right[i] + v * up[i] + 6 * back[i] for i in range(3))
    # the true edges: a coarse look first, so that no point is spent on empty ground
    n, seen = 64, [1e9, -1e9, 1e9, -1e9]
    su, sv = (hi[0] - lo[0]) / n, (hi[1] - lo[1]) / n
    for j in range(n + 1):
        for i in range(n + 1):
            u, v = lo[0] + i * su, lo[1] + j * sv
            if _march(parts, ray(u, v), d, 0.0, FAR, 0.02)[0] is not None:
                seen = [min(seen[0], u - su), max(seen[1], u + su), min(seen[2], v - sv), max(seen[3], v + sv)]
    lo, hi = (seen[0], seen[2]), (seen[1], seen[3])
    step = max((hi[0] - lo[0]) / (across * (TILE_W - 2 * PAD)), (hi[1] - lo[1]) / (across * (TILE_H - 2 * PAD)))
    W, H = int((hi[0] - lo[0]) / step) + 1, int((hi[1] - lo[1]) / step) + 1
    data = bytearray(W * H * 4)
    solid = scene.solid + scene.drinks

    def lit(o, t, skin):
        x, y, z = o[0] + d[0] * t, o[1] + d[1] * t, o[2] + d[2] * t
        n = _normal(solid, x, y, z)
        nl, nh = sum(n[i] * lamp[i] for i in range(3)), max(0.0, sum(n[i] * half[i] for i in range(3)))
        nv = max(0.0, sum(n[i] * back[i] for i in range(3)))
        if isinstance(skin, Drink):
            depth = _inside([q for q in scene.drinks if q[5] is skin], o, d, t, t + 3) - t
            c = mix(skin.shallow, skin.deep, 1 - math.exp(-skin.k * depth))
            if skin.top and n[1] > 0.75: c = mix(c, skin.top, 0.75)
            g = 0.8 + 0.3 * max(0.0, nl)
            s = 0.5 * nh ** 70
            return tuple(a * g + s for a in c)
        shade, q = 1.0, 0.03
        if nl > 0:                                               # what stands in the light
            for _ in range(14):
                h = _near(solid, x + n[0] * 0.01 + lamp[0] * q, y + n[1] * 0.01 + lamp[1] * q, z + n[2] * 0.01 + lamp[2] * q)[0]
                shade = min(shade, 9 * h / q)
                if shade < 0.02 or q > 1.6: break
                q += min(0.25, max(0.02, h))
        shade, open_ = max(0.0, min(1.0, shade)), 1.0
        for k, a in ((0.05, 3.2), (0.13, 1.5), (0.3, 0.6)):      # and what stands close around it
            open_ -= a * max(0.0, k - _near(solid, x + n[0] * k, y + n[1] * k, z + n[2] * k)[0])
        open_ = max(0.25, open_)
        c = skin.colour(x, y, z)
        soft = skin.soft
        light = max(0.0, (nl + soft) / (1 + soft)) * (0.35 * soft + (1 - 0.35 * soft) * shade)
        sky = 0.5 + 0.5 * n[1]
        side = max(0.0, sum(n[i] * fill[i] for i in range(3)))
        g = 0.95 * light + open_ * (0.16 + 0.26 * sky + 0.16 * side)
        s = skin.shine * (nh ** skin.gloss) * (0.25 + 0.75 * shade) + skin.shine * 0.35 * (1 - nv) ** 4 * open_
        if skin.metal:                                           # it mirrors a bright sky and a dark ground
            r = 2 * nv * n[1] - back[1]
            m = 0.22 + 0.55 * min(1.0, max(0.0, r * 1.6 + 0.45)) + 0.5 * max(0.0, r - 0.55)
            return tuple(a * (0.35 * g + m * open_) + s * (0.4 + 0.6 * a) for a in c)
        return tuple(a * g + s for a in c)

    to8 = [0] * 1025
    for i in range(1025):                                       # a soft end for what is too bright
        v = i / 512.0
        to8[i] = min(255, round(255 * (v if v < 0.8 else 0.8 + 0.2 * (1 - math.exp(-(v - 0.8) / 0.2))) ** (1 / 2.2)))
    at = 0
    for j in range(H):
        v = hi[1] - (j + 0.5) * step
        for i in range(W):
            o = ray(lo[0] + (i + 0.5) * step, v)
            t, skin = _march(solid, o, d, 0.0, FAR)
            c, a = (lit(o, t, skin), 1.0) if t is not None else ((0.0, 0.0, 0.0), 0.0)
            if scene.glass:
                g, _s = _march(scene.glass, o, d, 0.0, t if t is not None else FAR)
                if g is not None:
                    out = _inside(scene.glass, o, d, g, FAR)
                    for q, much in ((out, 0.55), (g, 1.0)):      # its far side, then the near one
                        if q > FAR - 0.1 or t is not None and q > t + 0.001: continue
                        n = _normal(scene.glass, o[0] + d[0] * q, o[1] + d[1] * q, o[2] + d[2] * q)
                        nv = abs(sum(n[k] * back[k] for k in range(3)))
                        side = sum(n[k] * right[k] for k in range(3))
                        edge = min(0.85, scene.clear + 0.8 * (1 - nv) ** 2.6) * much
                        streak = 0.5 * math.exp(-((side + 0.62) / 0.09) ** 2) + 0.22 * math.exp(-((side - 0.7) / 0.07) ** 2)
                        s = min(0.9, streak * (0.4 + 0.6 * much) + 0.8 * max(0.0, sum(n[k] * half[k] for k in range(3))) ** 90) * much
                        tint = tuple(k * (0.55 + 0.35 * (0.5 + 0.5 * n[1])) for k in scene.tint)
                        for col, m in ((tint, edge), ((0.95, 0.98, 1.0), s)):
                            b = m + a * (1 - m)
                            c = tuple((col[k] * m + c[k] * a * (1 - m)) / b for k in range(3)) if b > 0 else c
                            a = b
            if a > 0:
                data[at] = to8[min(1024, int(c[0] * 512))]
                data[at + 1] = to8[min(1024, int(c[1] * 512))]
                data[at + 2] = to8[min(1024, int(c[2] * 512))]
                data[at + 3] = round(255 * a)
            at += 4
    return Image.frombytes("RGBA", (W, H), bytes(data))


def tile(cutout, ground):
    """Framed like the other pictures of the atlas: whole, in the middle, 6 points of ground around it."""
    img = cutout.crop(cutout.getchannel("A").point(lambda a: 255 if a > 24 else 0).getbbox())
    scale = min((TILE_W - 2 * PAD) / img.width, (TILE_H - 2 * PAD) / img.height)
    img = img.convert("RGBa").resize((max(1, round(img.width * scale)), max(1, round(img.height * scale))), Image.Resampling.LANCZOS).convert("RGBA")
    out = Image.new("RGB", (TILE_W, TILE_H), ground)
    out.paste(img, ((TILE_W - img.width) // 2, (TILE_H - img.height) // 2), img)
    return out


# ==== the goods =====================================================================================================================
GOODS = {}
def good(fn):
    GOODS[fn.__name__] = fn
    return fn
def spots(n, seed, r):
    """N places inside a circle, evenly spread and still not in rows."""
    out = []
    for i in range(n):
        a, q = i * 2.39996 + seed, r * sqrt((i + 0.5) / n)
        out.append((q * cos(a) + 0.05 * (_h(i, seed, 1) - 0.5), q * sin(a) + 0.05 * (_h(i, seed, 2) - 0.5), _h(i, seed, 3)))
    return out


# ---- glasses -----------------------------------------------------------------------------------------------------------------------
def tumbler(s, low, high, h, wall=0.06, foot=0.09):
    s.pane(turned([(0, 0), (low, 0), (high, h), (high - wall * 0.6, h), (low - wall, foot), (0, foot)], 0.008))
    return lambda y: low - wall + (high - wall * 0.6 - low + wall) * (y - foot) / (h - foot) - 0.012
def filled(inner, a, b): return turned([(0, a), (inner(a), a), (inner(b), b), (0, b)], 0.004)
def cubes(s, places, size=0.17):
    for i, (x, y, z) in enumerate(places): s.add(spin(box(0, 0, 0, size, size, size, 0.04), 20 + 37 * i, 31 * i, 15 * i, (x, y, z)), Skin("DCEAF0", 80, 0.6))
def straw(s, p, q, colour): s.add(rod(p, q, 0.035), Skin(lambda x, y, z, a=rgb(colour), b=rgb("F2F2EE"): a if (y * 7) % 1 < 0.5 else b, 40, 0.3))
def slice_of(s, colour, rind, x, y, z, r=0.27, ay=20):
    a, b, w = rgb(colour), rgb(rind), rgb("F6F1D8")
    turn = spin(disc(0, 0, 0, r, 0.03, 0.012), 90, ay, 0, (x, y, z))
    c, k = cos(math.radians(ay)), sin(math.radians(ay))
    def paint(px, py, pz):
        u, v = (px - x) * c - (pz - z) * k, py - y
        q, angle = sqrt(u * u + v * v) / r, math.atan2(v, u) / math.pi * 4
        return b if q > 0.93 else w if q > 0.82 or abs(angle - round(angle)) < 0.05 / max(q, 0.1) * 0.8 else a
    s.add(turn, Skin(paint, 50, 0.3, 0.6))

def wine(shallow, deep):
    s = Scene(14, 20)
    s.pane(turned([(0, 0), (0.56, 0), (0.56, 0.025), (0.08, 0.07), (0.045, 0.2), (0.045, 0.95), (0.12, 1.02), (0.42, 1.2), (0.56, 1.5), (0.53, 1.85), (0.42, 2.3), (0.4, 2.3),
                   (0.505, 1.85), (0.535, 1.5), (0.4, 1.23), (0.1, 1.07), (0, 1.05)], 0.006))
    s.pour(turned([(0, 1.08), (0.1, 1.1), (0.385, 1.255), (0.51, 1.5), (0.505, 1.66), (0, 1.66)], 0.002), Drink(shallow, deep, 2.6))
    return s
@good
def wine_red(): return wine("D8344A", "4A0716")
@good
def champagne_glass():
    s = Scene(14, 20)
    s.pane(turned([(0, 0), (0.42, 0), (0.42, 0.025), (0.07, 0.06), (0.04, 0.2), (0.04, 0.85), (0.12, 1.0), (0.24, 1.4), (0.27, 2.4), (0.25, 2.4), (0.22, 1.4), (0.1, 1.06), (0, 0.98)], 0.006))
    s.pour(turned([(0, 1.0), (0.09, 1.07), (0.205, 1.41), (0.232, 2.1), (0, 2.1)], 0.002), Drink("F7DE8C", "D59A2C", 1.8, "FFF3C8"))
    for i in range(16): s.add(ball(0.2 * cos(i * 2.4) * 0.93, 1.2 + 0.85 * _h(i, 3, 3), 0.2 * abs(sin(i * 2.4)) + 0.02, 0.014), Skin("FFF8E0", 60, 0.6))
    return s
@good
def beer_glass():
    s = Scene(16, 20)
    s.pane(turned([(0, 0), (0.42, 0), (0.44, 0.1), (0.42, 0.5), (0.56, 1.6), (0.55, 2.1), (0.52, 2.1), (0.53, 1.6), (0.38, 0.5), (0.39, 0.16), (0, 0.14)], 0.008))
    s.pour(turned([(0, 0.17), (0.37, 0.18), (0.36, 0.5), (0.505, 1.6), (0.505, 1.72), (0, 1.72)], 0.002), Drink("FFC53A", "C97409", 1.3))
    s.add(rough(turned([(0, 1.72), (0.5, 1.72), (0.51, 2.1), (0.42, 2.2), (0, 2.24)], 0.02), 0.02, 9), Skin("FBF4E2", 10, 0.05, 0.6))
    return s
@good
def whisky_glass():
    s = Scene(22, 25)
    inner = tumbler(s, 0.6, 0.7, 1.15, 0.07, 0.17)
    s.pour(filled(inner, 0.19, 0.62), Drink("F2A63C", "8E3F08", 1.5, "F0A948"))
    cubes(s, [(-0.2, 0.62, 0.12), (0.23, 0.58, -0.08)], 0.2)
    return s
@good
def shot():
    s = Scene(18, 25)
    inner = tumbler(s, 0.3, 0.42, 1.0, 0.05, 0.22)
    s.pour(filled(inner, 0.24, 0.82), Drink("FBE3A0", "D59A35", 1.5, "F6D98C"))
    return s
@good
def cocktail():
    s = Scene(18, 20)
    s.pane(turned([(0, 0), (0.55, 0), (0.55, 0.025), (0.08, 0.07), (0.04, 0.2), (0.04, 0.95), (0.86, 1.75), (0.83, 1.75), (0.03, 0.985), (0, 0.985)], 0.006))
    s.pour(turned([(0, 1.0), (0.02, 1.0), (0.66, 1.61), (0, 1.61)], 0.002), Drink("FF8A5C", "D5263E", 1.6, "FF7A5A"))
    slice_of(s, "C9DE58", "5F9E2E", 0.72, 1.78, 0.18, 0.26, 35)
    s.add(rod((-0.5, 1.75, 0.25), (0.25, 1.35, 0.25), 0.014), Skin("D9B77E")).add(ball(-0.12, 1.62, 0.28, 0.12), Skin("B3122A", 70, 0.7))
    return s
@good
def virgin_cocktail():
    s = Scene(16, 20)
    inner = tumbler(s, 0.42, 0.5, 2.0, 0.04, 0.1)
    d = Drink("FFB43A", "F0701C", 1.4, "FFC45C")
    s.pour(filled(inner, 0.62, 1.72), d).pour(filled(inner, 0.12, 0.62), Drink("F0506A", "C01E38", 1.6))
    cubes(s, [(-0.12, 1.7, 0.16), (0.2, 1.66, 0.05)], 0.15)
    straw(s, (0.02, 0.6, 0.0), (-0.5, 2.65, 0.0), "36B8A8")
    slice_of(s, "F79B22", "E8780F", 0.44, 2.02, 0.12, 0.28, 30)
    return s
@good
def juice():
    s = Scene(18, 20)
    inner = tumbler(s, 0.44, 0.53, 1.55, 0.04, 0.09)
    s.pour(filled(inner, 0.1, 1.32), Drink("FFB52E", "F28A0A", 3.0, "FFC54A"))
    slice_of(s, "F79B22", "E8780F", 0.45, 1.57, 0.14, 0.3, 30)
    return s
@good
def water():
    s = Scene(18, 20)
    inner = tumbler(s, 0.44, 0.53, 1.55, 0.05, 0.12)
    s.pour(filled(inner, 0.13, 1.2), Drink("9CC8DC", "4F8FB2", 0.8, "C8E4EE"))
    cubes(s, [(-0.15, 1.18, 0.15), (0.2, 1.14, 0.0)], 0.16)
    return s
@good
def soda():
    s = Scene(18, 20)
    inner = tumbler(s, 0.42, 0.52, 1.8, 0.04, 0.1)
    s.pour(filled(inner, 0.11, 1.5), Drink("9A4420", "230A05", 3.2, "6E3018"))
    cubes(s, [(-0.17, 1.5, 0.15), (0.2, 1.46, 0.05), (0.0, 1.45, -0.2)], 0.17)
    straw(s, (0.08, 0.6, 0.0), (0.42, 2.4, 0.0), "D83A3A")
    return s
@good
def iced_coffee():
    s = Scene(18, 20)
    inner = tumbler(s, 0.42, 0.52, 1.8, 0.04, 0.1)
    s.pour(filled(inner, 0.9, 1.52), Drink("9A6234", "3C1B0A", 3.0, "8A5630")).pour(filled(inner, 0.11, 0.9), Drink("E6C9A0", "BC8C5A", 3.0))
    cubes(s, [(-0.17, 1.52, 0.15), (0.2, 1.48, 0.05), (0.0, 1.47, -0.2)], 0.17)
    straw(s, (0.08, 0.6, 0.0), (-0.36, 2.4, 0.0), "3E7C5A")
    return s
@good
def smoothie():
    s = Scene(18, 20)
    inner = tumbler(s, 0.38, 0.55, 1.8, 0.04, 0.1)
    s.pour(filled(inner, 0.11, 1.62), Drink("F08CB0", "D85486", 4.0, "F6A4C0"))
    s.add(rough(egg(0, 1.64, 0, 0.47, 0.13, 0.47), 0.02, 7), Skin("F7B2CA", 20, 0.1, 0.6))
    straw(s, (0.08, 0.6, 0.0), (0.4, 2.45, 0.0), "4E9ED8")
    s.add(egg(-0.18, 1.82, 0.2, 0.15, 0.17, 0.15), Skin(speckled("D62B36", "F2B45A", 14, 0.72, 0.05), 50, 0.4))
    return s


# ---- cups and bottles --------------------------------------------------------------------------------------------------------------
def cup(s, r, h, skin, y=0.0, handle=True):
    s.add(turned([(0, y), (r * 0.55, y), (r * 0.62, y + 0.04), (r * 0.9, y + h * 0.45), (r, y + h), (r - 0.05, y + h), (r * 0.82, y + h * 0.5), (r * 0.5, y + 0.1), (0, y + 0.1)], 0.012), skin)
    if handle: s.add(within(spin(ring(0, 0, 0, h * 0.27, 0.045), 90, 0, 0, (r * 1.02, y + h * 0.58, 0)), without(ball(r, y + h * 0.5, 0, h), disc(0, y + h * 0.5, 0, r * 0.86, h))), skin)
def saucer(s, r, y=0.0): s.add(turned([(0, y), (r * 0.5, y), (r, y + 0.13), (r, y + 0.16), (r * 0.5, y + 0.045), (0, y + 0.045)], 0.012), CHINA)
@good
def cafecito():
    s = Scene(30, -25)
    saucer(s, 0.85), cup(s, 0.46, 0.55, CHINA, 0.05)
    s.add(disc(0, 0.5, 0, 0.42, 0.02), Skin(speckled("6A3414", "B87A3C", 6, 0.62, 0.2), 60, 0.35))
    s.add(spin(box(0, 0, 0, 0.09, 0.05, 0.07, 0.015), 0, 30, 0, (-0.55, 0.17, 0.35)), Skin(speckled("F4EFE4", "D8CDB8", 30), 20, 0.2))
    return s
@good
def tea():
    s = Scene(26, -25)
    saucer(s, 1.05), cup(s, 0.68, 0.72, CHINA, 0.05)
    s.add(disc(0, 0.62, 0, 0.6, 0.02), Skin("B4581A", 80, 0.5))
    s.add(rod((0.2, 0.72, 0.55), (0.24, 0.4, 0.78), 0.008), Skin("F0F0EA")).add(spin(box(0, 0, 0, 0.09, 0.12, 0.012, 0.008), -20, 10, 0, (0.24, 0.32, 0.8)), Skin("E8B23C"))
    return s
@good
def teapot():
    s = Scene(20, 12)
    skin = Skin("3F7F8C", 60, 0.45)
    s.add(melt(0.12, egg(0, 0.62, 0, 0.82, 0.62, 0.82), disc(0, 0.08, 0, 0.5, 0.08), rod((0.62, 0.55, 0), (1.2, 1.08, 0), 0.17, 0.08)), skin)
    s.add(turned([(0, 1.16), (0.42, 1.16), (0.4, 1.22), (0.15, 1.32), (0, 1.33)], 0.02), skin).add(ball(0, 1.42, 0, 0.1), skin)
    s.add(within(spin(ring(0, 0, 0, 0.42, 0.075), 90, 0, 0, (-0.85, 0.68, 0)), without(ball(-0.9, 0.68, 0, 1), egg(0, 0.62, 0, 0.76, 0.58, 0.76))), skin)
    return s

def bottle(profile, glass, label=None, cap=None, pitch=10, wide=None, gloss=80, extra=None):
    """PROFILE: the outline from the foot up; LABEL (low, high, colour, stripe): paper around it."""
    s = Scene(pitch, 25)
    s.add(turned([(0, 0)] + profile + [(0, profile[-1][1])], 0.012), Skin(glass, gloss, 0.75, 0.5) if isinstance(glass, str) else glass)
    if label:
        low, high, paper, stripe = label
        r = wide or max(p[0] for p in profile)
        a, b = rgb(paper), rgb(stripe)
        s.add(turned([(0, low), (r + 0.018, low), (r + 0.018, high), (0, high)], 0.003), Skin(lambda x, y, z: b if (y - low) / (high - low) < 0.14 or 0.42 < (y - low) / (high - low) < 0.62 or (y - low) / (high - low) > 0.93 else a, 20, 0.12))
    if cap: s.add(turned([(0, cap[0]), (cap[2], cap[0]), (cap[2], cap[1]), (0, cap[1])], 0.02), cap[3])
    if extra: extra(s)
    return s
@good
def beer_bottle(): return bottle([(0.3, 0), (0.33, 0.05), (0.33, 1.25), (0.26, 1.5), (0.13, 1.75), (0.115, 2.15), (0.13, 2.18), (0.13, 2.24)], "6A3310", (0.35, 1.05, "EFE3C4", "B93A2C"), (2.2, 2.29, 0.14, GOLD))
@good
def wine_bottle(): return bottle([(0.31, 0), (0.35, 0.05), (0.35, 1.4), (0.3, 1.6), (0.13, 1.8), (0.12, 2.4)], "16301E", (0.4, 1.1, "F0E8D4", "7A1428"), (1.95, 2.44, 0.135, Skin("7A1428", 40, 0.4)))
@good
def champagne_bottle(): return bottle([(0.38, 0), (0.42, 0.05), (0.42, 1.1), (0.34, 1.45), (0.17, 1.85), (0.14, 2.15), (0.17, 2.18), (0.17, 2.24), (0.14, 2.28)], "1E3A22", (0.4, 0.95, "F2EAD2", "C79A3A"), (1.72, 2.4, 0.2, GOLD))
@good
def rum_bottle(): return bottle([(0.38, 0), (0.42, 0.05), (0.42, 1.2), (0.3, 1.42), (0.15, 1.52), (0.14, 1.9)], "8A3A0C", (0.35, 1.0, "F0E2BC", "3A6A5A"), (1.8, 2.06, 0.17, Skin("2A1A12", 30, 0.3)))
@good
def whisky_bottle():
    s = Scene(12, 32)
    s.add(melt(0.1, box(0, 0.62, 0, 0.5, 0.62, 0.3, 0.08), disc(0, 1.42, 0, 0.13, 0.25)), Skin("A8560E", 80, 0.75, 0.6))
    s.add(box(0, 0.6, 0.29, 0.4, 0.36, 0.025, 0.01), Skin(lambda x, y, z, a=rgb("EFE4C8"), b=rgb("2E2A28"): b if abs(y - 0.62) < 0.09 or abs(abs(y - 0.6) - 0.31) < 0.02 else a, 20, 0.1))
    s.add(disc(0, 1.7, 0, 0.17, 0.12), Skin("2E2A28", 40, 0.4))
    return s
@good
def soda_bottle(): return bottle([(0.33, 0), (0.37, 0.08), (0.34, 0.5), (0.37, 0.9), (0.36, 1.3), (0.14, 1.85), (0.13, 2.05)], "4A1608", (0.5, 1.1, "D8323A", "F4F0EA"), (1.98, 2.2, 0.17, Skin("D8323A", 40, 0.4)), wide=0.36)
@good
def syrup():
    s = bottle([(0.4, 0), (0.43, 0.05), (0.43, 1.05), (0.34, 1.22), (0.2, 1.3), (0.19, 1.45)], "7A2E0A", (0.25, 0.88, "F4F4EE", "4C8FC0"), (1.4, 1.72, 0.24, WHITE), 16)
    s.add(melt(0.05, egg(1.02, 0.1, 0.45, 0.2, 0.09, 0.14), rod((1.2, 0.14, 0.45), (1.85, 0.2, 0.45), 0.035)), STEEL)
    return s
@good
def drops(): return bottle([(0.36, 0), (0.39, 0.05), (0.39, 0.85), (0.3, 1.0), (0.18, 1.06), (0.18, 1.15)], "6A3310", (0.18, 0.7, "F2EFE4", "5E9A72"), (1.1, 1.32, 0.23, Skin("22262A", 40, 0.35)), 14,
                           extra=lambda s: s.add(melt(0.06, disc(0, 1.42, 0, 0.13, 0.12), egg(0, 1.7, 0, 0.13, 0.24, 0.13)), Skin("30363A", 25, 0.25)))


# ---- on a plate --------------------------------------------------------------------------------------------------------------------
def plate(s, r=1.3): s.add(turned([(0, 0), (r * 0.62, 0), (r, 0.13), (r, 0.17), (r * 0.64, 0.055), (0, 0.055)], 0.012), CHINA)
def bowl(s, r=1.0, h=0.62, skin=CHINA): s.add(turned([(0, 0), (r * 0.45, 0), (r * 0.8, h * 0.4), (r, h), (r - 0.05, h), (r * 0.72, h * 0.45), (r * 0.4, 0.08), (0, 0.08)], 0.015), skin)
def leaf(s, x, y, z, ay, colour, size=0.3, up=20):
    s.add(spin(bent(rough(egg(0, 0, 0, size, 0.025, size * 0.62), 0.035, 7), 0.9), up, ay, 0, (x, y, z)), Skin(speckled(colour, "9CC65A", 5, 0.6, 0.3), 30, 0.2, 0.7))
def green(s, x, y, z):
    for i in range(3): leaf(s, x + 0.07 * cos(i * 2.1), y, z + 0.07 * sin(i * 2.1), i * 120, "3F8A34", 0.13, 30)
@good
def soup():
    s = Scene(32, 25)
    bowl(s)
    s.add(disc(0, 0.5, 0, 0.89, 0.025), Skin(speckled("D6541E", "EE8A38", 4, 0.55, 0.3), 60, 0.3, 0.6))
    for i, (x, z, q) in enumerate(spots(13, 1, 0.68)): s.add(spin(box(0, 0, 0, 0.075, 0.055, 0.075, 0.02), 10, 90 * q, 15, (x, 0.53, z)), Skin(("F2A33A", "5F9E3A", "EBD9A0")[i % 3], 30, 0.2))
    green(s, 0.05, 0.57, 0.0)
    return s
@good
def salad():
    s = Scene(30, 25)
    bowl(s, 1.05, 0.62, Skin("8A5A34", 30, 0.2))
    for i, (x, z, q) in enumerate(spots(17, 2, 0.82)): leaf(s, x, 0.66 + 0.22 * (1 - (x * x + z * z)) + 0.05 * q, z, 360 * q, ("4E9A38", "7DB84A", "3A7F34")[i % 3], 0.3, 25)
    for x, z in ((-0.42, 0.42), (0.3, 0.55), (0.52, -0.05), (-0.05, 0.02)): s.add(ball(x, 0.88, z, 0.15), Skin("D2301F", 70, 0.5))
    for x, z in ((0.05, 0.45), (-0.35, -0.02), (0.33, 0.2)): s.add(spin(disc(0, 0, 0, 0.17, 0.03), 25, 40 * x, 10, (x, 0.95, z)), Skin(lambda px, py, pz, x=x, z=z, a=rgb("DDEBB8"), b=rgb("4E8A3A"): b if (px - x) ** 2 + (pz - z) ** 2 > 0.021 else a, 40, 0.25))
    return s
@good
def steak():
    s = Scene(34, 25)
    plate(s)
    meat = rough(melt(0.2, egg(-0.35, 0.17, 0.05, 0.62, 0.16, 0.48), egg(0.12, 0.17, 0.2, 0.42, 0.14, 0.34)), 0.02, 6)
    a, b, grill = rgb("7A3A1C"), rgb("4A2010"), rgb("1E0C06")
    s.add(meat, Skin(lambda x, y, z: grill if y > 0.2 and abs(((x + z * 0.6) * 4.2) % 1 - 0.5) < 0.12 else mix(a, b, fine(x, y, z, 6)), 25, 0.25))
    for i in range(9): s.add(spin(box(0, 0, 0, 0.05, 0.05, 0.36, 0.015), 4 * (i % 3), -35 + 23 * (i % 5), 0, (0.55 + 0.05 * (i % 4), 0.12 + 0.085 * (i // 3), -0.42 + 0.06 * (i % 3))), Skin("EDB845", 20, 0.12, 0.4))
    s.add(spin(box(0, 0, 0, 0.09, 0.05, 0.09, 0.02), 0, 25, 0, (-0.35, 0.36, 0.08)), Skin("F6DE7A", 50, 0.3, 0.6))
    green(s, 0.6, 0.18, 0.5)
    return s
@good
def fish_plate():
    s = Scene(34, 12)
    plate(s)
    a, b = rgb("C08A4A"), rgb("6E4420")
    body = melt(0.1, egg(-0.08, 0.17, 0, 0.78, 0.13, 0.27), spin(prism([(0, 0.02), (0.36, 0.26), (0.28, 0), (0.36, -0.26), (0, -0.02)], 0.035), 0, 0, 0, (0.62, 0.17, 0)))
    s.add(rough(body, 0.012, 14), Skin(lambda x, y, z: b if y > 0.22 and abs((x * 3.4 + z) % 1 - 0.5) < 0.1 and abs(x) < 0.5 else mix(a, b, fine(x, y, z, 8) * 0.7), 40, 0.35))
    s.add(ball(-0.62, 0.27, 0.05, 0.045), Skin("F0EEE0", 60, 0.5)).add(ball(-0.63, 0.305, 0.06, 0.022), Skin("101010"))
    slices = [(-0.35, 0.62), (0.05, 0.7)]
    for x, z in slices: s.add(spin(disc(0, 0, 0, 0.2, 0.03), 12, 0, 0, (x, 0.13, z)), Skin(lambda px, py, pz, x=x, z=z, a=rgb("F7E06A"), b=rgb("F0C21E"): b if (px - x) ** 2 + (pz - z) ** 2 > 0.03 else a, 50, 0.3, 0.6))
    for i, (x, z, q) in enumerate(spots(7, 4, 0.26)): s.add(egg(0.5 + x, 0.17, -0.58 + z, 0.13, 0.11, 0.12), Skin("E6C46C", 30, 0.2))
    green(s, 0.55, 0.15, 0.58)
    return s
def heap(s, n, seed, r, y, h, size, skins, cx=0.0, cz=0.0):
    """Grains on a heap."""
    for i, (x, z, q) in enumerate(spots(n, seed, r)):
        s.add(spin(egg(0, 0, 0, size * 1.7, size, size), 60 * q - 30, 360 * q, 0, (cx + x, y + h * (1 - (x * x + z * z) / (r * r)) + size * q, cz + z)), skins[i % len(skins)])
@good
def rice_beans():
    s = Scene(34, 25)
    plate(s)
    s.add(rough(egg(-0.42, 0.06, 0, 0.62, 0.34, 0.62), 0.03, 11), Skin(speckled("F2EDDC", "D9D0B4", 13, 0.5, 0.3), 20, 0.1, 0.5))
    heap(s, 46, 3, 0.58, 0.12, 0.3, 0.035, [Skin("FAF6EA", 30, 0.2, 0.5)], -0.42)
    s.add(egg(0.5, 0.05, 0.05, 0.6, 0.2, 0.62), Skin("3A140C", 60, 0.35))
    heap(s, 44, 5, 0.52, 0.12, 0.17, 0.058, [Skin("5A1C10", 60, 0.45), Skin("401009", 60, 0.45)], 0.5, 0.05)
    green(s, -0.4, 0.46, 0.0)
    return s
@good
def breakfast():
    s = Scene(36, 20)
    plate(s)
    for x, z in ((-0.42, 0.3), (-0.1, -0.35)):
        s.add(rough(egg(x, 0.09, z, 0.4, 0.05, 0.36), 0.03, 5), Skin("F7F5EE", 40, 0.25, 0.5)).add(egg(x + 0.03, 0.14, z, 0.16, 0.12, 0.16), Skin("F5A81C", 80, 0.6, 0.5))
    toast = [(-0.3, -0.26), (0.3, -0.26), (0.3, 0.12), (0.34, 0.24), (0.2, 0.34), (-0.2, 0.34), (-0.34, 0.24), (-0.3, 0.12)]
    crust, crumb = rgb("8A4F20"), rgb("D99E50")
    for i, (x, z, a) in enumerate(((-0.78, -0.3, 60), (-0.7, -0.1, 40))):
        s.add(spin(prism(toast, 0.05, 0.03), 0, a, 8, (x + 0.1, 0.17 + 0.09 * i, z)), Skin(lambda px, py, pz: mix(crumb, crust, fine(px, py, pz, 7) * 0.9), 15, 0.08))
    s.add(egg(0.55, 0.05, 0.18, 0.5, 0.13, 0.46), Skin("B4481A", 50, 0.3))
    heap(s, 32, 5, 0.44, 0.1, 0.1, 0.055, [Skin("D9762E", 50, 0.35), Skin("C25E22", 50, 0.35)], 0.55, 0.18)
    for i in range(2): s.add(spin(bent(egg(0, 0, 0, 0.42, 0.055, 0.12), 0.25), 0, 35, 0, (0.42 + 0.16 * i, 0.13, -0.55 + 0.17 * i)), Skin(speckled("8E2F1A", "D98A62", 5, 0.6, 0.15), 40, 0.35))
    return s
def tubes(s, n, seed, r, y, h, skin, size=0.065):
    for i, (x, z, q) in enumerate(spots(n, seed, r)):
        s.add(spin(bent(rod((-0.16, 0, 0), (0.16, 0, 0), size), 1.6), 60 * q, 360 * q, 25 * q, (x, y + h * (1 - (x * x + z * z) / (r * r)) + 0.05 * q, z)), skin)
@good
def mac_cheese():
    s = Scene(32, 25)
    bowl(s, 1.0, 0.6, Skin("2F6F96", 60, 0.4))
    skin = Skin(speckled("F3A81F", "FBCB55", 5, 0.5, 0.4), 50, 0.35, 0.5)
    s.add(egg(0, 0.5, 0, 0.9, 0.18, 0.9), Skin("E8961A", 50, 0.3)), tubes(s, 46, 1, 0.78, 0.57, 0.2, skin)
    return s
@good
def cheese_pasta():
    s = Scene(34, 25)
    tray = without(box(0, 0.22, 0, 1.15, 0.24, 0.78, 0.12), box(0, 0.36, 0, 1.06, 0.3, 0.69, 0.1))
    s.add(tray, Skin("23272B", 50, 0.35)).add(without(box(0, 0.45, 0, 1.2, 0.025, 0.83, 0.02), box(0, 0.45, 0, 1.06, 0.2, 0.69, 0.1)), Skin("30363B", 50, 0.35))
    s.add(box(0, 0.3, 0, 1.05, 0.09, 0.68, 0.05), Skin("F0D9A0", 40, 0.25))
    skin = Skin(speckled("F4DFA2", "E8B24A", 4, 0.6, 0.3), 50, 0.3, 0.5)
    for i in range(40):
        x, z, q = -0.88 + 0.25 * (i % 8), -0.5 + 0.25 * (i // 8), _h(i, 7, 7)
        s.add(spin(rod((-0.13, 0, 0), (0.13, 0, 0), 0.075), 0, 360 * q, 20 * q, (x + 0.08 * q, 0.42 + 0.06 * q, z)), skin)
    green(s, 0.2, 0.55, 0.1)
    return s


# ---- from the hand -----------------------------------------------------------------------------------------------------------------
@good
def fries():
    s = Scene(14, 25)
    carton = Skin(lambda x, y, z, a=rgb("C8302A"), b=rgb("F3EFE6"): b if abs(x * 4.5 % 1 - 0.5) < 0.2 else a, 25, 0.15)
    shell = turned([(0.38, 0), (0.62, 1.1), (0.58, 1.1), (0.34, 0.05), (0, 0.05), (0, 0)], 0.01)
    f, b = shell
    s.add(((lambda x, y, z: f(x, y - 0.25 * max(0.0, z + 0.1), z * 1.7) * 0.6), b), carton)
    for i in range(34):
        x, z, q = -0.42 + 0.84 * (i % 12) / 11, (-0.2, 0.0, 0.17)[i // 12], _h(i, 5, 9)
        top = 1.5 + 0.45 * q - 0.35 * abs(x)
        s.add(spin(box(0, 0, 0, 0.05, 0.42, 0.05, 0.012), 8 * (q - 0.5), 60 * q, -16 * x - 10 * (q - 0.5), (x * 1.05, top - 0.42, z * 0.7)), Skin(speckled("F2BE4C", "D8942A", 5, 0.6, 0.3), 25, 0.15, 0.4))
    return s
@good
def onion_rings():
    s = Scene(38, 20)
    skin = Skin(speckled("D88A2E", "A85A16", 7, 0.55, 0.3), 20, 0.12, 0.35)
    for x, y, z, r, ax, az in ((-0.62, 0.14, 0.1, 0.44, 0, 0), (0.62, 0.14, 0.1, 0.44, 0, 0), (0.0, 0.42, 0.02, 0.44, 0, 0), (0.0, 0.69, 0.0, 0.36, 6, 8)):
        f, (a, b, c, q) = ring(0, 0, 0, r, 0.125)
        s.add(spin(rough(((lambda x, y, z, f=f: f(x, y * 0.8, z)), (a, b, c, q + 0.04)), 0.028, 8), ax, 0, az, (x, y, z)), skin)
    return s
@good
def nuggets():
    s = Scene(28, 20)
    skin = Skin(speckled("DB9436", "B06A1E", 8, 0.55, 0.3), 18, 0.1, 0.35)
    for i, (x, y, z) in enumerate(((-0.72, 0.17, 0.2), (0.0, 0.17, 0.42), (0.74, 0.17, 0.2), (-0.35, 0.17, -0.4), (0.42, 0.17, -0.42), (-0.32, 0.48, 0.08), (0.4, 0.48, 0.05), (0.03, 0.78, -0.05))):
        s.add(spin(rough(melt(0.15, egg(-0.12, 0, 0, 0.3, 0.17, 0.25), egg(0.14, 0, 0.04, 0.26, 0.16, 0.27)), 0.03, 8), 8 * (i % 3), 53 * i, 7 * (i % 2), (x, y, z)), skin)
    s.add(turned([(0, 0), (0.24, 0), (0.33, 0.26), (0.3, 0.26), (0.22, 0.05), (0, 0.05)], 0.01, 1.35, 0.55), WHITE).add(disc(1.35, 0.2, 0.55, 0.28, 0.02), Skin("B3301A", 60, 0.4))
    return s
@good
def corn():
    s = Scene(28, 15)
    a, b, c = rgb("F7C93A"), rgb("E09A1C"), rgb("5A2C0C")
    def cob(x, y, z):
        r = 0.34 * (1 - 0.55 * max(0.0, x - 0.1) ** 2) if x > 0.1 else 0.34
        q = sqrt(y * y + z * z)
        k = math.atan2(z, y) / math.pi * 8
        bump = 0.032 * abs(cos(k * math.pi)) ** 0.7 * abs(cos((x * 7.5 + 0.5 * (math.floor(k + 0.5) % 2)) * math.pi)) ** 0.6
        return max((q - r + 0.035 - bump) * 0.7, abs(x) - 1.15)
    def paint(x, y, z):
        burnt = fine(x * 1.0, y, z, 3.2)
        return mix(mix(a, b, noise(x * 7, y * 7, z * 7)), c, (burnt - 0.63) * 6)
    s.add(spin((cob, (0, 0, 0, 1.25)), 0, 0, 12), Skin(paint, 50, 0.4, 0.4))
    for i, w in enumerate((-40, -5, 30, 70)):
        s.add(spin(bent(egg(-0.42, 0, 0, 0.5, 0.03, 0.2), 0.3), w, 8 * (i - 1.5), 12, (-0.98, -0.22 + 0.03 * i, 0.02 * i)), Skin(speckled("8FB850", "5E8A34", 6), 20, 0.12, 0.5))
    return s
@good
def key_lime_pie():
    s = Scene(28, 150)
    wedge = lambda r, cut: [(0.0, -0.95 + cut)] + [(r * sin(math.radians(a)), -0.95 + r * cos(math.radians(a))) for a in range(-24, 25, 6)]
    def slab(r, low, high): return spin(prism(wedge(r, 0), (high - low) / 2, 0.02), at=(0, (low + high) / 2, 0))
    s.add(slab(1.75, 0, 0.12), Skin(speckled("B0702E", "D29A50", 12), 12, 0.06))
    s.add(slab(1.68, 0.12, 0.52), Skin("DDE08A", 45, 0.25, 0.7))
    outer = without(within(slab(1.85, 0, 0.62), ball(0, 0, 0, 5)), disc(0, 0.5, -0.95, 1.67, 1.2))
    s.add(rough(outer, 0.02, 9), Skin(speckled("B0702E", "D29A50", 12), 12, 0.06))
    x, z, r = 0, 0.42, 0.2
    s.add(turned([(0, 0.5), (r * 1.3, 0.52), (r * 1.1, 0.64), (r * 0.8, 0.66), (r * 0.7, 0.78), (r * 0.3, 0.82), (0, 0.95)], 0.02, x, z), Skin("FBF8F0", 20, 0.12, 0.6))
    slice_of(s, "B5D65A", "4E9430", 0.02, 0.86, 0.12, 0.24, 10)
    return s
@good
def cake():
    s = Scene(26, 150)
    wedge = [(0.0, -0.95)] + [(1.75 * sin(math.radians(a)), -0.95 + 1.75 * cos(math.radians(a))) for a in range(-23, 24, 5)]
    def slab(low, high): return spin(prism(wedge, (high - low) / 2, 0.02), 0, 0, 0, (0, (low + high) / 2, 0))
    s.add(turned([(0, -0.12), (0.8, -0.12), (1.3, -0.02), (1.3, 0.02), (0.82, -0.07), (0, -0.07)], 0.012), CHINA)
    for i, y in enumerate((0.0, 0.36, 0.72)):
        s.add(rough(slab(y, y + 0.27), 0.008, 16), Skin(speckled("6A3416", "4E230E", 14), 12, 0.06))
        s.add(slab(y + 0.26, y + 0.37), Skin("F6E6D2", 25, 0.15, 0.6))
    s.add(slab(1.06, 1.16), Skin("4A1E0E", 70, 0.5))
    s.add(turned([(0, 1.14), (0.24, 1.16), (0.2, 1.28), (0.1, 1.36), (0, 1.42)], 0.02, 0, 0.45), Skin("FBF8F0", 20, 0.12, 0.6)).add(ball(0, 1.5, 0.45, 0.14), Skin("B3122A", 70, 0.7))
    return s
@good
def pasta():
    s = Scene(34, 20)
    skin = Skin(speckled("EFC25E", "DFA63C", 6, 0.55, 0.4), 40, 0.25, 0.45)
    ribs = lambda x, y, z: (max(abs(sqrt(y * y + z * z) - 0.115 - 0.008 * cos(math.atan2(z, y) * 14)) - 0.022, abs(x + 0.8 * y) - 0.34) * 0.75)
    for i, (x, z, q) in enumerate(spots(26, 6, 0.95)):
        s.add(spin((ribs, (0, 0, 0, 0.5)), 90 * q, 360 * _h(i, 2, 2), 14 * q - 7, (x * 1.15, 0.12 + 0.42 * (1 - x * x - z * z) + 0.1 * q, z)), skin)
    return s
@good
def muffin():
    s = Scene(20, 25)
    def paper(x, y, z):
        q = sqrt(x * x + z * z)
        return max((q - 0.52 - 0.24 * y - 0.022 * cos(math.atan2(z, x) * 26)) * 0.8, abs(y - 0.35) - 0.35)
    s.add((paper, (0, 0.35, 0, 0.95)), Skin("E9DDC2", 12, 0.06))
    s.add(rough(melt(0.12, egg(0, 0.8, 0, 0.84, 0.32, 0.84), egg(0, 0.95, 0, 0.62, 0.34, 0.62)), 0.045, 5), Skin(speckled("DDA050", "A8662A", 5, 0.62, 0.35), 15, 0.08, 0.35))
    for x, z, q in spots(12, 3, 0.66): s.add(egg(x, 0.96 + 0.3 * (1 - (x * x + z * z) / 0.5), z, 0.09, 0.08, 0.09), Skin("2C2A5C", 40, 0.3))
    return s
@good
def pastelito():
    s = Scene(28, 25)
    a, b = rgb("DE9A3E"), rgb("F2CB7C")
    flake = lambda x, y, z: mix(a, b, 0.5 + 0.5 * sin(y * 70) if abs(y) < 0.13 else fine(x, y, z, 5))
    for i in range(5): s.add(spin(rough(box(0, 0, 0, 0.92 - 0.03 * abs(i - 2), 0.05, 0.66 - 0.03 * abs(i - 2), 0.04), 0.015, 6), 0, 1.5 * (i % 3), 0, (0, 0.09 * i, 0)), Skin(lambda x, y, z: mix(a, b, fine(x, y * 3, z, 5)), 50, 0.35, 0.35))
    for z in (-0.3, 0.0, 0.3): s.add(egg(0, 0.4, z, 0.52, 0.04, 0.055), Skin("A81E2A", 80, 0.6))
    for x, z, q in spots(34, 8, 0.62): s.add(ball(x * 1.25, 0.425, z * 0.9, 0.012), Skin("FFFFFF", 50, 0.6))
    s.add(egg(0.0, 0.17, 0.66, 0.72, 0.045, 0.06), Skin("B4222E", 80, 0.6))
    return s
@good
def candies():
    s = Scene(28, 15)
    for x, y, z, a, col in ((-0.62, 0.2, 0.25, 15, "EE7FA8"), (0.58, 0.2, 0.32, -28, "6EC0DC"), (0.02, 0.2, -0.42, 8, "F4C84A"), (0.0, 0.52, 0.02, -12, "8ED08A")):
        tone, pale = rgb(col), rgb("FFF7EE")
        c, k = cos(math.radians(a)), sin(math.radians(a))
        paint = lambda px, py, pz, x=x, z=z, c=c, k=k, t=tone: pale if abs((((px - x) * c - (pz - z) * k) * 5) % 1 - 0.5) < 0.18 else t
        s.add(spin(rod((-0.17, 0, 0), (0.17, 0, 0), 0.18), 0, a, 0, (x, y, z)), Skin(paint, 60, 0.45, 0.4))
        for side in (-1, 1): s.add(spin(spin(turned([(0, 0), (0.035, 0), (0.18, 0.22), (0.15, 0.22), (0, 0.05)], 0.01), 0, 0, 90 * side, (-side * 0.33, 0, 0)), 0, a, 0, (x, y, z)), Skin(col, 50, 0.4, 0.5))
    return s


# ---- packs -------------------------------------------------------------------------------------------------------------------------
def pouch(col, band, pic, pitch=12, yaw=22):
    """A bag that stands: closed above and below, round in the middle."""
    s = Scene(pitch, yaw)
    a, b = rgb(col), rgb(band)
    def bag(x, y, z):
        t = max(0.0, 1 - (y / 1.02) ** 2)
        side = 0.7 - 0.05 * t + 0.012 * sin(y * 11)
        deep = 0.025 + 0.27 * t ** 0.6 * max(0.05, 1 - (x / 0.78) ** 2) ** 0.7
        fold = 0.012 * sin(x * 13 + 3 * noise(x * 3, y * 3, 0)) * (abs(y) ** 3)
        return max(abs(x) - side, abs(y) - 1.0, abs(z + fold) - deep) * 0.55
    s.add((bag, (0, 0, 0, 1.28)), Skin(lambda x, y, z: b if abs(y) > 0.88 or -0.5 < y < -0.32 else a, 35, 0.35, 0.35))
    pic(s)
    return s
@good
def peanuts():
    def pic(s):
        for x, y, z, a in ((-0.16, 0.22, 0.31, 35), (0.17, 0.05, 0.31, -40)):
            s.add(spin(rough(melt(0.12, egg(-0.14, 0, 0, 0.17, 0.12, 0.08), egg(0.14, 0, 0, 0.16, 0.115, 0.08)), 0.008, 14), 0, 0, a, (x, y, z)), Skin(speckled("D9A860", "B07E3C", 12), 15, 0.1))
    return pouch("2F6E4E", "E9C24A", pic)
@good
def energy_bar():
    s = Scene(34, 24)
    a, b, c = rgb("E9772A"), rgb("F6E9CC"), rgb("7A2E14")
    def wrap(x, y, z):
        t = max(0.0, 1 - (abs(x) / 1.12) ** 7)
        return max(abs(x) - 1.35, abs(z) - 0.36 - 0.012 * sin(x * 60) * (abs(x) > 1.13), abs(y + 0.01 * sin(x * 21) * (1 - t)) - 0.02 - 0.16 * t * max(0.05, 1 - (z / 0.42) ** 4) ** 0.5) * 0.6
    s.add((wrap, (0, 0, 0, 1.45)), Skin(lambda x, y, z: c if abs(x) > 1.13 else b if abs(x + z * 0.5 - 0.1) < 0.16 or abs(x + z * 0.5 - 0.5) < 0.06 else a, 45, 0.45, 0.3))
    return s


# ---- for the kitchen ---------------------------------------------------------------------------------------------------------------
@good
def raw_meat():
    s = Scene(38, 25)
    red, fat = rgb("B02A2A"), rgb("F0D6CC")
    def cut(x, y, z):
        q = sqrt((x / 1.05) ** 2 + (z / 0.78) ** 2) + 0.12 * (noise(x * 2.2, 1, z * 2.2) - 0.5)
        return max((q - 1) * 0.6, abs(y) - 0.19 + 0.25 * max(0.0, q - 0.8)) * 0.8
    def paint(x, y, z):
        q = sqrt((x / 1.05) ** 2 + (z / 0.78) ** 2) + 0.12 * (noise(x * 2.2, 1, z * 2.2) - 0.5)
        vein = abs(noise(x * 3.1, y * 2, z * 3.1) - 0.5)
        return mix(fat, red, max(min((0.9 - q) * 14, vein * 22), 0.0))
    s.add((cut, (0, 0, 0, 1.25)), Skin(paint, 50, 0.4, 0.4))
    s.add(within(spin(ring(0, 0, 0, 0.13, 0.05), 0, 0, 0, (0.52, 0.17, -0.12)), ball(0.5, 0.2, -0.1, 1)), Skin("F3EBDC", 40, 0.3))
    return s
@good
def pork():
    s = Scene(38, 25)
    pink, fat = rgb("DE8480"), rgb("F6E6DC")
    outline = lambda x, z: melt(0.35, egg(-0.2, 0, 0.0, 0.75, 1, 0.58), egg(0.55, 0, -0.35, 0.45, 1, 0.32))[0](x, 0, z)
    s.add(((lambda x, y, z: max(outline(x, z), abs(y) - 0.16) * 0.7), (0, 0, 0, 1.4)), Skin(lambda x, y, z: mix(fat, pink, max(0.0, min((-outline(x, z) - 0.08) * 12, abs(noise(x * 2.6, 3, z * 2.6) - 0.5) * 26))), 45, 0.35, 0.45))
    s.add(rod((0.75, 0.02, -0.45), (1.25, 0.05, -0.72), 0.09, 0.11), Skin("F0E6D2", 40, 0.3))
    return s
@good
def tomato():
    s = Scene(24, 25)
    def body(x, y, z):
        q = sqrt(x * x + z * z)
        return (sqrt(q * q + (y * 1.22) ** 2) - 0.85 - 0.028 * cos(math.atan2(z, x) * 5) * min(1.0, q * 2) + 0.16 * math.exp(-(q / 0.2) ** 2) * (y > 0)) * 0.75
    s.add((body, (0, 0, 0, 0.95)), Skin("D22A1A", 70, 0.55, 0.35))
    for i in range(5): s.add(spin(spin(bent(egg(0.24, 0, 0, 0.27, 0.025, 0.075), -0.35), 0, 72 * i, 0), 0, 0, 0, (0, 0.65, 0)), Skin("3E7F2C", 25, 0.15))
    s.add(rod((0, 0.6, 0), (0.05, 0.9, 0.02), 0.05, 0.04), Skin("4E8A34"))
    return s
@good
def onions():
    s = Scene(20, 20)
    a, b = rgb("C8802E"), rgb("8E4E16")
    for x, z, k, turn in ((-0.5, 0, 1.0, 0), (0.62, 0.25, 0.86, 1.3)):
        side = [(0.68 * cos(w), 0.6 * sin(w)) for w in (math.radians(a) for a in range(-80, 61, 10))]
        side += [(0.34 * (1 - t) ** 2 + 0.07, 0.52 + 0.5 * t) for t in (0.12, 0.25, 0.4, 0.6, 0.8, 1.0)]
        body = turned([(0, -0.6 * k)] + [(a * k, b * k) for a, b in side] + [(0, 1.02 * k)], 0.02, x, z)
        s.add(body, Skin(lambda px, py, pz, x=x, z=z, t=turn: mix(a, b, 0.3 + 0.3 * sin((math.atan2(pz - z, px - x) + t) * 19 + 3 * noise(px * 3, py * 3, pz * 3)) + 0.5 * max(0.0, py - 0.3)), 40, 0.4, 0.35))
        s.add(rough(egg(x, -0.62 * k, z, 0.1, 0.05, 0.1), 0.02, 20), Skin("D8C8A0", 10, 0.05))
    return s
@good
def potatoes():
    s = Scene(24, 20)
    skin = Skin(speckled("C99A58", "8E6430", 9, 0.66, 0.12), 20, 0.1, 0.35)
    for x, y, z, a, k in ((-0.55, 0, 0.1, 25, 1.0), (0.58, -0.04, 0.2, -30, 0.92), (0.05, 0.02, -0.62, 80, 0.95), (0.03, 0.5, -0.1, 8, 0.86)):
        s.add(spin(rough(melt(0.2, egg(-0.12 * k, 0, 0, 0.46 * k, 0.33 * k, 0.36 * k), egg(0.2 * k, 0.03, 0.02, 0.4 * k, 0.32 * k, 0.34 * k)), 0.022, 4), 0, a, 0, (x, y, z)), skin)
    return s
@good
def peppers():
    s = Scene(22, 20)
    for x, z, col, turn in ((-0.52, 0, "CC2418", 0.3), (0.62, 0.15, "F0B018", 1.1)):
        def body(px, py, pz, x=x, z=z, turn=turn):
            px, pz = px - x, pz - z
            q = sqrt(px * px + pz * pz)
            r = 0.52 * (1 - 0.16 * max(0.0, -py) ** 1.2) + 0.055 * cos((math.atan2(pz, px) + turn) * 4) * min(1.0, q * 2.5)
            b = abs(py) - 0.6 + 0.16 * math.exp(-(q / 0.22) ** 2)
            u, v = max(q - r + 0.24, 0.0), max(b + 0.24, 0.0)
            return (sqrt(u * u + v * v) - 0.24 + min(max(q - r + 0.24, b + 0.24), 0.0)) * 0.7
        s.add((body, (x, 0, z, 0.9)), Skin(col, 70, 0.6, 0.35))
        s.add(melt(0.06, disc(x, 0.5, z, 0.16, 0.04), rod((x, 0.5, z), (x + 0.08, 0.85, z), 0.06, 0.075)), Skin("3E8030", 30, 0.2))
    return s
@good
def shrimp():
    s = Scene(40, 10)
    a, b = rgb("F28A5C"), rgb("FBD3B8")
    for cx, cz, turn, k in ((-0.55, 0.05, 20, 1.0), (0.62, 0.2, -70, 0.92)):
        parts = []
        for i in range(17):
            w = math.radians(turn + 250 * i / 16)
            r, q = 0.48 * k, (0.25 - 0.0088 * i) * k
            parts.append(egg(cx + r * cos(w), 0, cz + r * sin(w), q, q, q))
        s.add(melt(0.04, *parts), Skin(lambda x, y, z, cx=cx, cz=cz, turn=turn: mix(b, a, 0.5 + 0.5 * sin(((math.degrees(math.atan2(z - cz, x - cx)) - turn) % 360) / 250 * 8 * 2 * math.pi)), 50, 0.4, 0.5))
        w = math.radians(turn + 252)
        for q in (-24, 0, 24): s.add(spin(egg(0.2, 0, 0, 0.2, 0.03, 0.075), 0, -(turn + 252 + 90 + q), 0, (cx + 0.48 * k * cos(w), 0, cz + 0.48 * k * sin(w))), Skin("E8623A", 50, 0.4))
    return s
@good
def tortillas():
    s = Scene(30, 20)
    a, b, c = rgb("F0D9A6"), rgb("E3BE7C"), rgb("9A5E28")
    paint = lambda x, y, z: mix(mix(a, b, noise(x * 5, y * 40, z * 5)), c, (fine(x, y * 0.2, z, 3.4) - 0.66) * 7) if y > 0.42 else mix(a, b, 0.5 + 0.5 * sin(y * 85))
    for i in range(7): s.add(rough(disc(0.03 * sin(i * 2.3), 0.07 * i, 0.03 * cos(i * 1.7), 1.05, 0.034, 0.03), 0.014, 4), Skin(paint, 15, 0.06, 0.45))
    return s


# ---- things ------------------------------------------------------------------------------------------------------------------------
@good
def splint():
    s = Scene(34, 28)
    s.add(spin(bent(box(0, 0, 0, 1.3, 0.06, 0.3, 0.05), 0.03), 0, 0, 0), Skin("E8963C", 25, 0.15)).add(spin(box(0, -0.13, 0, 1.3, 0.07, 0.32, 0.06), 0, 0, 0), Skin("3F74A6", 20, 0.1))
    a, b = rgb("F4F1E8"), rgb("D8D2C2")
    for x in (-0.8, 0.05, 0.85): s.add(box(x, -0.04, 0, 0.17, 0.2, 0.39, 0.08), Skin(lambda px, py, pz: mix(b, a, 0.5 + 0.5 * sin((px + pz) * 60) * sin((px - pz) * 60)), 10, 0.05, 0.4))
    return s
@good
def propane():
    s = Scene(18, 25)
    skin = Skin("E4E6E4", 45, 0.35)
    s.add(melt(0.1, disc(0, 0.62, 0, 0.66, 0.5, 0.3), egg(0, 1.0, 0, 0.62, 0.28, 0.62)), skin).add(turned([(0.44, 0), (0.5, 0), (0.5, 0.2), (0.44, 0.2)], 0.01), skin)
    s.add(without(turned([(0.38, 1.2), (0.42, 1.2), (0.42, 1.72), (0.38, 1.72)], 0.015), box(0, 1.5, 0.42, 0.24, 0.14, 0.3, 0.05), box(0, 1.5, -0.42, 0.24, 0.14, 0.3, 0.05)), skin)
    s.add(melt(0.04, disc(0, 1.36, 0, 0.09, 0.14), rod((0, 1.42, 0), (0.2, 1.42, 0.08), 0.055)), Skin("C9A24A", 40, 0.7, metal=True)).add(disc(0, 1.56, 0, 0.14, 0.05), Skin("3A4A9A", 30, 0.25))
    s.add(turned([(0, 0.52), (0.678, 0.52), (0.678, 0.66), (0, 0.66)], 0.003), Skin("D8432E", 30, 0.2))
    return s
def paint_tin(col):
    s = Scene(26, 25)
    s.add(disc(0, 0.6, 0, 0.62, 0.6, 0.03), STEEL)
    a, b = rgb("F0EFEA"), rgb(col)
    s.add(turned([(0, 0.1), (0.635, 0.1), (0.635, 1.08), (0, 1.08)], 0.002), Skin(lambda x, y, z: b if y < 0.72 else a, 35, 0.25))
    s.add(turned([(0.52, 1.18), (0.63, 1.18), (0.63, 1.25), (0.52, 1.25)], 0.015), STEEL).add(disc(0, 1.16, 0, 0.55, 0.02), Skin(col, 80, 0.6, 0.4))
    s.add(rough(melt(0.06, egg(0.28, 0.98, 0.57, 0.1, 0.24, 0.05), egg(0.1, 1.08, 0.61, 0.08, 0.14, 0.05)), 0.004, 8), Skin(col, 80, 0.6, 0.4))
    s.add(within(spin(ring(0, 0, 0, 0.68, 0.018), 62, 0, 0, (0, 1.02, 0)), box(0, 0.6, 0.6, 1, 1, 0.72)), STEEL)
    return s
@good
def paint_white(): return paint_tin("EDE8DA")
@good
def paint_gray(): return paint_tin("A9B0AE")
@good
def paint_blue(): return paint_tin("2A4BA8")
def coin(col, rust, shine):
    s = Scene(58, 20)
    a, b = rgb(col), rgb(rust)
    def relief(x, z):
        q, w = sqrt(x * x + z * z), math.atan2(z, x)
        bars = max(0.0, 1 - abs(x) / 0.09) + max(0.0, 1 - abs(z) / 0.09) if q < 0.5 else 0.0
        return 0.03 * min(1.0, bars) + 0.03 * (0.62 < q < 0.68) + 0.022 * (0.72 < q < 0.84 and (w * 6) % 1 < 0.55) + 0.02 * (0.2 < q < 0.42 and abs(sin(2 * w)) > 0.85)
    def body(x, y, z):
        q = sqrt(x * x + z * z)
        edge = q - 0.95 - 0.045 * noise(x * 2.3 + 5, 0, z * 2.3)
        return max(edge, abs(y) - 0.055 - relief(x, z)) * 0.45
    s.add((body, (0, 0, 0, 1.05)), Skin(lambda x, y, z: mix(a, b, (fine(x, y, z, 5) - 0.55) * 5), 30, shine, metal=True))
    return s
@good
def doubloon(): return coin("E6B040", "A8741E", 0.8)
@good
def doubloon_worn(): return coin("A88A48", "4E3A24", 0.35)
@good
def ring_diamond():
    s = Scene(20, 24)
    s.add(spin(ring(0, 0, 0, 0.62, 0.085), 90, 0, 0), GOLD)
    stone, pale, deep = [], rgb("F4FBFF"), rgb("7FA8C4")
    n = [_unit((cos(a) * 0.72, 0.72 if up else -0.98, sin(a) * 0.72)) for up in (True, False) for a in [k * math.pi / 4 + (0 if up else 0.39) for k in range(8)]]
    def cut(x, y, z):
        y -= 0.93
        return max(max(a * x + b * y + c * z for a, b, c in n) - 0.235, y - 0.14)
    s.add((cut, (0, 0.9, 0, 0.45)), Skin(lambda x, y, z: mix(deep, pale, 0.5 + 0.5 * sin(9 * x + 13 * y + 7 * z)), 90, 0.9, 0.7))
    for i in range(4): s.add(rod((0.09 * cos(i * 1.57 + 0.78), 0.66, 0.09 * sin(i * 1.57 + 0.78)), (0.27 * cos(i * 1.57 + 0.78), 1.02, 0.27 * sin(i * 1.57 + 0.78)), 0.025), GOLD)
    return s
def necklace(stone=None, thick=0.06):
    s = Scene(58, 0)
    n = 44
    for i in range(n):
        t = 2 * math.pi * i / n
        x, z = 0.95 * sin(t) * (1 - 0.12 * cos(t)), 0.78 * cos(t) + 0.12 * cos(2 * t)
        a = math.degrees(math.atan2(-(-0.78 * sin(t) - 0.24 * sin(2 * t)), 0.95 * cos(t) - 0.114 * cos(2 * t)))
        f, _b = ring(0, 0, 0, 0.062, 0.022)
        link = ((lambda px, py, pz, f=f: f(px * 0.68, py, pz) * 0.9), (0, 0, 0, 0.14))
        s.add(spin(link, 80 * (i % 2), a, 0, (x, 0, z)), GOLD)
    if stone:
        a, b = rgb(stone), rgb("F2E6FF")
        s.add(within(spin(melt(0.02, egg(0, 0, 0, 0.2, 0.13, 0.26)), 0, 0, 0, (0, 0.02, 1.2)), ball(0, 0, 1.2, 1)), Skin(lambda x, y, z: mix(a, b, max(0.0, sin(11 * x + 17 * z + 9 * y) - 0.4)), 90, 0.9, 0.6))
        s.add(((lambda x, y, z, f=ring(0, 0, 0, 1, 0.16)[0]: f(x / 0.23, y / 0.23, (z - 1.2) / 0.29) * 0.22), (0, 0, 1.2, 0.36)), GOLD)
    return s
@good
def chain_gold(): return necklace()
@good
def necklace_violet(): return necklace("7A3AB8")
@good
def credit_card():
    s = Scene(40, 28)
    a, b, c = rgb("22556E"), rgb("3F8FA0"), rgb("E8EDEE")
    def paint(x, y, z):
        if z > 0.28 and 0.36 < z < 0.44 and abs(x) < 0.85 and (x * 4.7) % 1 < 0.8 and (x * 23.5) % 1 < 0.6: return c
        if 0.54 < z < 0.6 and -0.85 < x < -0.2: return c
        return mix(a, b, (x * 0.4 + 0.5 - z * 0.5) + 0.12 * sin(x * 3 - z * 5))
    s.add(spin(prism([(-1.05, -0.6), (-0.98, -0.67), (0.98, -0.67), (1.05, -0.6), (1.05, 0.6), (0.98, 0.67), (-0.98, 0.67), (-1.05, 0.6)], 0.025, 0.012), 0, 0, 0), Skin(paint, 60, 0.4))
    s.add(box(-0.7, 0.025, -0.12, 0.16, 0.012, 0.12, 0.01), GOLD)
    return s


def _one(job):
    name, folder, scale = job
    draw(GOODS[name](), scale).save(pathlib.Path(folder) / f"good__{name}.png")
    return name

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=pathlib.Path)
    ap.add_argument("--only", default="")
    ap.add_argument("--scale", type=float, default=4, help="points of the drawing for each point of the tile, each way")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()
    if a.list or not a.out:
        print("\n".join(GOODS))
        return 0
    a.out.mkdir(parents=True, exist_ok=True)
    names = a.only.split(",") if a.only else list(GOODS)
    with futures.ProcessPoolExecutor(a.jobs) as pool:
        for name in pool.map(_one, [(n, str(a.out), a.scale) for n in names]): print(name, flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
