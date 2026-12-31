#!/usr/bin/env python3
"""No other project is named to the player outside the credits and the history (menu specification 23.5): what a row does stands there, what is known and how we know it.

    python -I tests/other_names_test.py [source folder]

Reads every text the menu and its mods show (tools/lang_coverage.py), both language tables, and every line of menu/, hook/, studio/ and mods-builtin/: comments, log
lines and the change log in the menu, too. Whom we learned from stands on the credits page and in CREDITS.md. The names of the layers (VODKA, Larp) and of their key files are no sources: the player needs them.
"""
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
sys.stdout.reconfigure(encoding="utf-8")
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("lang_coverage", ROOT / "tools" / "lang_coverage.py")
cov = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cov)

# old names on purpose: none of them may be shown
NAMES = re.compile(r"""\b(?:VISE|LeonidaX|oakboat|gta6master|ghst-trainer|Vice\ Patch|Kerosene|Riptide|MangoMenu|Cookie\ Trainer|KillianG|gta6-mod-sdk|[Ss]ave[ -][Gg]arage|NotHGM|nothgm|FearLess|hexm
    |vi-natives|vi-data|ragetools|rage\.tools|NativeDB|HUD\ Meters|VI-FirstPerson|gta6-fov-wheel|worldsmith|ViceHook|ViceMenu|[Cc]heat[ -][Tt]able|Cheat-Tabelle|tabla\ de\ trucos)\b
    |gta\d?_v\d[\d.]*|\b[\w.-]+\.CT\b            # a table of somebody else by the name of its file
    |VODKA's\ notes|Notizen\ von\ VODKA|notas\ de\ VODKA|,\ MIT\b|\(MIT\)""", re.X)
MADE_FOR = re.compile(r"made for ViceHook ")  # a mod says so of itself: the player has to know which one it was written for
# Mods made for other loaders (docs/COMPATIBILITY.md): the player has to know for which one a file was made, as with the layers. Only these files, only these names.
FOREIGN = re.compile(r"(?:menu/(?:lua/)?foreign_|hook/foreign/)")
LOADER = re.compile(r"\b(?:ViceHook|vicehook|VISE|vise|ScriptHook(?:VDotNet| VI)?|scripthook|vicerpf)\b")
def without_loaders(name, text):
    return LOADER.sub("", text) if FOREIGN.match(name) else text


problems = []

texts = cov.collect()
shown = [t for t in texts if t.kind not in ("credits", "history", "internal")]
if len(shown) < 5000:
    problems.append(f"only {len(shown)} texts found: tools/lang_coverage.py no longer reads the sources")
for t in shown:
    if NAMES.search(without_loaders(t.file, t.text)) and not MADE_FOR.search(t.text):
        problems.append(f"{t.file}:{t.line}: {t.text[:160]!r}")

# The tables: the texts of the credits and of the history are in them too, but only as themselves.
of_credits = {f(t.text) for t in texts if t.kind in ("credits", "history") for f in (str, lambda s: re.sub(r"[0-9][0-9.,]*", "#", s))}
of_loaders = {t.text for t in texts if FOREIGN.match(t.file)}
for code in ("de", "es"):
    for n, line in enumerate((ROOT / "lang" / f"{code}.txt").read_text(encoding="utf-8-sig").split("\n"), 1):
        key, arrow, value = line.partition(" => ")
        if not arrow or line.startswith("# ") or not NAMES.search(line) or MADE_FOR.search(key) or (key in of_loaders and not NAMES.search(LOADER.sub("", line))):
            continue
        if key.replace("\\n", "\n") not in of_credits and re.sub(r"[0-9][0-9.,]*", "#", key) not in of_credits:
            problems.append(f"{code}:{n}: {line[:160]}")

