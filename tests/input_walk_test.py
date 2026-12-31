#!/usr/bin/env python3
"""Who gets a key, played with the real menu: the page renderer (tests/pagerender_script.inc) presses, this file reads the texts
of each picture and says on which screen the player stands. The order itself is tested without a menu: tests/inputlayerstest.cpp.

Needs a build (target pagerender and VINCO) and Windows; without them it is skipped.
  python -X utf8 tests/input_walk_test.py [--build build] [--keep folder]
"""
import argparse
import concurrent.futures
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
CAR = "0x1E4C5B339626C217"  # Gauntlet Hellfire
WORLD = ["native 0x6471F11FF69D8A77 2", "native 0xD1F0E9882BD42914 1", "native 0x158C3F087DC97878 186", "native 0x92E8F3C3EA28A89F 200"]  # a player

# One line of a walk: what is pressed, then the screen that has to be there. Words of a press: a key of the page renderer (NUM5, ESC,
# F4 ...), "type:TEXT", "click:TEXT" (the first text that reads so; _ for a blank), "group:TEXT" and "tab:TEXT", "at:X,Y",
# "drag:X0,Y0,X1,Y1", "wheel:TURNED", "front:0" (another window in front), "slow:FRAMES,MS". A screen: "closed", or the title of the
# page and what lies over it: see screen().
CATALOGUE = [("NUM* NUM6", "Now, launcher"), ("NUM5", "Props, open")]
HEADER, STUDIO, LAUNCHER = "at:600,38", "at:1212,38", "at:278,38"  # in the menu's header: its search, and two buttons
MODERN = {HEADER: "at:1500,145", STUDIO: "at:110,812", LAUNCHER: "at:110,774", "click:MINI_BAR": "click:Mini_bar"}  # the same in the look Modern
# Signal Recorder, seven rows down: "Type custom pattern". Then a pattern that is not finished with Enter.
PATTERN = [("NUM* NUM2 NUM6 NUM6 NUM6 NUM5", "Signal Recorder, open"),
           ("NUM2 NUM2 NUM2 NUM2 NUM2 NUM2 NUM2 NUM5 type:XYZ", "Signal Recorder, open, pattern SET_PED_*XYZ")]
