"""However a run of the release test ends, what it changed goes back: as far as the source can say it.

A run ends by its last step, by Backspace, by the player's death, by a mission that begins, or by a step that throws. All of these
end in vhrt::finish() (menu/release_test.inc); what only a later step of a part puts back stays changed after a stop in the middle.
The audit of 2026-12-26 found that in the parts review (Labs switched off), minimap (eleven rows), mod library (every mod switched
off, and written so), launch (a language file in lang/), panels (the row "Talk menu") and in the rows themselves. So:

  1. every function `...End()` of the release test is reached from finish();
  2. a part that does not run between rowsBegin() and rowsEnd() puts every row it presses back in a function finish() reaches;
  3. no loop walks a folder with a range-for (its step throws; the form with increment(ec) does not);
  4. a step that is cut off because it took too long says so as a result, a step that throws ends the run by stop(), and a
     mission ends the run and refuses a new one, and so does a game that loads (without the way back);
  5. a pass without a condition before it is on the list below, where each one says what guards it;
  6. the end nobody can catch, the game closing in the middle: the player's files are copied at START before a row is pressed and
     put back at the next start before anything reads them, and no part books money before what it will owe is on the disk.

    python -I -B tests/release_ends_test.py [folder of the source]

The rules that need no source text: tests/releaserulestest.cpp (missionStops, partOf)."""
import pathlib
import re
import sys

ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent
bad = []


def ok(what, cond):
    if not cond:
        bad.append(what)


files = sorted(list((ROOT / "menu").glob("release_*.inc")) + list((ROOT / "menu").glob("*_probe.inc")) + [ROOT / "menu" / "prison_tour.inc"])
src = {f.name: f.read_text(encoding="utf-8") for f in files}

# ---- the functions of these files, by name: (file, body)
defs = {}
for name, s in src.items():
    for m in re.finditer(r"^(?:void|bool|int|std::string) (\w+)\(([^)]*)\) \{", s, re.M):
        end = s.find("\n}", m.end())
        defs.setdefault(m.group(1), (name, s[m.end(): end if end >= 0 else len(s)], m.group(2).strip()))
ok("vhrt::finish() is there", "finish" in defs)
reached, todo = set(), ["finish"]
while todo:
    f = todo.pop()
    if f in reached or f not in defs:
        continue
    reached.add(f)
    todo += [c for c in re.findall(r"\b(\w+)\(", defs[f][1]) if c in defs and c not in reached]
at_the_end = "\n".join(defs[f][1] for f in sorted(reached))

# ---- 1: every End
NO_END = {"sceneEnd": "adds a step (the scene of a topic goes), it is no way back of a run"}
ends = sorted(n for n, d in defs.items() if n.endswith("End") and not d[2])
for name in ends:
    if name not in NO_END:
        ok(f"{defs[name][0]}: {name}() is not reached from finish(): what it puts back stays changed after a stop", name in reached)
for name in ("reviewEnd", "launchEnd", "modLoaderEnd", "talkMenuEnd", "rowsTrim", "minimapEnd"):
    ok(f"{name}() is there and reached from finish()", name in reached)

# ---- 2: rows pressed outside a rows bracket
# Their steps run only between rowsBegin() and rowsEnd(), which puts every pressed row back (g_kept): nothing to ask of them.
BRACKETED = {"release_rows.inc", "release_new.inc", "release_mirror.inc", "release_mirror_compare.inc", "release_people.inc", "release_training.inc", "release_topics.inc",
             "release_showcase.inc", "release_studio_pics.inc", "release_interface.inc", "release_more_widgets.inc", "release_setup.inc", "release_rounds.inc", "mod_loader_probe.inc"}
for name in BRACKETED - {"release_rows.inc"}:
    ok(f"{name} is on the list of parts inside a rows bracket, but is not there", name in src)


