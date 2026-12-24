#!/usr/bin/env python3
"""What trainingtest cannot see: how the menu and the release test use the rows of the training.

    python -I tests/training_wiring_test.py [source folder]
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
release = (ROOT / "menu" / "release_training.inc").read_text(encoding="utf-8")
rows = (ROOT / "menu" / "release_rows.inc").read_text(encoding="utf-8")


def body(head, text=menu):
    """The function, without comments; from its head to the closing bracket at the start of a line."""
    found = re.search(rf"^{re.escape(head)}[^;{{]*\{{[^\n]*\n(.*?)^\}}", text, re.M | re.S)
    assert found, f"{head} is not there"
    return re.sub(r"//.*", "", found.group(1))


def row(label):
    """The code of one row on the page, up to the next one."""
    at = menu.index(f'("{label}"')
    return menu[menu.rindex("\n        ", 0, at):at + re.search(r"\n        \w", menu[at:]).start()]


FROZEN, WHO = "item.onOff.at == &vinco::training::rows().frozen", "item.oneOf.at == &vinco::training::rows().who"

# Whose training it is is never saved: a saved one stood there in place of whoever you play, and "Set max" changed the other lead.
# What is frozen has its own file. Both hold for the reset as well: it may not end what no snapshot could bring back.
savable, reset = body("bool savableItem("), body("void resetAllValues(")
for what in (FROZEN, WHO):
    assert re.search(rf"if \({re.escape(what)}\) return false;", savable), f"saved with the other choices: {what}"
skip = re.search(rf"if \({re.escape(FROZEN)} \|\| {re.escape(WHO)}\) continue;", reset)
assert skip and skip.start() < reset.index("applyValue("), "the reset leaves both rows alone"
assert reset.index("applyValue(") < reset.index("vinco::training::followYou();"), "after the reset it stands on whoever you play"
assert "frozenNow()" in reset and "frozen training stays frozen" in reset and "frozen training stays frozen" in row("Reset all values"), "the reset says so"

# Lucia's fifth level of strength is given once: only the row that asks first may take it, and it asks whose values it changes.
low, level, top = row("Set low (level 1)"), row("Set this level"), row("Set max (level 4)")
assert "asks(" in low and "vinco::training::lowQuestion" in low and "setLevel(0, GetTickCount64(), true)" in low
assert "GetTickCount64(), true" not in level + top and "level 5 is left as it is" in level and "level 5 is left as it is" in top
ask = body("void activateOption(int pageIndex, int itemIndex, int direction = 0")
assert ask.index("askNow(item);") < ask.index("g_confirm = {true"), "the question is made when it is asked"

# The release test freezes cardio: what the player has frozen of the other skills is not its business.
test = body("void addTraining(", release)
assert ".any(" not in test and test.count("[train::kCardio].on") >= 2, "the release test looks at cardio only"

# Its steps are tried by trainingtest; here only that the menu runs them, and that a stop in the middle asks for the put-back as well.
assert '\n#include "release_training.inc"\n' in rows and "addTraining();" in body("void addMe(", rows), "the release test has the steps"
assert "trainedBack();" in body("void rowsEnd(", rows), "a stop in the middle gives the level back"
assert "giveBack(" in body("bool trainedBack(", release), "it goes back by itself: after a stop nobody asks a second time"
assert test.count("train::lend(") == 2, "both changes of the level are lent, so that a load ends them"
print("training_wiring_test: PASS")
