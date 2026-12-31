#!/usr/bin/env python3
"""Add pictures to the thumbnail atlas, or exchange single ones, without rewriting the pages that stay as they are.

  python -I tools/append_thumbs.py --pictures <folder> [--replace <list>] [--atlas <folder built by build_thumb_atlas.py>] [--out <folder>]
  python -I tools/append_thumbs.py --goods <folder drawn by draw_goods.py>

--pictures: files named exactly after a model the dictionary (VINCO_ModelNames.tsv) lists: "<model name>.webp" for an object,
            "<type>__<model name>.webp" for any type (vehicle, animal, ped, object). Cut-outs on transparency.
--replace:  a text file with "<type>__<model name>" per line: these models get the new picture in the place of the old one.
--atlas:    another atlas build; its object tiles this atlas does not have yet are copied over.
--goods:    makes the pages of the goods anew after tools/goods_pictures.tsv: pictures the atlas has already are copied, the others come out
            of the folder. The pages and rows of every other type stay as they are; run it again when a picture it copies was exchanged.
Every other model that already has a tile is left alone. Player models never get one. Needs Pillow (the crawler's venv).
"""
from __future__ import annotations

import argparse
import collections
import importlib.util
import pathlib
import re
from concurrent import futures

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent


def _load(name: str):
    spec = importlib.util.spec_from_file_location(name, HERE / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


b, joaat = _load("build_thumb_atlas"), _load("shared").joaat
TYPES = ("vehicle", "animal", "ped", "object")


def rows_of(path: pathlib.Path) -> dict[str, dict[int, tuple[int, int]]]:
    out = {t: {} for t in TYPES}
    for line in path.read_text(encoding="utf-8").splitlines():
        f = line.split("\t")
        if f[0] in out:
            out[f[0]][int(f[2], 16)] = (int(f[3]), int(f[4]))
    return out


def fitted(path: pathlib.Path) -> Image.Image:
    """fitted_thumbnail, but the soft shadow on the ground does not count when the picture is trimmed."""
    with Image.open(path) as src:
        img = src.convert("RGBA")
    solid = img.getchannel("A").point(lambda a: 255 if a > 150 else 0).getbbox()
    if solid:
        img = img.crop(solid)
    pad, (w, h) = 6, img.size
    scale = min((b.TILE_W - 2 * pad) / w, (b.TILE_H - 2 * pad) / h)
    # Premultiplied while it shrinks: else the colour behind the transparent pixels gives the edge a rim.
    img = img.convert("RGBa").resize((max(1, round(w * scale)), max(1, round(h * scale))), Image.Resampling.LANCZOS).convert("RGBA")
    tile = Image.new("RGB", (b.TILE_W, b.TILE_H), b.CARD)
    tile.paste(img, ((b.TILE_W - img.width) // 2, (b.TILE_H - img.height) // 2), img)
    return tile


def write_goods(out: pathlib.Path, drawn: pathlib.Path) -> int:
    """Goods with one source share its tile. Their order is that of the table: what stands together in a window lies on few pages."""
    index = out / "VINCO_Thumbs.tsv"
    have, dictionary, by_name = rows_of(index), b.load_dictionary(out / "VINCO_ModelNames.tsv"), {}
    for (kind, key), value in dictionary.items():
        by_name[(kind, re.sub(r"^.* \((\w+)\)$", r"\1", value[0]))] = key
    draw = _load("draw_goods")
    tiles, rows, open_pages = {}, [], {}
    for line in (HERE / "goods_pictures.tsv").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        key, source = line.split("\t")[:2]
        if source not in tiles:
            kind, _, name = source.partition("/")
            if kind == "drawn":
                with Image.open(drawn / f"good__{name}.png") as cutout:
                    tile = b.with_gutter(draw.tile(cutout, b.CARD))
            else:
                page, at = have[kind][by_name[(kind, name)]]
                if (kind, page) not in open_pages:
                    open_pages[kind, page] = Image.open(out / "thumbs" / f"{kind}_{page}.png").convert("RGB")
                x, y = b.tile_origin(at)
                tile = open_pages[kind, page].crop((x, y, x + b.CELL_W, y + b.CELL_H))
            tiles[source] = (divmod(len(tiles), b.PER_PAGE), tile)
        (page, at), _ = tiles[source]
        rows.append(f"goods\tnative_hash32\t{key if key.startswith('0x') else '0x%08X' % joaat(key)}\t{page}\t{at}")
    for old in (out / "thumbs").glob("goods_*.png"):
        old.unlink()
    for number in range((len(tiles) - 1) // b.PER_PAGE + 1):
        sheet = Image.new("RGB", (b.PAGE, b.PAGE), b.CARD)
        for (page, at), tile in tiles.values():
            if page == number:
                sheet.paste(tile, b.tile_origin(at))
        sheet.save(out / "thumbs" / f"goods_{number}.png", optimize=True)
    kept = [line for line in index.read_text(encoding="utf-8").splitlines() if not line.startswith("goods\t")]
    index.write_text("\n".join(kept + rows) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(rows)} goods, {len(tiles)} pictures, {number + 1} pages")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pictures", type=pathlib.Path)
    ap.add_argument("--replace", type=pathlib.Path)
    ap.add_argument("--atlas", type=pathlib.Path)
    ap.add_argument("--out", type=pathlib.Path, default=HERE.parent)
    ap.add_argument("--goods", type=pathlib.Path, metavar="DRAWN")
    a = ap.parse_args()
    if a.goods:
        return write_goods(a.out, a.goods)
    index = a.out / "VINCO_Thumbs.tsv"
    have = rows_of(index)
    dictionary = b.load_dictionary(a.out / "VINCO_ModelNames.tsv")
    replace = set(a.replace.read_text(encoding="utf-8").split()) if a.replace else set()
    new = {t: {} for t in TYPES}  # key -> (name, function that gives the tile with its gutter)
    if a.atlas:
        for key, (page, tile) in rows_of(a.atlas / "VINCO_Thumbs.tsv")["object"].items():
            if key not in have["object"] and ("object", key) in dictionary:
                x, y = b.tile_origin(tile)
                box = (x, y, x + b.CELL_W, y + b.CELL_H)
                src = a.atlas / "thumbs" / f"object_{page}.png"
                new["object"][key] = (dictionary[("object", key)][0], lambda s=src, q=box: Image.open(s).convert("RGB").crop(q))
    for path in sorted(a.pictures.glob("*.webp")) if a.pictures else []:
        kind, _, name = path.stem.rpartition("__")
        kind, key = kind or "object", b.model_names.spawn_key(name)
        if kind not in TYPES or (kind, key) not in dictionary or b.PLAYER_MODELS.match(name) or key in new[kind]:
            continue
        if key not in have[kind] or f"{kind}__{name}" in replace:
            new[kind][key] = (name, lambda p=path: b.with_gutter(fitted(p)))
    rows, exchanged = [], 0
    for kind in TYPES:
        n = max((page * b.PER_PAGE + tile for page, tile in have[kind].values()), default=-1) + 1  # none yet: the first tile
        first_new, pages = n, collections.defaultdict(list)
        for key, (name, tile_of) in sorted(new[kind].items(), key=lambda r: r[1][0]):
            if key in have[kind]:
                page, tile = have[kind][key]
                exchanged += 1
            else:
                page, tile = divmod(n, b.PER_PAGE)
                n += 1
                rows.append(f"{kind}\tspawn_key64\t0x{key:016X}\t{page}\t{tile}")
            pages[page].append((tile, tile_of))
        def write(entry, kind=kind, first_new=first_new):
            page, tiles = entry
            file = a.out / "thumbs" / f"{kind}_{page}.png"
            old = page * b.PER_PAGE < first_new
            sheet = Image.open(file).convert("RGB") if old else Image.new("RGB", (b.PAGE, b.PAGE), b.CARD)
            for tile, tile_of in tiles:
                sheet.paste(tile_of(), b.tile_origin(tile))
            sheet.save(file, optimize=True)
        with futures.ThreadPoolExecutor(4) as pool:  # each page is a file of its own
            list(pool.map(write, sorted(pages.items())))
    if rows:
        index.write_text(index.read_text(encoding="utf-8").rstrip("\n") + "\n" + "\n".join(rows) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(rows)} models added, {exchanged} pictures exchanged, {sum(map(len, have.values()))} models had one")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
