"""The few lists of our own round the game's live lists: classes, groups, kinds and places in menu/game/goods_groups.h and carparts.cpp.
Always: each number once, each title translated. Where the specification lies beside the source (the developer's machine): the same
rules, places and numbers as its generator, whose own test runs too. A player's copy or a copy from the repository says "not run"."""
import importlib.util
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from shared import joaat

GROUPS = (ROOT / "menu/game/goods_groups.h").read_text(encoding="utf-8")
CARPARTS = (ROOT / "menu/game/carparts.cpp").read_text(encoding="utf-8")
passed = failed = 0


def check(what, ok, detail=""):
    global passed, failed
    passed, failed = passed + bool(ok), failed + (not ok)
    if not ok:
        print(f"FAIL  {what}  -> {detail}")


def number(text, names):
    """0x12345678, 0, joaat("word") or a name like type::food."""
    text = text.strip()
    if m := re.fullmatch(r'joaat\("([^"]+)"\)', text):
        return joaat(m[1])
    return names[text] if text in names else int(text, 0)


def constants(space):
    """The numbers of `namespace <space> { inline constexpr uint32_t a = 1, b = joaat("c"); }`"""
    body = re.search(rf"namespace {space} \{{(.*?)\n?\}}", GROUPS, re.S)[1]
    body = re.sub(r"//[^\n]*", "", body)
    return {f"{space}::{n}": number(v, {}) for n, v in re.findall(r'(\w+) = (joaat\("[^"]+"\)|0x[0-9A-Fa-f]+)', body)}


def table(name, source=GROUPS):
    start = source.index(name + "[] = {")
    return source[start:source.index("};", start)]


names = {}
for space in ("cls", "type", "tag", "label", "effect"):
    found = constants(space)
    check(f"{space}: each number once", len(set(found.values())) == len(found) > 0, found)
    names.update(found)

group_keys = re.findall(r'\{"(\w+)", *"([^"]+)"\}', table("kGroups"))
rules = [(g, number(c, names), number(t, names), number(tag, names)) for g, c, t, tag in re.findall(r"\{Group::(\w+), ([^,]+), ([^,]+), ([^}]+)\}", table("kGroupRules"))]
never = {int(x, 16) for x in re.findall(r"0x[0-9A-F]{8}", re.search(r"kNeverOffered\[\] = \{([^}]*)\}", GROUPS)[1])}
kinds = re.findall(r'\{Kind::(\w+), "([^"]+)", (\w+), (\w+)\}', table("kKinds"))
finish_types = {int(t, 16): f for t, f in re.findall(r"\{(0x\w+), Family::(\w+)\}", table("kFinishTypes"))}
guns = re.findall(r'"(\w+)"', table("kGuns"))
# Places the specification does not know. The numbers are the game's, out of the lists it gave on 2026-12-24; a word is only taken when it has that number.
SEEN = {
    "rims": 0x5FBD8E4D, "rims_rear": 0xCD3C05E8, "rims_stickers_spokes": 0x5461695B, "tyres": 0x85BE39BE, "tyres_rear": 0xCDAD26D9, "tyres_tread_rear": 0xFB87B9B9,
    "tyres_tread_sticker": 0x5247AAE2, "brakediscs_rear": 0xEE557CC2, "calipers_front": 0x98B9B49A, "calipers_rear": 0xC98DBEA6, "paint1_type": 0xC22B0BD3,
    "paint2_type": 0x1FD596CB, "paint3_type": 0xDD9E4400, "paint4_type": 0x6791DBB5, "livery_roof": 0x673756C7, "livery_bumper_f": 0x5C58C50C,
    "livery_bumper_r": 0xF5EF783F, "wing_l": 0x15C4CA9B, "wing_r": 0x32418394, "doors_front": 0x00137DC6, "doors_rear": 0xD318B641, "grill": 0xF7DF3BD4,
    "chassis": 0xD418625E, "cargo": 0xF225A922, "dirt": 0x18824E6B, "restoration_bumper_f": 0x76CB71B7, "restoration_bumper_r": 0xA308CA35,
    "restoration_bonnet": 0xC4B2FB37, "restoration_wings": 0xD8E5283B, "restoration_skirts": 0x5016C2C5, "restoration_doors": 0x8A121327, "restoration_boot": 0xFCA9414C,
    "restoration_grill": 0x3715E740, "restoration_trim": 0x4AD94F0D, "restoration_chassis": 0xBA158183, "lights_rims_rear": 0x2BA6699F, "seat_lf": 0x5BF3AA11,
    "seat_rf": 0xB05E2751, "propset_interior_seat": 0x4ACFF0EB, "plate_front": 0x18ACF659, "plate_front_rear": 0xA239AC32}
