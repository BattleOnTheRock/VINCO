#!/usr/bin/env python3
"""The language files lang/de.txt and lang/es.txt (2026-12-22): every line can be used, and the menu stays covered.

    python -I tests/lang_test.py [source folder]

Fails on a duplicate key, a line that is a note by mistake, an empty translation, a placeholder that is missing or too many (#, {}, %s, $, the *marks* of the
guides, line breaks), a # beside a written number, a choice too long for its box, a line that is no "English => translation", broken UTF-8 or mixed line ends, and when fewer labels,
choices, descriptions or notifications are translated than FLOOR says. New texts go to the end of both files;
tools/lang_coverage.py --missing de lists what is missing.
"""
import collections
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
FLOOR = {"label": 1.0, "value": 1.0, "description": 1.0, "host": 1.0, "notification": 0.997, "drawn": 0.95, "mod label": 1.0, "mod value": 0.99, "mod notification": 1.0, "mod guide": 1.0, "mod text": 0.99, "credits": 1.0}
# Notifications by their form only: lines for the log and the numbers of a research row. No share counts them.
FOR_THE_LOG = ("has radio {}", "switched off (Settings > Launch screen at start)", "Probe: weather {}", "module released", "the module does not end", "Thumbnail index: # entries on # pages, # rejected, # duplicate, # tile conflicts{}{}")

COMPLETE = ("mods-builtin/scripts/collector/",)
VALUE = 24

sys.stdout.reconfigure(encoding="utf-8")
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("lang_coverage", ROOT / "tools" / "lang_coverage.py")
cov = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cov)
problems = []


def marks(s):
    """The placeholders of a text. {1} counts as a gap; a $ may stand before or behind its number."""
    return {"#": s.count("#"), "{}": len(re.findall(r"\{[1-9]?\}", s)), "%": collections.Counter(re.findall(r"%[-0-9.]*l*[a-z]", s)), "$": s.count("$"), "*": s.count("*")}


for code in ("de", "es"):
    raw = (ROOT / "lang" / f"{code}.txt").read_bytes()
    try:
        text = raw.decode("utf-8-sig")
    except UnicodeDecodeError as e:
        problems.append(f"{code}: not UTF-8: {e}")
        continue
    if b"\r\n" in raw and raw.count(b"\r\n") != raw.count(b"\n"):
        problems.append(f"{code}: mixed line ends")
    seen = {}
    for n, line in enumerate(text.split("\n"), 1):
        line = line.rstrip("\r")
        if n > 1 and re.match(r"#.* => ", line):  # "# of # sides => ..." is read as a note: it has to start with \#
            problems.append(f"{code}:{n}: starts with # and is never used, write \\#: {line[:80]}")
        if not line.strip() or line.startswith("#"):
            continue
        key, arrow, value = line.partition(" => ")
        if not arrow:
            problems.append(f"{code}:{n}: no ' => ': {line[:80]}")
            continue
        if key in seen:
            problems.append(f"{code}:{n}: also in line {seen[key]}: {key[:80]}")
        seen[key] = n
        if not value.strip():
            problems.append(f"{code}:{n}: empty: {key[:80]}")
            continue
        if "{}" not in key and re.search(r"#(?![0-9])", key) and re.search(r"[0-9]", key):  # the lookup writes every number as # (numberForm in menu/lang.h)
            problems.append(f"{code}:{n}: never found, because it has a # and a number: write # for both: {key[:80]}")
        if re.search(r"#[.,]#", key):  # numberForm takes 1.0.0 and 1,234.5 as one number each
            problems.append(f"{code}:{n}: never found, a number with dots is one #: {key[:80]}")
        if "{}" in key and len(re.findall(r"[^\W\d_]", key)) < 3 and not key.startswith("["):  # addGap in menu/lang_gaps.h leaves it out
            problems.append(f"{code}:{n}: never found, a line with gaps needs three letters: {key[:80]}")
        if (key[:1], key[-1:]).count(" ") != (value[:1], value[-1:]).count(" "):
            problems.append(f"{code}:{n}: a space too many or missing at the start or end: {key[:80]}")
        if value.startswith("\\#"):
            problems.append(f"{code}:{n}: only the English side starts with \\#, the backslash would be shown: {line[:80]}")
        a, b = marks(key), marks(value)
        for what in a:
            if a[what] != b[what]:
                problems.append(f"{code}:{n}: {what} differs ({a[what]} and {b[what]}): {line[:110]}")

