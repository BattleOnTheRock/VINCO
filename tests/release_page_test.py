"""What docs/MODS.md, the release page in its three languages and their neighbours claim, against the source.

    python -I tests/release_page_test.py             origin, runs, names, dates, notice, tabs
    python -I tests/release_page_test.py --numbers   also counts again what the release page counts (tools/release_gate.py asks for it)
    python -I tests/release_page_test.py --fix       writes these numbers into the release page
    ... --mods <modtest.exe>                         runs the tests of the mods as well (about a minute) and compares, with --fix writes, their numbers

  origin     whoever the code of a mod names for an idea, a finding or a list stands in its block of docs/MODS.md, everybody named there
             stands in the last column of the release page, and what NOTICE.md lists under a licence of others is named with that licence
  runs       the column "Game run" is the newest run in the game, as the block says
  names      a row or tab the release page writes in *stars* is a text of the menu or of a mod
  models     nobody says "every weapon has its own model" while the list of the models says otherwise
  risky      docs/USING.md names every row the menu marks as risky
  rows       one number of rows on all pages; no heading of the source among the tabs; a confirmed row is not called unconfirmed
  tabs       nobody is sent to a tab that is only there with Mod library > Classic, unless the line says so
  dates      a release has one date
  homes      how many homes there are and what the cheapest and the dearest cost, from the list the mod reads (homes.txt); --fix writes these, too
  contents   how many models, names, places, pieces of clothing, 3D models and translated lines come with VINCØ, from the files themselves; --fix writes these, too
  notice     the release page ends with the notice about the licence, and tools/make_release.py puts it directly above the files, once
  draft      a page for the next version says {version} wherever its number belongs, and that it is a draft
Which page: while there are drafts for the next version (docs/releases/next.md, tools/next_release.py), these; else the one of the version in CMakeLists.txt.
Pages of versions that are out are history and stay as they were published.
"""
import contextlib
import importlib.util
import io
import pathlib
import re
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "mods-builtin" / "scripts"
MAIN_PAGES = ("README.md", "docs/README.de.md", "docs/README.es.md")
FULL = "https://github.com/BattleOnTheRock/VINCO/blob/main/"
NUMBER = ["no", "one", "two", "three", "four", "five"]

# Everybody the mods learned from: name on the pages -> how the code writes it, where that differs
# old names on purpose: the credit for ViceHook by Ethan Aldrich
PEOPLE = {**{name: re.escape(name) for name in (
    "Kerosene", "Riptide", "ViceTweaks", "Vice Living", "Homestead", "Savehouse Mod", "SH-Mod", "Sleep In Car", "GTA VI Landmarks Data", "Open GTA 6 Map", "Leonida Map Tracker",
    "gta6-load-where-saved", "leonida-live-map", "phone-kit", "HelpMe", "LPDFR", "VI-MP", "Los Santos RED", "Buddy Control", "Partner In Crime", "Pets V", "DogDog", "MyDog", "GunShot Wound 2",
    "Dynamic Body Damage System", "RealLifeDailyExpenses", "RealBank", "Better Traffic Laws", "PullMeOverRemade", "Valve", "Dark Future", "Kingdom Come: Deliverance II", "rage.tools", "DurtyFree", "FiveM")},
    "VISE": r"\bVISEs?\b", "ViceHook": r"ViceHook's|example mods of ViceHook|ViceHooks|de ViceHook", "Flash to pass": r"Flash to pass", "NativeDB": r"NativeDB",
    "hash database": r"hash[- ]database", "GTA V": r"GTA V(?!I)\b", "the older games": r"(?:service jobs in earlier GTA|GTA III)"}
# Texts in stars on the release page that are no text of today's menu, with the reason
NOT_TODAY = {"tyre grip": "the old name, the sentence says so", "ultra quality": "a setting of VODKA", "lauf im spiel": "the column of the table", "en el juego": "the column of the table",
             "apportieren": "a word of the page", "traer": "a word of the page"}
EVERY_MODEL = re.compile(r"every weapon[^.;\n]*\bmodel|jede Waffe[^.;\n]*\bModell|cada arma[^.;\n]*\bmodelo", re.I)


def read(name):
    return (ROOT / name).read_text(encoding="utf-8")


