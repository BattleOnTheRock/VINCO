"""The pages for players against the menu they describe: the way to a row, the names of the rows, and numbers.

Usage: python -I tests/page_menu_test.py [folder of the source]

  ways      *GROUP › Tab › Row* in every page that page_links_test.py reads word by word: the group has this tab, and the tab has
            this row (menu/redesign_layout.inc). What stands behind the row, and a way that begins with a row, has to be a text of the menu
  names     the German and the Spanish pages name groups, tabs and rows as lang/de.txt and lang/es.txt do
  numbers   what a page counts is what the source counts: the tabs of the mini bar, the last long test run in the game
  privacy   the main pages name everything *Copy for bug report* puts on the clipboard, and what stands in a log for the player's name
  plans     docs/MOD-PLANS.md calls nothing missing or planned that a built-in mod does already
  widgets   docs/WIDGETS.md has one state for each widget: confirmed in the table is not in testing in its section, and a row of
            menu/confirmed_rows.inc confirms it
The menu decides: does a row move or get another name, this test names the pages that still send people to the old place.
"""
import importlib.util
import pathlib
import re
import sys

sys.dont_write_bytecode = True
HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("page_links_test", HERE / "page_links_test.py")
pages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pages)

NOT_OURS = {
    "Mods › Folders › Open folder": "the launcher of VODKA",
    "GARAGE › Driving › My vehicles": "the menu of 2026-12-14, in the diary docs/GARAGE-RESEARCH.md",
    "OPTIONEN › Labs › experimentelles Spawnen": "how the guides of the mods name the switch *Enable experimental library spawning*",
    "AJUSTES › Labs › generación experimental": "the same in Spanish",
    "Rest": "in docs/MOD-GUIDE.de.md what is left of a sentence, not the row",
}
NUMBER = ["no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve"]
RUNS = "docs/releases/1.0.0.md"  # the table of the long test runs in the game


def plain(text):
    """A text of the menu as pages write it: without the Lab mark, blanks and capitals."""
    return " ".join(re.sub(r"\[Lab[^\]]*\]", "", text).split()).casefold()


def literals(code):
    """The texts in C++ code. Two that follow each other are one, as for the compiler."""
    code = re.sub(r'(?<!\\)"[ \t\r\n]+"', "", re.sub(r"(?m)^\s*//.*$", "", code))
    return re.findall(r'"((?:[^"\\\n]|\\.)*)"', code)


class Menu:
    """tabs: (group, tab) -> its texts, None when the menu fills it at run time. texts: every text of the menu. say: language ->
    {translation: English texts}, own: language -> {English text: translation}."""

    def __init__(self, layout, code, langs):
        self.tabs, self.texts, self.say, self.own = {}, {plain(t) for c in code for t in literals(c)}, {}, {}
        here = None
        for line in re.sub(r"(?m)^\s*//.*$", "", layout).splitlines():
            m = re.search(r'RD_TAB\(\w+, *"([^"]+)", *"([^"]+)"', line)
            if m:
                here = self.tabs.setdefault((plain(m[1]), plain(m[2])), set())
            elif here is not None and not re.search(r"\bRD_DROP\(", line):
                here.update(plain(t) for t in literals(line))
        for c in code:  # the tabs that are not in the layout: MODS and the Release test
            for m in re.finditer(r'\brdTabBegin\(\w+, *"([^"]+)", *"([^"]+)"', c):
                self.tabs.setdefault((plain(m[1]), plain(m[2])), None)
            for m in re.finditer(r'\bcase MODS_P: return "([^"]+)"', c):  # beside Built-in, with the classic mod pages
                self.tabs.setdefault(("mods", plain(m[1])), None)
        self.groups = {g for g, _ in self.tabs}
        for lang, text in langs.items():
            say, own = self.say.setdefault(lang, {}), self.own.setdefault(lang, {})
            for line in text.splitlines():
                if " => " in line and not line.startswith("#"):
                    english, there = line.split(" => ", 1)
                    say.setdefault(plain(there), set()).add(plain(english))
                    own[plain(english)] = plain(there)

    def english(self, name, lang):
        """The English texts that are shown as NAME in LANG. A text without a translation is shown in English."""
        name = plain(name)
        if lang == "en":
            return {name}
        return self.say[lang].get(name, set()) | ({name} if name not in self.own[lang] else set())


