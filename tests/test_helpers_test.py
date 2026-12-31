"""What the tests share is there once: the hash of a name in Python (tools/shared.py), starting another program (tests/support/run_program.h),
and the sample values of the made-up games look like real ones."""
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
bad = []


def ok(what, cond, detail=""):
    if not cond:
        bad.append(f"{what}  -> {detail}")


def code(path):
    """A C++ file without its comments."""
    return re.sub(r"//.*", "", path.read_text(encoding="utf-8"))


# ---- the hash of a name ----
own = [p.relative_to(ROOT).as_posix() for folder in ("tests", "tools") for p in sorted((ROOT / folder).rglob("*.py"))
       if re.search(r"<<\s*10\b[^#\n]*\n(?:.*\n){0,6}?.*>>\s*11\b", p.read_text(encoding="utf-8"))]
ok("the hash of a name stands in tools/shared.py only", own == ["tools/shared.py"], own)

# ---- starting another program ----
# These need what the helper does not give. Everybody else takes it: it keeps "not started", "too late" and the exit code apart and leaves nobody alive.
OWN_START = {
    "tests/support/run_program.h": "the helper",
    "tests/support/live_menu.h": "works with the program while it runs",
    "tests/runprogramtest.cpp": "its test: a child that starts one more",
    "tests/bordertest.cpp": "needs the handle of the program that is over, and its words",
    "tests/inputhooktest.cpp": "a desktop of its own",
    "tests/pagerender_main.cpp": "a tool, with many variables for the child",
    "tests/plugintest.cpp": "a process that never runs",
    "tests/padfeelhooktest.cpp": "its own end is what is watched: ExitProcess",
    "tests/radioappstest.cpp": "works with its player while it runs",
    "tests/reportsruntest.cpp": "talks to its server while it runs, and ends it by closing its input",
    "tests/startguardtest.cpp": "a desktop of its own",
    "tests/wholetest.cpp": "a desktop of its own, and it can be told to stop",
    "tests/windowtest.cpp": "a desktop of its own",
}
starts = {p.relative_to(ROOT).as_posix() for kind in ("*.cpp", "*.h", "*.inc") for p in (ROOT / "tests").rglob(kind) if re.search(r"\bCreateProcess[AW]?\s*\(", code(p))}
ok("a test starts a program with tests/support/run_program.h (one that cannot goes into OWN_START here, with its reason)", starts <= set(OWN_START), sorted(starts - set(OWN_START)))

# ---- sample values ----
REAL = {0x000C00, 0x010000, 0xC0000005}  # two versions, and the number Windows has for a wrong address


def made_up(digits):
    """Repeated digits, or four and more that count up."""
    digits = digits.lstrip("0").upper()
    up = "0123456789ABCDEF"
    return len(digits) > 1 and (len(set(digits)) == 1 or bool(re.search(r"(.)\1{3}", digits)) or any(digits[i:i + 4] in up for i in range(len(digits) - 3)))


ok("(the rule)", all(map(made_up, ("11", "F0000022", "ABCDEF0123", "12345678"))) and not any(map(made_up, ("9", "35", "6C1F", "C7F85520", "2E71C9A4F06B83D5"))))
lua = code(ROOT / "tests/luatest.cpp")
wild = re.search(r"^struct WildGame .*?^};", lua, re.M | re.S)
ok("the wild game is there", wild)
for name, text in (("tests/support/fake_game.h", code(ROOT / "tests/support/fake_game.h")), ("WildGame in tests/luatest.cpp", wild[0] if wild else "")):
    found = [d for d in re.findall(r"\b0x([0-9A-Fa-f]+)", text) if made_up(d) and int(d, 16) not in REAL]
    ok(f"{name}: sample values are neither repeated nor counting digits", not found, found)

print("\n".join("FAIL  " + b for b in bad) or "test helpers PASS")
raise SystemExit(bool(bad))
