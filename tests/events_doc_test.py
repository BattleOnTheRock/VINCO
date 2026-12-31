#!/usr/bin/env python3
"""docs/lua-api.md against the mods: every event a built-in mod sends has its row under "Events between the mods", and every event the page
names there, or in the tables of the conversations, is sent or heard by a mod.

    python -I tests/events_doc_test.py [source folder]           compares
    python -I tests/events_doc_test.py [source folder] --fix     writes the columns "Sent by" and "Heard by" of the table anew, out of the code
    python -I tests/events_doc_test.py [source folder] --list    who sends and who hears each event, out of the code

The names come out of vh.emit(...) and vh.on(...) in mods-builtin/scripts; what a test.lua sends does not count. A name that is not written
in the call itself is looked for in the loop or in the calls of the function it comes from. A call where that fails is an error, too, so
that no event gets past this test unseen. Old names in the last two columns are only told: they are no error.
"""
import re
import sys
from collections import defaultdict
from pathlib import Path

ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
ROOT = Path(ARGS[0]).resolve() if ARGS else Path(__file__).resolve().parents[1]
SCRIPTS, PAGE = ROOT / "mods-builtin" / "scripts", ROOT / "docs" / "lua-api.md"
STAGE = {"deed": "deed", "news": "news", "date": "date_add", "undate": "date_drop", "called": "uninvited", "person": "stage_people", "approach": "stage_begins", "claim": "person_held", "borrow": "person_held"}  # stage.lua sends these for a mod
FREE = {("better-life/main.lua", "name"),                        # hands the calls of the parts on
        ("better-life/parts/conversations/dialogue.lua", "s.emit"), ("better-life/parts/conversations/talk.lua", "fx.event")}  # names out of an author's text
TEXT = r'"(?:[^"\\\n]|\\.)*"' + r"|'(?:[^'\\\n]|\\.)*'"


def code(text: str) -> str:
    """Without its comments; every line stays where it was."""
    return re.sub(rf"({TEXT})|--\[\[.*?\]\]|--[^\n]*", lambda m: m[1] or "\n" * m[0].count("\n"), text, flags=re.S)


def inside(text: str, at: int) -> list[str]:
    """What stands between the bracket at this place and its other half, parted at the commas."""
    depth, parts, start = 0, [], at + 1
    for m in re.compile(rf"{TEXT}|[()\[\]{{}},]").finditer(text, at):
        if m[0] in "([{": depth += 1
        elif m[0] in ")]}":
            depth -= 1
            if not depth: return [p.strip() for p in [*parts, text[start:m.start()]]]
        elif m[0] == "," and depth == 1: parts.append(text[start:m.start()]); start = m.end()
    return []


def literals(part: str) -> list[str]:
    return re.findall(r'"([\w:.*-]+)"', re.sub(r'[=~]=\s*"[^"]*"', "", part))


def names(word: str, text: str, at: int, folder: dict[str, str]) -> list[str]:
    """The event a call is about: written in it, or in the loop or the function around it."""
    if found := literals(word): return found
    if not re.fullmatch(r"\w+", word): return []
    loops = [m for m in re.finditer(rf"\bfor (?:_, )?{word}\b(?:, \w+)? in i?pairs(?=\()", text) if m.start() < at]
    funcs = [m for m in re.finditer(r"function ?([\w.:]*)(?=\()", text) if m.start() < at and word in inside(text, m.end())]
    if loops and (not funcs or loops[-1].start() > funcs[-1].start()):
        given = inside(text, loops[-1].end())[0]
        table = re.search(rf"\b{re.escape(given)} = (?=\{{)", text)
        rows = inside(text, table.end()) if table else inside(given, 0) if given.startswith("{") else []
        return [n for row in rows for n in re.findall(r"^(\w+)\s*=", row) or literals(row)]
    if not funcs or not funcs[-1][1]: return []
    place, name = inside(text, funcs[-1].end()).index(word), re.split(r"[.:]", funcs[-1][1])[-1]
    calls = [inside(t, m.end()) for t in folder.values() for m in re.finditer(rf"(?<!function )\b{name}(?=\()", t)]
    return [n for call in calls if len(call) > place for n in literals(call[place])]