def ways(text):
    """Everything in *stars* or **double ones**, also over the end of a line, with its place."""
    text = re.sub(r"<table>.*?</table>|<!--.*?-->|^ *```.*?^ *```|`[^`\n]*`", lambda m: re.sub(r"[^\n]", " ", m[0]), text, flags=re.M | re.S)
    for m in re.finditer(r"(?<![*\w\\])(\*{1,2})(?![\s*])((?:(?!\n\s*\n)[^*])+?)(?<!\s)\1(?![*\w])", text):
        yield text.count("\n", 0, m.start()) + 1, " ".join(re.sub(r"\n\s*>", "\n", m[2]).split()), len(m[1])


def check_ways(text, lang, menu):
    """[(line, fault)] of one page."""
    out = []
    for line, way, stars in ways(text):
        if way in NOT_OURS or "](" in way:
            continue
        parts = [p.strip() for p in way.split("›")]
        named = [menu.english(p, lang) for p in parts]
        for part, english in zip(parts, named):  # an English name where the menu shows another one
            other = lang != "en" and not english and menu.own[lang].get(plain(part))
            if other and (len(parts) > 1 or stars == 1):
                out.append((line, f"*{way}*: the menu shows {part!r} as {other!r} in this language"))
        if len(parts) == 1 or not all(named) and any(plain(p) in menu.own.get(lang, {}) and not n for p, n in zip(parts, named)):
            continue
        group = named[0] & menu.groups
        if not group:
            missing = [p for p, n in zip(parts, named) if not n & menu.texts]
            out += [(line, f"*{way}*: the menu has no text {p!r}") for p in missing]
            continue
        tab = next(((g, t) for g in group for t in named[1] if (g, t) in menu.tabs), None)
        if not tab:
            out.append((line, f"*{way}*: {parts[0]} has no tab {parts[1]!r}"))
            continue
        for depth, (part, english) in enumerate(zip(parts[2:], named[2:])):
            there = menu.tabs[tab] if depth == 0 and menu.tabs[tab] is not None else menu.texts
            if not english & there:
                where = [f"{g.upper()} › {t}" for (g, t), texts in menu.tabs.items() if texts and english & texts]
                out.append((line, f"*{way}*: {part!r} is not in {parts[0]} › {parts[1]}" + (f", but in {' and '.join(where)}" if where and depth == 0 else "")))
    return out


def last_run(text):
    """(passed, failed, to look at, skipped) of the last row of the table with the runs."""
    rows = re.findall(r"^\| \d+: [^|]*\| ([\d,]+) \| ([\d,]+) \| ([\d,]+) \| ([\d,]+) \|$", text, re.M)
    return rows[-1] if rows else None


def check_numbers(texts, tabs, run):
    """TEXTS: page -> text. TABS: of the mini bar. RUN: last_run()."""
    out = []
    for name, text in texts.items():
        flat = " ".join(text.split())
        for m in re.finditer(r"small bar [^;.|]*?\bin (\w+) tabs", flat):
            if m[1] not in (NUMBER[tabs], str(tabs)):
                out.append(f"{name}: the mini bar has {NUMBER[tabs]} tabs, not {m[1]}")
        for m in re.finditer(r"([\d,]+) (?:checks )?passed, ([\d,]+) failed, ([\d,]+) need[^|.]*?, ([\d,]+) (?:were )?skipped", flat):
            if m.groups() != run:
                out.append(f"{name}: {m[0]!r} is not the last run of {RUNS}: {run}")
        if name in ("ROADMAP.md", "docs/KNOWN-ISSUES.md") and f"{run[0]} checks passed, {run[1]} failed" not in flat:
            out.append(f"{name}: does not name the last run of {RUNS}: {run}")
    return out


# What is behind each line of the text for bug reports: the word for it on the main page in English, German and Spanish
CLIPBOARD = {
    "VINCO": ("versions", "Versionen", "versiones"), "VINCOHook": ("versions", "Versionen", "versiones"),
    "Game build": ("the game build", "den Build des Spiels", "la versión del juego"),
    "Layer": ("the layer's file name", "den Dateinamen des Layers", "el nombre de archivo de la capa"),
    "Log": ("file names of the log", "die Dateinamen des Logs", "los nombres de archivo del registro"),
    "Natives": ("functions of the game", "Funktionen des Spiels", "funciones del juego"),
    "Hooks": ("hooks", "Hooks", "hooks"),
    "Last crash report": ("the last crash report", "des letzten Absturzberichts", "del último informe de fallo"),
}
COPY_ROW = {"en": "*Copy for bug report*", "de": "*Für Fehlerbericht kopieren*", "es": "*Copiar para informe de error*"}


