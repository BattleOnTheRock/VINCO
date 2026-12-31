"""Write docs/FEATURES.md: every row of the menu pages with its state, read from menu/menu.cpp.

Usage: python -I tools/list_features.py [--out docs/FEATURES.md]
       python -I tools/list_features.py --check     writes nothing, exit code 1 when the list or a main page is not current

A row's state comes from its own text, so the list never claims more than the menu says:
  confirmed  - the row text says it was confirmed in game
  Lab        - wrapped in lab(...): experimental, locked until Labs is ON
  risky      - wrapped in risky(...), alone or together with lab(...) and confirmed(...): can change the rest of the playthrough
  known gap  - the row text says it had no effect / does not work
Grouped the way the menu shows them (menu/redesign_layout.inc); pages built at run time are listed by name.
A row that stands in two places of the menu is listed in both and counted once, where it comes first: here, on the main
pages and in the wiki (distinct_rows).
"""
import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
GROUPS = [
    ("HOME", ["Control Centre"]),
    ("PLAYER", ["Player & Vitals", "Wanted & Police", "Cash & Banking", "Weapons & Loadouts"]),
    ("ARSENAL", ["Give Weapon (game method)", "Weapon Library", "Customize Weapon", "Weapon Workshop", "Give Items"]),
    ("GARAGE", ["Vehicle Condition", "Driving", "Saved Cars", "Vehicle Hangar", "Vehicle Workshop"]),
    ("TRAVEL", ["Teleport & Places", "Saved Positions", "Landmarks"]),
    ("WORLD", ["Time", "Weather", "World & Traffic", "Story & Relationships"]),
    ("PEOPLE", ["People Nearby", "Bodyguards", "Clothing Library"]),
    ("DISCOVERY", ["NPC Library", "Animal Library", "Prop Library", "Prop Editor", "Discovery Candidates"]),
    ("TOOLS", ["Explorer", "Signal Recorder", "Discovery Logger", "Mods", "Lua"]),
    ("SYSTEM", ["Display", "Settings", "Menu Keys", "Labs", "About"]),
    ("CREDITS", ["Credits & Legal", "Special Thanks"]),
]
KINDS = {"onOff": "toggle", "keptRow": "toggle", "buttonFor": "action", "oneOf": "choice", "opensPage": "link", "outOfReach": "unavailable"}
ROW = re.compile(r'((?:risky\(|lab\(|confirmed\()*)\s*(' + "|".join(KINDS) + r')\("((?:[^"\\]|\\.)*)"')
STR = re.compile(r'"((?:[^"\\]|\\.)*)"')


def block_after(src, start):
    """The text of the brace block that opens at the first '{' after `start`."""
    i = src.index("{", start)
    depth = 0
    for j in range(i, len(src)):
        c = src[j]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return src[i:j + 1]
    return src[i:]


CALL = re.compile(r"((?:(?:lab|risky|confirmed)\()*)\b(act|onOff|keptRow|oneOf|buttonFor)$")


def call_of(src, quoted):
    """The first call that builds a row with this label, act("...") and its like, with what is wrapped around it:
    (where it begins, the wrappers, the function, where the label ends), or None. The label is looked for as plain text and the call
    is read backwards from there: one pattern for all of it tried every place of the source, which took 50 ms a row."""
    needle = '("' + quoted + '"'
    at = src.find(needle)
    while at >= 0:
        if m := CALL.search(src, max(0, at - 200), at):
            return m.start(), m.group(1), m.group(2), at + len(needle)
        at = src.find(needle, at + 1)
    return None


def closing(src, start):
    """Where the bracket ends that opens first at or behind START; what stands in quotes does not count."""
    depth, k = 0, start
    while k < len(src):
        c = src[k]
        if c == '"':
            k += 1
            while src[k] != '"':
                k += 2 if src[k] == "\\" else 1
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return k
        k += 1
    return k


def kept_switches():
    """{caption: its help and everything behind it}: the record that keptRow("caption") takes a row from."""
    record = (ROOT / "menu" / "kept_switches.inc").read_text(encoding="utf-8")
    entry = re.compile(r'switchAbout\(\w+, "((?:[^"\\]|\\.)*)", &[\w.]+,\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\)')
    return {m.group(1): " ".join(STR.findall(m.group(2))) for m in entry.finditer(record)}


