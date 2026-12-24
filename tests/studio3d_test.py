#!/usr/bin/env python3
"""The 3D models in the studios, as far as only the source can show it: that the module goes with the menu, that each studio gives the true
reason when there is no 3D, and that a letter typed into a search field does not move the model as well. How the 3D side itself behaves is
in tests/studiomenutest.cpp, whether its sentences fit in tests/studiotexttest.cpp. And the pages for players name the numbers of its index."""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
bad = []


def ok(what, cond):
    if not cond:
        bad.append(what)


def read(name):  # without the notes
    return re.sub(r"(?m)^\s*//.*$|  //.*$", "", (ROOT / "menu" / name).read_text(encoding="utf-8"))


side, inspect, cars, guns = read("studio3d.inc"), read("inspect_studio.inc"), read("vehicle_studio.inc"), read("weapon_studio.inc")
studios = {"inspector": inspect, "vehicle workshop": cars, "weapon workshop": guns}

ok("nothing stays with the menu closed", 'if (!::g_open) return release("menu closed");' in side)
ok("released when no picture is drawn", "GetTickCount64() - g_lastDraw > 1500" in side)
ok("the end of the menu waits by the clock, not in rounds", "GetTickCount64() - from < kMostWait" in side[side.index("void stop()"):])

for name, code in studios.items():
    ok(f"{name}: why there is no 3D comes from vs3d::noModule()", "vs3d::noModule()" in code and "3D needs VincoStudio.dll" not in code)
    ok(f"{name}: a refused request has a sentence of its own", "vs3d::kRefused" in code)
ok("inspector: the row 3D model knows the brake", 'vs3d::tooSlow() ? "off: too slow on this PC"' in inspect)
ok("vehicle workshop: the log gives the reason of this model", "vs3d::whyNot(id3d(model))" in cars and "not in the index of the module" not in cars)
ok("inspector: the sentence over the picture is not cut", "fit(vs3d::kUnreadable" not in inspect and "wrapWords(say(no)" in inspect)

# Keys that are read raw are typed, too, while a search field is open; and the arrows choose where they are second keys of the menu.
calls = re.findall(r".*vs3d::orbitKeys\(.*", inspect)
ok("inspector: no turning and no zoom while you type", len(calls) == 1 and calls[0].lstrip().startswith("if (!g_searchOn) "))
ok("inspector: the arrows turn only where they do not choose", calls and "keyOf(VK_LEFT) == actNone && keyOf(VK_RIGHT) == actNone" in calls[0])
for key in re.findall(r".*keyDownRaw\('[A-Z]'\).*", inspect):
    ok("inspector: " + key.strip(), "!g_searchOn" in key)
raw = cars[cars.index("vs3d::orbitInput(g_orbit, kStage, wheel);"):]
ok("vehicle workshop: the letters are free only while nobody searches", raw.index("if (!g_findActive) {") < raw.index("keyDownRaw("))

# The numbers a player reads are those of the module's index.
index = (ROOT / "studio" / "data" / "model_index.inc").read_text(encoding="utf-8")[:2000]
vehicles, items = re.search(r"(\d+) vehicles, (\d+) items", index).groups()
pages = {name: (ROOT / name).read_text(encoding="utf-8") for name in ("CHANGELOG.md", "docs/releases/1.0.0.md", "docs/releases/1.0.0.de.md", "docs/releases/1.0.0.es.md")}
for name, text in pages.items():
    ok(f"{name}: {vehicles} vehicles and {items} weapons", re.search(rf"\b{vehicles} [^\d\n]*\b{items} ", text))

print("studio3d_test:", "FAIL" if bad else "PASS")
for b in bad:
    print("  FAIL", b)
sys.exit(bool(bad))
