"""tools/native_lists.py and the three lists it makes. Run: python -I tests/native_lists_test.py"""
import collections
import contextlib
import importlib.util
import io
import json
import pathlib
import re
import shutil
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
failed = []


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    sys.modules[name] = module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


nl = load("native_lists")


def check(name, ok, why=""):
    if not ok:
        failed.append(f"{name}: {why}")


def run(*args):
    says = io.StringIO()
    with contextlib.redirect_stdout(says):
        return nl.main([str(a) for a in args]), says.getvalue()


# ---- small things ---------------------------------------------------------------------------------------------------------------
for text, value in (("", 0), ("a", 0xCA2E9442), ("adder", 0xB779A091), ("ADDER", 0xB779A091)):
    check("joaat", nl.shared.joaat(text) == value, f"{text!r} gives 0x{nl.shared.joaat(text):08X}")

# ---- the lists in the source are what the tool writes ---------------------------------------------------------------------------
code, says = run("--check")
check("current", code == 0 and "PASS" in says, says)
data = nl.read_natives()
check("numbers", (len(data.today), len(data.old)) == (6829, 230), f"{len(data.today)} natives, {len(data.old)} old names")
cpp, table, lua = ((ROOT / f).read_text(encoding="utf-8") for f in ("sdk/vinco/natives.h", "hook/native_table.inc", "menu/luanatives.h"))
for name in nl.LISTS:
    raw = (ROOT / name).read_bytes()
    check("credit", all(w in raw[:900] for w in (b"tools/native_lists.py", b"modpapi", b"CC BY 4.0", b"creativecommons.org/licenses/by/4.0", b"changed:")), name)
    check("end of the file", raw.endswith(b"\n") and not raw.endswith(b"\n\n"), name)

# ---- natives.h: read as text, without the tool ----------------------------------------------------------------------------------
functions, order, space, comment = {}, [], None, ""
for line in cpp.splitlines():
    if m := re.fullmatch(r"namespace (\w+) \{", line):
        space = m[1]
        order.append((space, []))
    elif line.startswith("\t// "):
        comment = line[4:]
    elif m := re.fullmatch(r"\tstatic inline (\w+) (\w+)\((.*)\) \{ (return )?vh::invoke<(\w+)>\((0x[0-9A-F]{16})ull(.*)\); \}", line):
        ret, name, takes, back, asked, number, gives = m.groups()
        takes = takes.split(", ") if takes else []
        check("natives.h", asked == ("bool" if ret == "BOOL" else ret) and bool(back) == (ret != "void") and gives == "".join(f", p{i}" for i in range(len(takes)))
              and all(t.split()[1:] == [f"p{i}"] for i, t in enumerate(takes)) and f"{space}::{name}" not in functions, line)
        functions[f"{space}::{name}"] = (int(number, 16), ret, [t.split()[0] for t in takes], comment)
        order[-1][1].append(name)
    else:
        check("natives.h", line in ("", "}", "#pragma once", '#include "invoke.h"') or line.startswith("// "), line)
check("functions", len(functions) == 7059, len(functions))
check("namespaces", len(order) == 54 and [s for s, _ in order] == sorted(s for s, _ in order), len(order))
check("order", all(names == sorted(names) for _, names in order), "a namespace is not sorted")
check("old names", sum("old name of" in f[3] for f in functions.values()) == 230, "not 230 of them")
for old in data.old:
    a, b = functions[old.full], functions.get(old.now)
    check("old name", b is not None and a[:3] == b[:3] and a[3].endswith("old name of " + old.now), old.full)
check("build line", "game_scarlett_master.exe 1.0.2.1" in cpp and "1794606036" in cpp, "")
check("ends the game", [n for n, f in functions.items() if "ends the game" in f[3]] == ["DEBUG::VI_CRASH_NOW_INT", "DEBUG::VI_CRASH_NOW_STRING"], "the two are not marked")

