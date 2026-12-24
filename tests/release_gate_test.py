#!/usr/bin/env python3
"""tools/release_gate.py: the version stands in one place (CMakeLists.txt), and nothing that depends on it is forgotten.

    python -I tests/release_gate_test.py

The checks run on the source as it is and on small copies with one fault each. A gate that can no longer pass stops every
release, one that no longer looks lets a wrong number out: both show here. It also sees to it that the tests which CTest leaves
out, because they read the finished package, are run by the gate, and that every test gets the arguments it reads.
"""
import importlib.util
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("release_gate", ROOT / "tools" / "release_gate.py")
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)
bad = []


def check(what, ok, note=""):
    if not ok:
        bad.append(f"{what}{': ' + str(note) if note else ''}")


now = gate.cmake_version(ROOT)
check("CMakeLists.txt has the version", now, now)
check("everything takes the version from there", not gate.check_version_source(ROOT), gate.check_version_source(ROOT))

FILES = ["CMakeLists.txt", "CHANGELOG.md", "menu/compat.h", "menu/vinco_version.h.in", "menu/menu.cpp", "menu/vinco_ui.h"]


def copy_with(changes):
    """The files the gate looks at, in a folder of their own, each (file, pattern, new text) carried out once."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="vinco-gate-"))
    for name in FILES:
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        text = (ROOT / name).read_text(encoding="utf-8")
        for _, pattern, new in [c for c in changes if c[0] == name]:
            text, n = re.subn(pattern, lambda m: new, text, count=1, flags=re.M)
            check(f"the test still finds what it changes in {name}", n == 1, pattern)
        (folder / name).write_text(text, encoding="utf-8")
    return folder


# the next release, done rightly: the number in one line, and an entry in both change logs
RAISED = [("CMakeLists.txt", r"^project\(VINCO VERSION \d+\.\d+\.\d+", "project(VINCO VERSION 9.8.7"),
          ("menu/menu.cpp", r'"\d{4}-\d\d-\d\d  Release \d+\.\d+\.\d+"', '"2030-01-02  Release 9.8.7"'),
          ("CHANGELOG.md", r"Release \d+\.\d+\.\d+", "Release 9.8.7")]
CASES = [  # what, changes, version asked for, what the gate has to name (None: nothing)
    ("the next release", RAISED, "9.8.7", None),
    ("CMakeLists.txt forgotten", RAISED[1:], "9.8.7", "CMakeLists.txt"),
    ("another version than asked for", RAISED, "9.8.6", "CMakeLists.txt"),
    ("a version that only begins like it", RAISED, "9.8", "CMakeLists.txt"),
    ("no entry in the menu", [RAISED[0], RAISED[2]], "9.8.7", "in-menu changelog"),
    ("no entry in the change log", RAISED[:2], "9.8.7", "CHANGELOG.md"),
    ("a number of its own in the update check", [*RAISED, ("menu/compat.h", "VINCO_RELEASE_TEXT;", '"9.8.7";')], "9.8.7", "kVersion"),
    ("a number of its own in the title line", [*RAISED, ("menu/menu.cpp", r'kBrandName \+ " " \+ vhcompat::kVersion \+ " " \+ vhcompat::kReleaseStage;', 'kBrandName + " 9.8.7";')], "9.8.7", "build line"),
    ("a number behind the name somewhere else", [*RAISED, ("menu/vinco_ui.h", r"\Z", '// \nstd::string old = std::string(kBrandName) + " 9.8.6";\n')], "9.8.7", "vinco_ui.h"),
    ("a number of its own in the header", [*RAISED, ("menu/vinco_version.h.in", "@VINCO_RELEASE@", "9.8.7")], "9.8.7", "vinco_version.h.in"),
    ("no version at all", [("CMakeLists.txt", r"^project\(VINCO VERSION \d+\.\d+\.\d+", "project(VINCO")], "9.8.7", "no line project"),
]
for what, changes, version, names in CASES:
    folder = copy_with(changes)
    try:
        said = gate.check_version_source(folder) + gate.check_version(folder, version)
        check(what, not said if names is None else any(names in s for s in said), said or "nothing said")
    finally:
        shutil.rmtree(folder, ignore_errors=True)

# The colour words of vh.marker_colour: a word without a number of the game stops a release.
for what, table, names in [
    ("all colours have a number", '{"red", 0x1234ABCD}, {"light_blue", 77},', None),
    ("a colour without a number", '{"red", 0x1234ABCD}, {"light_blue", 0},\n    {"grey", 0x0},', "for light_blue, grey"),
    ("no table of colours", "", "no table"),
]:
    with tempfile.TemporaryDirectory(prefix="vinco-gate-") as tmp:
        (pathlib.Path(tmp) / "menu").mkdir()
        (pathlib.Path(tmp) / "menu" / "marker_colours.h").write_text("constexpr Colour kColours[] = {\n    " + table + "\n};\n", encoding="utf-8")
        said = gate.check_marker_colours(pathlib.Path(tmp))
        check(what, not said if names is None else any(names in s for s in said), said or "nothing said")
said = gate.check_marker_colours(ROOT)
check("the table of colours can be read", not any("no table" in s for s in said), said)

# A list that says of itself that rows are missing stops a release.
for what, head, names in [("a list with all its rows", "# Names of parts.", None), ("a list that waits for rows", "# Names.\n# NOT COMPLETE: the names of the last release", "VINCO_Some.tsv is NOT COMPLETE")]:
    with tempfile.TemporaryDirectory(prefix="vinco-gate-") as tmp:
        (pathlib.Path(tmp) / "VINCO_Some.tsv").write_text(head + "\nP\t0x00000001\tNOT COMPLETE\n", encoding="utf-8")
        said = gate.check_complete(pathlib.Path(tmp))
        check(what, not said if names is None else len(said) == 1 and names in said[0], said or "nothing said")
check("the gate asks for it", "fails += check_complete(root)" in (ROOT / "tools" / "release_gate.py").read_text(encoding="utf-8"))

# CMakeLists.txt leaves out every Python test that reads the finished package (the same mark as there, which must not stand in this file): the gate has to run it
mark = '"pack' + 'age"'
for test in sorted((ROOT / "tests").glob("*_test.py")):
    if mark in test.read_text(encoding="utf-8"):
        check(f"tests/{test.name} is run by the gate", test.stem in gate.python_tests(ROOT))
# A dead link, a language of the main page that says something else, a wrong way through the menu: each stops a release
for name in ("page_links_test", "page_menu_test"):
    check(f"tests/{name}.py is run by the gate", name in gate.python_tests(ROOT))
check("before a release the galleries have to be there", gate.MORE.get("page_links_test") == ["--strict"], gate.MORE)
for name in gate.python_tests(ROOT):
    check(f"the gate's test {name} is there", (ROOT / "tests" / f"{name}.py").is_file())

# A test that reads more than the source folder needs a place in python_tests: with "." alone it ends before it has looked at anything.
with tempfile.TemporaryDirectory(prefix="vinco-gate-") as tmp:
    made, work = pathlib.Path(tmp) / "source", pathlib.Path(tmp) / "work"
    shutil.copytree(ROOT / "tests", made / "tests", ignore=lambda folder, names: [n for n in names if not n.endswith(".py")])
    (made / "tests" / "one_test.py").write_text("import sys\nROOT = sys.argv[" + "1]\n", encoding="utf-8")
    check("without modtest.exe author_files_test is left out, not started", gate.python_tests(made, work).get("author_files_test", 0) is None)
    (made / "build" / "Release").mkdir(parents=True)
    for program in ("modtest", "lua", "luac"):
        (made / "build" / "Release" / f"{program}.exe").write_bytes(b"")
    given = gate.python_tests(made, work)
    check("a test that asks for the source folder gets it", given["one_test"] == ["."], given["one_test"])
    check("author_files_test gets modtest.exe and a work folder", given["author_files_test"] == [str(made / "build" / "Release" / "modtest.exe"), str(work)], given["author_files_test"])
    for test, more in given.items():
        reads = [int(n) for n in re.findall(r"\bargv\[(\d+)\]", (made / "tests" / f"{test}.py").read_text(encoding="utf-8"))]
        if test != pathlib.Path(__file__).stem and reads:
            check(f"tests/{test}.py reads {max(reads)} arguments and gets as many", len(more) >= max(reads), more)

# How a test is started. page_fit_test makes pictures with Pillow, which docs/BUILDING.md installs with "pip install --user": -I would hide it, the test
# would skip itself, and with --version that stops the release.
started = gate.test_command(sys.executable, "page_fit_test", ["--only", "x"])
check("page_fit_test gets its arguments", started[-4:] == ["-B", "tests/page_fit_test.py", "--only", "x"], started)
for name in gate.python_tests(ROOT):
    way = gate.test_command(sys.executable, name)
    own = "import make_gallery" in (ROOT / "tests" / f"{name}.py").read_text(encoding="utf-8") and name != pathlib.Path(__file__).stem
    said = subprocess.run([*way[:way.index("-B")], "-c", "import sys; print(sys.flags.no_user_site, sys.flags.ignore_environment, sys.flags.safe_path)"],
                          capture_output=True, text=True).stdout.split() if own else None
    check(f"{name} {'finds the packages of the user' if own else 'is started alone with the source'}, and nothing else of him", said == ["0", "1", "True"] if own else way[1:3] == ["-I", "-B"], (way, said))
check("the gate starts its tests that way", "run(test_command(py, t, todo[t]), root)" in (ROOT / "tools" / "release_gate.py").read_text(encoding="utf-8"))

# Private data: a user folder is found everywhere but where KNOWN_PUBLIC names it, word for word.
with tempfile.TemporaryDirectory(prefix="vinco-gate-") as tmp:
    page = pathlib.Path(tmp) / "hook" / "log.cpp"
    page.parent.mkdir()
    users = "/Us" + "ers/"  # in two parts: this file is looked through as well
    for text, wrong in ((f"// C:{users}Ann, an example", False), (f"// C:{users}Annabel", True), (f"// C:{users}Ann and D:{users}Bert", True), ("// ann@" + "gmail.com", True)):
        page.write_text(text, encoding="utf-8")
        check(f"privacy: {text}", bool(gate.check_privacy(pathlib.Path(tmp), ["hook/log.cpp"])) == wrong)

for line in bad:
    print("FAIL", line)
print(f"release_gate_test: {'FAIL' if bad else 'PASS'} (version {now}, {len(CASES)} cases, {len(bad)} faults)")
sys.exit(1 if bad else 0)
