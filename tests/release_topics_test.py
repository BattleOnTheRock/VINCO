# The picture group "topics" of the release test (menu/release_topics.inc), as far as it can be checked without the game:
# the word that starts it, that everything it changes is given back, that every scene ends, and that the Lua scenes run through
# with the real mods in the stand-in game (modtest) and ask for each picture they promise.
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
bad = []


def ok(what, cond):
    if not cond:
        bad.append(what)


def text(name):
    return (ROOT / "menu" / name).read_text(encoding="utf-8")


topics, show, auto = text("release_topics.inc"), text("release_showcase.inc"), text("release_auto.inc")
ok("the word topics", 'has("showcase") || has("topics")' in auto and 'g_onlyTopics = !has("showcase")' in auto)
ok("showcase takes the topics too", re.search(r"void addShowcase\(\).*?addTopics\(\);", show, re.S))
ok("showcaseEnd gives the topics back first", re.search(r"void showcaseEnd\(\) \{[^\n]*\n    topicsEnd\(\);", show))

end = re.search(r"void topicsEnd\(\) \{.*?\n\}", topics, re.S).group(0)
for call in ("mapEnd()", "topicClear()", "phoneEnd()", "probeEnd()", "modsEnd()", "wearRowsBack()", "letGo()", "ownLook()", "setRainLook(", "vhlang::current() =", "vhmap::g_on =", "g_cleanMode =",
             "g_widgetsHidden =", "vhpanels::g_show ="):
    ok("topicsEnd: " + call, call in end)
clear = re.search(r"void topicClear\(\) \{.*?\n\}", topics, re.S).group(0)
for call in ("topicModOff()", "topicCamOff()", "playerShown(true)", "clearAway(e)", "vhpanels::close("):
    ok("topicClear: " + call, call in clear)
ok("every scene ends", topics.count("    sceneBegin(") == len(re.findall(r"^\s+sceneEnd\(\);", topics, re.M)) - 1)  # the map ends in two ways
ok("the shield is up in every step of the prison", "if (shieldTick(t)) return take(t);" in topics)
most = int(re.search(r"kTopicsMost = (\d+)", topics).group(1))
ok("no new scene after eleven minutes", most <= 660000)
for word in ("SET_AMMO_IN_CLIP", "REPORT_CRIME", "TASK_FLEE", "SET_EMERGENCY_VEHICLE_SIREN_STATE"):
    ok("not used: " + word, word not in topics)

ok("nobody is photographed in the air", topics.count("inTheAir()") >= 3)
ok("the scenes stand in the open", re.search(r"void addTopics\(\) \{.*?openPlace\(\);", topics, re.S))
names = re.findall(r'scenePicture\("([a-z-]+)"', topics)
ok("picture names are unique", len(names) == len(set(names)))
for topic in ("police-", "life-", "driving-", "prison-", "companions-", "clothing-", "phone", "chaos", "map-"):
    ok("pictures of " + topic, '"' + topic in topics)

# ---- the Lua scenes with the real mods
lua = dict(re.findall(r'const char (k\w+Lua)\[\] = R"lua\((.*?)\)lua";', topics, re.S))
chaos = "local AWAY = 60\n" + lua["kChaosLua"] + "show(1, 'tornado', {'whole', 'foot'})\nshow(2, 'black-hole', {'far', 'near'})\n"
SCENES = [
    ("pet", None, lua["kDogLua"], ["front", "low"]),
    ("partner", None, lua["kPartnerLua"], ["front", "side"]),
    ("crew", None, lua["kCrewLua"], ["front", "wide"]),
    ("chaos", None, chaos, ["tornado-whole", "tornado-foot", "black-hole-far", "black-hole-near"]),
    ("better-life", "police-supremacy", None, ["officer-comes", "at-the-window", "at-the-window-wide"]),
    ("better-life", "friends", lua["kFriendLua"], ["side", "front"]),
    ("better-life", "map-markers", None, ["right", "left"]),
    ("better-life", "needs", lua["kDrunkLua"], ["front", "game-view"]),
    ("better-life", "phone", lua["kPhoneLua"], ["home", "web", "city", "rides"]),
    ("better-life", "route-arrows", lua["kArrowsLua"], ["one", "two", "three"]),
]
SAY = 'local shot = T.shot T.shot = function(a) T.log("picture", "topics-" .. a) shot(a) end\n'
# What the empty stand-in world lacks: an officer beside your car, and places around you.
OFFICER = """
T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return p == me() and me() or nil end)
local cop = vh.spawn_ped(1, {x = 0, y = 0, z = 0}, 0)
T.fakeVh("nearby_people", function() return {cop} end)
T.fakeVh("model_name", function() return "s_m_x_ca_policeambient_00", "ped" end)
"""
PLACES = 'T.need("readTown")() T.need("cells")[0] = nil local t = T.need("town") t[#t + 1] = {kind = "hotel", x = 180, y = 300, ground = 10, name = "Test Hotel"}\n'
extra = {"police-supremacy": (lua["kStopLua"], OFFICER), "map-markers": (lua["kMarkerLua"], PLACES)}

exe = next((p for p in (ROOT / "build" / "Release" / "modtest.exe", ROOT / "build" / "modtest.exe") if p.exists()), None)
ran = 0
if exe:
    with tempfile.TemporaryDirectory(prefix="vinco-topics-") as folder:
        src, work = pathlib.Path(folder) / "src", pathlib.Path(folder) / "work"
        shutil.copytree(ROOT / "mods-builtin" / "scripts", src)
        for mod, part, code, angles in SCENES:
            name = part or mod
            if code is None:
                code, stage = extra[part]
                code = re.sub(r"(T\.case\([^\n]*\n)", lambda m: m.group(1) + stage, code, count=1)
            place = src / mod / "parts" / part if part else src / mod
            (place / "test.lua").write_text(lua["kStageLua"] + SAY + code, encoding="utf-8")
            run = subprocess.run([str(exe), str(src), str(work), name, "-v"], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=300)
            ran += 1
            took = [a for a in angles if re.search(r"picture\s+.*-" + re.escape(a) + r"\s*$", run.stdout, re.M)]
            if run.returncode or took != angles or re.search(r"^skip ", run.stdout, re.M):
                said = [l for l in run.stdout.splitlines() if l.startswith(("FAIL", "skip", "modtest"))]
                bad.append(f"Lua scene {name}: pictures {took} of {angles}; " + " | ".join(said[:4]))
else:
    print("release_topics_test: modtest.exe is not built, the Lua scenes were not run")

# The last line says what was run: until 2026-12-26 it named the pictures of the Lua scenes also when none of them had run.
scenes = f"{ran} Lua scenes with {sum(len(s[3]) for s in SCENES)} pictures" if ran else "the Lua scenes NOT RUN (modtest.exe is not built)"
print("release_topics_test: " + ("FAIL\n  " + "\n  ".join(bad) if bad else f"PASS - {len(names)} own pictures, {scenes}"))
sys.exit(1 if bad else 0)
