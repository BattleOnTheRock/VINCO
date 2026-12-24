# The picture group "studiopics" of the release test (menu/release_studio_pics.inc), as far as it can be checked without the game:
# the word that starts it, that everything it changes is given back however it ends, that no picture is asked for twice, and that
# only the gun the test gave is fitted and taken away.
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
bad = []


def ok(what, cond):
    if not cond:
        bad.append(what)


def text(name):
    return (ROOT / "menu" / name).read_text(encoding="utf-8")


def body(src, head):
    return re.search(re.escape(head) + r" \{.*?\n\}", src, re.S).group(0)


pics, show, auto = text("release_studio_pics.inc"), text("release_showcase.inc"), text("release_auto.inc")
ok("the word studiopics", 'has("studiopics")' in auto and 'g_alsoStudios = has("studiopics")' in auto and 'g_noTopics = !has("showcase") && !has("topics")' in auto)
ok("showcase takes the studios too", re.search(r"if \(all \|\| g_alsoStudios\) addStudioPics\(\);", show))
ok("the old studio scenes are gone", "showStudios" not in show)
ok("showcaseEnd gives the studios back", "studioPicsEnd();" in body(show, "void showcaseEnd()"))

begin, end = body(pics, "void addStudioPics()"), body(pics, "void studioPicsEnd()")
for call in ("carLights(false)", "showBody()", "setHeightOwn()", "backToOwn()", "cstudio::g_undo.on", "g_builds = g_pics.builds", "gunBack()", "closeStudios()", "istudio::g_live = false",
             "g_allowLibrarySpawn = g_pics.spawn", "vhpanels::g_show = g_pics.notes", "g_widgetsHidden = g_pics.hidden", "g_shotWide = g_pics.wide", "putBack(row)", "g_riskKnown = g_pics.risk"):
    ok("studioPicsEnd: " + call, call in end)
kept = set(re.findall(r"g_pics\.(\w+) = (?!g_pics|clockNow|true|false)", begin))
for name in kept:
    ok("given back: " + name, "g_pics." + name in end)
pressed = set(re.findall(r'press\("View" VH_IN "([^"]+)"', begin))
ok("the rows of the page View go back", pressed == set(re.findall(r'"View" VH_IN "([^"]+)"', re.search(r"kPicRows\[\] = \{(.*?)\};", pics).group(1))))

fit = body(pics, "void gunFit(const char* say, wpstudio::Tab tab, std::vector<const char*> wishes)")
ok("only the gun the test gave is fitted", fit.index("g_pics.gun != wpstudio::g_weapon") < fit.index("wpstudio::fitTile("))
ok("only that gun is taken away", "bagTake(gun, 1)" in body(pics, "void gunBack()") and pics.count("bagTake(") == 2 and "if (!g_pics.gun) return;" in pics)
ok("a gun you own is never given", "count = wardrobeCount(g.key);" in pics and "has = playerHasWeapon(me(), g.key);" in pics and pics.count("giveWeaponTo(") == 1 and "given = !has && count <= 0 && giveWeaponTo(me(), g.key);" in pics)
ok("the saved builds are not written", not re.search(r"\bsaveBuilds?\(", pics))
for word in ("SET_AMMO", "ADD_AMMO", "REPORT_CRIME", "TASK_FLEE", "SIREN_STATE"):
    ok("not used: " + word, word not in pics)
ok("no new scene after six and a half minutes", int(re.search(r"kStudioMost = (\d+)", pics).group(1)) <= 390000)

test = text("release_test.inc")
ok("a deleted car is looked for afterwards", "carGoes(what);" in body(test, "void clearAway(Entity& e)") and "carsBackTick();" in test and "clockNow() - g_goneCars.back().when < 22000" in test)
ok("what you sat in yourself is never taken away", "carOfOurs(mine)" in test and "modOwns(e)" in body(test, "void carsBackTick()") and "IS_VEHICLE_SEAT_FREE" in body(test, "void carsBackTick()"))
# The workshop's lists stand in the order of the game's places, so "the second one" is another list tomorrow: until 2026-12-24 the step for the rims
# tried wheel sizes. The words of a list are no way to it either: they change.
workshop = test[test.index('"vehicle workshop: fitting a part"'):test.index('shot("vehicle-does-not-fit");')]
ok("the workshop steps open a list by its place", "vstudio::setList(" not in workshop and "vstudio::setGroup(" not in workshop and "Ride height" not in workshop)
ok("... the rims, in both steps", workshop.count('vstudio::openPlace(vinco::goods::joaat("wheels"))') == 2 and 'rims = vstudio::openPlace(vinco::goods::joaat("rims")) ||' in workshop
   and '{joaat("rims"), "Rims", Group::wheels}' in text("game/carparts.cpp") and '{joaat("wheels"), "Complete wheels", Group::wheels}' in text("game/carparts.cpp"))
ok("... and nothing is tried when there is no such list", "rims && i < vstudio::g_names.size()" in workshop and "rims ? vstudio::g_names.size() : 0" in workshop)
ok("the ride height is looked for in its own lists", re.search(r'\{"suspension_front", "suspension_rear"\}\) \{\s*if \(!vstudio::openPlace\(vinco::goods::joaat\(place\)\)\) continue;', workshop))
opened = body(text("vehicle_studio.inc"), "bool openPlace(uint32_t place)")
ok("a list is found by the number of its place", opened.count(".place == place") == 2 and "tileOf(place)" in opened and "label" not in opened)
ok("... and its parts are read at once", "setList(static_cast<int>(i)), buildNames(), true" in opened)
names = re.findall(r'picShot\("([a-z0-9-]+)"', pics) + re.findall(r'\{istudio::\w+, "([a-z0-9-]+)"', pics)
ok("picture names are unique", len(names) == len(set(names)))
for studio, least in (("weapon-", 5), ("character-", 4), ("wardrobe-", 5), ("inspector-", 7), ("vehicle-", 7)):
    ok(f"pictures of {studio}", sum(n.startswith(studio) for n in names) >= least)
gallery = (ROOT / "tools" / "make_gallery.py").read_text(encoding="utf-8")
for name in re.findall(r'": "([a-z-]+)"', re.search(r"now = \{(.*?)\}", gallery, re.S).group(1)):
    ok("the gallery's picture " + name, name in names)

print(f"release_studio_pics_test: {len(names)} pictures, {len(bad)} faults")
for b in bad:
    print("  FAIL", b)
sys.exit(bool(bad))
