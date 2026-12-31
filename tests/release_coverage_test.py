"""Everything that still has to be tested in the game has a script in the release test.

A row marked Lab, Testing or Known gap in docs/FEATURES.md must be used by menu/release_*.inc (the release test in
SETTINGS), or stand in NO_SCRIPT with the reason why a script cannot test it. A reason that is no longer needed fails too.

The same for a row marked Released, which nobody has confirmed as stable yet: it has a step, or it stands in one of three
lists with its reason. LOOK_ONLY: nothing in the game or the menu can be asked about it, an eye or an ear judges it.
NEVER_PRESSED: a test must not press it, because it spends something, changes the save, reaches outside the game or needs
a hand. NOT_BUILT: it could get a step that proves something and puts everything back, and has none yet.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SEP = " \u203a "
NO_SCRIPT: dict[str, str] = {
    "Vitals \u203a Revive \u203a DEAD": "your character would have to die; when it fails the run ends there",
    "Vitals \u203a Revive \u203a DOWNED": "your character would have to be downed; when it fails the run ends there",
    "Look \u203a Character replacer: Jason": "changes who you play for good; a failed change ends the run",
    "Look \u203a Character replacer: Lucia": "changes who you play for good; a failed change ends the run",
    "Look \u203a Hulk form \u203a TRANSFORM": "changes who you play; a failed change ends the run",
    "Look \u203a Use the game's own switch flags": "only shows while you change who you play",
    "Nearby \u203a Saved person \u203a BECOME": "changes who you play; a failed change ends the run",
    "Garage \u203a All garages: 10 spots": "changes the garages of the save",
    "Garage \u203a Garage copy \u203a REMOVE": "changes the garages of the save",
    "Wanted \u203a Clear my crime record": "clears the record of the save, nothing brings it back",
    "Story \u203a Force mission fail": "needs a running mission",
    "Menu \u203a Game pad drives the menu": "needs a game pad in your hands",
}

PANEL = "a panel that is only read: it is on the picture of its tab (part Pictures of widgets and menu)"
LINE = "a line that is only read: it is on the picture of its tab"
GAP = "a locked row that only explains a gap: nothing to press"
NOTE = "its result is a notification for a reader; nothing in the game or the menu changes by it"
LOOK_ONLY: dict[str, str] = {
    "Vitals \u203a Panel: Current values": PANEL,
    "Vitals \u203a Panel: How training works": PANEL,
    "Look \u203a Panel: Body shape": PANEL,
    "Items & money \u203a Panel: Cash, bank, stash": PANEL,
    "Items & money \u203a Panel: Wallet": PANEL,
    "This vehicle \u203a Panel: Model ID": PANEL,
    "Handling \u203a Panel: Fuel and nitrous": PANEL,
    "Story \u203a Panel: Story status": PANEL,
    "Libraries \u203a Panel: Statistics": PANEL,
    "Look \u203a \u203a Select a clothing item to inspect it": LINE,
    "Weapons \u203a \u203a Select a weapon to inspect or equip if already owned": LINE,
    "Build \u203a \u203a Open the prop model catalogue": LINE,
    "Discovery \u203a \u203a Review discovered models before library import": LINE,
    "Story \u203a Relationship now": LINE,
    "Story \u203a Jason criminal status now": LINE,
    "Story \u203a Lucia criminal status now": LINE,
    "Bodyguards \u203a Bodyguards": LINE,
    "About \u203a Bugs and wishes (GitHub issues)": LINE,
    "Known gaps \u203a Research: friendly factions, damage proofs, police dispatch": GAP,
    "Known gaps \u203a Blocked: cutscene skip, clothing, bank balance": GAP,
    "Known gaps \u203a Radio: choose station / off": GAP,
    "Known gaps \u203a Full object-pool scan unavailable: no verified object iterator (the sweep above covers what the rays hit)": GAP,
    "This vehicle \u203a Engine \u203a START": "no native of this build says whether an engine runs (tools/natives.py find ENGINE): it is heard, not read",
    "Explorer \u203a Note your position": NOTE,
    "Explorer \u203a Weather reads \u203a POOLS": NOTE,
    "Explorer \u203a Weather reads \u203a STATE": NOTE,
    "System \u203a Performance: the last minute": NOTE,
    "Menu \u203a Sharp drawing on scaled displays": "how sharp the menu is drawn: only an eye can judge it, and every later picture of the run would be drawn the other way",
    "Build \u203a Spawned by you \u203a LIST": "opens a page of the menu: on the pictures of the tabs",
    "System \u203a Saves: copies and what stays in them": "opens a page of the menu: on the pictures of the tabs",
    "System \u203a Save builder": "opens a page of the menu: the part builder goes through it",
    "System \u203a What the pad says": LINE,
}
NEVER_PRESSED: dict[str, str] = {
    "Garage \u203a Delete the pictures of your cars": "deletes pictures of the player that nobody can bring back",
    "Look \u203a Back to my character": "changes who you play; a failed change ends the run (as the character replacer in NO_SCRIPT)",
    "Workshop \u203a Prepare for the workshop (no tracker, registered)": "changes which cars are yours in the save",
    "Items & money \u203a Food and drinks: top up": "changes your bag in the save",
    "Handling \u203a Put all widgets back": "throws your own places and sizes of all widgets away",
    "Nearby \u203a Select person \u203a AIM": "needs your own aim at a person",
    "Bodyguards \u203a Guards \u203a ATTACK AIM": "needs your own aim at a person",
    "Nearby \u203a Commands \u203a ATTACK NEAREST": "sends the test person at whoever stands nearest: a bystander of the street",
    "Build \u203a Delete \u203a ALL MINE": "removes everything you built in this session, not only the prop of the test",
    "Story \u203a Fetch the other character": "moves a main character of the story",
    "Explorer \u203a Run nearby-native layout probe": "a tester's tool that calls a native with other layouts and changes the row Nearby buffer layout by itself",
    "Explorer \u203a Set ped money field (max $65,535, not the wallet)": "writes a money field of your character",
    "System \u203a Saved settings \u203a FORGET": "removes your saved settings (VINCO_Settings.ini)",
    "System \u203a Import settings (VINCO_Import.ini)": "takes over a file VINCO_Import.ini of yours, if one lies there",
    "System \u203a Check for updates now": "asks a server on the internet",
    "System \u203a Check the files again": "reads the whole package from the disk for some seconds; filecheckruntest presses it",
    "System \u203a Reset the session stats": "throws your statistics away",
    "System \u203a Reset all values": "turns every switch and choice of yours back",
    "System \u203a Quit game": "ends the game",
    "About \u203a Copy for bug report": "writes over what your clipboard holds",
}
NOT_BUILT: dict[str, str] = {
    "Go to \u203a Stop auto-drive": "needs a drive by Auto-drive first, which has no step either; a test car, a waypoint and a minute",
    "Time & weather \u203a Game weather list \u203a APPLY": "half a minute for the sky to change, as each row of a named weather takes; the list itself has its step",
    "City \u203a Riot \u203a ON": "people of the street fight and get hurt; the civil war of the part Newest features tries the same fighters for half a minute",
}
RELEASED = {"only to look at": LOOK_ONLY, "never pressed by a test": NEVER_PRESSED, "could get a step": NOT_BUILT}


def rows(states: tuple[str, ...] = ("Lab", "Testing", "Known gap"), whole: bool = False) -> list[tuple[str, str]]:
    tab, out = "", []
    for line in (ROOT / "docs/FEATURES.md").read_text(encoding="utf-8").splitlines():
        if line.startswith("### "):
            tab = line[4:].strip()
        cells = [c.strip().replace("\\|", "|") for c in re.split(r"(?<!\\)\|", line)[1:-1]]
        if len(cells) == 3 and (cells[2] if whole else cells[2].split(",")[0]) in states:
            out.append((tab, cells[0]))
    return out


def scripts() -> str:
    text = "\n".join(p.read_text(encoding="utf-8") for p in sorted((ROOT / "menu").glob("release_*.inc")))
    text = re.sub(r"^\s*//.*$", "", text, flags=re.M)
    text = re.sub(r"VH_CAR\(\s*\"([^\"]+)\",\s*", r'("\1" VH_IN ', text)
    for name, tab in re.findall(r"#define (VH_\w+)\(row\) \"([^\"]+)\" VH_IN row", text):
        text = text.replace(name + "(", f'("{tab}" VH_IN ')
    return re.sub(r"\"\s*VH_IN\s*\"", SEP, text)


def own_arrest() -> list[str]:
    """What menu/ownarrest_probe.inc waits for word by word has to be said by the parts it looks at."""
    parts = ROOT / "mods-builtin" / "scripts" / "better-life" / "parts"
    probe = (ROOT / "menu" / "ownarrest_probe.inc").read_text(encoding="utf-8")
    lua = {p: "\n".join(f.read_text(encoding="utf-8") for f in sorted((parts / p).glob("*.lua")) if f.name != "test.lua") for p in ("city-services", "police-supremacy", "prison")}
    said = set(re.findall(r'(?<![\w])(?:calling|coming|cuffed|led|seated|riding|out|dark|station) = "([^"]+)"', lua["city-services"].split("local SAY = ", 1)[1].split("}", 1)[0]))
    waits = set(re.findall(r'"([^"]+)"', re.search(r"bool ownGoes.*?\{([^{}]*)\}", probe, re.S)[1]))
    bad = [f"ownarrest_probe.inc and ownarrest.lua do not say the same: {x}" for x in sorted(said ^ waits)]
    bad += [f"ownarrest_probe.inc waits for a text the mod does not have: {x}" for x in re.findall(r'says == "([^"]+)"', probe) if x not in said]
    for part, row in (("police-supremacy", "Stand still to give up"), ("police-supremacy", "Arrest as a scene"), ("police-supremacy", "The ride to the station"), ("police-supremacy", "The officer talks"),
                      ("city-services", "Your own arrest"), ("prison", "Stop it: back to where I was"), ("prison", "Sentence")):
        if f'"{row}"' not in probe or f'"{row}"' not in lua[part]:
            bad.append(f"the row {row} of {part} is not in both")
    return bad


def ways() -> list[str]:
    """A step that teleports and waits for the end of it has the 16 s that kLongest in menu/features/moving.cpp reckons with."""
    least, seen, bad = 16000, 0, []
    for path in sorted({*(ROOT / "menu").glob("release_*.inc"), *(ROOT / "menu").glob("*_probe.inc")}):
        for step in re.split(r"\b(?=(?:add|sceneStep)\()", path.read_text(encoding="utf-8")):
            has = re.match(r"\w+\([^\n]*?, (\d+), \[", step)
            if not has or "beginTeleport(" not in step or "g_tp.phase == 0" not in step:
                continue
            seen += 1
            for limit in [has[1], *re.findall(r"\bt > (\d{4,})", step)]:
                if int(limit) < least:
                    bad.append(f"{path.name}: a teleport may take {least} ms, this step gives it {limit}: {step.splitlines()[0]}")
    return bad if seen >= 5 else bad + [f"only {seen} steps that wait for a teleport were found: has the wording changed?"]


def police_car() -> list[str]:
    """The job that deletes a car and seats you in another one: tried through its own row, with pictures, and nothing of it stays."""
    text, row = (ROOT / "menu" / "release_rows.inc").read_text(encoding="utf-8"), "Police car to keep (the one you sit in)"
    scene = re.search(r"^void addPoliceCarToKeep\(\) \{.*?^\}", text, re.S | re.M)
    end = re.search(r"^void rowsEnd\(\) \{.*?^\}", text, re.S | re.M)
    if not scene or text.count("    addPoliceCarToKeep();") != 1:
        return [f"no scene of the release test for: {row}"]
    bad = [] if f'"Garage" VH_IN "{row}"' in scene[0] and "press(kRow)" in scene[0] else [f"the scene does not press the row: {row}"]
    bad += [f"no picture police-car-to-keep-{name}" for name in ("before", "after", "from-outside") if f'shot("police-car-to-keep-{name}"' not in scene[0]]
    if not end or not -1 < end[0].find("keepEnd();") < end[0].find("clearSpawned();"):
        bad.append("a stop in the middle leaves the cars of the scene behind")
    return bad


def main() -> int:
    text, bad = scripts(), own_arrest() + ways() + police_car()
    keys = {f"{tab}{SEP}{row}" for tab, row in rows()}
    assert len(keys) > 50, "docs/FEATURES.md could not be read"
    for key in sorted(keys):
        driven = f'"{key}"' in text
        if not driven and key not in NO_SCRIPT:
            bad.append(f"no script in the release test: {key}")
        if driven and key in NO_SCRIPT:
            bad.append(f"has a script now, take it off NO_SCRIPT: {key}")
    bad += [f"NO_SCRIPT names a row that is not in testing: {key}" for key in NO_SCRIPT if key not in keys]
    # Released and never confirmed as stable: a step, or one of the three lists with its reason
    released = {f"{tab}{SEP}{row}" for tab, row in rows(("Released",), whole=True)}
    assert len(released) > 100, "the rows marked Released could not be read from docs/FEATURES.md"
    listed = {key: name for name, table in RELEASED.items() for key in table}
    if sum(len(table) for table in RELEASED.values()) != len(listed):
        bad.append("a released row stands in two of the lists LOOK_ONLY, NEVER_PRESSED, NOT_BUILT")
    stepped = 0
    for key in sorted(released):
        driven = f'"{key}"' in text
        stepped += driven
        if not driven and key not in listed:
            bad.append(f"released, no step in the release test and no reason: {key}")
        if driven and key in listed:
            bad.append(f"has a step now, take it off its list ({listed[key]}): {key}")
    bad += [f"the list \"{name}\" names a row that is not marked Released: {key}" for key, name in listed.items() if key not in released]
    bad += [f"a reason is missing: {key}" for table in (NO_SCRIPT, *RELEASED.values()) for key, why in table.items() if len(why) < 12]
    for line in bad:
        print("FAIL", line)
    print(f"release coverage: {len(keys)} rows in testing, {len(keys) - len(NO_SCRIPT)} with a script, {len(NO_SCRIPT)} with a reason, {len(bad)} problems")
    print(f"released, never confirmed stable: {len(released)} rows, {stepped} with a step, " + ", ".join(f"{len(table)} {name}" for name, table in RELEASED.items()))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
