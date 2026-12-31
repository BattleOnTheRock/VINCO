"""tools/read_measurements.py with made-up logs, and whether the mod still writes the lines it reads.

Run: python -I tests/read_measurements_test.py
"""
import importlib.util
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOL = ROOT / "tools/read_measurements.py"
PROBE = ROOT / "mods-builtin/scripts/probe"
sys.stdout.reconfigure(encoding="utf-8")
spec = importlib.util.spec_from_file_location("read_measurements", TOOL)
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)
bad = []


def check(ok, what):
    if not ok:
        bad.append(what)


FIRST = """[21:00:00.000] VINCO: something else
[21:00:01.000] Lua better-life: measure: M15 open no answer yet
[21:00:02.000] Lua better-life: measure: M15 yes you: states 0 at 0.0 s, 1 at 2.0 s
[21:00:03.000] Lua better-life: measure: M26 no the first drove 200 m
[21:00:04.000] Lua better-life: measure: data place|28|gun|Phil's Ammu-Nation|-1785.6 -2473.6|3 doors|4.2 m, not locked, at -1784.0 -2470.0 4.1|room 77|21:05
[21:00:05.000] Lua better-life: measure: data place|28|gun|Barrage Gun Supply|-6422.4 -6348.8|0 doors|none|room 0|21:06
[21:00:06.000] Lua better-life: measure: crowd: without 22.2 fps; 18 people 19.0 fps
[21:00:07.000] measure: screens at the start (1 open, 0 not, -1 not told): shop_menu 0
[21:00:08.000] measure: screen shop_menu open
"""
SECOND = """[22:00:00.000] Lua better-life: measure: M15 open you were somebody else
[22:00:01.000] Lua better-life: measure: data visit|gun|Phil's Ammu-Nation|3|shop_menu|-1785.0 -2470.0 4.0|Main St|Hamlet|21:10|1000>400|5000>5000|+1 Klose K17 (0x5875B5DC)|34|no mod
[22:00:02.000] Lua better-life: measure: data price|gun|Phil's Ammu-Nation|Klose K17|600
[22:00:03.000] Lua better-life: measure: data price|gun|Phil's Ammu-Nation|Klose K17|650
[22:00:04.000] Lua better-life: measure: data visit|gas|Gas Station|8|none|-1.0 -2.0 4.0|-|Hamlet|21:20|400>372|5000>5000|nothing|40|a mod took money too
[22:00:05.000] Lua better-life: measure: data car|stanier|plate 0x1F|stolen false|1.0 2.0 3.0
[22:00:06.000] Lua better-life: measure: data visit|gun|cut o
[22:00:07.000] Lua better-life: measure: M99 yes from a newer version
"""
THIRD = """[23:00:00.000] release test: rounds: M310 is skipped, my-boat is not installed. It is asked when a package brings it
[23:00:00.100] release test: ROUND a begun: 3 questions, about 7 min
[23:00:01.000] release test: ROUND a question 42 begun
[23:00:11.000] release test: ROUND a alive 42
[23:00:12.000] Lua better-life: measure: data field|Sundown Private Airfield|-816.0 4358.4 19.0|19.2|yes|yes|yes|no|160|-816.0 4413.4 19.1|a step of +2.0 m, 23 m to the east (9 places looked at)
[23:00:12.100] Lua better-life: measure: data field|LTF Airfield|-2774.4 -4422.4 1.0|none|no|no|no|no|0|-2774.4 -4422.4 1.0
[23:00:12.150] Lua better-life: measure: data field|Watson Bay Airport|-5910.4 -2473.6 2.0|1.7|yes|open|open|open|0|-5910.4 -2473.6 2.0|no ground read
[23:00:12.160] Lua better-life: measure: data sight|Sundown Private Airfield|no|no no no, no no no, no no no, no no no
[23:00:12.170] Lua better-life: measure: data hit|gun|your controls|yes|you|yes
[23:00:12.180] Lua better-life: measure: data aim|0.00/-0.02 4 m 200; 0.01/0.00 4 m 160
[23:00:12.181] Lua better-life: measure: data mouse|gun in hand yes|ready to shoot yes|shot yes
[23:00:12.182] Lua better-life: measure: data bullets|gun 0x5875B5DC|pictures with a shot 11|rounds 100, then 89|a bullet struck within 1 m of them no, within 15 m yes|clear sight yes
[23:00:12.183] Lua better-life: measure: data road|Brooks Health Care|known|after 219 ms|first answer 54 m|last answer 54 m|from the sides and higher 54 m, none
[23:00:12.184] Lua better-life: measure: data road|Hamlet Medical Center|known|after 436 ms|first answer none|last answer 25 m|from the sides and higher
[23:00:12.200] Lua better-life: measure: M42 no 2 airfields seen
[23:00:13.000] release test: ROUND a question 42 done: answered 170 s
[23:00:14.000] release test: ROUND a question 43 begun
[23:00:14.100] Lua better-life: measure: data plane|Sundown Private Airfield|dodo|yes|1.00|0.2|yes|nothing
[23:00:14.200] Lua better-life: measure: M43 open 1 planes made
[23:00:15.000] release test: ROUND a question 43 done: unclear 60 s
[23:00:15.100] release test: ROUND a waits: a mission runs
[23:00:16.000] Lua better-life: measure: data law|Mile Zero Air Station|on foot|12.4|2|-7120 -6600
[23:00:16.100] Lua better-life: measure: data way|Mile Zero Air Station|police ignore you|yes|-|yes
[23:00:16.200] Lua better-life: measure: data way|Mile Zero Air Station|none|no|yes|-
[23:00:16.300] Lua better-life: measure: data gate|Mile Zero Air Station|1.0 2.0 3.0|locked|yes|yes
[23:00:16.400] Lua better-life: measure: data pad|Mariana Sheriff|1.0 2.0|25|31.4|yes|1.00|no|0.9
[23:00:16.500] Lua better-life: measure: data dock|Quay One|1.0 2.0|4.0 5.0|3.4|21.7
[23:00:16.600] Lua better-life: measure: data dock|Quay Two|1.0 2.0|none|-1
[23:00:16.700] Lua better-life: measure: data spot|court|Court One|1.0 2.0|9|none|no
[23:00:16.710] Lua better-life: measure: data reach|350|yes|42
[23:00:16.720] Lua better-life: measure: data reach|800|no|none
[23:00:16.800] Lua better-life: measure: data dock|cut
[23:00:16.850] Lua better-life: measure: data land|Harbour Docks|dock|1.0 2.0|none|0|4.0 5.0|2.4|3|1|-
[23:00:17.000] release test: ROUND a over: 1 answered, 1 unclear, 0 skipped, 10 left
[23:01:00.000] release test: ROUND b begun: 2 questions, about 7 min
[23:01:01.000] release test: ROUND b question 303 begun
[23:01:02.000] measure: M303 no mod pet: 1 cases, 4 as expected, 1 not, 0 to look at, 2 values. Not: the ball lies still
[23:01:03.000] release test: ROUND b question 303 done: answered 200 s
[23:01:03.100] release test: mirror: turning: second 3: beside its place 0.0040 on average, 0.0100 at worst
[23:01:03.200] VINCO: real mirror: wide, a mirror: 2 m away, the camera is read 2.0 frames late, 0.0040 of the screen
[23:01:03.300] release test: RESULT PASS Real mirror: the wide one, by day - shows it
[23:01:03.400] release test: RESULT PASS Mod Pet: something else - fine
[23:01:03.500] release test: mirror: VERDICT Real mirror: the wide one, by day shows it
[23:01:03.600] release test: measure: M82 yes 0.0040 beside its place
[23:01:04.000] release test: ROUND b question 48 begun
[23:01:05.000] release test: ROUND b stopped: the game took you away
"""
VALUES = "mod\tms\tkind\twhat\nPet dog\t100\tcase\tthe ball in the game\nPet dog\t120\tvalue\tthrown = 11.2 m\nBetter Life, Game probe\t5\tvalue\tM42 no = x\n"
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    for i, text in enumerate((FIRST, SECOND)):
        (tmp / f"VINCOHook-{i}.log").write_text(text, encoding="utf-8")
    d = tool.read([tmp / "VINCOHook-0.log", tmp / "VINCOHook-1.log"])
    check(d["answers"][15]["answer"] == "yes", "a yes stays when a later run could not tell")
    check(d["answers"][26]["answer"] == "no" and d["answers"][26]["values"] == "the first drove 200 m", "a no with its values")
    check([p["doors"] for p in d["places"]] == [3, 0] and d["places"][0]["door"]["locked"] is False and d["places"][1]["door"] is None, "the doors")
    check(len(d["visits"]) == 2 and d["visits"][0]["paid"] == 600 and d["visits"][0]["screens"] == ["shop_menu"] and d["visits"][1]["screens"] == [], "the visits")
    check([p["dollars"] for p in d["prices"]] == [600, 650], "the prices")
    check(d["cars"][0]["plate"] == "0x1F" and d["screens"] == {"shop_menu": 1}, "the cars and the screens")
    check(len(d["not_understood"]) == 1 and "cut o" in d["not_understood"][0], "a line that is cut off is named")
    out = tmp / "out.json"
    ran = subprocess.run([sys.executable, "-I", str(TOOL), str(tmp), "--data", str(out)], capture_output=True, text=True, encoding="utf-8")
    text = ran.stdout
    check(ran.returncode == 0, "it runs over a folder: " + ran.stderr[-300:])
    for part in ("Fallschirm", "JA", "NEIN", "$600 bis $650", "Klose K17", "Waffenladen", "shop_menu", "Noch nicht besucht: Laden", "4.2 m, offen", "keine", "M99", "$28", "eine Mod nahm auch Geld", "schon früher beantwortet", "NICHT VERSTANDEN: 1"):
        check(part in text, "the report does not say: " + part)
    check(json.loads(out.read_text(encoding="utf-8"))["prices"][0]["thing"] == "Klose K17", "the data file")
    check(subprocess.run([sys.executable, "-I", str(TOOL)], capture_output=True).returncode == 2, "without a log it says how it is used")

