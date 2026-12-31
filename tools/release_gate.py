"""Release gate: a release is built only when everything below passes (ROADMAP.md, P0 quality).

Usage: python -I tools/release_gate.py [--version X.Y.Z] [--root DIR] [--skip-tests] [--zip FILE]

Checks, in order:
  1. tests      every tests/*_test.py and source_sanity.py, and build/Release/luatest.exe and modtest.exe (CTest: build-windows.ps1);
                among them the ones that read the finished package, which CTest cannot run (thumb_atlas_files_test,
                page_fit_test). A test that skipped itself is named; with --version it counts as failed
     natives    every native the menu calls is in the NativeDB table and menu/used_natives.inc is current
  2. features   docs/FEATURES.md is what tools/list_features.py makes from the menu source, and the three main pages
                (README.md, docs/README.de.md, docs/README.es.md) say the same numbers
     links      every page a reader reaches from the main pages: relative links, pictures and anchors exist
     licences   every published file has one settled licence in licences.tsv (tools/check_licences.py --release)
  3. wiki       the feature specs are valid and match the menu; docs/wiki is current (tools/build_wiki.py --check)
  4. version    it stands in one place, project(VINCO VERSION ...) of CMakeLists.txt: the title line and the update check
                take it from there; with --version it is this one, and the in-menu changelog and CHANGELOG.md name it
     data       no list of ours that ships says of itself that it is NOT COMPLETE
     colours    every colour word of vh.marker_colour has the game's number in menu/marker_colours.h
     checksums  the SHA-256 printed in the pages are those of the files (tools/export_public_repo.py --check-sums)
     mods only  the mods of the source fit into the signed list of the archive "only the mods" (tools/mods_pack.py): every name is one the
                menu reads, every file of a kind its own update takes, and menu/mods_key.h is whole. The archive itself: tests/mods_only_test.py
     files      the menu can read the name of every file in package/bin out of the signed list of all files (tools/file_check.py). With --zip,
                a finished VINCO-<version>-win64.zip: that list names exactly the files of the zip, and is signed with the key of
                menu/mods_key.h. make_release.py asks the same of the zip it has just written
  5. privacy    no user folder paths or private mail addresses in the text files that are published; the made-up ones of tests stand
                in KNOWN_PUBLIC, which tools/export_public_repo.py reads as well
  6. reports    with --version, when the test reports are built in with an address: the release time is there, was written for this version and
                this channel (preview or stable) and its 7 days are not over (tools/release_time.py). Without an address it only says
                that they are off. Nothing here goes online: whether the server is open is asked by server/test-reports/check_server.py
Exit 0 when all pass, 1 with the reasons otherwise. make_release.py runs it first.
"""
import argparse
import concurrent.futures
import importlib.util
import pathlib
import re
import subprocess
import sys
import tempfile
import urllib.parse

sys.dont_write_bytecode = True

MORE = {"page_links_test": ["--strict"],  # here everything is there: a missing gallery or a page that still waits for its writer is a fault
        "release_page_test": ["--numbers"]}  # the numbers of the release page are counted again: python -I tests/release_page_test.py --fix writes them
TEXT = {".md", ".txt", ".py", ".cpp", ".h", ".inc", ".lua", ".ini", ".toml", ".ps1", ".bat", ".yml", ".tsv", ".json", ".cmake",
        ".sh", ".cmd", ".mjs", ".js", ".jsonc", ".svg", ".in", ".c", ".asm", ".html", ".css"}