own_only = [joaat(w) for w in re.findall(r'joaat\("(\w+)"\)', table("kOwnOnly", CARPARTS))]
short = {joaat(w): t for w, t in re.findall(r'if \(place == joaat\("(\w+)"\)\) return "([^"]+)";', CARPARTS)}  # what a part without words is called instead of the title
shared = re.findall(r'\{"(\w+)", "(\w+)"\}', table("kSharedVersions"))
places = [(number(p, {}), t, g) for p, t, g in re.findall(r'\{(joaat\("[^"]+"\)|0x[0-9A-F]+), "([^"]+)", Group::(\w+)\}', table("kPlaces", CARPARTS))]
car_groups = {k: (t, a == "true") for k, t, a in re.findall(r'\{"(\w+)", "([^"]+)", (true|false), Tile::(?:\w+)\}', CARPARTS)}

check("15 groups, in the order of the enum", [k for k, _ in group_keys] == re.search(r"enum class Group : uint8_t \{ ([^}]*?), none", GROUPS)[1].split(", ") and len(group_keys) == 15, group_keys)
check("17 rules, every group has one", len(rules) == 17 and {r[0] for r in rules} == {k for k, _ in group_keys}, rules)
check("8 goods are never offered", len(never) == 8)
for column, what in ((2, "tag"), (3, "place")):
    used = [k[column] for k in kinds if k[column] != "0"]
    check(f"each {what} of a kind once", len(set(used)) == len(used) > 9, used)
check("28 kinds, in the order of the enum", [k[0] for k in kinds] == re.findall(r"\w+", re.search(r"enum class Kind : uint8_t \{(.*?)\}", GROUPS, re.S)[1]) and len(kinds) == 28, kinds)
check("guns: once each, sorted", guns == sorted(set(guns)) and len(guns) == 71, len(guns))
check("versions in a shared slot belong to guns we know", len(shared) == 2 and {g for g, _ in shared} <= set(guns), shared)
check("220 places, each once, with a title of its own", len({p[0] for p in places}) == len(places) == 179 + len(SEEN) == 220 and len({p[1] for p in places}) == 220, len(places))
check("the words of the places seen in the game are right", not [w for w, n in SEEN.items() if joaat(w) != n], [w for w, n in SEEN.items() if joaat(w) != n])
check("they are in the table", set(SEEN.values()) <= {p[0] for p in places}, [w for w, n in SEEN.items() if n not in {p[0] for p in places}])
open_to_all = {p for p, _, g in places if car_groups[g][1]}
check("in a group that is open to every vehicle they keep to the vehicle's own list, and nothing else does", set(own_only) == set(SEEN.values()) & open_to_all and len(own_only) == 17, len(own_only))
check("the rims and what the game calls wheels: two titles, and the parts of both keep different names", [t for p, t, _ in places if p in (SEEN["rims"], joaat("wheels"))] == ["Rims", "Complete wheels"]
      and short == {joaat("wheels"): "Rims", SEEN["rims"]: "Rim"}, short)
check("a group for each place", {p[2] for p in places} <= set(car_groups) and len(car_groups) == 13, car_groups)

# Every title has its German and Spanish words: in lang/, or (before a package is merged) in its list. A part whose words the game has not
# loaded is called by its place and a number ("Hood 2"), and paint has its colour behind it: that is one text for the table.
waiting = [line.split("\t") for extra in sorted((ROOT / "menu/forward").glob("*.lang.tsv")) for line in extra.read_text(encoding="utf-8").splitlines()]
for column, language in enumerate(("de", "es"), 1):
    known = dict(line.split(" => ", 1) for line in (ROOT / f"lang/{language}.txt").read_text(encoding="utf-8").splitlines() if " => " in line)
    known.update((line[0], line[column]) for line in waiting if len(line) == 3)
    titles = [t for _, t in group_keys] + [t for _, t, _ in places] + [t for t, _ in car_groups.values()] + ["gun: " + k[1] for k in kinds]
    missing = [t for t in titles if t not in known and re.sub(r"\d+", "#", t) not in known]
    check(f"titles in lang/{language}.txt", not missing, missing)
    stand_ins = [short.get(p, t) + " 12" for p, t, _ in places] + [t + " 12  {}" for _, t, g in places if g == "paint"]
    missing = [t for t in stand_ins if re.sub(r"\d+", "#", t) not in known]
    check(f"a title with a number behind it in lang/{language}.txt", not missing, missing)
    wrong = [t for t in stand_ins if known.get(form := re.sub(r"\d+", "#", t), form).count("#") != form.count("#")]
    check(f"it keeps its numbers, {language}", not wrong, wrong)
    long = [(t, known[t]) for t in titles if not t.startswith("gun: ") and len(known.get(t, "")) > max(24, len(t))]
    check(f"no title too long for the box of a choice, {language}", not long, long)