with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    (tmp / "VINCOHook-3.log").write_text(THIRD, encoding="utf-8")
    (tmp / "run").mkdir()
    (tmp / "run/mod-values.tsv").write_text(VALUES, encoding="utf-8")
    d = tool.read(tool.logs(tmp))
    check(d["asked"] == {42: {"how": "answered", "seconds": 170}, 43: {"how": "unclear", "seconds": 60}, 303: {"how": "answered", "seconds": 200}, 48: {"how": "begun", "seconds": 0}}, f"what the rounds asked: {d['asked']}")
    check(d["rounds"]["a"] == {"blocks": 1, "stopped": [], "left": 10, "waits": ["a mission runs"]} and d["rounds"]["b"]["stopped"] == ["the game took you away"], f"the rounds: {d['rounds']}")
    check(d["why_skipped"] == {310: "my-boat is not installed"}, "why one was skipped")
    check(d["field"][0]["medium"] and not d["field"][0]["large"] and d["field"][1]["ground"] is None, "the airfields")
    check(d["field"][2]["small"] is None and d["dock"][0]["surface"] == 21.7 and d["dock"][1]["surface"] is None, "not measured is no no, and the height of the water")
    check(len(d["not_understood"]) == 1, f"one line is cut off: {d['not_understood']}")
    text = tool.report(d, tool.questions(), tool.rounds())
    lines = {l.split()[0]: l for l in text.splitlines() if re.match(r"  M\d+ ", l) and "Folge" not in l}
    for part in ("Runde A: 1 Blöcke, noch 10 Fragen offen", "Gewartet: a mission runs", "Angehalten: the game took you away", "my-plane: nur Plätze mit ja", "nach 12 s", "Stern kam wieder", "kein Wasser gefunden", "Court One",
                 "my-boat is not installed", "Not: the ball lies still", "offen", "23 m to the east", "EIGENE TREFFER", "Bilder mit Schuss 11, Munition 100, dann 89", "bis 1 m neben der Person nein, bis 15 m ja", "0.01/0.00 4 m 160", "STRASSEN NACH EINEM SPRUNG", "deine Steuerung", "21.7", "Pet dog\n    thrown = 11.2 m", "31.4", "VERDICT Real mirror", "second 3: beside", "2.0 frames late", "PASS Real mirror: the wide one", "bitte die Bilder ansehen", "echter Spiegel bleibt"):
        check(part in text, "the report does not say: " + part)
    answers = text[text.index("ANTWORTEN"):text.index("WAS DARAUS FOLGT")]
    row = {m[1]: m[0] for m in re.finditer(r"  M(\d+) .*", answers)}
    check("NEIN" in row["42"] and "unklar" in row["43"] and "nicht gelaufen" in row["44"] and "nicht gelaufen" in row["48"] and "abgebrochen" in row["48"], "answered, unclear and not run are told apart")
    check("M43" not in text[text.index("WAS DARAUS FOLGT"):text.index("TESTS DER MODS")], "nothing follows from an unclear one")

