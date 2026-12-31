#!/usr/bin/env python3
"""How the built-in mods hang together, out of their own code: writes docs/BETTER-LIFE.md.

    python -I tools/mod_map.py            writes the page
    python -I tools/mod_map.py --check    writes nothing, says what is out of date (exit 1); tests/mod_map_test.py runs it

For every part of Better Life and every single mod: its state (parts/<id>/manifest.ini and better-life/state.txt), what it needs, which
mods it works with, the events it sends and hears. The events come from tests/events_doc_test.py, which reads them out of the code.
An event that nobody hears, or that nobody sends, is an error unless it stands below in FOR_OTHERS or FROM_OUTSIDE with its reason; a line
there that is no longer true is an error, too.
"""
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS, PAGE = ROOT / "mods-builtin" / "scripts", ROOT / "docs" / "BETTER-LIFE.md"
BUNDLE = SCRIPTS / "better-life"
MANY = 8                                         # more senders or listeners than this: only how many

# Sent, and no built-in mod hears it: meant so.
FOR_OTHERS = {
    "lies_down": "stage.lua in every mod: nobody starts anything with somebody who lies on the ground", "stage_begins": "where a vehicle of this mod begins just now; every stage.lua hears it and puts none of its own there",
    "item_added": "something new lies in the inventory", "item_moved": "a thing was put elsewhere in the inventory", "item_removed": "something left the inventory",
    "items_changed": "something in the inventory is different",
    "train_ride": "a ride as a passenger is over: from, to and the fare",
    "life_over": "a run of One life is over",
    "outbreak_sound": "where a sound of the undead would be heard, for whoever can play one; only sent when a choice of Outbreak is switched on",
    "better_state": "which parts of Better Life run now, for a mod that stands beside it",
    "volunteered": "you worked for nothing",
    "job_reference": "what a firm writes about you",
    "air_done": "an order in the air is done",
    "airside": "the airfields you have a pass for, for guards and jobs of your own",
    "hunt": "licence, seasons and what was taken, for gun shops, news and rangers of your own",
    "letter_read": "whoever wrote it", "letter_late": "whoever wrote it", 
    "community_done": "the community service of a verdict is served",
    "date_due": "a date of the calendar has come",
    "dialogue_choice": "for the author of a conversation",
    "dialogue_over": "for the author of a conversation",
    "dialogue_refused": "for the author of a conversation",
    "dialogue_started": "for the author of a conversation",
    "city_hack": "you hacked something",
    "harbour_done": "a job at the harbour is done",
    "talk_choice": "for the author of a conversation",
    "talk_over": "for the author of a conversation",
    "title": "you earned a title",
    "probe_brakes_set": "the answer to the release test: how worn the brakes are",
    "uninvited": "every mod with a scene hears it, through the shared stage.lua",
}
# Heard, and no built-in mod sends it: who does.
MENU, TEST, AUTHOR = "the menu", "the release test of the menu", "a mod of yours"
FROM_OUTSIDE = {
    **{e: MENU for e in ("entered_vehicle", "left_vehicle", "player_died", "player_spawned", "wanted_changed", "menu_opened", "menu_closed", "mod_loaded", "interface", "life_choice", "goods_changed", "save_loaded", "start_place", "game_screen", "hand_meal", "ledger_new")},
    **{e: TEST for e in ("custody_test", "patrol_test", "patrol_test_end", "rescue_test", "rescue_test_end", "ride_test", "ride_test_end", "probe_brakes")},
    **{e: AUTHOR for e in ("dialogue", "airside_ask", "dialogue_stop", "hunt_ask", "better_switch")},
}


def load_events():
    spec = importlib.util.spec_from_file_location("events_doc_test", ROOT / "tests" / "events_doc_test.py")
    module = importlib.util.module_from_spec(spec)
    was, sys.argv = sys.argv, [sys.argv[0], str(ROOT)]      # it reads its folder from there
    try: spec.loader.exec_module(module)
    finally: sys.argv = was
    return module


def fields(path: Path) -> dict[str, str]:
    return dict(re.findall(r"(?m)^(\w+)\s*=\s*(.*?)\s*$", path.read_text(encoding="utf-8-sig"))) if path.exists() else {}


def parts() -> list[dict]:
    """The rows of PARTS in better-life/main.lua, in their order."""
    text = (BUNDLE / "main.lua").read_text(encoding="utf-8-sig")
    block = text[text.index("local PARTS = {"):]
    block = block[:block.index("\n}")]
    out, area = [], ""
    for m in re.finditer(r'\{area = "([^"]+)"\}|\{id = "([\w-]+)", name = "([^"]+)", on = (\w+)(.*?)about = "([^"]+)"', block, re.S):
        if m[1]: area = m[1]
        else: out.append({"id": m[2], "name": m[3], "on": m[4] == "true", "area": area, "about": m[6], "folder": BUNDLE / "parts" / m[2]})
    return out


