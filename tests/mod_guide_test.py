#!/usr/bin/env python3
"""docs/MOD-GUIDE.de.md and .es.md are as the mods and the language files are: tools/build_mod_guide.py --check, and that this check bites.

    python -I tests/mod_guide_test.py [source folder]
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]


def run(root: Path) -> tuple[int, str]:
    r = subprocess.run([sys.executable, "-I", "-X", "utf8", str(root / "tools" / "build_mod_guide.py"), "--check"], capture_output=True, encoding="utf-8")
    return r.returncode, r.stdout + r.stderr


def main() -> int:
    if hasattr(sys.stdout, "reconfigure"): sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    code, said = run(ROOT)
    wrong = [] if code == 0 else [said.strip()]
    with tempfile.TemporaryDirectory() as folder:           # a copy with one mistake at a time
        copy = Path(folder)
        for f in ("tools/build_mod_guide.py", "tools/lang_coverage.py", "tools/mod_map.py", "tests/page_links_test.py", "docs/MODS.md", "docs/MOD-GUIDE.de.md", "docs/MOD-GUIDE.es.md", "lang/de.txt", "lang/es.txt"):
            (copy / f).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / f, copy / f)
        shutil.copytree(ROOT / "mods-builtin" / "scripts", copy / "mods-builtin" / "scripts", ignore=lambda d, names: [n for n in names if Path(d, n).is_file() and not n.endswith((".lua", ".ini")) and n != "guide.txt"])
        guide, page = copy / "mods-builtin/scripts/taxi/guide.txt", copy / "docs/MOD-GUIDE.es.md"
        for file, change, must in ((guide, lambda b: b + b"\nThis sentence has nobody ever translated for you.\n", "not in lang/de.txt: 'This sentence has nobody"),
                                   (guide, lambda b: b + b"\n{no_such_key}\n", "{no_such_key} is no key row of the mod"),
                                   (page, lambda b: b + b"written by hand\n", "docs/MOD-GUIDE.es.md is out of date"),
                                   (copy / "docs/MODS.md", lambda b: b.replace(b"### Taxi fares", b"### Taxi rides"), "docs/MODS.md has no block 'Taxi fares'")):
            was = file.read_bytes()
            file.write_bytes(change(was))
            code, said = run(copy)
            if code == 0 or must not in said: wrong.append(f"this mistake is not found: {must}\n{said.strip()[-600:]}")
            file.write_bytes(was)
        code, said = run(copy)
        if (code == 0) != (len(wrong) == 0) and not wrong: wrong.append(f"the untouched copy: {said.strip()[-600:]}")
    for line in wrong: print(line)
    print(f"mod_guide_test: {'FAIL' if wrong else 'PASS'} ({ROOT})")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
