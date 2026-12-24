"""What the first run in the game (2026-12-24) showed about the release test, as far as the source can say it: the page is open while it
is photographed, the studio is looked at from the driver's seat, a star comes before it is measured with, the words of
VINCO_ReleaseTest.txt are named wherever they are listed, and the car's own list is asked for by the number in the car.
The rules themselves: tests/releaserulestest.cpp."""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
bad = []


def ok(what, cond):
    if not cond:
        bad.append(what)


def text(name):
    return (ROOT / name).read_text(encoding="utf-8")


def body(source, head):
    """The function that begins with this line, up to the brace in the first column."""
    at = source.find(head)
    return source[at:source.index("\n}", at)] if at >= 0 else ""


new, people, test, auto = (text(f"menu/release_{n}.inc") for n in ("new", "people", "test", "auto"))
mirror, docs = text("menu/release_mirror.inc"), text("docs/mod-tests.md")

# the mod library: open while each of its two pictures is taken, closed afterwards
world = body(new, "void addOpenWorld() {")
library = re.search(r'look\("Menu" VH_IN "Mod library"[^\n]*', world)
ok("the mod library is opened for its pictures", library and "setMenuOpen(true)" in library[0] and "selectMenuPage(MODS_LIBRARY_P)" in library[0])
ok("and the menu is closed again", library and world.find("setMenuOpen(false)", library.end()) - library.end() < 120)

# the vehicle studio: in the car, once the parts are sorted, before the car goes
studio = body(new, "void addStudioInCar() {")
ok("the studio is opened by its row, in the car", 'press("Workshop" VH_IN "Vehicle studio", 1)' in studio and "needCar()" in studio)
ok("it waits until the parts are sorted", "g_wsSorted >= g_wsParts.size()" in studio and studio.index("sorted") < studio.index('shot("vehicle-studio-in-the-car"'))
ok("and is closed", "closeStudios()" in studio)
cars = body(new, "void addOpenVehicle() {")
ok("newest does it while the car is there", -1 < cars.find("takeCar(") < cars.find("addStudioInCar();") < cars.find("leaveCar("))

# the other person: the camera of the test, for every picture, and it is given back
other = body(people, "void addOtherPerson() {")
ok("other person: placed and framed in every step", other.count("pairStands();") >= 2 and "viewAhead(" not in other and other.count("pairSays()") >= 2)
ok("other person: the camera goes, also after a stop", "topicCamOff()" in other and "topicCamOff()" in body(people, "void peopleEnd() {"))

# a star the way "One star" gets it, and the dispatch off only once it is there
star = body(people, "void addSightWanted() {")
ask = re.search(r"if \(now == vhrules::Star::ask\) \{(.*?)\n            \}", star, re.S)
ok("a star is asked for with the dispatch on", ask and ask[1].find("putBack(kDispatch)") < ask[1].find("VI_RAISE_PLAYER_WANTED_LEVEL") and star.count("VI_RAISE_PLAYER_WANTED_LEVEL") == 1)
ok("the dispatch goes off only with a star", star.count("press(kDispatch, 1)") == 1 and "stars && watch.asked() == 1) press(kDispatch, 1)" in star)
ok("a stop in the middle puts the dispatch back", '"Police dispatch off"' in body(people, "void peopleEnd() {"))

# the curved mirror: the car comes and goes three times, and what cannot be told is for the eye
ok("the curved mirror has its own rule", "true, i == kCurved)" in mirror and "vhrules::reflected(looks)" in mirror)
ok("undecided is no failure", "!measured || restless || undecided ? LOOK" in mirror)

# the short runs
ok("the words go through the rule", "vhrules::newestOf(parts)" in auto and "g_doClothes = newest.clothes" in auto and "g_doCars = newest.cars" in auto)
ok("the short runs are begun, and only for the run they were asked for", "if (brief) addShort()" in test and "g_doClothes = g_doCars = false;" in test)
short = body(new, "void addShort() {")
for step in ("addLists()", "addStudioInCar()", "addOutfits()", "addWeatherClothes()", "addOfficer()", "addUniform()", "addPoliceOver()", "newestEnd(); rowsEnd();"):
    ok("the short runs have " + step, step in short)
# the uniform is measured with the card on and nothing in your hand, also in the short run, where no step before it does that
card = re.search(r"void sightOn\(\) \{(.*)\}", people)
ok("the card: menu closed, empty hands, its row on", card and all(s in card[1] for s in ("setMenuOpen(false)", "bareHands()", 'press("View" VH_IN "Police sight", 1)')))
uniform = body(new, "void addUniform() {")
ok("the uniform steps switch it on themselves, first", -1 < uniform.find(", sightOn);") < uniform.find("wearUniform("))
ok("no number of a card that does not look", "vhrules::cardSays(" in uniform and "g_ps.seeing)" in uniform and "%d see you" not in uniform)
ok("the row is put back", '"Police sight"' in body(new, "void addPoliceOver() {"))
whole = body(new, "void addNewest(bool loud) {")
for step in ("addBodyValues()", "addOutfits()", "addWeatherClothes()", "addOtherPerson()", "addOpenVehicle()", "addOpenWorld()", "addInteriorSets()", "addOfficer()", "addSight()", "addSightWanted()", "addOneStar()", "addUniform()", "addShot()",
             "addPoliceOver()", "addOpenLoud()", "addMirrors()"):
    ok("newest still runs " + step, step in whole)

# every word of the file is named in the head of release_auto.inc and in docs/mod-tests.md
words = set(re.findall(r'(?<!\w)has\("(\w+)"\)', auto)) | set(re.findall(r'\bhas\("(\w+)"\)', text("menu/release_rules.h"))) | {"police", "rows"}
head = auto[:auto.index("namespace vhauto")]
ok("the words were found", {"clothes", "cars", "newest", "mirrorwide", "studiopics"} <= words and len(words) >= 35)
for word in sorted(words):
    ok(f"docs/mod-tests.md names the word {word}", re.search(rf"`{word}`", docs))
    if word not in ("hands", "talk"):  # parts of peds and of the mods, not in the head since they exist
        ok(f"the head of release_auto.inc names the word {word}", re.search(rf"\b{word}\b", head))

# the car's own list of parts: one way to its number, and not through the native that gives something else
ok("the test asks as the workshop does", "wsKitOf(myVehicle())" in body(new, "void addLists() {") and "vinco::carcare::goodsOf(v)" in body(text("menu/menu.cpp"), "uint32_t wsKitOf("))
for path in sorted((ROOT / "menu").rglob("*")):
    if path.suffix in (".inc", ".h", ".cpp") and path.name != "luanatives.h" and "16622DEA083F0D14" in path.read_text(encoding="utf-8", errors="replace").upper():
        bad.append(f"{path.relative_to(ROOT).as_posix()} still names the native that gives no list of parts")

for line in bad:
    print("FAIL", line)
print(f"release_first_run_test: {'FAIL' if bad else 'PASS'} ({len(words)} words, {len(bad)} problems)")
sys.exit(1 if bad else 0)
