"""Build the GitHub wiki pages of VINCO into docs/wiki/ from the source, and check the feature specifications.

Usage: python -I tools/build_wiki.py [--out docs/wiki] [--check]

One source of truth: the menu pages and their maturity come from the menu source (tools/list_features.py), the
feature specifications from specs/features.toml, the long texts from README.md, ROADMAP.md and docs/lua-api.md.
The pages are plain Markdown for the repository's wiki (github.com/<owner>/<repo>/wiki): the file name is the page
name. --check only validates the specs and that the pages on disk are current (used by the release gate); it exits 1
with the reasons otherwise.
"""
import argparse
import pathlib
import re
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import list_features as lf  # noqa: E402

REPO = "BattleOnTheRock/VINCO"
BLOB = f"https://github.com/{REPO}/blob/main/"
RAW = f"https://raw.githubusercontent.com/{REPO}/main/"
SPEC_FIELDS = ["expected", "pre", "success", "failure", "side"]
SAVE_FIELDS = ["save_writes", "save_reload", "save_undo"]
LABELS = {"expected": "Expected behaviour", "pre": "Preconditions", "success": "Success condition",
          "failure": "Failure behaviour", "side": "Side effects", "risk": "Risk", "builds": "Supported builds",
          "save_writes": "Written into the save", "save_reload": "After a save and reload", "save_undo": "Undo",
          "test": "In-game test", "reviewed": "Spec checked against the code"}


def slug(text):
    return re.sub(r"[^a-z0-9]+", "-", text.lower().replace("›", " ")).strip("-")


def anchor(heading):
    """GitHub's anchor for a heading: lower case, punctuation other than '-' dropped, spaces to '-'."""
    return re.sub(r"[^a-z0-9 _-]", "", heading.lower()).replace(" ", "-")


def page_name(title):
    return title.replace(" ", "-").replace("/", "-")


# ---- sources ----------------------------------------------------------------------------------------------------

def readme_sections():
    """README.md split at '## ' headings: {title: body} (body without its heading)."""
    text = (ROOT / "README.md").read_text(encoding="utf-8")
    out = {}
    for part in re.split(r"\n(?=## )", text):
        if part.startswith("## "):
            title, _, body = part.partition("\n")
            out[title[3:].strip()] = body.strip("\n")
    return out


def fix_links(md):
    """Repository-relative links and pictures of README / docs work from the wiki too."""
    def repl(m):
        bang, label, target = m.group(1), m.group(2), m.group(3)
        if re.match(r"[a-z]+:", target) or target.startswith("#"):
            if target.startswith("#"):
                return f"{bang}[{label}](https://github.com/{REPO}#{target[1:]})"
            return m.group(0)
        target = target.lstrip("./")
        return f"{bang}[{label}]({(RAW if bang else BLOB) + target})"
    md = re.sub(r"(!?)\[([^\]]*)\]\(([^)\s]+)\)", repl, md)
    md = re.sub(r'(src|href)="(docs/[^"]+)"', lambda m: f'{m.group(1)}="{(RAW if m.group(1) == "src" else BLOB) + m.group(2)}"', md)
    return md


def load_specs():
    data = tomllib.loads((ROOT / "specs" / "features.toml").read_text(encoding="utf-8"))
    defaults = data.pop("defaults", {})
    specs = {}
    for area, items in data.items():
        for name, spec in items.items():
            full = {**defaults, **spec, "id": f"{area}.{name}"}
            specs[full["id"]] = full
    return specs


def menu_rows():
    """[(group, tab, section, label, kind, maturity, risky, text)] in menu order, sub-page rows included."""
    groups, rows_by_page = lf.collect()
    out = []
    for group, pages in groups:
        for name, page, entries in pages:
            section = ""
            for e in entries or []:
                if e[0] == "sec":
                    section = e[1]
                elif e[0] == "row":
                    r = e[2] or (e[1], "row", "Released", "")
                    out.append((group, name, section, e[1], r[1], r[2].split(", ")[0], "risky" in r[2], r[3]))
                else:
                    for r in rows_by_page.get(e[2]) or []:
                        out.append((group, name, section, "› " + lf.c_text(r[0]), r[1], r[2].split(", ")[0], "risky" in r[2], r[3]))
    return out


