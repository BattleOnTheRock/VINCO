#!/usr/bin/env python3
"""Every guard in hook/ says what it does after a fault (code review D4). The rule "after __except comes afterFault" was a habit only:
a stack that ran out once must be put right in the block (crash.h, afterFault; or _resetstkoflw), else the next overflow ends the game.

    python -I tests/hook_guards_test.py [source folder]

A guard without it is allowed only when it is counted below, per file. The numbers are the state of 2026-12-26, taken as it was: nobody
has yet said for each of them why it needs none (it only reads memory, or it ends the thread). A new one makes this test fail; so does a
file that has fewer than the table says, so that the table shrinks with the code.
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
BARE = {"crash.cpp": 1, "guard_start.cpp": 1, "mirror.cpp": 3, "natives.cpp": 3, "overlay.cpp": 1, "parts.cpp": 3, "plugins.cpp": 1, "scripts.cpp": 1, "tasks.cpp": 2}
HELPERS = ("afterFault(", "_resetstkoflw")


def block(text, at):
    """The text of the block that opens at or after AT, with the three lines that follow it."""
    start = text.find("{", at)
    depth, i = 0, start
    while 0 <= i < len(text):
        depth += text[i] == "{"
        depth -= text[i] == "}"
        if depth == 0:  # the block, and the three lines behind it: "} __except (...) {\n}\nafterFault(fault);" is how most of them read
            return text[start:i + 1] + "\n".join(text[i + 1:].split("\n", 4)[:4])
        i += 1
    return text[start:] if start >= 0 else ""


def bare_guards(text):
    code = re.sub(r"//[^\n]*", lambda m: " " * len(m.group()), text)  # a comment is no guard and no call
    out = []
    for m in re.finditer(r"__except\s*\(", code):
        depth, i = 0, m.end() - 1
        while i < len(code):  # past the filter expression
            depth += code[i] == "("
            depth -= code[i] == ")"
            if depth == 0:
                break
            i += 1
        if not any(h in block(code, i) for h in HELPERS):
            out.append(code.count("\n", 0, m.start()) + 1)
    return out


def self_check():
    sample = """a(); __try { b(); } __except (keepFault(x, &f)) { afterFault(f); }
// __except (in a comment) { }
__try { c(); } __except (EXCEPTION_EXECUTE_HANDLER) {
    if (n) { d(); }
}
x1();
x2();
x3();
x4();
__try { e(); } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) { if (code == 1) _resetstkoflw(); }
__try { g(); } __except (1) { // afterFault(f);
}
h();
i();
j();
__try { k(); } __except (keepFault(x, &f)) {
}
afterFault(f);"""
    assert bare_guards(sample) == [3, 11], bare_guards(sample)


def main():
    self_check()
    bad, found, total = [], {}, 0
    for path in sorted((ROOT / "hook").glob("*")):
        if path.suffix not in (".cpp", ".h", ".inc"):
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        total += len(re.findall(r"__except\s*\(", re.sub(r"//[^\n]*", "", text)))
        lines = bare_guards(text)
        if lines:
            found[path.name] = lines
    for name in sorted(set(found) | set(BARE)):
        have, may = found.get(name, []), BARE.get(name, 0)
        if len(have) > may:
            bad.append(f"hook/{name}: {len(have)} guards without afterFault or _resetstkoflw (lines {', '.join(map(str, have))}), {may} are counted: "
                       "put afterFault(fault) first in the new block, or say here why it needs none")
        elif len(have) < may:
            bad.append(f"hook/{name}: only {len(have)} guards without afterFault are left, the table says {may}: lower the number")
    for line in bad:
        print("FAIL", line)
    if total < 20:
        print("FAIL the guards of hook/ were not found:", total)
        bad.append("")
    print(f"hook_guards_test: {'FAIL' if bad else 'PASS'} ({total} guards in hook/, {sum(map(len, found.values()))} without afterFault, all counted)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
