"""When the menu goes, the game gets its own garage place lists back.

tests/garagelotstest.cpp shows what happens to the lists; this shows that every way out of the menu takes that step. A menu that left
its longer lists in (a reload, a script fault) made the next one unable to put the game's own back before a save was loaded: the
three crashes of 2026-12-17/18 (code review 2026-12-25).
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def body(text, head):
    start = text.find(head)
    if start < 0:
        return None
    return re.sub(r"//[^\n]*", "", text[start:text.index("\n}\n", start)])


def main():
    menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
    wrong = []
    leave = body(menu, "\nvoid shutdownMenuPlugin() {")
    main_ = body(menu, "\nvoid scriptMain() {")
    stop = body(menu, '\nextern "C" __declspec(dllexport) void vincoStop(void) {')
    found = re.search(r"^void restoreLots\(\) \{([^\n]*)\}$", menu, re.M)  # one line: all it does is in menu/garage_lots.h
    restore = found.group(1) if found else None
    if None in (leave, main_, stop, restore):
        wrong.append("shutdownMenuPlugin(), scriptMain(), vincoStop() or restoreLots() was not found: look where they are now")
    else:
        if "vhgaragegame::restoreLots();" not in leave:
            wrong.append("shutdownMenuPlugin() does not put the game's own garage lists back")
        catches = main_.count("catch (")
        if catches < 2 or main_.count("shutdownMenuPlugin();") != catches:
            wrong.append("scriptMain(): not every catch ends with shutdownMenuPlugin()")
        if "shutdownMenuPlugin();" not in stop:
            wrong.append("vincoStop() does not call shutdownMenuPlugin()")
        # It runs on the way out, where the hook runs no natives for us: memory only.
        if restore.strip() != "vhgarage::restoreLots(kLotsMemory, g_lotsPatches);":
            wrong.append("restoreLots() does more than menu/garage_lots.h; on the way out of the menu it may only read and write memory")
    for w in wrong:
        print("garage_lots_leave_test: " + w)
    print("garage_lots_leave_test: " + ("FAIL" if wrong else "PASS"))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