# the comparison of the two pictures of the mirror
COMPARE = """[23:05:00.000] release test: STEP mirrorcompare: begin
[23:05:01.000] release test: mirror-compare: STEP 1 noon B: shown in 300 of 300 ticks
[23:05:02.000] release test: mirror-compare: AGAINST 1 noon: changed left 60.0
[23:05:03.000] release test: mirror-compare: VERDICT whole glass yes: changed against the reflection: left 60 %, middle 61 %, right 59 %
[23:05:03.100] release test: mirror-compare: VERDICT ground {ground}
[23:05:03.200] release test: mirror-compare: VERDICT sharper yes: 1.60 times
[23:05:03.300] release test: mirror-compare: VERDICT cost yes: a picture takes 10.60 ms instead of 10.00 ms
[23:05:03.400] release test: mirror-compare: VERDICT steady yes: it comes back
[23:05:03.500] release test: mirror-compare: VERDICT overall {overall}
"""
for ground, overall, parts in (("yes: at noon there", "KEEP: the whole glass is filled", ("BEHALTEN. Grund: alles gemessen", "mirror-compare_1_noon_B")),
                               ("no: at noon missing", "REMOVE: there is no ground in it", ("ENTFERNEN. Grund: Boden unter dem Horizont: nein, dort fehlt das Bild",)),
                               ("open: at noon cannot be told", "LOOK: ground: cannot be told", ("ANSEHEN", "Grund: Boden unter dem Horizont: nicht sicher")),
                               ("open: not measured", "REMOVE: it went back to the reflection by itself 2 times: the game did not take it", ("ENTFERNEN. Grund: das Spiel zeigte sein Bild nicht", "2 mal: the game did not take it"))):
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / "VINCOHook-4.log").write_text(COMPARE.format(ground=ground, overall=overall), encoding="utf-8")
        (tmp / "012-mirror-compare_1_noon_B_glass.jpg").write_bytes(b"x")
        d = tool.read(tool.logs(tmp))
        d["pictures"] = [str(p) for p in tmp.rglob("*.jpg")]
        text = tool.report(d, tool.questions(), tool.rounds())
        for part in ("SPIEGELVERGLEICH", "AGAINST 1 noon: changed left", *parts):
            check(part in text, f"the comparison, {overall[:6]}: the report does not say: {part}")
        check(d["mirror"]["verdict"] is None and "\nSPIEGEL\n" not in text, "the comparison is not taken for the mirror's own test")