tables = {c: cov.Table(c, ROOT) for c in ("de", "es")}
texts = cov.collect()
report = []
for kind, floor in FLOOR.items():
    of = [t for t in texts if t.kind == kind and not t.text.startswith(FOR_THE_LOG)]
    if not of:
        problems.append(f"no texts of the kind {kind} found: tools/lang_coverage.py no longer reads the sources")
        continue
    for code, table in tables.items():
        missing = [t for t in of if cov.state(table, t.text) != "yes"]
        share = 1 - len(missing) / len(of)
        report.append(f"{kind} {code} {len(of) - len(missing)}/{len(of)}")
        if share < floor:
            problems.append(f"{code}: only {share:.1%} of the kind {kind} translated, {floor:.0%} wanted; for example:")
            problems += [f"    {t.file}:{t.line}: {t.text[:100]!r}" for t in missing[:12]]

for code, table in tables.items():  # every single text of these: found in English at a check, below the floors
    problems += [f"{code}: not translated: {t.file}:{t.line}: {t.text!r}" for t in texts if t.file.startswith(COMPLETE) and cov.state(table, t.text) != "yes"]

# The counting itself. It must see what a dialog draws, and count neither a piece of a sentence for itself nor the tables no player reads:
# otherwise a share says something about the tool and not about the languages.
snippet = """void drawNameDialog() { T("Dictionary: " + (name.empty() ? std::string("no entry") : name), 1, 2); T("Shown in the library.", 1, 2);
    notify("version " + own + (same ? ", like this menu" : std::string(", this menu is ") + other + ": copy the whole folder")); logLine("a line for the log"); }"""
reader = cov.Reader(False)
reader.walk(cov.tree(cov.tokens(snippet, False)), [])
counted = {t for _, path, arg, key, op, found in reader.found if cov.kind_cpp(path, arg, key, op, "x.inc") for t in found}
wanted = {"Dictionary: no entry", "Dictionary: {}", "Shown in the library.", "version {}, like this menu", "version {}, this menu is {}: copy the whole folder"}
if counted != wanted:
    problems.append(f"tools/lang_coverage.py counts wrongly: too many {sorted(counted - wanted)}, missing {sorted(wanted - counted)}")
# A piece that is empty sometimes is two texts: with it and without it. And what a ? asks is no text.
snippet = 'void f() { notify(name + " is there (" + n + " parts" + (bad ? ", " + bad + " refused" : ok ? "" : ", not copied") + "). Save"); }'
reader = cov.Reader(False)
reader.walk(cov.tree(cov.tokens(snippet, False)), [])
counted = {t for _, path, arg, key, op, found in reader.found if cov.kind_cpp(path, arg, key, op, "x.inc") for t in found}
wanted = {"{} is there ({} parts, {} refused). Save", "{} is there ({} parts, not copied). Save", "{} is there ({} parts). Save"}
if counted != wanted:
    problems.append(f"tools/lang_coverage.py counts wrongly: too many {sorted(counted - wanted)}, missing {sorted(wanted - counted)}")

# The buttons beside a catalogue are put into a list, or made first and put there later: their texts are drawn. Until 2026-12-24 nobody
# missed the translation of "SHOW ITEM ID" and six more of the clothing library, because texts in capitals count only where they are drawn.
snippet = """void f() { view.buttons.push_back({"SHOW ITEM ID", [] { show(); }}); vhui::CatalogButton add{labs ? "ADD TO WARDROBE [LAB]" : "WARDROBE: LABS OFF", nullptr};
    add.label = "CLICK AGAIN TO ADD"; other.push_back({"NOT A BUTTON", 1}); }"""
