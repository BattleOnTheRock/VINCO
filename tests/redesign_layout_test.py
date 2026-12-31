#!/usr/bin/env python3
"""Menu redesign (2026-12-19): the rows of the new tabs (menu/redesign_layout.inc) point at rows that exist.

Every RD_ROW / RD_PART / RD_LIVE / RD_DROP names a storage page and the label of a row on it; the label must be a
string literal of the menu sources (rows are built from literals; "  [Lab]" is added at run time). The start-up check
in the menu (rdCheckLayout) repeats this against the built pages and lists storage rows that no tab shows.
"""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
menu_dir = ROOT / "menu"
sources = "".join(p.read_text(encoding="utf-8") for p in sorted(menu_dir.glob("*.cpp")) + sorted(menu_dir.glob("*.inc")) + sorted(menu_dir.glob("forward/*.inc"))
                  if p.name != "redesign_layout.inc")
layout = (menu_dir / "redesign_layout.inc").read_text(encoding="utf-8")
view = (menu_dir / "redesign_view.inc").read_text(encoding="utf-8")
menu = (menu_dir / "menu.cpp").read_text(encoding="utf-8")

sources = re.sub(r'R"(\w*)\(.*?\)\1"', "", sources, flags=re.S)  # Lua inside the C++ has quotes of its own
sources = re.sub(r"'\\?\"'", "' '", sources)  # and the character '"' opens no text
literals = set()
for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', sources):
    literals.add(m.group(1).encode("utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8", "replace")
                 if "\\x" in m.group(1) else m.group(1).replace('\\"', '"').replace("\\\\", "\\"))

def unq(s: str) -> str:
    if "\\x" in s:  # as the literals above: a label with a letter outside ASCII
        return s[1:-1].encode("utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8", "replace")
    return s[1:-1].replace('\\"', '"').replace("\\\\", "\\")

STR = r'"(?:[^"\\]|\\.)*"'
refs = []
for m in re.finditer(rf"RD_ROW\(([A-Z_]+_P), ({STR}), ({STR}), ({STR})\)", layout):
    refs.append((m.group(1), unq(m.group(2)), "row"))
for m in re.finditer(rf"RD_PART\(([0-3]), ([A-Z_]+_P), ({STR}), ({STR})\)", layout):
    if m.group(1) != "3":
        refs.append((m.group(2), unq(m.group(3)), "part"))
for m in re.finditer(rf"RD_LIVE\(([A-Z_]+_P), ({STR}), ({STR})\)", layout):
    refs.append((m.group(1), unq(m.group(2)), "live"))
assert len(refs) > 300, f"layout too small: {len(refs)} references"

# Labels built at run time from parts (the Lua mods page) or with a live value are allowed by prefix.
missing = [r for r in refs if r[1] not in literals and not any(l.startswith(r[1]) for l in literals if len(r[1]) > 6)]
assert not missing, f"rows point at labels that are not in the menu sources: {missing[:12]}"

tabs = re.findall(r"RD_TAB\(([A-Z_]+_P), ", layout)
assert len(tabs) == len(set(tabs)) == 31, f"31 generated tabs, each once: {tabs}"
groups = re.search(r"vhhub::Groups g_groups\{(.*?)\};", menu, re.S).group(1)
for tab in tabs + ["MODS_BUILTIN_P"]:
    assert re.search(rf"\b{tab}\b", groups), f"{tab} is not in a sidebar group"
assert layout.count("RD_MIX(") == layout.count("RD_END"), "every merged row is closed"
mixes = re.findall(r"RD_MIX\((.*?)\)\n((?:      RD_(?:PART|DROP)\(.*\)\n)+)    RD_END", layout)
assert len(mixes) >= 55, f"merged rows: {len(mixes)}"
for label, body in mixes:
    assert body.count("RD_PART(") >= 1, label
# Every storage page keeps its rows; the tabs only point at them (settings keyed by page title + row label).
for page in ("PLAYER_P", "WANTED_P", "DRIVING_P", "VEHICLE_P", "TELEPORT_P", "SETTINGS_P"):
    assert f"case {page}:" in view[view.index("int rdStorageTab(int page)"):view.index("bool rdIsStorage(")]
assert "if (item.stands.page >= 0 || !item.stands.parts.empty()) return rdActivate(" in menu, "tab rows run the row they point at"
assert "bool savableItem(const MenuRow& item)" in menu and "return item.onOff.at || item.oneOf.at;" in menu, "tab rows are never saved"
assert 'menuFile(L"VINCO_Pins.ini")' in view and "{VK_ADD, actPin}" in (menu_dir / "keys_core.h").read_text(encoding="utf-8")
assert 'VH_PERF_CALL("menu context read", rdReadSubject(group, page));' in view and "now - g_rdSubject.at >= 500" in view
# Texts name the new places (2026-12-19 review): no old group paths in rows, notes, guides or the built-in mods.
OLD_PATHS = ("TOOLS > Lua Mods", "turn on System > Labs", "System > Labs > Experimental", "Settings > experimental spawning",
             "Settings > Enable experimental", "Wanted & Police > Uniforms", "(System > Explorer")
texts = [(p.name, p.read_text(encoding="utf-8")) for p in sorted(menu_dir.glob("*.cpp")) + sorted(menu_dir.rglob("*.inc"))]
texts += [(p.parent.name + "/" + p.name, p.read_text(encoding="utf-8"))
          for p in sorted((ROOT / "mods-builtin" / "scripts").rglob("*")) if p.suffix in (".lua", ".txt")]
for name, text in texts:
    for old_path in OLD_PATHS:
        assert old_path not in text, f"{name} still names the old place '{old_path}'"
assert "rebuildBuiltinModsPage();  // a note until the Lua host has loaded the mods" in view, "MODS > Built-in is never blank"
assert '"The mods start once you are in the game"' in (menu_dir / "platform_pages.inc").read_text(encoding="utf-8")
# The list of rows for the setup's keys page is made from this layout: a changed row has to change it, too.
made = subprocess.run([sys.executable, "-X", "utf8", str(ROOT / "tools" / "make_row_list.py"), "--check"], capture_output=True, text=True, encoding="utf-8")
assert made.returncode == 0, "menu/row_list.h is old, run python tools/make_row_list.py: " + made.stdout + made.stderr
print(f"redesign_layout_test: PASS ({len(tabs)} tabs, {len(refs)} references, {len(mixes)} merged rows)")