with tempfile.TemporaryDirectory() as tmp:
    (Path(tmp) / "VINCOHook-5.log").write_text(COMPARE.format(ground="yes: x", overall="KEEP: x") + COMPARE[:COMPARE.index("[23:05:03.000]")], encoding="utf-8")
    text = tool.report(tool.read(tool.logs(Path(tmp))), tool.questions(), tool.rounds())
    check("ERGEBNIS: keines" in text and "BEHALTEN" not in text, "a run that broke off keeps nothing of the one before")
inc, sums = ((ROOT / "menu" / n).read_text(encoding="utf-8") for n in ("release_mirror_compare.inc", "release_mirror_judge.h"))
check(all(f'{{"{w}", v.' in inc for w in tool.COMPARED) and all(f'"{w}"' in sums for w in tool.OVERALL), "the words of the comparison are not those of the menu")
# an answer of an older way of measuring does not outlive a newer run
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    (tmp / "a.log").write_text("[04:00:00.000] release test: ROUND a question 42 begun\n[04:00:01.000] measure: M42 no the old way\n[04:00:02.000] release test: ROUND a question 40 begun\n[04:00:03.000] measure: M40 yes fine\n", encoding="utf-8")
    (tmp / "b.log").write_text("[05:00:00.000] release test: ROUND a question 42 begun\n[05:00:01.000] measure: M42 open not measured\n[05:00:02.000] release test: ROUND a question 40 begun\n[05:00:03.000] measure: M40 open not measured\n", encoding="utf-8")
    answers = tool.read([tmp / "a.log", tmp / "b.log"])["answers"]
    check(answers[42]["answer"] == "open" and answers[40]["answer"] == "yes", f"the changed one is open again, the other one stays: {answers}")