PRIVATE = [
    (re.compile(r"(?:[A-Za-z]:[\\/]+|/[a-z]/|/mnt/[a-z]/)Users[\\/]+(?!<|%|\$|\.\.\.|Public\b|you\b|USER\b|name\b)[^\\/\s\"'`]+", re.I), "a user folder path"),
    (re.compile(r"\b[\w.+-]+@(?:gmail|googlemail|outlook|hotmail|gmx|web|yahoo|icloud)\.\w+", re.I), "a private mail address"),
]
# Nobody's data: these exact words, only in that one file, are taken out before a text is looked at. The export takes the same list.
KNOWN_PUBLIC = {
    "studio/third_party/miniz/miniz.h": ["richgel99@" + "gmail.com"],  # the author's own address in the library's licence header
    "tests/modindextest.cpp": [r"Users\\Some One", r"Users\\Me"],  # made-up folders for the test that takes such paths out
    # the project's own address for questions and deletions, only where the players and the operator read it
    "menu/launch_reports.h": ["info.vinco@" + "gmx.de"],
    "docs/PRIVACY.md": ["info.vinco@" + "gmx.de"],
    "docs/PRIVACY.de.md": ["info.vinco@" + "gmx.de"],
    "docs/PRIVACY.es.md": ["info.vinco@" + "gmx.de"],
    "server/test-reports/README.md": ["info.vinco@" + "gmx.de"],
    "server/test-reports/OPERATING.md": ["info.vinco@" + "gmx.de"],
    "hook/log.cpp": ["Users/Ann"],  # an example in a comment
    "tests/crashtest.cpp": [r"Users\Ann Lee", r"Users\Ann", r"Users\\Ann", "users/ann", r"USERS\ANN~1", r"Users\O'Hara", r'Users\)"'],  # the log takes names out
    "tests/reportstest.cpp": [r"users\\ann", r"Users\\annika", "Users/x", r"Users\\Al"],  # and so does the filter of the test reports
    "tests/reportsruntest.cpp": [r"users\\annika", r"Users\\Annika", r"users\\ben"],
}
SKIP_DIRS = {"build", "build-test", "package", "package-test", ".git", "thumbs", "logs", "__pycache__", "_deps"}


def without_known(name, text):
    """The text of a published file without the words of KNOWN_PUBLIC. "Users/Ann" does not cover "Users/Annabel"."""
    for word in KNOWN_PUBLIC.get(name, []):
        before = r"(?<![\w.+-])" if "@" in word else ""  # a longer address that ends the same is another one
        text = re.sub(before + re.escape(word) + (r"(?!\w)" if word[-1].isalnum() else ""), "<known>", text)
    return text


def check_privacy(root, names):
    fails = []
    for name in names:
        f = root / name
        if not f.is_file() or f.suffix.lower() not in TEXT or SKIP_DIRS & set(pathlib.PurePosixPath(name).parts):
            continue
        if ".before-" in f.name or f.name.endswith(".local"):
            continue
        text = without_known(name, f.read_text(encoding="utf-8", errors="ignore"))
        fails += [f"privacy: {name} contains {what}" for pattern, what in PRIVATE if pattern.search(text)]
    return fails


def run(cmd, cwd):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return r.returncode, (r.stdout + r.stderr).strip().splitlines()


def python_tests(root, work=None):
    """Name and arguments of every test written in Python, by the rules of CMakeLists.txt: a new one needs no place in a list, unless
    it takes more than the source folder. work: a folder of the caller's for the test that writes; None in the place of the arguments:
    the test cannot run, its program is not built."""
    build = root / "build" / "Release"
    with_program = {"mod_sim_test": ("--lua", build / "lua.exe"), "mod_lint_test": ("--luac", build / "luac.exe")}
    modtest = build / "modtest.exe"
    out = {}
    for f in [root / "tests" / "source_sanity.py", *sorted((root / "tests").glob("*_test.py"))]:
        if f.stem == "author_files_test":  # as in tests/cmake/L-H.cmake
            out[f.stem] = [str(modtest), str(work or build / "work")] if modtest.exists() else None
            continue
        option, program = with_program.get(f.stem, ("", None))
        out[f.stem] = MORE[f.stem] if f.stem in MORE else ["."] if "argv[1]" in f.read_text(encoding="utf-8") else [option, str(program)] if program and program.exists() else []
    return out


OWN_PACKAGES = {"page_fit_test"}  # it makes pictures with Pillow, which "pip install --user" puts where -I does not look (docs/BUILDING.md)


def test_command(python, test, more=()):
    """How a test is started: alone with the source, but -P and -E in the place of -I leave the packages of the user."""
    return [python, *(["-P", "-E"] if test in OWN_PACKAGES else ["-I"]), "-B", f"tests/{test}.py", *more]


GENERATED = {"LIBRARY-SHA256SUMS.txt"}  # written by the export, not in a working folder
MAIN_PAGES = ["README.md", "docs/README.de.md", "docs/README.es.md"]


def anchors(text):
    """The anchors GitHub makes from the headings of a page, and the ones it sets itself."""
    out, seen = set(re.findall(r'<a (?:id|name)="([^"]+)"', text)), {}
    text = re.sub(r"^```.*?^```", "", text, flags=re.M | re.S)
    for h in re.findall(r"^#{1,6} +(.+?) *#*$", text, re.M):
        h = re.sub(r"!?\[([^\]]*)\]\([^)]*\)|<[^>]+>", r"\1", h)
        slug = re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-")
        n = seen.get(slug, 0)
        seen[slug] = n + 1
        out.add(f"{slug}-{n}" if n else slug)
    return out


