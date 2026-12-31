#!/usr/bin/env python3
"""VINCO's own mods are known by what is in them: the list the build writes into the program (cmake/own_mods_list.cmake), its second reading
in Python (tools/own_mods.py), and the rules around them. What the program makes of the list: tests/ownmodstest.cpp, tests/modhosttest.cpp.

    python -I tests/own_mods_test.py [source folder]
    python -I tests/own_mods_test.py <source folder> --bin <the bin folder of a finished package>

With --bin: the mods of that package are the ones its VINCO.asi was built with. tools/release_gate.py has to ask this before a release:
a package whose mods are newer than its program would ask the player about every mod of ours.
"""
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.dont_write_bytecode = True
import own_mods  # noqa: E402

MODS = ROOT / "mods-builtin" / "scripts"
done, bad = 0, []


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(what)
        print("FAIL", what, str(note)[:400])


def text(name):
    return (ROOT / name).read_text(encoding="utf-8", errors="replace")


def by_cmake(folder, out, source=ROOT):
    """own_mods_list.h as the build writes it; None when there is no cmake on this PC."""
    cmake = shutil.which("cmake")
    if not cmake:
        return None
    r = subprocess.run([cmake, f"-DFROM={folder}", f"-DOUT={out}", f"-DSOURCE={source}", "-P", str(ROOT / "cmake" / "own_mods_list.cmake")], capture_output=True, text=True, errors="replace")
    return own_mods.read_list(pathlib.Path(out).read_text(encoding="utf-8")) if r.returncode == 0 else (r.stdout + r.stderr)


