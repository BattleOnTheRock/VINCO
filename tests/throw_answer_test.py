#!/usr/bin/env python3
"""What vh.throw answers a mod is what became of the throw: wherever the menu answers it, the answer of the throwing itself is passed on.
A yes of its own let the gravity gun hold people it could not move. What the throwing answers is tried in throwstest.cpp."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ANSWERS = re.compile(r"\bbool\s+throwEntity\s*\([^)]*\)\s*(?:const\s*)?(?:override\s*)?\{(.*?)\}", re.S)
PASSED_ON = re.compile(r"^return\s+(?:[\w:]*::)?throw(?:Entity|Out)\s*\([^;]*\)\s*;$")

found = 0
for f in sorted(p for p in (ROOT / "menu").rglob("*") if p.suffix in (".cpp", ".h", ".inc") and ".before-" not in p.as_posix()):
    for body in ANSWERS.findall(re.sub(r"//[^\n]*", "", f.read_text(encoding="utf-8", errors="replace"))):
        if body.split() == ["return", "false;"]: continue  # the empty base in luahost.h
        assert PASSED_ON.match(" ".join(body.split())), f"{f.relative_to(ROOT).as_posix()}: throwEntity does not pass on the answer of the throwing: {' '.join(body.split())}"
        found += 1
assert found >= 1, "nobody in menu/ answers vh.throw any more: look for its new name"
print(f"throw_answer_test PASS: {found} places")
