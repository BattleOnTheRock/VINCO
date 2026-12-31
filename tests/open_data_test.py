"""The tables that were made from the lists of others: each says in its head whose it is, under which licence and what was changed; it has
as many rows as it should; its positions lie on the map; and the tools in tools/ write exactly the files that are there. A table whose source
is not here has a checksum.

    python -I tests/open_data_test.py [source folder] [--lists <folder with the lists that are downloaded by hand, see data/README.md>] [--unfinished]

--unfinished: a table that is not there, or says itself that it is not complete, is only noted (for work on a part of the source).
"""
import hashlib
import json
import pathlib
import re
import subprocess
import sys
import tempfile

args = sys.argv[1:]
lists = pathlib.Path(args.pop(args.index("--lists") + 1)) if "--lists" in args else None
unfinished = "--unfinished" in args
args = [a for a in args if not a.startswith("--")]
ROOT = pathlib.Path(args[0]).resolve() if args else pathlib.Path(__file__).resolve().parent.parent
MODS = "mods-builtin/scripts/"
PARTS = MODS + "better-life/parts/"
bad, note = [], []

CC, MIT, NONE = "CC BY 4.0", "MIT", "Not covered by the licence of VINCO"
POSITION = r'\{"(?:[^"\\]|\\.)+", (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\}'
BARS = r"^[^#\n]*?\|(-?\d[\d.]*)\|(-?\d[\d.]*)(?:\|(-?[\d.]+|-))?(?:\||$)"
# file, licence, words of its source, a row, how many of them (None: at least one), has the row a position
TABLES = [
    ("menu/landmarks.h", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), POSITION, 179, True),
    ("menu/mission_starts.h", NONE, ("ViceHook", "Ethan Aldrich", MIT), POSITION, 149, True),
    ("menu/travel_goals.h", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), POSITION, 35, True),
    ("menu/region_data.h", CC, ("GTA VI Landmarks Data", "gtadb.org"), r"\{(-?\d+), (-?\d+)\}", 3096, True),
    ("menu/street_data.h", MIT, ("street-names",), r'\{0x[0-9A-F]{8}u, "[^"]+"\}', 409, False),
    ("menu/clothes_words.h", MIT, ("gta6-hash-database", "NotHGM"), r"\{0x[0-9A-F]{8}, \d\}", 452, False),
    ("menu/weaponlist.h", MIT, ("gta6-hash-database", "NotHGM"), r'\{"[^"]+", 0x[0-9A-F]{8}, Shelf::\w+(?:, Handout::\w+)?\}', 117, False),
    ("menu/interior_sets_data.h", NONE, ("ragetools/vi-data", "no licence"), r'\{0x[0-9A-F]{8}u, "[^"]*", "(?:[^"\\]|\\.)*", \d+, \d+\}', 687, False),
    ("data/names/weapons.tsv", MIT, ("gta6-hash-database", "NotHGM"), r"^0x[0-9A-F]{8}\t[^\t\n]+\t", 125, False),
    ("mapnames/10-leonida.tsv", CC, ("GTA VI Landmarks Data", "gtadb.org"), r"^\w+\t(-?[\d.]+)\t(-?[\d.]+)\t", None, True),
    (PARTS + "map-markers/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 2423, True),
    (PARTS + "map-markers/finds.txt", CC, ("Open GTA 6 Map",), r"^[a-z]+\|(-?\d[\d.]*)\|(-?\d[\d.]*)\|", 5931, True),
    (PARTS + "inventory/signs.txt", MIT, ("gta6-hash-database", "NotHGM", "Kerosene"), r"^[0-9a-f]{8}\|[a-z]+\|[a-z]+$", 372, False),
    (PARTS + "city-rhythm/malls.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, None, True),
    (PARTS + "injuries/clinics.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 12, True),
    (PARTS + "court/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 10, True),
    (PARTS + "court-office/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 2, True),
    (PARTS + "gun-law/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 50, True),
    (PARTS + "gun-law/guns.txt", MIT, ("gta6-hash-database", "NotHGM"), r"^0x[0-9A-F]{8}\|[^|\n]+\|", 62, False),
    (PARTS + "prison/guns.txt", MIT, ("gta6-hash-database", "NotHGM"), r"^0x[0-9A-F]{8}\|[^|\n]+$", 62, False),
    (MODS + "outbreak/guns.txt", MIT, ("gta6-hash-database", "NotHGM"), r"^0x[0-9A-F]{8}\|[^|\n]+$", 62, False),
    (PARTS + "bleeding-out/hospitals.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 12, True),
    (PARTS + "hospital/hospitals.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 12, True),
    (PARTS + "prison/stations.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 20, True),
    (PARTS + "traffic-law/cameras.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 30, True),
    (MODS + "probe/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 1650, True),
    (MODS + "probe/arms.txt", MIT, ("gta6-hash-database", "NotHGM"), r"^0x[0-9A-F]{8}\|[^|\n]+\|", 117, False),
    (PARTS + "city-rhythm/volunteer.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 6, True),
    (PARTS + "city-rhythm/venues.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 8, True),
    (MODS + "police-duty/stations.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 20, True),
    (MODS + "train-driver/stations.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 29, True),
    (MODS + "city-jobs/hospitals.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 12, True),
    (MODS + "city-jobs/stations.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 17, True),
    (MODS + "city-jobs/lines.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), r"^\d+\|[^|\n]+\|(-?[\d.]+)\|(-?[\d.]+)\|(-?\d+|-)\|", 123, True),
    (MODS + "city-careers/depots.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 45, True),
    (MODS + "better-life/parts/work/centres.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 6, True),
    (MODS + "courier/shops.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 458, True),
    (MODS + "taxi/stops.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 228, True),
    (MODS + "air-service/fields.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 209, True),
    (MODS + "my-plane/fields.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 23, True),
    (MODS + "harbour/quays.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 40, True),
    (MODS + "my-boat/quays.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 26, True),
    (MODS + "city-hack/machines.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 170, True),
    (MODS + "cases/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 335, True),
    (MODS + "collector/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 18, True),
    (MODS + "collector/maps.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 15, True),
    (MODS + "riddles/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 254, True),
    (PARTS + "casino/places.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 3, True),
    (PARTS + "home/grounds.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 31, True),
    (MODS + "match-day/grounds.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 4, True),
    (PARTS + "passport/sights.txt", CC, ("Open GTA 6 Map", "GTA VI Landmarks Data"), BARS, 44, True),
    ("VINCO_Clothing.tsv", NONE, ("ragetools/vi-data", "no licence", "gta6-hash-database", "NotHGM", MIT), r"^0x[0-9A-F]{8}\t[^\t\n]+\t", 4831, False),
    ("VINCO_Workshop.tsv", MIT, ("gta6-hash-database", "NotHGM"), r"^P\t0x[0-9A-F]{8}\t[^\t\n]+", None, False),
]
# Not in every state of the source: a table of a mod part may still be missing; without the two lists of names the menu shows a place and a number.
MAY_BE_MISSING = {"VINCO_Clothing.tsv", "VINCO_Workshop.tsv", PARTS + "city-rhythm/malls.txt", PARTS + "injuries/clinics.txt"}
# Nothing in the source can make these again, so a wrong number or name in them would look like any other. SHA-256 of all behind the head;
# changed on purpose: the test says the new one.
CHECKSUMS = {
    "menu/mission_starts.h": "7f3a682450faa437028a2eddee5d0905d106ba1db334d4a0c1bbf9310dc6d667",
    "menu/street_data.h": "8fa1e2c2ab253125bd824db47d8884138112d7fd7a3fe15139f8be312c3e2aa3",
    "menu/interior_sets_data.h": "5fca309ef4034cab3ac99e5432e3203402c95d9fba15028a9efe9745e94a1278",
}
CHANGED = re.compile(r"[Cc]hanged|[Oo]nly the form|in our own words")


def head_of(text):
    """The comment a file begins with, one line of words."""
    lines = []
    for line in text.splitlines():
        if not line.startswith(("//", "#")) or line.startswith("#pragma"):
            break
        lines.append(line.lstrip("/# "))
    return " ".join(lines)


def body_of(text):
    """Everything behind that comment."""
    lines = text.splitlines(keepends=True)
    while lines and lines[0].startswith("//"):
        lines.pop(0)
    return "".join(lines)


def on_the_map(x, y, z):
    return -12000 < x < 6000 and -11000 < y < 12000 and (z is None or -100 < z < 700)


for name, licence, source, row, number, placed in TABLES:
    path = ROOT / name
    text = path.read_text(encoding="utf-8") if path.exists() else ""
    if len(text.strip()) < 200:
        (note if unfinished or name in MAY_BE_MISSING else bad).append(f"{name}: not there")
        continue
    head = head_of(text)
    for word in (licence, *source):
        if word not in head:
            bad.append(f"{name}: its head does not say: {word}")
    if not CHANGED.search(head):
        bad.append(f"{name}: its head does not say what was changed")
    rows = [m.groups() for m in re.finditer(row, text, re.M)]
    if len(rows) != number if number else not rows:
        (note if unfinished and "NOT COMPLETE" in head else bad).append(f"{name}: {len(rows)} rows" + (f", {number} expected" if number else ""))
    if name in CHECKSUMS and (is_now := hashlib.sha256(body_of(text).encode("utf-8")).hexdigest()) != CHECKSUMS[name]:
        bad.append(f"{name}: a name or a number is another one than before (SHA-256 now {is_now})")
    if placed:
        for cells in rows:
            x, y, z = (float(c) if c not in (None, "-") else None for c in (*cells, None)[:3])
            if not on_the_map(x, y, z):
                bad.append(f"{name}: {cells} is not on the map")

# Every place in the lists of the mods stands in the list of Map markers: nobody made one up or moved it. homes.txt is not among them, its
# doors were measured in the game. And no mod has a list of such places that the table above does not know.
UNCONFIRMED = {"Birchers Medical Center"}  # only in the first source, which marks it so; it was left out of the list of Map markers
spots = {(round(float(x)) + i, round(float(y)) + j) for x, y in re.findall(r"^[^#|\n]+\|(-?[\d.]+)\|(-?[\d.]+)\|", (ROOT / PARTS / "map-markers/places.txt").read_text(encoding="utf-8"), re.M)
         for i in (-1, 0, 1) for j in (-1, 0, 1)} if (ROOT / PARTS / "map-markers/places.txt").exists() else None
known = {t[0]: t[3] for t in TABLES}
for path in sorted((ROOT / MODS).rglob("*.txt")) if spots else []:
    name, text = path.relative_to(ROOT).as_posix(), path.read_text(encoding="utf-8")
    if "gtadb" not in text or path.name in ("homes.txt", "places.txt") and path.parent.name in ("home", "map-markers"):
        continue
    if name not in known and path.name != "goals.txt":
        bad.append(f"{name}: a list of places that is not in the table of this test")
    for m in re.finditer(known.get(name, BARS), text, re.M):
        if (round(float(m[1])), round(float(m[2]))) not in spots and not any(u in m.string[m.start():m.string.find("\n", m.start())] for u in UNCONFIRMED):
            bad.append(f"{name}: no place of Map markers at {m[1]}, {m[2]}")

# The names of vehicle parts: the words of the last release (Kerosene's, MIT) go before the developer's words: without them
# somebody reads "Mf premix maui blue poly" instead of "Poly". The notice and the list of licences have to name whose they are.
shop = ROOT / "VINCO_Workshop.tsv"
if shop.exists():
    text = shop.read_text(encoding="utf-8")
    old = len(re.findall(r"^P\t0x[0-9A-F]{8}\t[^\t\n]+\tKerosene$", text, re.M))
    if not old:
        (note if unfinished else bad).append(f"{shop.name}: the names of the last release are not in it, see tools/make_stand_in_names.py --old")
    else:
        section = (ROOT / "NOTICE.md").read_text(encoding="utf-8").partition("### Kerosene's lists")[2].partition("\n### ")[0]
        licence = next((l for l in (ROOT / "licences.tsv").read_text(encoding="utf-8").splitlines() if l.startswith("*_Workshop.tsv\t")), "")
        for ok, what in ((old >= 20550, f"{old} names of the last release, 20550 expected"), ("NOT COMPLETE" not in head_of(text), "it is complete and says it is not"),
                         ("ACDevkit and the Kerosene contributors" in head_of(text), "its head does not name Kerosene"),
                         ("`VINCO_Workshop.tsv`" in section, "NOTICE.md, Kerosene's lists, does not name it"),
                         ("ACDevkit and the Kerosene contributors" in licence, "its line in licences.tsv does not name Kerosene")):
            if not ok:
                bad.append(f"{shop.name}: {what}")

# The base library holds only what our own logger read: a key once, no name of anybody's list.
base = ROOT / "VINCO_BaseCatalog.tsv"
if base.exists():
    seen, order = set(), ("vehicle", "ped", "animal", "object")
    for line in base.read_text(encoding="utf-8").splitlines():
        if line.startswith("#"):
            continue
        cells = line.split("\t")
        if len(cells) != 5 or cells[0] not in order or cells[1] != "spawn_key64" or not re.fullmatch(r"0x[0-9A-F]{16}", cells[2]) or cells[3]:
            bad.append(f"{base.name}: {line}")
        elif (cells[0], cells[2]) in seen:
            bad.append(f"{base.name}: twice: {line}")
        seen.add((cells[0], cells[2]))
    if len(seen) < 3234:
        bad.append(f"{base.name}: {len(seen)} models, 3234 were there")
else:
    note.append("VINCO_BaseCatalog.tsv: not there")

# City rhythm has a kind for every part of town that the borders know, and none for a name nobody gives any more.
regions, districts = ROOT / "menu" / "region_data.h", ROOT / (PARTS + "city-rhythm/districts.txt")
if regions.exists() and districts.exists():
    text = regions.read_text(encoding="utf-8")
    known = set(re.findall(r'\{"([^"]+)", -?\d+\}', text[text.index("kPlaces"):text.index("kBorders")]))
    kinds = [line.split("|")[0] for line in districts.read_text(encoding="utf-8").splitlines() if line and not line.startswith("#")]
    if len(kinds) != len(set(kinds)) or set(kinds) != known:
        bad.append(f"{districts.name}: twice, unknown or missing: {sorted({k for k in kinds if kinds.count(k) > 1} | (set(kinds) ^ known))}")


def tool(name, *more):
    run = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tools" / name), *map(str, more)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         stdin=subprocess.DEVNULL, encoding="utf-8", errors="replace")
    if run.returncode:
        bad.append(f"tools/{name} {' '.join(map(str, more))}: " + " | ".join(run.stdout.strip().splitlines()[-4:]))


for name in ("model_names.py", "make_regions.py", "make_clothes_words.py", "make_base_catalog.py", "make_lists.py"):
    tool(name, "--self-test")
tool("make_regions.py", "--check")
if not any("places.txt" in line for line in note + bad):  # without the whole list of places every list made of it would differ, too
    tool("make_lists.py", "--check")
if lists:
    tool("model_names.py", "--index", lists / "hash-database/data/community", "--kerosene", lists / "kerosene-data", "--riptide", lists / "riptide-data", "--check")
    tool("make_clothes_words.py", "--index", lists / "hash-database", "--check")
    tool("make_stand_in_names.py", "--index", lists / "hash-database", "--check")
    if (ROOT / "VINCO_Clothing.tsv").exists():
        tool("make_clothes_words.py", "--index", lists / "hash-database", "--old", ROOT / "VINCO_Clothing.tsv")
else:
    note.append("without --lists: the names of models and the words for clothes were not made again")

# Two tables whose source is not here: written back into the form of their source, their tools have to make the same file of it again.
streets, interiors = ROOT / "menu/street_data.h", ROOT / "menu/interior_sets_data.h"
with tempfile.TemporaryDirectory(prefix="vinco-tables-") as folder:
    folder = pathlib.Path(folder)
    if streets.exists():
        roads = re.findall(r'\{0x([0-9A-F]{8})u, ("[^"]+")\}', streets.read_text(encoding="utf-8"))
        written = "".join(f"{{0x{code}, 0x00000000, {name}}},\n" for code, name in roads)  # an accent stands there as the numbers of its bytes
        (folder / "streets.inc").write_text(re.sub(r"[^\x00-\x7f]", lambda m: "".join(f'" "\\x{b:02x}" "' for b in m[0].encode("utf-8")), written), encoding="utf-8")
        tool("gen_street_names.py", folder / "streets.inc", streets, "--check")
    if interiors.exists():
        text = interiors.read_text(encoding="utf-8")
        sets = [name.strip('"') if name != "nullptr" else f"hash_{key}" for key, name in re.findall(r'\{0x([0-9A-F]{8})u, (nullptr|"[^"]*")\}', text)]
        rows = re.findall(r'\{0x([0-9A-F]{8})u, "([^"]*)", ("(?:[^"\\]|\\.)*"), (\d+), (\d+)\}', text)
        source = {"build": re.search(r"game build ([\w-]+)", text)[1], "interiors": [
            {"hash": key, "name": name, "displayName": json.loads(shown), "entitySets": sets[int(first):int(first) + int(count)]}
            for key, name, shown, first, count in sorted(rows, key=lambda r: int(r[3]))]}
        (folder / "interiors.json").write_text(json.dumps(source), encoding="utf-8")
        tool("gen_interior_sets.py", folder / "interiors.json", interiors, "--check")

# data/README.md names the maker of every table, and what it says about --check is true.
guide = ROOT / "data" / "README.md"
if guide.exists():
    makers = {m[1]: m[2] for m in re.finditer(r"^\| `tools/(\w+\.py)` \| ([^|]*) \|", guide.read_text(encoding="utf-8"), re.M)}
    for name in [t[0] for t in TABLES] + ["VINCO_ModelNames.tsv", "VINCO_BaseCatalog.tsv"]:
        path = ROOT / name
        maker = re.search(r"(?:[Mm]ade|GENERATED) by tools/(\w+\.py)", head_of(path.read_text(encoding="utf-8"))) if path.exists() else None
        if maker and f"`{path.name if name.startswith(PARTS) else name}`" not in makers.get(maker[1], ""):
            bad.append(f"data/README.md: does not say that tools/{maker[1]} makes {name}")
    for name in makers:
        if name not in ("make_base_catalog.py", "map_places.py") and '"--check"' not in (ROOT / "tools" / name).read_text(encoding="utf-8"):
            bad.append(f"data/README.md: tools/{name} has no --check")
else:
    note.append("data/README.md: not there")

for line in note:
    print("note:", line)
print(f"open_data_test: {len(TABLES)} tables, " + ("PASS" if not bad else "FAIL\n" + "\n".join(bad[:40])))
sys.exit(bool(bad))