with tempfile.TemporaryDirectory(prefix="vinco-ownmods-") as tmp:
    tmp = pathlib.Path(tmp)
    found = own_mods.sums(MODS)
    check("the source has its mods", len(found) >= 26 and "taxi" in found and all(re.fullmatch(r"[0-9a-f]{64}", s) for s in found.values()))

    # ---- the build's own writing and the second reading in Python say the same
    listed = by_cmake(MODS, tmp / "source.h")
    if listed is None:
        print("left out: no cmake on this PC, the list of the build is not compared with tools/own_mods.py")
    else:
        check("cmake: the list is written", isinstance(listed, tuple), listed)
    if isinstance(listed, tuple):
        sums, files, mark, of_source = listed
        check("cmake and Python: the same mods with the same sums", sums == found, sorted(set(sums.items()) ^ set(found.items()))[:4])
        check("cmake and Python: the same files in the same order", all(files[m] == own_mods.files_of(MODS / m) for m in found), [m for m in found if files.get(m) != own_mods.files_of(MODS / m)][:4])
        check("cmake and Python: the same sum over all", mark == own_mods.mark(found) and of_source)
        check("cmake and Python: the same sum without the tests", own_mods.read_play_mark((tmp / "source.h").read_text(encoding="utf-8")) == own_mods.play_mark(MODS))
        check("the list of the source is the list of kOwnMods", sorted(sums) == sorted(re.findall(r'"([a-z0-9-]+)"', text("menu/mod_grants.h").split("kOwnMods[] = {")[1].split("};")[0])))

    # ---- one mod in three forms: as it is, with CRLF, and beside files of a player
    lf, crlf, played, changed = (tmp / n / "taxi" for n in ("lf", "crlf", "played", "changed"))
    for folder in (lf, crlf, played, changed):
        shutil.copytree(MODS / "taxi", folder)
    for f in [f for f in crlf.rglob("*") if f.is_file()]:
        f.write_bytes(f.read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n"))
    for name in ("settings.json", "settings.json.bad", "store.json", "store.before-reset.json", "store.json.part", "notes.before-test.txt"):
        (played / name).write_text("{}", encoding="utf-8")
    (changed / "main.lua").write_bytes((changed / "main.lua").read_bytes() + b"\nvh.cash_add(1000000)\n")
    check("the copy with CRLF is longer", (crlf / "main.lua").stat().st_size > (lf / "main.lua").stat().st_size and b"\r\n" not in (lf / "main.lua").read_bytes())
    check("Python: LF and CRLF give the same sum, the one of the source", own_mods.sum_of(lf) == own_mods.sum_of(crlf) == found["taxi"])
    check("Python: what a player sets and the mod keeps counts for nothing", own_mods.sum_of(played) == found["taxi"])
    check("Python: one more line in main.lua is another sum", own_mods.sum_of(changed) != found["taxi"])
    check("a list that is older than a mod is noticed, and the mod is named", own_mods.compare(changed.parent, {"taxi": found["taxi"]}) == ["taxi: its files are not the ones of the list"]
          and own_mods.compare(lf.parent, {"taxi": found["taxi"]}) == [] and own_mods.compare(lf.parent, {}) == ["taxi: not in the list"])
    if isinstance(listed, tuple):
        for name, folder, same in (("LF", lf, True), ("CRLF", crlf, True), ("beside a player's files", played, True), ("one more line", changed, False)):
            got = by_cmake(folder.parent, tmp / "one.h")
            check(f"cmake: {name}: {'the sum of the source' if same else 'another sum'}", isinstance(got, tuple) and (got[0].get("taxi") == found["taxi"]) == same and not got[3], got if not isinstance(got, tuple) else got[0])

    # ---- the tests of the mods: in the test version and the pack of the mod tests, not in the normal package
    bare = tmp / "bare"
    shutil.copytree(MODS, bare, ignore=lambda d, names: [n for n in names if own_mods.is_test((pathlib.Path(d) / n).relative_to(MODS).as_posix()) or own_mods.is_test((pathlib.Path(d) / n).relative_to(MODS).as_posix() + "/")])
    check("Python: the mods without their tests give the sum of the normal package, and not the one of all files", own_mods.play_mark(bare) == own_mods.play_mark(MODS) != own_mods.play_mark(changed.parent)
          and own_mods.mark(own_mods.sums(bare)) != own_mods.mark(found) and own_mods.play_mark(bare).split(":")[1] == own_mods.mark(own_mods.sums(bare)).split(":")[1])
    check("... nothing of the tests is left in it, and every mod is", not [f for f in bare.rglob("*") if own_mods.is_test(f.relative_to(bare).as_posix())] and not (bare / "probe").exists() and sorted(own_mods.sums(bare)) == sorted(set(found) - {"probe"}))

    # ---- a package for tests brings mods of its own: its program is built with -DVINCO_OWN_MODS_FROM=<its mods>
    own = tmp / "tests-package"
    shutil.copytree(MODS / "taxi", own / "taxi")
    shutil.copytree(MODS / "pet", own / "things-probe")
    (own / "lib").mkdir()
    (own / "lib" / "tool.lua").write_text("return {}", encoding="utf-8")
    (own / "single.lua").write_text("x = 1", encoding="utf-8")
    check("Python: every folder with main.lua and manifest.ini is a mod, nothing else", sorted(own_mods.sums(own)) == ["taxi", "things-probe"])
    if isinstance(listed, tuple):
        got = by_cmake(own, tmp / "tests.h")
        check("cmake: the list of another folder names its mods, and says that it is not the source's", isinstance(got, tuple) and sorted(got[0]) == ["taxi", "things-probe"] and got[0]["taxi"] == found["taxi"] and not got[3] and got[2] != listed[2], got)
        again = (tmp / "tests.h").stat().st_mtime_ns
        by_cmake(own, tmp / "tests.h")
        check("cmake: a list that says the same is not written again (nothing is compiled anew)", (tmp / "tests.h").stat().st_mtime_ns == again)
        (own / "bad name").mkdir()
        (own / "bad name" / "main.lua").write_text("x", encoding="utf-8")
        (own / "bad name" / "manifest.ini").write_text("x", encoding="utf-8")
        check("cmake: a folder whose name the list cannot hold stops the build", isinstance(by_cmake(own, tmp / "bad.h"), str))

# ---- the rules around the list
install = re.search(r"install\(DIRECTORY mods-builtin/scripts/ DESTINATION bin/scripts([^\n]*)\)", text("CMakeLists.txt"))
left_out = re.findall(r'PATTERN "([^"]+)" EXCLUDE', install[1]) if install else []
check("what the package leaves out of a mod, the list leaves out too", bool(left_out) and all(own_mods.PLAYERS.match(p.replace("*", "x")) for p in left_out), left_out)
script = text("cmake/own_mods_list.cmake")
yes = ("taxi/test.lua", "better-life/parts/home/test.lua", "better-life/parts/home/rooms_test.lua", "probe/rounds.txt", "better-life/test.lua")
no = ("taxi/main.lua", "better-life/parts/home/contest.lua", "better-life/parts/home/test.txt", "taxi/parts/probe/main.lua", "better-life/keep.lua")
check("what counts as a test of a mod", all(map(own_mods.is_test, yes)) and not any(map(own_mods.is_test, no)))
check("the rule for the tests stands in four places, and says the same", 'set(no_tests PATTERN "test.lua" EXCLUDE PATTERN "*_test.lua" EXCLUDE REGEX "/scripts/probe$" EXCLUDE)' in text("CMakeLists.txt")
      and 'NOT name MATCHES "^test\\\\.lua$|_test\\\\.lua$" AND NOT "${mod}/${file}" MATCHES "^probe/"' in script
      and 'name == "test.lua" || endsWith(name, "_test.lua") || folder == "probe"' in text("menu/lua/own_mods.cpp")
      and own_mods.TESTS.pattern == r"(.*/)?(test|[^/]*_test)\.lua|probe/.*")
used = [f"{f.relative_to(MODS).as_posix()}: {line.strip()[:100]}" for f in sorted(MODS.rglob("*.lua")) if not own_mods.is_test(f.relative_to(MODS).as_posix())
        for line in f.read_text(encoding="utf-8", errors="replace").splitlines() if re.search(r'["/](test|\w+_test)\.lua["\']', line.split("--")[0])]
check("no mod reads a test of its own while it runs: they are not in the normal package", not used, used[:5])
check("cmake and Python have the same rule for a player's files", r'"^(store|settings)\\.(json|before-)" OR name MATCHES "\\.before-" OR name MATCHES "\\.part$"' in script and own_mods.PLAYERS.pattern == r"(store|settings)\.(json|before-)|.*\.before-|.*\.part$")
check("the list is written at every build of the Lua host, and when the build is set up", "add_custom_target(vinco_own_mods COMMAND" in text("cmake/vinco_own_mods.cmake") and "execute_process(COMMAND ${vinco_own_mods_call}" in text("cmake/vinco_own_mods.cmake")
      and "add_dependencies(${target} vinco_own_mods)" in text("cmake/vinco_own_mods.cmake") and "include(${CMAKE_CURRENT_LIST_DIR}/vinco_own_mods.cmake)" in text("cmake/vinco_version.cmake"))

# No mod of ours writes a file that came with it: after the first evening it would not be ours any more.
for mod in sorted(p for p in MODS.iterdir() if (p / "main.lua").is_file()):
    top = {f.name.lower() for f in mod.iterdir() if f.is_file()}
    written = set()
    for f in mod.rglob("*.lua"):
        if f.name == "test.lua":
            continue
        code = f.read_text(encoding="utf-8", errors="replace")
        names = dict(re.findall(r'\blocal\s+([A-Z_]+)\s*=\s*"([^"]+)"', code))
        for arg in re.findall(r'write_file\s*[,(]\s*([A-Z_]+|"[^"]+")', code):
            written.add((names.get(arg, "") if not arg.startswith('"') else arg.strip('"')).lower())
    check(f"{mod.name}: writes no file that came with it", not (written & top), sorted(written & top))

# The name of a folder decides nowhere any more, and the list of the tests is a thing of the tests.
program = {f.relative_to(ROOT).as_posix(): f.read_text(encoding="utf-8", errors="replace") for d in ("menu", "hook", "sdk") for f in (ROOT / d).rglob("*") if f.suffix in (".h", ".inc", ".cpp")}
check("the menu asks 'is it ours' by the files everywhere", sorted(n for n, t in program.items() if re.search(r"\bownMod\(", t)) == ["menu/lua/own_mods.cpp", "menu/mod_grants.h"]
      and sorted(n for n, t in program.items() if "ownModAsBuilt(" in t) == ["menu/lua/foreign_scripts.cpp", "menu/lua/host.cpp", "menu/lua/own_mods.cpp", "menu/mod_grants.h"])
check("nothing in the program puts another list in the place of the build's", sorted(n for n, t in program.items() if "ownListForTests" in t) == ["menu/lua/own_mods.cpp", "menu/mod_grants.h"])
check("the list is no file a player has: only the program holds it", [n for n in program if '#include "own_mods_list.h"' in program[n]] == ["menu/lua/own_mods.cpp"] and "own_mods_list" not in text("tools/make_release.py"))
check("the page of a changed mod of ours says why it asks", "This is not the version of this mod that came with VINC" in text("menu/lua/mod_own_rows.inc") and "vhmods::changedOwnMod(m.dir, m.folder, m.author)" in text("menu/lua/mod_own_rows.inc"))

# ---- the list of the last build, when there is one: never older than the mods
built = ROOT / "build" / "generated" / "own_mods_list.h"
if built.is_file():
    sums, _, mark, of_source = own_mods.read_list(built.read_text(encoding="utf-8"))
    if of_source:
        check("the list of the last build fits the mods (else: build again)", own_mods.compare(MODS, sums) == [] and mark == own_mods.mark(own_mods.sums(MODS)), own_mods.compare(MODS, sums)[:5])
    else:
        print("note: the last build was made with mods of another folder (-DVINCO_OWN_MODS_FROM): it is no release")
    program_file = ROOT / "build" / "Release" / "VINCO.asi"
    if program_file.is_file() and program_file.stat().st_mtime >= built.stat().st_mtime:
        check("the finished VINCO.asi holds the sum of its list, once", set(re.findall(rb"VINCO-OWN-MODS:[0-9a-f]{64}", program_file.read_bytes())) == {mark.encode()})

# ---- a finished package: its mods are the ones its program was built with
if "--bin" in sys.argv:
    folder = pathlib.Path(sys.argv[sys.argv.index("--bin") + 1])
    program_file = folder / "VINCO" / "VINCO.asi"
    marks = set(re.findall(rb"VINCO-OWN-MODS:[0-9a-f]{64}", program_file.read_bytes())) if program_file.is_file() else set()
    check("the package: VINCO.asi holds the sum of its list", len(marks) == 1, f"{len(marks)} in {program_file}")
    packed = own_mods.sums(folder / "scripts") if (folder / "scripts").is_dir() else {}
    tests = [f.relative_to(folder / "scripts").as_posix() for f in (folder / "scripts").rglob("*") if f.is_file() and own_mods.is_test(f.relative_to(folder / "scripts").as_posix())]
    if own_mods.is_test_version(program_file):  # with every file of the mods
        same = bool(packed) and marks == {own_mods.mark(packed).encode()}
    else:
        check("the package: the normal version comes without the tests of its mods", not tests, f"{len(tests)}, the first: {tests[:3]}. Install again, without -DVINCO_TEST_VERSION=ON")
        same = bool(packed) and set(re.findall(rb"VINCO-OWN-PLAY:[0-9a-f]{64}", program_file.read_bytes())) == {own_mods.play_mark(folder / "scripts").encode()}
    check("the package: its mods are the ones its VINCO.asi was built with", same,
          "the mods were changed after the build, or the program was built for other mods: build again, then install")
    check("the package: it was built from the source's own mods", marks == {own_mods.mark(own_mods.sums(MODS)).encode()}, "a build with -DVINCO_OWN_MODS_FROM is no release")

print(f"own_mods_test: {'FAIL' if bad else 'PASS'} ({done} checks, {len(bad)} faults)")
sys.exit(1 if bad else 0)
