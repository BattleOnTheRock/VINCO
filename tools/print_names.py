"""Prints the names of a names pack onto a picture of the map.

    python -P -E tools/print_names.py --map map.png --cal map.json --names mapnames --lang de --out map-names.png
    python -P -E tools/print_names.py --test-map x0 y0 x1 y1 metres_per_pixel --data src-data --names mapnames --out sample.png

The picture has to be your own: nothing of the game comes with this script. --cal says which pixel shows which place (see
docs/map-names.md): {"points": [[x, y, px, py], ...]} with three or more places, or {"affine": [a, b, c, d, e, f]} with
px = a*x + b*y + c, py = d*x + e*y + f. --layer writes only the names on a see-through picture.
"""
import argparse
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageStat

COLUMNS = ["kind", "x", "y", "angle", "size", "name", "source", "room"]
KINDS = {"state", "county", "region", "town", "area", "district", "island", "nature", "water", "route", "street"}
# size class: up to how many metres per pixel it is shown, and its height in pixels
SHOWN = {1: 80.0, 2: 45.0, 3: 26.0, 4: 12.0, 5: 4.5, 6: 2.2}
HEIGHT = {1: 34, 2: 27, 3: 23, 4: 18, 5: 15, 6: 13}
WIDE = {"state", "county", "region"}  # spaced capitals
FOLLOWS = {"street", "water"}  # turned with the street or the river, and only where the stretch is long enough
FONTS = {"bold": "segoeuib.ttf", "semi": "seguisb.ttf", "italic": "seguisbi.ttf"}
LOOK = {  # ink on a light and on a dark map
    "water": ("italic", (44, 96, 140), (150, 205, 240)), "nature": ("italic", (60, 100, 62), (170, 215, 165)),
    "island": ("semi", (70, 74, 82), (225, 228, 232)), "street": ("semi", (52, 56, 64), (236, 238, 242)),
    "route": ("bold", (255, 255, 255), (255, 255, 255)),
}
PLAIN = ("bold", (28, 31, 38), (250, 250, 252))