def builtin_mods():
    """[(folder, name, first guide line)] of mods-builtin/scripts."""
    out = []
    for d in sorted((ROOT / "mods-builtin" / "scripts").iterdir()):
        man = d / "manifest.ini"
        if not man.exists():
            continue
        name = re.search(r"^name\s*=\s*(.+)$", man.read_text(encoding="utf-8"), re.M)
        guide = d / "guide.txt"
        line = ""
        if guide.exists():
            steps = [l for l in guide.read_text(encoding="utf-8").splitlines() if l and not l.startswith(("#", "title:"))]
            line = steps[0] if steps else ""
        out.append((d.name, name.group(1).strip() if name else d.name, line))
    return out


# ---- checks (release gate) --------------------------------------------------------------------------------------

def check_specs(specs, rows, mods):
    problems = []
    seen = set()
    for x in tomllib.loads((ROOT / "specs" / "research.toml").read_text(encoding="utf-8")).get("topic", []):
        if x.get("id") in seen:
            problems.append(f"research {x.get('id')}: the id is used twice")
        seen.add(x.get("id"))
        if x.get("status") not in ("open", "blocked", "solved", "rejected"):
            problems.append(f"research {x.get('id')}: status must be open, blocked, solved or rejected")
        for f in ("area", "title", "known", "next", "sources"):
            if not str(x.get(f, "")).strip():
                problems.append(f"research {x.get('id')}: '{f}' is missing")
    where = {(r[1], r[3]) for r in rows}
    folders = {m[0] for m in mods}
    for sid, s in specs.items():
        if not re.fullmatch(r"[a-z]+\.[a-z0-9-]+", sid):
            problems.append(f"{sid}: the id must be area.name in lower case")
        if "mod" in s:
            if s["mod"] not in folders:
                problems.append(f"{sid}: no built-in mod '{s['mod']}'")
        elif (s.get("tab"), s.get("row")) not in where:
            problems.append(f"{sid}: no row '{s.get('row')}' on tab '{s.get('tab')}' (renamed or moved?)")
        for f in SPEC_FIELDS + ["test", "reviewed"]:
            if not str(s.get(f, "")).strip():
                problems.append(f"{sid}: '{f}' is missing")
        if s.get("risk") not in ("normal", "risky"):
            problems.append(f"{sid}: risk must be normal or risky")
        if not s.get("builds"):
            problems.append(f"{sid}: no supported builds")
        if s.get("save"):
            for f in SAVE_FIELDS:
                if not str(s.get(f, "")).strip():
                    problems.append(f"{sid}: changes the save, so '{f}' is required")
        row = next((r for r in rows if (r[1], r[3]) == (s.get("tab"), s.get("row"))), None)
        if row and row[6] != (s.get("risk") == "risky"):
            problems.append(f"{sid}: the menu marks the row {'risky' if row[6] else 'normal'}, the spec says {s.get('risk')}")
    return problems


# ---- the specs for the menu's context panel (0.8.3, uniform tooltips) ----------------------------------------------

def c_str(s):
    out = []
    for b in s.encode("utf-8"):
        c = chr(b)
        if c in '"\\':
            out.append("\\" + c)
        elif 32 <= b < 127:
            out.append(c)
        else:
            out.append("\\%03o" % b)
    return '"' + "".join(out) + '"'


def specs_inc(specs):
    lines = ["// Generated by tools/build_wiki.py from specs/features.toml: shown in the menu's context panel. Do not edit.",
             "// tab, row (as the menu shows them), feature id, preconditions, failure behaviour"]
    for sid in sorted(specs):
        s = specs[sid]
        if "mod" in s:
            continue
        lines.append("{" + ", ".join(c_str(x) for x in (s["tab"], s["row"], sid, s["pre"], s["failure"])) + "},")
    return "\n".join(lines) + "\n"


# ---- pages ------------------------------------------------------------------------------------------------------

def spec_table(s):
    lines = ["| Property | Definition |", "|---|---|", f"| Feature ID | `{s['id']}` |"]
    for f in SPEC_FIELDS:
        lines.append(f"| {LABELS[f]} | {s[f]} |")
    lines.append(f"| {LABELS['risk']} | {s['risk'].capitalize()} |")
    lines.append(f"| {LABELS['builds']} | {', '.join(s['builds'])} |")
    if s.get("save"):
        for f in SAVE_FIELDS:
            lines.append(f"| {LABELS[f]} | {s[f]} |")
    lines.append(f"| {LABELS['test']} | {s['test']} |")
    lines.append(f"| {LABELS['reviewed']} | {s['reviewed']} |")
    return "\n".join(lines)