def check_links(root):
    """Follows the relative links from the main pages through every Markdown page (1.0.0)."""
    fails, todo, done, cache = [], list(MAIN_PAGES), set(), {}
    while todo:
        name = todo.pop()
        if name in done:
            continue
        done.add(name)
        page = root / name
        text = re.sub(r"^```.*?^```", "", page.read_text(encoding="utf-8"), flags=re.M | re.S)
        text = re.sub(r"``.*?``|`[^`\n]*`", "", text)
        targets = re.findall(r"\]\(<?([^)\s>]+)>?(?: +\"[^\"]*\")?\)", text) + re.findall(r'(?:src|href|srcset)="([^"]+)"', text)
        for target in targets:
            if re.match(r"[a-z]+:", target):
                continue
            path, _, frag = urllib.parse.unquote(target).partition("#")
            file = (page.parent / path).resolve() if path else page.resolve()
            if not file.exists():
                if file.name not in GENERATED:
                    fails.append(f"links: {name} points to {target}, which does not exist")
                continue
            if root not in file.parents:
                fails.append(f"links: {name} points out of the repository: {target}")
                continue
            if file.suffix != ".md":
                continue
            if frag:
                if file not in cache:
                    cache[file] = anchors(file.read_text(encoding="utf-8"))
                if frag not in cache[file]:
                    fails.append(f"links: {name} points to {target}, but the page has no such heading")
            todo.append(file.relative_to(root).as_posix())
    return fails


def cmake_version(root):
    """The one version: the line project(VINCO VERSION x.y.z ...) of CMakeLists.txt; None when there is no such line."""
    m = re.search(r"^project\(VINCO VERSION (\d+\.\d+\.\d+)[ )]", (root / "CMakeLists.txt").read_text(encoding="utf-8"), re.M)
    return m[1] if m else None


def check_version_source(root):
    """Everything that shows or compares VINCO's version takes it from that line: a second number would be forgotten."""
    fails = [] if cmake_version(root) else ["version: CMakeLists.txt has no line project(VINCO VERSION x.y.z ...)"]
    read = lambda name: (root / name).read_text(encoding="utf-8")
    if '#define VINCO_RELEASE_TEXT "@VINCO_RELEASE@"' not in read("menu/vinco_version.h.in"):
        fails.append("version: menu/vinco_version.h.in does not take VINCO_RELEASE_TEXT from CMake")
    if not re.search(r"\bkVersion\[\] = VINCO_RELEASE_TEXT;", read("menu/compat.h")):
        fails.append("version: menu/compat.h kVersion (update check) is not VINCO_RELEASE_TEXT, the version of CMakeLists.txt")
    if not re.search(r'frame\.build = .*kBrandName \+ " " \+ vhcompat::kVersion \+ " " \+ vhcompat::kReleaseStage;', read("menu/menu.cpp")):
        fails.append("version: the menu's build line (frame.build in menu/menu.cpp) does not show vhcompat::kVersion")
    for f in sorted((root / "menu").rglob("*")):
        if f.suffix in (".cpp", ".h", ".inc") and re.search(r'kBrandName[^;\n]*"[^"\n]*\b\d+\.\d+\.\d+\b', f.read_text(encoding="utf-8")):
            fails.append(f"version: {f.relative_to(root).as_posix()} has a fixed number behind the name")
    return fails


def check_version(root, version):
    """A release: the version in CMakeLists.txt is the one asked for, and both change logs have an entry for it."""
    fails, v = [], re.escape(version)
    if cmake_version(root) != version:
        fails.append(f"version: project(VINCO VERSION {cmake_version(root)}) in CMakeLists.txt does not say {version}")
    if not re.search(rf'"\d{{4}}-\d\d-\d\d  Release {v}"', (root / "menu" / "menu.cpp").read_text(encoding="utf-8")):
        fails.append(f"version: the in-menu changelog has no 'Release {version}' entry")
    if not re.search(rf"Release {v}(?![\w.])", (root / "CHANGELOG.md").read_text(encoding="utf-8")):
        fails.append(f"version: CHANGELOG.md has no 'Release {version}' entry")
    return fails


