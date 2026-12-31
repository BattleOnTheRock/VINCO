#!/usr/bin/env python3
"""docs/MODS.md against the mods themselves: a block for each one, with the version of its manifest.ini, and no block for one that is gone.

    python tests/mods_page_test.py          compares
    python tests/mods_page_test.py --fix    writes the versions of the manifests into the page
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS, PAGE = ROOT / "mods-builtin" / "scripts", ROOT / "docs" / "MODS.md"


def manifest(path: Path) -> dict[str, str]:
    lines = path.read_text(encoding="utf-8-sig").splitlines()
    return {k.strip(): v.strip() for k, eq, v in (line.partition("=") for line in lines) if eq}


def main() -> int:
    wanted = {}
    for path in [*SCRIPTS.glob("*/manifest.ini"), *SCRIPTS.glob("*/mod/manifest.ini"), *SCRIPTS.glob("better-life/parts/*/manifest.ini")]:
        if path.parent not in (SCRIPTS / "better-life", SCRIPTS / "probe"):  # the bundle itself has its version from the release; Game probe is of the test version, no page for players names it
            m = manifest(path)
            wanted[m["name"]] = m["version"]
    text = PAGE.read_bytes().decode("utf-8")
    wrong, seen = [], set()

    def block(m: re.Match) -> str:
        name = m[1].strip()
        line = re.search(r"(?m)^- \*\*Version:\*\* ([0-9.]+)", m[0])
        if name not in wanted:
            if line: wrong.append(f"{name}: a block for a mod that is not there")
            return m[0]
        seen.add(name)
        if not line:
            wrong.append(f"{name}: its block has no line Version")
            return m[0]
        if line[1] == wanted[name]: return m[0]
        wrong.append(f"{name}: {line[1]} on the page, {wanted[name]} in its manifest.ini")
        return m[0][:line.start(1)] + wanted[name] + m[0][line.end(1):]

    new = re.sub(r"(?ms)^#{2,4} ([^\r\n]+).*?(?=^#{1,4} |\Z)", block, text)
    wrong += [f"{name}: no block on the page" for name in sorted(set(wanted) - seen)]
    if "--fix" in sys.argv[1:] and new != text: PAGE.write_bytes(new.encode("utf-8"))
    for line in wrong: print("docs/MODS.md:", line)
    print(f"mods_page_test: {'FAIL' if wrong else 'PASS'} ({len(wanted)} mods and parts, {len(wrong)} wrong)")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
