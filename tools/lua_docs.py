"""The reference of the Lua interface: docs/lua-reference.md, every function with arguments, answer, permission, errors, since when and an example.

    python -I tools/lua_docs.py                        writes docs/lua-reference.md
    python -I tools/lua_docs.py --check                is it up to date, and has every function its entry?
    python -I tools/lua_docs.py --run <modtest.exe> <work folder>    runs every example, as a mod of its own in the test world
    python -I tools/lua_docs.py --self-test

Arguments, answers and permissions come out of the host's own table (tools/lua_api.py), what a function does out of the tables of
docs/lua-api.md, the rest out of sdk/lua/reference.txt. Exit code 1: something is missing or out of date.
"""
import argparse
import dataclasses
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import lua_api  # noqa: E402
SOURCE, PAGE, GUIDE = "sdk/lua/reference.txt", "docs/lua-reference.md", "docs/lua-api.md"
VERSION = re.compile(r"kApiMajor = (\d+), kApiMinor = (\d+)")
BLOCKS = re.compile(r"^= (\S+)(?: (\d+\.\d+))?$")


@dataclasses.dataclass
class Entry:
    since: str = "1.0"
    errors: list = dataclasses.field(default_factory=list)
    example: list = dataclasses.field(default_factory=list)


def read_source(text):
    """{full name: Entry}, [what cannot be read]"""
    out, wrong, now = {}, [], None
    for n, line in enumerate(text.splitlines(), 1):
        if line.startswith("#"):
            continue
        if found := BLOCKS.match(line):
            if found[1] in out:
                wrong.append(f"{SOURCE}:{n}: {found[1]} is there twice")
            now = out[found[1]] = Entry(found[2] or "1.0")
        elif line.startswith("! ") and now:
            now.errors.append(line[2:])
        elif (line.startswith("    ") or not line.strip()) and now:
            now.example.append(line[4:])
        elif line.strip():
            wrong.append(f"{SOURCE}:{n}: not understood: {line}")
    for entry in out.values():
        while entry.example and not entry.example[-1].strip():
            entry.example.pop()
    return out, wrong


def cells(line):
    """The cells of a row of a table; a | behind a \\ belongs to the text."""
    return [c.strip() for c in re.split(r"(?<!\\)\|", line.strip().strip("|"))]


def descriptions(guide):
    """{full name: what the row of docs/lua-api.md says about it}. A row may name two functions."""
    out = {}
    for line in guide.splitlines():
        if not line.startswith("| `"):
            continue
        row = cells(line)
        for name in re.findall(r"`((?:vh\.[a-z_0-9]+(?:\.[a-z_0-9]+)?|page:[a-z_0-9]+))[({]", row[0]):
            if len(row) > 1 and row[-1]:
                out.setdefault(name, row[-1])
    return out


def anchor(name):
    return re.sub(r"[^a-z0-9_-]", "", name.lower())


def faults(entries, source, told, version):
    names, out = {e.full for e in entries}, []
    out += [f"{SOURCE}: {e.full} has no entry ({e.file})" for e in entries if e.full not in source]
    out += [f"{SOURCE}: {name} is no function of the host" for name in source if name not in names]
    out += [f"{SOURCE}: {name} has no example" for name, one in source.items() if not one.example]
    out += [f"{SOURCE}: {name} is since {one.since}, the interface is {version}" for name, one in source.items()
            if tuple(map(int, one.since.split("."))) > tuple(map(int, version.split(".")))]
    out += [f"{GUIDE}: no row of a table says what {e.full} does" for e in entries if e.full not in told]
    return out


def page(entries, source, told, version):
    out = ["# Every function of the Lua interface", "", "[← Lua mods](lua-api.md)", "",
           "<!-- Written by tools/lua_docs.py out of the source, docs/lua-api.md and sdk/lua/reference.txt: do not edit it here. -->", "",
           f"Interface **{version}**, {len(entries)} functions. For looking things up; [lua-api.md](lua-api.md) explains how they belong together, and [lua-changes.md](lua-changes.md) says what is new in which version.", "",
           "**The same for all of them.** Square brackets: may be left out. A value of the wrong kind or outside its limits is an error with file and line, and an error nobody catches ends the mod. What only does not work *now* answers "
           "`nil` or `false`. A function whose *permission* your manifest does not name is an error that says what to add; one the player has not allowed is the error *the player has not allowed this mod \"...\"*: ask `vh.allowed` first. "
           "In the examples `page` is a page of the mod and `me` the player. A test runs every one of them.", ""]
    chapters = dict.fromkeys(e.chapter for e in entries)
    for chapter in chapters:
        mine = [e for e in entries if e.chapter == chapter]
        out.append(f"**{chapter}:** " + " · ".join(f"[`{e.full}`](#{anchor(e.full)})" for e in mine) + "  ")
    for chapter in chapters:
        out += ["", f"## {chapter}"]
        for e in (e for e in entries if e.chapter == chapter):
            one = source[e.full]
            out += ["", f'### <a id="{anchor(e.full)}"></a>`{e.full}`', "", told[e.full].replace("](#", "](lua-api.md#").replace("\\|", "|"), "",
                    f"`{e.full}({e.arguments})` -> `{e.answer}`" if e.answer != "nothing" else f"`{e.full}({e.arguments})`", "",
                    f"Since {one.since} · " + (f"permission `{e.permission}`" if e.permission else "no permission")]
            out += [""] * bool(one.errors) + [f"- {error}" for error in one.errors]
            out += ["", "```lua", *one.example, "```"]
    return "\n".join(out) + "\n"