def clipboard_lines(code):
    """The first words of the lines that aboutText() makes. A line that comes out of a function is Natives or Hooks, or has its words there."""
    body = re.search(r"^std::string aboutText\(\) \{\n(.*?)^\}", code, re.M | re.S)
    hooks = re.search(r"^std::string hookLine\(\) \{\n(.*?)^\}", code, re.M | re.S)
    if not body or not hooks:
        return []
    lines = [part for text in literals(body[1]) for part in re.split(r"\\n", text)]
    heads = [m[1] for line in lines if (m := re.match(r"((?:VINCOHook|VINCO|Game build)(?= %)|[A-Z][A-Za-z ]+(?=: ))", line))]
    return heads + (["Hooks"] if "hookLine()" in body[1] and '"Hooks: "' in hooks[1] else [])


def check_privacy(texts, code, log):
    """TEXTS: language -> main page. CODE: where aboutText() stands. LOG: hook/log.cpp."""
    out, heads = [], clipboard_lines(code)
    if len(heads) < 6:
        return [f"the test cannot read aboutText() any more: {heads}"]
    opened, named = re.search(r'runFile\("(\w+)"\)', log), re.search(r'runLogPath\("(\w+)"\)', code[code.find("std::string aboutText()"):])
    if not opened or not named or opened[1] != named[1]:
        out.append("the text for bug reports names another log than the one the hook writes")
    for n, (lang, text) in enumerate(texts.items()):
        name = pages.MAIN[lang]
        point = next((" ".join(b.split()) for b in re.split(r"\n(?=- |\n)", text) if b.startswith("- ") and COPY_ROW[lang] in " ".join(b.split())), "")
        if "`<user>`" not in point or '"<user>"' not in log:
            out.append(f"{name}: <user> has to stand for the player's name, in the point about privacy and in hook/log.cpp")
        said = point.partition(COPY_ROW[lang])[2]
        for head in heads:
            if head not in CLIPBOARD:
                out.append(f"{name}: the text for bug reports has a line {head!r}: name it on the main pages and in CLIPBOARD")
            elif CLIPBOARD[head][n] not in said:
                out.append(f"{name}: {COPY_ROW[lang]} puts {head!r} on the clipboard, the page does not say {CLIPBOARD[head][n]!r}")
    return out


def check_plans(text, mods):
    """MODS: name of a built-in mod or part -> its code. [(line, fault)]"""
    out, head = [], []
    shipped = {plain(name): name for name in mods}
    for line, row in enumerate(text.splitlines(), 1):
        if not row.startswith("|"):
            head = []
            continue
        cells = [c.strip() for c in row.strip().strip("|").split("|")]
        if not head:
            head = [plain(c) for c in cells]
            continue
        if "needs first" in head and plain(cells[0]) in shipped:
            out.append((line, f"{cells[0]} is a plan here, and a built-in mod already"))
        named = [shipped[plain(w)] for _, w, _ in ways(row) if plain(w) in shipped]
        if "vincø today" in head and plain(cells[head.index("vincø today")]) == "missing" and named:
            out.append((line, f"'Missing' although {named[0]} is a built-in mod: say what it does today"))
        for name in named:
            for m in re.finditer(r"\bno (\w+) yet\b", row):
                if re.search(rf"\b{re.escape(m[1])}\b", mods[name]):
                    out.append((line, f"{m[0]!r}, but {name} speaks of {m[1]} in its code"))
    return out


def check_widgets(text, confirmed):
    """CONFIRMED: the rows of menu/confirmed_rows.inc, as "view › speedometer". """
    out = []
    names = {row.split("›")[-1].strip().removesuffix(" widget") for row in confirmed}
    sections = {plain(m[1]).split(" widget")[0].split(" with ")[0]: m[2] for m in re.finditer(r"^## (.+)\n((?:(?!## ).*\n?)*)", text, re.M)}
    for m in re.finditer(r"^\| ([^|]+) \| [^|]* \| ([^|]*) \|$", text, re.M):
        widget = plain(m[1]).split(" and ")[0]
        if plain(m[2]) != "confirmed in game":
            continue
        if widget not in names:
            out.append(f"{m[1]}: confirmed in the table, but not in menu/confirmed_rows.inc")
        if re.search(r"\bin testing\b", sections.get(widget, ""), re.I):
            out.append(f"{m[1]}: confirmed in the table, in testing in its section")
    return out


