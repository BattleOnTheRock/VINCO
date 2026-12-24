"""The functions a Lua mod has, read out of the host's own table: the rows of menu/lua/*.cpp.

    python -I tools/lua_api.py                 lists them: name, permission, arguments, answer
    python -I tools/lua_api.py --check         do the code, docs/lua-api.md and tests/lua-contract/api-contract.tsv name the same?
    python -I tools/lua_api.py --self-test     does the check notice the faults it is there for?

A row stands on a line of its own:  {"marker_add", vhMarkerAdd, nullptr, "vector, [style = \\"waypoint\\"]", "id or nil"},
that is name, C++ function (nullptr: written in Lua), permission or nullptr, arguments, answer. A chapter counts when apiChapters() in
menu/lua/api.cpp names it. Other tools take the rows from read_api(). Nothing is written. Exit code 1: a difference.
"""
import argparse
import dataclasses
import pathlib
import re
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGE, CONTRACT = "docs/lua-api.md", "tests/lua-contract/api-contract.tsv"
TEXT = r'"((?:[^"\\]|\\.)*)"'
ROW = re.compile(r"^    \{" + TEXT + r', (\w+), (?:nullptr|"(\w+)"), ' + TEXT + ", " + TEXT + r"\},", re.M)
CHAPTER = re.compile(r"^ApiChapter (\w+)\(\) \{ return \{" + TEXT, re.M)
NO_FUNCTION = {"vh.mod"}  # a table of four texts, so it has no row


@dataclasses.dataclass(frozen=True)
class Entry:
    name: str           # "marker_add", "store.get", "page:toggle"
    permission: str     # "" for none
    arguments: str
    answer: str
    chapter: str
    file: str           # menu/lua/api_map.cpp

    @property
    def full(self): return self.name if self.name.startswith("page:") else "vh." + self.name


def read_api(root=ROOT):
    """(the functions of all chapters in use, in the order of the chapters; the names of rows in chapters nobody uses)"""
    folder, chapters = pathlib.Path(root) / "menu" / "lua", {}
    for file in sorted(folder.glob("*.cpp")):
        text = file.read_text(encoding="utf-8")
        rows, maker = ROW.findall(text), CHAPTER.search(text)
        loose = len(re.findall(r'^\s*\{"[\w.:]+", *\w+, *(?:nullptr|")', text, re.M))
        if loose != len(rows) or bool(rows) != bool(maker):
            raise SystemExit(f"{file}: {loose} rows, {len(rows)} of them in the fixed form, {'one' if maker else 'no'} chapter")
        if rows:
            plain = [[re.sub(r"\\(.)", r"\1", part) for part in row] for row in rows]
            chapters[maker[1]] = [Entry(n, p, a, r, maker[2], f"menu/lua/{file.name}") for n, _, p, a, r in plain]
    used = re.search(r"all = \{([^}]*)\};", (folder / "api.cpp").read_text(encoding="utf-8"))
    order = re.findall(r"(\w+)\(\)", used[1]) if used else []
    if not order or not set(order) <= set(chapters):
        raise SystemExit(f"{folder / 'api.cpp'}: apiChapters() was not understood: {order}")
    return [e for name in order for e in chapters[name]], [e.name for name in chapters if name not in order for e in chapters[name]]


def faults(root=ROOT):
    """What does not fit together, one sentence each."""
    root, (entries, unused) = pathlib.Path(root), read_api(root)
    found, names = [], [e.name for e in entries]
    found += [f"{n}: twice in the table" for n in sorted({n for n in names if names.count(n) > 1})]
    page = (root / PAGE).read_text(encoding="utf-8")
    known, tables = {e.full for e in entries} | NO_FUNCTION, {"vh." + n.split(".")[0] for n in names if "." in n}
    told = set(re.findall(r"(?<![\w.:/\\])(?:vh\.[a-z_0-9]+(?:\.[a-z_0-9]+)?|page:[a-z_0-9]+)", page))
    found += [f"{PAGE}: {e.full} is missing ({e.file})" for e in entries if e.full not in told]
    for name in sorted(told - known - tables):
        if name.startswith("vh.mod.") or (name.endswith("_") and name + "*" in page and any(k.startswith(name) for k in known)):
            continue
        found.append(f"{PAGE}: {name} is no function of the host" + (" yet: its chapter is not used" if name[3:] in unused else ""))
    if (root / CONTRACT).exists():
        rows = [line.split("\t") for line in (root / CONTRACT).read_text(encoding="utf-8").splitlines()[1:] if line]
        wanted, have = {r[0]: (r[3] if len(r) > 3 else "") for r in rows}, {e.name: e.permission for e in entries}
        found += [f"{CONTRACT}: {n} is {'only there' if n in wanted else 'missing'}" for n in sorted(wanted.keys() ^ have.keys())]
        found += [f"{n}: permission \"{have[n]}\", in {CONTRACT} \"{wanted[n]}\"" for n in sorted(wanted.keys() & have.keys()) if wanted[n] != have[n]]
    return found


