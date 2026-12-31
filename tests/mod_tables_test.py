#!/usr/bin/env python3
"""The tables of the Lua mods: whole, readable, and the copies alike.

    python -I tests/mod_tables_test.py [source folder]

places.txt (Map markers), homes.txt, rooms.txt (Home and sleep), goals.txt (Courier jobs and Taxi fares, the same file twice), clinics.txt (Injuries),
districts.txt and malls.txt (City rhythm), pieces.txt (the furniture of Home and sleep); and the licence note LICENSE.txt in every mod. A table whose head says NOT COMPLETE stands in for one that has to come back before a release. Everything else in it is tested all the same,
but the last line then says SKIPPED, and with that tools/release_gate.py makes no release.
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
SCRIPTS = ROOT / "mods-builtin" / "scripts"
PARTS = SCRIPTS / "better-life" / "parts"
sys.stdout.reconfigure(encoding="utf-8")
problems, not_whole = [], []


def table(path, columns, numbers):
    """The rows of a table, each with one of COLUMNS counts of columns, a number in the columns NUMBERS."""
    text = path.read_bytes().decode("utf-8")
    name = f"{path.parent.name}/{path.name}"
    head = [line for line in text.splitlines() if line.startswith("#")]
    rows = [line.split("|") for line in text.splitlines() if line and not line.startswith("#")]
    if any("NOT COMPLETE" in line for line in head):
        not_whole.append(f"{name} ({len(rows)} rows)")
    for row in rows:
        fits = len(row) in columns and all(re.fullmatch(r"-?\d+(\.\d+)?", row[i]) for i in numbers if i < len(row)) and row[0]
        if not fits:
            problems.append(f"{name}: a row that does not fit: {'|'.join(row)}")
    return "\n".join(head), [r for r in rows if len(r) in columns]


# the places: 46 kinds (how many and whose they are: tests/open_data_test.py)
_, places = table(PARTS / "map-markers" / "places.txt", {5}, (1, 2, 3))
kinds = {r[0] for r in places}
if len(kinds) < 46 and not not_whole:
    problems.append(f"map-markers/places.txt: {len(kinds)} kinds of 46")

# the homes: ids that saves and other files know
_, homes = table(PARTS / "home" / "homes.txt", {10, 11}, (3, 4, 5, 6, 7, 8))
ids = [r[0] for r in homes]
if len(homes) < 59 or len(ids) != len(set(ids)):
    problems.append(f"home/homes.txt: {len(homes)} homes, {len(ids) - len(set(ids))} ids twice")
for wanted in ("starlet", "yhotel", "manatee", "kingfisher", "sunrise", "capri", "crosstown", "bigday", "fairway", "peacock"):
    if wanted not in ids:
        problems.append(f"home/homes.txt: no home {wanted}, which a save or a test asks for")
if [r[8] for r in homes[:4]] != ["2500", "6000", "9000", "14000"]:
    problems.append("home/homes.txt: the first four are the homes of the first version, for $2,500, $6,000, $9,000 and $14,000: they stand on top")
for r in homes:
    if len(r) == 11 and r[10] not in ("worn", "proven"):
        problems.append(f"home/homes.txt: {r[0]}: {r[10]} is neither worn nor proven")

# homes with rooms, most of them tried by nobody: the head says so, no id of homes.txt, the parts of town are known, and what the story uses has no price
head, rooms = table(PARTS / "home" / "rooms.txt", {15}, (3, 4, 5, 6, 7, 8, 11, 12, 13, 14))
known = [r[0] for r in rooms]
if len(rooms) < 25 or len(set(known) | set(ids)) != len(known) + len(ids) or "NOT TESTED" not in head:
    problems.append(f"home/rooms.txt: {len(rooms)} homes, an id twice, or its head does not say NOT TESTED")
for r in rooms:
    if r[10] not in ("open", "testing", "dark", "look", "guarded", "story") or r[9] not in {h[9] for h in homes} or (r[10] in ("open", "testing", "dark")) != (float(r[8]) > 0):
        problems.append(f"home/rooms.txt: {r[0]}: a state, a part of town or a price that does not fit")

# land, water and air: the agency sells only what the map has, and an id is an id for good
_, lands = table(PARTS / "home" / "grounds.txt", {12, 13}, (3, 4, 5, 6, 7, 8, 11))
on_map = {(float(r[1]), float(r[2])) for r in places}
taken = ids + known + [r[0] for r in lands]
if len(lands) < 31 or len(taken) != len(set(taken)):
    problems.append(f"home/grounds.txt: {len(lands)} places, {len(taken) - len(set(taken))} ids twice, those of homes.txt and rooms.txt counted")
for r in lands:
    if (float(r[3]), float(r[4])) not in on_map:
        problems.append(f"home/grounds.txt: {r[0]}: no place of map-markers/places.txt lies there")
    if r[1] not in ("airstrip", "helipad", "hangar", "dock", "boathouse", "shop", "plot") or r[10] not in ("small", "medium", "large", "-") or len(r) == 13 and r[12] != "worn":
        problems.append(f"home/grounds.txt: {r[0]}: a kind, a size or a last column nobody knows")
    if r[9] not in {h[9] for h in homes}:
        problems.append(f"home/grounds.txt: {r[0]}: {r[9]} is no part of town of homes.txt")

# the furniture: every thing once, with a size a room can take, and marks the mod knows
GROUPS = {"Beds": "bed", "Sofas and chairs": "seat", "Tables": "table", "Storage": "store", "Kitchen": "kitchen", "Bathroom": "bath", "Lamps": "lamp",
          "Electronics": "tech", "Pictures and mirrors": "picture", "Plants": "plant", "Rugs": "rug", "Sport": "sport", "Decoration": "deco",
          "Garden": "garden", "Party and seasonal": "party", "Pets": "pet"}
MARKS = {"seat", "bed", "storage", "garden", "tv", "gun", "arcade", "pet", "light", "front-x", "front+x", "front-y", "front+y"}
head, pieces = table(PARTS / "home" / "pieces.txt", {11}, (4, 5, 6, 7, 9))
for what, column in (("ids", 0), ("names", 2), ("keys", 3)):
    if len(pieces) != len({r[column] for r in pieces}):
        problems.append(f"home/pieces.txt: {len(pieces) - len({r[column] for r in pieces})} {what} twice")
if len(pieces) < 1200 or {r[1] for r in pieces} != set(GROUPS):
    problems.append(f"home/pieces.txt: {len(pieces)} things in {len({r[1] for r in pieces})} groups of {len(GROUPS)}")
for r in pieces:
    marks = r[10].split(",") if r[10] else []
    wrong = [what for what, bad in (
        ("the id is not one of its group", not re.fullmatch(re.escape(GROUPS.get(r[1], "?")) + r"-[1-9]\d*", r[0])),
        ("a name that is no plain English", not re.fullmatch(r"[A-Z][A-Za-z0-9',. -]{2,47}", r[2]) or "_" in r[2]),
        ("the key is no 64-bit number", not re.fullmatch(r"0x[0-9A-F]{16}", r[3]) or int(r[3], 16) < 1 << 32),
        ("a size no room can take", not all(0 < float(v) <= 6 for v in r[4:7]) or max(map(float, r[4:7])) < 0.05),
        ("the lowest point is far from the thing", abs(float(r[7])) > 6),
        ("nothing holds it", r[8] not in ("floor", "wall", "ceiling", "top")),
        ("the price", not r[9].isdigit() or not 1 <= int(r[9]) <= 20000),
        ("a mark nobody knows", any(m not in MARKS and not re.fullmatch(r"seats[2-9]|seats1\d", m) for m in marks) or len(marks) != len(set(marks))),
        ("two fronts", sum(m.startswith("front") for m in marks) > 1)) if bad]
    if wrong:
        problems.append(f"home/pieces.txt: {r[0]} {r[2]}: {'; '.join(wrong)}")
# names of models are written like prop_am_sofa_01a: none of them belongs into a release
if re.search(r"\b(prop|mint|veg|excon)_\w+", (PARTS / "home" / "pieces.txt").read_text(encoding="utf-8")):
    problems.append("home/pieces.txt: the name of a model of the game is in it")

# the goals: one table, two copies
one, two = ((SCRIPTS / m / "goals.txt").read_bytes() for m in ("courier", "taxi"))
if one != two:
    problems.append("goals.txt: the copies of Courier jobs and Taxi fares differ")
# the measured water of the marinas: one table, two copies
one, two = ((SCRIPTS / m / "water.txt").read_bytes() for m in ("my-boat", "harbour"))
if one != two:
    problems.append("water.txt: the copies of My boat and Harbour jobs differ")
head, goals = table(SCRIPTS / "courier" / "goals.txt", {4}, (1, 2, 3))
if len(goals) < 10 or "CC BY 4.0" not in head:
    problems.append(f"courier/goals.txt: {len(goals)} goals, or no licence in its head")

head, clinics = table(PARTS / "injuries" / "clinics.txt", {5}, (2, 3, 4))
if len(clinics) != 12 or "CC BY 4.0" not in head:
    problems.append(f"injuries/clinics.txt: {len(clinics)} clinics of twelve, or no licence in its head")
_, hospitals = table(PARTS / "hospital" / "hospitals.txt", {5}, (2, 3, 4))
if [r[:2] for r in hospitals] != [r[:2] for r in clinics]:
    problems.append("hospital/hospitals.txt and injuries/clinics.txt do not name the same hospitals")
# their doors, reckoned from the map: one table, two copies
one, two = ((PARTS / p / "doors.txt").read_bytes() for p in ("hospital", "injuries"))
if one != two:
    problems.append("doors.txt: the copies of Hospital and Injuries differ")
_, doors = table(PARTS / "hospital" / "doors.txt", {9}, (1, 2, 3, 4, 5, 6, 7, 8))
if [r[0] for r in doors] != [r[0] for r in hospitals]:
    problems.append("hospital/doors.txt and hospital/hospitals.txt do not name the same hospitals")

# City rhythm: a kind for every part of town
_, malls = table(PARTS / "city-rhythm" / "malls.txt", {3}, (1, 2))
_, districts = table(PARTS / "city-rhythm" / "districts.txt", {2}, ())
for name, kind in districts:
    if kind not in ("town", "night", "work", "country"):
        problems.append(f"city-rhythm/districts.txt: {name}: no kind {kind}")
names = [r[0] for r in districts]
if len(names) != len(set(names)) or len(malls) < 15:
    problems.append(f"city-rhythm: {len(names) - len(set(names))} parts of town twice, {len(malls)} shopping centres")

# every folder that is a mod of its own can be passed on alone: with the address of the licence and the notice it asks for
texts = {}
for manifest in sorted(SCRIPTS.rglob("manifest.ini")):
    path = manifest.parent / "LICENSE.txt"
    text = path.read_text(encoding="utf-8") if path.exists() else ""
    texts[text] = manifest.parent.name
    if "https://polyformproject.org/licenses/noncommercial/1.0.0" not in text or "\nRequired Notice: Copyright (c) " not in text:
        problems.append(f"{manifest.parent.name}/LICENSE.txt: not there, or without the address of the licence or the Required Notice line")
if len(texts) > 1:
    problems.append(f"LICENSE.txt: not the same in every mod: {', '.join(texts.values())}")

for p in problems:
    print(p)
if problems:
    sys.exit(f"mod_tables_test: FAIL, {len(problems)} problem(s)")
if not_whole:
    print(f"mod_tables_test: PASS, but SKIPPED as a whole: NOT COMPLETE, to be put back before a release: {', '.join(not_whole)}")
    sys.exit(0)
print(f"mod_tables_test: PASS ({len(places)} places, {len(homes)} homes, {len(pieces)} pieces of furniture, {len(goals)} goals, {len(clinics)} clinics, {len(districts)} parts of town)")
