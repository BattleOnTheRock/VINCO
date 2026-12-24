#!/usr/bin/env python3
"""The tables of the Lua mods: whole, readable, and the copies alike.

    python -I tests/mod_tables_test.py [source folder]

places.txt (Map markers), homes.txt (Home and sleep), goals.txt (Courier jobs and Taxi fares, the same file twice), clinics.txt (Injuries),
districts.txt and malls.txt (City rhythm); and the licence note LICENSE.txt in every mod. A table whose head says NOT COMPLETE stands in for one that has to come back before a release. Everything else in it is tested all the same,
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

# the goals: one table, two copies
one, two = ((SCRIPTS / m / "goals.txt").read_bytes() for m in ("courier", "taxi"))
if one != two:
    problems.append("goals.txt: the copies of Courier jobs and Taxi fares differ")
head, goals = table(SCRIPTS / "courier" / "goals.txt", {4}, (1, 2, 3))
if len(goals) < 10 or "CC BY 4.0" not in head:
    problems.append(f"courier/goals.txt: {len(goals)} goals, or no licence in its head")

head, clinics = table(PARTS / "injuries" / "clinics.txt", {5}, (2, 3, 4))
if len(clinics) != 13 or "CC BY 4.0" not in head:
    problems.append(f"injuries/clinics.txt: {len(clinics)} clinics of thirteen, or no licence in its head")
_, hospitals = table(PARTS / "hospital" / "hospitals.txt", {5}, (2, 3, 4))
if [r[:2] for r in hospitals] != [r[:2] for r in clinics]:
    problems.append("hospital/hospitals.txt and injuries/clinics.txt do not name the same hospitals")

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
print(f"mod_tables_test: PASS ({len(places)} places, {len(homes)} homes, {len(goals)} goals, {len(clinics)} clinics, {len(districts)} parts of town)")
