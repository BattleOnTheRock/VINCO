"""Built-in Lua mods (2026-12-21): every vh.* name a mod uses exists in the host, every native name it calls is known.
"vinco" is the long name of the same table. The names come from the rows of menu/lua/*.cpp (tools/lua_api.py). The examples for authors are looked at, too.

A misspelt name is nil in Lua and only fails in the game, at the moment that line runs. This check finds it here.
With a Lua compiler (--luac <path to luac 5.4>) it also checks the syntax of every file and that no mod reads or
writes a global that nobody defines.

Usage: python -I tests/mod_lint_test.py [--luac luac.exe]
"""
import collections
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import lua_api  # noqa: E402

natives = set(re.findall(r'"([A-Z0-9_]+::[A-Z0-9_]+)"', (ROOT / "menu" / "luanatives.h").read_text(encoding="utf-8", errors="replace")))
entries, coming = lua_api.read_api(ROOT)  # coming: written, but not in the table yet; a mod asks with vh.has
host_names = {n for n in [e.name for e in entries] + coming if not n.startswith("page:")}
tables = {n.split(".")[0] for n in host_names if "." in n}  # vh.store, vh.hud ...: here the second name counts, too
assert len(host_names) > 100 and {"log", "native", "store.get", "hud.hint"} <= host_names, "the rows of menu/lua/*.cpp were not found"
files = sorted((ROOT / "mods-builtin" / "scripts").rglob("*.lua")) + sorted((ROOT / "examples").glob("*/mod/*.lua"))
assert len(files) >= 30 and len(natives) > 1000, "mods or native names not found"



def one_value(code):
    """local a, b = p and f(p): "and" and "or" hand on one value only, so b is always nil. On 2026-12-25 that stopped the shops in the game."""
    out = []
    for m in re.finditer(r"(?:^|\b(?:local|then|do|else|end|return)\s)\s*(?:local\s+)?([A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)+)\s*=(?!=)\s*", code):
        deep, values, joined, quote, rest, at, full = 0, 1, False, None, code[m.end():], 0, False
        while at < len(rest):
            c = rest[at]
            if quote:
                at += 2 if c == "\\" else 1
                quote = None if c == quote else quote
                continue
            word = re.match(r"[A-Za-z_]\w*", rest[at:])
            if word:
                if deep == 0 and word.group() in ("if", "local", "for", "return", "end", "then", "do", "while", "else", "elseif", "function"):
                    break
                if deep == 0 and full and word.group() not in ("and", "or"):  # a word after a value: the next statement of the same line
                    break
                joined = joined or deep == 0 and word.group() in ("and", "or")
                full = word.group() not in ("and", "or", "not")
                at += word.end()
                continue
            if c in "\"'":
                quote = c
            elif c in "([{":
                deep += 1
            elif c in ")]}":
                deep -= 1
                if deep < 0:
                    break
            elif deep == 0 and c == ",":
                values, joined = values + 1, False
            elif deep == 0 and c == ";" or rest[at:at + 2] == "--":
                break
            if not c.isspace():
                full = c in ")]}\"'" or c.isdigit()
            at += 1
        if joined and values < m.group(1).count(",") + 1:
            out.append(m.group(1))
    return out


assert one_value("local s, d = p and near(p, 250)") == ["s, d"] and one_value("if x then a, b = f(x) or g(x) end") == ["a, b"]
assert not one_value("local s, d = near(p and q, 250)") and not one_value("local s, d = p and q, 5") and not one_value("local s = p and near(p)")
assert not one_value('local _, m = sent("mail") text = m and m.text or ""') and one_value("local a, b = x and #y.z or not f(1) c = 2") == ["a, b"]

problems = []
own = set()  # names a mod puts into vh itself (vh.better = ...)
for f in files:
    own.update(re.findall(r"\b(?:vh|vinco)\.([a-z_0-9]+)\s*=[^=]", f.read_text(encoding="utf-8")))
