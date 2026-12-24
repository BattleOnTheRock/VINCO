"""Checks the shipped VINCO_ModelNames.tsv and the name -> spawn key algorithm.

Reference values were recorded in game (build 1794606036, VINCO_Candidates.tsv, 2026-12-08):
vehicle akane = 0x81C17FD1616D25F4 (313 sightings), animal crb_duck_mottled_m_00 = 0x13ABF047DDA07FBD.
"""
import importlib.util
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("model_names", ROOT / "tools" / "model_names.py")
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)

assert tool.spawn_key("akane") == 0x81C17FD1616D25F4
assert tool.spawn_key("Crb_Duck_Mottled_M_00") == 0x13ABF047DDA07FBD
# names of every length around the blocks of 16 letters, keys read in the running game (data/reference/verified_in_game.tsv)
for line in (ROOT / "data" / "reference" / "verified_in_game.tsv").read_text(encoding="utf-8").splitlines():
    if not line.startswith("#"):
        name, proof = line.split("\t")[1:3]
        assert f"0x{tool.spawn_key(name):016X}" in proof, line

types = {"vehicle", "ped", "animal", "object"}
classes = {
    "vehicle": {"compact", "sedan", "coupe", "sports", "sportsclassic", "super", "muscle", "suv", "offroad", "pickup",
                "van", "truck", "bus", "motorcycle", "bicycle", "boat", "helicopter", "plane", "aircraft", "emergency",
                "service", "utility", "commercial", "industrial", "military", "trailer", "train", "other"},
    "ped": {"civilian", "police", "emergency", "gang", "worker", "security", "story", "other"},
    "animal": {"pet", "wild", "bird", "water", "farm", "other"},
    "object": {"prop", "furniture", "barrier", "sign", "container", "vehicle-part", "nature", "other"},
}
menu_src = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
table = menu_src.split("const PropCategory kPropCategories[] = {", 1)[1].split("};", 1)[0]
prop_categories = {t for t in re.findall(r'\{"[^"]+", "([a-z0-9]+)"\}', table)}
assert {"commercial", "roadside", "furniture", "leveldesign"} <= prop_categories, prop_categories
if not (ROOT / "VINCO_ModelNames.tsv").exists():
    # Public checkout without the local name list: the algorithm checks above ran.
    print("model_names_test: PASS (no VINCO_ModelNames.tsv: algorithm only)")
    raise SystemExit(0)
seen = set()
rows = 0
for n, line in enumerate((ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8").splitlines(), 1):
    if not line or line.startswith("#"):
        continue
    f = line.split("\t")
    assert len(f) in (4, 5), f"line {n}: {len(f)} columns"
    assert f[0] in types, f"line {n}: entity type {f[0]}"
    assert f[1] == "spawn_key64", f"line {n}: only 64-bit spawn keys, never widened 32-bit hashes"
    assert re.fullmatch(r"0x[0-9A-F]{16}", f[2]), f"line {n}: key {f[2]}"
    assert f[3].strip() and len(f[3].encode()) <= 120, f"line {n}: name"
    if len(f) == 5:
        # Props carry their group: "<category>[-<subgroup>]", category from the menu's kPropCategories table, at most
        # 24 characters of [a-z0-9-] (plainClassToken).
        prop_group = (f[0] == "object" and re.fullmatch(r"[a-z0-9-]{1,24}", f[4])
                      and f[4].split("-")[0] in prop_categories)
        assert f[4] in classes[f[0]] or prop_group, f"line {n}: class {f[4]} not offered for {f[0]}"
    key = (f[0], f[2])
    assert key not in seen, f"line {n}: duplicate key"
    seen.add(key)
    rows += 1

assert ("vehicle", "0x81C17FD1616D25F4") in seen, "akane (seen in game) must be named"
assert ("ped", "0xAC322D97811B1901") in seen, "cs_mia_caminos (seen in game, 281 sightings) must be named"
assert ("animal", "0xC938B3B02E22482C") in seen, "most-seen animal (873 sightings) must be named"
count = {t: sum(k[0] == t for k in seen) for t in types}
assert count == {"vehicle": 327, "ped": 2223, "animal": 304, "object": 18820}, count
# Every vehicle and every animal has a name to show and a group; spot checks by model name.
veh = [l.split("\t") for l in (ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8").splitlines() if l.startswith("vehicle\t")]
assert all(len(f) == 5 and "(" in f[3] for f in veh), "a vehicle without a shown name or a group"
cls_of = {re.search(r"\(([^()]+)\)\s*$", f[3]).group(1) if "(" in f[3] else f[3]: (f[4] if len(f) == 5 else "") for f in veh}
assert cls_of.get("supervolito") == "helicopter" and cls_of.get("emerus") == "super", (cls_of.get("supervolito"), cls_of.get("emerus"))
assert cls_of.get("seashark") == "boat", cls_of.get("seashark")
beasts = [l.split("\t") for l in (ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8").splitlines() if l.startswith("animal\t")]
assert all(len(f) == 5 and "(" in f[3] for f in beasts), "an animal without a shown name or a group"
keys = [k for _, k in seen]
assert len(set(keys)) == len(keys), "one model under two kinds"
# the key of every row is the checksum of the name in it: so no name can label another model
for line in (ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8").splitlines():
    if line and not line.startswith("#"):
        f = line.split("\t")
        inner = re.search(r"\(([^()]+)\)$", f[3])
        assert int(f[2], 16) == tool.spawn_key(inner.group(1) if inner else f[3]), line
# what our own logger has seen in the game has its name, but for the 91 models nobody has a name for
base = [l.split("\t") for l in (ROOT / "VINCO_BaseCatalog.tsv").read_text(encoding="utf-8").splitlines() if not l.startswith("#")]
assert sum((f[0], f[2]) not in seen for f in base) <= 91, "models of the base library lost their names"

# names seen in game 2026-12-11 (aimed props, nearby vehicles, nearby peds): their keys must be named.
for typ, key in (("object", "0x12A9C71EF5A236F6"), ("object", "0x08E1F158169DC630"), ("vehicle", "0x64784D26585B4C19"),
                 ("vehicle", "0x36D5B35F2DB4DECF"), ("ped", "0x7DD2769E0DD4BB28")):
    assert (typ, key) in seen, f"{typ} {key} (seen in game) must be named"
assert tool.spawn_key("prop_am_atm_bankofliberty_01a") == 0x12A9C71EF5A236F6
print(f"model_names_test: PASS ({rows} rows)")
