"""Clothing picture map for build_thumb_atlas.py --clothing-map (2026-12-12).

Reads the local viced/GTA Fits crawl (catalog.sqlite3, read only) and writes "item_hash<TAB>picture" for every
ViceHook_Clothing.tsv item with an exact match. Licence: free use with a mention in the credits (cleared by the user
2026-12-12; credited on the Credits & Legal page and in NOTICE.md). Local data, not redistributed with the sources.

Matching, exact only (nothing is guessed):
  1. GTA Fits: cdn.gtafits.com/gta6/items/renders-v2/<size>/<item hash>.webp - the file name is the item id itself.
  2. viced.gg: media.viced.gg/clothes/<base-name-slug>/<variant-slug>[-jason|-lucia][-md|-sm].webp - base name,
     variant and character of the catalog row must all match; the character suffix may be missing when the item
     exists for one character or when viced has no suffixed file of that version (same look on both). The full-size file wins over -md/-sm.
Run: python -I tools/make_clothing_map.py <crawler export folder> --out clothing_map.tsv
"""
from __future__ import annotations

import argparse
import pathlib
import re
import sqlite3
import unicodedata
import sys

HERE = pathlib.Path(__file__).resolve().parent


def slug(text: str) -> str:
    text = unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode("ascii")  # Ombré -> Ombre
    text = text.lower().replace("&", " and ").replace("'", "").replace("’", "")
    return re.sub(r"[^a-z0-9]+", "-", text).strip("-")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("export", type=pathlib.Path, help="viced_gtafits_export folder (catalog.sqlite3 + images/)")
    ap.add_argument("--clothing", type=pathlib.Path, default=HERE.parent / "ViceHook_Clothing.tsv")
    ap.add_argument("--out", type=pathlib.Path, required=True)
    args = ap.parse_args()

    db_uri = (args.export / "catalog.sqlite3").resolve().as_uri() + "?mode=ro"
    db = sqlite3.connect(db_uri, uri=True)
    gtafits: dict[int, tuple[int, pathlib.Path]] = {}
    viced: dict[tuple[str, str], tuple[int, pathlib.Path]] = {}
    # gtafits_renders/<item hash>.webp: GTA Fits 256 px renders fetched by item id from the /api/units list
    # (cdn.gtafits.com/gta6/items/renders-v2/256/<hash>.webp), for items the crawl had no picture of.
    for path in sorted((args.export / "gtafits_renders").glob("*.webp")):
        if re.fullmatch(r"[0-9a-f]{8}", path.stem):
            gtafits[int(path.stem, 16)] = (256, path)
    for url, local in db.execute("select url, local_path from images where local_path is not null and status = 'downloaded'"):
        path = pathlib.Path(local)
        if not path.is_absolute():
            path = args.export / path
        if not path.is_file():
            continue
        m = re.search(r"cdn\.gtafits\.com/gta6/items/renders-v2/(\d+)/([0-9a-f]{8})\.webp$", url)
        if m:
            key, size = int(m.group(2), 16), int(m.group(1))
            if key not in gtafits or size > gtafits[key][0]:
                gtafits[key] = (size, path)  # the largest render size wins
            continue
        m = re.search(r"media\.viced\.gg/clothes/([^/]+)/([^/]+?)(-md|-sm)?\.webp$", url)
        if m:
            rank = {None: 0, "-md": 1, "-sm": 2}[m.group(3)]
            k = (m.group(1), m.group(2))
            if k not in viced or rank < viced[k][0]:
                viced[k] = (rank, path)

    rows = [l.split("\t") for l in args.clothing.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")]
    chars_of = {}
    for r in rows:
        chars_of.setdefault(slug(r[2]), set()).add(r[4])
    out, n_gf, n_vi = ["# item_hash\tpicture  (tools/make_clothing_map.py; viced.gg / GTA Fits, credited)"], 0, 0
    for r in rows:
        key = int(r[0], 16)
        pic = gtafits[key][1] if key in gtafits else None
        if pic:
            n_gf += 1
        else:
            b, v, c = slug(r[2]), slug(r[3]), slug(r[4])
            hit = viced.get((b, f"{v}-{c}"))
            # viced drops the -jason/-lucia suffix when a version looks the same on both: the plain file then is
            # the only picture of that version (no suffixed one exists).
            if not hit and (len(chars_of[b]) == 1 or
                            ((b, f"{v}-jason") not in viced and (b, f"{v}-lucia") not in viced)):
                hit = viced.get((b, v))
            if hit:
                pic = hit[1]
                n_vi += 1
        if pic:
            out.append(f"{r[0]}\t{pic.resolve().as_posix()}")
    args.out.write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")
    print(f"clothing map: {n_gf + n_vi} of {len(rows)} items (GTA Fits {n_gf}, viced.gg {n_vi}) -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
