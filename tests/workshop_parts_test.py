# The vehicle parts of VINCO_Workshop.tsv. Until 2026-12-22 the list held the goods of the shops (vehicle_mod items of
# another list), whose ids are no parts: nothing chosen in the vehicle studio ever went on. Since 2026-12-23
# the parts, places and kits, and the parts and finishes of weapons, are read from the running game. The file only has names of
# parts, for the time the game has not loaded its own. Checked here: that it holds nothing else, that each number is the one of a part's
# name, and that the menu asks the game where a part goes and whether it is on the car.
import collections
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))  # run with -I
from shared import joaat  # noqa: E402
bad = []


def ok(what, cond):
    if not cond:
        bad.append(what)


rows = collections.defaultdict(list)
for line in (ROOT / "VINCO_Workshop.tsv").read_text(encoding="utf-8").splitlines():
    if line and line[0] != "#":
        rows[line.split("\t")[0]].append(line.split("\t")[1:])
ok("nothing but names of parts: the lists are read from the game (menu/game/carparts.h, menu/game/goods.h, tests/goodstest.cpp)", set(rows) == {"P"})
numbers = [r[0] for r in rows["P"]]
ok("each part once, with a number and a name", len(numbers) >= 14000 and len(set(numbers)) == len(numbers) and all(re.fullmatch(r"0x[0-9A-F]{8}", r[0]) and r[1].strip() for r in rows["P"]))
# proven in the game: the parts of the police siren and the ride heights went on by their ids (logs of 2026-12-21 and 2026-12-22)
menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
code = re.sub(r"//.*", "", menu)
ok("the game names the parts, the place and the vehicle's own list", "vinco::carparts::inPlace(place)" in code and "vinco::carparts::fitting(wsKitOf(myVehicle()))" in code and "vinco::goods::weapons()" in code)
ok("the part goes on with VINCOHook's own call", "addVehiclePart(v, item)" in code and "removeVehiclePart(v, item)" in code)
ok("what counts is the car's own list of parts", "getVehicleParts(v, out->data(), 1024)" in code and "std::binary_search(now.begin(), now.end(), item)" in code)
studio = (ROOT / "menu" / "vehicle_studio.inc").read_text(encoding="utf-8")
ok("a part that throws others off is put back and never counts as fitted", "wsWhatFell(p.vehicle, p.item, p.parts)" in menu and "wsPutBack(p.vehicle, p.parts)" in menu and "g_wsThrown = p.item" in menu
   and "g_wsThrown == g_check.item" in studio)
# 2026-12-24: "Wheel 38" was counted as fitted in the studio, and the car stood on its brake discs. The rule is tested in tests/carcaretest.cpp ("fits: ...").
fell = re.search(r"^std::string wsWhatFell\(.*?^\}", menu, re.S | re.M)[0]
page = re.search(r"^void wsCheckPending\(\) \{.*?^\}", menu, re.S | re.M)[0]
check = re.search(r"^void tickCheck\(\) \{.*?^\}", studio, re.S | re.M)[0]
back = page[page.index("if (p.back) {"):page.index("const int on = wsWentOn(")]
ok("one rule for the page and the studio", "thrownOffBy(item, before, now," in fell and menu.count("thrownOffBy(item") == 1 and "kMust" not in menu
   and "thrownOff" not in studio and "wsWhatFell(g_try.v, item, snapList())" in studio)
ok("the page puts all back, looks whether it is, and says it then", "const bool same = wsPutBack(p.vehicle, p.parts);" in back and "g_wsThrownWhole = same;" in back
   and '": does not fit this car. It is as it was."' in back and '": does not fit, and some parts did not come back. Repair the car."' in back)
ok("... with one notice, whichever way it ends", page.count("notify(") == 2 and back.count("notify(") == 1 and "notify(" not in check)
ok('... and "fitted" only when it still holds at a second look', -1 < page.find("if (on > 0 && !p.sure) {") < page.find("p.watch.text(on)"))
ok("the page remembers what does not fit, for this car", "g_wsRefused.insert(p.item)" in page and page.count("refused();") == 2 and "g_wsRefused.count(item)" in menu
   and "g_wsCarBefore.clear(); g_wsRefused.clear(); }" in menu and "v != g_wsFittedOn) g_wsRefused.clear()" in menu)
ok("the studio takes the page's word, before a part counts, and remembers it", -1 < check.find("g_wsThrown == g_check.item") < check.find("wentOn(") < check.find("noteFit(")
   and "g_refused.insert(g_check.key);" in check and "g_wsThrownWhole ? " in check and "wsPutBack(" not in check)