# ---- native_table.inc -------------------------------------------------------------------------------------------------------------
rows = [re.fullmatch(r'\{0x([0-9A-F]{16})ull, "(\w+)", "([ihfbaev]*)", "([ihfbaev]?|c\d+)", "([a-z-]+)"\},', l) for l in table.splitlines()[1:]]
check("table", len(rows) == 6829 and all(rows), f"{len(rows)} rows, first bad one: {next((i + 2 for i, m in enumerate(rows) if not m), None)}")
rows = [m.groups() for m in rows if m]
check("table order", [r[1] for r in rows] == sorted(r[1] for r in rows), "")
check("raw cells", sorted(r[3] for r in rows if r[3].startswith("c")) == ["c10", "c3", "c4", "c4", "c4", "c6"], "")
in_table = {r[1]: r[2:4] for r in rows}

# ---- luanatives.h -----------------------------------------------------------------------------------------------------------------
kinds = re.findall(r'^    \{"([A-Z_0-9]+::\w+)", 0x([0-9A-F]{16})ull, "([vEVihfba]+)"\},$', lua, re.M)
check("Lua rows", len(kinds) == 7057 == lua.count('    {"'), len(kinds))
check("Lua order", [k[0].encode() for k in kinds] == sorted({k[0].encode() for k in kinds}), "")
check("Lua struct", "struct NativeRow { const char* name; uint64_t id; const char* kinds; };\ninline const NativeRow kNativeRows[] = {\n" in lua, "")
signature = {name: letters for name, _, letters in kinds}
LETTER = {"void": "v", "int": "i", "Hash": "h", "float": "f", "BOOL": "b", "Any": "a", "uint64_t": "a", "Entity": "E", "Vector3": "V"}
for name, (number, ret, takes, comment) in functions.items():
    if "ends the game" in comment:
        check("ends the game", name not in signature, name + " can be called by mods")
    else:
        check("both lists", signature.get(name) == LETTER[ret] + "".join(LETTER[t] for t in takes), name)
check("both lists", {n: int(i, 16) for n, i, _ in kinds}.items() <= {n: f[0] for n, f in functions.items()}.items(), "ids differ")
first = {r: sum(k[2][0] == r for k in kinds) for r in "vbihaEfV"}
check("results", first == {"v": 3599, "b": 1879, "i": 641, "h": 244, "a": 238, "E": 209, "f": 184, "V": 63}, first)

# ---- the corrections in all lists -------------------------------------------------------------------------------------------------
check("model key", functions["ENTITY::GET_ENTITY_MODEL"][:3] == (0x6DEF2C9A2589560C, "uint64_t", ["Entity"]) and signature["ENTITY::GET_ENTITY_MODEL"] == "aE"
      and in_table["GET_ENTITY_MODEL"] == ("e", "h"), "")
for name, letters, small in (("GET_ENTITY_SPEED_VECTOR", "VEb", ("eb", "v")), ("GET_ENTITY_QUATERNION", "vEaaaa", ("eaaaa", "")), ("GET_ENTITY_ROTATION_VELOCITY", "VE", ("e", "v")),
                             ("_GET_ENTITY_FORWARD_VECTOR_YX", "VE", ("e", "v")), ("_GET_ENTITY_WORLD_POSITION_OF_DIMENSIONS", "vEaa", ("eaa", ""))):
    check("correction", signature["ENTITY::" + name] == letters and in_table[name] == small and functions["ENTITY::" + name][2][0] == "Entity", name)
# Cells the game reads whole: 64 bits in all three lists, of every one that is corrected to "any".
corrected = [l.split("\t") for l in (ROOT / "data" / nl.CORRECTIONS).read_text(encoding="utf-8").splitlines()[1:]]
short = {n.split("::")[1]: n for n in functions}
for name, number, place, word, _ in corrected:
    if word == "any":
        check("a whole cell", functions[short[name]][2][int(place)] == "Any" and signature[short[name]][1 + int(place)] == "a" and in_table[name][0][int(place)] == "a", f"{name} {place}")