def singles() -> list[dict]:
    out = []
    for folder in sorted(SCRIPTS.iterdir()):
        if not (folder / "main.lua").exists() or folder == BUNDLE or folder.name == "probe": continue  # that one is of the test version only
        guide = (folder / "guide.txt").read_text(encoding="utf-8-sig").splitlines() if (folder / "guide.txt").exists() else []
        first = next((l for l in guide if l.strip() and not l.startswith(("title:", "#"))), "")
        out.append({"id": folder.name, "name": fields(folder / "manifest.ini").get("name", folder.name), "on": False, "area": "Single mods",
                    "about": re.match(r".*?[.!](?=\s|$)|.*", first.replace("*", ""))[0], "folder": folder})
    return out


def states() -> dict[str, tuple[str, str]]:
    path = BUNDLE / "state.txt"
    rows = re.findall(r"(?m)^([\w-]+)\|(testing|experimental)\|(.+?)\s*$", path.read_text(encoding="utf-8-sig")) if path.exists() else []
    return {i: (s, m) for i, s, m in rows}


def needs(mod: dict, code: str, sent: dict) -> list[str]:
    out, info = [], fields(mod["folder"] / "manifest.ini")
    if "spawn" in info.get("permissions", ""): out.append("*SETTINGS › Labs*, experimental spawning, for people and vehicles")
    if mod["id"] in sent.get("place_find", ()): out.append("*Map markers* for real places")
    if re.search(r"better\.level|= vh\.better$", code, re.M) and mod["id"] != "needs": out.append("*Needs* for hunger, thirst and rest")
    if "vh.phone_app" in code: out.append("the game's phone for its app (the mod's own page does the same without it)" if mod["id"] != "phone" else "the game's phone")
    if info.get("requires"): out.append(info["requires"])
    return out


