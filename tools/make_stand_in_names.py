"""Makes the two lists of names that stand in where the running game has no words (yet):

VINCO_Clothing.tsv  item, name, variant    for clothes. Read by the menu only when a piece of the game's own list has no words
VINCO_Workshop.tsv  P, part, name          for vehicle parts: the game loads their words in a workshop only

    python -I tools/make_stand_in_names.py --index <gta6-hash-database> [--root <source folder>] [--old <the workshop list of the last release>] [--check]

Everything that gta6-hash-database (NotHGM, MIT) has comes from there. The clothes it does not name keep the words they have in the second
part of VINCO_Clothing.tsv; those came from ragetools/vi-data, whose maker states no licence. A row P of another source is kept, too:
"P <part> <name> <source>". Each number is worked out from the name, so a wrong name cannot get in with a right number.

--old takes the names of vehicle parts out of the list of the last release, once: the words the game's shops use ("Carbon hood"), which
came from Kerosene (MIT). They go before the developer's words of the database and stay in the file from then on. Until that is done the
file says of itself that it is NOT COMPLETE, and tools/release_gate.py lets no release out.
"""
import argparse
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))  # run with -I
from shared import joaat  # noqa: E402

DATABASE = "gta6-hash-database by NotHGM, https://github.com/NotHGM/gta6-hash-database"
CLOTHING_HEAD = [
    "# Names of clothes for pieces the running game has no words for. Made by tools/make_stand_in_names.py. The list itself is read from the game.",
    "# item_hash\tname\tvariant",
    f"# Part one: from {DATABASE} (commit 66a512b7), MIT licence, text in NOTICE.md. Changed: only clothes, name and variant apart.",
    "# Not covered by the licence of VINCO: part two, at the end. It comes from items.json of ragetools/vi-data, https://github.com/ragetools/vi-data (commit 83e3ab27).",
    "# Its maker states no licence, so nobody gets one here either: see NOTICE.md. Changed: only the clothes that part one does not name, name and variant."]
CLOTHING_REST = ["# Part two: from ragetools/vi-data, no licence stated, see the top."]
KEROSENE = "Kerosene"  # the fourth cell of a row of its list
OLD_PARTS = 20550      # so many names had the list of the last release
WORKSHOP_HEAD = [
    "# Names of vehicle parts for the workshop and the vehicle studio, until the game has loaded its own. Made by tools/make_stand_in_names.py.",
    f"# From {DATABASE} (commit 66a512b7), MIT licence, text in NOTICE.md. Changed: only the parts of vehicles, made readable.",
    "# Which parts there are, where they sit and which vehicle takes them is read from the running game. P part name (source)"]
WORKSHOP_OLD = "# Rows that end with Kerosene: from the lists of Kerosene 0.13.5 by ACDevkit and the Kerosene contributors, https://github.com/ACDevkit/Kerosene (commit 82374acb), " \
               "MIT licence, text in NOTICE.md. Changed: only number and name of the parts. This file stays under the MIT licence."
WORKSHOP_OPEN = f"# NOT COMPLETE: the {OLD_PARTS:,} names of the last release are not in here yet, so the parts have the developer's words. See --old of the program."


def rows(path):
    return [line.split("\t") for line in path.read_text(encoding="utf-8-sig").splitlines() if line and line[0] != "#"] if path.exists() else []


def clothes(index, old):
    """old: rows of today's file. Its pieces, those the database names first."""
    label = {}
    for f in rows(index / "data/save/items.tsv"):
        if len(f) > 3 and f[1].startswith("garment_") and f[3] and joaat(f[1]) == int(f[0], 16):
            m = re.fullmatch(r"(.*?)(?: \(((?:[^()]|\([^()]*\))*)\))?", f[3])  # "Eris Elite Leggings (Gray Camo)"
            label[int(f[0], 16)] = (m[1], m[2] or "")
    pieces = sorted((int(f[0], 16), f[1], f[2] if len(f) > 2 else "") for f in old if f[0].startswith("0x"))
    line = "0x%08X\t%s\t%s"
    one = [line % (h, *label[h]) for h, _, _ in pieces if h in label]
    two = [line % p for p in pieces if p[0] not in label]
    return CLOTHING_HEAD + one + CLOTHING_REST + two


def readable(part):
    words = [w for w in part.split("_") if w]
    if words[0] in ("cmn", "cmm") and len(words) > 1:  # common to many cars or motorbikes
        words = words[1:]
    text = " ".join(words)
    return text[:1].upper() + text[1:]


def last_release(path):
    """The rows P of the list of the last release, as rows to keep."""
    if "make_stand_in_names" in path.read_text(encoding="utf-8-sig")[:2000]:
        sys.exit(f"{path}: that is a list this program made, not the one of the last release")
    found = {}
    for f in rows(path):
        if f[0] == "P" and len(f) > 2 and re.fullmatch(r"0x[0-9A-Fa-f]{1,8}", f[1]) and f[2].strip():
            found.setdefault(int(f[1], 16), f[2].strip())
    if len(found) < OLD_PARTS:
        sys.exit(f"{path}: {len(found)} names of parts, the list of the last release has {OLD_PARTS}")
    return [["P", "0x%08X" % h, n, KEROSENE] for h, n in sorted(found.items())]


def parts(index, old):
    names = {}
    for file, column in [("contributions/ram-extracted-names.tsv", 1), ("data/save/items.tsv", 1)] + [(f"data/community/hashes_{x}.tsv", 1) for x in "0123456789abcdef"]:
        for f in rows(index / file):
            for name in f[column].lower().split(",") if len(f) > column else ():
                if name.startswith("vehiclemod_") and re.fullmatch(r"\w+", name) and joaat(name) == int(f[0], 16):
                    names.setdefault(joaat(name[11:]), readable(name[11:]))
    kept = [f for f in old if f[0] == "P" and len(f) > 3 and f[3]]
    own = {int(f[1], 16) for f in kept}
    more = WORKSHOP_OLD if any(f[3] == KEROSENE for f in kept) else WORKSHOP_OPEN
    return WORKSHOP_HEAD + [more] + ["\t".join(f) for f in kept] + ["P\t0x%08X\t%s" % (h, n) for h, n in sorted(names.items()) if h not in own]


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--index", type=pathlib.Path, required=True)
    a.add_argument("--root", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    a.add_argument("--old", type=pathlib.Path, help="the workshop list of the last release: its names of vehicle parts are taken over")
    a.add_argument("--check", action="store_true", help="write nothing; exit code 1 when a file is not what this makes")
    a = a.parse_args()
    bad = 0
    for file, make in (("VINCO_Clothing.tsv", clothes), ("VINCO_Workshop.tsv", parts)):
        path = a.root / file
        today = rows(path)
        if a.old and make is parts:
            today = last_release(a.old) + [f for f in today if f[-1] != KEROSENE]
        text = "\n".join(make(a.index, today)) + "\n"
        if a.check:
            same = path.is_file() and path.read_text(encoding="utf-8") == text
            bad += not same
            print(file, "is as the program makes it" if same else "is NOT what the program makes" if path.is_file() else "is not there")
        else:
            path.write_text(text, encoding="utf-8", newline="\n")
            print(file, text.count("\n"), "lines")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
