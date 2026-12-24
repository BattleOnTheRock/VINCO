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

problems = []
own = set()  # names a mod puts into vh itself (vh.better = ...)
for f in files:
    own.update(re.findall(r"\b(?:vh|vinco)\.([a-z_0-9]+)\s*=[^=]", f.read_text(encoding="utf-8")))
own.add("better")  # better-life/main.lua hands its parts a vh of their own with this table in it
used_names, used_natives = collections.Counter(), collections.Counter()
for f in files:
    for n, line in enumerate(f.read_text(encoding="utf-8").split("\n"), 1):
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
            elif name not in STD and not (name == "T" and f.name == "test.lua"):  # T: what a mod's own test gets
                problems.append(f"{f.relative_to(ROOT)}:{line}: reads the global {name}, which nobody defines")

for p in problems:
    print(p)
assert not problems, f"{len(problems)} problem(s) in the built-in mods"
print(f"mod_lint_test: PASS ({len(files)} files, {len(used_names)} vh names, {len(used_natives)} natives"
      + (", syntax and globals checked" if luac else "") + ")")
