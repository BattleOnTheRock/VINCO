#!/usr/bin/env python3
"""Append pictures to the prop pages of the thumbnail atlas without rewriting the pages before them.

  python -I tools/append_thumbs.py --pictures <folder of <model name>.webp> [--atlas <folder built by build_thumb_atlas.py>]

--pictures: files named exactly after a model the dictionary (ViceHook_ModelNames.tsv) lists as an object.
--atlas: another atlas build; its object tiles this atlas does not have yet are copied over.
Models that already have a tile are left alone. Needs Pillow (the crawler's venv).
"""
from __future__ import annotations

import argparse
import importlib.util
import pathlib

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("build_thumb_atlas", HERE / "build_thumb_atlas.py")
b = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(b)


def object_rows(path: pathlib.Path) -> dict[int, tuple[int, int]]:
    out = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        f = line.split("\t")
        if f[0] == "object":
            out[int(f[2], 16)] = (int(f[3]), int(f[4]))
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pictures", type=pathlib.Path)
    ap.add_argument("--atlas", type=pathlib.Path)
    ap.add_argument("--out", type=pathlib.Path, default=HERE.parent)
    a = ap.parse_args()
    index = a.out / "ViceHook_Thumbs.tsv"
    have = object_rows(index)
    dictionary = b.load_dictionary(a.out / "ViceHook_ModelNames.tsv")
    new = []  # (name, key, function that gives the tile with its gutter)
    if a.atlas:
        for key, (page, tile) in object_rows(a.atlas / "ViceHook_Thumbs.tsv").items():
            if key not in have and ("object", key) in dictionary:
                x, y = b.tile_origin(tile)
                box = (x, y, x + b.CELL_W, y + b.CELL_H)
                src = a.atlas / "thumbs" / f"object_{page}.png"
                new.append((dictionary[("object", key)][0], key, lambda s=src, q=box: Image.open(s).convert("RGB").crop(q)))
    taken = have.keys() | {key for _, key, _ in new}
    for path in sorted(a.pictures.glob("*.webp")) if a.pictures else []:
        key = b.names.mm3_lo64(path.stem.lower().encode())
        if key not in taken and ("object", key) in dictionary:
            new.append((path.stem, key, lambda p=path: b.with_gutter(b.fitted_thumbnail(p))))
    n = max(page * b.PER_PAGE + tile for page, tile in have.values()) + 1
    rows, page_no, page = [], -1, None
    for name, key, tile_of in sorted(new, key=lambda r: r[0]):
        p, t = divmod(n, b.PER_PAGE)
        if p != page_no:
            if page is not None:
                page.save(a.out / "thumbs" / f"object_{page_no}.png", optimize=True)
            old = a.out / "thumbs" / f"object_{p}.png"
            page = Image.open(old).convert("RGB") if t else Image.new("RGB", (b.PAGE, b.PAGE), b.CARD)
            page_no = p
        page.paste(tile_of(), b.tile_origin(t))
        rows.append(f"object\tspawn_key64\t0x{key:016X}\t{p}\t{t}")
        n += 1
    if page is not None:
        page.save(a.out / "thumbs" / f"object_{page_no}.png", optimize=True)
        index.write_text(index.read_text(encoding="utf-8").rstrip("\n") + "\n" + "\n".join(rows) + "\n",
                         encoding="utf-8", newline="\n")
    print(f"{len(rows)} props added, {len(have)} kept")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