NAME = ("NUM/ type:SAVE_HERE_WITH ENTER NUM5 type:AB", "Search, naming ab")  # a name typed into a row of another page
WALKS = {
    "launcher and header search": ({}, {}, [
        ("", "Now"),
        ("NUM*", "Now, launcher"), ("NUM*", "Now"),
        ("NUM* NUM/", "Now, launcher"),  # no search under the launcher
        ("ESC", "Now"),
        ("NUM/", "Search, typing"), ("type:GOD", "Search, typing"),
        ("NUM*", "Search, launcher"),  # the launcher ends the typing, the words stay
        ("NUM*", "Search"), ("NUM0", "Now"),
        ("NUM/ type:GOD", "Search, typing, finds god"), ("NUM0", "Search, finds god"), ("NUM0", "Now"),  # first the typing, then the results
        ("NUM/ type:GOD", "Search, typing"), ("ESC", "Now"),  # Esc empties the field, that is its own key there
        ("NUM/", "Search, typing"), ("NUM0", "Now"),
        ("NUM* " + HEADER, "Now, launcher"), ("NUM0", "Now"),  # no field under the launcher, by a click neither
        ("NUM/ type:GOD ENTER", "Search"), ("NUM* NUM0", "Search"), ("ESC", "Now"),
        ("NUM0", "closed")]),
    "back from every depth": ({}, {}, [
        ("", "Now"),
        ("PGDN", "Vitals"), ("NUM9", "Moves"), ("NUM0", "Now"),
        ("group:SETTINGS tab:MENU NUM8 NUM5", "Menu Keys"), ("NUM0", "Menu"), ("ESC", "Now"), ("NUM0", "closed"),
        ("NUM* NUM/ type:GOD NUM2 NUM5 NUM+ NUM0", "closed"),  # keys used in the game
        ("F4", "Now"), ("F4", "closed"), ("F4", "Now")]),
    "a catalogue": ({}, {}, CATALOGUE + [
        ("NUM/", "Props, open, field"), ("type:CAR", "Props, open, words"),
        ("NUM0", "Props, open, words"),  # the typing ends, nothing else
        ("NUM*", "Props, open, launcher, words"), ("NUM0", "Props, open, words"),
        ("NUM0", "Build"), ("NUM0", "Now"), ("NUM0", "closed")]),
    "the header's search over a catalogue": ({}, {}, CATALOGUE + [
        (HEADER, "Search, typing"), ("type:GOD", "Search, typing"),
        ("NUM0", "Search"), ("NUM0", "Props"), ("NUM5", "Props, open"), ("F4", "closed")]),
    "a tool without a search of its own": ({}, {}, [
        ("NUM* NUM2 NUM6", "Now, launcher"), ("NUM5", "Discovery Candidates, open"),
        ("NUM/", "Search, typing"), ("type:GOD ENTER", "Search"), ("NUM0", "Discovery Candidates"),
        ("NUM0", "Discovery"), ("NUM0", "Now")]),
    "the mod library": ({}, {}, [
        ("group:MODS", "Library"), ("NUM/", "Library, field"), ("type:TAXI", "Library, open, words"),
        ("NUM0", "Library, open, words"), ("NUM0", "Library"),  # first the typing, then the words
        ("NUM/", "Library, field"), ("NUM0", "Library"),
        ("NUM/ type:TAXI ENTER", "Library, open, words"), ("NUM0", "Library"),
        ("NUM/ type:TAXI ESC", "Library"),
        ("NUM0", "Now")]),
    "the mini bar": (dict(style=1), {}, [
        ("", "mini bar"), ("NUM*", "Vitals"), ("F4", "closed"), ("F4", "Vitals"),
        ("click:MINI_BAR", "mini bar"), ("NUM/", "Search, typing"), ("ESC", "Vitals"),
        ("click:MINI_BAR", "mini bar"), ("click:FULL_SCREEN", "Vitals"),
        ("click:MINI_BAR", "mini bar"), ("NUM0", "closed")]),
    "a question": (dict(labs=1), {}, [
        ("group:INVENTORY tab:ITEMS_&_MONEY NUM.", "Items & money"), ("NUM5", "Items & money, question"),
        ("NUM*", "Items & money, question"), ("NUM/", "Items & money, question"),
        ("NUM+", "Items & money, question"),  # pins nothing, not even after the question
        ("NUM0", "Items & money"), ("group:HOME", "Now, nothing pinned"),
        ("group:INVENTORY tab:ITEMS_&_MONEY NUM5", "Items & money, question"), ("F4", "closed"), ("F4", "Items & money")]),
    "a name": (dict(labs=1, wait=200), {}, CATALOGUE + [
        ("NUM.", "Props, open, name"), ("NUM*", "Props, open, name"), ("NUM0", "Props, open"),
        ("NUM.", "Props, open, name"), ("ESC", "Props, open"), ("NUM0", "Build")]),
    "arranging the widgets": ({}, {}, [
        ("group:SETTINGS tab:MENU click:Arrange_widgets_on_the_screen", "Menu"), ("NUM5", "arranging"),
        ("NUM* NUM/ PGDN", "arranging"), ("NUM5", "Menu"), ("", "Menu"),  # kept, and not started again by the same press
        ("NUM5", "arranging"), ("wheel:-600", "arranging"), ("NUM5", "Menu"),  # the wheel turned meanwhile chooses no other row:
        ("NUM5", "arranging"), ("NUM0", "Menu"), ("NUM5", "arranging"), ("F4", "closed"), ("F4", "Menu"),
        ("wheel:-600", "Menu"), ("NUM5", "Menu"), ("NUM0", "Now"),  # ... and in the list it does
        ("NUM/ type:ARRANGE_WIDGETS_ON NUM5", "arranging"), ("ESC", "Search")]),  # from a result, with the field still open: Esc is not for it
    # A click that leads to another field, or away from the one that takes the letters, ends the typing there.
    "from the mod library's search into the header's": ({}, {}, [
        ("group:MODS NUM/", "Library, field"), (HEADER, "Search, typing"), ("type:GOD", "Search, typing, finds god"),
        ("NUM0", "Search"), ("NUM0", "Library"),
        ("NUM/ type:TAXI", "Library, open, words"), (HEADER, "Search, typing"), ("type:GOD", "Search, typing, finds god"),
        ("ESC", "Library, open, words"), ("NUM0", "Library"), ("NUM0", "Now")]),
    "from a pattern into the header's search": (dict(labs=1), {}, PATTERN + [
        (HEADER, "Search, typing"), ("type:GOD", "Search, typing, finds god"), ("ENTER NUM0", "Signal Recorder"), ("NUM0", "Signals"), ("NUM0", "Now")]),
    "from a pattern into the studio": (dict(labs=1), {"VH_RENDER_VEHICLE": CAR}, PATTERN + [
        (STUDIO, "vehicle studio"), ("NUM0", "Signal Recorder, open"), ("NUM0", "Signals")]),
    "from a pattern into the launcher": (dict(labs=1), {}, PATTERN + [
        (LAUNCHER, "Signal Recorder, open, launcher"), ("NUM0", "Signal Recorder, open"), ("NUM0", "Signals")]),
    "from a search into the studio": ({}, {"VH_RENDER_VEHICLE": CAR}, [
        ("group:MODS NUM/", "Library, field"), (STUDIO, "vehicle studio"), ("NUM/", "vehicle studio, typing"),
        ("type:HOOD", "vehicle studio, typing, words"), ("NUM0", "vehicle studio, words"), ("NUM0", "vehicle studio"), ("NUM0", "Library"),
        ("NUM0", "Now"), ("NUM/ type:GOD", "Search, typing"), (STUDIO, "vehicle studio"), ("ESC", "Search, finds god"), ("NUM0", "Now")]),
    "from a name into the header's search": ({}, {}, [
        NAME, (HEADER, "Search, typing"), ("type:GOD", "Search, typing"), ("NUM0", "Search"), ("NUM0", "Now")]),
    "from a name into the studio": ({}, {"VH_RENDER_VEHICLE": CAR}, [
        NAME, (STUDIO, "vehicle studio"), ("NUM0", "Search"), ("NUM0", "Now"), ("NUM0", "closed")]),
    "from a name to another name": (dict(labs=1), {}, [
        NAME, ("group:VEHICLE tab:GARAGE", "Garage"),  # another page ends it
        ("click:TYPE", "Garage, naming "), ("type:XY", "Garage, naming xy"), ("ESC", "Garage"), ("NUM0", "Now"),
        NAME, ("ESC NUM0", "Now")]),  # the row of the first name reads as before, so it is found again
    # SETTINGS > Menu > Keys, "Open / close menu:  F4  /  B": the next key is the row's, unless the menu was closed or the page changed.
    "the wait for a second key": ({}, {}, [
        ("NUM/ type:CLOSE_MENU ENTER", "Search"), ("NUM5 NUM0", "Search"), ("NUM0", "Now"),  # NUM0 was for the row, and was refused
        ("NUM/ type:CLOSE_MENU ENTER", "Search"), ("NUM5 F4", "closed"), ("F4", "Search"), ("NUM0", "Now"),
        ("NUM/ type:CLOSE_MENU ENTER", "Search"), ("NUM5 group:VEHICLE tab:GARAGE", "Garage"), ("NUM0", "Now")]),
    "from a search into the mini bar": ({}, {}, [
        ("NUM/ type:GOD", "Search, typing"), ("click:MINI_BAR", "mini bar"), ("NUM0", "closed")]),
    "the game's window loses the focus": ({}, {}, [
        ("front:0 front:1", "Now"),  # for a moment only
        ("front:0 slow:3,600 front:1", "closed"), ("F4", "Now"),  # also with a script that hardly gets a turn
        ("front:0 front:1 front:0 front:1", "Now"), ("front:0 slow:12,60 front:1", "closed")]),
    "the vehicle studio": ({}, {"VH_RENDER_VEHICLE": CAR}, [
        ("group:ME at:1212,38", "vehicle studio"), ("NUM*", "vehicle studio"), ("NUM+ NUM+ NUM+ ESC", "Vitals"),
        (STUDIO, "vehicle studio"), ("NUM/", "vehicle studio, typing"), ("NUM0", "vehicle studio"),  # an empty field is a step, too
        ("NUM/ type:HOOD", "vehicle studio, typing, words"), ("NUM0", "vehicle studio, words"), ("NUM0", "vehicle studio"),
        ("NUM/ type:HOOD ENTER NUM0", "vehicle studio"), ("NUM/ type:HOOD ESC", "vehicle studio"), ("NUM0", "Vitals"), ("NUM0", "Now")]),
    "the inspector": (dict(labs=1), {"VH_RENDER_VEHICLE": CAR}, [
        ("group:ME " + STUDIO + " click:INSPECT", "inspector"), ("NUM/", "inspector, typing"), ("NUM0", "inspector"),
        ("NUM/ type:TAXI", "inspector, typing, words"), ("NUM0", "inspector, words"), ("NUM0", "inspector"), ("NUM0", "Vitals")]),
    "the other two studios": (dict(labs=1), {}, [
        ("group:ME at:1212,38", "vehicle studio"), ("click:CHARACTER", "character"), ("ESC", "Vitals"),
        ("at:1212,38 click:WEAPON", "weapon studio"), ("ESC", "Vitals"),
        ("at:1212,38 click:CHARACTER", "character"), ("F4", "closed")]),
    "a list and its scroll bar": ({}, {}, [
        ("NUM/ type:A ENTER", "Search, first 1"), ("drag:1260,280,1260,900", "Search, moved")]),
}