# A file that does nothing but pull in another one is there for somebody.
sources = {p: p.read_text(encoding="utf-8", errors="replace") for d in ("menu", "tests") for p in (ROOT / d).rglob("*") if p.suffix in (".cpp", ".h", ".inc")}
pulled_in = {m.rsplit("/", 1)[-1] for text in sources.values() for m in re.findall(r'#include "([^"]+)"', text)}
idle = [p.name for p, text in sources.items() if re.fullmatch(r'#include "[^"]+"', re.sub(r"//[^\n]*", "", text).strip()) and p.name not in pulled_in]
check("no file is left that pulls in another one for nobody", not idle, idle)

# ---- Against the specification and its generator
spec = next((p / "spec/kerosene/make_tables.py" for p in ROOT.parents if (p / "spec/kerosene/make_tables.py").exists()), None)
if spec:
    loader = importlib.util.spec_from_file_location("make_tables", spec)
    make = importlib.util.module_from_spec(loader)
    sys.dont_write_bytecode = True
    loader.loader.exec_module(make)
    # The films stand before the cards here: a film has the type of the collectibles, too.
    theirs = [(g, c or 0, t or 0, tag or 0) for g, _, c, t, tag in make.ITEM_RULES]
    check("the same rules for the groups", sorted(theirs) == sorted(rules), set(theirs) ^ set(rules))
    check("the same order, but for the films", [r for r in theirs if r[0] != "films"] == [r for r in rules if r[0] != "films"])
    check("the same titles", {(g, t) for g, t, *_ in make.ITEM_RULES} == set(group_keys), group_keys)
    check("the same label and tag", names["label::group"] == make.LABEL_GROUP and names["tag::card"] == make.TAG_CARD)
    check("the same kinds by tag", {int(k[2], 16): k[0] for k in kinds if k[2] != "0"} == make.PART_TAGS)
    check("the same types of finishes", {t: {"pattern": "camo"}.get(f, f) for t, f in finish_types.items()} == make.FINISH_TYPES)
    check("the same effects", {v: n.split("::")[1] for n, v in names.items() if n.startswith("effect::")} == make.WEAPON_EFFECTS)
    check("the same types of standouts and tyres", (names["type::standout"], names["type::tyres"]) == (make.TYPE_STANDOUT, make.TYPE_TYRES))
    own = make.read_places(make.PLACES)
    other = {0x63E56DDF: "Car body", 0xD450D996: "Cargo",  # "Body" and "Load" mean something else in the menu's texts
             joaat("wheels"): "Complete wheels"}  # the rims are in another place: SEEN
    mine = {p: (t, g, "all" if car_groups[g][1] else "own") for p, t, g in places if p not in SEEN.values()}
    listed = {}
    group = ""
    for line in make.PLACES.read_text(encoding="utf-8").splitlines():
        if m := re.match(r"\[(\w+) (\w+)\]", line):
            group = m.groups()
        elif "\t" in line and not line.startswith("#"):
            word, title = line.split("\t")
            hash_ = int(word, 16) if word.startswith("0x") else joaat(word)
            listed[hash_] = (other.get(hash_, title), *group)
    check("the same places, titles and groups", listed == mine and set(own) == set(mine), {k: (listed.get(k), mine.get(k)) for k in set(listed) ^ set(mine)})
    run = subprocess.run([sys.executable, "-I", "-B", str(spec), "--selftest"], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=120)
    check("the generator's own test", run.returncode == 0, (run.stdout + run.stderr)[-600:])
else:
    print("not run: the comparison with the specification (it is not beside this source)")
print(f"tables_test: {'FAIL' if failed else 'PASS'}, {passed} passed, {failed} failed")
sys.exit(bool(failed))