def run(entries, source, modtest, work):
    """One mod for each example, so that none hides the fault of another. Its test loads it, presses its buttons and lets ten seconds pass."""
    work = pathlib.Path(work).resolve()
    mods, bad = work / "examples", []
    made = {anchor(e.full).replace(".", "-") for e in entries}
    for old in sorted(mods.iterdir()) if mods.is_dir() else ():  # the example of a function that is gone or has another name now: it would run for ever
        mark = old / "manifest.ini"
        if old.is_dir() and old.name not in made and mark.is_file() and "author = Reference\n" in mark.read_text(encoding="utf-8", errors="replace"):
            shutil.rmtree(old)
    for e in entries:
        folder = mods / anchor(e.full).replace(".", "-")
        folder.mkdir(parents=True, exist_ok=True)
        needs = "natives, spawn, cash, files, menu"
        (folder / "manifest.ini").write_text(f"id = {folder.name}\nname = {e.full.replace(':', ' ')}\nversion = 1.0.0\nauthor = Reference\npermissions = {needs}\n", encoding="utf-8")
        body = "\n".join(source[e.full].example)
        if e.full == "vh.bundle":
            for part in ("fishing", "ferry"):
                (folder / "parts" / part).mkdir(parents=True, exist_ok=True)
                (folder / "parts" / part / "main.lua").write_text('vh.page("Of the part"):info("Runs")\n', encoding="utf-8")
                (folder / "parts" / part / "test.lua").write_text('T.case("runs", function() T.pass("runs") end)\n', encoding="utf-8")
        head = 'local me = vh.native("PLAYER::PLAYER_PED_ID")\n' + ("" if e.full == "vh.bundle" else 'local page = vh.page("Example")\n')
        (folder / "main.lua").write_text(head + "do\n" + body + "\nend\n", encoding="utf-8")
        (folder / "test.lua").write_text('T.case("the example runs", function() T.wait(10000) T.pass("no error") end)\n', encoding="utf-8")
    said = subprocess.run([modtest, str(mods), str(work / "run")], capture_output=True, text=True, encoding="utf-8", errors="replace")
    lines = [line for line in said.stdout.splitlines() if line.strip()]
    bad = [line for line in lines if re.search(r"\bFAIL\b|error|turned off", line)]
    print("\n".join(bad[:60] or lines[-1:]))
    print(f"lua_docs: {'PASS' if said.returncode == 0 else 'FAIL'} ({len(entries)} examples run)")
    return 0 if said.returncode == 0 else 1


def self_test():
    good, none = read_source("# note\n= vh.a 1.1\n! Look.\n    one()\n\n    two()\n\n= page:b\n    b()\n")
    entry = lambda name, permission="": lua_api.Entry(name, permission, "x", "bool", "C", "f")  # noqa: E731
    told = descriptions("| `vh.a(x)`, `vh.c(y)` -> bool | cash | does a |\n| `page:b(x)` | does \\| b |\n")
    cases = {"an entry with its version, a hint and an example": not none and good["vh.a"] == Entry("1.1", ["Look."], ["one()", "", "two()"]) and good["page:b"].since == "1.0",
             "a line nobody understands": read_source("= vh.a\noops\n")[1] == [f"{SOURCE}:2: not understood: oops"],
             "twice the same": "twice" in read_source("= vh.a\n    x()\n= vh.a\n    x()\n")[1][0],
             "two functions in one row, a bar in a text": told == {"vh.a": "does a", "vh.c": "does a", "page:b": "does \\| b"},
             "all is there": faults([entry("a"), entry("page:b")], good, told, "1.1") == [],
             "a function without an entry": any("vh.c has no entry" in f for f in faults([entry("a"), entry("page:b"), entry("c")], good, told, "1.1")),
             "an entry without a function": any("page:b is no function" in f for f in faults([entry("a")], good, told, "1.1")),
             "from a version that is not there yet": any("since 1.1" in f for f in faults([entry("a"), entry("page:b")], good, told, "1.0")),
             "a function no table explains": any("no row" in f for f in faults([entry("a"), entry("page:b")], good, {}, "1.1")),
             "the page": "permission `cash`" in page([entry("a", "cash")], good, told, "1.1") and "two()" in page([entry("a")], good, told, "1.1")}
    for what, fine in cases.items():
        print(f"{'pass' if fine else 'FAIL'}  {what}")
    print(f"lua_docs self-test: {'PASS' if all(cases.values()) else 'FAIL'} ({len(cases)} cases)")
    return 0 if all(cases.values()) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--run", nargs=2, metavar=("MODTEST", "WORK"))
    parser.add_argument("--self-test", action="store_true")
    options = parser.parse_args()
    if options.self_test:
        return self_test()
    entries, _ = lua_api.read_api(ROOT)
    major, minor = VERSION.search((ROOT / "menu" / "mod_order.h").read_text(encoding="utf-8")).groups()
    version = f"{major}.{minor}"
    source, wrong = read_source((ROOT / SOURCE).read_text(encoding="utf-8"))
    told = descriptions((ROOT / GUIDE).read_text(encoding="utf-8"))
    wrong += faults(entries, source, told, version)
    if wrong:
        print("\n".join(wrong + ["lua_docs: FAIL"]))
        return 1
    if options.run:
        return run(entries, source, *options.run)
    text = page(entries, source, told, version)
    if options.check:
        fine = (ROOT / PAGE).is_file() and (ROOT / PAGE).read_text(encoding="utf-8") == text
        print(f"lua_docs: {'PASS' if fine else f'FAIL, {PAGE} is old: python -I tools/lua_docs.py'} ({len(entries)} functions)")
        return 0 if fine else 1
    (ROOT / PAGE).write_text(text, encoding="utf-8", newline="\n")
    print(f"lua_docs: {PAGE} written, {len(entries)} functions")
    return 0


if __name__ == "__main__":
    sys.exit(main())
