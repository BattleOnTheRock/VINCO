"""Write docs/FEATURES.md: every row of the menu pages with its state, read from menu/menu.cpp.

Usage: python -I tools/list_features.py [--out docs/FEATURES.md]

A row's state comes from its own text, so the list never claims more than the menu says:
  confirmed  - the row text says it was confirmed in game
  Lab        - wrapped in lab(...): experimental, locked until Labs is ON
  risky      - wrapped in risky(...): can change the rest of the playthrough
  known gap  - the row text says it had no effect / does not work
Grouped the way the menu shows them (menu/redesign_layout.inc); pages built at run time are listed by name.
"""
import argparse
import pathlib
import re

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
ROW = re.compile(r'((?:risky\(|lab\(|described\()*)\s*(toggle|action|choice|link|unavailable)\("((?:[^"\\]|\\.)*)"')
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


def rows_of(block):
    out = []
    matches = list(ROW.finditer(block))
    for k, m in enumerate(matches):
        wrap, kind, label = m.group(1), m.group(2), m.group(3)
        end = matches[k + 1].start() if k + 1 < len(matches) else len(block)
        text = " ".join(STR.findall(block[m.end():end]))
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


def collect():
    """The menu as built in the source: [(group, [(tab name, page, entries or None, sub-pages)])], entries being
    ("sec", name), ("row", label, row) or ("open", label, page); a row is (label, kind, state, text)."""
    menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
    src = menu + (ROOT / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
    layout = (ROOT / "menu" / "redesign_layout.inc").read_text(encoding="utf-8")
    # Rows of each page as built in the source: {page enum: [(label, kind, state)]}.
    rows_by_page = {}
    for m in re.finditer(r'g_pages\[([A-Z_]+)\] = \{"([^"]+)", \{', src):
        rows_by_page.setdefault(m.group(1), []).extend(rows_of(block_after(src, m.end() - 1)))
    raw_by_page = {p: {c_text(r[0]): r for r in rows} for p, rows in rows_by_page.items()}

    def find(page, label):
        rows = raw_by_page.get(page, {})
        label = c_text(label)
        if label in rows:
            return rows[label]
        for k, r in rows.items():  # rows with a live value in their label
            if len(label) > 4 and k.startswith(label):
                return r
        # A row for the selected person or vehicle (act("label", fn, "text")), built outside the page's own block.
        if m := re.search(r'rows\.push_back\(((?:\w+\()*)(act|toggle|choice|action)\("' + re.escape(label) + r'",', src):
            depth, k, end = 1, m.start() + len("rows.push_back("), len(src)  # the push_back's closing bracket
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
                        end = k
                        break
                k += 1
            text = " ".join(STR.findall(src[m.end():end]))
            state = [maturity(m.group(1), label, text)] + (["risky"] if "risky(" in m.group(1) else [])
            kind = {"act": "row", "action": "action"}.get(m.group(2), m.group(2))
            return (label, kind, ", ".join(state), c_text(text))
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

    out = []
    for group, pages in zip(group_names, group_pages):
        out.append((group, [(tab_names.get(page, page), page, tabs.get(page)) for page in pages]))
    return out, rows_by_page


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", default=str(ROOT / "docs" / "FEATURES.md"))
    args = ap.parse_args()
    groups, rows_by_page = collect()
    total = confirmed = lab = risky = gaps = 0
    seen = set()
    lines = []

    def emit(label, row):
        nonlocal total, confirmed, lab, risky, gaps
        kind, state = (row[1], row[2]) if row else ("row", "Released")  # built outside the page's own block: plain row
        lines.append(f"| {label} | {kind} | {state} |")
        key = id(row) if row else label
        if key not in seen:
            seen.add(key)
            total += 1
            confirmed += "Stable" in state
            lab += "Lab" in state
            risky += "risky" in state
            gaps += "Known gap" in state

    for group, pages in groups:
        lines.append(f"## {group}\n")
        for name, page, entries in pages:
            if not entries:
                lines.append(f"### {name}\n\nBuilt at run time (catalogue, list or cards): see the menu.\n")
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
        "",
        f"Rows listed: {total}. Stable: {confirmed}. Lab: {lab}. Risky: {risky}. Known gaps: {gaps}.",
        "",
    ]
    pathlib.Path(args.out).write_text("\n".join(head + lines) + "\n", encoding="utf-8")
    write_readme(lines)
    print(f"list_features: {total} rows, {confirmed} stable, {lab} Lab, {risky} risky, {gaps} known gaps -> {args.out}")


def write_readme(lines):
    """README.md, section All features: the same list as bullets, one fold per group (between the features markers)."""
    readme = ROOT / "README.md"
    text = readme.read_text(encoding="utf-8")
    begin, end = "<!-- features:start -->", "<!-- features:end -->"
    if begin not in text or end not in text:
        return
    groups = []  # [name, rows, [text lines]]
    for line in "\n".join(lines).splitlines():
        if line.startswith("## "):
            groups.append([line[3:], 0, []])
        elif not groups or not line.strip() or line.startswith("| Row |") or line.startswith("|---") or line.startswith("**Maturity**"):
            continue
        elif line.startswith("### "):
            groups[-1][2] += ["", f"**{line[4:]}**", ""]
        elif line.startswith("**"):
            groups[-1][2] += ["", f"*{line.strip('*')}*", ""]
        elif line.startswith("| "):
            label, kind, state = [c.strip() for c in line.strip("|").split(" | ")]
            if kind == "opens a page":
                groups[-1][2].append(f"- {label} (opens a page{', built at run time' if state != '-' else ''})")
                continue
            groups[-1][1] += 1
            shown = ", ".join(s for s in state.split(", ") if s != "Released")  # Released is the default: not repeated
            groups[-1][2].append(f"- {label}" + (f" — *{shown}*" if shown else ""))
        else:
            groups[-1][2].append(f"- {line.strip()}")
    out = []
    for name, rows, body in groups:
        summary = f"{rows} rows" if rows else "pages built at run time"
        out += ["<details>", f"<summary><b>{name}</b> – {summary}</summary>"] + body + ["", "</details>", ""]
    block = re.sub(r"\n{3,}", "\n\n", "\n".join(out))
    text = text[:text.index(begin) + len(begin)] + "\n" + block + text[text.index(end):]
    readme.write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
