# studio/data/model_index.inc, the list of models of VincoStudio.dll, without the game's files: every number in range, names sorted and unique, every row
# of tools/studio_models/*.tsv covered. Then the self-test of its generator, tools/make_model_index.py.
#   python tests/model_index_test.py [source folder]
import csv
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else __file__).resolve()
ROOT = ROOT if len(sys.argv) > 1 else ROOT.parent.parent
PAGE, LIMITS = 4096, dict(packed=64 << 20, system=16 << 20, graphics=64 << 20)

text = (ROOT / "studio/data/model_index.inc").read_text(encoding="utf-8")
sizes = [int(n) for n in re.search(r"^// Game build [\d.]+; levels\.rpf (\d+) bytes, data\.rpf (\d+) bytes\.$", text, re.M).groups()]


def block(name):
    body = re.search(rf"^static const \w+ {name}\[\] = {{[^\n]*\n(.*?)^}};$", text, re.M | re.S)
    assert body, f"{name} is not in the file"
    return [line.split("  //")[0].rstrip(",") for line in body[1].splitlines()]


def table(name):
    lines = [x for x in (ROOT / "tools/studio_models" / name).read_text(encoding="utf-8").splitlines() if x and not x.startswith("#")]
    return list(csv.DictReader(lines, delimiter="\t", quoting=csv.QUOTE_NONE, restval=""))


def rows(name, form):
    out = []
    for line in block(name):
        m = re.fullmatch(form, line)
        assert m, f"{name}: this row is not understood: {line}"
        out.append(m.groups())
    return out


def rising(what, values):
    for a, b in zip(values, values[1:]):
        assert a < b, f"{what}: {b} stands behind {a}"


# ---- the models
files = [(n, int(a), int(p), int(k), int(s), int(g)) for n, a, p, k, s, g in rows("kFiles", r'\{"([a-z0-9_]+)",([01]),(\d+),(\d+),(\d+),(\d+)\}')]
names = [f[0] for f in files]
rising("models", names)
places = []
for name, archive, page, packed, system, graphics in files:
    assert page > 0 and page * PAGE + packed <= sizes[archive], f"{name}: lies outside of its archive"
    assert 16 < packed <= LIMITS["packed"] and 0xB0 <= system <= LIMITS["system"] and 0 <= graphics <= LIMITS["graphics"], f"{name}: a size that cannot be"
    places.append((archive, page, page + -(-packed // PAGE), name))
places.sort()
for a, b in zip(places, places[1:]):
    assert a[0] != b[0] or a[2] <= b[1], f"{a[3]} and {b[3]} lie on the same pages"

# ---- the vehicles: the rows of the table, nothing else
vehicles = rows("kVehicles", r'\{"([a-z0-9_]+)",(\d+),(-1|\d+),(-1|\d+),(-1|\d+)\}')
wanted = {v["name"]: v for v in table("vehicles.tsv")}
rising("vehicles", [v[0] for v in vehicles])
assert len(vehicles) == len(wanted) == 327 and {v[0] for v in vehicles} == set(wanted), "the vehicles are not those of vehicles.tsv"
for name, *numbers in vehicles:
    for column, number in zip(("body", "bed", "rim", "tyre"), map(int, numbers)):
        assert number < len(files), f"{name}: {column} {number} does not exist"
        assert (names[number] if number >= 0 else "") == wanted[name][column], f"{name}: {column} is another one than in vehicles.tsv"

# ---- the weapons and tools with their parts
parts = [(int(a), int(b)) for line in block("kParts") for a, b in re.findall(r"\{(\d+),([0-3])\}", line)]
assert "".join(f"{{{a},{b}}}," for a, b in parts) == "".join(line + "," for line in block("kParts")), "a row of kParts is not understood"
assert all(a < len(files) for a, _ in parts), "a part that does not exist"
items = [(int(k, 16), int(f), int(c)) for k, f, c in rows("kItems", r"\{0x([0-9A-F]{8}),(\d+),(\d+)\}")]
weapons = {int(w["key"], 16): w for w in table("weapons.tsv")}
known = {k for k, w in weapons.items() if w["kind"] != "-"}
rising("items", [i[0] for i in items])
assert len(items) == len(known) == 114 and {i[0] for i in items} == known, "the items are not those of weapons.tsv"
first = 0
for key, begin, count in items:
    w = weapons[key]
    assert count > 0, f"{key:08X}: no part"
    assert begin == first, f"{key:08X}: its parts do not follow those of the item before"
    first += count
    own = [names[a] for a, _ in parts[begin:begin + count]]
    assert own[0] == w["model"], f"{key:08X}: begins with {own[0]}, not with {w['model']}"
    assert len(own) == len(set(own)), f"{key:08X}: a part stands there twice"
    assert count == 1 + len(w["expected_parts"].split()), f"{key:08X}: {count} parts, {1 + len(w['expected_parts'].split())} are expected"
    assert (count == 1) == (parts[begin][1] == 0), f"{key:08X}: the tone does not fit its number of parts"
assert first == len(parts), "parts that belong to no item"

# ---- nothing that nobody uses
used = {int(n) for v in vehicles for n in v[1:]} | {a for a, _ in parts}
assert used - {-1} == set(range(len(files))), "models that nothing needs"

done = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tools/make_model_index.py"), "--selftest"], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=300)
assert done.returncode == 0, "make_model_index.py --selftest:\n" + done.stdout[-3000:] + done.stderr[-3000:]
print(f"model index: {len(files)} models, {len(vehicles)} vehicles, {len(items)} items with {len(parts)} parts; {done.stdout.strip().splitlines()[-1]}")
