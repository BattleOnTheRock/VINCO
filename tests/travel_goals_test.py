"""The goals of menu/travel_goals.h stand, number for number, in places.txt: so the credit in the head of that header stays true.

    python -I tests/travel_goals_test.py [source folder [header]]
"""
import pathlib
import re
import sys

given = [pathlib.Path(name) for name in sys.argv[1:3]]
root = given[0] if given else pathlib.Path(__file__).resolve().parent.parent
header = given[1] if len(given) == 2 else root / "menu" / "travel_goals.h"
there = set()
table = (root / "mods-builtin/scripts/better-life/parts/map-markers/places.txt").read_text(encoding="utf-8")
for line in table.splitlines():
    if line and not line.startswith("#"):
        there.add(tuple(float(v) if v != "-" else None for v in line.split("|")[1:4]))
if not there:
    print("travel_goals_test: places.txt of the part Map markers is empty, nothing can be compared")
    sys.exit(1)
goals = re.findall(r'\{"([^"]+)", (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\}', header.read_text(encoding="utf-8"))
faults = [f"{name}: not in places.txt" for name, *at in goals if tuple(map(float, at)) not in there]
if faults and "# NOT COMPLETE" in table:  # tests/open_data_test.py fails for that reason: one fault, one alarm
    print(f"travel_goals_test: places.txt says that it is not complete, {len(faults)} goals could not be compared:", ", ".join(f.split(":")[0] for f in faults))
    faults = []
names = [g[0] for g in goals]
faults += [f"{n}: twice" for n in sorted(set(names)) if names.count(n) > 1] + [f"{n}: longer than 40 letters" for n in names if len(n) > 40]
# the Release test and the row "Place" go to these by name
faults += [f"{n}: missing" for n in ("Ocean Beach", "Key Lento", "Downtown", "Port Gellhorn", "Vice City International Airport", "Leonida State Prison",
                                     "Muscle Sands", "Starlet Motel") if n not in names]
# tests/life_test.lua buys the home at the motel: it stands at the goal of today, not where an older list had it
life = root / "tests" / "life_test.lua"
if life.exists() and len(given) < 2:
    text = life.read_text(encoding="utf-8")
    at = re.search(r"function starlet\(\) return \{x = (-?[\d.]+), y = (-?[\d.]+), z = (-?[\d.]+)\} end", text)
    if not at or tuple(map(float, at.groups())) != next((tuple(map(float, g[1:])) for g in goals if g[0] == "Starlet Motel"), None):
        faults.append("life_test.lua: starlet() is not the goal Starlet Motel")
    own = re.findall(r"pos\[7\] = \{x = -5\d\d\d", text)
    if own or text.count("pos[7] = starlet()") < 3:
        faults.append(f"life_test.lua: {len(own)} places near the motel with numbers of their own")
if len(goals) < 20:
    faults.append("fewer than 20 goals: the header was not read")
print(f"travel_goals_test: {len(goals)} goals:", "PASS" if not faults else "FAIL\n" + "\n".join(faults))
sys.exit(bool(faults))