reader = cov.Reader(False)
reader.walk(cov.tree(cov.tokens(snippet, False)), [])
counted = {t for _, path, arg, key, op, found in reader.found if cov.kind_cpp(path, arg, key, op, "x.inc") == "drawn" for t in found}
wanted = {"SHOW ITEM ID", "ADD TO WARDROBE [LAB]", "WARDROBE: LABS OFF", "CLICK AGAIN TO ADD"}
if counted != wanted:
    problems.append(f"tools/lang_coverage.py counts the buttons of a catalogue wrongly: too many {sorted(counted - wanted)}, missing {sorted(wanted - counted)}")

# Why a booking was refused (menu/game/ledger.cpp): the reason comes behind the name of whoever asked, so each one has to be known behind each.
ledger = (ROOT / "menu" / "game" / "ledger.cpp").read_text(encoding="utf-8")
heads = {h for f in sorted((ROOT / "menu").rglob("*")) if f.suffix in (".cpp", ".inc", ".h") for h in re.findall(r'\b(?:open|headed|stopped|localInventory)\("([A-Z][^"]*)"', f.read_text(encoding="utf-8"))}
reasons = set(re.findall(r'\bno\([^;"]*"([^"]+)"', ledger)) | set(re.findall(r'Outcome::\w+, 0, "([^":]+)"', ledger)) | set(re.findall(r'\br\.text = "([^"]+)"', ledger)) | set(re.findall(r'\*k\w+ = "([^"]+)"', ledger)) | set(re.findall(r'\breturn "(a file [^"]+)"', ledger))
if len(heads) < 6 or len(reasons) < 20:
    problems.append(f"menu/game/ledger.cpp is no longer read: {len(heads)} names, {len(reasons)} reasons")
for reason in sorted(re.sub(r"%\w+", "C0000005", r) for r in reasons):
    for code, table in tables.items():
        unknown = [h for h in sorted(heads) if cov.state(table, f"{h}: {reason}") != "yes"]
        if unknown:
            problems.append(f"{code}: not translated behind {', '.join(unknown)}: {reason}")

# The same for a mod: the name of a page:status row is a label, what its function gives a value, and the text of string.format belongs to the call
# round it. Until 2026-12-23 none of these was seen: "Goal" and "Next names (1 of 2)" of Collector were English in every language.
snippet = """page:status("Goal", function() return waits == "reading" and "reading ..." or all == have and string.format("complete (%d)", all) or "-" end)
    page:action(string.format("Next names (%d of %d)", at, last), turn)
    vh.notify(string.format("Found: %s (%s %d of %d)", name, group, have, all)) once("wet", string.format("only for the log %d", 1))
    page:help(string.format("%s at %d %% interest", money(sum), rate)) page:status("Now", function() return name .. (far and string.format(", away %d m", far) or "") end)"""
reader = cov.Reader(True)
reader.walk(cov.tree(cov.tokens(snippet, True)), [])
counted = {(cov.kind_lua(path, arg, key, op, "body-feel/main.lua"), t) for _, path, arg, key, op, found in reader.found for t in found if cov.human(t, False)}
counted = {(k, t) for k, t in counted if k}
wanted = {("mod label", "Goal"), ("mod value", "reading ..."), ("mod value", "complete (#)"), ("mod label", "Next names (# of #)"), ("mod notification", "Found: {} ({} # of #)"),
          ("mod text", "$# at # % interest"), ("mod label", "Now"), ("mod value", "{}, away # m")}
if counted != wanted:
    problems.append(f"tools/lang_coverage.py counts a mod wrongly: too many {sorted(counted - wanted)}, missing {sorted(wanted - counted)}")
# What a sentence is put together from: a variable or a parameter that holds words, a function that gives some, a %s in the middle, a table that is
# asked at once, and what an answer to an event says. Until 2026-12-24 the pieces were counted for themselves and the sentence was not.
snippet = """local function tourEnd(sum) return sum > 0 and " - the tour brought $" .. sum or "" end
    local function done(why) vh.notify("Courier: " .. why .. tourEnd(5)) end
    done("too late") done(string.format("the parcel is at %d %%", 4))
    vh.on("bus", function(_, v) local note = v and " (with the right vehicle)" or "" vh.notify("Bus: end of the line" .. note) end)
    vh.notify(string.format("%s %s", name, ({"is with you", "stays"})[mode]))
    local tip = 4 vh.notify(string.format("Taxi: %s$%d", happy and "All right! " or "", tip))"""
