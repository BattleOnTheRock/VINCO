#!/usr/bin/env python3
"""Makes menu/landmarks.h, menu/mission_starts.h and menu/weaponlist.h.

    python -I tools/make_lists.py                  all three into menu/
    python -I tools/make_lists.py OUT              into the folder OUT
    python -I tools/make_lists.py --check          writes nothing; exit code 1 when a file is not what this program would write
    python -I tools/make_lists.py --self-test
    ... --places FILE    another places.txt (default: the one of the part "Map markers")
    ... --weapons FILE   another weapon table (default: data/names/weapons.tsv; an export of the running game has the same columns)
    ... --missions FILE  where the starting points of missions stand. Default: menu/mission_starts.h itself, their only home: they are
                         somebody else's list, so only the form of that file is made here
    ... --old FILE       also compares with an older weaponlist.h and writes OUT/renamed_rows.tsv: old and new label of every weapon
                         whose name differs. They belong into the table of menu/row_names.h, else people lose their pinned rows.
                         A label that another weapon still has is no such pair: it would lead the pins of that one away
    python -I tools/make_lists.py --self-test      the rules for weapons and the checks, tried on small tables

Nothing is written when something is wrong with the lists.
"""
from __future__ import annotations

import argparse
import collections
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import shared  # noqa: E402  (run with -I, so the folder of the tools is not searched by itself)

MENU = HERE.parent / "menu"
PLACES = HERE.parent / "mods-builtin" / "scripts" / "better-life" / "parts" / "map-markers" / "places.txt"
WEAPONS = HERE.parent / "data" / "names" / "weapons.tsv"

# ---- places ----------------------------------------------------------------------------------------------------------
# title of the section, kinds of places.txt that go into it
PLACE_GROUPS = [
    ("Sights", ("sight", "church")),
    ("Stadiums and race tracks", ("stadium",)),
    ("Airfields", ("plane",)),
    ("Public buildings", ("civic", "court", "prison")),
]
NO_NAME = {"Cave", "Cove", "Iguana", "Intersection", "Fingerpost", "Atlantic Ocean", "Gulf of Leonida"}  # says nothing, or is no spot


def places(path: pathlib.Path):
    by_kind = collections.defaultdict(list)
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        try:
            kind, x, y, z, name = line.split("|", 4)
            if z == "-":
                continue  # no height known: no place to be put down at
            by_kind[kind].append((name.strip(), float(x), float(y), float(z)))
        except ValueError:  # the list is kept by hand: say where, not a traceback
            sys.exit(f"make_lists: {path}:{number}: not a line of the form kind|x|y|z|name: {line[:120]}")
    out = []
    for title, kinds in PLACE_GROUPS:
        rows = sorted((r for k in kinds for r in by_kind[k] if r[0] not in NO_NAME), key=lambda r: (r[0].lower(), r[1]))
        out.append((title, numbered(rows)))
    return out


def missions(path: pathlib.Path):
    """name and position of every row, digit for digit as they stand there"""
    rows = re.findall(r'\{"((?:[^"\\]|\\.)*)",\s*(-?[\d.]+)f,\s*(-?[\d.]+)f,\s*(-?[\d.]+)f\}', path.read_text(encoding="utf-8"))
    return sorted(((n.replace('\\"', '"'), x, y, z) for n, x, y, z in rows), key=lambda r: r[0].lower())


def numbered(rows):
    """The same name twice in one list gets a number: a row is found by its name."""
    often = collections.Counter(r[0] for r in rows)
    count = collections.Counter()
    out = []
    for r in rows:
        name = r[0]
        if often[name] > 1:
            count[name] += 1
            name = f"{name} {count[name]}"
        out.append((name, *r[1:]))
    return out


