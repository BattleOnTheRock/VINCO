"""Release gate: a release is built only when everything below passes (ROADMAP.md, P0 quality).

Usage: python -I tools/release_gate.py [--version X.Y.Z] [--root DIR] [--skip-tests]

Checks, in order:
  1. tests      the Python test suites (regression_test too) and build/Release/luatest.exe (CTest: build-windows.ps1)
     natives    every native the menu calls is in the NativeDB table and menu/used_natives.inc is current
  2. features   docs/FEATURES.md is what tools/list_features.py makes from the menu source
  3. wiki       the feature specs are valid and match the menu; docs/wiki is current (tools/build_wiki.py --check)
  4. version    the menu's build line, the in-menu changelog and CHANGELOG.md name this version (with --version)
  5. privacy    no user folder paths or private mail addresses in the text files that are published
Exit 0 when all pass, 1 with the reasons otherwise. make_release.py runs it first.
"""
import argparse
import pathlib
import re
import subprocess
import sys
import tempfile

TESTS = ["source_sanity", "ui_contract_test", "redesign_layout_test", "model_names_test", "thumb_atlas_files_test",
         "regression_test"]
TEXT = {".md", ".txt", ".py", ".cpp", ".h", ".inc", ".lua", ".ini", ".toml", ".ps1", ".bat", ".yml", ".tsv", ".json", ".cmake"}
PRIVATE = [
    (re.compile(r"[A-Za-z]:[\\/]+Users[\\/]+(?!<|%|\$|\.\.\.|Public\b|you\b|USER\b|name\b)[^\\/\s\"'`]+", re.I), "a user folder path"),
    (re.compile(r"[\w.+-]+@(?:gmail|googlemail|outlook|hotmail|gmx|web|yahoo|icloud)\.\w+", re.I), "a private mail address"),
]
SKIP_DIRS = {"build", "package", ".git", "thumbs", "logs", "__pycache__", "_deps"}


def run(cmd, cwd):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return r.returncode, (r.stdout + r.stderr).strip().splitlines()


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--version")
    ap.add_argument("--root", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    ap.add_argument("--skip-tests", action="store_true", help="only when the tests just ran in the same tree")
    args = ap.parse_args()
    root = args.root.resolve()
    py = sys.executable
    fails = []

    if not args.skip_tests:
        for t in TESTS:
            code, out = run([py, "-I", f"tests/{t}.py"], root)
            if code:
                fails.append(f"tests: {t} failed: {out[-1] if out else ''}")
        lua = root / "build" / "Release" / "luatest.exe"
        if lua.exists():
            code, out = run([str(lua)], root)
            if code:
                fails.append(f"tests: luatest failed: {out[-1] if out else ''}")
        else:
            fails.append("tests: build/Release/luatest.exe missing - build first")

    with tempfile.TemporaryDirectory() as tmp:
        code, out = run([py, "-I", "tools/list_features.py", "--out", str(pathlib.Path(tmp) / "F.md")], root)
        made = (pathlib.Path(tmp) / "F.md")
        if code or not made.exists() or made.read_text(encoding="utf-8") != (root / "docs" / "FEATURES.md").read_text(encoding="utf-8"):
            fails.append("features: docs/FEATURES.md is not current - run tools/list_features.py")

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
    done = [l.lower() for l in (root / "ROADMAP.md").read_text(encoding="utf-8").splitlines() if l.startswith("- [x]")]
    for m in re.finditer(r"^\| ([^|]+?) \| planned", readme, re.M):
        item = m.group(1).strip().lower()
        if any(item in l for l in done):
            fails.append(f"readme: '{m.group(1).strip()}' is listed as planned, but ROADMAP.md marks it done")

    code, out = run([py, "-I", "tools/used_natives.py", "--check"], root)  # central native validation (0.8.2)
    if code:
        fails += [l for l in out if "FAIL" not in l] or ["natives: used_natives --check failed"]

    code, out = run([py, "-I", "tools/build_wiki.py", "--check"], root)
    if code:
        fails += [l for l in out if "FAIL" not in l] or ["wiki: build_wiki --check failed"]

    if args.version:
        v = re.escape(args.version)
        menu = (root / "menu" / "menu.cpp").read_text(encoding="utf-8")
        if not re.search(rf'kBrandName \+ " {v}"', menu):
            fails.append(f"version: the menu's build line does not say {args.version}")
        compat = (root / "menu" / "compat.h").read_text(encoding="utf-8")
        if not re.search(rf'kVersion\[\] = "{v}"', compat):
            fails.append(f"version: menu/compat.h kVersion (update check) does not say {args.version}")
        if not re.search(rf'"\d{{4}}-\d\d-\d\d  Release {v}"', menu):
            fails.append(f"version: the in-menu changelog has no 'Release {args.version}' entry")
        if not re.search(rf"Release {v}\b", (root / "CHANGELOG.md").read_text(encoding="utf-8")):
            fails.append(f"version: CHANGELOG.md has no 'Release {args.version}' entry")

    # in a clone: the files git publishes; in a working folder: every text file there
    if (root / ".git").exists():
        code, listed = run(["git", "ls-files"], root)
        candidates = [root / l for l in listed] if code == 0 else list(root.rglob("*"))
    else:
        candidates = list(root.rglob("*"))
    for f in candidates:
        if not f.is_file() or f.suffix.lower() not in TEXT or SKIP_DIRS & set(f.relative_to(root).parts):
            continue
        if ".before-" in f.name or f.name.endswith(".local"):
            continue
        text = f.read_text(encoding="utf-8", errors="ignore")
        for pat, what in PRIVATE:
            m = pat.search(text)
            if m:
                fails.append(f"privacy: {f.relative_to(root).as_posix()} contains {what}")

    for leftover in list((root / "mods-builtin").rglob("store.json*")) + list((root / "package" / "bin" / "scripts").rglob("store.json*")):
        fails.append(f"package: {leftover.relative_to(root).as_posix()} is a mod's saved settings - delete it")

    for line in fails:
        print("release_gate: " + line)
    print(f"release_gate: {'FAIL' if fails else 'PASS'} ({len(fails)} problem(s))")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
