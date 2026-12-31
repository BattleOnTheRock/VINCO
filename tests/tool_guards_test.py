"""The tools in tools/ do not take away what they did not make, a check writes nothing, and a wrong word is answered with a sentence.

    python -I tests/tool_guards_test.py

Every case runs the tool itself on a small made-up folder; nothing in the source is written. The case of the picture atlas needs Pillow
and says so when it is not there.
"""
import contextlib
import importlib.util
import io
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools"
sys.dont_write_bytecode = True
bad, done, notes = [], 0, []


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(f"{what}{': ' + str(note)[-600:] if note else ''}")


def tool(name, *more, own_packages=False, cwd=None):
    """(exit code, what it said)"""
    r = subprocess.run([sys.executable, *(["-P", "-E"] if own_packages else ["-I"]), "-B", str(TOOLS / name), *map(str, more)], cwd=cwd,
                       stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


def load(name):
    spec = importlib.util.spec_from_file_location(name, TOOLS / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def calm(said):
    return "Traceback" not in said


with tempfile.TemporaryDirectory(prefix="vinco-guards-") as tmp:
    tmp = pathlib.Path(tmp)

    # ---- import_model_names.py: the table of names in the source is made by tools/model_names.py and has another form
    work = tmp / "import"
    work.mkdir()
    made = "# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\tclass\n# Made by tools/model_names.py: do not edit.\nvehicle\tspawn_key64\t0x00000000000000AA\tA car\tcars\n"
    table = work / "VINCO_ModelNames.tsv"
    table.write_text(made, encoding="utf-8", newline="\n")
    code, said = tool("import_model_names.py", cwd=work)
    check("import_model_names: without a list it writes nothing", code != 0 and table.read_text(encoding="utf-8") == made and calm(said), said)
    (work / "cars.tsv").write_text("spawn_key64\tmodel\n0x00000000000000BB\tother\n", encoding="utf-8")
    code, said = tool("import_model_names.py", "--vehicles", "cars.tsv", cwd=work)
    check("import_model_names: it does not write over the table another tool made", code != 0 and table.read_text(encoding="utf-8") == made and "model_names.py" in said and calm(said), said)
    code, said = tool("import_model_names.py", "--vehicles", "cars.tsv", "--out", "own.tsv", cwd=work)
    own = (work / "own.tsv").read_text(encoding="utf-8") if (work / "own.tsv").exists() else ""
    check("import_model_names: a table of its own is written", code == 0 and "vehicle\tspawn_key64\t0x00000000000000BB\tother\n" in own, said + own)
    code, said = tool("import_model_names.py", "--vehicles", "cars.tsv", "--out", "own.tsv", cwd=work)
    check("import_model_names: and written again", code == 0, said)

    # ---- used_natives.py: a list of the SDK in another form must not empty the menu's list
    un = load("used_natives")
    real = un.ROOT
    cpp = "namespace ENTITY {\n\tstatic inline float GET_X(Entity p0) { return vh::invoke<float>(0x0000000000000001ull, p0); }\n}\n"
    files = {"sdk/vinco/natives.h": cpp, "hook/native_table.inc": '// head\n{0x0000000000000001ull, "GET_X", "e", "f", "guide"},\n', "menu/a.inc": "float x = ENTITY::GET_X(e);\n"}
    un.ROOT = tmp / "natives"
    un.OUT = un.ROOT / "menu" / "used_natives.inc"
    for f, text in files.items():
        (un.ROOT / f).parent.mkdir(parents=True, exist_ok=True)
        (un.ROOT / f).write_text(text, encoding="utf-8", newline="\n")
    before, said = sys.argv, io.StringIO()
    sys.argv = ["used_natives.py"]
    try:
        with contextlib.redirect_stdout(said):
            check("used_natives: writes the list", un.main() == 0 and '"ENTITY::GET_X"' in un.OUT.read_text(encoding="utf-8"))
            good, stamp = un.OUT.read_bytes(), un.OUT.stat().st_mtime_ns
            check("used_natives: a current list is not written again", un.main() == 0 and un.OUT.stat().st_mtime_ns == stamp)
            (un.ROOT / "sdk/vinco/natives.h").write_text(cpp.replace("static inline float GET_X(Entity p0) {", "float GET_X(Entity p0)\n\t{"), encoding="utf-8")
            check("used_natives: natives.h in another form: refused, the list stays", un.main() != 0 and un.OUT.read_bytes() == good)
            sys.argv = ["used_natives.py", "--check"]
            check("used_natives: and the check fails", un.main() != 0)
    finally:
        sys.argv, un.ROOT = before, real

    # ---- build_wiki.py --check and list_features.py: a check writes nothing, a written page ends its lines with LF
    code, said = tool("build_wiki.py", "--check", "--out", tmp / "no-wiki")
    check("build_wiki --check: makes no folder", not (tmp / "no-wiki").exists() and calm(said), said)
    code, said = tool("list_features.py", "--out", tmp / "F.md")
    check("list_features: lines end with LF on every system", code == 0 and (tmp / "F.md").is_file() and b"\r" not in (tmp / "F.md").read_bytes(), said)

    # ---- make_stand_in_names.py --check: a table that is not there is a table that is not current
    (tmp / "index").mkdir()
    (tmp / "empty").mkdir()
    code, said = tool("make_stand_in_names.py", "--index", tmp / "index", "--root", tmp / "empty", "--check")
    check("make_stand_in_names --check: a missing table is named", code == 1 and calm(said) and said.count("not there") == 2 and not list((tmp / "empty").iterdir()), said)

    # ---- make_lists.py: places.txt is kept by hand; a line it cannot read is named with its number
    (tmp / "places.txt").write_text("# kind|x|y|z|name\nplane|1.0|2.0|3.0|A field\nplane|1.0|two|3.0|Another\n", encoding="utf-8")
    code, said = tool("make_lists.py", tmp / "lists-out", "--places", tmp / "places.txt")
    check("make_lists: a line of places.txt it cannot read", code != 0 and calm(said) and "places.txt:3:" in said and not (tmp / "lists-out").exists(), said)

    # ---- lang_coverage.py --missing: a language nobody has
    code, said = tool("lang_coverage.py", "--missing", "xx")
    check("lang_coverage --missing: an unknown language is refused with the ones there are", code == 2 and calm(said) and "de" in said and "es" in said, said)

    # ---- lua_docs.py --run: the example of a function that is gone does not run for ever
    docs = load("lua_docs")
    ran = []
    docs.subprocess = type("quiet", (), {"run": staticmethod(lambda command, **more: ran.append(command) or type("said", (), {"returncode": 0, "stdout": "all well\n"})())})
    mods = tmp / "docs" / "examples"
    for name, author in (("vh-gone", "Reference"), ("somebody-elses", "Somebody")):
        (mods / name).mkdir(parents=True)
        (mods / name / "manifest.ini").write_text(f"id = {name}\nauthor = {author}\n", encoding="utf-8")
    (mods / "notes.txt").write_text("x", encoding="utf-8")
    entry = docs.lua_api.Entry("now", "", "x", "bool", "C", "f")
    source = {entry.full: docs.Entry("1.0", [], ["vh.now()"])}
    with contextlib.redirect_stdout(io.StringIO()):
        code = docs.run([entry], source, "modtest", tmp / "docs")
    check("lua_docs --run: runs", code == 0 and len(ran) == 1)
    there = sorted(p.name for p in mods.iterdir())
    check("lua_docs --run: an example nobody makes any more is gone, what is not its own stays", there == ["notes.txt", "somebody-elses", "vhnow"], there)

    # ---- build_thumb_atlas.py: a wrong path must not cost the pictures that are there
    out = tmp / "atlas"
    (out / "thumbs").mkdir(parents=True)
    index = "# head\nclothing\tnative_hash32\t0x000000AA\t0\t0\nvehicle\tspawn_key64\t0x00000000000000AA\t0\t0\n"
    (out / "VINCO_Thumbs.tsv").write_text(index, encoding="utf-8", newline="\n")
    (out / "thumbs" / "clothing_0.png").write_bytes(b"a page")
    for name, text in (("map.tsv", "# nothing reviewed\n"), ("list.tsv", "0x000000AA\tshirt\n"), ("names.tsv", made)):
        (tmp / name).write_text(text, encoding="utf-8", newline="\n")
    if subprocess.run([sys.executable, "-P", "-E", "-c", "import PIL"], capture_output=True).returncode:
        notes.append("left out: the picture atlas (no Pillow)")
    else:
        code, said = tool("build_thumb_atlas.py", "--clothing-map", tmp / "map.tsv", "--clothing-list", tmp / "list.tsv", "--names", tmp / "names.tsv", "--out", out, own_packages=True)
        check("build_thumb_atlas: no picture found: refused, pages and index stay", code != 0 and calm(said) and (out / "thumbs" / "clothing_0.png").read_bytes() == b"a page"
              and (out / "VINCO_Thumbs.tsv").read_text(encoding="utf-8") == index, said)

    # ---- tests/thumb_atlas_files_test.py: a page nobody names, and a folder without an atlas
    def atlas_test(folder):
        r = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tests" / "thumb_atlas_files_test.py"), str(folder)], capture_output=True, text=True, encoding="utf-8", errors="replace")
        return r.returncode, (r.stdout + r.stderr).strip()

    code, said = atlas_test(tmp / "empty")
    check("thumb_atlas_files_test: without an atlas it says that it did not run", code == 0 and "SKIPPED" in said.splitlines()[-1], said)
    page = b"\x89PNG\r\n\x1a\n" + b"\0\0\0\rIHDR" + (1024).to_bytes(4, "big") * 2
    small = tmp / "small"
    (small / "thumbs").mkdir(parents=True)
    (small / "VINCO_Thumbs.tsv").write_text("# head\nvehicle\tspawn_key64\t0x00000000000000AA\t0\t0\n", encoding="utf-8", newline="\n")
    (small / "thumbs" / "vehicle_0.png").write_bytes(page)
    code, said = atlas_test(small)
    check("thumb_atlas_files_test: a small atlas passes", code == 0 and "PASS" in said, said)
    (small / "thumbs" / "vehicle_1.png").write_bytes(page)
    code, said = atlas_test(small)
    check("thumb_atlas_files_test: a page that no row names is found", code != 0 and "vehicle_1.png" in said, said)

    # ---- tests/package_complete_test.py: a package that is older than the source
    def package_test(folder):
        r = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tests" / "package_complete_test.py"), str(folder)], capture_output=True, text=True, encoding="utf-8", errors="replace")
        return r.returncode, (r.stdout + r.stderr).strip()

    src = tmp / "source"
    parts = {"mods-builtin/scripts/a/main.lua": "bin/scripts/a/main.lua", "mods-builtin/scripts/a/parts/b/main.lua": "bin/scripts/a/parts/b/main.lua", "lang/de.txt": "bin/VINCO/lang/de.txt",
             "mapnames/10-x.tsv": "bin/VINCO/mapnames/10-x.tsv", "thumbs/ped_0.png": "bin/VINCO/thumbs/ped_0.png", "sdk/vinco/natives.h": "SDK/vinco/natives.h",
             "VINCO_BaseCatalog.tsv": "bin/VINCO/VINCO_BaseCatalog.tsv", "NOTICE.md": "NOTICE.md"}
    for name in parts:
        (src / name).parent.mkdir(parents=True, exist_ok=True)
        (src / name).write_text("of " + name + "\n", encoding="utf-8", newline="\n")
    (src / "mods-builtin/scripts/a/store.json").write_text("{}", encoding="utf-8")  # the player's: never packed
    code, said = package_test(src)
    check("package_complete_test: without a package it says that it did not run", code == 0 and "SKIPPED" in said.splitlines()[-1], said)

    def install():
        for name, there in list(parts.items()) + [("NOTICE.md", "bin/VINCO/NOTICE.md")]:
            (src / ("package/" + there)).parent.mkdir(parents=True, exist_ok=True)
            (src / ("package/" + there)).write_bytes((src / name).read_bytes())

    install()
    code, said = package_test(src)
    check("package_complete_test: a package of today passes", code == 0 and "PASS" in said and "SKIPPED" not in said, said)
    for what, change, names in (
            ("a script changed after the install", lambda: (src / "mods-builtin/scripts/a/parts/b/main.lua").write_text("newer\n", encoding="utf-8"), "bin/scripts/a/parts/b/main.lua is not the"),
            ("a translation changed after the install", lambda: (src / "lang/de.txt").write_text("newer\n", encoding="utf-8"), "bin/VINCO/lang/de.txt is not the"),
            ("a language that was not installed", lambda: (src / "lang/fr.txt").write_text("new\n", encoding="utf-8"), "bin/VINCO/lang/fr.txt is missing"),
            ("a script that the source no longer has", lambda: (src / "package/bin/scripts/a/old.lua").write_text("old\n", encoding="utf-8"), "bin/scripts/a/old.lua is in the package"),
            ("a table changed after the install", lambda: (src / "VINCO_BaseCatalog.tsv").write_text("newer\n", encoding="utf-8"), "VINCO_BaseCatalog.tsv is not the"),
            ("a licence text only at the top", lambda: (src / "package/bin/VINCO/NOTICE.md").unlink(), "bin/VINCO/NOTICE.md is missing")):
        change()
        code, said = package_test(src)
        check("package_complete_test: " + what, code == 1 and names in said and said.count("FAIL ") == 1, said)
        (src / "lang/fr.txt").unlink(missing_ok=True)
        (src / "package/bin/scripts/a/old.lua").unlink(missing_ok=True)
        install()
    for where in ("mods-builtin/scripts/a/settings.json", "package/bin/scripts/a/settings.json"):
        (src / where).write_text("{}", encoding="utf-8")
    code, said = package_test(src)
    check("package_complete_test: a player's settings of a mod in the package", code == 1 and "settings.json is what a player set" in said, said)
    for where in ("mods-builtin/scripts/a/settings.json", "package/bin/scripts/a/settings.json"):
        (src / where).unlink()
    (src / "package/bin/scripts/a/store.json.bak").write_text("{}", encoding="utf-8")
    code, said = package_test(src)
    check("package_complete_test: what the player saved is not counted", code == 0 and "PASS" in said, said)
    test_of_a = src / "mods-builtin/scripts/a/test.lua"
    test_of_a.write_text("a test\n", encoding="utf-8", newline="\n")
    code, said = package_test(src)
    check("package_complete_test: the normal package needs no test of a mod", code == 0 and "PASS" in said, said)
    (src / "package/bin/scripts/a/test.lua").write_bytes(test_of_a.read_bytes())
    code, said = package_test(src)
    check("package_complete_test: a test of a mod in the normal package", code == 1 and "bin/scripts/a/test.lua is a test of a mod" in said and said.count("FAIL ") == 1, said)
    (src / "package/bin/VINCO/VINCO.asi").write_bytes(b"MZ ... VINCO-TEST-VERSION ...")
    code, said = package_test(src)
    check("package_complete_test: ... and in the test version, where it belongs", code == 0 and "PASS" in said, said)
    (src / "package/bin/scripts/a/test.lua").unlink()
    code, said = package_test(src)
    check("package_complete_test: the test version without a test of a mod", code == 1 and "bin/scripts/a/test.lua is missing" in said, said)
    test_of_a.unlink(), (src / "package/bin/VINCO/VINCO.asi").unlink()
    only = tmp / "only-package"
    (only / "package/bin").mkdir(parents=True)
    code, said = package_test(only)
    check("package_complete_test: a package without its source is not passed", code == 0 and "SKIPPED" in said.splitlines()[-1], said)

# ---- the installer knows every mod that comes with VINCO: it takes exactly these for ours when a copy has no list of its files
text = " ".join((TOOLS / "install-vinco.ps1").read_text(encoding="utf-8").split())
listed = text[text.index("$OwnMods = "):text.index("#", text.index("$OwnMods = "))].split("=", 1)[1]
listed = sorted(name.strip(" '") for name in listed.split(","))
there = sorted(p.parent.name for p in (ROOT / "mods-builtin" / "scripts").glob("*/main.lua"))
check("install-vinco.ps1: $OwnMods names the mods of mods-builtin/scripts", listed == there and len(there) > 20,
      f"only in the list: {sorted(set(listed) - set(there))}, only in the folder: {sorted(set(there) - set(listed))}")

# ---- nothing that the menu writes for the player lies in the mods of the source: the install would pack it (store.json is left out, the rest not)
left = sorted(f.relative_to(ROOT).as_posix() for f in (ROOT / "mods-builtin" / "scripts").rglob("*")
              if f.is_file() and re.fullmatch(r"(store|settings)\.(json|before-).*", f.name))
check("mods-builtin: no saved settings of a mod", not left, f"delete: {left}")

# ---- tools/check_mod.py finds nothing to put right in the mods that come with VINCO, the lines by which they name each other included
# Known: the three below carry stage.lua, the shared code for scenes, and never call its S.things; the checker reads code, not which
# function runs (tests/stage_copies_test.py asks for "spawn" where S.things or S.person is used). A row that is no longer needed is a fault.
READS_CODE_ONLY = {"firefights": 'permission "spawn" is missing, vh.spawn_object needs it', "chaos": 'permission "spawn" is missing, vh.spawn_object needs it', "city-hack": 'permission "spawn" is missing, vh.spawn_object needs it'}
sys.path.insert(0, str(TOOLS))
checker = load("check_mod")
entries = checker.lua_api.read_api(ROOT)[0]
since = {name: one.since for name, one in checker.lua_docs.read_source((ROOT / checker.lua_docs.SOURCE).read_text(encoding="utf-8"))[0].items()}
mods = sorted(p.parent for p in (ROOT / "mods-builtin" / "scripts").glob("*/main.lua"))
for mod in mods:
    found = [text for kind, text in checker.look(mod, entries, since) if kind == "FAULT"]
    known = [text for text in found if READS_CODE_ONLY.get(mod.name, "\0") in text]
    check(f"check_mod: {mod.name} has nothing to put right", found == known, found)
    check(f"check_mod: {mod.name} still needs its row in READS_CODE_ONLY", bool(known) == (mod.name in READS_CODE_ONLY))
check("check_mod: the mods were looked at", len(mods) > 20, len(mods))

# ---- tools/list_features.py finds the call that builds a row as the one pattern did that it had before (9 s a run, now a quarter second)
features = load("list_features")
PATTERN = r'((?:(?:lab|risky|confirmed)\()*)\b(act|onOff|keptRow|oneOf|buttonFor)\("%s"'
code = ('react("One"); xlab(act("One"), 1); lab(risky(onOff("Two", &x))); confirmed(keptRow("Three")); oneOf("A (b) [c]", 2); buttonFor ("Four"); '
        'said("Five"); act("Five"); risky (act("Six")); lab(lab(lab(act("Seven")))); act("Sev"); act("Seven");' + " " * 300 + 'act("Far")')
for label in ("One", "Two", "Three", "A (b) [c]", "Four", "Five", "Six", "Seven", "Sev", "Far", "None", "", "("):
    m = re.search(PATTERN % re.escape(label), code)
    check(f"list_features: the call of {label!r}", features.call_of(code, label) == (m and (m.start(), m.group(1), m.group(2), m.end())), features.call_of(code, label))

# ---- tools/check_all.py: its own test, and the two things only it asks, on this source
code, said = tool("check_all.py", "--self-test")
check("check_all: self-test", code == 0 and "PASS" in said, said)
code, said = tool("check_all.py", "--only", "library-sums,atlas")
check("check_all: the library files are those of LIBRARY-SHA256SUMS.txt, the atlas keeps its rules", code == 0 and "check_all: PASS (2 checks)" in said, said)

# ---- tools/log_evidence.py names rows by their label: a row that got another name would be reported as "not in docs/FEATURES.md" for ever
evidence = load("log_evidence")
listed = evidence.maturity()
for row, _, _ in evidence.RULES:
    check(f"log_evidence: the row {row!r} is in docs/FEATURES.md", row in listed)
rows = {f"{name} \u203a {e[1]}" for _, pages in features.collect()[0] for name, _, entries in pages for e in entries or [] if e[0] == "row"}
for row in evidence.REVOKED:
    check(f"log_evidence: the row {row!r} is a row of the menu", row in rows)

for line in notes:
    print(line)
for line in bad:
    print("FAIL", line)
print(f"tool_guards_test: {'FAIL' if bad else 'PASS'} ({done} checks, {len(bad)} faults)")
sys.exit(1 if bad else 0)