# ---- packs --------------------------------------------------------------------------------------------------------------
def read_pack(path, say=print):
    """Rows of one file. A bad line is reported and left out; the rest still works."""
    rows, head = [], None
    for n, line in enumerate(Path(path).read_text(encoding="utf-8-sig").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        cells = line.split("\t")
        if head is None:
            head = [c.strip() for c in cells]
            if not {"kind", "x", "y", "name"} <= set(head):
                raise ValueError(f"{path}: line {n}: the first line needs the columns kind, x, y and name")
            continue
        r = dict(zip(head, (c.strip() for c in cells)))
        try:
            row = {"kind": r["kind"], "name": r["name"], "x": float(r["x"]), "y": float(r["y"]), "angle": float(r.get("angle") or 0),
                   "size": int(r.get("size") or 5), "room": float(r.get("room") or 0),
                   "text": {k[5:]: v for k, v in r.items() if k.startswith("name_") and v}, "off": r["name"].startswith("-")}
            if row["kind"] not in KINDS or not row["name"] or not 1 <= row["size"] <= 6 or not all(
                    math.isfinite(row[k]) and abs(row[k]) < 40000 for k in ("x", "y", "angle", "room")):
                raise ValueError
        except (KeyError, ValueError):
            say(f"{path}: line {n} left out: {line[:60]}")
            continue
        rows.append(row)
    return rows


def read_packs(where, say=print):
    """All *.tsv of a folder by name (or one file). A later row replaces an earlier one of the same kind and name; a name
    with a - in front takes the name away."""
    where = Path(where)
    out = {}
    for f in sorted(where.glob("*.tsv")) if where.is_dir() else [where]:
        mine = {}
        for r in read_pack(f, say):
            mine.setdefault((r["kind"], r["name"].lstrip("-")), []).append(r)
        for key, rows in mine.items():
            out[key] = [r for r in rows if not r["off"]]
    return [r for rows in out.values() for r in rows]


# ---- calibration --------------------------------------------------------------------------------------------------------
def fit(points):
    """Least squares of px = a*x + b*y + c (and the same for py). Returns the six numbers and the largest error in pixels."""
    if len(points) < 3:
        raise ValueError("calibration: three places or more")
    n = len(points)
    mx, my = sum(p[0] for p in points) / n, sum(p[1] for p in points) / n
    sxx = sum((p[0] - mx) ** 2 for p in points)
    syy = sum((p[1] - my) ** 2 for p in points)
    sxy = sum((p[0] - mx) * (p[1] - my) for p in points)
    det = sxx * syy - sxy * sxy
    if det < 1e-4 * max(sxx, syy) ** 2:
        raise ValueError("calibration: the places lie on one line, take one further to the side")
    out = []
    for k in (2, 3):
        mk = sum(p[k] for p in points) / n
        sx = sum((p[0] - mx) * (p[k] - mk) for p in points)
        sy = sum((p[1] - my) * (p[k] - mk) for p in points)
        a, b = (sx * syy - sy * sxy) / det, (sy * sxx - sx * sxy) / det
        out += [a, b, mk - a * mx - b * my]
    worst = max(math.hypot(out[0] * x + out[1] * y + out[2] - px, out[3] * x + out[4] * y + out[5] - py) for x, y, px, py in points)
    return out, worst


def calibration(d):
    if "affine" in d:
        return [float(v) for v in d["affine"]]
    m, worst = fit(d["points"])
    print(f"calibration: {len(d['points'])} places, off by at most {worst:.2f} px")
    if worst > d.get("most_error_px", 6):
        raise SystemExit("calibration: one of the places is wrong, or the picture is not a plain view from above")
    return m


def to_pixel(m, x, y):
    return m[0] * x + m[1] * y + m[2], m[3] * x + m[4] * y + m[5]


def metres_per_pixel(m):
    return 1 / math.sqrt(abs(m[0] * m[4] - m[1] * m[3]))


def screen_angle(m, deg):
    """The angle on the picture (clockwise, y down) of a direction on the ground, never upside down."""
    x, y = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    a = math.degrees(math.atan2(m[3] * x + m[4] * y, m[0] * x + m[1] * y))
    return a - 180 if a > 90 else a + 180 if a <= -90 else a


# ---- layout -------------------------------------------------------------------------------------------------------------
def box(cx, cy, w, h, deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [(cx + x * c - y * s, cy + x * s + y * c) for x, y in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2))]


def cross(a, b):
    """True if two turned boxes touch (separating axes)."""
    for q in (a, b):
        for i in (0, 1):
            nx, ny = q[i + 1][1] - q[i][1], q[i][0] - q[i + 1][0]
            pa, pb = [x * nx + y * ny for x, y in a], [x * nx + y * ny for x, y in b]
            if max(pa) < min(pb) or max(pb) < min(pa):
                return False
    return True


class Type:
    def __init__(self, scale, folder="C:/Windows/Fonts"):
        self.scale, self.folder, self.cache = scale, folder, {}

    def font(self, style, px):
        key = style, round(px)
        if key not in self.cache:
            self.cache[key] = ImageFont.truetype(str(Path(self.folder) / FONTS[style]), key[1])
        return self.cache[key]

    def words(self, row, lang):
        t = row["text"].get(lang) or row["name"]
        return t.upper() if row["kind"] in WIDE else t

    def measure(self, row, text):
        px = HEIGHT[row["size"]] * self.scale
        f = self.font(LOOK.get(row["kind"], PLAIN)[0], px)
        return f.getlength(text) + (len(text) - 1) * self.gap(row, px), px

    @staticmethod
    def gap(row, px):
        return px * 0.35 if row["kind"] in WIDE else px * 0.12 if row["size"] <= 3 and row["kind"] == "water" else 0