def arguments(s, at):
    """The arguments of a call, AT: behind its opening bracket."""
    depth, out, cur, quoted, i = 0, [], "", False, at
    while i < len(s):
        c = s[i]
        if quoted:
            cur += c
            if c == "\\":
                cur, i = cur + s[i + 1], i + 1
            elif c == '"':
                quoted = False
        elif c == '"':
            quoted, cur = True, cur + c
        elif c in "([{":
            depth, cur = depth + 1, cur + c
        elif c in ")]}":
            if depth == 0:
                return out + [cur.strip()]
            depth, cur = depth - 1, cur + c
        elif c == "," and depth == 0:
            out, cur = out + [cur.strip()], ""
        else:
            cur += c
        i += 1
    return out


def keys_of(s, key, at):
    """A row's key as it is written; a loop's variable becomes the keys of its list."""
    if not re.fullmatch(r"[a-z]\w{0,3}", key):
        return [re.sub(r"\[[^\]]*\]$", "", key)]
    loop = None
    for m in re.finditer(r"for \(const char\* (?:const )?" + key + r" : (\{[^}]*\}|\w+)\)", s[max(0, at - 700):at]):
        loop = m[1]
    if loop is None:
        return []
    if not loop.startswith("{"):
        return [loop]  # a list with a name: the way back walks the same list
    return [k for k in arguments(loop, 1) if k]


# file, key as written: why no putBack is asked for
OWN_WAY_BACK = {("release_radio.inc", "b.key"): "radioEnd() writes the variables of the radio's rows back themselves (kRadioRows)"}
pressed = 0
for name, s in sorted(src.items()):
    if name in BRACKETED:
        continue
    for m in re.finditer(r"(?<![\w.])press\(", s):
        a = arguments(s, m.end())
        if len(a) < 2:
            continue  # a button: nothing stands differently afterwards that g_kept could hold
        line = s.count("\n", 0, m.start()) + 1
        for key in keys_of(s, a[0], m.start()):
            if (name, key) in OWN_WAY_BACK:
                continue
            pressed += 1
            at_once = f"putBack({key})" in s[m.end(): m.end() + 600].split("\n    });")[0]
            ok(f"{name}:{line}: the row {key} is pressed outside a rows bracket and put back only by a later step: after a stop it stays as the test set it", key in at_the_end or at_once)
ok("rows pressed outside a bracket were found at all (the test reads the source as it is written)", pressed >= 15)
ok("radioEnd() still writes the rows of the radio back", "kRadioRows" in defs.get("radioEnd", ("", "", ""))[1])

# ---- 3: folders
for name, s in sorted(src.items()):
    for m in re.finditer(r"for \([^;()]*:\s*std::filesystem::(?:recursive_)?directory_iterator", s):
        bad.append(f"{name}:{s.count(chr(10), 0, m.start()) + 1}: a range-for over a directory_iterator: its step throws when the folder changes meanwhile")

# ---- 4: the engine
test = src.get("release_test.inc", "")


def body(head):
    at = test.find(head)
    return test[at:test.index("\n}", at)] if at >= 0 else ""


# tick() itself only measures what a frame of a run costs (2026-12-26); what a frame does stands in tickInner()
frame, tick, start, finish = body("void tick() {"), body("void tickInner() {"), body("void start(bool all = false) {"), body("void finish(const char* why) {")
ok("every frame goes through tickInner(), with a run and without one", frame.count("tickInner();") == 2 and "if (!g_on) return tickInner();" in frame)
late = tick[tick.find("const bool late"):]
ok("a step that took too long is a result, not only a line in the log", "took too long" in late and re.search(r'if \(late\) \{[^}]*result\(SKIP, "Not run to its end: "', late, re.S))
ok("a step that throws does not take the run's way back with it", "try {" in late and "catch (...)" in late and re.search(r'result\(FAIL, "The test itself: "[^\n]*\n\s*return stop\(', late))
ok("no run begins in a mission, and the player is told why", re.search(r'if \(vhrules::missionStops\([^\n]*\) return notify\("Release test: finish the mission first"\)', start))
ok("a mission that begins ends the run", "vhrules::missionStops(" in tick and 'finish("ended: a mission began")' in tick)
stop = body("void stop(const char* why) {")
ok("a game that loads ends the run, and nobody is taken back to where the test began", 'finish("ended: the game loads")' in tick and "DLC::GET_IS_LOADING_SCREEN_ACTIVE()" in tick
   and re.search(r"const bool away = !loaded && ", stop) and "g_outside.loadSeen" in stop)