reader = cov.Reader(True, (), cov.pieces_of(snippet))
reader.walk(cov.tree(cov.tokens(snippet, True)), [])
counted = {t for _, path, arg, key, op, found in reader.found for t in found if cov.kind_lua(path, arg, key, op, "courier/main.lua") == "mod notification"}
wanted = {"Courier: too late", "Courier: too late - the tour brought ${}", "Courier: the parcel is at # %", "Courier: the parcel is at # % - the tour brought ${}",
          "Bus: end of the line", "Bus: end of the line (with the right vehicle)", "{} is with you", "{} stays", "Taxi: $#", "Taxi: All right! $#"}
if counted != wanted:
    problems.append(f"tools/lang_coverage.py puts a sentence together wrongly: too many {sorted(counted - wanted)}, missing {sorted(wanted - counted)}")
# What a mod says out of the function of a key, what it collects in a list and says at the end, a word behind a value, words of one syllable in the
# columns a page shows, and the choices kept in a table of its own. Until 2026-12-24 none of these was counted, and "Buddy: heel" or "investments
# +$10" were English in every language.
snippet = """local MODES = {{"Polite", 1}, {"Rude", 2}} local NAMES = {"Alma"}
    page:key("Heel or stay", "F6", function() mode = "follow" vh.notify(name .. ": heel") end)
    local notes = {} notes[#notes + 1] = from .. " is late: $" .. fee .. " fee" mail("x")
    notes[#notes + 1] = string.format("investments %s$%d", sign, sum)
    vh.notify("Economy: day " .. #days .. (#notes > 0 and ". " .. table.concat(notes, ", ") or ""))
    add(p, {text = b.from, sub = b.what .. (late and ", late" or "")}) vh.dim(string.format("Sleeping %s ...", place))
    book(from .. ": $" .. sum .. " paid" .. (left > 0 and ", $" .. left .. " open" or ""))"""
reader = cov.Reader(True, (), cov.pieces_of(snippet))
reader.walk(cov.tree(cov.tokens(snippet, True)), [])
found = [(cov.kind_lua(path, arg, key, op, "pet/main.lua"), key, t) for _, path, arg, key, op, texts_ in reader.found for t in texts_]
counted = {t for kind, _, t in found if kind == "mod notification"}
wanted = {"{}: heel", "Economy: day #", "Economy: day #. {} is late: ${} fee", "Economy: day #. investments {}$#", "Sleeping {} ...", "{}: ${} paid, ${} open", "{}: ${} paid"}
if counted != wanted:
    problems.append(f"tools/lang_coverage.py counts the notices of a mod wrongly: too many {sorted(counted - wanted)}, missing {sorted(wanted - counted)}")
if ("mod text", "sub", "{}, late") not in found:
    problems.append("tools/lang_coverage.py does not count the word behind a value: {}, late")
# What is no text for a player stays out, and only that: a value something is compared with, an index, a list of ids, a reason for the log, the id of
# a prompt. The text beside each of them is counted, and so is what a function with a head says (say("not now") is looked up as "Work: not now").
snippet = """local function say(text) vh.notify("Work: " .. text) end
    say(phase == "waiting there" and "not now" or "come back later") say(cool["south gate"] and "the gate is shut" or "the gate is open")
    vh.notify("Rent for " .. days(n) .. ", " .. pct(share) .. " more")
    near.id = vh.prompt{id = "talk there", text = "Hold to talk"} local wanted = "sedan_a|coupe_b" """
reader = cov.Reader(True, (), cov.pieces_of(snippet), "work/main.lua")
reader.walk(cov.tree(cov.tokens(snippet, True)), [])
counted = {t for _, path, arg, key, op, found in reader.found if cov.kind_lua(path, arg, key, op, "work/main.lua") for t in found if cov.human(t, False)}
for text in ("not now", "come back later", "the gate is shut", "the gate is open", "Rent for # day, # % more", "Rent for # days, # % more", "Hold to talk"):
    if text not in counted:
        problems.append(f"tools/lang_coverage.py no longer counts {text!r}")
for text in ("waiting there", "south gate", "talk there", "sedan_a|coupe_b"):
    if text in counted:
        problems.append(f"tools/lang_coverage.py counts {text!r}, which no player reads")