def mods() -> dict[str, dict[str, str]]:
    found = defaultdict(dict)
    for path in sorted(SCRIPTS.rglob("*.lua")):
        if path.name.endswith("test.lua"): continue
        way = path.relative_to(SCRIPTS).parts
        if way[0] == "probe": continue  # Game probe is of the test version only: no page for players names it
        found[way[2] if way[1] == "parts" else way[0]]["/".join(way)] = code(path.read_text(encoding="utf-8-sig"))
    return found


def events() -> tuple[dict, dict, list]:
    sent, heard, unclear = defaultdict(set), defaultdict(set), []
    for mod, folder in mods().items():
        for file, text in folder.items():
            if file.endswith("/stage.lua"): continue
            for m in re.finditer(r"\b(?:vh|real)\.(emit|on)(?=\()", text):
                word = inside(text, m.end())[0]
                found = names(word, text, m.start(), folder)
                if not found and (file, word) not in FREE: unclear.append(f"{file}, line {text.count(chr(10), 0, m.start()) + 1}: which event is {m[0]}({word}?")
                for name in found: (sent if m[1] == "emit" else heard)[name].add(mod)
            if any(f.endswith("/stage.lua") for f in folder):
                for m in re.finditer(r"\bS\.(\w+)(?=[({])", text):
                    if m[1] in STAGE: sent[STAGE[m[1]]].add(mod)
    return sent, heard, unclear


def named(page: str) -> tuple[set, set]:
    """The events in the table between the marks, and those of all tables of events but the menu's own."""
    def rows(part):
        for table in re.findall(r"(?m)^\| (?:Event|You send) \|.*\n\|[-|: ]+\|\n((?:\|.*\n?)+)", part):
            for row in table.splitlines(): yield from re.findall(r"`([a-z]\w*)`", re.sub(r"\{.*?\}`", "`", row.split("|")[1]).replace("` `", " "))
    table = re.search(r"(?s)<!-- events:start -->(.*?)<!-- events:end -->", page)
    return set(rows(table[1])) if table else set(), set(rows(page))


def filled(page: str, sent: dict, heard: dict) -> str:
    """The page with the last two columns as the code has them: up to eight mods by their folder, above that only how many."""
    def who(mods): return ", ".join(sorted(mods)) if 0 < len(mods) <= 8 else f"{len(mods)} mods" if mods else "for your own mods"
    def row(m): return f"| `{m[1]}` | {m[2]} | {who(sent.get(m[1], ()))} | {'every mod with a scene' if m[1] in ('uninvited', 'stage_people', 'person_held', 'stage_begins') else who(heard.get(m[1], ()))} |"
    return re.sub(r"(?s)<!-- events:start -->.*?<!-- events:end -->", lambda t: re.sub(r"(?m)^\| `(\w+)` \| ([^|]*) \|[^|]*\|[^|]*\|$", row, t[0]), page)


def main() -> int:
    sent, heard, unclear = events()
    if "--list" in sys.argv:
        for name in sorted({*sent, *heard}): print(f"{name}\n  sent by   {', '.join(sorted(sent[name])) or '-'}\n  heard by  {', '.join(sorted(heard[name])) or '-'}")
        return 0
    page = PAGE.read_bytes().decode("utf-8")
    if (new := filled(page, sent, heard)) != page:
        if "--fix" in sys.argv: PAGE.write_bytes(new.encode("utf-8")); page = new; print("events_doc_test: columns written anew")
        else: print("docs/lua-api.md: who sends and who hears has changed, --fix writes it (no error)")
    table, everywhere = named(page)
    all_sent = {name for name in sent if sent[name]}
    wrong = unclear + [f"{name}: {', '.join(sorted(sent[name]))} sends it, and the table does not name it" for name in sorted(all_sent - table)]
    wrong += [f"{name}: the page names it, and no mod sends or hears it" for name in sorted(everywhere - {n for n in {*sent, *heard} if sent[n] or heard[n]})]
    if not table: wrong.append("no table between <!-- events:start --> and <!-- events:end -->")
    for line in wrong: print("docs/lua-api.md:", line)
    print(f"events_doc_test: {'FAIL' if wrong else 'PASS'} ({len(all_sent)} events sent by the mods, {len(table)} in the table, {len(wrong)} wrong)")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