WINDOWS = {"Library": None, "Discovery": None, "Discovery Candidates": "DISCOVERY CENTRE"}  # pages without a window, and one whose window has another title


def screen(t, modern=False):
    if not t:
        return "closed"
    # without the menu around it: beside a result of the search stands the same sentence, as the help of the row
    if "CLOSE MENU" not in t and any(x.startswith("Near the middle a widget centres itself") or x.startswith("ENTER or F4 keeps") for x in t):
        return "arranging"
    if "CLOSE MENU" not in t:
        for name, mark in (("mini bar", "FULL SCREEN"), ("weapon studio", "Weapon workshop"), ("vehicle studio", "Vehicle workshop"), ("inspector", "Inspector"),
                           ("character", "EDITOR  (NUM 7/9)")):
            if mark in t:
                typing = {"vehicle studio": "Type a part or a list" in t, "inspector": "ENTER keeps, ESC clears" in t}.get(name, False)
                return name + ", typing" * typing + ", words" * any(x.rstrip("|").lower() in ("hood", "taxi") for x in t)
        if t[0].startswith("VINCO ready on game build"):  # the notice of the start may still be there
            return "closed"
        return "unknown: " + " | ".join(t[:12])
    out = [t[t.index("CLOSE MENU") + 1]]
    launcher = any(x.startswith("CLICK a tile") for x in t)
    # each window has its X; in the look Modern that is a drawn cross, and the window is told by its title in capitals
    if t.count("X") > (launcher and not modern) or modern and WINDOWS.get(out[0], out[0].upper()) in t:
        out.append("open")
    if launcher:
        out.append("launcher")
    if "ENTER keep  ·  ESC clear" in t:
        out.append("typing")
    if out[0] in ("Props", "Library") and "typing" not in out:
        words = [x for x in t if x.rstrip("|") in ("car", "taxi")]
        hint = any(x.startswith("Search: name, class") or x.startswith("Search mods  (") for x in t)
        if words:
            out.append("words")
        elif not hint and (out[0] == "Library" or "open" in out):
            out.append("field")
    for i, x in enumerate(t):
        if x.startswith("typing: letters, digits, _"):
            out.append("pattern " + t[i - 1].rstrip("|"))
        elif "Name: " in x and x.endswith("_"):
            out.append("naming " + x[x.index("Name: ") + 6:-1].lower())
            break
    if any(x.startswith("IDENTIFY MODEL") for x in t):
        out.append("name")
    elif "CANCEL" in t:
        out.append("question")
    if out[0] == "Now" and any(x.startswith("Nothing pinned yet: NUM + or a right click on any row") for x in t):
        out.append("nothing pinned")
    if any(x.endswith(' functions match "god"') for x in t):
        out.append("finds god")
    for x in t:
        if "SHOWING " in x and " OF 200" in x:
            out.append("first 1" if "SHOWING 1-" in x else "moved")
    return ", ".join(out)


