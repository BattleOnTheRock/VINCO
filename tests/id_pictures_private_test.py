#!/usr/bin/env python3
"""The pictures for the identity card stay on the PC of the player (menu/id_pictures.inc, vh.face_picture).

No report, no log, no package and no other part of the menu may know their folder or the names of their files:
  - the folder "id-pictures" is named in one source file only, and that one sends nothing and copies nothing
  - what sends reports or writes about faults names neither the folder nor the pictures, and reads no picture at all
  - the lines the pictures write into the log name no file and nobody
  - the packages and the installer leave the folder alone
  - a mod gets a word, never the picture or its place, and the mod of the wallet asks only after a press

    python -I tests/id_pictures_private_test.py [source folder]
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent)
problems = []


def read(path):
    return (ROOT / path).read_text(encoding="utf-8", errors="replace")


def need(good, what):
    if not good:
        problems.append(what)


OURS = "menu/id_pictures.inc"
KNOWS = "menu/files_check_view.h"  # the file check leaves the folder alone: it names it among what is the player's, and says nothing of it
sources = [p for folder in ("menu", "hook", "sdk") if (ROOT / folder).is_dir() for p in (ROOT / folder).rglob("*") if p.suffix in {".cpp", ".h", ".inc"}]
named = sorted(p.relative_to(ROOT).as_posix() for p in sources if "id-pictures" in p.read_text(encoding="utf-8", errors="replace"))
need(named == sorted([OURS, KNOWS]), f"the folder id-pictures is named in {named}, not only in {OURS}")
users = sorted(p.relative_to(ROOT).as_posix() for p in sources if re.search(r"\bvhface::", p.read_text(encoding="utf-8", errors="replace")))
need(set(users) <= {"menu/menu.cpp", "menu/platform_pages.inc", "menu/library_pictures.inc"}, f"the pictures are used in {users}")

ours = read(OURS)
for word in ("WinHttp", "WinInet", "InternetOpen", "socket", "http", "curl", "copy_file", "CopyFile", "rename(", "vhreports", "vhfault", "clipboard", "Clipboard"):
    need(word not in ours, f"{OURS} has the word {word}")
for call in re.findall(r"\b(?:said|logLine|line)\((.*?)\);", ours):
    need(not re.search(r"pathOf|folder\(|fileOf|kWho|\bwho\b", call), f"{OURS}: a line of the log says too much: {call}")
need(ours.count("create_directories") == 1 and "menuFile(L\"id-pictures\")" in ours, f"{OURS}: another place for the pictures")

reports = [p for p in sources if re.search(r"report|fault", p.name) and "release" not in p.name]
need(len(reports) >= 4, "the files of the reports were not found: was one renamed?")
for p in reports:
    text = p.read_text(encoding="utf-8", errors="replace")
    need(not re.search(r"id-pictures|id_pictures|vhface|idpic|face_picture|\.jpe?g|\.png", text), f"{p.name} knows of pictures")

for tool in ("tools/make_release.py", "tools/install-vinco.ps1"):
    need(re.search(r"\((?:[\w|-]*\|)?id-pictures\|", read(tool)), f"{tool} does not leave id-pictures alone")

api = read("menu/lua/api_world.cpp")
body = api[api.index("int vhFacePicture("):]
body = body[:body.index("\n}\n")]
need(not re.search(r"path|folder|file", body), "vh.face_picture speaks of a file")
wallet = read("mods-builtin/scripts/better-life/parts/licence/portrait.lua")
need(len(re.findall(r'"take"', wallet)) == 2 and "vh.every" not in wallet and "vh.on(" not in wallet, "portrait.lua: a picture may be taken without a press")
takers = sorted({p.parent.name for p in (ROOT / "mods-builtin/scripts").rglob("*.lua") if "face_picture" in p.read_text(encoding="utf-8", errors="replace")})
need(takers == ["licence"], f"vh.face_picture is used by {takers}")

for p in problems:
    print("  " + p)
print("id_pictures_private_test: " + ("FAIL" if problems else f"PASS ({len(sources)} source files, {len(reports)} of the reports)"))
sys.exit(1 if problems else 0)