def page() -> tuple[str, list[str]]:
    ev, wrong = load_events(), []
    sent, heard, unclear = ev.events()
    sent = {k: v for k, v in sent.items() if v}
    heard = {k: v for k, v in heard.items() if v}
    wrong += unclear
    code = {mod: "\n".join(t for f, t in folder.items()) for mod, folder in ev.mods().items()}
    state, mine, alone = states(), parts(), singles()
    everyone = [*mine, *alone]
    name = {m["id"]: m["name"] for m in everyone} | {"better-life": "Better Life"}
    for i in state:
        if i not in {m["id"] for m in mine}: wrong.append(f"better-life/state.txt: there is no part {i}")
    for folder in sorted((BUNDLE / "parts").iterdir()):
        if (folder / "main.lua").exists() and folder.name not in name: wrong.append(f"parts/{folder.name}: PARTS in better-life/main.lua does not name it")

    unheard, unsent = sorted(set(sent) - set(heard)), sorted(set(heard) - set(sent))
    wrong += [f"{e}: {', '.join(sorted(sent[e]))} sends it and nobody hears it. Connect it, or say in FOR_OTHERS (tools/mod_map.py) whom it is for" for e in unheard if e not in FOR_OTHERS]
    wrong += [f"{e}: {', '.join(sorted(heard[e]))} hears it and nobody sends it. Connect it, or say in FROM_OUTSIDE (tools/mod_map.py) who does" for e in unsent if e not in FROM_OUTSIDE]
    wrong += [f"{e}: FOR_OTHERS names it, but " + ("nobody sends it" if e not in sent else f"{', '.join(sorted(heard[e]))} hears it by now") for e in FOR_OTHERS if e not in unheard]
    wrong += [f"{e}: FROM_OUTSIDE names it, but " + ("nobody hears it" if e not in heard else f"{', '.join(sorted(sent[e]))} sends it by now") for e in FROM_OUTSIDE if e not in unsent]

    must, links = {}, BUNDLE / "links.txt"                                    # links.txt: the file the library reads as well (tests/links_test.py)
    for i, other, why in re.findall(r"(?m)^([\w-]+) \| needs \| ([\w-]+) \| (.+?)\s*$", links.read_text(encoding="utf-8") if links.exists() else ""): must.setdefault(i, []).append((other, why))
    def who(mods, but): return ", ".join(name.get(m, m) for m in sorted(set(mods) - {but})) if len(set(mods) - {but}) <= MANY else f"{len(set(mods) - {but})} mods"
    def kind(m): return "experimental" if fields(m["folder"] / "manifest.ini").get("status") == "experimental" or state.get(m["id"], ("",))[0] == "experimental" else "testing"
    def link(m): return f"[{m['name']}](#{re.sub(r'[^a-z0-9 -]', '', m['name'].lower()).replace(' ', '-')})"
    def works(m):                                # partners: who hears what only few send, and the other way round; and whom its code asks for
        found = {}
        for table, other in ((sent, heard), (heard, sent)):
            for e, mods in table.items():
                if m["id"] in mods and len(mods) <= MANY and len(other.get(e, ())) <= MANY:
                    for o in other.get(e, ()): found.setdefault(o, set()).add(e)
        for o in re.findall(r'\b(?:running|runs)\("([\w-]+)"\)', code.get(m["id"], "")): found.setdefault(o, set())
        found.pop(m["id"], None)
        return sorted((o for o in found if o in name), key=lambda o: (-len(found[o]), name[o]))

    out = ["# Better Life: how the parts hang together", "", "[← Mods](MODS.md)", "",
           "<!-- Written by tools/mod_map.py out of the code. Do not edit: change the mods, better-life/state.txt or the tool, and run it again. -->", "",
           f"{len(mine)} parts and {len(alone)} single mods. No mod calls another: they send events, and whoever is on and interested hears them. So every part works alone, and with others it does more. "
           "This page is made from the code, so it says what is connected, not what was seen in the game. Everything is in testing; *experimental* means that the main scene is a stand-in or was never seen in the game.", ""]
    for area in dict.fromkeys(m["area"] for m in everyone):
        out += [f"## {area}", "", "| Part | State | What it is | Works most with |" if area != "Single mods" else "| Mod | State | What it is | Works most with |", "|---|---|---|---|"]
        for m in (m for m in everyone if m["area"] == area):
            out.append(f"| {link(m)}{' (on from the start)' if m['on'] else ''} | {kind(m)} | {m['about']} | {', '.join(name[o] for o in works(m)[:5]) or '-'} |")
        out.append("")
    out += ["## Each one", ""]
    for m in everyone:
        i, w = m["id"], works(m)
        out += [f"### {m['name']}", "", f"- **State:** {kind(m)}." + (f" Still missing: {state[i][1]}" if i in state else "")]
        for other, why in must.get(i, ()): out.append(f"- **Cannot work without:** *{name[other]}*. {why}")
        if need := needs(m, code.get(i, ""), sent): out.append(f"- **Needs:** {'; '.join(need)}")
        if w: out.append(f"- **Uses when they are there:** {', '.join(name[o] for o in w)}")
        for title, table, other, meant in (("Sends", sent, heard, FOR_OTHERS), ("Hears", heard, sent, FROM_OUTSIDE)):
            rows = []
            for e in sorted(e for e, mods in table.items() if i in mods):
                there = who(other.get(e, ()), i)
                rows.append(f"`{e}`" + (f" ({there})" if there else f" ({meant[e]})" if meant is FROM_OUTSIDE and e in meant else " (for others)" if e in meant else " (itself)"))
            if rows: out.append(f"- **{title}:** {', '.join(rows)}")
        out.append("")
    out += ["## Events that nobody here hears", "", "They are meant for your own mods or for a part that is not built in yet. Their fields: [lua-api.md](lua-api.md#events-between-the-mods).", "", "| Event | Sent by | What it is for |", "|---|---|---|"]
    out += [f"| `{e}` | {who(sent[e], '')} | {FOR_OTHERS.get(e, '**unknown**')} |" for e in unheard]
    out += ["", "## Events that nobody here sends", "", "| Event | Heard by | Who sends it |", "|---|---|---|"]
    out += [f"| `{e}` | {who(heard[e], '')} | {FROM_OUTSIDE.get(e, '**unknown**')} |" for e in unsent]
    return "\n".join(out) + "\n", wrong


def main() -> int:
    text, wrong = page()
    old = PAGE.read_text(encoding="utf-8") if PAGE.exists() else ""
    if "--check" in sys.argv:
        if old != text: wrong.append("docs/BETTER-LIFE.md is out of date: python -I tools/mod_map.py")
    elif old != text:
        PAGE.write_bytes(text.encode("utf-8"))
        print("docs/BETTER-LIFE.md written")
    for line in wrong: print(line)
    print(f"mod_map: {'FAIL' if wrong else 'PASS'} ({text.count(chr(10))} lines, {len(wrong)} wrong)")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
