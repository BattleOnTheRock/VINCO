"""The tests that pass here pass in the public repository as well.

Usage: python -I tests/public_copy_test.py [--all] [--keep]

The workflow there runs every test written in Python (CMakeLists.txt, tools/release_gate.py) on what tools/export_public_repo.py
publishes. A test that needs a file which stays here turns it red at every push. This test makes such a copy in the temp folder, without
the picture pages and galleries, and runs the tests in it that read pages or ask what is published; --all runs every one. A test that
fails here, too, is not a matter of the copy and is only named.

The copy is also looked through for private data as the export and the release gate do it: neither may stop at what we publish on purpose,
and both have to stop at a real one. And the export never empties a folder with the source in it.
"""
import argparse
import concurrent.futures
import importlib.util
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "tools" / "export_public_repo.py"
GATE = ROOT / "tools" / "release_gate.py"
LEFT_OUT = ("docs/gallery", "thumbs/")  # large, and tests/page_links_test.py takes a copy without them
ASKS = re.compile(r"export_public_repo|page_links_test|\.md\b|[\"']docs\b")


def load(script):
    spec = importlib.util.spec_from_file_location(script.stem, script)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run_test(root, name, more):
    r = subprocess.run([sys.executable, "-I", "-B", str(root / "tests" / name), *more], cwd=root, capture_output=True, text=True,
                       encoding="utf-8", errors="replace")
    return r.returncode, (r.stdout + r.stderr).strip().splitlines()


def privacy_faults(export, gate, copy):
    names = sorted(p.relative_to(copy).as_posix() for p in copy.rglob("*") if p.is_file())
    faults = [f"the export stops at {hit}" for hit in export.scan(copy)] + [f"the release gate says: {f}" for f in gate.check_privacy(copy, names)]
    users = "/Us" + "ers/"  # in two parts: this file is one of those looked through
    for name, text in (("docs/USING.md", f"C:{users}Somebody/x".replace("/", "\\")), ("hook/log.cpp", f"// C:{users}Annabel/x"), ("menu/menu.cpp", f"// C:{users}Ann/x")):
        page = copy / name  # a real one, also one that begins like an example, and an example in another file
        was = page.read_bytes()
        page.write_bytes(was + b"\n" + text.encode() + b"\n")
        if not any(hit.startswith(name + ":") for hit in export.scan(copy)):
            faults.append(f"the export lets {text} in {name} pass")
        if not gate.check_privacy(copy, [name]):
            faults.append(f"the release gate lets {text} in {name} pass")
        page.write_bytes(was)
    return faults


def copy_faults(work, every):
    export, gate = load(SCRIPT), load(GATE)
    names = [f for entry in export.INCLUDE + export.LOCAL_DATA if not entry.startswith(LEFT_OUT) for f in export.files_for(entry)]
    copy = work / "public"
    for name in names:
        to = copy / name
        to.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, to)
    tests = sorted(p.name for p in (copy / "tests").glob("*_test.py")
                   if p.name != pathlib.Path(__file__).name and (every or ASKS.search(p.read_text(encoding="utf-8"))))
    faults, notes = privacy_faults(export, gate, copy), []
    given = gate.python_tests(ROOT, work)  # what the gate gives each test; only the pages with the galleries are asked for more there
    if not {"page_links_test.py", "page_menu_test.py", "old_names_test.py"} <= set(tests):
        faults.append("the tests of the pages are not among the published ones")

    def look(name):
        more = given[name[:-3]]
        if more is None:
            return name, None, [], 0
        if name[:-3] in gate.MORE:
            more = []
        code, out = run_test(copy, name, more)
        return name, code, out, run_test(ROOT, name, more)[0] if code else 0

    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        for name, code, out, here in pool.map(look, tests):
            if code is None:
                notes.append(f"{name} did not run: its program is not built")
            elif code and here:
                notes.append(f"{name} fails here as well")
            elif code:
                faults.append(f"{name} passes here and fails in the public copy: " + " | ".join(out[-3:]))
    return faults, notes, len(tests)


def folder_faults(work):
    """A made-up source inside a repository: a call with the folder above it, or one in it, stops before anything is deleted."""
    faults, above = [], work / "above"
    script = above / "between" / "source" / "tools" / SCRIPT.name
    script.parent.mkdir(parents=True)
    shutil.copyfile(SCRIPT, script)
    shutil.copyfile(GATE, script.parent / GATE.name)
    (above / ".git").mkdir()
    (above / "between" / ".git").mkdir()
    mine = [above / "other.txt", above / "between" / "source" / "precious.txt"]
    for file in mine:
        file.write_text("x", encoding="utf-8")
    source = script.parent.parent
    for dst in (above, above / "between", source / ".." / "..", source, source / "inside"):
        r = subprocess.run([sys.executable, "-I", "-B", str(script), "--dst", str(dst)], capture_output=True, text=True, encoding="utf-8", errors="replace")
        if not r.returncode or "nothing done" not in r.stderr:
            faults.append(f"the export takes {dst.relative_to(work)} as its destination: {(r.stdout + r.stderr).strip()[-200:]}")
        if not script.is_file() or not all(f.is_file() for f in mine):
            faults.append(f"the export with the destination {dst.relative_to(work)} deleted the source or what lies beside it")
            break
    beside = above / "beside"
    r = subprocess.run([sys.executable, "-I", "-B", str(script), "--dst", str(beside)], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if not faults and (r.returncode or not (beside / "tools").is_dir() and "0 files" not in r.stdout):
        faults.append(f"the export does not take a folder beside the source: {(r.stdout + r.stderr).strip()[-200:]}")
    return faults


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--all", action="store_true", help="every test, not only those that read pages")
    ap.add_argument("--keep", action="store_true", help="leave the copy in the temp folder")
    args = ap.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    if not SCRIPT.is_file():
        print("public_copy_test: PASS, this is a public copy itself")
        return 0
    work = pathlib.Path(tempfile.mkdtemp(prefix="vinco_public_")).resolve()
    try:
        faults = folder_faults(work)
        more, notes, count = copy_faults(work, args.all)
        faults += more
    finally:
        if args.keep:
            print(f"kept: {work}")
        else:
            shutil.rmtree(work, ignore_errors=True)
    for note in notes:
        print("note: " + note)
    for fault in faults:
        print("FAIL: " + fault)
    print(f"public_copy_test: {'FAIL' if faults else 'PASS'} ({count} tests in a public copy, {len(faults)} faults)")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
