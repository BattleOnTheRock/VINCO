"""Switching Labs off puts back what Labs rows do, and leaves every other row alone.

Auto-drive left Labs on 2026-12-20, cruising around included: a drive under way goes on when Labs goes off. Should a row of it become a
Labs row again, Labs off has to end that drive, or the player could not reach its row any more.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def main():
    menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
    wrong = []
    row = re.search(r'^\s*([\w(]*)buttonFor\("Auto-drive: cruise around"', menu, re.M)
    start = menu.find("\nvoid round20LabsOff() {")
    if not row or start < 0:
        wrong.append("the row 'Auto-drive: cruise around' or round20LabsOff() was not found: look where they are now")
    else:
        is_lab = "lab(" in row.group(1)
        ends = "driveStop(" in re.sub(r"//[^\n]*", "", menu[start:menu.index("\n}\n", start)])
        if is_lab != ends:
            wrong.append("'Auto-drive: cruise around' is " + ("a Labs row, but Labs off lets it drive on" if is_lab else "no Labs row, but Labs off ends it"))
    for w in wrong:
        print("labs_off_test: " + w)
    print("labs_off_test: " + ("FAIL" if wrong else "PASS"))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
