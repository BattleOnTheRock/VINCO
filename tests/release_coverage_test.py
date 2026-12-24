"""Everything that still has to be tested in the game has a script in the release test.

A row marked Lab, Testing or Known gap in docs/FEATURES.md must be used by menu/release_*.inc (the release test in
SETTINGS), or stand in NO_SCRIPT with the reason why a script cannot test it. A reason that is no longer needed fails too.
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


def rows() -> list[tuple[str, str]]:
    tab, out = "", []
    for line in (ROOT / "docs/FEATURES.md").read_text(encoding="utf-8").splitlines():
        if line.startswith("### "):
            tab = line[4:].strip()
        cells = [c.strip().replace("\\|", "|") for c in re.split(r"(?<!\\)\|", line)[1:-1]]
        if len(cells) == 3 and cells[2].split(",")[0] in ("Lab", "Testing", "Known gap"):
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
    for line in bad:
        print("FAIL", line)
    print(f"release coverage: {len(keys)} rows in testing, {len(keys) - len(NO_SCRIPT)} with a script, {len(NO_SCRIPT)} with a reason, {len(bad)} problems")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
