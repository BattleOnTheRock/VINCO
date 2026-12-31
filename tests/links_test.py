#!/usr/bin/env python3
"""mods-builtin/scripts/better-life/links.txt: which parts and mods belong together, against the code.

    python -I tests/links_test.py [repo] [--missing]

- every name is a folder of a part or of a mod beside Better Life, and nobody belongs to themselves; the test version's own mod is not named
- the sentence is short, stands in lang/de.txt and lang/es.txt, and ends with a full stop
- what a line says has a ground in the code: an event that goes from one to the other, or the question whether the other one runs
- the other way round: an event only one part sends and only one other hears is a tie nobody may forget, so the pair stands in the file
- "needs" has no circle, and what a part needs is not needed by it
- what the style of Better Life called "Full role play" switches on lacks nothing it needs
"""
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(next((a for a in sys.argv[1:] if not a.startswith("-")), Path(__file__).resolve().parents[1])).resolve()
SCRIPTS = ROOT / "mods-builtin" / "scripts"
FILE = SCRIPTS / "better-life" / "links.txt"
KINDS = ("needs", "better", "small")
LONGEST = 74
faults, checks = [], 0


def check(ok, text):
    global checks
    checks += 1
    if not ok:
        faults.append(text)


def read(text):
    """[(line, who, kind, other, words)]; a line that is none of these is a fault."""
    out = []
    for at, line in enumerate(text.splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        cut = [c.strip() for c in line.split("|")]
        ok = len(cut) >= 3 and cut[1] in KINDS and len(cut) == (3 if cut[1] == "small" else 4)
        check(ok, f"links.txt:{at}: this is no line of it: {line}")
        if not ok:
            continue
        others = cut[2].split() if cut[1] == "small" else [cut[2]]
        out += [(at, cut[0], cut[1], other, cut[3] if len(cut) == 4 else "") for other in others]
    return out


def ground(names):
    """({(a, b)} joined by anything in the code, {(a, b): event} where one sends and only the other hears)."""
    spec = importlib.util.spec_from_file_location("events_doc_test", ROOT / "tests" / "events_doc_test.py")
    doc = importlib.util.module_from_spec(spec)
    kept, sys.argv = sys.argv, ["events_doc_test.py", str(ROOT)]
    try:
        spec.loader.exec_module(doc)
    finally:
        sys.argv = kept
    sent, heard, _ = doc.events()
    any_way, only = set(), {}
    for event in sent:
        a, b = set(sent[event]) & names, set(heard.get(event, ())) & names
        any_way |= {frozenset((x, y)) for x in a for y in b if x != y}
        if len(a) == 1 and len(b - a) == 1:
            only.setdefault(frozenset((*a, *(b - a))), event)
    for name in names:
        folder = SCRIPTS / "better-life" / "parts" / name
        folder = folder if folder.is_dir() else SCRIPTS / name
        for file in folder.glob("*.lua"):
            if file.name == "test.lua":
                continue
            code = file.read_text(encoding="utf-8")
            for m in re.finditer(r"\b(?:running|runs|S\.runs)\)?\(\s*\"([\w-]+)\"", code):
                if m[1] in names and m[1] != name:
                    any_way.add(frozenset((name, m[1])))
            if re.search(r"better\.level\b", code) and name != "needs":
                any_way.add(frozenset((name, "needs")))
    return any_way, only


def main():
    names = {p.name for p in (SCRIPTS / "better-life" / "parts").iterdir() if p.is_dir()}
    names |= {p.name for p in SCRIPTS.iterdir() if p.is_dir()} - {"better-life", "probe"}
    lines = read(FILE.read_text(encoding="utf-8"))
    check(len(lines) > 150, f"only {len(lines)} lines")
    lang = {l: {row.split(" => ")[0] for row in (ROOT / "lang" / f"{l}.txt").read_text(encoding="utf-8").splitlines() if " => " in row} for l in ("de", "es")}
    any_way, only = ground(names)
    seen, needs = set(), {}
    for at, who, kind, other, words in lines:
        for name in (who, other):
            check(name in names, f"links.txt:{at}: no part and no mod is called {name}")
        check(who != other, f"links.txt:{at}: {who} belongs to itself")
        check((who, other) not in seen, f"links.txt:{at}: {who} and {other} stand there twice")
        seen.add((who, other))
        if who in names and other in names:
            check(frozenset((who, other)) in any_way, f"links.txt:{at}: nothing in the code joins {who} and {other}")
        if kind == "small":
            continue
        if kind == "needs":
            needs.setdefault(who, set()).add(other)
        check(words.endswith(".") and len(words) <= LONGEST, f"links.txt:{at}: one sentence of at most {LONGEST} letters: {words}")
        for l, have in lang.items():
            check(words in have, f"links.txt:{at}: not in lang/{l}.txt: {words}")
    for who in needs:                               # no circle
        way, todo = set(), set(needs[who])
        while todo:
            one = todo.pop()
            way.add(one)
            todo |= needs.get(one, set()) - way
        check(who not in way, f"{who} needs itself in the end")
    pairs = {frozenset((a, b)) for a, b in seen}
    lost = {k: e for k, e in only.items() if k not in pairs}
    for k, event in sorted(lost.items(), key=lambda x: sorted(x[0])):
        a, b = sorted(k)
        check(False, f'"{event}" goes between {a} and {b} alone, and links.txt does not say so')
    if "--missing" in sys.argv:                     # as lines to be put in
        by = {}
        for k in lost:
            a, b = sorted(k)
            by.setdefault(a, []).append(b)
        for a in sorted(by):
            print(f"{a} | small | {' '.join(sorted(by[a]))}")
    # a style that is chosen lacks nothing it cannot do without
    main_lua = (SCRIPTS / "better-life" / "main.lua").read_text(encoding="utf-8")
    styles = main_lua[main_lua.index("local STYLES = {"):]
    styles = styles[:styles.index("\n}\n")]
    on = set(re.findall(r'\{id = "([\w-]+)", name = "[^"]+", on = true', main_lua))
    for part in re.findall(r"parts = \{([^}]*)\}", styles):
        on |= set(re.findall(r'"([\w-]+)"', part))
        for who in sorted(on & needs.keys()):
            check(needs[who] <= on, f"a style switches {who} on without {', '.join(sorted(needs[who] - on))}")
    # Creator's Choice: all of it known, nothing it cannot do without missing, and the setup has the same mods
    last = main_lua[main_lua.index("STYLES[4] = {"):]
    last = last[:last.index("}}\n") + 2]
    mods = dict((a or b, name) for a, b, name in re.findall(r'(?:\["([\w-]+)"\]|\b(\w+)) = "([^"]+)"', last[last.index("mods = {"):]))
    on |= set(re.findall(r'"([\w-]+)"', re.search(r"parts = \{([^}]*)\}", last)[1]))
    parts = set(re.findall(r'\{id = "([\w-]+)", name = "', main_lua))
    check(on <= parts, f"Creator's Choice names parts that are not there: {', '.join(sorted(on - parts))}")
    for who in sorted(on & needs.keys()):
        check(needs[who] <= on | mods.keys(), f"Creator's Choice switches {who} on without {', '.join(sorted(needs[who] - on))}")
    left = {"first-week", "two-lives", "backroom", "casino", "channel", "camper", "hardcore"}
    check(parts - on == left, f"Creator's Choice: decide about {', '.join(sorted((parts - on) ^ left))}")
    named = dict(re.findall(r'\{id = "([\w-]+)", name = "([^"]+)"', main_lua))
    said = re.search(r'kNotCreators = "\|([^"]+)\|"', (SCRIPTS.parent.parent / "menu" / "launch_life.h").read_text(encoding="utf-8"))[1].split("|")
    check(set(said) == {named[i] for i in left}, "kNotCreators in menu/launch_life.h names other parts than Creator's Choice leaves out")
    for folder, name in sorted(mods.items()):
        text = (SCRIPTS / folder / "manifest.ini").read_text(encoding="utf-8") if (SCRIPTS / folder / "manifest.ini").exists() else ""
        check(re.search(rf"^name *= *{re.escape(name)}\s*$", text, re.M), f"Creator's Choice: {folder} is not a mod called {name}")
    setup = (SCRIPTS.parent.parent / "menu" / "launch_ui.h").read_text(encoding="utf-8")
    ids = set(re.search(r'\{"Creator\'s Choice", "[^"]+", \w+,\s*"([^"]+)"', setup)[1].split())
    check(ids == mods.keys() | {"better-life"}, f"Creator's Choice in the setup and in Better Life differ: {', '.join(sorted(ids ^ (mods.keys() | {'better-life'})))}")
    for fault in faults:
        print("FAIL", fault)
    print(f"links_test: {'FAIL' if faults else 'PASS'} ({checks} checks, {len(lines)} lines, {len(faults)} faults)")
    return bool(faults)


sys.exit(main())
