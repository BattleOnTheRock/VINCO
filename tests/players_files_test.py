#!/usr/bin/env python3
"""Every file and folder the menu writes beside itself belongs to the player: the packer never packs it (PLAYERS in tools/make_release.py) and
no list makes the installer delete it (Test-ListedPath in tools/install-vinco.ps1). A new name in the menu that neither rule knows fails here.

    python -I tests/players_files_test.py [source folder]
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.dont_write_bytecode = True
import make_release  # noqa: E402

# What comes with a release and lies in the same folder: ours, replaced by every update.
SHIPPED = {"VINCO_Clothing.tsv", "VINCO_Thumbs.tsv", "VINCO_Workshop.tsv", "VINCO_Speedo.png", "VincoStudio.dll", "thumbs", "mapnames"}
done, bad = 0, []


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(what)
        print("FAIL", what, str(note)[:300])


names = {}
for folder in ("menu", "hook"):
    for f in sorted((ROOT / folder).rglob("*")):
        if f.suffix not in (".h", ".inc", ".cpp"):
            continue
        text = f.read_text(encoding="utf-8", errors="replace")
        for name in re.findall(r'(?:dataFolder\(\)\s*/\s*|menuFile\(|dataFile\()L?"([^"]+)"', text):
            names.setdefault(name, f.relative_to(ROOT).as_posix())
# ... and the folder that is not named in one piece: the mods' data of each save (menu/save_states.h)
states = re.search(r'kFolder(?:\[\])? = L?"([^"]+)"', (ROOT / "menu" / "save_states.h").read_text(encoding="utf-8", errors="replace") + (ROOT / "menu" / "save_states.cpp").read_text(encoding="utf-8", errors="replace"))
names.setdefault(states[1] if states else "save-states", "menu/save_states.h")
# ... and the copies of the player's files while a release test runs (menu/release_close.h): VINCO_Settings.ini lies in there, too
kept = re.search(r'kFolder = "([^"]+)"', (ROOT / "menu" / "release_close.h").read_text(encoding="utf-8", errors="replace"))
check("the folder of the release test's copies is found", bool(kept))
names.setdefault(kept[1] if kept else "VINCO_ReleaseTestKept", "menu/release_close.h")
check("the menu's files beside itself are found in the source", len(names) > 40 and "VINCO_Settings.ini" in names and "sent-reports" in names, len(names))

installer = (ROOT / "tools" / "install-vinco.ps1").read_text(encoding="utf-8-sig")
rule = re.search(r"return \$path -notmatch \(('.*?')\)\n", installer, re.S)
check("the installer's rule is found", bool(rule))
theirs = re.compile("".join(re.findall(r"'([^']*)'", rule[1])), re.I) if rule else re.compile("$^")
for name, where in sorted(names.items()):
    if name in SHIPPED:
        check(f"{name}: comes with a release, so no rule may call it the player's", not make_release.PLAYERS.fullmatch("VINCO/" + name) and not theirs.search("VINCO\\" + name))
        continue
    packed = make_release.PLAYERS.fullmatch("VINCO/" + name) or make_release.PLAYERS.fullmatch(f"VINCO/{name}/a file")
    listed = theirs.search("VINCO\\" + name) or theirs.search(f"VINCO\\{name}\\a file")
    check(f"{name} ({where}): the packer knows it as the player's", bool(packed), "add it to PLAYERS in tools/make_release.py")
    check(f"{name} ({where}): the installer knows it as the player's", bool(listed), "add it to Test-ListedPath in tools/install-vinco.ps1")

print(f"players_files_test: {'FAIL' if bad else 'PASS'} ({done} checks, {len(bad)} faults)")
sys.exit(1 if bad else 0)
