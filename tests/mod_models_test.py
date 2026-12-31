"""Every model a built-in mod names is one we have read in the game: it stands in VINCO_ModelNames.tsv.

    python -I tests/mod_models_test.py [source folder]

People, animals and things are known by the way their names are built. Cars, whose names are plain words, are taken from the lists named below.
A name nobody has is no error in the game: vh.find_model answers nothing, and the person or car never comes. That is why it is looked for here.
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
SCRIPTS = ROOT / "mods-builtin" / "scripts"
PARTS = SCRIPTS / "better-life" / "parts"
names = {}
for line in (ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8").splitlines():
    cells = line.split("\t")
    if len(cells) >= 4 and not line.startswith("#"):
        shown = cells[3].lower()                       # a car: "Airport Bus (airbus)"
        names[re.sub(r"^.*\((\w+)\)$", r"\1", shown)] = cells[0]
assert len(names) > 3000, f"{len(names)} names"
bad, seen = [], set()


def want(name, where):
    seen.add(name)
    if name.lower() not in names:
        bad.append(f"{where}: {name}")


for path in sorted(SCRIPTS.rglob("*.lua")):
    if path.name.endswith("test.lua"):  # the tests make up some of their own
        continue
    text = path.read_text(encoding="utf-8")
    where = path.relative_to(SCRIPTS).as_posix()
    for m in re.finditer(r'"((?:[acsgu]_[mfx]_[a-z0-9]_[a-z0-9_]+|a_c_[a-z0-9_]+|prop_[a-z0-9_]+))"', text):
        searched = text[max(0, m.start() - 6):m.start()] == ":find("  # a part of a name that is looked for in the names of others
        if not searched and not m[1].endswith("_"):  # a beginning, put together with something
            want(m[1], where)
    for m in re.finditer(r"\b(?:cars|boats|models?)\s*=\s*\{([^{}]*)\}", text):
        for name in re.findall(r'"([a-z][a-z0-9_]+)"', m[1]):
            want(name, where)
for line in (PARTS / "market" / "cars.txt").read_text(encoding="utf-8").splitlines():
    if line and not line.startswith(("#", "class")):
        want(line.split("|")[1].strip(), "better-life/parts/market/cars.txt")
if bad:
    print("\n".join(sorted(set(bad))))
    sys.exit(f"mod_models_test: FAIL, {len(set(bad))} names nobody has read in the game")
print(f"mod_models_test: PASS ({len(seen)} models named, all of them known)")