def day_times(src):
    """The rows a loop makes from kDayTimes: {caption, hour, help}."""
    table = src[src.index("kDayTimes[] = {"):]
    return re.findall(r'\{"([^"]+)", \d+, "([^"]+)"\}', table[:table.index("}};") + 2])


def rows_of(block, kept):
    out = []
    matches = list(ROW.finditer(block))
    for k, m in enumerate(matches):
        wrap, kind, label = m.group(1), KINDS[m.group(2)], m.group(3)
        end = matches[k + 1].start() if k + 1 < len(matches) else len(block)
        text = kept[label] if m.group(2) == "keptRow" else " ".join(STR.findall(block[m.end():end]))
        if label.startswith("Changelog") or kind == "link":
            continue
        state = [maturity(wrap, label, text)]
        if "risky(" in wrap:
            state.append("risky")
        clean = label.replace("\\xC3\\x98", "Ø").replace("  [Lab]", "").replace(" [Lab]", "")
        out.append((clean, kind, ", ".join(state) or "-", c_text(text)))
    return out


# One set of maturity levels for the menu list, the README and the wiki (ROADMAP.md, P0 quality), strongest first:
LEVELS = [
    ("Known gap", "the row text says it had no effect in game"),
    ("Lab", "experimental, locked until SETTINGS › Labs › Experimental features is ON"),
    ("Stable", "confirmed in game (the row text records the date)"),
    ("Testing", "released, the row text says it is in testing"),
    ("Released", "released, no in-game confirmation recorded yet"),
]


def maturity(wrap, label, text):
    if re.search(r"no effect|did not work|does not work|not working|changed nothing", text):
        return "Known gap"
    if "lab(" in wrap or "[Lab]" in label:
        return "Lab"
    if re.search(r"[Cc]onfirmed in game", text):
        return "Stable"
    if re.search(r"[Ii]n testing", text):
        return "Testing"
    return "Released"


def c_text(s):
    """A C string literal's text as shown (the UTF-8 escapes the menu uses, \" and \\)."""
    raw = s.replace('\\"', '"').replace("\\\\", "\\")
    if "\\x" in raw:
        raw = re.sub(r"\\x([0-9A-Fa-f]{2})", lambda m: chr(int(m.group(1), 16)), raw).encode("latin-1", "replace").decode("utf-8", "replace")
    return raw.replace("  [Lab]", "").replace(" [Lab]", "")


WHEN = {}  # tabs that are not always in the sidebar: page -> when they are (collect fills it)


def runtime_tabs(menu, tab_names, group_names, group_pages):
    """The tabs that code adds or swaps, not the table g_groups: their names, the tabs of MODS as a new installation shows them, and
    the test tab. Returns {page: when it is there} for the ones that are not always in the sidebar."""
    view = (ROOT / "menu" / "redesign_view.inc").read_text(encoding="utf-8")
    # RELEASE_TEST_P is begun twice, for the test version first; the list is the normal version's, which stands behind it.
    begun = {page: (group, name) for page, group, name in re.findall(r'\brdTabBegin\((\w+_P), *"([A-Z]+)", *"([^"]+)"', view)}
    for page, (_, name) in begun.items():
        tab_names.setdefault(page, name)
    code = (ROOT / "menu" / "mod_library.inc").read_text(encoding="utf-8")
    m = re.search(r"g_mode == 0 \? std::vector<int>\{([\w, ]+)\} : std::vector<int>\{([\w, ]+)\}", code)
    if not m:
        sys.exit("list_features: menu/mod_library.inc does not say any more which tabs MODS has (applyTabs)")
    new, classic = re.findall(r"\w+", m[1]), re.findall(r"\w+", m[2])
    group_pages[group_names.index("MODS")] = new + classic
    when = {page: "Only with *SETTINGS › Menu › Mod library › Classic*, in place of *" + tab_names[new[0]] + "*." for page in classic}
    if "RELEASE_TEST_P" in begun:
        group_pages[group_names.index(begun["RELEASE_TEST_P"][0])].append("RELEASE_TEST_P")
        when["RELEASE_TEST_P"] = "Its switch is off at every start. The test version has the tab *Release test* in this place, while Labs is on: [tests in the game](../tests-in-game/README.md)."
    nameless = [p for pages in group_pages for p in pages if p not in tab_names]
    if nameless:
        sys.exit("list_features: tabs without a name for the player: " + ", ".join(nameless))
    return when


