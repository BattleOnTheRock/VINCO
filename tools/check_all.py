#!/usr/bin/env python3
"""Everything in the source that a tool makes, asked in one go: is each file what its tool would write today?

    python -I tools/check_all.py                 every check; one line each, and for what is old the command that writes it anew
    python -I tools/check_all.py --only wiki,features
    python -I tools/check_all.py --list          the names of the checks
    python -I tools/check_all.py --self-test

Writes nothing. Exit code 1: something is not current. The checks are the tools' own --check modes, which CTest and tools/release_gate.py
run one by one in other places; here they stand together, so that after a change one command says which made file fell behind. Two things
only this tool asks: whether the library files (the tables VINCO_*.tsv and thumbs/) are those of LIBRARY-SHA256SUMS.txt, and whether the
picture atlas of the source keeps its rules (tests/thumb_atlas_files_test.py, which else only reads the finished package).
The tables made from lists that are not in the source (names of models, words for clothes) need those lists:
python -I tests/open_data_test.py . --lists <folder>.
"""
import argparse
import concurrent.futures
import hashlib
import pathlib
import subprocess
import sys
import tempfile
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
SUMS = "LIBRARY-SHA256SUMS.txt"
# name, what is asked (a tool with its arguments, or a function of this file), what puts it right
CHECKS = [
    ("natives", ["tools/native_lists.py", "--check"], "python -I tools/native_lists.py"),
    ("used-natives", ["tools/used_natives.py", "--check"], "python -I tools/used_natives.py"),
    ("editor-file", ["tools/natives.py", "stubs", "--check"], "python -I tools/natives.py stubs"),
    ("lua-api", ["tools/lua_api.py", "--check"], "by hand: the rows in menu/lua/*.cpp, docs/lua-api.md and tests/lua-contract/api-contract.tsv have to name the same"),
    ("lua-reference", ["tools/lua_docs.py", "--check"], "python -I tools/lua_docs.py"),
    ("lists", ["tools/make_lists.py", "--check"], "python -I tools/make_lists.py"),
    ("regions", ["tools/make_regions.py", "--check"], "python -I tools/make_regions.py"),
    ("mod-map", ["tools/mod_map.py", "--check"], "python -I tools/mod_map.py"),
    ("mod-guide", ["tools/build_mod_guide.py", "--check"], "python -I tools/build_mod_guide.py; a sentence that is not translated belongs into lang/de.txt and lang/es.txt"),
    ("features", ["tools/list_features.py", "--check"], "python -I tools/list_features.py"),
    ("wiki", ["tools/build_wiki.py", "--check"], "python -I tools/build_wiki.py"),
    ("gallery-pages", ["tools/render_gallery.py", "--pages", "--check"], "python -I tools/render_gallery.py --pages"),
    ("release-drafts", ["tools/next_release.py"], "by hand: docs/releases/next.md and its two translations"),
    ("licences", ["tools/check_licences.py"], "by hand: a row in licences.tsv for each file it names"),
    ("library-sums", "library_sums", f"if the library was changed on purpose: python -I tools/check_all.py --write-sums, and say so in the release notes"),
    ("own-mods", ["tools/own_mods.py", "--check"], "build again: the build writes the list of VINCO's own mods itself (cmake/own_mods_list.cmake)"),
    ("atlas", ["tests/thumb_atlas_files_test.py", "."], "python -I tools/build_thumb_atlas.py ... (docs/DISCOVERY-LOGGER.md, Picture atlas)"),
]


def library_files(root):
    """The files of the picture and name library, as names from the source folder on."""
    root = pathlib.Path(root)
    tables = [f.name for f in root.glob("VINCO_*.tsv") if f.is_file()]
    pages = [f"thumbs/{f.name}" for f in (root / "thumbs").glob("*") if f.is_file()] if (root / "thumbs").is_dir() else []
    return sorted(tables + pages)


def sums_text(root):
    """LIBRARY-SHA256SUMS.txt as it would be written today: the lines that are no sums stay."""
    root, page = pathlib.Path(root), pathlib.Path(root) / SUMS
    head = [line for line in page.read_text(encoding="utf-8").splitlines() if line.startswith("#")] if page.is_file() else []
    return "\n".join(head + [f"{hashlib.sha256((root / name).read_bytes()).hexdigest()}  {name}" for name in library_files(root)]) + "\n"