own.add("mod")  # vh.mod: name, folder and version of the mod itself
own.add("better")  # better-life/main.lua hands its parts a vh of their own with this table in it
used_names, used_natives = collections.Counter(), collections.Counter()
for f in files:
    for n, line in enumerate(f.read_text(encoding="utf-8").split("\n"), 1):
        problems += [f"{f.relative_to(ROOT)}:{n}: only the first of {names} gets a value: \"and\" and \"or\" hand on one" for names in one_value(line)]
        code = re.sub(r"--.*$", "", line) if '"' not in line.split("--")[-1] else line
        for m in re.finditer(r"\b(?:vh|vinco)\.([a-z_0-9]+)(\.[a-z_0-9]+)?", code):
            name = m.group(1) + (m.group(2) or "") if m.group(1) in tables else m.group(1)
            used_names[name] += 1
            if name not in host_names | tables | own:
                problems.append(f"{f.relative_to(ROOT)}:{n}: vh.{name} is not a function of the host")
        for m in re.finditer(r'"([A-Z0-9_]+::[A-Z0-9_]+)"', line):
            used_natives[m.group(1)] += 1
            if m.group(1) not in natives:
                problems.append(f"{f.relative_to(ROOT)}:{n}: native {m.group(1)} is not in menu/luanatives.h")

# A prompt stays until note_close: a handle that is forgotten when the key is pressed leaves it on the screen for good (2026-12-30).
for f in files:
    code = f.read_text(encoding="utf-8")
    for m in re.finditer(r"([\w.]+) = (?:\1 or )?(?:[^\n]{0,40} and )?vh\.prompt\{", code):
        use = re.compile(r"on_use = function\(\)([^\n]*)((?:\n[^\n]*){0,2})").search(code, m.end(), m.end() + 900)
        if not use or "\n" in code[m.end():use.start()]:
            continue
        body = use.group(1) if re.search(r"\bend\}", use.group(1)) else use.group(1) + use.group(2)
        body = re.split(r"\bend\}", body)[0]
        if re.search(rf"(?<![\w.]){re.escape(m.group(1))} = nil", body) and "note_close" not in body:
            problems.append(f"{f.relative_to(ROOT)}:{code.count(chr(10), 0, m.start()) + 1}: the prompt is forgotten when it is used and stays on the screen: vh.note_close first")

luac = sys.argv[sys.argv.index("--luac") + 1] if "--luac" in sys.argv else None
STD = set("_ENV _G assert error ipairs pairs next pcall xpcall select tostring tonumber type print rawget rawset rawequal "
          "rawlen setmetatable getmetatable math string table os utf8 coroutine require load vh vinco".split())
if luac:
    for f in files:
        r = subprocess.run([luac, "-p", str(f)], capture_output=True, text=True)
        if r.returncode:
            problems.append(f"{f.relative_to(ROOT)}: {r.stderr.strip()}")
            continue
        listing = subprocess.run([luac, "-l", "-l", "-p", str(f)], capture_output=True, text=True, errors="replace").stdout
        for m in re.finditer(r'\[(\d+)\]\s+(GETTABUP|SETTABUP)\s+.*?; _ENV "([^"]+)"', listing):
            line, op, name = m.groups()
            if op == "SETTABUP":
                problems.append(f"{f.relative_to(ROOT)}:{line}: writes the global {name} (use local)")
            elif name not in STD and not (name == "T" and f.name == "test.lua") and not (f.name == "keep.lua" and name in ("T", "LIST", "THING", "STEP", "MEMO")):  # T: what a mod's own test gets; the others: menu/keep_round.h, stepHead
                problems.append(f"{f.relative_to(ROOT)}:{line}: reads the global {name}, which nobody defines")

for p in problems:
    print(p)
assert not problems, f"{len(problems)} problem(s) in the built-in mods"
print(f"mod_lint_test: PASS ({len(files)} files, {len(used_names)} vh names, {len(used_natives)} natives"
      + (", syntax and globals checked" if luac else "") + ")")