def distinct_rows(groups, rows_by_page):
    """[(group, states)] of every row, each once: one that stands in two places counts where it comes first."""
    out, seen = [], set()
    for group, pages in groups:
        for _, _, entries in pages:
            for e in entries or []:
                shown = [(e[1], e[2])] if e[0] == "row" else [("› " + c_text(r[0]), r) for r in rows_by_page.get(e[2]) or []] if e[0] == "open" else []
                for label, row in shown:
                    key = (row[0], row[3]) if row else label
                    if key not in seen:
                        seen.add(key)
                        out.append((group, (row[2] if row else "Released").split(", ")))
    return out


def collect():
    """The menu as built in the source: [(group, [(tab name, page, entries or None, sub-pages)])], entries being
    ("sec", name), ("row", label, row) or ("open", label, page); a row is (label, kind, state, text)."""
    menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
    src = menu + (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
    layout = (ROOT / "menu" / "redesign_layout.inc").read_text(encoding="utf-8")
    everywhere = src + "".join(f.read_text(encoding="utf-8") for f in sorted((ROOT / "menu").glob("*.inc"))
                               if not f.name.startswith(("release_", "redesign_")) and f.name not in ("platform_pages.inc", "kept_switches.inc"))
    # Rows of each page as built in the source: {page enum: [(label, kind, state)]}.
    rows_by_page, kept = {}, kept_switches()
    for m in re.finditer(r'g_book\.sheets\[([A-Z_]+)\] = \{"([^"]+)", \{', src):
        rows_by_page.setdefault(m.group(1), []).extend(rows_of(block_after(src, m.end() - 1), kept))
    rows_by_page.setdefault("TIME_P", []).extend((label, "action", maturity("", label, text), text) for label, text in day_times(menu))
    raw_by_page = {p: {c_text(r[0]): r for r in rows} for p, rows in rows_by_page.items()}

    def find(page, label):
        rows = raw_by_page.get(page, {})
        quoted, label = label, c_text(label)
        if label in rows:
            return rows[label]
        for k, r in rows.items():  # rows with a live value in their label
            if len(label) > 4 and k.startswith(label):
                return r
        # A row for the selected person or vehicle, or one that another file adds to the page: built outside the page's own block.
        if call := call_of(everywhere, quoted):
            begins, wrapped, made_by, label_ends = call
            end = closing(everywhere, begins)
            while more := re.match(r"\s*\.\w+\(", everywhere[end + 1:end + 200]):  # .explain("...") behind it belongs to it
                end = closing(everywhere, end + 1 + more.end() - 1)
            text = kept[quoted] if made_by == "keptRow" else " ".join(STR.findall(everywhere[label_ends:end]))
            state = [maturity(wrapped, label, text)] + (["risky"] if "risky(" in wrapped else [])
            return (label, KINDS.get(made_by, "row"), ", ".join(state), c_text(text))
        return None

    # The sidebar: groups and their tabs (menu/menu.cpp g_groups), tab names from the layout and pageTabLabel.
    block = menu[menu.index("vhhub::Groups g_groups{"):]
    block = block[:block.index("{0, 0, 0")]
    group_names = re.findall(r'"([A-Z]+)"', block.split("\n")[1])
    group_pages = [re.findall(r"\w+", g) for g in re.findall(r"\{([A-Z_, ]+)\}", block)]
    body = menu[menu.index("const char* pageTabLabel"):]
    tab_names = dict(re.findall(r'case (\w+): return "([^"]*)";', body[:body.index("default:")]))
    tab_names.update(re.findall(r'RD_TAB\((\w+_P), "[A-Z]+", "([^"]*)"', layout))
    tab_names["MAIN"] = "Now"
    WHEN.update(runtime_tabs(menu, tab_names, group_names, group_pages))

    # The layout of each tab: sections, rows, merged rows, buttons that open a sub-page, read-outs.
    tabs = {}
    STRL = r'"((?:[^"\\]|\\.)*)"'
    cur = None
    mix = None
    for line in layout.splitlines():
        s = line.strip()
        if m := re.match(rf"RD_TAB\((\w+_P), ", s):
            cur = tabs.setdefault(m.group(1), [])
        elif cur is None:
            continue
        elif m := re.match(rf"RD_SEC\({STRL}\)", s):
            cur.append(("sec", c_text(m.group(1))))
        elif m := re.match(rf"RD_ROW\((\w+_P), {STRL}, {STRL}, {STRL}\)", s):
            cur.append(("row", c_text(m.group(3)), find(m.group(1), m.group(2))))
        elif m := re.match(rf"RD_MIX\({STRL}\)", s):
            mix = [c_text(m.group(1))]
        elif (m := re.match(rf"RD_PART\(([0-3]), (\w+_P), {STRL}, {STRL}\)", s)) and mix is not None:
            text = c_text(m.group(4)) or c_text(m.group(3))
            if m.group(1) == "3":
                cur.append(("open", mix[0] + " › " + text, m.group(2)))
            else:
                cur.append(("row", mix[0] + " › " + text, find(m.group(2), m.group(3))))
        elif s.startswith("RD_END"):
            mix = None
        elif m := re.match(rf"RD_OPEN\({STRL}, (\w+_P)\)", s):
            cur.append(("open", c_text(m.group(1)), m.group(2)))
        elif m := re.match(rf"RD_LIVE\((\w+_P), {STRL}, {STRL}\)", s):
            cur.append(("row", "Panel: " + c_text(m.group(3)), find(m.group(1), m.group(2))))

    # Rows a tester's report confirmed (menu/confirmed_rows.inc): Stable, unless the row is Lab or a known gap.
    confirmed = set(re.findall(r'^    \{"([^"]+)", "', (ROOT / "menu" / "confirmed_rows.inc").read_text(encoding="utf-8"), re.M))
    known = set()
    for page, entries in tabs.items():
        for i, e in enumerate(entries):
            key = f"{tab_names.get(page, page)} › {e[1]}"
            if e[0] == "row" and key in confirmed:
                known.add(key)
                r = e[2] or (e[1], "row", "Released", "")
                entries[i] = (e[0], e[1], (r[0], r[1], re.sub(r"^(Released|Testing)", "Stable", r[2]), *r[3:]))
    if confirmed - known:
        sys.exit("list_features: confirmed_rows.inc names rows the menu does not have: " + ", ".join(sorted(confirmed - known)))

    out = []
    for group, pages in zip(group_names, group_pages):
        out.append((group, [(tab_names.get(page, page), page, tabs.get(page)) for page in pages]))
    return out, rows_by_page


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0], allow_abbrev=False)
    ap.add_argument("--out", default=str(ROOT / "docs" / "FEATURES.md"))
    ap.add_argument("--check-readmes", action="store_true", help="change no main page, exit 1 when one is not current")
    ap.add_argument("--check", action="store_true", help="write nothing, exit 1 when the list or a main page is not current")
    args = ap.parse_args()
    args.check_readmes |= args.check
    groups, rows_by_page = collect()
    counted = distinct_rows(groups, rows_by_page)
    total = len(counted)
    confirmed, lab, risky, gaps = (sum(level in states for _, states in counted) for level in ("Stable", "Lab", "risky", "Known gap"))
    lines = []

    def emit(label, row):
        kind, state = (row[1], row[2]) if row else ("row", "Released")  # built outside the page's own block: plain row
        lines.append(f"| {label} | {kind} | {state} |")

    for group, pages in groups:
        lines.append(f"## {group}\n")
        for name, page, entries in pages:
            if not entries:
                lines.append(f"### {name}\n\nBuilt at run time (catalogue, list or cards): see the menu.{' ' + WHEN[page] if page in WHEN else ''}\n")
                continue
            lines.append(f"### {name}\n")
            table_open = False
            for e in entries:
                if e[0] == "sec":
                    lines.append(f"\n**{e[1]}**\n\n| Row | Kind | Maturity |\n|---|---|---|")
                    table_open = True
                    continue
                if not table_open:
                    lines.append("| Row | Kind | Maturity |\n|---|---|---|")
                    table_open = True
                if e[0] == "row":
                    emit(e[1], e[2])
                else:  # a button that opens a sub-page: its rows below it
                    sub = rows_by_page.get(e[2])
                    lines.append(f"| {e[1]} | opens a page | {'-' if sub else 'built at run time'} |")
                    for r in sub or []:
                        emit("› " + c_text(r[0]), r)
            lines.append("")
    head = [
        "# VINCØ feature list",
        "",
        "Generated by `tools/list_features.py` from the menu source, grouped like the menu (groups, tabs and their",
        "sections; *A › B* is control B of the merged row A). Do not edit by hand.",
        "",
        "**Maturity** (read from each row's own text in the menu; the same levels here, in the README and in the wiki): " + "; ".join(f"*{n}* = {d}" for n, d in LEVELS) + ".",
        "**risky** = can change the rest of the playthrough (confirmation dialog).",
        "A row that stands in two places of the menu is listed in both and counted once, where it comes first.",
        "",
        f"Rows listed: {total}. Stable: {confirmed}. Lab: {lab}. Risky: {risky}. Known gaps: {gaps}.",
        "",
    ]
    out, made = pathlib.Path(args.out), "\n".join(head + lines) + "\n"
    old = args.check and (not out.exists() or out.read_text(encoding="utf-8") != made)
    if not args.check:
        out.write_text(made, encoding="utf-8", newline="\n")  # as the main pages below: on Windows the lines ended with CR LF
    default = pathlib.Path(args.out).resolve() == (ROOT / "docs" / "FEATURES.md").resolve()
    stale = write_readme([g for g, _ in groups], counted, {"total": total, "stable": confirmed, "lab": lab}, write=default and not args.check_readmes)
    if args.check_readmes:
        for line in stale:
            print("readme: " + line)
        if old:
            print(f"list_features: {args.out} is not current")
        if stale or old:
            sys.exit(1)
    print(f"list_features: {total} rows, {confirmed} stable, {lab} Lab, {risky} risky, {gaps} known gaps" + (": current" if args.check else f" -> {args.out}"))