# The code itself, whole lines: texts, log lines and comments alike. Free are the credits page in menu/menu.cpp (up to the change log), lists whose
# head has to name their maker (licences.tsv says which), and places that have to know old files, old names of rows and what somebody else's mod asks for.
SOURCE = re.compile(NAMES.pattern + r"""
    |\b(?:DeepPockets|vicerpf|ViceTweaks|Vice\ Living|Leonida\ Map\ Tracker|leonida-live-map|phone-kit|(?:gta6-)?load-where-saved|street-names|Script\ ?Hook|palmline|neon-tide|Neon\ Tide
    |LPDFR\w*|VI-MP|DurtyFree|SixStarMods|OpenLeonidaLoader|MKTrainerVI|VI-Patch|SixEyedVixen|Gamen0ut|modpapi|Nosee|FiveM|Los\ Santos\ RED|RealBank|GunShot\ Wound|GTAForums)\b
    |\bno\ code\ (?:was\ )?taken""", re.X)
MARKED = re.compile(r"old names? on purpose", re.I)
FREE_FILES = {row.split("\t")[0] for row in (ROOT / "licences.tsv").read_text(encoding="utf-8").split("\n")[1:]
              if row and not row.split("\t")[1].startswith("PolyForm")} | {"menu/old_files.h", "menu/row_names.h"}
OF_OTHERS = re.compile(r"min_vicehook|\"ViceHook \"|(?:made|gemacht|hizo) (?:for|für|para) ViceHook|für ViceHook gemacht|Vice(?:Hook\.dll|Menu\.asi|Menu props)|vicehook_")
# A file is no better named after one of them: neither the file itself nor what a line calls it ("menu/riptide_rows.inc").
IN_A_FILE = re.compile(r"(?:^|[/_.\s\"-])(?:kerosene|riptide|vise|mangomenu|leonidax|oakboat|gta6master|nothgm|fearless|cookietrainer|vicepatch|worldsmith|deeppockets|vicetweaks|palmline|sixstarmods)"
                       r"(?:[_-][\w-]*)?\.(?:inc|h|cpp|in|asm|lua|txt|ini|tsv)\b", re.I)
if not all(IN_A_FILE.search(n) for n in ("menu/riptide_rows.inc", '#include "kerosene.h"', "menu/old_VISE.cpp")) or any(IN_A_FILE.search(n) for n in ("menu/service_vehicles.inc", "menu/vinco_ui.h", "revised.h")):
    problems.append("the names of files are no longer looked at")
looked = 0
for folder in ("menu", "hook", "studio", "mods-builtin"):
    for file in sorted((ROOT / folder).rglob("*")):
        name = file.relative_to(ROOT).as_posix()
        if IN_A_FILE.search(name) and "/third_party/" not in name:
            problems.append(f"{name}: named after another project")
        if file.suffix not in (".cpp", ".h", ".inc", ".in", ".asm", ".lua", ".txt", ".ini", ".tsv") or name in FREE_FILES or "/third_party/" in name:
            continue
        looked += 1
        lines = file.read_text(encoding="utf-8", errors="replace").split("\n")
        free = range(0)
        if name == "menu/menu.cpp":
            first, last = (next((n for n, line in enumerate(lines) if line.startswith(head) and line.rstrip().endswith("{")), -1) for head in ("void buildCreditsPage(", "void appendChangelogRows("))
            if not 0 < first < last:
                problems.append("menu/menu.cpp: the credits page was not found")
            free = range(first, last)
        for n, line in enumerate(lines):
            if n not in free and (SOURCE.search(without_loaders(name, line)) or IN_A_FILE.search(line)) and not OF_OTHERS.search(line) and not MARKED.search(line):
                problems.append(f"{name}:{n + 1}: {line.strip()[:160]}")
if looked < 300:
    problems.append(f"only {looked} files of the source were found")

if problems:
    print("\n".join(problems))
    print(f"other_names_test: FAIL ({len(problems)} lines)")
    sys.exit(1)
print(f"other_names_test: PASS ({len(shown)} texts, {looked} files)")