def check_file_list(root, zip_file, version):
    """The list of all files that the menu compares with (menu/files_check.h): names it could not read, and a finished zip that differs."""
    sys.path.insert(0, str(root / "tools"))
    import file_check
    package = root / "package" / "bin"
    names = [f.relative_to(package).as_posix() for f in package.rglob("*") if f.is_file()] if package.is_dir() else []
    ours = [n for n in names if not n.startswith("VINCO/foreign/") and n not in file_check.LISTS]
    fails = [f"files: package/bin/{n} has a name the menu does not read out of its list" for n in ours if not file_check.file_path(n)][:5]
    if zip_file:
        fails += file_check.problems_of_zip(zip_file, root, version) if zip_file.is_file() else [f"files: {zip_file} is not there"]
    return fails


def check_marker_colours(root):
    """A colour word without the game's number does nothing: the marker keeps the colour of its style. The menu says so in its log and
    in the Release test; a release is not made that way."""
    table = re.search(r"\bkColours\[\] = \{(.*?)\n?\};", (root / "menu" / "marker_colours.h").read_text(encoding="utf-8"), re.S)
    words = re.findall(r'\{"(\w+)", *(\w+)\}', table[1]) if table else []
    if not words:
        return ["colours: menu/marker_colours.h has no table kColours that can be read"]
    is_open = [word for word, number in words if re.fullmatch(r"0(?:x0+)?u?", number, re.I)]
    return ["colours: no number of the game in menu/marker_colours.h for " + ", ".join(is_open)] if is_open else []


def check_complete(root):
    """A list that waits for a part of its rows says so at its top (VINCO_Workshop.tsv: the names of the last release)."""
    fails = []
    for f in sorted(root.glob("VINCO_*.tsv")):
        with f.open(encoding="utf-8") as lines:
            head = [line for _, line in zip(range(20), lines) if line.startswith("#")]
        fails += [f"data: {f.name} is {line.lstrip('# ').strip()}" for line in head if "NOT COMPLETE" in line]
    return fails


def check_test_reports(root):
    """What tools/release_time.py finds wrong; the note says that they are off, or from when on they are open."""
    if not (root / "tools" / "release_time.py").exists():
        return ["reports: tools/release_time.py is missing"], ""
    spec = importlib.util.spec_from_file_location("release_time", root / "tools" / "release_time.py")
    rt = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(rt)
    if not rt.address(root):
        return [], "test reports: off, this version has no address for them"
    fails = ["reports: " + p for p in rt.problems(root)]
    return fails, "" if fails else f"test reports: built in, open for 7 days from {rt.said(root)[0]}. The server is asked by server/test-reports/check_server.py, not here"