# The three main pages (since 1.0.0): the numbers in their sentences and the table in *All features* come from here, so
# that no page can say something else than docs/FEATURES.md. The list itself is docs/FEATURES.md only.
READMES = {
    "README.md": ("docs/FEATURES.md", "Group", "Rows", "Confirmed in game", "Testing", "Lab", "built at run time", [
        (r"\b\d+(?= rows \(plus the catalogues\))", "total"), (r"(?<=Overall )\d+(?= rows are Lab rows)", "lab"),
        (r"(?<=are Lab rows and )\d+(?= rows record)", "stable")]),
    "docs/README.de.md": ("FEATURES.md", "Gruppe", "Zeilen", "Im Spiel bestätigt", "Im Test", "Lab", "entsteht beim Öffnen", [
        (r"\b\d+(?= Zeilen \(ohne die Kataloge\))", "total"), (r"(?<=Insgesamt sind )\d+(?= Zeilen Lab-Zeilen)", "lab"),
        (r"(?<=Lab-Zeilen, und bei )\d+(?= Zeilen steht)", "stable")]),
    "docs/README.es.md": ("FEATURES.md", "Grupo", "Filas", "Confirmadas en el juego", "En pruebas", "Lab", "se crea al abrirla", [
        (r"\b\d+(?= filas \(sin contar los catálogos\))", "total"), (r"(?<=En total, )\d+(?= filas son filas Lab)", "lab"),
        (r"(?<=son filas Lab y )\d+(?= filas tienen)", "stable")]),
}