ok("what is counted from outside begins anew with every run", "g_outside = {};" in start)
ok("what was not begun is said at the end", 'result(SKIP, "Not run: "' in finish and "steps not begun" in finish)
ok("the end of the log says what failed, what was not run and where the time went", all(w in finish for w in ('line("FAILED "', 'line("NOT RUN "', 'line(fmt("TIME ')))
ok("the health you had comes back", "g_home.health" in finish and "g_home.health = ENTITY::GET_ENTITY_HEALTH" in start)
# The test's own proof, in the game as well: every saved switch and choice is compared with START after all the ways back, before the
# SUMMARY line, so that a row left changed is a failure of the run.
ok("every switch and choice is compared with START at the end", "g_rowsAtStart = settingsText(" in start and "vhrules::rowsLeftChanged(g_rowsAtStart, settingsText(" in finish
   and -1 < finish.find("g_home.set = false;") < finish.find("rowsLeftChanged(") < finish.find('"SUMMARY '))
ok("... and after every End of a part", max(finish.rfind(e + "();") for e in ("rowsEnd", "reviewEnd", "minimapEnd", "launchEnd", "custodyEnd") if e + "();" in finish) < finish.find("rowsLeftChanged("))
summary = re.search(r'line\(fmt\("SUMMARY %s after %\.0f s: %d pass, %d fail, %d to look at, %d skipped"', finish)
ok("the SUMMARY line keeps its form: other tools read it", summary)
new = src.get("release_new.inc", "")
life = new[new.find("bool lifeBegin() {"):new.find("void lifeEnd() {")]
ok("a kept store of Better Life is never written over", "overwrite_existing" not in life and "if (!std::filesystem::exists(lifeKept(), ec)) std::filesystem::copy_file(lifeStore(), lifeKept(), ec)" in life)
custody, estate = src.get("custody_probe.inc", ""), src.get("estate_probe.inc", "")
ok("the bail is given back in a step of its own", 'add("custody: the bail goes back"' in custody and custody.find('add("custody: the bail goes back"') > custody.find('add("custody: yes"'))
end = custody[custody.find("void custodyEnd() {"):]
ok("and after a stop in the middle", "if (g_custody.bailAsked) bailBack(" in end[:end.find("\n}")])
ok("all three give-backs are booked by estateTick()", re.search(r"void estateTick\(\) \{ moneyBackTick\(g_estateMoney, [^)]*\), moneyBackTick\(g_bailMoney, [^)]*\), moneyBackTick\(g_arrestMoney, [^)]*\); \}", estate))
own = src.get("ownarrest_probe.inc", "")
ok("... and in the part arrest of custody", -1 < custody.find("if (moneyBackRuns() || !arrestKeep())") < custody.find("giveStars(1)") and "if (arrestKept()) arrestBack(" in end[:end.find("\n}")]
   and custody.count("arrestBack(0)") == 1)
ok("the game arrests you in a test only after it is written down what that costs, and the money goes back, also after a stop", -1 < own.find("if (moneyBackRuns() || !arrestKeep())") < own.find("VI_RAISE_PLAYER_WANTED_LEVEL(me(), 2)")
   and "arrestBack(" in own[own.find("void ownEnd() {"):own.find("std::string ownMissing(")] and own.count("arrestBack(") == 3 and 'owesArrest(kArrestTakes, m.back.most' in estate)