ok("whether a car hangs is measured", "reachDown(v)" in studio and "tickDown();" in studio)
ok("the studio uses the same way", "wsPut(v, item)" in studio and "wsTake(v, item)" in studio and "wsWentOn(" in studio)

# The words of the last release (tools/make_stand_in_names.py --old): taken over once, before the developer's words, and kept by the next run.
with tempfile.TemporaryDirectory(prefix="vinco-parts-") as tmp:
    tmp = pathlib.Path(tmp)
    (tmp / "index/data/save").mkdir(parents=True), (tmp / "index/data/community").mkdir(), (tmp / "index/contributions").mkdir(), (tmp / "source").mkdir()
    named = ["car_bonnet_01", "car_roof_02"]
    (tmp / "index/data/save/items.tsv").write_text("".join("0x%08X\tvehiclemod_%s\n" % (joaat("vehiclemod_" + n), n) for n in named), encoding="utf-8")
    (tmp / "source/VINCO_Clothing.tsv").write_text("0x00000001\tShirt\t\n", encoding="utf-8")
    shop = tmp / "source/VINCO_Workshop.tsv"

    def make(*more):
        run = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tools/make_stand_in_names.py"), "--index", str(tmp / "index"), "--root", str(tmp / "source"), *map(str, more)],
                             capture_output=True, encoding="utf-8", errors="replace", stdin=subprocess.DEVNULL)
        return run.returncode, shop.read_text(encoding="utf-8") if shop.exists() else run.stderr

    bonnet, roof = ("0x%08X" % joaat(n) for n in named)
    code, text = make()
    ok("without the old names the file has the developer's words and says NOT COMPLETE", code == 0 and f"P\t{bonnet}\tCar bonnet 01\n" in text and "# NOT COMPLETE" in text and "Kerosene" not in text)
    old = tmp / "old.tsv"
    lines = ["# a list", "S\t0x1\tHood\t1", "M\t0x2\t0x3", f"P\t{bonnet.lower()}\tCarbon hood\t0x5\t7"]
    old.write_text("\n".join(lines), encoding="utf-8")
    ok("a list with too few names is not taken", make("--old", old)[0] != 0 and shop.read_text(encoding="utf-8") == text)
    ok("a list the program made itself is not taken", make("--old", shop)[0] != 0 and shop.read_text(encoding="utf-8") == text)
    old.write_text("\n".join(lines + [f"P\t0x{n:08x}\tPart {n}" for n in range(1, 20550)]), encoding="utf-8")
    code, text = make("--old", old)
    ok("the old names come in with their source, before the developer's words", code == 0 and f"P\t{bonnet}\tCarbon hood\tKerosene\n" in text and "Car bonnet 01" not in text)
    ok("... all of them", len(re.findall(r"^P\t0x[0-9A-F]{8}\t[^\t\n]+\tKerosene$", text, re.M)) == 20550)
    ok("... what they do not have keeps the other name", f"P\t{roof}\tCar roof 02\n" in text)
    ok("... and the head names whose they are", "ACDevkit and the Kerosene contributors" in text and "NOT COMPLETE" not in text)
    ok("the next run keeps them", make("--check")[0] == 0 and make() == (0, text) and make("--old", old) == (0, text))

# What the run of 2026-12-24 measured wrongly: the check, not the row.
tested = (ROOT / "menu/release_rows.inc").read_text(encoding="utf-8")


def step(start, end):
    at = tested.find(start)
    return tested[at:tested.index(end, at)] if at >= 0 else ""


ok("the check of the weight asks for the way to the mass before it reads it", "vhgs::weightUsable()" in step("void addWeight() {", "\n}\n"))
ok("the check of the tyres takes sets the car's own list has", "vinco::carparts::fitting(wsKitOf(" in step("void addTyreSet() {", "\n}\n") and "    addTyreSet();" in tested)
ok("a standing car is woken before its fall is timed", "wakeCar(g_car" in step('"gravity: an empty car as it is"', 'once("gravity: an empty car, adding up"'))
ok("... and before its height is measured", "wakeCar(myVehicle()" in step('add("stance: the height of the body"', 'once("stance: adding up"'))
ok("the new police car has to stand as high as the old one", "GET_ENTITY_HEIGHT_ABOVE_GROUND(now" in step('add("police car to keep: the change"', 'shot("police-car-to-keep-after"'))

print("workshop_parts_test: %s" % ("FAIL" if bad else "PASS"))
for b in bad:
    print("  FAIL", b)
sys.exit(1 if bad else 0)
