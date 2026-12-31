"""The dances: menu/dances.inc and every dances.lua are what data/dances.tsv says, every dance.lua is the same file and its mod uses it, the words of the
menu and of the mods know the same styles. A table where everything has failed in the game must still give code that builds.

    python -I tests/dances_test.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import dances  # noqa: E402
from shared import joaat  # noqa: E402

rows = dances.read()
for path, text in dances.files().items():
    assert path.exists() and path.read_text(encoding="utf-8") == text, f"{path.relative_to(ROOT)}: python -I tools/dances.py writes it anew"
copies = sorted((ROOT / "mods-builtin" / "scripts").rglob("dance.lua"))
assert copies, "no mod has a dance.lua"
first = copies[0].read_bytes().replace(b"\r\n", b"\n")
for c in copies:
    assert c.read_bytes().replace(b"\r\n", b"\n") == first, f"{c.parent.name}: dance.lua is not the same as in {copies[0].parent.name}"
    main = (c.parent / "main.lua").read_text(encoding="utf-8")
    assert '"dance.lua"' in main and '"dances.lua"' in main, f"{c.parent.name} has a dance.lua and does not use it"

menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
made = (ROOT / "menu" / "dances.inc").read_text(encoding="utf-8")
for name, key in re.findall(r'\{"([a-z_]+)", 0x([0-9A-F]{8})u', made): assert joaat(name) == int(key, 16), name
for name, key in re.findall(r'"(stand_dance_[a-z_]+)", 0x([0-9A-F]{8})u\}', menu): assert joaat(name) == int(key, 16), name
for caption in ("Dance style", "Dance strength"): assert f'lab(oneOf("{caption}"' in menu, caption
assert 'lab(buttonFor("Dance", [] { dancePlay(); })' in menu and "    tickDance();\n" in menu.replace("\r\n", "\n")
for word in ("whyNoDance()", "g_danceHealth", "GET_PLAYER_WANTED_LEVEL", "missionNow"): assert word in menu[menu.index("const char* whyNoDance()"):menu.index("// Tracker parts (category")], word

assert [s for s, _ in dances.STYLES][:4] == ["hiphop", "latin", "rock", "techno"], "the menu and Night out keep the number of a style: new ones only at the end"
none = [dict(r, offer="no") for r in rows]
assert dances.inc(none).count("nullptr") == 1 and "stand_" not in dances.inc(none) and "stand_" not in dances.lua(none)
moved = [dict(r, way="anim") for r in rows]
assert "stand_" not in dances.inc(moved) and dances.lua(moved).count('way = "anim"') == len(rows), "a movement played by itself is for the mods only"
print(f"dances PASS ({len(rows)} dances, {sum(r['offer'] == 'yes' for r in rows)} offered, {len(copies)} mods)")