BUILD_PROBLEMS = []  # found while the pages are built (Lua API index)


def build(out_dir):
    sections = readme_sections()
    specs = load_specs()
    rows = menu_rows()
    mods = builtin_mods()
    by_row = {(s.get("tab"), s.get("row")): s for s in specs.values() if "mod" not in s}
    pages = {}
    problems = BUILD_PROBLEMS
    note = "\n\n---\n<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>\n"
    groups = []
    for r in rows:
        if r[0] not in groups:
            groups.append(r[0])

    # Home and sidebar
    counts = {lvl: sum(1 for r in rows if r[5] == lvl) for lvl, _ in lf.LEVELS}
    pages["Home"] = "\n".join([
        "# VINCØ wiki",
        "",
        "VINCØ is a mouse-and-keyboard mod menu and **mod loader** for GTA VI (story mode, game build 1.0.2.1): about "
        f"{len(rows)} menu rows, widgets for the game screen and Lua mods with their own pages. This wiki is built from "
        "the repository, so it matches the release it was made with.",
        "",
        "## Start here",
        "",
        "- [[Installation]] – what you need and how to install",
        "- [[Controls and menu|Controls-and-menu]] – keys, mouse, how the menu works",
        "- [[Widgets]] – speedometer, navigation, weather, story meters, route arrows",
        "- [[Lua mods|Lua-mods]] – the built-in mods and writing your own",
        "- [[Known issues|Known-issues]] and [[Troubleshooting]]",
        "- [[FAQ]]",
        "",
        "## Every feature",
        "",
        "One page per menu group, every row with its maturity and, where written, its specification:",
        "",
        *[f"- [[{g}|Menu-{g}]]" for g in groups],
        "",
        f"Maturity of the {len(rows)} rows: " + ", ".join(f"{counts[l]} {l}" for l, _ in lf.LEVELS) + ". See [[Feature maturity|Feature-maturity]].",
        "",
        "## Quality",
        "",
        f"- [[Feature specifications|Feature-specifications]] – {len(specs)} features specified with acceptance criteria",
        "- [[In-game test matrix|In-game-test-matrix]] – what to test in game, and how",
        "- [[Runtime matrix|Runtime-matrix]] – game builds, layers and systems VINCØ runs on",
        "- [[Research database|Research-database]] – what is known, blocked and next, per topic",
        "- [[Roadmap]] – the way to 1.0",
        "",
        f"Download: [Releases](https://github.com/{REPO}/releases) · Source and README: [{REPO}](https://github.com/{REPO})",
    ])
    pages["_Sidebar"] = "\n".join([
        "**[[Home]]**", "", "**Use**", "- [[Installation]]", "- [[Controls and menu|Controls-and-menu]]", "- [[Widgets]]",
        "- [[Lua mods|Lua-mods]]", "- [[Labs and risky rows|Labs-and-risky-rows]]", "", "**Menu**",
        *[f"- [[{g}|Menu-{g}]]" for g in groups], "", "**Quality**", "- [[Feature maturity|Feature-maturity]]",
        "- [[Feature specifications|Feature-specifications]]", "- [[In-game test matrix|In-game-test-matrix]]",
        "- [[Runtime matrix|Runtime-matrix]]", "- [[Research database|Research-database]]", "- [[Lua API index|Lua-API-index]]", "- [[Roadmap]]", "- [[Beta programme|Beta-programme]]",
        "", "**Help**", "- [[Known issues|Known-issues]]", "- [[Troubleshooting]]", "- [[FAQ]]",
        "- [[Privacy and safety|Privacy-and-safety]]", "- [[Building]]", "- [[Credits and licences|Credits-and-licences]]",
    ])

    # Pages taken from README sections
    def from_readme(title, *names, intro=""):
        parts = [f"# {title}", ""] + ([intro, ""] if intro else [])
        for n in names:
            if n in sections:
                parts += [f"## {n}" if len(names) > 1 else "", fix_links(sections[n]), ""]
        pages[page_name(title)] = "\n".join(parts).replace("\n\n\n", "\n\n")
    from_readme("Installation", "Compatibility", "Quick start")
    from_readme("Controls and menu", "Controls", "Using the menu")
    from_readme("Widgets", "Widgets")
    from_readme("Labs and risky rows", "Labs and risky rows")
    from_readme("Known issues", "Known issues and work in progress")
    from_readme("Troubleshooting", "Logs and troubleshooting")
    from_readme("Privacy and safety", "Privacy and safety")
    from_readme("Building", "Building by hand and tests")
    from_readme("Credits and licences", "Sources, licences and checksums", "Special thanks", "Licence and legal")

    # Lua mods: the built-in ones and the API reference
    api = (ROOT / "docs" / "lua-api.md").read_text(encoding="utf-8")
    api = re.sub(r"^# .*\n", "", api, count=1)
    spec_of_mod = {s["mod"]: s for s in specs.values() if "mod" in s}
    lines = ["# Lua mods", "", "VINCØ loads Lua mods from `mods\\scripts` (one folder each, `main.lua` + `manifest.ini`). "
             "The release brings these built-in mods, all **off** until you switch them on in *MODS › Built-in*; all "
             "are in testing.", "", "| Mod | Folder | What it does | Spec |", "|---|---|---|---|"]
    for folder, name, line in mods:
        s = spec_of_mod.get(folder)
        lines.append(f"| {name} | `{folder}` | {line} | {f'[`{s['id']}`](Feature-specifications#{anchor(s['id'])})' if s else '–'} |")
    lines += ["", "# Lua API reference", "", fix_links(api)]
    pages["Lua-mods"] = "\n".join(lines)

    # Lua API index (0.8.5): generated from the registrations in menu/luahost.cpp; every function must be in lua-api.md
    src = (ROOT / "menu" / "luahost.cpp").read_text(encoding="utf-8")
    raw_api = (ROOT / "docs" / "lua-api.md").read_text(encoding="utf-8")
    tables = {m.group(1): re.findall(r'\{"(\w+)",\s*(\w+)\}', m.group(2))
              for m in re.finditer(r"static const luaL_Reg (\w+)\[\] = \{([^;]*?)\{nullptr, nullptr\}\};", src)}
    perm_of = {}
    for m in re.finditer(r'static const char\* const (\w+)\[\] = \{([^}]*)\};', src[src.index("permissions() {"):]):
        for f in re.findall(r'"(\w+)"', m.group(2)):
            perm_of[f] = m.group(1)
    prefix = {"vh": "vh.", "page": "page:", "json": "vh.json.", "store": "vh.store.", "hud": "vh.hud."}
    lines = ["# Lua API index", "", "Every function a Lua mod can call, generated from the registrations in "
             f"[`menu/luahost.cpp`]({BLOB}menu/luahost.cpp). The descriptions are in [[Lua mods|Lua-mods]] (from "
             "`docs/lua-api.md`). **Permission**: the `manifest.ini` line a mod needs for it when it has a `permissions` "
             "line (without one, everything is allowed).", "", "| Function | Permission |", "|---|---|"]
    count = 0
    for table in ("vh", "page", "json", "store", "hud"):
        for name, _ in sorted(tables.get(table, [])):
            full = prefix[table] + name
            short = ("." if table != "page" else ":") + name + "("
            if full not in raw_api and short not in raw_api:
                problems.append(f"Lua API: {full} is registered in luahost.cpp but not described in docs/lua-api.md")
            lines.append(f"| `{full}` | {perm_of.get(name, '–')} |")
            count += 1
    if count < 60:
        problems.append(f"Lua API index: only {count} functions found in luahost.cpp - the parser needs a look")
    lines += ["", f"{count} functions."]
    pages["Lua-API-index"] = "\n".join(lines)

    # Menu pages: one per group
    for g in groups:
        lines = [f"# Menu: {g}", "", "Every row of this group as the menu shows it. **Maturity**: see [[Feature maturity|Feature-maturity]]. "
                 "**Spec**: the feature's specification with acceptance criteria, where written.", ""]
        tab = sec = None
        for r in rows:
            if r[0] != g:
                continue
            if r[1] != tab:
                tab, sec = r[1], None
                lines += ["", f"## {tab}", ""]
            if r[2] != sec:
                sec = r[2]
                lines += ["", f"**{sec}**" if sec else "", "", "| Row | Kind | Maturity | Risk | Spec |", "|---|---|---|---|---|"]
            s = by_row.get((r[1], r[3]))
            spec = f"[`{s['id']}`](Feature-specifications#{anchor(s['id'])})" if s else "–"
            lines.append(f"| {r[3]} | {r[4]} | {r[5]} | {'risky' if r[6] else 'normal'} | {spec} |")
        pages[f"Menu-{g}"] = re.sub(r"\n{3,}", "\n\n", "\n".join(lines))

    # Feature maturity
    pages["Feature-maturity"] = "\n".join([
        "# Feature maturity", "",
        "One set of levels for the menu list, the README and this wiki. The level is read from each row's own text in the "
        "menu source (`tools/list_features.py`), so it never claims more than the menu says.", "",
        "| Level | Meaning | Rows |", "|---|---|---|",
        *[f"| **{l}** | {d} | {counts[l]} |" for l, d in lf.LEVELS], "",
        "**Risk** is separate: *risky* rows can change the rest of the playthrough and ask before they run "
        f"({sum(1 for r in rows if r[6])} rows).", "",
        "A row moves up when its in-game test passes and the row text records the date (*Testing* or *Released* → "
        "*Stable*); a Lab row leaves Labs only after an in-game test with a log line that proves the effect.",
    ])

    # Feature specifications
    lines = ["# Feature specifications", "",
             "Each feature gets a short specification with clear acceptance criteria. Source: "
             f"[`specs/features.toml`]({BLOB}specs/features.toml). Features that change the save carry three more "
             "criteria (what is written, after a reload, undo).", "",
             f"{len(specs)} of {len(rows)} menu rows (and built-in mods) are specified so far; the rest show *–* on the "
             "menu pages. Every new feature gets one.", ""]
    for sid in sorted(specs):
        s = specs[sid]
        where = f"built-in Lua mod `{s['mod']}`" if "mod" in s else f"{s['tab']} › {s['row']}"
        lines += [f"## {sid}", "", f"*{where}*", "", spec_table(s), ""]
    pages["Feature-specifications"] = "\n".join(lines)

    # In-game test matrix
    lines = ["# In-game test matrix", "",
             "What still needs an in-game test, by group: every *Testing* and *Lab* row, and every specified feature. "
             "Report results in an issue (game build, layer such as VODKA, what you saw, the log).", "",
             "| Group | Tab | Feature | Maturity | How to test |", "|---|---|---|---|---|"]
    for r in rows:
        s = by_row.get((r[1], r[3]))
        if r[5] not in ("Testing", "Lab", "Known gap") and not s:
            continue
        how = s["test"] if s else (re.split(r"(?<=\.)\s", r[7].strip())[0][:160] if r[7].strip() else "Use the row and check the log.")
        feat = f"[{r[3]}](Feature-specifications#{anchor(s['id'])})" if s else r[3]
        lines.append(f"| {r[0]} | {r[1]} | {feat} | {r[5]} | {how.replace('|', '/')} |")
    for folder, name, _ in mods:
        s = spec_of_mod.get(folder)
        lines.append(f"| MODS | Built-in | {f'[{name}](Feature-specifications#{anchor(s['id'])})' if s else name} | Testing | "
                     f"{s['test'] if s else 'Switch it on in MODS › Built-in and follow its guide.'} |")
    pages["In-game-test-matrix"] = "\n".join(lines)

    # Runtime matrix (specs/runtime.toml)
    runs = tomllib.loads((ROOT / "specs" / "runtime.toml").read_text(encoding="utf-8")).get("run", [])
    mark = {"confirmed": "✅ confirmed", "expected": "❔ expected, not tested", "unsupported": "⛔ not supported"}
    lines = ["# Runtime matrix", "",
             "Where VINCØ runs: game build × layer × system, and how sure we are. Source: "
             f"[`specs/runtime.toml`]({BLOB}specs/runtime.toml). Tried another combination? Please "
             f"[open an issue](https://github.com/{REPO}/issues) with the first lines of `ViceLogs\\ViceHook_<date>.log`.", "",
             "| Game build | Layer | System | Status | Since | VINCØ versions | Notes |", "|---|---|---|---|---|---|---|"]
    for r in runs:
        lines.append(f"| {r['build']} | {r['layer']} | {r['system']} | {mark.get(r['status'], r['status'])} | "
                     f"{r.get('since') or '–'} | {r.get('versions') or '–'} | {r.get('notes', '')} |")
    lines += ["", "Supported game builds are listed in one place in the source, `menu/compat.h`; SETTINGS › About shows "
              "whether the running build is one of them."]
    pages["Runtime-matrix"] = "\n".join(lines)

    # Research database (specs/research.toml)
    topics = tomllib.loads((ROOT / "specs" / "research.toml").read_text(encoding="utf-8")).get("topic", [])
    order = {"open": 0, "blocked": 1, "solved": 2, "rejected": 3}
    lines = ["# Research database", "",
             "Every research topic in one place: what is known, what blocks it and what comes next. Source: "
             f"[`specs/research.toml`]({BLOB}specs/research.toml). Facts from GPL projects are used as facts only, never "
             "their code. Natives are never guessed.", ""]
    for status in ("open", "blocked", "solved", "rejected"):
        group = [x for x in topics if x["status"] == status]
        if not group:
            continue
        lines += [f"## {status.capitalize()} ({len(group)})", "", "| Topic | Area | Known | Next | Sources |", "|---|---|---|---|---|"]
        for x in sorted(group, key=lambda x: (x["area"], x["title"])):
            lines.append(f"| **{x['title']}** `{x['id']}` | {x['area']} | {x['known']} | {x['next']} | {x['sources']} |")
        lines.append("")
    pages["Research-database"] = "\n".join(lines)

    # Roadmap and FAQ
    pages["Roadmap"] = fix_links((ROOT / "ROADMAP.md").read_text(encoding="utf-8"))
    pages["Beta-programme"] = fix_links((ROOT / "docs" / "BETA.md").read_text(encoding="utf-8"))
    pages["FAQ"] = "\n".join([
        "# FAQ", "",
        "**Which game version?** Build 1.0.2.1 of GTA VI on PC, story mode. Other builds: the menu says so and switches "
        "off what it cannot check.", "",
        "**Do I need a layer?** Yes, VINCØ runs inside a layer that loads `.asi` mods (see [[Installation]]).", "",
        "**Is it safe for my save?** Rows that can change the rest of the playthrough are *risky* and ask first; the menu "
        "warns when the game saves with Lua mods on. Keep a copy of your save before trying Lab rows.", "",
        "**Online?** No. Story mode only.", "",
        "**Where are the logs?** `mods\\ViceLogs` (see [[Troubleshooting]]).", "",
        "**A row does nothing.** Check its maturity on the menu pages and the [[Known issues|Known-issues]]; then open an "
        f"issue with the log: [issues](https://github.com/{REPO}/issues).", "",
        "**Can I write my own mod?** Yes: a folder in `mods\\scripts` with `main.lua` and `manifest.ini`; see [[Lua mods|Lua-mods]].",
    ])

    out_dir.mkdir(parents=True, exist_ok=True)
    result = {}
    for name, text in pages.items():
        body = text.rstrip() + (note if not name.startswith("_") else "\n")
        result[name + ".md"] = body
    return result, specs, rows, mods


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", default=str(ROOT / "docs" / "wiki"))
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    out = pathlib.Path(args.out)
    pages, specs, rows, mods = build(out)
    problems = check_specs(specs, rows, mods) + BUILD_PROBLEMS
    inc = ROOT / "menu" / "feature_specs.inc"
    if args.check:
        if not inc.exists() or inc.read_text(encoding="utf-8") != specs_inc(specs):
            problems.append("menu/feature_specs.inc is not current: run tools/build_wiki.py")
        for name, text in pages.items():
            f = out / name
            if not f.exists() or f.read_text(encoding="utf-8") != text:
                problems.append(f"docs/wiki/{name} is not current: run tools/build_wiki.py")
        for p in problems:
            print("build_wiki: " + p)
        print(f"build_wiki: {'FAIL' if problems else 'PASS'} - {len(specs)} specs, {len(pages)} pages")
        return 1 if problems else 0
    if problems:
        for p in problems:
            print("build_wiki: " + p)
        return 1
    for old in out.glob("*.md"):
        if old.name not in pages:
            old.unlink()
    for name, text in pages.items():
        (out / name).write_text(text, encoding="utf-8", newline="\n")
    inc.write_text(specs_inc(specs), encoding="utf-8", newline="\n")
    print(f"build_wiki: {len(pages)} pages, {len(specs)} specs -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