def check_test_version(root):
    """The Release test is in the test version only, a build of its own (tests-in-game/README.md)."""
    fails = []
    head, build = root / "menu" / "release_test.h", (root / "CMakeLists.txt").read_text(encoding="utf-8")
    if not head.exists() or "#ifndef VINCO_RELEASE_TEST\n#define VINCO_RELEASE_TEST 0\n#endif" not in head.read_text(encoding="utf-8"):
        fails.append("release test: menu/release_test.h has to leave it out by itself (0), the test version switches it on in CMakeLists.txt")
    if not re.search(r'option\(VINCO_TEST_VERSION "[^"]+" OFF\)', build) or "VINCO_RELEASE_TEST=1" not in build:
        fails.append("release test: CMakeLists.txt has to make the test version with VINCO_TEST_VERSION, OFF by itself")
    for name in ("tests-in-game/README.md", "tools/build-test-version.ps1", "menu/lua_tests.inc", "menu/release_test.inc"):
        if not (root / name).is_file():
            fails.append(f"release test: {name} is missing")
    return fails


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--version")
    ap.add_argument("--root", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    ap.add_argument("--skip-tests", action="store_true", help="only when the tests just ran in the same tree")
    ap.add_argument("--zip", type=pathlib.Path, help="a finished release, whose list of files is compared with what is in it")
    args = ap.parse_args()
    root = args.root.resolve()
    py = sys.executable
    fails = []
    fails += check_test_version(root)

    if not args.skip_tests:
        writes = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        todo = {}
        for t, more in python_tests(root, pathlib.Path(writes.name)).items():
            if more is None:  # modtest.exe is missing, and that is a fault of its own below
                print(f"release_gate: note: {t} did not run: its program is not built")
                continue
            if t == "old_names_test" and args.version:  # the files that may still hold an old name are named there; a release has none
                more = [*more, "--final"]
            todo[t] = more
        with concurrent.futures.ThreadPoolExecutor(6) as pool:  # each is a program of its own and writes only into a folder of its own
            ran = dict(zip(todo, pool.map(lambda t: run(test_command(py, t, todo[t]), root), todo)))
        for t, (code, out) in ran.items():
            if code:
                fails.append(f"tests: {t} failed: {out[-1] if out else ''}")
            elif args.version and out and "SKIPPED" in out[-1]:  # a release is not made on a test that did not run
                fails.append(f"tests: {t} did not run: {out[-1]}")
            elif out and "SKIPPED" in out[-1]:
                print(f"release_gate: note: {out[-1]}")
        writes.cleanup()
        lua = root / "build" / "Release" / "luatest.exe"
        if lua.exists():
            code, out = run([str(lua)], root)
            if code:
                fails.append(f"tests: luatest failed: {out[-1] if out else ''}")
        else:
            fails.append("tests: build/Release/luatest.exe missing - build first")
        mods = root / "build" / "Release" / "modtest.exe"  # what every Lua mod does, docs/mod-tests.md
        if mods.exists():
            with tempfile.TemporaryDirectory() as tmp:
                code, out = run([str(mods), "mods-builtin/scripts", tmp], root)
            if code:
                fails.append(f"tests: modtest failed: {out[-1] if out else ''}")
        else:
            fails.append("tests: build/Release/modtest.exe missing - build first")

    with tempfile.TemporaryDirectory() as tmp:
        code, out = run([py, "-I", "tools/list_features.py", "--out", str(pathlib.Path(tmp) / "F.md")], root)
        made = (pathlib.Path(tmp) / "F.md")
        if code or not made.exists() or made.read_text(encoding="utf-8") != (root / "docs" / "FEATURES.md").read_text(encoding="utf-8"):
            fails.append("features: docs/FEATURES.md is not current - run tools/list_features.py")
        code, out = run([py, "-I", "tools/list_features.py", "--check-readmes", "--out", str(pathlib.Path(tmp) / "G.md")], root)
        if code:
            fails += [l + " - run tools/list_features.py" for l in out if l.startswith("readme: ")] or ["readme: list_features --check-readmes failed"]
    code, out = run([py, "-I", "tools/render_gallery.py", "--pages", "--check"], root)
    if code:
        fails.append("gallery: " + " ".join(l.strip() for l in out if l.strip()))

    # One set of numbers and states (2026-12-20: the README still listed the update check and the bug tracker as
    # planned after 0.9.0 had built them, and the release notes counted 326 rows where the README said 421).
    readme = (root / "README.md").read_text(encoding="utf-8")
    feats = re.search(r"Rows listed: (\d+)\. Stable: (\d+)\. Lab: (\d+)\.", (root / "docs" / "FEATURES.md").read_text(encoding="utf-8"))
    if feats:
        total, stable, lab = feats.groups()
        if not re.search(rf"\b{total} rows \(plus the catalogues\)", readme):
            fails.append(f"readme: the row count in the introduction is not {total} (docs/FEATURES.md)")
        if not re.search(rf"Overall {lab} rows are Lab rows and {stable} rows record an\s+in-game confirmation", readme):
            fails.append(f"readme: 'Overall ... Lab rows ... in-game confirmation' is not {lab} / {stable} (docs/FEATURES.md)")
    # The German and the Spanish main page say the same numbers (1.0.0)
    for name, rows, states in (
            ("docs/README.de.md", r"\b{t} Zeilen \(ohne die Kataloge\)", r"Insgesamt sind {l} Zeilen Lab-Zeilen, und bei {s} Zeilen steht"),
            ("docs/README.es.md", r"\b{t} filas \(sin contar los catálogos\)", r"En total, {l} filas son filas Lab y {s} filas tienen")):
        page = root / name
        text = page.read_text(encoding="utf-8") if page.exists() else ""
        if feats and not all(re.search(p.format(t=total, l=lab, s=stable), text) for p in (rows, states)):
            fails.append(f"readme: {name} does not say {total} rows, {lab} Lab and {stable} confirmed (docs/FEATURES.md)")
    fails += check_links(root)
    done = [l.lower() for l in (root / "ROADMAP.md").read_text(encoding="utf-8").splitlines() if l.startswith("- [x]")]
    issues = (root / "docs" / "KNOWN-ISSUES.md").read_text(encoding="utf-8")  # the long table moved there with 1.0.0
    for m in re.finditer(r"^\| ([^|]+?) \| planned", readme + "\n" + issues, re.M):
        item = m.group(1).strip().lower()
        if any(item in l for l in done):
            fails.append(f"readme / known issues: '{m.group(1).strip()}' is listed as planned, but ROADMAP.md marks it done")

    code, out = run([py, "-I", "tools/used_natives.py", "--check"], root)  # central native validation (0.8.2)
    if code:
        fails += [l for l in out if "FAIL" not in l] or ["natives: used_natives --check failed"]

    code, out = run([py, "-I", "tools/native_lists.py", "--check"], root)  # natives.h, native_table.inc, luanatives.h
    if code:
        fails += [l for l in out if "FAIL" not in l] or ["natives: native_lists --check failed"]

    code, out = run([py, "-I", "tools/lua_api.py", "--check"], root)  # the functions for mods: code and docs/lua-api.md
    if code:
        fails += [l for l in out if "FAIL" not in l] or ["lua api: lua_api --check failed"]

    code, out = run([py, "-I", "tools/natives.py", "stubs", "--check"], root)  # examples/vinco-api.lua, what editors read
    if code:
        fails += out[-1:] or ["lua api: natives stubs --check failed"]

    code, out = run([py, "-I", "tools/check_licences.py", "--release"], root)  # every published file has a settled licence
    if code:
        fails += [l.replace("FAULT", "licences:", 1) for l in out if l.startswith("FAULT")] or out[-1:] or ["licences: check_licences --release failed"]

    code, out = run([py, "-I", "tools/build_wiki.py", "--check"], root)
    if code:
        fails += [l for l in out if "FAIL" not in l] or ["wiki: build_wiki --check failed"]

    if (root / "tools" / "export_public_repo.py").exists():  # not in the public repository itself
        code, out = run([py, "-I", "-B", "tools/export_public_repo.py", "--check-sums"], root)
        if code:
            fails += [l.replace("export: ", "checksums: ", 1) for l in out] or ["checksums: export_public_repo --check-sums failed"]
    else:  # nothing else compares the library with its list
        code, out = run([py, "-I", "-B", "tools/check_all.py", "--only", "library-sums"], root)
        if code:
            fails += ["checksums: " + l.strip() for l in out if l.startswith("  ")] or ["checksums: LIBRARY-SHA256SUMS.txt does not fit the library files"]

    fails += check_version_source(root)
    if args.version:
        fails += check_version(root, args.version)
        reports, about = check_test_reports(root)
        fails += reports
        if about:
            print("release_gate: note: " + about)
    fails += check_marker_colours(root)
    fails += check_complete(root)
    sys.path.insert(0, str(root / "tools"))
    import mods_pack  # the archive "only the mods"
    fails += mods_pack.source_problems(root)
    fails += check_file_list(root, args.zip, args.version)

    for f in [root / "docs" / "MODS.md", *(root / "docs" / "releases").glob("*.md")]:  # places left open on purpose while others worked
        if f.exists() and "<!-- OPEN" in f.read_text(encoding="utf-8"):
            fails.append(f"release text: {f.relative_to(root).as_posix()} still has open places (<!-- OPEN ... -->)")

    # in the working folder: what the export publishes; in a clone: the files of git; else every text file there
    exporter = root / "tools" / "export_public_repo.py"
    if exporter.exists():
        spec = importlib.util.spec_from_file_location("export_public_repo", exporter)
        export = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(export)
        candidates = [f for e in export.INCLUDE + export.LOCAL_DATA for f in export.files_for(e)]
    elif (root / ".git").exists():
        code, listed = run(["git", "ls-files"], root)
        candidates = listed if code == 0 else None
    else:
        candidates = None
    fails += check_privacy(root, [p.relative_to(root).as_posix() for p in root.rglob("*")] if candidates is None else candidates)

    for leftover in [f for folder in (root / "mods-builtin", root / "package" / "bin" / "scripts") for pattern in ("store.json*", "settings.json*") for f in folder.rglob(pattern)]:
        fails.append(f"package: {leftover.relative_to(root).as_posix()} is a mod's saved settings - delete it")

    for line in fails:
        print("release_gate: " + line)
    print(f"release_gate: {'FAIL' if fails else 'PASS'} ({len(fails)} problem(s))")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