check({38, 39, 41, 42, 43, 46, 49} <= tool.stands(), "the questions measured anew since 2026-12-25")
twice = [n for l in (ROOT / "mods-builtin/scripts/probe/rounds.txt").read_text("utf-8").splitlines() if l.startswith("stand|") for n in l.split("|")[2].split()]
check(len(twice) == len(set(twice)), "no question stands in two \"stand\" lines: the last one would count, whatever its number")

# the questions, and the lines as the mod writes them
asked = tool.questions()
check(set(asked) == set(tool.GERMAN), f"questions without a German name, or the other way round: {set(asked) ^ set(tool.GERMAN)}")
shops, run, more, evening = ((PROBE / name).read_text(encoding="utf-8") for name in ("shops.lua", "run.lua", "more.lua", "evening.lua"))
kinds = re.findall(r'\{"(\w+)", "[^"]+"\}', shops[shops.index("local KINDS"):shops.index("local NO_SHOP")])
check(kinds == list(tool.KINDS)[:22], "the kinds of shops are not those of the tool, in this order")
for name, text, cells in (("place", run, 8), ("visit", shops, 13), ("price", shops, 4), ("car", shops, 4)):
    m = re.search(r"data " + name + r"\|(%[^\"]*)\"", text)
    check(m and m[1].count("|") + 1 == cells, f"the line data {name} has not {cells} cells any more")
for name, cells in tool.TABLES.items():
    wrote = re.findall(r"log\(\"data " + name + r"\|([^\"]*)\"", more)
    check(wrote and all(w.count("|") + 1 == len(cells) for w in wrote), f"the line data {name} has not {len(cells)} cells any more")