def self_test():
    menu = Menu('RD_TAB(A_P, "SETTINGS", "System", "x")\n  RD_SEC("Updates")\n    RD_ROW(S_P, "Old", "Saved settings", "SAVE")\nRD_DROP(S_P, "Gone")\n'
                'RD_TAB(B_P, "SETTINGS", "Menu", "x")\n  RD_ROW(S_P, "Look", "Look [Lab]", "")\n',
                ['rdTabBegin(L_P, "MODS", "Library", "x"); choice("Vision filter", {"Night "\n   "vision"}); // "note"'],
                {"es": "SETTINGS => AJUSTES\nSystem => Sistema\nUpdates => Actualizaciones\nNight vision => Visión noct.\nVision filter => Filtro\nLook => Aspecto\n"})
    cases = [
        ("good ways", "en", "*SETTINGS › System › Updates* **SETTINGS › Menu › Look** *SETTINGS ›\n  Menu* *MODS › Library › Night vision* *Vision filter › Night vision* *emphasis*", 0),
        ("a row in another tab", "en", "*SETTINGS › Menu › Updates*", 1),
        ("a row that is gone", "en", "*SETTINGS › Menu › Gone*", 1),
        ("a tab that is not there", "en", "*SETTINGS › Systems*", 1),
        ("a text the menu does not have", "en", "*Vision filter › Day vision*", 1),
        ("good ways in Spanish", "es", "*AJUSTES › Sistema ›\n  Actualizaciones* *Filtro › Visión noct.* *Aspecto* *algo*", 0),
        ("English parts in a Spanish way", "es", "*AJUSTES › System › Updates*", 2),
        ("another name in Spanish", "es", "*Filtro › Visión nocturna*", 1),
        ("an English row in Spanish text", "es", "La fila *Look*", 1),
        ("a table of pictures and code are not read", "en", "<table>\n*SETTINGS › X*\n</table>\n`*SETTINGS › X*`\n```\n*SETTINGS › X*\n```\n", 0),
    ]
    wrong = []
    for what, lang, text, faults in cases:
        got = check_ways(text, lang, menu)
        if len(got) != faults:
            wrong.append(f"self test, {what}: {got}")
    run = last_run("| 1: a, b | 10 | 1 | 2 | 0 |\n| 2: c | 1,234 | 5 | 6 | 7 |\n")
    good = {"ROADMAP.md": "a small bar with rows, in seven tabs. 1,234 checks passed, 5 failed, 6 need a person, 7 were skipped"}
    numbers = [
        ("good numbers", good, 0),
        ("tabs of the mini bar", {"a.md": "a small bar with 48 functions in six tabs"}, 1),
        ("an older run", {"a.md": "10 checks passed, 1 failed, 2 need a person to look, 0 were skipped"}, 1),
        ("the sum of two runs", {"ROADMAP.md": "two runs: 1,244 checks passed, 6 failed, 8 need a person to look."}, 1),
    ]
    for what, texts, faults in numbers:
        got = check_numbers(texts, 7, run)
        if len(got) != faults:
            wrong.append(f"self test, {what}: {got}")
    code = ('std::string hookLine() {\n    return "Hooks: " + n;\n}\nstd::string aboutText() {\n    "VINCO %s\\nVINCOHook %u\\nGame build %u%s\\nLayer: %s\\nLog: %s", runLogPath("AHook");\n'
            '    s += "\\nNatives: " + n; s += hookLine(); s += "\\nLast crash report: " + x;\n}\n')
    page = {"en": "- a\n- `<user>` *Copy for bug report* gives versions, the game build, the layer's file name, functions of the game, hooks, the file names of the log and of\n  the last crash report.\n- b\n"}
    log = 'runFile("AHook"); "<user>"'
    more = [
        ("another log than the hook's", check_privacy(page, code, log.replace("AHook", "A")), 1),
        ("a good point about privacy", check_privacy(page, code, log), 0),
        ("a line that the page does not name", check_privacy({"en": page["en"].replace(", hooks", "")}, code, log), 1),
        ("a new line of the clipboard", check_privacy(page, code.replace("Layer: %s", "Layer: %s\\nUser: %s"), log), 1),
        ("a log with the name", check_privacy(page, code, log[:18]), 1),
        ("a function that is gone", check_privacy(page, "", log), 1),
        ("good plans", check_plans("| Idea | Needs first |\n|---|---|\n| Boats | x |\n\n| Wish | VINCØ today | Plan |\n|---|---|---|\n| a | *Race*: rivals | no boats yet |\n| b | Missing | *Boats* |\n",
                                    {"Race": "local rivals = 5"}), 0),
        ("a plan that is a mod", check_plans("| Idea | Needs first |\n|---|---|\n| Race | x |\n", {"Race": ""}), 1),
        ("missing although it is there", check_plans("| Wish | VINCØ today | Plan |\n|---|---|---|\n| b | Missing | more of *Race* |\n", {"Race": ""}), 1),
        ("not yet although it is there", check_plans("| Wish | VINCØ today |\n|---|---|\n| b | *Race* has no rivals yet |\n", {"Race": "local rivals = 5"}), 1),
        ("good widgets", check_widgets("| Speedo and trip | a | confirmed in game |\n| Money | b | in testing |\n\n## Speedo with x\ngood\n\n## Money widget\nIn testing.\n", ["view › speedo"]), 0),
        ("a widget with two states", check_widgets("| Speedo | a | confirmed in game |\n\n## Speedo widget\n- it is *in\n  testing* and *In testing.*\n", ["view › speedo widget"]), 1),
        ("a widget nobody confirmed", check_widgets("| Speedo | a | confirmed in game |\n", ["view › money"]), 1),
    ]
    for what, got, faults in more:
        if len(got) != faults:
            wrong.append(f"self test, {what}: {got}")
    return wrong, len(cases) + len(numbers) + len(more)


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    root = (pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent).resolve()
    read = lambda name: (root / name).read_text(encoding="utf-8")
    faults, cases = self_test()
    code = [p.read_text(encoding="utf-8", errors="replace") for p in sorted((root / "menu").rglob("*")) if p.suffix in (".cpp", ".inc", ".h")]
    menu = Menu(read("menu/redesign_layout.inc"), code, {lang: read(f"lang/{lang}.txt") for lang in ("de", "es")})
    menu.texts |= {plain(m[1]) for f in (root / "mods-builtin" / "scripts").rglob("manifest.ini") if (m := re.search(r"(?m)^name *= *(.+?) *$", f.read_text(encoding="utf-8")))}  # MODS › Library › the mod
    texts = {name: read(name) for name in pages.OWN_PAGES}
    count = 0
    for name, text in texts.items():
        lang = name.split(".")[-2] if name.endswith((".de.md", ".es.md")) else "en"
        count += sum("›" in way for _, way, _ in ways(text))
        faults += [f"{name}:{line}: {fault}" for line, fault in check_ways(text, lang, menu)]
    bar = re.search(r"\bkMiniTabs\[[^\]]*\] = \{([^}]*)\}", read("menu/mini_bar.inc"))
    run = last_run(read(RUNS))
    if len(menu.tabs) < 20 or not bar or not run:
        faults.append(f"the test cannot read the menu any more: {len(menu.tabs)} tabs, mini bar {bool(bar)}, runs {run}")
    else:
        faults += check_numbers(texts, len(literals(bar[1])), run)
    faults += check_privacy({lang: texts[name] for lang, name in pages.MAIN.items()}, read("menu/platform_pages.inc"), read("hook/log.cpp"))
    mods = {}
    for manifest in sorted((root / "mods-builtin" / "scripts").rglob("manifest.ini")):
        name = re.search(r"(?m)^name *= *(.+?) *$", manifest.read_text(encoding="utf-8"))
        if name:
            mods[name[1]] = "\n".join(f.read_text(encoding="utf-8") for f in sorted(manifest.parent.glob("*.lua")))
    if "**Look through a log before you attach it" not in texts["docs/TROUBLESHOOTING.md"]:
        faults.append("docs/TROUBLESHOOTING.md: asks for a log in a public issue and does not say to look through it first")
    confirmed = [plain(m) for m in re.findall(r'^ *\{"([^"]+)", "[\d-]+"\}', read("menu/confirmed_rows.inc"), re.M)]
    if len(mods) < 40 or not confirmed:
        faults.append(f"the test cannot read the mods or the confirmed rows any more: {len(mods)}, {len(confirmed)}")
    faults += [f"docs/MOD-PLANS.md:{line}: {fault}" for line, fault in check_plans(texts["docs/MOD-PLANS.md"], mods)]
    faults += [f"docs/WIDGETS.md: {fault}" for fault in check_widgets(texts["docs/WIDGETS.md"], confirmed)]
    for fault in faults:
        print("FAIL: " + fault)
    print(f"page_menu_test: {len(texts)} pages, {count} ways in {len(menu.tabs)} tabs, {cases} cases of the self test, {len(faults)} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