check("model keys", all(signature[n] == k for n, k in {"STREAMING::REQUEST_MODEL": "vab", "VEHICLE::IS_THIS_MODEL_A_BOAT": "ba", "VEHICLE::GET_CLOSEST_VEHICLE": "EVfai", "OBJECT::CREATE_PICKUP": "EhVhibaifEi"}.items()), "")
# Names of ours: in all lists, how sure they are, and the one before goes on working in C++ and Lua (foreign mods are looked up in the same list).
named = [(name, int(number, 16), word, seen) for name, number, place, word, seen in corrected if place == "name"]
check("names of ours", len(named) == 6 and sum(s.startswith("in the game:") for *_, s in named) == 1, named)
for name, number, word, seen in named:
    new, old = short[word], short[name]
    check("names of ours", functions[new][:3] == functions[old][:3] and functions[new][0] == number and signature[new] == signature[old] and word in in_table and name not in in_table
          and functions[new][3] == ("ours-seen" if seen.startswith("in the game:") else "ours-unconfirmed") and functions[old][3].endswith("old name of " + new), word)
check("no other name begins like ours", {n for n in short if n.startswith("VINCO")} == {w for _, _, w, _ in named}, "")
check("rows others look for", all(r in lua for r in ('{"PATHFIND::GET_STREET_NAME_AT_COORD", 0x4B3E1B3FD14BEF8Dull, "vVaa"}', '{"ENTITY::GET_ENTITY_COORDS", 0x6C660BB25792A0F9ull, "VEb"}')), "")


# ---- what the source calls is there, with as many arguments ------------------------------------------------------------------------
def arguments(text, at, lua_code):
    """How many arguments stand from here to the closing bracket; None when it cannot be told."""
    depth, commas, any_ = 0, 0, False
    while at < len(text):
        c = text[at]
        if c in "\"'":
            end = at + 1
            while end < len(text) and text[end] != c:
                end += 2 if text[end] == "\\" else 1
            at, any_ = end + 1, True
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            if not depth:
                return commas + 1 if any_ else 0
            depth -= 1
        elif c == "," and not depth:
            commas += 1
        if lua_code and not depth and text.startswith(("...", "table.unpack", "unpack("), at):
            return None
        any_ = any_ or not c.isspace()
        at += 1
    return None


