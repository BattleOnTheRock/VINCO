"""What the menu says about saves, in three places that must agree: the list of the save protection (menu/save_guard.h), the rows of the
menu, and the specifications (specs/features.toml).   python -I tests/save_rows_test.py <root>"""
import pathlib
import re
import sys
import tomllib

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
guard = (ROOT / "menu/save_guard.h").read_text(encoding="utf-8")
table = guard[guard.index("kStays[] = {"):]
table = table[:table.index("\n};")]
rows = re.findall(r'^    \{"([^"]+)", "([^"]+)", (?:"([^"]+)"|kOldSave), Sure::(\w+)\}', table, re.M)
assert len(rows) >= 20 and len(rows) == table.count("Sure::"), "the table can be read"
menu = "\n".join(p.read_text(encoding="utf-8") for p in (ROOT / "menu").rglob("*") if p.suffix in (".cpp", ".inc") and p.name != "redesign_layout.inc")
layout = (ROOT / "menu/redesign_layout.inc").read_text(encoding="utf-8")
for row, *_ in rows:
    assert f'"{row.rstrip("*")}' in menu, f"no row of the menu is called \"{row}\""
    assert f'"{row.rstrip("*")}' in layout, f"\"{row}\" stands nowhere in the menu's layout"
specs = tomllib.loads((ROOT / "specs/features.toml").read_text(encoding="utf-8"))
saved = {f"{a}.{n}": s for a, group in specs.items() if a != "defaults" for n, s in group.items() if s.get("save")}
for name, s in saved.items():
    assert s["save_undo"].strip() and s["save_writes"].strip(), f"{name}: what it writes and the way back"
wanted = {  # row of the list -> its specification
    "Add cash to wallet (game inventory)": "money.wallet", "Deposit to bank": "money.deposit", "Food and drinks: top up": "money.wallet-items", "Unlock the uniform pieces in your wardrobe": "me.uniform-pieces", "Set max (level 4)": "me.training-max",
    "Set low (level 1)": "me.training-low", "Set this level": "me.training-set", "Freeze training (never drops)": "me.training-freeze", "Give every weapon*": "weapons.give-every",
    "Give selected weapon set": "weapons.give-set", "Clear my crime record": "wanted.crime-record", "Garage: copy the car into a free spot": "garage.copy", "Garage: remove the copy": "garage.remove-copy",
    "All garages: 10 spots": "garage.ten-spots", "Clean this vehicle": "vehicle.clean", "Register as personal vehicle": "garage.register",
    "Prepare for the workshop (no tracker, registered)": "garage.workshop-ready", "Police car to keep (the one you sit in)": "garage.police-keep", "Make this police car mine (siren and look)": "garage.police-own",
    "Set relationship once": "story.relationship", "Set Jason criminal status once": "story.status-jason", "Set Lucia criminal status once": "story.status-lucia",
    "Hold both criminal statuses at the targets": "story.status-hold", "Reveal the whole map": "world.reveal-map"}
names = {r[0] for r in rows}
assert set(wanted) <= names, sorted(set(wanted) - names)
assert set(wanted.values()) == set(saved), sorted(set(wanted.values()) ^ set(saved))
missing = names - set(wanted)
assert not missing, f"no specification for {sorted(missing)}"
natives = (ROOT / "menu/luanatives.h").read_text(encoding="utf-8").lower()
used = (ROOT / "menu/used_natives.inc").read_text(encoding="utf-8").lower()
for number in re.findall(r"^    \{(0x[0-9A-F]{16})ull, \"", guard, re.M):
    assert number.lower() in natives or number.lower() in used, f"{number}: no native the menu knows"
print(f"save_rows_test: PASS ({len(rows)} rows, {len(saved)} specifications)")
