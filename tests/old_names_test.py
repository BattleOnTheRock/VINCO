"""No name of the time before 1.0.0 is left in a published file, but for credits, the history and places marked on purpose.

    python -I tests/old_names_test.py [root]            no file but those of the list OPEN holds one
    python -I tests/old_names_test.py [root] --final    nothing at all is open any more (release)

A line may hold an old name when
  - a comment says "old names on purpose" (code that has to know the old files). It counts for its own line and those below it up to
    the next empty one; in the first three lines of a file, or as "old names on purpose, whole file" in the first 40, for all of it;
  - it is a credit: it, or a line beside it, names the author or the project's address;
  - it says for whom something was made ("made for ViceHook", "a plugin for ViceHook"), or names it beside the other loaders whose mods can run;
  - it only names the source files menu/vinco_ui.h and tests/viceuitest.cpp while they are there (they get their new names last;
    with --final this does not count);
  - it is the key min_vicehook in the test mods of the Lua contract: it is still read, for mods of others;
  - it stands on a credits page, or in the history of the releases up to 0.10.0.
"""
# old names on purpose, whole file
import fnmatch
import importlib.util
import pathlib
import re
import sys

sys.dont_write_bytecode = True
OLD = re.compile(r"(?<!ser)(?<!de)vice(?:hook|menu|logs|console|trace|_?ui)", re.I)
MARK = re.compile(r"old names? on purpose", re.I)
WHOLE = re.compile(MARK.pattern + ", whole file", re.I)
OLD_KEY = re.compile(r"\s*min_vicehook\s*=")
CREDIT = re.compile(r"Ethan Aldrich|0x000NULL", re.I)
MADE_FOR = re.compile(r"(?:made|gemacht|hechos?|hizo|creados?) (?:for|für|para) ViceHook|für ViceHook gemacht|plugins? (?:for|für|para) ViceHook|(?:VISE|ScriptHook VI)[^.]{0,20} ViceHook|ViceHook(?:,| and| und| y| or| oder| o) VISE", re.I)
CREDIT_PAGES = {"NOTICE.md", "CREDITS.md", "licences.tsv", "docs/wiki/Credits-and-licences.md"}
TEXT = {".md", ".txt", ".c", ".cpp", ".h", ".hpp", ".inc", ".in", ".asm", ".py", ".ps1", ".bat", ".lua", ".ini", ".toml", ".tsv", ".json", ".yml", ".html", ".cmake", ""}
ENGINE = "VINCO/foreign/ViceHook.dll"  # our own: plugins made for that loader ask Windows for a file of this name
SOURCES = {}  # source files that still wait for their new names: none since 2026-12-24

OPEN = set()  # files that may still hold an old name: none since 2026-12-24, and none comes in any more


def found(name, text):
    """(line number, line) for every line of a file that holds an old name it should not hold; line 0 is the file's own name."""
    out = [(0, "the name of the file")] if OLD.search(name.rsplit("/", 1)[-1]) and not name.endswith(ENGINE) else []
    lines = text.splitlines()
    if name in CREDIT_PAGES or any(map(MARK.search, lines[:3])) or any(map(WHOLE.search, lines[:40])):
        return out
    marked = False
    for n, line in enumerate(lines, 1):
        if name == "CHANGELOG.md" and re.search(r"Release 0\.\d+\.\d+", line):
            break  # history from here on
        marked = bool(line.strip()) and (marked or bool(MARK.search(line)))
        if name.startswith("tests/lua-contract/") and OLD_KEY.match(line):
            continue
        if OLD.search(line) and not marked and not MADE_FOR.search(line) and not CREDIT.search("\n".join(lines[max(n - 2, 0):n + 1])):
            out.append((n, line.strip()))
    return out


def published(root):
    """The files of the public repository: what tools/export_public_repo.py lists; in a public copy every file but those .gitignore leaves
    out, as build folders of any name."""
    spec = importlib.util.spec_from_file_location("check_licences", pathlib.Path(__file__).resolve().parent.parent / "tools" / "check_licences.py")
    tool = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(tool)
    return tool.published(root)[0]