# ---- weapons ---------------------------------------------------------------------------------------------------------
# The table: number, name, class ..., source. Source N = names of the open list gta6-hash-database (MIT), class a plain word.
# Source E = export of the running game: names and classes as they stand on the weapons' cards ("Carbine Rifle").
# The headings of the page in the order a player reads them: what is fired from one hand, what takes two, what is heavy, what is thrown,
# what is swung; behind them the things that are no weapons. The first word is the name of the heading in the source: everybody asks for
# that one, so a heading may be worded anew (with its old rows as pairs in menu/row_names.h).
SHELVES = [
    ("pistols", "Pistols"),
    ("revolvers", "Revolvers"),
    ("signals", "Flare and stun guns"),
    ("smgs", "Submachine guns"),
    ("assaultRifles", "Assault rifles"),
    ("tacticalRifles", "Tactical rifles"),
    ("sniperRifles", "Sniper rifles"),
    ("shotguns", "Shotguns"),
    ("machineGuns", "Machine guns"),
    ("launchers", "Launchers"),
    ("explosives", "Grenades and bombs"),
    ("melee", "Melee weapons"),
    ("sports", "Sports and games"),
    ("tools", "Tools and gadgets"),
]
NO_WEAPONS = {"sports", "tools"}  # with one of these in the hands, choosing "unarmed" kept switching to it: only given when asked for
CLASS, THING = 0, 1  # what a rule looks at: the class in the table, or the words of the name
# The first rule that fits decides; words are whole words, a plural counts as well. A class that says what a gun is comes first. "Melee"
# comes late, because a golf club is swung, too. What no rule fits stops the program: nothing is put under a heading for leftovers.
RULES = [
    (CLASS, "shotgun", "shotguns"),
    (CLASS, "machine pistol|smg|submachine gun|pdw", "smgs"),
    (CLASS, "revolver", "revolvers"),
    (CLASS, "flare gun|flare pistol|stun gun|taser", "signals"),
    (CLASS, "pistol|handgun", "pistols"),
    (CLASS, "launcher", "launchers"),
    (CLASS, "machine gun|lmg", "machineGuns"),
    (CLASS, "sniper|sniper rifle|bolt-action rifle|hunting rifle", "sniperRifles"),
    (CLASS, "tactical rifle|marksman rifle", "tacticalRifles"),
    (CLASS, "assault rifle|carbine|bullpup rifle", "assaultRifles"),
    (CLASS, "thrown|throwable|grenade|explosive", "explosives"),
    (CLASS, "sport|sporting good", "sports"),
    (CLASS, "tool", "tools"),
    (THING, "golf|golfclub|football|basketball|volleyball|racket|disc|fishing rod|easter egg", "sports"),
    (THING, "flashlight|binocular|camera|detector|fuelcan|gas can", "tools"),
    (THING, "flaregun|flare gun|flasher|shocker|stun gun|taser", "signals"),
    (CLASS, "melee|knife|blade|club", "melee"),
    (THING, "shotgun", "shotguns"),
    (THING, "smg", "smgs"),
    (THING, "revolver", "revolvers"),
    (THING, "pistol", "pistols"),
    (THING, "launcher", "launchers"),
    (THING, "lmg|machine gun", "machineGuns"),
    (THING, "sniper rifle", "sniperRifles"),
    (THING, "tactical rifle", "tacticalRifles"),
    (THING, "assault rifle", "assaultRifles"),
    (THING, "grenade|bomb|molotov|mine", "explosives"),
    (THING, "knife|switchblade|machete|cleaver|bat|baton|knuckle|cue|pipe|crowbar|shovel|spade|spanner|wrench|pipewrench|torquewrench"
            "|hammer|sledgehammer|mallethammer|toolhammer|hammerlady|mallet", "melee"),
]
RULES = [(where, re.compile(rf"\b(?:{words})s?\b", re.I), shelf) for where, words, shelf in RULES]
NOT_A_WEAPON = {
    0x5595784F,  # empty hands
    0xF0C8AEDA, 0xE55C5763, 0xCA18897A,  # what animals fight with
    0xB6BBBE49, 0x7834603F, 0x673FE88A, 0xDFD9E0BA, 0xE107D85A, 0xF575FF13,  # names of the list that no weapon of the game carries
}
# Two things the list does not have. Both were in our list before; number = name hash of the item.
BY_HAND = {0x3DEF9F33: ("Switchblade", "Melee"), 0xD17E2826: ("Metal Detector", "Tools")}
# Our own names. The first two tables count for every source, NAMES_N only where the open list has a developer's word (N).
GLASSES = {0x9B1C613C: "Classic Binoculars", 0xA120AF7B: "Modern Binoculars"}  # both are called the same
# Second pieces of a thing, and things made for one mission. They lie beside their siblings, so the name says what is different, and they are
# given one by one only: no set, no row for all of a heading hands them out.
SINGLES = {0xB46F4EFE: "Girardi ES18 Burst", 0x535741A4: "Wrench 2", 0x9BFBEA47: "Small Football", 0x74FBF8D2: "Small Golf Putter",
           0xB77A8708: "Easter Egg Ball"}