# ---- 5: a pass with nothing before it
# file, the result's name: what guards it. A new one is looked at, then put here.
KNOWN_PASS = {
    ("release_launch.inc", "Languages: a file that goes"): "inside if (g_phase == 1 && !offers())",
    ("release_more_widgets.inc", "name"): "inside if (the goods and the direction are those asked for)",
    ("release_new.inc", "name"): "inside if (the season read back is the one set)",
    ("release_onsite.inc", "Our workshop: a part goes on"): "inside if (the bill of the visit has a part on it)",
    ("release_rows.inc", "k"): "inside if (ten times stars were given with the row on and none came, and without it they stayed)",
    ("release_studio_pics.inc", "Studio pictures: the gun is gone"): "the other branch of if (the gun is still there)",
    ("release_studio_pics.inc", "row"): "inside if (on)",
    ("release_test.inc", "Test ground"): "the step returns before it until the place is reached",
    ("estate_probe.inc", "Real doors: found"): "inside if (not yours and a place to stand)",
    ("map_probe.inc", "its view can be read"): "the thread returns before it when the view was not read",
    ("map_probe.inc", "the zoom"): "inside if (both zooms were read and differ)",
    ("ownarrest_probe.inc", "Own arrest: you give yourself up"): "inside if (the hands went up)",
}
found = set()
for name, s in sorted(src.items()):
    for m in re.finditer(r"\b(?:result|mapTell|custodySay|rowResult|estateSay|talkSay)\(PASS, (\"[^\"]*\"|\w+)", s):
        what = (name, m[1].strip('"'))
        found.add(what)
        ok(f"{name}:{s.count(chr(10), 0, m.start()) + 1}: a pass with no condition in its own line ({m[1]}): say in KNOWN_PASS of this test what guards it, or judge it", what in KNOWN_PASS)
for what in sorted(set(KNOWN_PASS) - found):
    bad.append(f"KNOWN_PASS names {what[0]}: {what[1]}, which is not in the source any more")

# ---- 6: the game closes in the middle of a run
menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
begin = menu[menu.find("vhwriter::start("):]
ok("the files beside the menu are copied at START, before a part can press a row", -1 < start.find("keptFiles().take(") < start.find("g_on = true") or ("keptFiles().take(" in start and "g_on = true" not in start))
ok("a run that ends by itself says so, after the files were compared", -1 < finish.find("kept.changed(") < finish.find("kept.ended();") < finish.find('"SUMMARY '))
ok("the next start puts the files back before the menu reads one of them", -1 < begin.find("vhrt::closedInTheMiddle();") < begin.find("vhlaunch::start();"))
ok("without a run: what is owed is looked at, and the player is told of files put back", "owesTick(), closedTell()" in tick and "owesWatch();" in tick)
money, estate, custody = src.get("release_money.inc", ""), src.get("estate_probe.inc", ""), src.get("custody_probe.inc", "")
ok("the part money writes down what it will owe before it books", -1 < money.find('owesBooking("money"') < money.find("said = w.book(change);")
   and "not run: what the test would owe you could not be written down first" in money and money.count(".book(") == 2)  # the second one is the way back (moneyTick)
ok("the home is bought only after the purchase is written down", -1 < estate.find('owesPurchase("homes"') < estate.find('homesPress("Buy the home I am standing at")')
   and estate.count('homesPress("Buy the home I am standing at")') == 1)
ok("the bail is answered with yes only after it is written down", -1 < custody.find("if (!bailKeep(") < custody.find('\\"value\\":\\"bank\\"') and custody.count('\\"value\\":\\"bank\\"') == 1
   and 'owesPurchase("bail"' in estate)
owes = src.get("release_owes.inc", "")
ok("what is owed is written at once and whole, not by the late writer", "filecore::writeWhole(" in owes and "writeSoon" not in owes)

for line in bad:
    print("FAIL", line)
print(f"release_ends_test: {'FAIL' if bad else 'PASS'} ({len(files)} files, {len(ends)} ends, {pressed} rows pressed outside a bracket, {len(bad)} problems)")
sys.exit(1 if bad else 0)