def search(root, names, final=False):
    still = [stem for stem, file in SOURCES.items() if not final and (root / file).is_file()]
    out = {}
    for name in names:
        path = root / name
        text = path.read_text(encoding="utf-8", errors="replace") if path.suffix.lower() in TEXT and path.is_file() else ""
        for stem in still:
            text = re.sub(rf"\b{stem}\b", "", text)
        hits = found(name, text)
        if hits:
            out[name] = hits
    return out


def self_test():
    name = "Vice" + "Hook"
    mark, top = "Old names on purpose", "x\nx\nx\n"
    cases = [("a.cpp", f'load("{name}.dll");', 1), ("a.cpp", f'{top}load("{name}.dll");  // {mark}', 0), ("a.cpp", f'{top}// {mark}: 0.10.0\nload("{name}.dll");\nload("{name}.dll");\n\n{name}', 1),
             ("a.cpp", f"// the takeover. {mark}: it knows them.\n\n\n\n{name}\n{name}", 0), ("a.cpp", f"{top}// {mark}, whole file\n\n{name}\n\n{name}", 0),
             ("tests/lua-contract/mods/a/manifest.ini", "min_vice" + "hook = 0.12.0", 0), ("mods-builtin/scripts/a/manifest.ini", "min_vice" + "hook = 0.12.0", 1),
             ("a.cpp", f"wurde für {name} gemacht, se hizo para {name}", 0), (f"{name}_X.tsv", "", 1), (f"VINCO/foreign/{name}.dll", "", 0), (f"VINCO/{name}.dll", "", 1), ("README.md", f"a menu on [{name}](x) by Ethan Aldrich", 0),
             ("README.md", f"please never ask {name}", 1), ("README.md", f"Plugins made for {name} do not run", 0), ("lang/de.txt", f"Plugin for {name} => Plugin für {name}", 0), ("a.md", f"scripts for VISE and {name}", 0), ("a.md", f"start {name}, then the menu", 1), ("NOTICE.md", name, 0), ("a.txt", f"by {name}\n(c) Ethan Aldrich\n{name}\nx\n{name}", 1),
             ("CHANGELOG.md", f"- Release 1.0.0\n- {name}\n- Release 0.10.0\n- {name}", 1), ("menu/a.inc", "min_vice" + "hook, vice" + "_ui.h", 1), ("a.md", "ViceTweaks, Vice Living, Vice City", 0),
             ("a.cpp", "serviceMenu(); deviceUi();", 0)]
    for file, text, wanted in cases:
        got = found(file, text)
        assert len(got) == wanted, (file, text, got)


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    final = "--final" in sys.argv
    given = [a for a in sys.argv[1:] if not a.startswith("--")]
    root = pathlib.Path(given[0] if given else pathlib.Path(__file__).resolve().parent.parent).resolve()
    self_test()
    names = published(root)
    hits = search(root, names, final)
    faults = {f: h for f, h in hits.items() if final or not any(fnmatch.fnmatchcase(f, o) for o in OPEN)}
    for f, h in faults.items():
        print(f"FAIL {f}: {len(h)} lines with an old name: {', '.join(str(n) for n, _ in h[:20])}{' ...' if len(h) > 20 else ''}" + (f"; line {h[0][0]}: {h[0][1][:120]}" if final else ""))
    if faults:
        print(f'old_names_test: FAIL ({len(faults)} files). Use the new name (VINCOHook.dll, VINCO.asi, VINCO_..., mods/VINCO/logs, min_vinco). '
              f'Must the code know the old one: a comment "old names on purpose" right above it')
        return 1
    clean = sorted(o for o in OPEN if not fnmatch.filter(hits, o))
    if clean:
        print("clean now, take them out of the list OPEN: " + ", ".join(clean))
    print(f"old_names_test: PASS ({len(names)} files, {sum(map(len, hits.values()))} lines in {len(hits)} files still open for the release)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
