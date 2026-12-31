#!/usr/bin/env python3
"""The sums of VINCO's own mods, as the build writes them into the program (cmake/own_mods_list.cmake -> own_mods_list.h, read by
menu/lua/own_mods.cpp). The menu treats a mod as VINCO's own only when its files give the sum of this very build.

    python -I tools/own_mods.py                      the sums of mods-builtin/scripts, a line for each mod
    python -I tools/own_mods.py --from <folder>      of another folder with mods (the package: package/bin/scripts)
    python -I tools/own_mods.py --check              compares with the list of the last build (build/generated/own_mods_list.h)
    python -I tools/own_mods.py --check --list <own_mods_list.h>

The build writes the list itself, at every build and without Python. This file is the second reading of the same rule, for the tests and
for tools/check_all.py: a list that is older than the mods means "build again".
"""
import argparse
import hashlib
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PLAYERS = re.compile(r"(store|settings)\.(json|before-)|.*\.before-|.*\.part$")  # as cmake/own_mods_list.cmake and the install rule of CMakeLists.txt

# The tests of the mods, as paths below the folder "scripts". They are in the test version, and all but the Game probe in the pack of the mod
# tests; never in the normal package. The same rule: CMakeLists.txt (install), cmake/own_mods_list.cmake, testPath in menu/lua/own_mods.cpp.
TESTS = re.compile(r"(.*/)?(test|[^/]*_test)\.lua|probe/.*", re.I)
TEST_VERSION = b"VINCO-TEST-VERSION"  # stands in the VINCO.asi of the test version and in no other (menu/menu.cpp, vincoStart)


def is_test(path):
    """Is this file, a path below the folder "scripts" with '/', a test of a mod of ours?"""
    return bool(TESTS.fullmatch(path))


def is_test_version(asi):
    """Was this VINCO.asi built with -DVINCO_TEST_VERSION=ON?"""
    asi = pathlib.Path(asi)
    return asi.is_file() and TEST_VERSION in asi.read_bytes()


def files_of(mod, tests=True):
    """The files of a mod that count, as paths with '/', in the order of their bytes; tests=False: as the normal package holds it."""
    return sorted(f.relative_to(mod).as_posix() for f in mod.rglob("*") if f.is_file() and not PLAYERS.match(f.name)
                  and (tests or not is_test(f"{mod.name}/{f.relative_to(mod).as_posix()}")))


def sum_of(mod, tests=True):
    listing = "".join(f"{name}\n{hashlib.sha256((mod / name).read_bytes().replace(b'\r\n', b'\n')).hexdigest()}\n" for name in files_of(mod, tests))
    return hashlib.sha256(listing.encode()).hexdigest()


def sums(folder, tests=True):
    """{mod: sum} of every mod in the folder: a folder with main.lua and manifest.ini."""
    folder = pathlib.Path(folder)
    return {m.name: sum_of(m, tests) for m in sorted(folder.iterdir()) if (m / "main.lua").is_file() and (m / "manifest.ini").is_file() and files_of(m, tests)}


def mark(found):
    return "VINCO-OWN-MODS:" + hashlib.sha256("".join(f"{mod} {s}\n" for mod, s in sorted(found.items())).encode()).hexdigest()


def play_mark(folder):
    """The sum over the mods of a folder without their tests: the one the normal package has."""
    return "VINCO-OWN-PLAY:" + mark(sums(folder, tests=False)).split(":")[1]


def read_list(text):
    """What a own_mods_list.h says: ({mod: sum}, {mod: [files]}, mark, made from the source's own mods)."""
    files = [name for name, _ in re.findall(r'^    \{"([^"]+)", "([0-9a-f]{64})"\},$', text, re.M)]
    mods = re.findall(r'^    \{"([^"]+)", "([0-9a-f]{64})", (\d+), (\d+)\},$', text, re.M)
    said = re.search(r'kMark\[\] = "(VINCO-OWN-MODS:[0-9a-f]{64})"', text)
    return ({m: s for m, s, _, _ in mods}, {m: files[int(a):int(a) + int(n)] for m, _, a, n in mods}, said[1] if said else "", "kOfTheSource = true" in text)


def read_play_mark(text):
    """The sum over the mods without their tests, out of a own_mods_list.h."""
    said = re.search(r'kPlayMark\[\] = "(VINCO-OWN-PLAY:[0-9a-f]{64})"', text)
    return said[1] if said else ""


def compare(folder, listed):
    """What differs between the mods of a folder and a list; nothing: []."""
    found, wrong = sums(folder), []
    for mod in sorted(set(found) | set(listed)):
        if mod not in listed:
            wrong.append(f"{mod}: not in the list")
        elif mod not in found:
            wrong.append(f"{mod}: in the list, and not in {folder}")
        elif found[mod] != listed[mod]:
            wrong.append(f"{mod}: its files are not the ones of the list")
    return wrong


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--from", dest="folder", default=str(ROOT / "mods-builtin" / "scripts"))
    p.add_argument("--check", action="store_true")
    p.add_argument("--list", default=str(ROOT / "build" / "generated" / "own_mods_list.h"))
    a = p.parse_args()
    if not a.check:
        for mod, s in sums(a.folder).items():
            print(f"{s}  {mod}")
        print(mark(sums(a.folder)))
        return 0
    page = pathlib.Path(a.list)
    if not page.is_file():
        print(f"own_mods: no list of a build at {page}: nothing to compare (the build writes it)")
        return 0
    wrong = compare(a.folder, read_list(page.read_text(encoding="utf-8"))[0])
    for line in wrong:
        print("  " + line)
    print(f"own_mods: {'the list of the last build is older than the mods: build again' if wrong else 'PASS'} ({len(sums(a.folder))} mods)")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