def self_test():
    good = {"menu/lua/api.cpp": "    static const std::vector<ApiChapter> all = {aApi()};\n",
            "menu/lua/api_a.cpp": '    {"log", vhLog, nullptr, "...", "nothing"},\n    {"store.get", storeGet, nullptr, "key, [d = \\"x\\"]", "value"},\n'
                                  '    {"page:key", nullptr, "menu", "id", "row number"},\n};\nApiChapter aApi() { return {"A", entries, 3}; }\n',
            PAGE: "`vh.log`, `vh.store.get`, `page:key`, `vh.mod.name`, all `vh.store`\n",
            CONTRACT: "name\targuments\tgives\tpermission\nlog\t\t\t\nstore.get\t\t\t\npage:key\t\t\tmenu\n"}
    cases = [("everything fits", {}, None),
             ("a function the page forgets", {PAGE: "`vh.log`, `page:key`\n"}, "vh.store.get is missing"),
             ("a function that is not there", {PAGE: good[PAGE] + "`vh.lgo`"}, "vh.lgo is no function"),
             ("another permission", {CONTRACT: good[CONTRACT].replace("menu", "cash")}, 'permission "menu"'),
             ("a function the contract does not know", {CONTRACT: good[CONTRACT].replace("log\t\t\t\n", "")}, "log is missing"),
             ("no contract any more", {CONTRACT: None}, None),
             ("a chapter nobody uses", {"menu/lua/api_b.cpp": '    {"new", vhNew, nullptr, "", "x"},\n};\nApiChapter bApi() { return {"B", entries, 1}; }\n',
                                        PAGE: good[PAGE] + "`vh.new`"}, "vh.new is no function of the host yet"),
             ("a row in another form", {"menu/lua/api_a.cpp": good["menu/lua/api_a.cpp"].replace('"...", "nothing"}', '"..."}')}, "in the fixed form")]
    failed = 0
    for what, change, wanted in cases:
        with tempfile.TemporaryDirectory() as folder:
            for name, text in {**good, **change}.items():
                if text is not None:
                    (pathlib.Path(folder) / name).parent.mkdir(parents=True, exist_ok=True)
                    (pathlib.Path(folder) / name).write_text(text, encoding="utf-8")
            try:
                got = faults(folder)
            except SystemExit as e:
                got = [str(e)]
        fine = got == [] if wanted is None else len(got) == 1 and wanted in got[0]
        failed += not fine
        print(f"{'pass' if fine else 'FAIL'}  {what}{'' if fine else ': ' + repr(got)}")
    print(f"lua_api self-test: {'FAIL' if failed else 'PASS'} ({len(cases)} cases)")
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--source", type=pathlib.Path, default=ROOT, help="another copy of the repository")
    options = parser.parse_args()
    if options.self_test:
        return self_test()
    entries, unused = read_api(options.source)
    if not options.check:
        for e in entries:
            print(f"{e.full}({e.arguments}) -> {e.answer}" + (f"   permission {e.permission}" if e.permission else ""))
        return 0
    found = faults(options.source)
    print("\n".join(found + [f"lua_api: {'FAIL' if found else 'PASS'} ({len(entries)} functions"
                             + (f", {len(unused)} more in chapters nobody uses yet: {', '.join(unused)}" if unused else "") + ")"]))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