def library_sums(root):
    """What is wrong between LIBRARY-SHA256SUMS.txt and the files it names; an empty list: nothing."""
    root, page = pathlib.Path(root), pathlib.Path(root) / SUMS
    if not page.is_file():
        return [f"{SUMS} is not there"] if library_files(root) else []
    wrong, listed = [], {}
    for number, line in enumerate(page.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        said, _, name = line.partition("  ")
        if len(said) != 64 or not name or name in listed:
            wrong.append(f"{SUMS}:{number}: not a line of the form '<64 hex digits>  <file>', or the file a second time")
            continue
        listed[name] = said
    there = set(library_files(root))
    for name in sorted(listed):
        if name not in there:
            wrong.append(f"{name}: in {SUMS}, but the file is not there")
        elif hashlib.sha256((root / name).read_bytes()).hexdigest() != listed[name]:
            wrong.append(f"{name}: is another file than the one {SUMS} names")
    wrong += [f"{name}: a library file that {SUMS} does not name" for name in sorted(there - set(listed))]
    return wrong


def ask(check, root):
    """(name, good, the lines it said, seconds, what puts it right)"""
    name, what, repair = check
    began = time.monotonic()
    if isinstance(what, str):
        said = globals()[what](root)
        good = not said
    else:
        run = subprocess.run([sys.executable, "-I", "-B", *what], cwd=root, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             encoding="utf-8", errors="replace")
        said, good = [line for line in run.stdout.splitlines() if line.strip()], run.returncode == 0
        if good and said and "SKIPPED" in said[-1]:
            good = None
    return name, good, said, time.monotonic() - began, repair


def run_all(checks, root, say=print):
    """Asks them side by side (each is a program of its own and writes nothing) and says the answers in the order of the list. -> exit code"""
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        answers = list(pool.map(lambda c: ask(c, root), checks))
    old = 0
    for name, good, said, seconds, repair in answers:
        if good:
            say(f"ok       {name:<15} {seconds:5.1f} s  {said[-1][:150] if said else ''}")
        elif good is None:
            say(f"not run  {name:<15} {seconds:5.1f} s  {said[-1][:150]}")
        else:
            old += 1
            say(f"OLD      {name:<15} {seconds:5.1f} s")
            for line in said[-12:]:
                say("           " + line[:300])
            say("           put right with: " + repair)
    say(f"check_all: {'FAIL, ' + str(old) + ' of ' + str(len(answers)) + ' not current' if old else 'PASS'} ({len(answers)} checks)")
    return 1 if old else 0


def self_test():
    cases = {}
    with tempfile.TemporaryDirectory(prefix="vinco-check-all-") as tmp:
        tmp = pathlib.Path(tmp)
        (tmp / "thumbs").mkdir()
        (tmp / "VINCO_A.tsv").write_bytes(b"a\n")
        (tmp / "thumbs" / "ped_0.png").write_bytes(b"p")
        (tmp / "notes.tsv").write_bytes(b"no library file\n")
        cases["a library without its sums is named"] = library_sums(tmp) == [f"{SUMS} is not there"]
        (tmp / SUMS).write_text("# a head that stays\n", encoding="utf-8")
        (tmp / SUMS).write_text(sums_text(tmp), encoding="utf-8", newline="\n")
        text = (tmp / SUMS).read_text(encoding="utf-8")
        cases["the sums as they are written"] = text == f"# a head that stays\n{hashlib.sha256(b'a' + bytes([10])).hexdigest()}  VINCO_A.tsv\n{hashlib.sha256(b'p').hexdigest()}  thumbs/ped_0.png\n"
        cases["written sums fit"] = library_sums(tmp) == []
        (tmp / "thumbs" / "ped_0.png").write_bytes(b"q")
        cases["a changed picture"] = library_sums(tmp) == [f"thumbs/ped_0.png: is another file than the one {SUMS} names"]
        (tmp / "thumbs" / "ped_0.png").unlink()
        (tmp / "thumbs" / "ped_1.png").write_bytes(b"p")
        cases["a missing and a new picture"] = library_sums(tmp) == [f"thumbs/ped_0.png: in {SUMS}, but the file is not there", f"thumbs/ped_1.png: a library file that {SUMS} does not name"]
        (tmp / SUMS).write_text(text + "rubbish\n" + text.splitlines()[1] + "\n", encoding="utf-8")
        cases["lines nobody can read, a file twice"] = sum("not a line of the form" in line for line in library_sums(tmp)) == 2
        (tmp / "good.py").write_text("print('fine')\n", encoding="utf-8")
        (tmp / "bad.py").write_text("import sys\nprint('x.h is not current')\nsys.exit(1)\n", encoding="utf-8")
        (tmp / "none.py").write_text("print('a_test: SKIPPED, nothing there')\n", encoding="utf-8")
        said = []
        code = run_all([("one", ["good.py"], "-"), ("two", ["bad.py"], "python -I tools/two.py"), ("three", ["none.py"], "-")], tmp, said.append)
        cases["what is old is named with its repair, what did not run is no pass"] = (code == 1 and said[0].startswith("ok       one") and said[1].startswith("OLD      two")
                                                                                   and "x.h is not current" in said[2] and said[3].endswith("put right with: python -I tools/two.py")
                                                                                   and said[4].startswith("not run  three") and "FAIL, 1 of 3 not current" in said[-1])
        cases["all current"] = run_all([("one", ["good.py"], "-")], tmp, said.append) == 0 and said[-1] == "check_all: PASS (1 checks)"
    cases["every tool of the list is there"] = all(isinstance(what, str) and what in globals() or (ROOT / what[0]).is_file() for _, what, _ in CHECKS)
    cases["no name twice"] = len({name for name, _, _ in CHECKS}) == len(CHECKS)
    for what, fine in cases.items():
        print(f"{'pass' if fine else 'FAIL'}  {what}")
    print(f"check_all self-test: {'PASS' if all(cases.values()) else 'FAIL'} ({len(cases)} cases)")
    return 0 if all(cases.values()) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", default="", help="names of checks, with commas")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--write-sums", action="store_true", help=f"writes {SUMS} anew from the library files of today")
    options = parser.parse_args()
    if options.self_test:
        return self_test()
    if options.list:
        print("\n".join(f"{name:<15} {what if isinstance(what, str) else ' '.join(what)}" for name, what, _ in CHECKS))
        return 0
    if options.write_sums:
        sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
        import shared
        print(f"check_all: {SUMS} " + ("written" if shared.write_whole(ROOT / SUMS, sums_text(ROOT)) else "is current"))
        return 0
    only = [name for name in options.only.split(",") if name]
    if unknown := [name for name in only if name not in {c[0] for c in CHECKS}]:
        parser.error(f"--only {', '.join(unknown)}: no such check. There are: {', '.join(c[0] for c in CHECKS)}")
    return run_all([c for c in CHECKS if not only or c[0] in only], ROOT)


if __name__ == "__main__":
    sys.exit(main())