if cov.behind(snippet) != {"say": "Work: "}:
    problems.append(f"tools/lang_coverage.py: a function with a head is read as {cov.behind(snippet)}")
# And in the mods themselves: the texts that were missed, by the file they stand in.
for file, kind, text in (("pet", "mod notification", "{}: heel"), ("better-life/parts/economy", "mod notification", "{}: ${} paid, ${} open"), ("better-life/parts/economy", "mod text", "{}, late"),
                         ("better-life/parts/economy", "mod notification", "Economy: day #. In $#, out $#, open bills $#. investments {}$#"),
                         ("better-life/parts/home", "mod notification", "Sleeping {} ..."), ("street-race", "mod notification", "RECORDING  # checkpoints"),
                         ("better-life/parts/route-arrows", "mod notification", "Route arrows: only near turns"), ("better-life/parts/city-traffic", "mod value", "Polite"), ("crew", "mod value", "Attack")):
    if not any(t.file == f"mods-builtin/scripts/{file}/main.lua" and t.kind == kind and t.text == text for t in texts):
        problems.append(f"tools/lang_coverage.py does not count {text!r} of {file} as {kind}")


# And whether a line fits is asked as the menu asks it (menu/lang.h). A table of its own, with the faults that were called translated.
class Own(cov.Table):
    def __init__(self, lines):
        self.lines = lines
        cov.read_table, before = lambda path: [(0, *line) for line in lines], cov.read_table
        try:
            super().__init__("de")
        finally:
            cov.read_table = before


own = Own([("{} is in use by another program", "{} wird benutzt"), ("needs VINCO #.#.# or newer", "braucht #.#.#"), ("needs Lua # or newer", "braucht Lua #"), ("is at your heel", "ist bei Fu\u00df"),
           ("Buddy", "Kumpel"), ("Shop: closed - all is gone", "Laden: zu"), ("{} to {}", "{} bis {}"), ("Lua mod {} waits: {}", "Lua-Mod {} wartet: {}"), ("{}, set {}", "{} setzt {}"), ("This way: {}, {}", "Hier: {}, {}"),
           ("Economy: day #, open bills $#. {}", "Economy: Tag #, offen $#. {}"), ("Clinic is late: ${} fee", "Klinik: ${}"), ("Friends", "Freunde"), ("{} did not come. Is SETTINGS > Labs ON?", "{} kam nicht. OPTIONEN > Labs AN?"),
           ("avg {} {}   top {} {}", "Schnitt {} {}   max {} {}"), ("Rights: {}.{}", "Rechte: {}.{}"), ("everything (no line in manifest.ini)", "alles"), ("Rights of the mod: {}. Last error: {}", "Rechte des Mods: {}. Letzter Fehler: {}"),
           ("Labs ON?", "Labs AN?"), ("Good day", "Guten Tag"), ("open bills $#", "offen $#"), ("you may drive again", "du darfst fahren")])
for text, answer in (("needs VINCO 2.0.0 or newer", ("no", None)), ("needs Lua 2.0.0 or newer", ("yes", "braucht Lua #")), (" is at your heel", ("no", None)), ("80 to 90", ("no", None)),
                     ("Lua mod {} waits: {} is in use by another program", ("yes", "Lua-Mod {} wartet: {}")), ("Buddy: {} is in use by another program", ("yes", "Kumpel: {} wird benutzt")),
                     ("Taxi: {} is in use by another program", ("part", "Taxi: {} wird benutzt")), ("Shop: closed - all is gone - $500", ("yes", "Laden: zu - $500")),
                     ("This way: {}, 1.2 km", ("yes", "Hier: {}, {}")),
                     # a unit alone, a gap that ends behind the first place, never inside a word, and a fault in the words of Lua
                     ("avg 45 kph   top 120 kph", ("yes", "Schnitt {} {}   max {} {}")), ("avg 45 more   top 120 less", ("no", None)),
                     ("Rights: everything (no line in manifest.ini).", ("yes", "Rechte: {}.{}")), ("Rights: nobody knows what is wrong with it.", ("no", None)),
                     ("Rights of the mod: Buddy. Last error: main.lua:226: attempt to compare number with nil", ("part", "Rechte des Mods: {}. Letzter Fehler: {}")),
                     # a piece of English in a gap is not translated, whatever stands round it; then the menu's order: first cut first, quotes, lists, sentences
                     ("Economy: day 3, open bills $5. investments {}$#", ("part", "Economy: Tag #, offen $#. {}")), ("Economy: day 3, open bills $5. {} is late: ${} fee", ("part", "Economy: Tag #, offen $#. {}")),
                     ("Friends: {} did not come. Is SETTINGS > Labs ON?", ("yes", "Freunde: {} kam nicht. OPTIONEN > Labs AN?")), ('Friends: "Good day"', ("yes", 'Freunde: "Guten Tag"')),
                     ("Clinic is late: ${} fee, you may drive again", ("yes", "Klinik: ${}, du darfst fahren")), ("Friends: open bills $42. Buddy: Good day", ("yes", "Freunde: offen $#. Kumpel: Guten Tag"))):
    said = cov.state(own, text), own.find(text)[0]
    if said != answer:
        problems.append(f"tools/lang_coverage.py says {said} of {text!r}, not {answer}")
