#!/usr/bin/env python3
"""What the tests of menu/features/body cannot see: that the menu's tick really calls it, in the right order.

    python -I tests/body_wiring_test.py [source folder]
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
end = (ROOT / "menu" / "forward" / "K11.tick.inc").read_text(encoding="utf-8")


def body(name, text=menu):
    """The function, without comments; from its head to the closing bracket at the start of a line."""
    found = re.search(rf"^void {name}\([^;{{]*\) \{{\n(.*?)^\}}", text, re.M | re.S)
    assert found, f"{name} is not there"
    return re.sub(r"//.*", "", found.group(1))


# The phone crashed the game while a body was borrowed (2026-12-11): its keys are taken each tick, whatever the switches say.
held, frame = body("tickHeld"), body("tickHeldFrame", (ROOT / "menu" / "kept_switches.inc").read_text(encoding="utf-8"))
assert "tickHeldFrame(p);" in held
for call in ("tickPhoneGuard()", "tickAimMemory()"):
    line = next((l for l in frame.splitlines() if call in l), "")
    assert line and not re.match(r"\s*if\b", line), f"{call} is not called each tick"
assert "transformed()" in body("tickPhoneGuard")

# The replacer counts a try when its end is known, and the way back runs with Labs off as well.
tick = body("tickRound20")
assert re.search(r"^\s*VH_PERF_CALL\(\"r20\.tickBodyChange\", tickBodyChange\(\)\);", tick, re.M)
replace = body("tickCharacterReplace")
assert "g_replaceTries.resting(now)" in replace and "g_replaceTries.begun(tryModel(" in replace
assert "g_replaceTries.seen(a, vinco::body::changing()," in body("tickBodyChange", end)
# EVERYTHING BACK TO OWN also calls off a first body that is still loading: nothing is borrowed yet then.
undo = body("everythingBack", (ROOT / "menu" / "character_studio.inc").read_text(encoding="utf-8"))
way = next((l.strip() for l in undo.splitlines() if "backToStoryCharacter(" in l), "")
assert way == "if (transformed() || g_bodyPending) backToStoryCharacter(false);", f"everythingBack: {way or 'no way back'}"
print("body_wiring_test: PASS")
