#!/usr/bin/env python3
"""The Release test is in the test version only, and the normal version has its small page "Mod tests" (tests-in-game/README.md). Reads the source.

  python -I tests/test_version_test.py [source root]

What is compared: the build option is off by itself, the mark of the test version stands only where that version is built, everything the rest
of the menu calls exists in both versions, and the page of the normal version takes no picture, sends no key and runs no file it does not know.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1]
MENU = ROOT / "menu"
checks, faults = 0, 0


def read(name):
    return (ROOT / name).read_text(encoding="utf-8")


def bare(text):
    """Without comments and without what stands in quotes."""
    return re.sub(r'"(?:\\.|[^"\\\n])*"|//[^\n]*|/\*.*?\*/', lambda m: '""' if m[0][0] == '"' else "", text, flags=re.S)


def check(name, ok, detail=""):
    global checks, faults
    checks += 1
    if not ok:
        faults += 1
        print(f"FAIL {name} {str(detail)[:600]}")


def under_the_switch(text, at):
    """Is this place compiled only into the test version?"""
    way = []
    for line in text[:at].split("\n"):
        line = line.strip()
        if re.match(r"#\s*if", line):
            way.append("test" if re.match(r"#\s*if\s+VINCO_RELEASE_TEST\b", line) else "normal" if re.match(r"#\s*if\s+!\s*VINCO_RELEASE_TEST\b", line) else "")
        elif re.match(r"#\s*else", line) and way:
            way[-1] = {"test": "normal", "normal": "test"}.get(way[-1], "")
        elif re.match(r"#\s*endif", line) and way:
            way.pop()
    return "test" in way


build = read("CMakeLists.txt")
check("the option is off by itself", re.search(r'option\(VINCO_TEST_VERSION "[^"]+" OFF\)', build))
check("without it, the menu is built without the Release test", "VINCO_RELEASE_TEST=0" in build and "VINCO_RELEASE_TEST=1" in build)
check("the header leaves it out by itself, too", "#ifndef VINCO_RELEASE_TEST\n#define VINCO_RELEASE_TEST 0\n#endif" in read("menu/release_test.h"))

menu = read("menu/menu.cpp")
marks = [m.start() for m in re.finditer("VINCO-TEST-VERSION", menu)]
check("the mark of the test version stands in menu.cpp once, only for that version", len(marks) == 1 and under_the_switch(menu, marks[0]), marks)
others = [f.name for f in sorted(MENU.rglob("*")) if f.suffix in (".inc", ".h", ".cpp") and f.name != "menu.cpp" and "VINCO-TEST-VERSION" in f.read_text(encoding="utf-8")]
check("... and in no other file of the menu", not others, others)

whole = read("menu/release_test.inc")
check("release_test.inc: one switch round all of it", len(re.findall(r"^#if VINCO_RELEASE_TEST\b", whole, re.M)) == 1 and whole.count("\n#else") == 1, "")
test, normal = whole.split("\n#else", 1)
check("the normal version includes its small page there", '#include "lua_tests.inc"' in normal and "lua_tests.inc" not in test)
small = read("menu/lua_tests.inc")
said = re.search(r"^namespace vhrt \{ (.*?) \}", menu, re.M)
names = re.findall(r"(\w+)\(\)", said[1]) if said else []
check("menu.cpp says what it calls", len(names) >= 5, said)
for name in names:
    made = re.compile(rf"^(?:void|bool) {name}\(\) \{{", re.M)
    check(f"vhrt::{name}: in both versions", made.search(test) and made.search(small), name)
for name in ("luaRests", "releaseTestRuns"):
    made = re.compile(rf"^(?:namespace vhgs \{{ )?bool {name}\(\) \{{", re.M)
    check(f"{name}: in both versions", made.search(test) and made.search(normal), name)

# A name of the test version that anything outside it calls would be missing in the normal one.
outside = {}
for f in sorted(MENU.rglob("*")):
    if f.suffix not in (".inc", ".h", ".cpp") or f.name.startswith("release_") or f.name.endswith("_probe.inc") or f.name in ("lua_tests.inc", "mod_stores.inc"):
        continue
    text = f.read_text(encoding="utf-8")
    for m in re.finditer(r"\bvhrt::(\w+)", text):
        line = text[text.rfind("\n", 0, m.start()) + 1:m.start()]
        if "//" not in line and not under_the_switch(text, m.start()) and m[1] not in names:
            outside.setdefault(f.name, set()).add(m[1])
check("nothing outside asks for more of it", not outside, outside)

code = bare(small + read("menu/mod_stores.inc"))
for word in ("SendInput", "keybd_event", "mouse_event", "BitBlt", "PrintWindow", "ID3D11", "IDXGI", "IWIC", "WinHttp", "InternetOpen", "URLDownload", "socket", "LoadLibrary", "CreateProcess", "ShellExecute", "system("):
    check(f"the page of the normal version has no {word}", word not in code)
check("... includes only its two helpers", re.findall(r'^#include "([^"]+)"', small, re.M) == ["mod_stores.inc", "release_close.h"], "")
check("... begins with its switch off", re.search(r"^bool g_testsOn = false;", small, re.M))
check("... reads a test only through the look at its checksum", "readOwnTest(" in code and "readFile(" not in code, "")
check("... leaves the Game probe to the test version", 'm->folder == "probe") continue' in small)
rounds = [f.relative_to(ROOT).as_posix() for f in (ROOT / "mods-builtin").rglob("rounds.txt")]
check("the lists of questions lie in the Game probe only, which the normal package leaves out", all("/scripts/probe/" in f for f in rounds), rounds)
# No player meets the Game probe: not in the package (tools/make_release.py stops there), not on a page, not in a style or a profile.
seen = [f for f in ("README.md", "docs/MODS.md", "docs/BETTER-LIFE.md", "docs/FEATURES.md", "docs/lua-api.md", "menu/mod_profiles.h", "menu/launch_ui.h", "mods-builtin/scripts/better-life/main.lua", "mods-builtin/scripts/better-life/guide.txt")
        if re.search(r"[Gg]ame probe|\| probe |, probe\b|\bid = \"probe\"", (ROOT / f).read_text(encoding="utf-8"))]
check("no page, list or style for players names the Game probe", not seen, seen)

print(f"test_version_test: {'FAIL' if faults else 'PASS'} ({checks} checks, {faults} faults)")
sys.exit(1 if faults else 0)