if [t for t in texts if t.file == "menu/row_names.h" or (t.file == "menu/key_names.h" and t.text == t.text.upper() and not t.text.startswith("Num"))]:
    problems.append("tools/lang_coverage.py counts old labels of rows or the names of keys in files (TABLES)")

# The box of a choice shows VALUE characters (rdPartWidth, rdDrawStepper in menu/redesign_view.inc): a longer one is cut.
for code, table in tables.items():
    for t in {t.text: t for t in texts if t.kind == "value"}.values():
        shown = table.find(t.text)[0] or t.text
        if len(shown) > max(VALUE, len(t.text)):
            problems.append(f"{code}: too long for its box ({len(shown)} characters): {t.text!r} => {shown!r}")

# A list a mod draws itself has a box of its own: the longest line of the keys for furnishing stood out of it in German until 2026-12-31.
font = (ROOT / "menu" / "font_widths.h").read_text(encoding="utf-8")
ascii_, latin = ([int(n) for n in re.search(rf"{name}\[\d+\] = \{{(.*?)\}}", font, re.S)[1].split(",")] for name in ("kAdvAscii", "kAdvLatin"))
def wide(s, size):  # as a share of a 16:9 window; SIZE is one of its height
    return sum(ascii_[ord(c) - 32] if " " <= c <= "~" else latin[ord(c) - 160] if "\u00a0" <= c <= "\u00ff" else 200 for c in s) / 200 * size * 9 / 16
edit = (ROOT / "mods-builtin/scripts/better-life/parts/home/decor_edit.lua").read_text(encoding="utf-8")
keys = re.findall(r'\{"([^"]+)", "([^"]+)"\}', edit[edit.index("local HELP = "):edit.index("local function draw(now)")])
box = re.search(r"vh\.draw_rect\(([\d.]+), [\d.]+, ([\d.]+), 0\.026 \* #HELP", edit)
drawn = re.search(r"vh\.draw_text\(l\[1\], ([\d.]+), [^,]+, ([\d.]+),.*?vh\.draw_text\(tr\(l\[2\]\), ([\d.]+), [^,]+, ([\d.]+)", edit)
if len(keys) < 10 or not box or not drawn:
    problems.append("decor_edit.lua: the list of the keys is no longer read")
else:
    left, size, right, size2 = map(float, drawn.groups())
    end = float(box[1]) + float(box[2])
    for code, table in ({"en": None} | tables).items():
        said = lambda s: s if table is None else table.find(s)[0] or s
        problems += [f"{code}: decor_edit.lua: {said(k)!r} runs into the words beside it" for k, _ in keys if left + wide(said(k), size) > right - 0.002]
        problems += [f"{code}: decor_edit.lua: {said(t)!r} runs out of the box" for _, t in keys if right + wide(said(t), size2) > end - 0.004]

print("; ".join(report))
if problems:
    print("\n".join(problems))
    print(f"lang_test: FAIL ({len(problems)} lines)")
    sys.exit(1)
print("lang_test: PASS")