CLUB = re.compile(r"\bgolf (driver|iron|putter|wedge)\b", re.I)  # the open list tells the clubs apart, the game's cards do not
NAMES_N = {0x98E79C22: "Chef's Knife", 0x3BB4EDF6: "Claw Hammer", 0xF59F9D17: "Claw Hammer", 0x573FE73A: "Claw Hammer", 0xD5B28DE0: "Cleaver",
           0x92B24A47: "Club Hammer", 0x4969611C: "Combat Knife", 0x1F1A340C: "Fillet Knife", 0x72E7B75C: "Mallet", 0x2EDAFB4B: "Pipe",
           0xDC972F17: "Pipe Wrench", 0x2ADA4BA0: "Pipe Wrench", 0xA17B7528: "Survival Knife", 0xC64CC482: "Torque Wrench",
           0x8A545EC9: "Vegetable Knife", 0x6531E559: "Wrench", 0x535741A4: "Wrench", 0xA2FB1CAE: "Gas Can", 0x300AEA9F: "Football",
           0x7B806ACE: "Tennis Racket", 0x48281305: "Wheee Disc", 0xCECD88AB: "Arras Flasher"}
DEVELOPER_WORD = re.compile(r"\s0\d[a-z]?$|\smini$")  # "Hammer 01a": a name nobody should see


def shelf_of(name: str, card: str):
    """The heading a weapon stands under, by its class or, where that says too little, by what the thing is. None: no rule fits."""
    return next((shelf for where, words, shelf in RULES if words.search(name if where == THING else card)), None)


def place_of(key: int, name: str, card: str):
    """-> heading, mark: "single" is only given by its own row, "asked" also with its heading, "" with everything."""
    shelf = shelf_of(name, card)
    return shelf, "single" if key in SINGLES else "asked" if shelf in NO_WEAPONS else ""


def weapon_rows(path: pathlib.Path):
    """number, name, class, source of every line of the table"""
    for line in path.read_text(encoding="utf-8").splitlines():
        cells = line.split("\t")
        if not line.startswith("#") and len(cells) >= 7 and cells[0].startswith("0x"):
            yield int(cells[0], 16), cells[1], cells[2], cells[6]


def club_names(rows):
    """The golf clubs, by the open list: also for an export, where all of them have one name."""
    found = ((key, CLUB.search(name)) for key, name, _, _ in rows)
    return {key: "Golf " + club[1].capitalize() for key, club in found if club}


def weapons(path: pathlib.Path):
    """-> [(heading, [(label, number, mark)])], how many names from where, faults"""
    found, marks = collections.defaultdict(list), {}
    source, faults = collections.Counter(), []
    ours = {**club_names(weapon_rows(WEAPONS)), **GLASSES, **SINGLES}
    rows = [r for r in weapon_rows(path) if r[0] not in NOT_A_WEAPON]
    there = {r[0] for r in rows}
    rows += [(key, name, card, "by hand") for key, (name, card) in BY_HAND.items() if key not in there]
    for key, name, card, mark in rows:
        source[mark] += 1
        label = ours.get(key) or (NAMES_N.get(key) if mark == "N" else None) or name
        if DEVELOPER_WORD.search(label):
            faults.append(f"a name only a developer would write, add it to NAMES_N: 0x{key:08X} {label}")
        shelf, marks[key] = place_of(key, name, card)
        if not shelf:
            faults.append(f"no rule says what this is, add one to RULES: 0x{key:08X} {name}, class \"{card}\"")
        found[shelf].append((label, key))
    out = [(shelf, [(*r, marks[r[1]]) for r in numbered(sorted(found[shelf], key=lambda r: (r[0].lower(), r[1])))]) for shelf, _ in SHELVES]
    return out, source, faults


