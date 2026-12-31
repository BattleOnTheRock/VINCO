#!/usr/bin/env python3
"""Weapon workshop (2026-12-22): menu/weapon_studio.inc is wired in, only calls the existing part code, and its texts
are translated.

The studio must not carry a second copy of the fitting: parts go through vhports::startFit (the game's way) or
wsFitWeaponPart / wsRemoveWeaponPart (any weapon, Lab). It must not name natives by number, and every text it shows has
a line in lang/de.txt and lang/es.txt.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
read = lambda p: (ROOT / p).read_text(encoding="utf-8")
studio, menu, catalog = read("menu/weapon_studio.inc"), read("menu/menu.cpp"), read("menu/game/goods_groups.h")
layout = read("menu/redesign_layout.inc")
code = re.sub(r"(?m)^\s*//.*$|  //.*$", "", studio)  # without the notes
tabs_code = read("menu/forward/K4.tabs.inc")

# Wiring: every hook of the studio in the menu, before the vehicle studio's where both could answer.
for need in ("else if (wpstudio::g_open && it->arg >= wpstudio::kBase) wpstudio::click(it->arg);\n                else vstudio::click(it->arg);",
             "wpstudio::input,", "case Back::Weapon: wpstudio::close(); break;",  # which layer comes first: menu/input_layers.h with its test
             "wpstudio::draw();", "wpstudio::tick()",
             '#include "weapon_studio.inc"', 'buttonFor("Open the weapon studio", [] { wpstudio::open(); })'):
    assert need in menu, f"not wired: {need}"
assert menu.index("if (wpstudio::g_open) {") < menu.index("if (vstudio::g_open) {"), "the weapon workshop draws first"
assert 'RD_ROW(WEAPONS_P, "Open the weapon studio", "Weapon studio", "OPEN")' in layout, "no row in INVENTORY > Workshop"

# Only the existing code changes a gun; no native by number, none of the banned ones, no memory reads.
assert "vhports::startFit(" in code and "wsFitWeaponPart(" in code and "wsRemoveWeaponPart(" in code
assert not re.search(r"0x[0-9A-Fa-f]{16}", code), "a native by number"
for banned in ("SET_AMMO_IN_CLIP", "VirtualQuery", "readGame(", "sehAdd", "getGameBase", "vh::invoke", "equipGuid"):
    assert banned not in code, f"{banned} in the studio"
assert code.count("vhports::startFit(") == 1, "one place that fits"
assert "g_labsEnabled) { g_status = \"Parts from any weapon are a Lab" in code, "any weapon is a Lab"
assert "return g_labsEnabled && g_camMode == CAM_OFF;" in code, "the weapon camera is a Lab and leaves Freecam alone"
# The inventory is walked on a new weapon and after a fitting only, never while drawing.
assert code.count("walkGun();") == 2 and "walkGun" not in code[code.index("void drawTop()"):], "the inventory is read too often"
# A part that ends on a weapon which is put away by then is still noted for that weapon: UNDO has to know of it when the weapon comes back.
assert "if (g_run.weapon != g_weapon) return noteLeftGun();" in code and "vhports::readGun(g_run.weapon, &gun, &why)" in code, "a part fitted to a weapon that was put away is in nobody's list"
assert "noteChangeOf(g_run.weapon, GAME, j.slot, j.kind, g_run.before, g_run.beforeName, is," in code
# NUM 2 is the menu's "down": the saved builds listen to the number row.
assert "keyDownRaw('1' + i)" in code and "VK_NUMPAD1" not in code

# One tab for each goods::Kind, in the same order, and the ini file is written in one piece.
kinds = re.findall(r'\{Kind::(\w+), "([^"]+)", \w+, \w+\}', catalog)
assert len(kinds) == 28 and kinds[11][0] == "frameCoating", kinds
table = tabs_code[tabs_code.index("constexpr Kind kKind[]"):]
names = re.findall(r'\{(T_\w+), "([^"]+)"\}', table[:table.index("};")])
assert [n for _, n in names] == [k for _, k in kinds], (names, kinds)
for at, (tab, name) in enumerate(names):
    assert (tab == "T_FINISH") == (at >= 11), f"{name} is under {tab}"
assert "g_buildsFile.write(menuFile(L\"VINCO_WeaponBuilds.ini\"), text)" in code
# A place of no known kind has the game's words for the place itself (goods::placeName); as a good nobody knows it. Words that come
# later draw the shelf anew. tests/weaponcatalogtest.cpp tries both with a made-up game.
pages = read("menu/forward/K4.pages.inc")
assert "vinco::goods::placeName(s.slot)" in code and "vinco::goods::placeName(place.slot)" in pages, "places without a kind lose the game's word"
assert not re.search(r"wordsFor\(\w+\.slot\)", code + pages), "a place is no good"
assert "g_lateNames.push_back(s.slot)" in code and "waiting(slot); })) newShelf();" in code and "g_wmLate.push_back(place.slot)" in pages, "words that come later are not shown"
# Parts from any weapon: such a place has its own tab in the studio and its own name on the page, not "More" for all of them (tests/weaponplacestest.cpp
# looks at both in the real menu).
assert "p.kind == vinco::goods::Kind::more ? tabOfRaw(p.place, p.slot)" in code, "the parts of any weapon forget the place they sit in"
assert "vhslots::titleOfPlace(goods::placeWords(place), goods::placeName(place))" in menu and menu.count("wsSlotTitle(p.slot, p.kind)") == 1, "the page calls every unknown place More"

# Languages: the words with a meaning of their own, and every sentence.
tabs = re.findall(r'"([^"]+)"', tabs_code[tabs_code.index("kTabName[kTabs] = {"):tabs_code.index("};", tabs_code.index("kTabName[kTabs] = {"))])
words = {n for _, n in names} | set(tabs) | {"Handling", "Accuracy", "Range", "Version"}
number = lambda s: re.sub(r"\d+(?:\.\d+)*", "#", s)
sentences = {s.replace("\\xC2\\xB7", "\u00b7") for s in re.findall(r'"((?:[^"\\]|\\.)*)"', code)
             if len(s) > 24 and " " in s and re.match(r"[A-Z]", s) and "%" not in s and not s.startswith(("VINCO: ", "The names may"))}
for lang in ("de", "es"):
    have = {line.split(" => ")[0].removeprefix("\\") for line in read(f"lang/{lang}.txt").splitlines() if " => " in line}
    missing = sorted(w for w in words if f"gun: {w}" not in have) + sorted(
        s for s in sentences if s not in have and number(s) not in have and s.rstrip(".") not in have)
    assert not missing, f"lang/{lang}.txt has no line for: {missing}"

# The weapon library says beside GIVE what giveLibraryWeapon does: the game's own give, then 30 frames of looking.
library = read("menu/menu.cpp")
give = library[library.index("void giveLibraryWeapon(int weaponIndex) {"):]
give = give[:give.index("\n}")]
assert "giveWeaponTo(p, weapon.item)" in give and "i < 30 && !playerHasWeapon(p, weapon.item)" in give and "looks for half a second whether you have it" in library
# Both buttons take their weapon from that list and hand on its item: no number of another kind, and none that somebody typed.
for head in ("void giveLibraryWeapon(int weaponIndex) {", "void equipWeaponIfOwned(int weaponIndex) {"):
    body = library[library.index(head):]
    body = body[:body.index("\n}")]
    assert "const LibraryWeapon weapon = weapons[static_cast<size_t>(weaponIndex)];" in body and "= libraryWeapons();" in body and "weapon.type" not in body, head
    assert body.count("weapon.item") >= 2, head
assert "inventory request" not in library, "the menu speaks of a way to give that is gone"

print(f"weapon_studio_test: PASS ({len(kinds)} slot kinds in {len({t for t, _ in names})} tabs, {len(sentences)} sentences in 2 languages)")
