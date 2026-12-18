"""Checks a generated vehicle/animal/ped/object/weapon atlas (tools/build_thumb_atlas.py) against menu/thumb_atlas.h's rules.

Usage: python tests/thumb_atlas_files_test.py [folder with ViceHook_Thumbs.tsv and thumbs/]  (default: package/bin)
Skipped (PASS) when no atlas was generated: the atlas is built locally from the crawler and is not shipped.
"""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
folder = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "package" / "bin"
index = folder / "ViceHook_Thumbs.tsv"
if not index.exists():
    print("thumb_atlas_files_test: PASS (no atlas generated, nothing to check)")
    raise SystemExit(0)

names = {}
for line in (ROOT / "ViceHook_ModelNames.tsv").read_text(encoding="utf-8").splitlines():
    if line and not line.startswith("#"):
        f = line.split("\t")
        names[(f[0], f[2])] = f[3]
# Weapon tiles are keyed by the Weapon Library's 32-bit hash (menu/weapon_catalog.h).
for wid, h in re.findall(r'\{"(weapon_[a-z0-9_]+)", "[^"]+", (0x[0-9A-F]{8})\}',
                         (ROOT / "menu" / "weapon_catalog.h").read_text(encoding="utf-8")):
    names[("weapon", h)] = wid

# Clothing tiles are keyed by the Clothing Library's 32-bit item id (ViceHook_Clothing.tsv).
_clothing = ROOT / "ViceHook_Clothing.tsv"
if _clothing.exists():
    for line in _clothing.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            names[("clothing", line.split("\t")[0])] = line.split("\t")[2]

seen_keys, seen_tiles, pages = set(), set(), set()
for n, line in enumerate(index.read_text(encoding="utf-8").splitlines(), 1):
    if not line or line.startswith("#"):
        continue
    f = line.split("\t")
    assert len(f) == 5, f"line {n}: 5 columns"
    etype, kind, key, page, tile = f
    if etype in ("weapon", "clothing"):
        assert kind == "native_hash32" and re.fullmatch(r"0x[0-9A-F]{8}", key), f"line {n}: {etype} = native_hash32, 8 digits"
    else:
        assert etype in ("vehicle", "animal", "ped", "object") and kind == "spawn_key64", f"line {n}: spawn_key64 only"
        assert re.fullmatch(r"0x[0-9A-F]{16}", key), f"line {n}: key"
        if etype == "ped":  # player models are blocked from the NPC library, so they never get a tile
            assert not re.match(r"^(cs_jason|cs_lucia)(?![a-z])|^player_", names.get((etype, key), "").split(" (")[-1].lstrip("(")), \
                f"line {n}: player model {names.get((etype, key))}"
    assert page.isdigit() and int(page) <= 999 and tile.isdigit() and int(tile) <= 27, f"line {n}: page/tile range"
    assert (etype, key) not in seen_keys, f"line {n}: model twice"
    # Clothing variants of one base garment may share a tile; every other type has one tile per model.
    assert etype == "clothing" or (etype, page, tile) not in seen_tiles, f"line {n}: tile used twice"
    assert (etype, key) in names, f"line {n}: key {key} is not a known {etype} model"
    seen_keys.add((etype, key))
    seen_tiles.add((etype, page, tile))
    pages.add((etype, int(page)))

for etype, p in sorted(pages):
    png = folder / "thumbs" / f"{etype}_{p}.png"
    data = png.read_bytes()[:24]
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{png.name}: not a PNG"
    w, h = struct.unpack(">II", data[16:24])
    assert (w, h) == (1024, 1024), f"{png.name}: {w}x{h}, expected 1024x1024"
count = lambda t: sum(1 for k in seen_keys if k[0] == t)
for etype, p in pages:  # pages of one type are numbered without gaps
    assert all((etype, q) in pages for q in range(p)), f"{etype}: page numbers have a gap"
print(f"thumb_atlas_files_test: PASS ({count('vehicle')} vehicles, {count('animal')} animals, {count('ped')} peds, "
      f"{count('object')} objects, {count('weapon')} weapons, {count('clothing')} clothing items, {len(pages)} pages)")
