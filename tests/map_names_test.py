"""The names packs that come with the menu (mapnames/*.tsv), and that every way to a player's folder takes them along."""
import math
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
KINDS = {"state", "county", "region", "town", "area", "district", "island", "nature", "water", "route", "street"}


def text(name):
    return (ROOT / name).read_text(encoding="utf-8")


packs = sorted((ROOT / "mapnames").glob("*.tsv"))
assert [p.name for p in packs] == ["10-leonida.tsv"], "one pack of ours; its name leaves room before and after it"
raw = packs[0].read_bytes()
assert b"\r" not in raw and not raw.startswith(b"\xef\xbb\xbf")
lines = raw.decode("utf-8").splitlines()
notes = "\n".join(line for line in lines if line.startswith("#"))
assert "gtadb.org" in notes and "CC BY 4.0" in notes and "Changed:" in notes, "the credit travels with the file"
head, *body = [line.split("\t") for line in lines if line and not line.startswith("#")]
assert head[:4] == ["kind", "x", "y", "angle"] and {"name", "size", "room", "label", "name_de", "name_es"} <= set(head)
rows = [dict(zip(head, cells + [""] * len(head))) for cells in body]
assert len(rows) > 700, len(rows)
seen = set()
for r in rows:
    assert r["kind"] in KINDS, r
    x, y, angle = float(r["x"]), float(r["y"]), float(r["angle"] or 0)
    assert -10500 < x < 4800 and -8800 < y < 10800 and -90 < angle <= 90, r
    assert r["size"] in "123456" and len(r["size"]) == 1 and float(r["room"] or 0) >= 0, r
    assert r["name"] == r["name"].strip() and 0 < len(r["name"].encode()) <= 120 and not r["name"].startswith("-"), r
    assert not r["label"] or re.fullmatch(r"(?:0x)?[0-9A-Fa-f]{1,8}", r["label"]), r
    key = (r["kind"], r["name"], x, y)
    assert key not in seen, ("twice", key)
    seen.add(key)
streets = [r for r in rows if r["kind"] == "street"]
near = [(a["name"], b["name"]) for i, a in enumerate(rows) for b in rows[:i] if a["kind"] == b["kind"] != "street" and a["name"] == b["name"] and math.dist((float(a["x"]), float(a["y"])), (float(b["x"]), float(b["y"]))) < 100]
assert not near, near
assert sum(1 for r in streets if r["label"]) > 0.9 * len(streets), "streets have the game's own label, for markers"

# the program and the paper say the same
labels, doc = text("menu/map_labels.h"), text("docs/map-names.md")
assert set(re.findall(r'"(\w+)"', labels[labels.index("kKindNames[KINDS]"):].split("};")[0])) == KINDS
for kind in KINDS:
    assert f"`{kind}`" in doc, kind
shown = [float(v) for v in re.search(r"kShown\[7\] = \{0, ([^}]*)\}", labels)[1].replace("f", "").split(",")]
tall = [float(v) for v in re.search(r"kHeight\[7\] = \{0, ([^}]*)\}", labels)[1].replace("f", "").split(",")]
table = re.findall(r"^\| ([1-6]) \| ([\d.]+)[^|]*\| (\d+)", doc, re.M)
assert [(float(a), float(b)) for _, a, b in table] == list(zip(shown, tall)), "size classes in the docs"

# taken along everywhere
cmake = text("CMakeLists.txt")
assert "install(DIRECTORY mapnames/ DESTINATION bin/VINCO/mapnames" in cmake and "docs/map-names.md" in cmake and "vinco_test(mapnamestest" in cmake
installer = text("tools/install-vinco.ps1")
assert installer.count("'mapnames\\10-leonida.tsv'") == 2, "of this folder our pack only, in the old and in the new place (tests/installtest.ps1 tries it)"
assert "Join-Path $Mods 'mapnames'" not in installer and "Join-Path $Mods 'lang'" not in installer, "never the whole folder"
assert "mapnames" in text("tools/make_release.py") and "mapnames" in text("tools/setup-and-build.ps1")
public = ROOT / "tools" / "export_public_repo.py"  # not in the public repository itself
if public.exists():
    assert '"mapnames/"' in public.read_text(encoding="utf-8") and '"docs/map-names.md"' in public.read_text(encoding="utf-8")
notice = text("NOTICE.md")
for word in ("rolux/gtageolib", "DarthPotato/street-names", "`mapnames/10-leonida.tsv`"):  # whose names and positions are in the pack
    assert word in notice, word
assert "dimouch-design/Leonida-Map-Tracker" in text("CREDITS.md"), "who showed how the camera of the map moves"
print(f"map_names_test: PASS ({len(rows)} names, {len(streets)} street texts)")