# Wrong on purpose: these tests ask what happens to a name that no native has. (file, name): how often it stands there, and why. Any other wrong
# name in the same file is a mistake, and so is a row here that is no longer needed.
WRONG_ON_PURPOSE = {
    ("tests/luabasetest.cpp", "PLAYER::NOBODY"): (1, "the search for a name says that there is none"),
    ("tests/luatest.cpp", "PLAYER::NOBODY_AT_ALL"): (1, "a mod is told that there is no such native"),
    ("tests/luanativestest.cpp", "ENTITY::GET_ENTITY_COORD"): (2, "a letter is missing, and the message names the right one"),
    ("tests/luanativestest.cpp", "PED::GET_ENTITY_COORDS"): (1, "the right name in the wrong namespace"),
    ("tests/luanativestest.cpp", "ENTITY::GET_ENTITY_HEALT"): (1, "many are near, and the message names three at most"),
    ("tests/luanativestest.cpp", "ENTITY::NOTHING_LIKE_THIS_AT_ALL"): (2, "nothing is near enough to be named"),
    ("tests/luanativestest.cpp", "PED::SET_PED_CONFIG_FLAGG"): (5, "the same wrong name again and again must not cost the game its time"),
    ("tests/lua-contract/mods/c-values/test.lua", "ENTITY::NO_SUCH_THING"): (1, "the call fails, as mods rely on"),
    ("tests/lua-contract/mods-new/n-texts/test.lua", "ENTITY::GET_ENTITY_CORDS"): (1, "the message names the nearest names"),
}
on_purpose = collections.Counter()
spaces, calls, names = {s for s, _ in order}, 0, set()
for folder, patterns in (("menu", ("*.cpp", "*.inc", "*.h")), ("tests", ("*.cpp", "*.inc", "*.h", "*.lua")), ("mods-builtin", ("*.lua",)), ("examples", ("*.lua",))):
    for path in sorted(p for pattern in patterns for p in (ROOT / folder).rglob(pattern)):
        if path.name in ("luanatives.h", "natives.lua"):
            continue
        lua_code = path.suffix == ".lua"
        text = path.read_text(encoding="utf-8", errors="replace")
        text = re.sub(r"--(?!\[\[)[^\n]*" if lua_code else r"(?<!:)//[^\n]*", "", text)
        for m in re.finditer(r'"([A-Z_]+)::(\w+)"' if lua_code else r"\b([A-Z_]{3,})::(\w+)", text):
            name = f"{m[1]}::{m[2]}"
            if m[1] not in spaces:
                continue
            where = f"{path.relative_to(ROOT).as_posix()}:{text.count(chr(10), 0, m.start()) + 1}: {name}"
            if folder == "tests" and lua_code and name not in functions:
                name = re.sub(r"\d+$", "", name)     # tests/police_test.lua keeps answers under a name with a number behind it
            if name not in functions and (path.relative_to(ROOT).as_posix(), name) in WRONG_ON_PURPOSE:
                on_purpose[path.relative_to(ROOT).as_posix(), name] += 1
                continue
            names.add(name)
            if name not in functions:
                check("used name", False, where + " is in no list")
                continue
            if lua_code:
                if not re.search(r"(?:\bvh\.native|\bnative|\bn)\($", text[:m.start()][-20:]):
                    continue
                n = arguments(text, m.start(), True)
                n = None if n is None else n - 1
            else:
                if text[m.end():m.end() + 1] != "(":
                    continue
                n = arguments(text, m.end() + 1, False)
            calls += n is not None
            check("used name", n in (None, len(functions[name][2])), f"{where} gets {n} arguments, the list says {len(functions[name][2])}")
for place, (times, why) in WRONG_ON_PURPOSE.items():
    check("wrong on purpose", on_purpose[place] == times and place[1] not in functions, f"{place[0]}: {place[1]} stands there {on_purpose[place]} times, not {times} ({why})")
check("used names", len(names) > 200 and calls > 1000, f"only {len(names)} names in {calls} calls found: the search is broken")

# ---- the tools around the lists ------------------------------------------------------------------------------------------------------
if (ROOT / "tools" / "export_public_repo.py").exists():     # a public copy does not have it
    export = load("export_public_repo")
    public = [f for entry in export.INCLUDE for f in export.files_for(entry)]
    needed = [f"data/{f}" for f in (nl.DATABASE, nl.OLD_NAMES, nl.CORRECTIONS)] + ["tools/native_lists.py", "tools/shared.py", "tests/native_lists_test.py", *nl.LISTS]
    for f in needed:
        check("published", public.count(f) == 1, f"tools/export_public_repo.py takes {f} {public.count(f)} times")
for f in (nl.DATABASE, nl.OLD_NAMES, nl.CORRECTIONS):
    for tool in set(re.findall(r"tools/\w+\.py", (ROOT / "data" / f).read_text(encoding="utf-8"))):
        check("tools named in the data", (ROOT / tool).exists(), f"data/{f} names {tool}, which does not exist")

# ---- the natives the menu calls ---------------------------------------------------------------------------------------------------------
# menu/used_natives.inc is what the menu checks at its start: a native that is not in it is not missed when a game update takes it away.
un = load("used_natives")


def used_check():
    says, before = io.StringIO(), sys.argv
    sys.argv = ["used_natives.py", "--check"]
    try:
        with contextlib.redirect_stdout(says):
            return un.main(), says.getvalue()
    finally:
        sys.argv = before