def rule_faults():
    """The rules, tried on the class words of the open table, on those of the game's cards, and on things without a class"""
    tried = [
        ("Duke 1922", "Pistol", "pistols"), ("Scorpio Akulus", "Revolver", "revolvers"), ("Klose K17", "Machine Pistol", "smgs"), ("AdB PD-90", "SMG", "smgs"),
        ("Wortham W-10", "Submachine Gun", "smgs"), ("AdB M350", "Machine Gun", "machineGuns"), ("AdB M350", "Light Machine Gun", "machineGuns"),
        ("Duke 556", "Carbine Rifle", "assaultRifles"), ("AdB FRA", "Assault Rifle", "assaultRifles"), ("Wortham W-14", "Tactical Rifle", "tacticalRifles"),
        ("Fairview FF-50", "Sniper Rifle", "sniperRifles"), ("Shrewsbury Hobo", "Sawed-Off Shotgun", "shotguns"), ("Girardi Verro", "Shotgun", "shotguns"),
        ("Hillinger Boomer", "Grenade Launcher", "launchers"), ("Frag Grenade", "Thrown", "explosives"), ("Flash Grenade", "Grenade", "explosives"),
        ("Coil Shocker", "Special", "signals"), ("Flaregun", "Special", "signals"), ("Arras Flasher", "Flare Gun", "signals"), ("Coil Shocker", "", "signals"),
        ("Golf Club", "Melee", "sports"), ("Golf putter", "Sports", "sports"), ("Easter Egg", "Sports", "sports"), ("Baseball Bat", "Melee", "melee"),
        ("Metal Detector", "Tools", "tools"), ("Fuelcan", "Tool", "tools"), ("Flashlight", "Melee", "tools"), ("Aluminum Bat", "", "melee"),
        ("Switchblade", "Melee", "melee"), ("Brass Knuckles", "", "melee"), ("Knife chef 01a", "", "melee"), ("Sticky Bomb", "", "explosives"),
        ("Goodwin LMG 6", "", "machineGuns"), ("Tennis racket", "", "sports"), ("Binoculars", "", "tools"), ("Something", "", None), ("Something", "Air Rifle", None), ("Coyote", "Animal", None),
    ]
    wrong = [(name, card, shelf_of(name, card)) for name, card, shelf in tried if shelf_of(name, card) != shelf]
    marks = [place_of(0xB46F4EFE, "Girardi ES18", "Pistol"), place_of(1, "Camera", "Tool"), place_of(1, "Duke 1922", "Pistol")]
    if marks != [("pistols", "single"), ("tools", "asked"), ("pistols", "")]:
        wrong.append(marks)
    clubs = club_names([(1, "Golf driver", "Sports", "N"), (2, "Golf putter mini", "Sports", "N"), (3, "Screwdriver", "Tool", "N")])
    if clubs != {1: "Golf Driver", 2: "Golf Putter"}:
        wrong.append(clubs)
    if {shelf for _, _, shelf in RULES} != {shelf for shelf, _ in SHELVES}:
        wrong.append("a heading without a rule, or a rule without a heading")
    return wrong


def twice(names):
    return [n for n, k in collections.Counter(names).items() if k > 1]


def weapon_faults(groups):
    """All groups stand on one page, and a pin or a recent row finds its row there by the label alone."""
    return ([f"empty group: {t}" for t, rows in groups if not rows]
            + [f"key twice: 0x{k:08X}" for k in twice(k for _, rows in groups for _, k, _ in rows)]
            + [f"name twice on the page Give Weapon: {n}" for n in twice(n for _, rows in groups for n, _, _ in rows)])


def compare(old: pathlib.Path, groups):
    """The same weapons? -> good, the labels that change as text"""
    before = {int(k, 16): n for n, k in re.findall(r'\{"((?:[^"\\]|\\.)*)",\s*0x([0-9A-Fa-f]{8})\b', old.read_text(encoding="utf-8"))}
    now = {k: n for _, rows in groups for n, k, _ in rows}
    pairs = sorted((before[k], now[k]) for k in before.keys() & now.keys() if before[k] != now[k])
    stay = set(now.values())
    print("".join(f"no pair for {b}: {a} is still the label of another weapon\n" for a, b in pairs if a in stay), end="")
    pairs = [r for r in pairs if r[0] not in stay]
    print(f"against {old.name}: {len(before)} then, {len(now)} now, {len(pairs)} renamed; "
          f"missing {[before[k] for k in before.keys() - now.keys()]}, new {[now[k] for k in now.keys() - before.keys()]}")
    return before.keys() == now.keys(), "".join(f"{a}\t{b}\n" for a, b in pairs)