def write_readme(names, counted, numbers, write=True):
    """The counts per group (between the features markers) and the numbers in the text of the three main pages.
    Returns the pages that were not current; write=False only looks."""
    groups = []  # [name, rows, stable, testing, lab]
    for name in names:
        mine = [states for group, states in counted if group == name]
        groups.append([name, len(mine), *(sum(level in states for states in mine) for level in ("Stable", "Testing", "Lab"))])
    stale = []
    for name, (list_page, *head, runtime, sentences) in READMES.items():
        page = ROOT / name
        if not page.exists():
            stale.append(f"{name} is missing")
            continue
        old = text = page.read_text(encoding="utf-8")
        begin, end = "<!-- features:start -->", "<!-- features:end -->"
        if begin not in text or end not in text:
            stale.append(f"{name} has no features markers")
            continue
        table = ["| " + " | ".join(head) + " |", "|---|---:|---:|---:|---:|"]
        for g, *n in groups:
            cells = [str(x) if x else "–" for x in n] if n[0] else [runtime, "–", "–", "–"]
            table.append(f"| [**{g}**]({list_page}#{g.lower()}) | " + " | ".join(cells) + " |")
        text = text[:text.index(begin) + len(begin)] + "\n" + "\n".join(table) + "\n" + text[text.index(end):]
        for pattern, key in sentences:
            text, found = re.subn(pattern, str(numbers[key]), text)
            if not found:
                stale.append(f"{name}: the sentence with the number of rows ({key}) is missing")
        if text != old:
            stale.append(f"{name} is not current")
            if write:
                page.write_text(text, encoding="utf-8", newline="\n")
    return stale


if __name__ == "__main__":
    main()
