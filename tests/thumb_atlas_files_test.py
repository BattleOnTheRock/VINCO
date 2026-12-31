"""Checks a generated vehicle/animal/ped/object/weapon/clothing/goods atlas (tools/build_thumb_atlas.py) against menu/thumb_atlas.h's rules.

Usage: python tests/thumb_atlas_files_test.py [folder with VINCO_Thumbs.tsv and thumbs/]  (default: package/bin/VINCO)
Without an atlas in that folder it says SKIPPED: tools/release_gate.py takes that as "did not run", and no release is made on it.
tests/tool_guards_test.py runs it on small made-up folders, tools/check_all.py on the atlas of the source.
"""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from shared import joaat

folder = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "package" / "bin" / "VINCO"
index = folder / "VINCO_Thumbs.tsv"
if not index.exists():
    print(f"thumb_atlas_files_test: SKIPPED, there is no atlas in {folder}")
    raise SystemExit(0)

names = {}
for line in (ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8").splitlines():
    if line and not line.startswith("#"):
        f = line.split("\t")
        names[(f[0], f[2])] = f[3]

# Weapon tiles are keyed by the type: the game's words of a weapon (menu/game/goods_groups.h) or those of an exception (menu/forward/MD.weapons.h).
read = lambda *path: ROOT.joinpath(*path).read_text(encoding="utf-8")
for word in re.findall(r'"([a-z0-9_]+)"', read("menu", "game", "goods_groups.h")) + re.findall(r'of\("weaponspec_\w+", "(\w+)"\)', read("menu", "forward", "MD.weapons.h")):
    names[("weapon", "0x%08X" % joaat("weapon_" + word))] = "weapon_" + word

# Clothing tiles are keyed by the Clothing Library's 32-bit item id (VINCO_Clothing.tsv).
_clothing = ROOT / "VINCO_Clothing.tsv"
if _clothing.exists():
    for line in _clothing.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            names[("clothing", line.split("\t")[0])] = line.split("\t")[1]

# Goods are keyed by their hash, those of our own mods by the hash of their word: the table says which, and from where the picture is.
goods = {}
for line in read("tools", "goods_pictures.tsv").splitlines():
    if line and not line.startswith("#"):
        key, source = line.split("\t")[:2]
        key = key if key.startswith("0x") else "0x%08X" % joaat(key)
        assert key not in goods, f"goods_pictures.tsv: {line.split(chr(9))[0]} twice"
        goods[key] = source
        names[("goods", key)] = line.split("\t")[2]
sharing = {}

seen_keys, seen_tiles, pages, nameless = set(), set(), set(), []
for n, line in enumerate(index.read_text(encoding="utf-8").splitlines(), 1):
    if not line or line.startswith("#"):
        continue
    f = line.split("\t")
    assert len(f) == 5, f"line {n}: 5 columns"
    etype, kind, key, page, tile = f
    if etype in ("weapon", "clothing", "goods"):
        assert kind == "native_hash32" and re.fullmatch(r"0x[0-9A-F]{8}", key), f"line {n}: {etype} = native_hash32, 8 digits"
    else:
        assert etype in ("vehicle", "animal", "ped", "object") and kind == "spawn_key64", f"line {n}: spawn_key64 only"
        assert re.fullmatch(r"0x[0-9A-F]{16}", key), f"line {n}: key"
        if etype == "ped":  # player models are blocked from the NPC library, so they never get a tile
            assert not re.match(r"^(cs_jason|cs_lucia)(?![a-z])|^player_", names.get((etype, key), "").split(" (")[-1].lstrip("(")), \
                f"line {n}: player model {names.get((etype, key))}"
    assert page.isdigit() and int(page) <= 999 and tile.isdigit() and int(tile) <= 27, f"line {n}: page/tile range"
    assert (etype, key) not in seen_keys, f"line {n}: model twice"
    # Clothing variants of one base garment may share a tile, and goods with one source do; every other type has one tile per model.
    if etype == "goods":
        assert sharing.setdefault((page, tile), goods.get(key)) == goods.get(key), f"line {n}: two different goods on one tile"
    assert etype in ("clothing", "goods") or (etype, page, tile) not in seen_tiles, f"line {n}: tile used twice"
    if etype in ("weapon", "clothing", "goods"):
        assert (etype, key) in names, f"line {n}: key {key} is not a known {etype}"
    elif (etype, key) not in names:
        nameless.append(f"{etype} {key}")
    seen_keys.add((etype, key))
    seen_tiles.add((etype, page, tile))
    pages.add((etype, int(page)))

# 14 pictures belong to models whose name stands in no open list, and 4 rows give an animal a second time as a person. They do no
# harm: the menu asks by key. More of them would mean that names or keys went wrong.
assert len(nameless) <= 18, f"{len(nameless)} pictures of models without a name: " + ", ".join(nameless[:30])

for etype, p in sorted(pages):
    png = folder / "thumbs" / f"{etype}_{p}.png"
    data = png.read_bytes()[:24]
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{png.name}: not a PNG"
    w, h = struct.unpack(">II", data[16:24])
    assert (w, h) == (1024, 1024), f"{png.name}: {w}x{h}, expected 1024x1024"
# A page that no row names: it is packed and loaded for nothing, and it is what a build leaves behind that stopped half way.
named = {f"{etype}_{p}.png" for etype, p in pages}
strays = sorted(f.name for f in (folder / "thumbs").glob("*") if f.is_file() and f.name not in named)
assert not strays, f"{len(strays)} files in thumbs/ that no row of the index names: " + ", ".join(strays[:20])
if any(k[0] == "goods" for k in seen_keys):  # the small made-up folders of tool_guards_test.py have none
    lost = sorted(k for k in goods if ("goods", k) not in seen_keys)
    assert not lost, f"{len(lost)} goods of tools/goods_pictures.tsv have no tile (tools/append_thumbs.py --goods): " + ", ".join(lost[:20])
count = lambda t: sum(1 for k in seen_keys if k[0] == t)
for etype, p in pages:  # pages of one type are numbered without gaps
    assert all((etype, q) in pages for q in range(p)), f"{etype}: page numbers have a gap"
print(f"thumb_atlas_files_test: PASS ({count('vehicle')} vehicles, {count('animal')} animals, {count('ped')} peds, "
      f"{count('object')} objects, {count('weapon')} weapons, {count('clothing')} clothing items, {count('goods')} goods, {len(pages)} pages)")