# ---- headers ---------------------------------------------------------------------------------------------------------
def quoted(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def places_text(groups) -> str:
    lines = ["// Places for TRAVEL > Landmarks. Made by tools/make_lists.py from places.txt, do not edit.",
             "// Data, not code, with a licence of its own: CC BY 4.0, https://creativecommons.org/licenses/by/4.0/",
             '// "Open GTA 6 Map" by fbritoferreira and contributors, https://github.com/fbritoferreira/gta6',
             '// "GTA VI Landmarks Data" by gtadb.org and its contributors, https://map.gtadb.org',
             "// Changed: some kinds of places picked, put into four groups, sorted; a number behind a name that occurs twice. This file stays under CC BY 4.0.",
             "#pragma once", "",
             "struct Landmark { const char* name; float x, y, z; };",
             "struct LandmarkGroup { const char* title; const Landmark* places; int count; };", ""]
    for i, (_, rows) in enumerate(groups):
        lines.append(f"inline constexpr Landmark kPlaces{i}[] = {{")
        lines += [f"    {{{quoted(n)}, {x:.1f}f, {y:.1f}f, {z:.1f}f}}," for n, x, y, z in rows]
        lines.append("};")
    lines.append("inline constexpr LandmarkGroup kLandmarkGroups[] = {")
    lines += [f"    {{{quoted(t)}, kPlaces{i}, {len(rows)}}}," for i, (t, rows) in enumerate(groups)]
    lines += ["};", ""]
    return "\n".join(lines)


def missions_text(rows) -> str:
    lines = ["// Where the missions of the story start, for TRAVEL > Landmarks. Made by tools/make_lists.py, do not edit.",
             "// Not covered by the licence of VINCO: names and positions are the list of ViceHook 0.9.0, read there out of the game's scripts.",
             "// Copyright (c) 2026 Ethan Aldrich, MIT licence; its text stands in NOTICE.md. Changed: only the form.",
             "#pragma once", '#include "landmarks.h"', "",
             "inline constexpr Landmark kMissionStarts[] = {"]
    lines += [f"    {{{quoted(n)}, {x}f, {y}f, {z}f}}," for n, x, y, z in rows]
    lines += ["};", ""]
    return "\n".join(lines)


def weapons_text(groups, cards_only: bool) -> str:
    titles = dict(SHELVES)
    names = ["// Names: as they stand on the weapons' cards in the running game, some under a name of our own."] if cards_only else [
        "// Names: gta6-hash-database by NotHGM (https://github.com/NotHGM/gta6-hash-database), MIT licence, text in NOTICE.md.",
        "// Changed: only weapons picked, some of them under a name of our own, put under headings of ours. This file stays under the MIT licence."]
    lines = ["// The weapons the menu can give, before the game has loaded its own list. Made by tools/make_lists.py, do not edit: the rules stand there.",
             *names,
             "// A flat list, heading by heading. Ask for a Shelf or a Handout, never for the words of a heading: they may change.",
             "#pragma once", "#include <cstdint>", "",
             "namespace vinco::arms {",
             f"enum class Shelf : std::uint8_t {{ {', '.join(shelf for shelf, _ in groups)} }};",
             "inline constexpr const char* kShelfTitles[] = {"]
    lines += [f"    {quoted(titles[shelf])}," for shelf, _ in groups]
    lines += ["};",
              "enum class Handout : std::uint8_t {",
              "    always,  // sets and \"Give every weapon\" hand it out",
              "    asked,   // no weapon: only its own row and the row for its heading",
              "    single,  // a second piece of a thing, or made for one mission: only its own row",
              "};",
              "struct Weapon {",
              "    const char* label;",
              "    std::uint32_t item;  // hash of its WEAPONSPEC_... name: what the inventory goes by",
              "    Shelf shelf;",
              "    Handout handout = Handout::always;",
              "};",
              "inline constexpr Weapon kWeapons[] = {"]
    for shelf, rows in groups:
        lines += [f"    {{{quoted(label)}, 0x{key:08X}, Shelf::{shelf}{f', Handout::{mark}' if mark else ''}}}," for label, key, mark in rows]
    lines += ["};", "}  // namespace vinco::arms", ""]
    return "\n".join(lines)


def self_test() -> int:
    import tempfile
    good = {"rules": not rule_faults(),
            "one page": weapon_faults([("melee", [("Wrench", 1, "")]), ("tools", [("Wrench", 2, "asked")])]) == ["name twice on the page Give Weapon: Wrench"],
            "key and group": weapon_faults([("melee", [("A", 1, ""), ("B", 1, "")]), ("tools", [])]) == ["empty group: tools", "key twice: 0x00000001"]}
    with tempfile.TemporaryDirectory(prefix="vinco-lists-") as name:
        folder = pathlib.Path(name)
        (folder / "w.tsv").write_text("".join(f"0x{k:08X}\t{n}\t{c}\t\t\t\tN\n" for k, n, c in (
            (0x6531E559, "Spanner 04a", "Melee"), (0x535741A4, "Spanner 04b", "Melee"), (0x57DF654F, "Shovel", "Melee"), (0xCD41EFD4, "Shovel", "Melee"))),
            encoding="utf-8")
        groups = weapons(folder / "w.tsv")[0]
        names = {k: n for _, rows in groups for n, k, _ in rows}
        good["both wrenches"] = names[0x6531E559] == "Wrench" and names[0x535741A4] != "Wrench" and not any("twice" in f for f in weapon_faults(groups))
        good["numbers"] = names[0x57DF654F] == "Shovel 1" and names[0xCD41EFD4] == "Shovel 2"
        (folder / "old.h").write_text("".join('{"%s", 0x%08X}\n' % (n, k) for n, k in (
            ("Wrench", 0x6531E559), ("Wrench", 0x535741A4), ("Shovel (02a) 1", 0x57DF654F), ("Shovel 2", 0xCD41EFD4), ("Switchblade", 0x3DEF9F33),
            ("Metal Detector", 0xD17E2826))), encoding="utf-8")
        good["renamed"] = compare(folder / "old.h", groups) == (True, "Shovel (02a) 1\tShovel 1\n")
        (folder / "odd.tsv").write_text("0x00000001\tDuke 1922\tBlaster\t\t\t\tE\n0x00000002\tHammer 01a\tMelee\t\t\t\tN\n", encoding="utf-8")
        good["what no rule knows"] = [f.split(",")[0].split(":")[0] for f in weapons(folder / "odd.tsv")[2]] == ["no rule says what this is", "a name only a developer would write"]
    print("".join(f"ERROR: {w}\n" for w in rule_faults()), end="")
    bad = [n for n, ok in good.items() if not ok]
    print("make_lists self-test:", "PASS" if not bad else "FAIL: " + ", ".join(bad))
    return 1 if bad else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", type=pathlib.Path, nargs="?", default=MENU)
    ap.add_argument("--places", type=pathlib.Path, default=PLACES)
    ap.add_argument("--weapons", type=pathlib.Path, default=WEAPONS)
    ap.add_argument("--missions", type=pathlib.Path, default=MENU / "mission_starts.h")
    ap.add_argument("--old", type=pathlib.Path)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    p, m = places(a.places), missions(a.missions)
    w, source, faults = weapons(a.weapons)
    titles = dict(SHELVES)
    print("landmarks.h:", ", ".join(f"{t} {len(r)}" for t, r in p), "=", sum(len(r) for _, r in p))
    print("mission_starts.h:", len(m))
    print("weaponlist.h:", ", ".join(f"{titles[t]} {len(r)}" for t, r in w), "=", sum(len(r) for _, r in w))
    print("names from:", ", ".join(f"{k} {n}" for k, n in sorted(source.items())))
    if source["V"]:
        faults.append(f"{source['V']} weapons come from a data set without a licence (V)")
    if not m:
        faults.append(f"no missions found in {a.missions}")
    faults += [f"empty group: {t}" for t, r in p if not r]
    faults += [f"name twice on the page Landmarks: {n}" for n in twice([r[0] for r in m] + [r[0] for _, rows in p for r in rows])]
    faults += weapon_faults(w)
    files = {"landmarks.h": places_text(p), "mission_starts.h": missions_text(m), "weaponlist.h": weapons_text(w, not source["N"] and not source["V"])}
    if a.old:
        same, files["renamed_rows.tsv"] = compare(a.old, w)
        if not same:
            faults.append("not the same weapons as in " + str(a.old))
    if a.check:
        for name, text in files.items():
            path = a.out / name
            if name.endswith(".h") and (not path.exists() or path.read_text(encoding="utf-8") != text):
                faults.append(f"{name} is not what this program writes")
    elif not faults:
        a.out.mkdir(parents=True, exist_ok=True)
        for name, text in files.items():
            shared.write_whole(a.out / name, text)
    print("\n".join("ERROR: " + f for f in faults) or "all well")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