code, says = used_check()
check("menu/used_natives.inc", code == 0 and "PASS" in says, says + "(python -I tools/used_natives.py writes it anew)")

with tempfile.TemporaryDirectory(prefix="used_natives_") as work:
    un.ROOT = pathlib.Path(work)
    for f, text in {"sdk/vinco/natives.h": cpp, "hook/native_table.inc": table, "menu/a.inc": "ENTITY::GET_ENTITY_COORDS(e, true);", "menu/used_natives.inc": "ENTITY::GET_ENTITY_HEALTH(e);",
                    "menu/forward/K1.inc": "ENTITY::GET_ENTITY_MODEL(e); // ENTITY::GET_ENTITY_HEALTH(e)", "menu/lua/deep/b.cpp": "vh::invoke<float>(0x%016Xull, e);" % functions["ENTITY::GET_ENTITY_SPEED"][0],
                    "menu/b.inc": "constexpr uint64_t kTurned = 0x%016Xull, kNoNative = 0xC0DEC0DEA5A5A5A5ull;" % functions["ENTITY::GET_ENTITY_HEADING"][0],
                    "menu/forward/K1.before-x.inc": "ENTITY::GET_ENTITY_HEALTH(e);", "menu/old.before-x/c.h": "ENTITY::GET_ENTITY_HEALTH(e);"}.items():
        (un.ROOT / f).parent.mkdir(parents=True, exist_ok=True)
        (un.ROOT / f).write_text(text, encoding="utf-8", newline="\n")
    got = sorted(un.collect()[0].values())
    check("natives of the menu's subfolders", got == ["ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_MODEL", "raw::GET_ENTITY_HEADING", "raw::GET_ENTITY_SPEED"], got)
    un.OUT = un.ROOT / "menu" / "used_natives.inc"
    full = un.render(un.collect()[0])
    for what, text, good in (("whole", full, True), ("one is missing", "".join(l for l in full.splitlines(True) if "GET_ENTITY_MODEL" not in l), False),
                             ("one too many", full + '{0x1ull, "ENTITY::OLD"},\n', False)):
        un.OUT.write_text(text, encoding="utf-8", newline="\n")
        check("a list that fell behind is noticed: " + what, (used_check()[0] == 0) == good)