def steps_of(press, modern=False):
    out = []
    for word in press.split():
        word = MODERN.get(word, word) if modern else word
        what, _, rest = word.partition(":")
        rest = rest.replace("_", " ")
        if not rest:
            out.append(["key", word])
        elif what == "type":
            out.append(["type", rest])
        elif what == "click":
            out.append(["click", rest])
        elif what == "group":
            out.append(["clickin", 330, 32, 1820, 108, rest] if modern else ["clickin", 0, 0, 240, 900, rest])
        elif what == "tab":
            out.append(["clickin", 24, 216, 256, 720, rest.capitalize()] if modern else ["clickin", 240, 165, 1500, 215, rest])
        else:
            out.append([what, *rest.split(",")])
        out.append(["settle", 40 if what in ("at", "click") else 1 if what in ("front", "slow") else 6])
    return out


def play(name, look, renderer, menu, work):
    modern = look == 2
    options, env, walk = WALKS[name]
    run, out = work / "run", work / "out"
    run.mkdir(parents=True)
    out.mkdir()
    shutil.copy2(menu, run / "VINCO.asi")
    for f in ("VINCO_BaseCatalog.tsv", "VINCO_ModelNames.tsv", "VINCO_Workshop.tsv"):
        shutil.copy2(ROOT / f, run)
    (run / "VINCO_Theme.ini").write_text(f"theme=0\nstyle={options.get('style', 0)}\nbarplay=0\nlook={look}\nlooks=3\nskin=0\nmodlib=0\n")
    (run / "VINCO_ModLibrary.ini").write_text("classic=1\n")  # the page beside the menu's own column: its places are the ones below
    (run / "VINCO_Launch.ini").write_text("lang=en\nshow=0\nsetup=1\n")
    if options.get("labs"):
        (run / "VINCO_Unlock.ini").write_text("unlock=1\n")
    lines = [w.replace(" ", "\t") for w in WORLD] + [f"settle\t{options.get('wait', 60)}"]
    for i, (press, _) in enumerate(walk):
        lines += ["\t".join(map(str, s)) for s in steps_of(press, modern)] + [f"shot\t{i:02d}.png"]
    (work / "steps.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    code = subprocess.run([str(renderer), str(run), str(out)], env={**os.environ, **env, "VH_RENDER_SCRIPT": str(work / "steps.txt")},
                          timeout=240, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode
    log = (out / "render.log").read_text(encoding="utf-8", errors="replace").splitlines() if (out / "render.log").is_file() else []
    bad = [f"{name}: {x}" for x in log if "NOT DONE" in x or "script exception" in x]
    if code and not bad:
        bad.append(f"{name}: the page renderer ended with {code}")
    pages = {}
    if (out / "pages.tsv").is_file():
        for line in (out / "pages.tsv").read_text(encoding="utf-8-sig", errors="replace").splitlines():
            cells = line.split("\t")
            pages[cells[0]] = [c for c in cells[1:] if c]
    for i, (press, want) in enumerate(walk):
        got = screen(pages[f"{i:02d}.png"], modern) if f"{i:02d}.png" in pages else "no picture"
        # these are only said where a walk asks for them
        for extra in (", nothing pinned", ", finds god", ", first 1", ", moved"):
            if extra in got and extra not in want:
                got = got.replace(extra, "")
        if got != want:
            bad.append(f"{name}, step {i + 1} ({press or 'start'}): {got} instead of {want}")
    return [f"{'Modern' if modern else 'Studio'}: {b}" for b in bad]


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=pathlib.Path, default=ROOT / "build")
    ap.add_argument("--keep", type=pathlib.Path, help="keep the pictures and logs here (a new folder)")
    a = ap.parse_args()
    renderer, menu = a.build / "pagerender" / "Release" / "pagerender.exe", a.build / "Release" / "VINCO.asi"
    missing = [p for p in (renderer, menu) if not p.exists()]
    if sys.platform != "win32" or missing:
        print(f"input_walk_test: SKIPPED (missing: {missing[0] if missing else 'Windows'})")
        return 0
    with tempfile.TemporaryDirectory(prefix="vinco_walk_", ignore_cleanup_errors=True) as tmp:
        work = (a.keep or pathlib.Path(tmp)).resolve()
        with concurrent.futures.ThreadPoolExecutor(6) as pool:
            bad = [b for part in pool.map(lambda w: play(*w, renderer, menu, work / f"{w[1]}_{w[0]}".replace(" ", "_").replace("'", "")),
                                                 [(name, look) for look in (1, 2) for name in WALKS]) for b in part]
    for b in bad:
        print("FAIL", b)
    print(f"input_walk_test: {'FAILED' if bad else 'PASS'} ({len(WALKS)} walks in two looks, {sum(len(w[2]) for w in WALKS.values())} screens, {len(bad)} faults)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
