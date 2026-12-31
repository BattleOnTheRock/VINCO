"""The finished package holds what the source holds: every built-in mod, every language, the names of the map, the libraries with their
pictures, the licence texts and the headers for plugins, byte for byte, and nothing that the source no longer has.

    python -I tests/package_complete_test.py [source folder]

tools/make_release.py packs the folder "package" as it finds it. It is filled by "cmake --install" (tools/build-windows.ps1); a script, a
text or a table that was changed after that would go out in its old form, and nothing else would notice. Run by tools/release_gate.py after
the install (CTest leaves out the tests that read the package). Without a package it says SKIPPED, which the gate takes as "did not run".
"""
import fnmatch
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))
sys.dont_write_bytecode = True
import own_mods  # noqa: E402

ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent
PACKAGE = ROOT / "package"
AGAIN = "install again: cmake --install build --config Release --prefix package (tools/build-windows.ps1 does it)"
# The player's own files and the copies kept beside a file: never packed (CMakeLists.txt leaves them out, tools/make_release.py too).
NOT_PACKED = ("store.json*", "settings.json*", "*.before-*")
# What the menu writes into a mod's folder for the player (menu/lua/api_settings.cpp). Nothing leaves these out of the package yet; one that
# is packed stands in the list of the package's files, and the installer then puts it in the place of the player's own.
PLAYERS_OWN = ("settings.json*",)
# folder of the source, its files (a pattern, "**" with the folders below), folder of the package
FOLDERS = [
    ("mods-builtin/scripts", "**", "bin/scripts"),
    ("lang", "*.txt", "bin/VINCO/lang"),
    ("mapnames", "*.tsv", "bin/VINCO/mapnames"),
    ("thumbs", "**", "bin/VINCO/thumbs"),
    ("sdk/vinco", "**/*.h", "SDK/vinco"),
]
# single files that may be missing in a public copy of the source (CMakeLists.txt, vinco_install): looked at when they are there
FILES = [(name, "bin/VINCO") for name in ("VINCO_BaseCatalog.tsv", "VINCO_ModelNames.tsv", "VINCO_Workshop.tsv", "VINCO_Clothing.tsv", "VINCO_Thumbs.tsv",
                                          "assets/brand/VINCO_Logo.png", "assets/brand/VINCO_Speedo.png", "docs/lua-api.md")]
FILES += [(name, folder) for folder in (".", "bin/VINCO") for name in ("LICENSE.md", "LICENSE-EXPLAINED.md", "NOTICE.md", "CREDITS.md")]


# The tests of the mods are in the package of the test version only (tests-in-game/README.md); the program says which of the two it is.
WITH_TESTS = own_mods.is_test_version(PACKAGE / "bin" / "VINCO" / "VINCO.asi")


def packed(path, source=""):
    if source == "mods-builtin/scripts" and not WITH_TESTS and own_mods.is_test(path.as_posix()):
        return False
    return not any(fnmatch.fnmatch(part, pattern) for part in path.parts for pattern in NOT_PACKED)


def files_of(folder, pattern, source=""):
    """The files below a folder that the package takes, as paths from that folder on."""
    if not folder.is_dir():
        return set()
    found = folder.rglob(pattern[3:] or "*") if pattern.startswith("**") else folder.glob(pattern)
    return {f.relative_to(folder) for f in found if f.is_file() and packed(f.relative_to(folder), source)}


def same(a, b):
    return a.stat().st_size == b.stat().st_size and a.read_bytes() == b.read_bytes()


def faults():
    out = []
    for source, pattern, target in FOLDERS:
        here, there = files_of(ROOT / source, pattern, source), files_of(PACKAGE / target, pattern)  # what lies in the package although it is left out: named below
        if not here:
            continue  # a part of the source that a public copy may not have
        for f in sorted(here - there):
            out.append(f"package/{target}/{f.as_posix()} is missing ({source}/{f.as_posix()} is in the source)")
        for f in sorted(there - here):
            why = "is a test of a mod and in the normal package: it belongs into the test version" if source == "mods-builtin/scripts" and own_mods.is_test(f.as_posix()) and not WITH_TESTS else f"is in the package and no longer in {source}: it would be shipped"
            out.append(f"package/{target}/{f.as_posix()} {why}")
        for f in sorted(here & there):
            if not same(ROOT / source / f, PACKAGE / target / f):
                out.append(f"package/{target}/{f.as_posix()} is not the {source}/{f.as_posix()} of today")
    for f in sorted((PACKAGE / "bin" / "scripts").rglob("*")) if (PACKAGE / "bin" / "scripts").is_dir() else ():
        if f.is_file() and any(fnmatch.fnmatch(f.name, pattern) for pattern in PLAYERS_OWN):
            out.append(f"package/{f.relative_to(PACKAGE).as_posix()} is what a player set in a mod: with it in the package an update would take theirs away. Delete it, in mods-builtin too")
    for name, target in FILES:
        source, there = ROOT / name, PACKAGE / target / pathlib.PurePosixPath(name).name
        if not source.is_file():
            continue
        if not there.is_file():
            out.append(f"package/{target}/{there.name} is missing ({name} is in the source)")
        elif not same(source, there):
            out.append(f"package/{target}/{there.name} is not the {name} of today")
    return out


def main():
    if not (PACKAGE / "bin").is_dir():
        print(f"package_complete_test: SKIPPED, there is no package in {ROOT}")
        return 0
    counted = sum(len(files_of(ROOT / source, pattern, source)) for source, pattern, _ in FOLDERS) + sum((ROOT / name).is_file() for name, _ in FILES)
    if not (ROOT / "mods-builtin" / "scripts").is_dir() or not counted:
        print(f"package_complete_test: SKIPPED, there is no source in {ROOT}")
        return 0
    found = faults()
    for line in found[:40]:
        print("FAIL", line)
    if len(found) > 40:
        print(f"... and {len(found) - 40} more")
    print(f"package_complete_test: {'FAIL, ' + str(len(found)) + ' files differ: ' + AGAIN if found else 'PASS'} ({counted} files of the source looked at)")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