# ---- refusals and writing, in a folder of its own -----------------------------------------------------------------------------------
with tempfile.TemporaryDirectory(prefix="native_lists_") as work:
    work = pathlib.Path(work)
    head = "name\tid\tplace\ttype\tseen\n"

    def refuses(what, says, change=None, corrections=None, old=None, text=None):
        """The small database below with one fault in it has to be refused, with words that say why."""
        base = {"build": {"exe": "a.exe", "version": "1", "pe_timestamp": 1}, "natives": {
            "GET_X": {"id": "0x0000000000000001", "namespace": "A", "params": ["entity", "int"], "args": 3, "ret": "float", "confidence": "guide"},
            "SET_X": {"id": "0x0000000000000002", "namespace": "B", "params": ["vector3"], "args": 2, "ret": None, "confidence": "unnamed"}}}
        names = {"aliases": {"_0x1": {"id": "0x0000000000000001", "namespace": "A", "now": "GET_X"}}}
        if change:
            change(base["natives"])
        if old:
            names["aliases"].update(old)
        (work / nl.DATABASE).write_text(text or json.dumps(base), encoding="utf-8")
        (work / nl.OLD_NAMES).write_text(json.dumps(names), encoding="utf-8")
        (work / nl.CORRECTIONS).write_text(head + (corrections or ""), encoding="utf-8")
        try:
            got = nl.read_natives(work)
        except nl.Fault as e:
            check(what, says is not None and says in str(e), f"refused with: {e}")
            return None
        check(what, says is None, "was not refused")
        return got

    good = refuses("a good database", None, corrections="GET_X\t0x0000000000000001\t0\tvector3\ttest\nGET_X\t0x0000000000000001\tret\tentity\ttest\n")
    if good:
        check("made up lists", [n.params for n in good.today + good.old] == [["vector3", "int"], ["vector3"], ["vector3", "int"]] and good.old[0].ret == "entity"
              and '"vi", "e", "guide"' in nl.hook_table(good) and '"A::_0x1", 0x0000000000000001ull, "EVi"' in nl.lua_list(good), "")
    good = refuses("a name of ours", None, old={"_0x2": {"id": "0x2", "namespace": "B", "now": "SET_X"}},
                   corrections="SET_X\t0x2\tname\tVINCO_SET_Y\tnot confirmed: test\nSET_X\t0x2\t0\tentity\ttest\nGET_X\t0x1\tname\tVINCO_GET_Y\tin the game: test\n")
    if good:
        check("a name of ours", [(n.full, n.confidence, n.now) for n in good.today] == [("A::VINCO_GET_Y", "ours-seen", ""), ("B::VINCO_SET_Y", "ours-unconfirmed", "")]
              and {n.full: n.now for n in good.old} == {"A::GET_X": "A::VINCO_GET_Y", "A::_0x1": "A::VINCO_GET_Y", "B::SET_X": "B::VINCO_SET_Y", "B::_0x2": "B::VINCO_SET_Y"}
              and all(n.params == ["entity"] for n in good.today + good.old if n.id == 2)
              and all(f'"{n}", 0x0000000000000002ull, "vE"' in nl.lua_list(good) for n in ("B::VINCO_SET_Y", "B::SET_X", "B::_0x2")), "")
    refuses("raw cells", None, lambda n: n["GET_X"].update(ret="cells3"))
    refuses("cells do not add up", "GET_X: the parameters take 3 cells", lambda n: n["GET_X"].update(args=2))
    refuses("unknown parameter", "unknown type 'string'", lambda n: n["GET_X"].update(params=["string"], args=1))
    refuses("unknown result", "unknown type 'cells0'", lambda n: n["GET_X"].update(ret="cells0"))
    refuses("bad id", "this is no id", lambda n: n["GET_X"].update(id="1"))
    refuses("one id twice", "have the same id", lambda n: n["SET_X"].update(id="0x1"))
    refuses("bad name", "no name for C++", lambda n: n.update({"X(": n["GET_X"]}))
    refuses("missing field", "another form", lambda n: n["GET_X"].pop("args"))
    refuses("one name twice", "twice in one object: GET_X", text='{"natives": {"GET_X": {}, "GET_X": {}}}')
    refuses("broken file", "cannot be read", text="{")
    refuses("old name with another id", "old name _0x3: SET_X has another id", old={"_0x3": {"id": "0x1", "namespace": "B", "now": "SET_X"}})
    refuses("old name of nothing", "no native NOT_X", old={"_0x3": {"id": "0x3", "namespace": "B", "now": "NOT_X"}})
    refuses("old name that is a name of today", "two natives with one name: B::SET_X", old={"SET_X": {"id": "0x2", "namespace": "B", "now": "SET_X"}})
    for what, says, row in (("correction of an unknown native", "no native NOT_X", "NOT_X\t0x1\tret\tint\ttest"),
                            ("correction with a wrong id", "has the id 0x0000000000000001", "GET_X\t0x2\tret\tint\ttest"),
                            ("correction with other cells", "another number of cells", "GET_X\t0x1\t0\tint\ttest"),
                            ("correction with an unknown type", "unknown type 'word'", "GET_X\t0x1\tret\tword\ttest"),
                            ("correction of a missing parameter", "no parameter 2", "GET_X\t0x1\t2\tint\ttest"),
                            ("correction of a negative parameter", "no parameter -1", "GET_X\t0x1\t-1\tint\ttest"),
                            ("uint64 as a parameter", "only for results", "GET_X\t0x1\t1\tuint64\ttest"),
                            ("correction twice", "corrected twice", "GET_X\t0x1\t1\tuint\ttest\nGET_X\t0x1\t1\tint\ttest"),
                            ("correction twice, the number written in two ways", "no parameter 01", "GET_X\t0x1\t1\tuint\ttest\nGET_X\t0x1\t01\tint\ttest"),
                            ("correction of 00", "no parameter 00", "GET_X\t0x1\t00\tvector3\ttest"),
                            ("a name that could be the game's", "written as VINCO_SET_SOMETHING", "GET_X\t0x1\tname\tGET_Y\tin the game: test"),
                            ("a name in small letters", "written as VINCO_SET_SOMETHING", "GET_X\t0x1\tname\tVINCO_get\tin the game: test"),
                            ("a name nobody says how sure it is of", "has to begin with", "GET_X\t0x1\tname\tVINCO_GET_Y\ttest"),
                            ("named twice", "named twice", "GET_X\t0x1\tname\tVINCO_GET_Y\tin the game: test\nGET_X\t0x1\tname\tVINCO_GET_Z\tin the game: test"),
                            ("two natives with one name of ours", "two natives with one name", "GET_X\t0x1\tname\tVINCO_Y\tin the game: test\nSET_X\t0x2\tname\tVINCO_Y\tin the game: test"),
                            ("correction without a reason", "five filled columns", "GET_X\t0x1\t1\tuint\t")):
        refuses(what, says, corrections=row + "\n")
    (work / nl.CORRECTIONS).write_text("name\tid\n", encoding="utf-8")
    try:
        nl.read_natives(work)
        check("columns", False, "a table with other columns was not refused")
    except nl.Fault as e:
        check("columns", "columns" in str(e), e)

    # Writing: into another folder, only what is not current, never half a file.
    out = work / "out"
    check("check without files", run("--check", "--out", out)[0] == 1 and not out.exists(), "")
    check("write", run("--out", out)[0] == 0 and all((out / n).read_bytes() == (ROOT / n).read_bytes().replace(b"\r\n", b"\n") for n in nl.LISTS), "")
    check("check of the copy", run("--check", "--out", out)[0] == 0, "")
    victim = out / "menu" / "luanatives.h"
    victim.write_bytes(victim.read_bytes().replace(b"\n", b"\r\n"))
    check("other line ends", run("--check", "--out", out)[0] == 0, "")
    victim.write_bytes(b"old")
    code, says = run("--check", "--out", out)
    check("changed file", code == 1 and "menu/luanatives.h is not current" in says and says.count("not current") == 1 and victim.read_bytes() == b"old", says)
    (work / nl.CORRECTIONS).write_text(head + "NOT_X\t0x1\tret\tint\ttest\n", encoding="utf-8")
    real, nl.read_natives.__defaults__ = nl.read_natives.__defaults__, (work,)
    code, says = run("--out", out)
    check("refusal writes nothing", code == 1 and "NOT_X" in says and victim.read_bytes() == b"old", says)
    nl.read_natives.__defaults__ = real
    replace, nl.shared.os.replace = nl.shared.os.replace, None
    try:
        run("--out", out)
        check("stop in between", False, "went on")
    except TypeError:
        check("stop in between", victim.read_bytes() == b"old" and not list(out.rglob("*.tmp")), "the old file is not whole")
    nl.shared.os.replace = replace
    code, says = run("--out", out)
    check("only what is needed", code == 0 and says.count("written") == 1 and says.count("is current") == 2 and not list(out.rglob("*.tmp")), says)
    shutil.rmtree(out)

for f in failed[:40]:
    print("native_lists_test: FAIL " + str(f))
print(f"native_lists_test: {'FAIL' if failed else 'PASS'} - {len(functions)} functions, {len(names)} names used in the source, {calls} calls counted")
sys.exit(1 if failed else 0)