def load(path):
    spec = importlib.util.spec_from_file_location(pathlib.Path(path).stem, ROOT / path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def named(text):
    return {who for who, how in PEOPLE.items() if re.search(how, text, re.I if who == "Flash to pass" else 0)}


def blocks(text):
    """docs/MODS.md: name of the mod -> its block."""
    return {m[1].strip(): m[2] for m in re.finditer(r"(?m)^#{2,4} (.+)\n((?:(?!#{1,4} ).*\n?)*)", text)}


def ideas(block):
    m = re.search(r"\*\*Ideas and data:\*\* (.*)", block)
    return m[1] if m else ""


def table(text):
    """The rows of the mods on a release page: name -> (what it does, run, origin)."""
    return {m[1]: (m[2], m[3], m[4]) for m in re.finditer(r"(?m)^\| (?:🟢|🟡|🔴) \*\*(.+?)\*\*[^|]*\| (.*?) \| (.*?) \| (.*?) \|$", text)}


def mods():
    """Name of a mod -> its folder. The bundle's own files are those at its top."""
    out = {}
    for ini in [*SCRIPTS.glob("*/manifest.ini"), *SCRIPTS.glob("better-life/parts/*/manifest.ini")]:
        if ini.parent.name == "probe": continue  # of the test version only: no page for players names it
        out[re.search(r"(?m)^name *= *(.+?) *$", ini.read_text(encoding="utf-8-sig"))[1]] = ini.parent
    return out


def check_origin(block_of, code_of, notice, tables):
    """CODE_OF: name -> code of the mod. NOTICE: [(name of the mod, licence)]. TABLES: page -> table()."""
    out = []
    for name, code in code_of.items():
        said = ideas(block_of.get(name, ""))
        code = re.sub(r"\breplaces = \{[^}]*\}", "", code)  # the names of old mods of ours
        for who in sorted(named(code) - named(said) - {"GTA V", "the older games"}):  # code compares with GTA V, that is no origin
            out.append(f"docs/MODS.md, {name}: its code names {who}, the line *Ideas and data* does not")
    for name, licence in notice:
        for where, said in [("docs/MODS.md", ideas(block_of.get(name, "")))] + [(page, rows[name][2]) for page, rows in tables.items() if name in rows]:
            if licence not in said:
                out.append(f"{where}, {name}: NOTICE.md names a list of others under {licence}, this page does not")
    for page, rows in tables.items():
        for name, block in block_of.items():
            if name in rows:
                for who in sorted(named(ideas(block)) - named(rows[name][2])):
                    out.append(f"{page}, {name}: docs/MODS.md names {who}, the last column does not")
    return out


def in_notice(text, folder_of):
    """[(name of the mod, licence)] for every file of a mod in NOTICE.md, by the section it stands in."""
    out = set()
    by_folder = {f.relative_to(ROOT).as_posix() + "/": name for name, f in folder_of.items()}
    for section in re.split(r"(?m)^(?=#{2,3} )", text):
        licence = next((shown for link, shown in (("[MIT](", "MIT"), ("[CC BY 4.0](", "CC BY 4.0")) if link in section), None)
        for path in re.findall(r"`(mods-builtin/scripts/[^`]+)`", section):
            name = max((f for f in by_folder if path.startswith(f)), key=len, default=None)
            if licence and name:
                out.add((by_folder[name], licence))
    return sorted(out)


def check_runs(block_of, tables):
    out = []
    for page, rows in tables.items():
        for name, (_, run, _) in rows.items():
            said = block_of.get(name, "")
            m = (re.search(r"Its own test ran in the game[^:]*: (\d+) checks passed, (\d+|none) failed", said)
                 or re.search(r"(?:Complete|Short) run in the game[^:]*: (\d+) checks passed, (\d+|none) failed", said))
            wanted = f"{m[1]} / {m[2].replace('none', '0')}" if m else None
            if run != wanted and (wanted or re.match(r"\d", run)):
                out.append(f"{page}, {name}: {run} as the newest run, docs/MODS.md says {wanted or 'nothing about that run'}")
    return out


def check_names(page, text, known):
    text = re.sub(r"```.*?```", "", text, flags=re.S)
    parts = {part.strip() for m in re.finditer(r"(?<!\*)\*([^*\n]{2,80})\*(?!\*)", text) for part in re.sub(r"\[Lab\]", "", m[1]).split("›")}
    return [f"{page}: *{p}* is no text of the menu or of a mod" for p in sorted(parts) if p.casefold() not in NOT_TODAY and p.casefold() not in known]


def own_models(weapons):
    """True when every line of tools/studio_models/weapons.tsv has a model nobody else has, and nothing borrowed."""
    rows = [line.split("\t") for line in weapons.splitlines() if line and not line.startswith("#")][1:]
    models = [(r[3], tuple(r[4:7])) for r in rows]
    return bool(rows) and len(set(models)) == len(models) and not any(re.search(r"borrowed|stands in", cell) for r in rows for cell in r) and all(r[3] != "-" for r in rows)


def stable_rows(features):
    return {m[1].split(" › ")[-1] if " › " in m[1] else m[1] for m in re.finditer(r"(?m)^\| (.+?) \| [\w ]+ \| Stable\b", features)}


def check_rows(features, texts, issues):
    total = re.search(r"Rows listed: (\d+)\.", features)[1]
    out = [f"docs/FEATURES.md: a name of the source as a heading: {h}" for h in re.findall(r"(?m)^#+ (\w+_P)\s*$", features)]
    for page in MAIN_PAGES:
        rows = [int(n) for n in re.findall(r"(?m)^\| \[\*\*[A-Z]+\*\*\]\([^)]*\) \| (\d+) \|", texts[page])]
        if sum(rows) != int(total):
            out.append(f"{page}: the table of the groups adds up to {sum(rows)} rows, docs/FEATURES.md lists {total}")
    for page in ("docs/wiki/Home.md", "docs/wiki/Feature-maturity.md"):
        numbers = {int(n) for n in re.findall(r"(\d+) menu rows|Maturity of the (\d+) rows", texts[page]) for n in n if n}
        if page.endswith("maturity.md"):
            numbers = {sum(int(n) for n in re.findall(r"(?m)^\| \*\*.*\| (\d+) \|$", texts[page]))}
        if numbers != {int(total)}:
            out.append(f"{page}: {sorted(numbers)} rows, docs/FEATURES.md lists {total}")
    open_ones = " ".join(re.search(r"(?m)^## Not yet confirmed in game\n+((?:.+\n)+)", issues)[1].split()).casefold()
    out += [f"docs/KNOWN-ISSUES.md: calls {row} not yet confirmed, docs/FEATURES.md says Stable" for row in sorted(stable_rows(features)) if len(row.split()) > 1 and row.casefold() in open_ones]
    return out


# How docs/USING.md speaks of a risky row: what stands in its caption -> the words of the page
RISKY = {"Food and drinks": "topping up food and drinks", "Become the": "becoming somebody else", "Hulk form": "the hulk form", "Character replacer": "character replacer",
         "Unlock the uniform pieces": "unlocking the uniform pieces", "Police look on this car": "*Police look on this car*", "Police car to keep": "*Police car to keep*",
         "Register as personal vehicle": "registering a personal vehicle", "Make this police car mine": "*Make this police car mine*", "All garages: 10 spots": "10 spots",
         "Garage: copy": "copy", "Garage: remove": "remove", "Interior set": "interior sets", "Reveal the whole map": "map reveal", "Add cash to wallet": "wallet",
         "Deposit to bank": "bank", "Fit without the kit check": "without the kit check", "Set relationship": "relationships", "Set Jason criminal": "story status",
         "Set Lucia criminal": "story status", "Hold both criminal": "story status", "Freeze mission timers": "mission timers", "Force mission fail": "mission fail",
         "Freeze world AI": "*Freeze world AI*", "Civil war": "*Civil war*"}


def check_risky(code, page):
    """Every row the menu marks as risky stands in the full list of docs/USING.md."""
    captions = re.findall(r'\brisky\((?:lab\(|confirmed\()*\w+\("((?:[^"\\]|\\.)*)"', code)
    listed = re.search(r"are marked \*\*risky\*\*: (.+?)\. A risky row", " ".join(page.split()))
    words = {caption: next((said for start, said in RISKY.items() if caption.startswith(start)), None) for caption in captions}
    if not captions or not listed:
        return ["docs/USING.md: the test does not find the risky rows any more"]
    return [f"docs/USING.md: does not name the risky row {caption!r}" + ("" if said else " (and RISKY of this test does not know it)") for caption, said in words.items() if not said or said not in listed[1]]


def check_tabs(texts):
    """The tabs Built-in and Lua scripts are there with Mod library > Classic only. The old galleries show old menus."""
    return [f"{page}:{n}: {m[0]} is not there in a new installation, it has MODS › Library" for page, text in texts.items() for n, line in enumerate(text.splitlines(), 1)
            if not line.startswith("<tr") and "Classic" not in line for m in [re.search(r"MODS (?:›|>) (?:Built-in|Lua scripts)", line)] if m]


HOMES = "mods-builtin/scripts/better-life/parts/home/homes.txt"
# What the cheapest and the dearest home cost, in the words of these pages. "Room" and "villa" are the kinds in homes.txt
HOMES_PRICES = {"en": (r"homes from a room for \$([\d,]+) to a villa for", r"to a villa for \$([\d,]+)"), "de": (r"vom Zimmer für ([\d.]+) \$ bis zur Villa für", r"bis zur Villa für ([\d.]+) \$"),
                "es": (r"desde una habitación por ([\d ]+) \$ hasta una villa por", r"hasta una villa por ([\d ]+) \$")}
HOMES_COUNT = r"(?<![\d.,])(\d+) (?:homes\b|Wohnungen und Häuser|viviendas)"


def check_homes(texts, listed, priced):
    """[faults], and {page: the text with the right numbers}. TEXTS: pages that may say how many homes there are, PRICED: page -> language where the prices stand, LISTED: homes.txt."""
    def cost(row):  # as the agency asks: a home that needs work costs 60 %, rounded (estate.lua: price)
        full = int(row[8])
        step = 1000 if full * 0.6 >= 100000 else 100 if full * 0.6 >= 10000 else 50
        return int(full * 0.6 / step + 0.5) * step if "worn" in row[10:] else full
    rows = sorted((cost(r), r[1]) for r in (line.split("|") for line in listed.splitlines() if line.strip() and not line.startswith("#")))
    ends = [rows[0][0], rows[-1][0]]
    out, right = [], {}
    if (rows[0][1], rows[-1][1]) != ("room", "villa"):
        out.append(f"homes.txt: the cheapest home is a {rows[0][1]}, the dearest a {rows[-1][1]}; {', '.join(priced)} speak of a room and a villa. Change the words there and HOMES_PRICES of this test")
    money = {"en": [f"{n:,}" for n in ends], "de": [f"{n:,}".replace(",", ".") for n in ends], "es": [f"{n:,}".replace(",", " ") if n > 9999 else str(n) for n in ends]}
    for page, text in texts.items():
        sentences = [(HOMES_COUNT, len(rows))]
        if page in priced:
            sentences += zip(HOMES_PRICES[priced[page]], money[priced[page]])
            out += [f"{page}: names the homes in words this test does not know, it looks for: {pattern}" for pattern, _ in sentences if not re.search(pattern, text)]
        wrong, right[page] = written(page, text, sentences)
        out += wrong
    return out, right


# What comes with VINCO, in the words of the pages: (what is counted, patterns). A number in another way of writing (3,234 3.234 3 234 3234) is the same number.
AMOUNT = r"(?<![\d.,])(\d{1,3}(?:[., ]\d{3})+|\d+)"
CONTENTS = [
    ("models", [AMOUNT + r" (?:models (?:with their spawn keys|of the base library)|Modelle mit ihren|modelos con sus)"]),
    ("vehicle", [AMOUNT + r" (?:vehicles|Fahrzeuge|vehículos), \d+ (?:people|Personen|personas)", r"(?m)^\| (?:Vehicles|Fahrzeuge|Vehículos) \| " + AMOUNT]),
    ("ped", [AMOUNT + r" (?:people|Personen|personas), \d+ (?:animals|Tiere|animales)", r"(?m)^\| (?:People|Personen|Personas) \| " + AMOUNT]),
    ("animal", [AMOUNT + r" (?:animals|Tiere|animales) (?:and|und|y) \d", r"(?m)^\| (?:Animals|Tiere|Animales) \| " + AMOUNT]),
    ("object", [AMOUNT + r" (?:props that|props with|Objekte, die|objetos vistos)", r"(?m)^\| (?:Props|Objekte|Objetos) \| " + AMOUNT]),
    ("clothes", [AMOUNT + r" (?:pieces of clothing|Kleidungsstücke)", r"(?<!más de )" + AMOUNT + r" prendas"]),
    ("names", [AMOUNT + r" (?:names|Namen|nombres)(?:\*\*:| of towns| in English| von Städten| de ciudades)"]),
    ("places", [AMOUNT + r" (?:real places|echte Orte|lugares reales)(?:\*\*)? (?:in|de) \d"]),
    ("kinds", [r"(?:places|Orte|reales)(?:\*\*)? (?:in|de) " + AMOUNT + r" (?:kinds|Arten|tipos)"]),
    ("3D vehicles", [AMOUNT + r" (?:vehicles and|Fahrzeuge und|vehículos y) \d+ (?:weapons|Waffen|armas)"]),
    ("3D weapons", [r"\d (?:vehicles and|Fahrzeuge und|vehículos y) " + AMOUNT + r" (?:weapons|Waffen|armas)"]),
    ("lines", [r"(?:More than|mehr als|Más de) " + AMOUNT + r" (?:lines|Zeilen|líneas)"]),
]
SEPARATOR = {"en": ",", "de": ".", "es": " "}


def contents():
    """{what: how many}, counted in the files that come with VINCO."""
    def rows(name):
        return [line for line in read(name).splitlines() if line.strip() and not line.startswith("#")]
    base = [line.split("\t")[0] for line in rows("VINCO_BaseCatalog.tsv")]
    places = [line.split("|")[0] for line in rows("mods-builtin/scripts/better-life/parts/map-markers/places.txt")]
    head = read("studio/data/studio_parts.inc")[:2000]  # the list our studios draw from says at its top what is in it
    drawn = {what: int(re.search(rf"\b(\d+) {word}[,.]", head)[1]) for what, word in (("3D vehicles", "vehicles"), ("3D weapons", "weapons"))}
    return {"models": len(base), **{kind: base.count(kind) for kind in ("vehicle", "ped", "animal", "object")}, "clothes": len(rows("VINCO_Clothing.tsv")),
            "names": sum(len(rows(p.relative_to(ROOT).as_posix())) - 1 for p in sorted((ROOT / "mapnames").glob("*.tsv"))),  # without the heads of the columns
             "places": len(places), "kinds": len(set(places)), **drawn, "lines": min(len(rows("lang/de.txt")), len(rows("lang/es.txt")))}


def check_contents(texts, counts, complete=()):
    """[faults], and {page: the text with the right numbers}. TEXTS: page -> (language, text). "More than" may lag behind by less than 500 and never be too much.
    COMPLETE: the pages that name every one of these numbers."""
    out, right = [], {}
    for page, (lang, text) in texts.items():
        found = sorted(((m.start(1), m.end(1), what, " ".join(m[0].split())) for what, patterns in CONTENTS for pattern in patterns for m in re.finditer(pattern, text)), reverse=True)
        for begin, end, what, line in found:
            said, wanted = int(re.sub(r"\D", "", text[begin:end])), counts[what]
            if what == "lines":
                if said <= wanted < said + 500:
                    continue
                wanted -= wanted % 100
            if said != wanted:
                gap = re.sub(r"\d", "", text[begin:end])[:1] or ("" if lang == "es" and wanted < 10000 else SEPARATOR[lang])
                out.append(f"{page}: {line!r}: it is {wanted} ({what}). python -I tests/release_page_test.py --fix writes it")
                text = text[:begin] + f"{wanted:,}".replace(",", gap) + text[end:]
        if page in complete:
            out += [f"{page}: says nothing about this number, or in words this test does not know: {what}" for what in counts if what not in {f[2] for f in found}]
        right[page] = text
    return out, right


def check_dates(roadmap, changelog, menu):
    out = []
    for version, day in re.findall(r"\*\*Release (\d+\.\d+\.\d+) \((\d{4}-\d\d-\d\d)\)\*\*", roadmap):
        for where, m in (("CHANGELOG.md", re.search(rf"\*\*(\d{{4}}-\d\d-\d\d)\*\* – \*\*Release {re.escape(version)}\*\*", changelog)), ("the menu", re.search(rf'"(\d{{4}}-\d\d-\d\d)  Release {re.escape(version)}"', menu))):
            if m and m[1] != day:
                out.append(f"ROADMAP.md: release {version} on {day}, {where} says {m[1]}")
    return out


def notice_of(lang):
    """The words of the main page, with full addresses: the text of a release stands outside of the repository."""
    return re.sub(r"\]\((?:\.\./)?(LICENSE)", rf"]({FULL}\1", load("tests/page_links_test.py").NOTICE[lang])


def check_notice(pages):
    """PAGES: language -> (name, text)."""
    out = [f"{name}: does not end with the notice about the licence, or its words differ" for lang, (name, text) in pages.items() if not text.endswith("\n\n" + notice_of(lang)) or text.count(notice_of(lang)) != 1]
    maker = load("tools/make_release.py")
    if maker.NOTICE_TEXT.format(repo=maker.REPO) != notice_of("en"):
        return out + ["tools/make_release.py: NOTICE_TEXT has other words than the main page"]
    for what, text, page in (("a page with the notice", "a\n\n" + notice_of("en") + "\n## Checksums\nb\n", "1.md"), ("a text without a page", "a\n\n## Checksums\nb\n", "")):
        made = maker.notes_with_notice(text, page)
        if made.count(notice_of("en")) != 1 or not made.endswith("b\n\n" + notice_of("en")):
            out.append(f"tools/make_release.py: {what}: the notice does not stand directly above the files, once")
    try:
        with contextlib.redirect_stderr(io.StringIO()):
            maker.notes_with_notice("a page without it\n", "1.md")
        out.append("tools/make_release.py: takes a release page without the notice")
    except SystemExit:
        pass
    return out


# ---- the numbers of the release page

def answer(tool, pattern):
    run = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tools" / tool), "--check"], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    m = re.search(pattern, run.stdout)
    if not m:
        sys.exit(f"release_page_test: tools/{tool} --check gives no number: {run.stdout[-300:]}{run.stderr[-300:]}")
    return int(m[1])


def test_programs():
    """The test programs of a build: every vinco_test, each name once, without the tools and the DLLs for tests."""
    files = [ROOT / "CMakeLists.txt", ROOT / "studio" / "targets.cmake", *sorted((ROOT / "tests" / "cmake").glob("*.cmake"))]
    calls = {}
    for m in re.finditer(r"(?m)^\s*vinco_test\((\w+)((?:[^()]|\([^()]*\))*)\)", "\n".join(f.read_text(encoding="utf-8") for f in files if f.exists())):
        calls.setdefault(m[1], m[2])
    return sum("NOT_A_TEST" not in more and "SHARED" not in more for more in calls.values())


def counted():
    """(line of the table "In numbers", number), and what the running text says: [(pattern, number)]."""
    rows, stable, lab, risky = map(int, re.search(r"Rows listed: (\d+)\. Stable: (\d+)\. Lab: (\d+)\. Risky: (\d+)", read("docs/FEATURES.md")).groups())
    api, natives = answer("lua_api.py", r"\((\d+) functions"), answer("used_natives.py", r"- (\d+) natives")
    bar = len(re.findall(r'\{[A-Z]+_P, "', read("menu/mini_bar.inc")))
    lines = {0: rows, 1: stable, 2: lab, 3: risky, 4: bar, 6: api, 7: natives, 8: test_programs()}
    return lines, [(r"\*\*: (\d+) (?:rows for|Zeilen für|filas para)", rows), (r"\bAPI[^.\n]{0,20} (\d+) (?:functions|Funktionen|funciones)\b", api),
                   (r"\*\* (\d+) (?:documented Lua|beschriebene Lua|funciones de Lua)", api), (r"(?m)^\d+ [^.\n]*0\.9\.0, [^\d\n]*(\d+)", api)]


def mod_checks(said):
    """[(pattern, number)] for the last line of modtest: checks passed, checks only the game can answer."""
    m = re.search(r"modtest: PASS - (\d+) mods and parts, (\d+) pass, 0 fail, .*?(\d+) only in the game", said)
    if not m:
        sys.exit("release_page_test: modtest did not pass: " + said[-300:])
    mods, passed, game = map(int, m.groups())
    return [(r"([\d,]+) (?:checks )?passed, 0 failed, \d+ can only", f"{passed:,}"), (r"([\d.]+) bestanden, 0 durchgefallen, \d+ kann nur", f"{passed:,}".replace(",", ".")),
            (r"(\d[\d., ]*) superadas, 0 fallidas, \d+ que solo", f"{passed:,}".replace(",", " " if passed > 9999 else "")), (r"0 (?:failed|durchgefallen|fallidas), (\d+) (?:can only|kann nur|que solo)", str(game)),
            (r"0 (?:failed|durchgefallen|fallidas), \d+ [^.(\n]*\((\d+) mods", str(mods)), (r"0 durchgefallen, \d+ [^.(\n]*\((\d+) Mods", str(mods))]


def written(page, text, sentences):
    """[faults], and the text with the right numbers: every sentence of the list, wherever it stands."""
    out = []
    for begin, end, wanted, line in sorted(((m.start(1), m.end(1), str(number), m[0]) for pattern, number in sentences for m in re.finditer(pattern, text)), reverse=True):
        if text[begin:end] != wanted:
            out.append(f"{page}: {' '.join(line.split())!r}: it is {wanted}. python -I tests/release_page_test.py --fix writes it")
            text = text[:begin] + wanted + text[end:]
    return out, text


def check_numbers(page, text, numbers):
    """[faults], and the text with the right numbers."""
    lines, sentences = numbers
    out, places = [], []
    head = re.search(r"(?m)^\| \| 0\.9\.0 \|.*\n\|[-:| ]+\|\n((?:\|.*\n)+)", text)
    if not head:
        return [f"{page}: no table with the numbers"], text
    rows = list(re.finditer(r"(?m)^\|.*\| \*\*([^*|]+)\*\* \|$", head[1]))
    for i, wanted in lines.items():
        m = rows[i]
        places.append((head.start(1) + m.start(1), head.start(1) + m.end(1), str(wanted), m[0]))
    for begin, end, wanted, line in sorted(places, reverse=True):
        if text[begin:end] != wanted:
            out.append(f"{page}: {' '.join(line.split())!r}: it is {wanted}. python -I tests/release_page_test.py --fix writes it")
            text = text[:begin] + wanted + text[end:]
    more, text = written(page, text, sentences)
    return out + more, text


def the_pages(version, there, drafts):
    """({language: name of the page}, the version the pages are of). THERE(name): whether the file exists. DRAFTS: language -> name, from tools/next_release.py."""
    if drafts:
        return dict(drafts), "next"
    pages = {lang: f"docs/releases/{version}{'' if lang == 'en' else '.' + lang}.md" for lang in ("en", "de", "es")}
    return (pages if there(pages["en"]) else {}), version


# ---- each check finds what it is there for

def self_test():
    block = {"Needs": "- **State:** Complete run in the game on 1: 8 checks passed, none failed.\n- **Ideas and data:** Own work, with lists of Kerosene (MIT).\n"}
    row = "| 🟢 **Needs** `[0.9.0]` ● | Hunger | {} | {} |"
    good, bare = {"p": table(row.format("8 / 0", "own work; lists of Kerosene (MIT)"))}, {"p": table(row.format("8 / 0", "own work"))}
    single = blocks("## Needs\ntext\n- **Ideas and data:** Own work.\n### Next\n")
    homes = "# id|kind\na|room|A|0|0|0|20|1|1500|X|worn\nb|villa|B|0|0|0|300|7|20000|X\n"
    counts = {"models": 3234, "vehicle": 303, "ped": 958, "animal": 177, "object": 1796, "clothes": 4831, "names": 726, "places": 2384, "kinds": 46, "3D vehicles": 327, "3D weapons": 114, "lines": 12376}
    others = {**{k: v + 7 for k, v in counts.items()}, "lines": 13151}
    english = ("**3,234 models with their spawn keys**\n303 vehicles, 958 people, 177 animals and 1,796 props that were seen\n4,831 pieces of clothing\n**726 names**: towns\n**2,384 real places** in 46 kinds\n"
               "327 vehicles and 114 weapons\nMore than 12,300 lines each\n| Vehicles | 303 |\n| People | 958 |\n")
    german = ("3.234 Modelle mit ihren\n303 Fahrzeuge, 958 Personen, 177 Tiere und 1.796 Objekte, die\n4.831 Kleidungsstücke\n726 Namen von Städten\n**2.384 echte Orte in 46 Arten**\n327 Fahrzeuge und 114 Waffen\n"
              "Je mehr als 12.300 Zeilen\n| Fahrzeuge | 303 |\n| Tiere | 177 |\n")
    spanish = ("3.234 modelos con sus\n303 vehículos, 958 personas, 177 animales y 1.796 objetos vistos\n4831 prendas\n726 nombres de ciudades\n**2384 lugares reales** de 46 tipos\n327 vehículos y 114 armas\n"
               "Más de 12 300 líneas\n| Personas | 958 |\n| Objetos | 1.796 |\n")
    weapons = "# x\nid\tname\thow\troot\tv\tw\tm\tnote\n1\tA\tfamily\ta_hi\t\t\t\t{}\n2\tB\tfamily\t{}\t\t\t\t\n"
    out_now, drafts = {"docs/releases/1.0.0.md"}, {"en": "docs/releases/next.md", "de": "docs/releases/next.de.md", "es": "docs/releases/next.es.md"}
    draft = ("# VINCØ {version}\n[de](https://x/docs/releases/next.de.md) [1.0.0](https://x/docs/releases/1.0.0.md)\n\n<!-- draft:start -->\n> a draft\n<!-- draft:end -->\n\n"
             "[new](https://x/docs/releases/next.md#new) in {version}\n")
    ready = "# VINCØ 1.2.0\n[de](https://x/docs/releases/1.2.0.de.md) [1.0.0](https://x/docs/releases/1.0.0.md)\n\n[new](https://x/docs/releases/1.2.0.md#new) in 1.2.0\n"
    upcoming = load("tools/next_release.py")
    cases = [
        ("the page of the version, no drafts", [1] * (the_pages("1.0.0", out_now.__contains__, {}) == ({"en": "docs/releases/1.0.0.md", "de": "docs/releases/1.0.0.de.md", "es": "docs/releases/1.0.0.es.md"}, "1.0.0")), 1),
        ("drafts come before the page that is out", [1] * (the_pages("1.0.0", out_now.__contains__, drafts) == (drafts, "next")), 1),
        ("no page at all", the_pages("1.2.0", out_now.__contains__, {})[0], 0),
        ("a good draft", upcoming.faults({"next.md": draft}), 0),
        ("a draft with the working name, without its note", upcoming.faults({"next.md": f"# VINCØ {{version}}\nnew in {upcoming.WORKING_NAME}\n"}), 2),
        ("a draft with a wrong place for the name", upcoming.faults({"next.md": draft.replace("in {version}", "in {next_version}")}), 1),
        ("a draft without the name in its title", upcoming.faults({"next.md": draft.replace("# VINCØ {version}", "# VINCØ")}), 1),
        ("the page out of a draft", [1] * (upcoming.published(draft, "1.2.0") == ready), 1),
        ("a good origin", check_origin(block, {"Needs": "-- a finding of Kerosene"}, [("Needs", "MIT")], good), 0),
        ("the code names somebody the page does not", check_origin(single, {"Needs": "-- a finding of Kerosene"}, [], {}), 1),
        ("a list of NOTICE.md the pages do not name", check_origin(single, {}, [("Needs", "MIT")], bare), 2),
        ("a name only on one page", check_origin(block, {}, [], bare), 1),
        ("a good run", check_runs(block, good), 0),
        ("a run with another number", check_runs(block, {"p": table(row.format("7 / 0", "x"))}), 1),
        ("a run that was another one", check_runs({"Needs": "Third automatic run in the game: 8 checks passed, none failed"}, good), 1),
        ("a newer run that the page does not have", check_runs({"Needs": block["Needs"] + "Its own test ran in the game on 2: 9 checks passed, 1 failed."}, good), 1),
        ("a run left out", check_runs(block, {"p": table(row.format("–", "x"))}), 1),
        ("names", check_names("p", "*Fog* and *Map › No fog* **bold** *Tyre grip*", "map fog"), 1),
        ("models of their own", [1] * own_models(weapons.format("", "b_hi")), 1),
        ("a shared model", [1] * own_models(weapons.format("", "a_hi")), 0),
        ("a borrowed part", [1] * own_models(weapons.format("magazine borrowed by look", "b_hi")), 0),
        ("tabs", check_tabs({"p": "MODS › Built-in\nMODS › Library\n<tr>MODS › Lua scripts\nClassic: MODS › Built-in\nMODS > Lua scripts"}), 2),
        ("risky rows", check_risky('risky(lab(onOff("Civil war", &x)), risky(confirmed(buttonFor("Deposit to bank", f)), risky(buttonFor("New", f))', "are marked **risky**: money (bank)\nand more. A risky row"), 2),
        ("dates", check_dates("**Release 1.0.0 (2026-01-02)** **Release 0.9.0 (2026-01-01)**", "- **2026-01-03** – **Release 1.0.0**: x", '"2026-01-03  Release 1.0.0"'), 2),
        ("numbers", check_numbers("p", "| | 0.9.0 | 1 |\n|---|---:|---:|\n| Rows | 1 | **5** |\n", ({0: 6}, []))[0], 1),
        ("checks of the mods", written("p", "**5,167 passed, 0 failed, 60 can only be answered by the game (51 mods and parts)", mod_checks("modtest: PASS - 52 mods and parts, 5168 pass, 0 fail, 1 to look at, 60 only in the game"))[0], 2),
        ("checks of the mods in Spanish", written("p", "**10.10250 superadas, 0 fallidas, 77 que solo puede responder el juego (70 mods y partes)", mod_checks("modtest: PASS - 70 mods and parts, 10250 pass, 0 fail, 1 to look at, 77 only in the game"))[0], 1),
        ("checks of the mods in Spanish, right", written("p", "**10 250 superadas, 0 fallidas, 77 que solo puede responder el juego (70 mods y partes)", mod_checks("modtest: PASS - 70 mods and parts, 10250 pass, 0 fail, 1 to look at, 77 only in the game"))[0], 0),
        ("homes", check_homes({"p": "2 homes from a room for $900 to a villa for $20,000.", "q": "Wohnen: 2 Wohnungen und Häuser"}, homes, {"p": "en"})[0], 0),
        ("homes with other prices", check_homes({"p": "3 homes from a room for $1,000 to a villa for $20,500."}, homes, {"p": "en"})[0], 3),
        ("homes, German and Spanish", check_homes({"p": "2 Wohnungen und Häuser, vom Zimmer für 1.500 $ bis zur Villa für 20.000 $", "q": "2 viviendas, desde una habitación por 900 $ hasta una villa por 20 100 $"}, homes, {"p": "de", "q": "es"})[0], 2),
        ("homes in other words", check_homes({"p": "2 homes from $900 to $20,000"}, homes, {"p": "en"})[0], 2),
        *((f"contents, {what}", check_contents({"p": (lang, text)}, {**counts, **new}, ["p"])[0], n) for what, lang, text, new, n in (
            ("English", "en", english, {}, 0), ("German", "de", german, {}, 0), ("Spanish", "es", spanish, {}, 0), ("a number too high in each", "en", english, {k: v - 1 for k, v in counts.items()}, 13),
            ("German with others", "de", german, {k: v + 7 for k, v in counts.items()}, 13), ("Spanish with others", "es", spanish, {k: v + 7 for k, v in counts.items()}, 13),
            ("translated lines, 500 behind", "en", english, {"lines": 12800}, 1), ("translated lines, a little behind", "de", german, {"lines": 12799}, 0), ("translated lines, too many said", "es", spanish, {"lines": 12299}, 1),
            ("a number left out", "en", english.replace("More than", "About"), {}, 1), ("another word", "de", german.replace("echte Orte", "Orte"), {}, 1))),
        ("contents written", [k for k, lang, text in (("en", "en", english), ("de", "de", german), ("es", "es", spanish)) if check_contents(
            {"p": (lang, check_contents({"p": (lang, text)}, others)[1]["p"])}, others, ["p"])[0]], 0),
        ("contents, the way of writing", [1] * ("13 100 líneas" in check_contents({"p": ("es", spanish)}, others)[1]["p"] and "3.241 modelos" in check_contents({"p": ("es", spanish)}, others)[1]["p"]), 1),
        ("the cheapest home is no room", check_homes({}, homes.replace("|room|", "|flat|"), {})[0], 1),
    ]
    return [f"self test, {what}: {got}" for what, got, wanted in cases if len(got) != wanted], len(cases)


def main():
    faults, cases = self_test()
    version = re.search(r"(?m)^project\(VINCO VERSION (\d+\.\d+\.\d+)", read("CMakeLists.txt"))[1]
    upcoming = load("tools/next_release.py")
    names, version = the_pages(version, lambda name: (ROOT / name).exists(), upcoming.there())
    pages = {lang: (name, read(name)) for lang, name in names.items()}
    if version == "next":
        faults += upcoming.faults({name: text for name, text in pages.values()})
    block_of, folder_of = blocks(read("docs/MODS.md")), mods()
    # The bundle's own files. Its main.lua knows the parts by name and is not theirs
    code_of = {name: "\n".join(re.sub(r"(?m)^[a-z]+\|-?[\d.]+\|.*$", "", f.read_text(encoding="utf-8")) for f in sorted(folder.glob("*")) if f.suffix in (".lua", ".txt") and f.name not in ("test.lua", "guide.txt")) for name, folder in folder_of.items()}
    tables = {name: table(text) for name, text in pages.values()}
    if len(code_of) < 50 or any(len(rows) < 50 for rows in tables.values()):
        faults.append(f"the test cannot read the mods any more: {len(code_of)}, {[len(r) for r in tables.values()]}")
    faults += check_origin(block_of, code_of, in_notice(read("NOTICE.md"), folder_of), tables) + check_runs(block_of, tables)
    faults += [f"docs/MODS.md, {name}: it only reads, and it changes something" for name, b in block_of.items() if re.search(r"\bit only reads\b", b) and re.search(r"\brows change\b", b)]
    code = "\n".join(p.read_text(encoding="utf-8", errors="replace") for d in ("menu", "mods-builtin", "studio") for p in sorted((ROOT / d).rglob("*")) if p.suffix in (".inc", ".cpp", ".h", ".lua", ".ini", ".txt") and "data" not in p.parts)
    known = " ".join(re.sub(r'(?<!\\)"[ \t\r\n]+"', "", code).split()).casefold()
    alone = own_models(read("tools/studio_models/weapons.tsv"))
    for lang, (name, text) in pages.items():       # a page may name a row as the menu shows it in that language
        shown = ROOT / "lang" / f"{lang}.txt"
        faults += check_names(name, text, known + ("\n" + shown.read_text(encoding="utf-8").casefold() if shown.exists() else ""))
        faults += [f"{name}: {m[0]!r}: tools/studio_models/weapons.tsv says otherwise" for m in EVERY_MODEL.finditer(text) if not alone]
    texts = {name: read(name) for name in (*MAIN_PAGES, "docs/wiki/Home.md", "docs/wiki/Feature-maturity.md")}
    faults += check_rows(read("docs/FEATURES.md"), texts, read("docs/KNOWN-ISSUES.md"))
    own = [*load("tests/page_links_test.py").OWN_PAGES, "docs/MODS.md", "docs/lua-api.md", "docs/mod-tests.md", *(p.relative_to(ROOT).as_posix() for d in ("docs/wiki", "specs") for p in sorted((ROOT / d).glob("*")) if p.suffix in (".md", ".toml"))]
    faults += check_risky("\n".join(p.read_text(encoding="utf-8") for p in sorted((ROOT / "menu").rglob("*")) if p.suffix in (".cpp", ".inc")), read("docs/USING.md"))
    faults += check_tabs({name: read(name) for name in own})
    faults += check_dates(read("ROADMAP.md"), read("CHANGELOG.md"), read("menu/menu.cpp"))
    faults += check_notice(pages)
    fix = "--fix" in sys.argv[1:]
    priced = {name: lang for lang, name in names.items()}
    wrong, right = check_homes({name: read(name) for name in dict.fromkeys([*(n for n in own if not n.startswith("docs/releases/")), "docs/MOD-PLANS.md", *priced])}, read(HOMES), priced)
    if fix:
        for name, text in right.items():
            if text != read(name):
                (ROOT / name).write_text(text, encoding="utf-8", newline="\n")
                print(f"release_page_test: the numbers of the homes written into {name}")
        wrong = check_homes(right, read(HOMES), priced)[0]
        pages = {lang: (name, read(name)) for lang, (name, _) in pages.items()}
    faults += wrong
    main_ones = {"README.md": "en", "docs/README.de.md": "de", "docs/README.es.md": "es", "docs/MODS.md": "en", "docs/BUILDING.md": "en", "docs/DISCOVERY-LOGGER.md": "en"}
    said = {**main_ones, **{name: lang for lang, name in names.items()}}
    counts, complete = {}, [name for name, _ in pages.values()]
    if (ROOT / "VINCO_BaseCatalog.tsv").exists():
        counts = contents()
    else:
        said = {}  # a copy of the code without the library has nothing to count
        print("release_page_test: no VINCO_BaseCatalog.tsv here: what comes with VINCO was not counted")
    wrong, right = check_contents({name: (lang, read(name)) for name, lang in said.items()}, counts, complete)
    if fix:
        for name, text in right.items():
            if text != read(name):
                (ROOT / name).write_text(text, encoding="utf-8", newline="\n")
                print(f"release_page_test: the numbers of what comes with VINCO written into {name}")
        wrong = check_contents({name: (said[name], text) for name, text in right.items()}, counts, complete)[0]
        pages = {lang: (name, read(name)) for lang, (name, _) in pages.items()}
    faults += wrong
    if "--mods" in sys.argv[1:]:
        with tempfile.TemporaryDirectory() as work:
            said = subprocess.run([str(pathlib.Path(sys.argv[sys.argv.index("--mods") + 1]).resolve()), str(SCRIPTS), work], capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
        for name in ("docs/MODS.md", *(name for name, _ in pages.values())):
            wrong, right = written(name, read(name), mod_checks(said))
            if fix and wrong:
                (ROOT / name).write_text(right, encoding="utf-8", newline="\n")
                print(f"release_page_test: {len(wrong)} numbers of the mods' checks written into {name}")
            else:
                faults += wrong
        pages = {lang: (name, read(name)) for lang, (name, _) in pages.items()}
    if pages and (fix or "--numbers" in sys.argv[1:]):
        numbers = counted()
        for name, text in pages.values():
            wrong, right = check_numbers(name, text, numbers)  # pages of an older version are history and stay as they are
            if fix and right != text:
                (ROOT / name).write_text(right, encoding="utf-8", newline="\n")
                print(f"release_page_test: {len(wrong)} numbers written into {name}")
            else:
                faults += wrong
        left = len(re.findall(r"(?m)^// Left out, its model is not known:", read("studio/data/model_index.inc")))
        if not re.search(rf"for {NUMBER[left] if left < len(NUMBER) else left} the model is not known", pages["en"][1]) and left:
            faults.append(f"{pages['en'][0]}: the model of {left} weapons is not known (studio/data/model_index.inc), the page says something else")
    for fault in faults:
        print("FAIL: " + fault)
    if not fix and "--numbers" not in sys.argv[1:]:
        print("release_page_test: the table \"In numbers\" was not counted again; --numbers does that, --fix after the last change writes it")
    print(f"release_page_test: {'FAIL' if faults else 'PASS'} ({len(code_of)} mods and parts, {len(pages)} pages of {'the next version, working name ' + upcoming.WORKING_NAME if version == 'next' else version}, {cases} cases of the self test, {len(faults)} faults)")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