listed = tool.rounds()
check(all(nr in listed for nr in tool.FOLLOWS if nr in (80, 81, 82, 83)) and set(tool.FOLLOWS) - {80, 81, 82, 83} <= set(asked), "something follows from a question that is not there")
no_mod = set()  # mods that come with a later package
here = {p.parent.name for p in (ROOT / "mods-builtin/scripts").glob("*/main.lua")} | {p.parent.name for p in (ROOT / "mods-builtin/scripts/better-life/parts").glob("*/main.lua")}
tested = {re.match(r"mod:([^/]+)", v[2])[1] for v in listed.values() if v[2].startswith("mod:")}
check(tested - here <= no_mod, f"rounds.txt names mods that are not there: {tested - here}")
missing = sorted(here - tested - {"probe"})
check(not missing, "rounds.txt has no line for: " + ", ".join(missing) + ". Add: " + " ; ".join(f"{max(listed) + 1 + i}|b|120|mod:{m}|<its name>" for i, m in enumerate(missing)))
words = set(re.findall(r'\{"(\w+)", (?:add|\[)', (ROOT / "menu/release_rounds.inc").read_text(encoding="utf-8")))
PRIVATE = {"snowmapsquare", "snowmapround", "snowsoon", "snowtonesize", "snowsettle", "snowdayflakes", "snowsun", "snowmapwhere", "snowtrail", "snowtraffic", "snownear", "snowend", "snowsky", "autodrive", "hair", "carpictures", "paintkinds", "paintorder", "carmirror", "airtemperature", "snow", "snowfield", "snowcity", "snowfall", "snowtown", "snownight", "snowroom", "snowlook", "snowkinds", "snowswitch", "snownumbers", "snowflakes", "snowcolours", "snowfalling", "snowglow", "snowhours", "snowwet", "snowmap", "snowmapsmall", "snowpatches", "snowtracks", "snowcars", "snowtone", "snowsteady", "snowsky", "snowafternoon", "snowdark", "snowstreets", "snowdrive", "snowback", "snowyours", "borrowed", "wholescene", "fire", "maplist", "blipkinds", "ownpixels", "crowds"}  # words nobody is asked for in the public list: they may bring the game down
PRIVATE |= {"snowrain", "snowroof", "snowwhitecar", "snowcarword", "snowmirror", "snowunder"}  # menu/snow_roof_probe.inc
PRIVATE |= {"ourwardrobe", "ourworkshop", "ourbill", "theirwindows"}  # menu/release_onsite.inc
in_list = {v[2] for v in listed.values() if v[2] != "probe" and not v[2].startswith("mod:")}
PRIVATE |= {"partsplain", "partson", "partsoff", "partsboth", "partslater", "partsonce"}  # menu/release_carparts.inc
PRIVATE |= {"sceneoften", "scenecars", "sceneseats"}  # menu/release_scenes.inc
PRIVATE |= {"gunmodel", "carmodel"}  # menu/release_studio_models.inc
PRIVATE |= {"gametalkwatch", "gametalk"}  # menu/release_gametalk.inc
PRIVATE |= {"talkreach"}  # menu/release_talkreach.inc
PRIVATE |= {"streetclothes"}  # menu/release_street_clothes.inc
PRIVATE |= {"tips", "trainingwindow"}  # menu/tips_probe.inc
check(PRIVATE <= words and in_list | PRIVATE == words, "the words of rounds.txt are not those of menu/release_rounds.inc")
with_you = {int(nr) for nr in re.findall(r"\{nr = (\d+), most", evening)}
auto = [b for b in re.split(r"(?=\{nr = )", (PROBE / "questions.lua").read_text(encoding="utf-8"))[1:] if 'kind = "auto"' in b]
for b in auto:
    nr = re.match(r"\{nr = (\d+)", b)[1]
    check(f"A[{nr}] = function" in run + more or "places = {" in b, f"M{nr} is to run by itself and has no measurement")

hands = {int(re.match(r"\{nr = (\d+)", b)[1]) for b in re.split(r"(?=\{nr = )", (PROBE / "questions.lua").read_text(encoding="utf-8"))[1:] if 'kind = "hand"' in b}
check(hands <= with_you | {10, 35, 37}, f"asked of the player, but not in the round with you: {hands - with_you}")      # M10 needs code of the menu, M35 is answered with M34, M37 by the page

for x in bad:
    print("FAIL", x)
print(f"read_measurements_test: {'FAIL' if bad else 'PASS'} ({len(asked)} questions, {len(auto)} of them run by themselves)")
sys.exit(bool(bad))