def layout(rows, m, size, lang, kind_type, all_sizes=False):
    """Which names are shown where: big ones first, nothing on top of something else."""
    mpp = metres_per_pixel(m)
    out, grid = [], {}
    rank = {"route": 1, "street": 2}
    for r in sorted(rows, key=lambda r: (r["size"], rank.get(r["kind"], 0), -r["room"], r["name"])):
        if not all_sizes and (mpp > SHOWN[r["size"]] or (r["kind"] in WIDE and mpp < 3)):
            continue  # too far away for it, or so close that the name of a county says nothing
        text = kind_type.words(r, lang)
        w, h = kind_type.measure(r, text)
        turned = r["kind"] == "street" or (r["kind"] in FOLLOWS and r["angle"] != 0)  # a bay stays level
        if turned and r["room"] and w * mpp > r["room"] * 1.4:
            continue  # longer than the straight piece of the street
        x, y = to_pixel(m, r["x"], r["y"])
        deg = screen_angle(m, r["angle"]) if turned else 0
        pad = 6 * kind_type.scale
        q = box(x, y, w + pad * 2, h * 1.15 + pad, deg)
        xs, ys = [p[0] for p in q], [p[1] for p in q]
        if min(xs) < 0 or min(ys) < 0 or max(xs) > size[0] or max(ys) > size[1]:
            continue
        cells = [(i, j) for i in range(int(min(xs)) // 200, int(max(xs)) // 200 + 1) for j in range(int(min(ys)) // 200, int(max(ys)) // 200 + 1)]
        if any(cross(q, o) for c in cells for o in grid.get(c, ())):
            continue
        near = 260 * kind_type.scale  # the same street or motorway not twice side by side
        if any(o["name"] == r["name"] and math.hypot(o["px"] - x, o["py"] - y) < near for o in out):
            continue
        for c in cells:
            grid.setdefault(c, []).append(q)
        out.append({**r, "shown": text, "px": x, "py": y, "w": w, "h": h, "deg": deg, "box": q})
    return out


# ---- drawing ------------------------------------------------------------------------------------------------------------
def draw(base, placed, t, layer_only=False, halo=0.9):
    layer = Image.new("RGBA", base.size, (0, 0, 0, 0))
    grey = base.convert("L")
    SS = 3  # drawn three times as large, then turned and made small: clean edges at every angle
    for p in placed:
        style, light, dark = LOOK.get(p["kind"], PLAIN)
        x0, y0 = min(q[0] for q in p["box"]), min(q[1] for q in p["box"])
        x1, y1 = max(q[0] for q in p["box"]), max(q[1] for q in p["box"])
        on_dark = ImageStat.Stat(grey.crop((int(x0), int(y0), max(int(x1), int(x0) + 1), max(int(y1), int(y0) + 1)))).mean[0] < 128
        ink = dark if on_dark else light
        px = p["h"] * SS
        f, gap = t.font(style, px), t.gap(p, px)
        edge = max(1, round(px * 0.13))
        w, h = math.ceil(p["w"] * SS + edge * 6 + px), math.ceil(px * 1.9)
        im = Image.new("RGBA", (w, h), (*((12, 14, 18) if on_dark else (255, 255, 255)), 0))
        d = ImageDraw.Draw(im)
        around = (12, 14, 18, round(255 * halo)) if on_dark else (255, 255, 255, round(255 * halo))
        x = (w - p["w"] * SS) / 2
        if p["kind"] == "route":  # a plain plate of our own
            d.rounded_rectangle((x - px * 0.45, h * 0.5 - px * 0.68, w - x + px * 0.45, h * 0.5 + px * 0.68), px * 0.28,
                                fill=(38, 84, 148, 255), outline=(255, 255, 255, 255), width=max(2, round(px * 0.09)))
            d.text((w / 2, h / 2), p["shown"], font=f, fill=(255, 255, 255, 255), anchor="mm")
        else:
            letters = [(p["shown"], x)] if not gap else []
            if gap:
                for c in p["shown"]:
                    letters.append((c, x))
                    x += f.getlength(c) + gap
            for c, cx in letters:
                d.text((cx, h / 2), c, font=f, fill=around, stroke_width=edge, stroke_fill=around, anchor="lm")
            for c, cx in letters:
                d.text((cx, h / 2), c, font=f, fill=(*ink, 255), anchor="lm")
        if abs(p["deg"]) > 0.05:
            im = im.rotate(-p["deg"], Image.BICUBIC, expand=True)
        im = im.resize((max(1, round(im.width / SS)), max(1, round(im.height / SS))), Image.LANCZOS)
        layer.alpha_composite(im, (max(0, round(p["px"] - im.width / 2)), max(0, round(p["py"] - im.height / 2))))
    return layer if layer_only else Image.alpha_composite(base.convert("RGBA"), layer).convert("RGB")


# ---- a neutral map to try it on: land, water and roads from open data, in colours of our own ----------------------------
def test_map(x0, y0, x1, y1, mpp, data, dark=False):
    m = [1 / mpp, 0, -x0 / mpp, 0, -1 / mpp, y1 / mpp]
    size = round((x1 - x0) / mpp), round((y1 - y0) / mpp)
    sea, ground, edge, road, big = ((24, 34, 46), (44, 48, 54), (60, 66, 74), (74, 80, 90), (112, 104, 78)) if dark else \
        ((176, 206, 226), (238, 236, 228), (214, 210, 198), (255, 255, 255), (246, 208, 130))
    raw = (Path(data) / "gtageo-terrain_10m.bin").read_bytes()
    land = Image.frombytes("L", (1500, 2000), bytes(255 if b else 0 for b in raw))
    part = land.crop((round((x0 + 11000) / 10), round((11000 - y1) / 10), round((x1 + 11000) / 10), round((11000 - y0) / 10)))
    out = Image.composite(Image.new("RGB", size, ground), Image.new("RGB", size, sea), part.resize(size, Image.BICUBIC).point(lambda v: 255 if v > 127 else 0))
    d = ImageDraw.Draw(out)
    j = json.loads((Path(data) / "gtageo-routes.json").read_text(encoding="utf-8"))
    nodes, width = j["roads"]["nodes"], {"highway": 22, "expressway": 18, "a": 13, "b": 9, "c": 8}
    for casing in (True, False):
        for cls in ("c", "b", "a", "expressway", "highway"):
            if width[cls] / mpp < 1 and cls in "cb" and mpp > 4:
                continue
            for w in j["roads"]["ways"]:
                if j["classes"][w[1]] == cls and not any(nodes[i][3] & 8 for i in w[0]):  # 8: a lane for boats
                    pts = [to_pixel(m, *nodes[i][:2]) for i in w[0]]
                    thick = max(1, round(width[cls] / mpp))
                    if casing and thick > 2:
                        d.line(pts, edge, thick + 2, "curve")
                    elif not casing:
                        d.line(pts, big if cls in ("highway", "expressway") else road, thick, "curve")
    return out, m


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--map"), a.add_argument("--cal"), a.add_argument("--names", required=True), a.add_argument("--out", required=True)
    a.add_argument("--lang", default="en"), a.add_argument("--scale", type=float, default=1.0), a.add_argument("--layer", action="store_true")
    a.add_argument("--kinds", help="only these, with commas"), a.add_argument("--test-map", nargs=5, type=float), a.add_argument("--data")
    a.add_argument("--dark", action="store_true"), a.add_argument("--all-sizes", action="store_true")
    o = a.parse_args()
    if o.test_map:
        base, m = test_map(*o.test_map, o.data, o.dark)
    else:
        base = Image.open(o.map)
        m = calibration(json.loads(Path(o.cal).read_text(encoding="utf-8")))
    rows = read_packs(o.names)
    if o.kinds:
        rows = [r for r in rows if r["kind"] in o.kinds.split(",")]
    t = Type(o.scale)
    placed = layout(rows, m, base.size, o.lang, t, o.all_sizes)
    draw(base, placed, t, o.layer).save(o.out)
    print(f"{o.out}: {base.width} x {base.height}, {metres_per_pixel(m):.2f} m per pixel, {len(placed)} of {len(rows)} names")


if __name__ == "__main__":
    main()
