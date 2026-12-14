#!/usr/bin/env python3
"""Build ViceHook_ModelNames.tsv from reference name lists.

Sources (all optional, first source wins when two give the same key):
  data/reference/nothgm/vehicles.tsv     NotHGM gta6-hash-database (MIT): 324 vehicles, display name, make
  data/reference/sixstarmods/peds.html   SixStarMods wiki: 1,292 peds with family
  data/reference/sixstarmods/animals.html SixStarMods wiki: 272 animals with species and family
  data/reference/nothgm/game_data.tsv    NotHGM: ped rows, `name` plus `other_names`
  --docs <folder>                        the user's reference .docx tables (01 vehicles, 03 samples)
  data/reference/verified_in_game.tsv    names whose 64-bit key matched a key recorded in game
  --vidata <folder>                      ragetools/vi-data (build xboxsx-930 = 1.0.2.1): vehicles.json (display
                                         names), peds.json (character kits), objects.json (prop_am_* / mint_* props
                                         with "Category · Subgroup" class). Game data: no 32-bit check needed.

Every row is checked first: joaat(model_name) must equal the 32-bit hash the source prints,
otherwise the row is skipped (typo guard). The 32-bit hash is NOT widened; the 64-bit spawn key is
computed from the model NAME with MurmurHash3 x64_128 seed 0, low 64 bits, over the lower-case name
(tools/build_model_name_map.py). That this is the key GET_ENTITY_MODEL returns on build 1794606036
was checked on 2026-12-08 against keys recorded in game (all 186 vehicles and all 65 animals matched).

Usage: python tools/names_from_reference_docs.py [--docs <folder>] --out ViceHook_ModelNames.tsv
"""
from __future__ import annotations

import argparse
import html
import importlib.util
import pathlib
import re
import sys
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
REF = HERE.parent / "data" / "reference"
_spec = importlib.util.spec_from_file_location("build_model_name_map", HERE / "build_model_name_map.py")
_bmn = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_bmn)
mm3_lo64 = _bmn.murmur3_x64_128_low64

NAME = re.compile(r"^[a-z0-9_]+$")
HEX32 = re.compile(r"^(0x)?[0-9A-Fa-f]{8}$")

ANIMAL_PREFIX = re.compile(r"^cr[abfmr]_")
PET_SPECIES = {"Dog", "Cat"}
FARM_SPECIES = {"Horse", "Cow", "Cattle", "Pig", "Chicken", "Goat", "Turkey", "Rooster"}
WATER_FAMILIES = {"Fish", "Crustacean"}
WATER_SPECIES = {"Whale", "Dolphin", "Manatee", "Turtle", "Seal"}
PED_FAMILY_CLASS = {"Ambient": "civilian", "Job": "worker", "Gang": "gang", "Story character": "story"}
POLICE = re.compile(r"cop|police|sheriff|swat|trooper|_fib|_dea|marshal")


def joaat(text: str) -> int:
    h = 0
    for c in text.lower().encode("utf-8"):
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def animal_class(species: str, family: str) -> str:
    if species in PET_SPECIES: return "pet"
    if species in FARM_SPECIES: return "farm"
    if family == "Bird": return "bird"
    if family in WATER_FAMILIES or species in WATER_SPECIES: return "water"
    return "wild"


def ped_class(name: str, family: str) -> str:
    if POLICE.search(name): return "police"
    return PED_FAMILY_CLASS.get(family, "")


# --- sources -------------------------------------------------------------------------------------
# Each yields (entity_type, model_name, hash32, label, class).

def from_nothgm_vehicles(path: pathlib.Path):
    for line in path.read_text(encoding="utf-8").splitlines()[1:]:
        f = line.split("\t")
        if len(f) < 2: continue
        display = f[2].strip() if len(f) > 2 else ""
        yield "vehicle", f[1], int(f[0], 16), f"{display} ({f[1]})" if display else f[1], ""


def sixstar_rows(path: pathlib.Path):
    text = path.read_text(encoding="utf-8")
    for chunk in text.split('<div class="row" role="row">')[1:]:
        chunk = chunk.split("</div>")[0]
        cells = {}
        for cls, value in re.findall(r'class="([^"]*)"[^>]*>(.*?)</(?:button|span)>', chunk, re.S):
            cells[cls] = html.unescape(re.sub(r"<[^>]+>", "", value)).strip()
        if "val name" in cells and "val hex" in cells:
            yield cells


def from_sixstar_peds(path: pathlib.Path):
    for c in sixstar_rows(path):
        name, family = c["val name"], c.get("info family", "")
        yield "ped", name, int(c["val hex"], 16), name, ped_class(name, family)


def from_sixstar_animals(path: pathlib.Path):
    for c in sixstar_rows(path):
        name, species, family = c["val name"], c.get("info species", ""), c.get("info family", "")
        yield "animal", name, int(c["val hex"], 16), f"{species} ({name})" if species else name, animal_class(species, family)


def from_nothgm_game_data(path: pathlib.Path):
    for line in path.read_text(encoding="utf-8").splitlines()[1:]:
        f = line.split("\t")
        if len(f) < 3 or f[1] != "ped": continue
        h32 = int(f[0], 16)
        names = [f[2]] if f[2] else [n for n in re.split(r"[,;| ]+", f[3] if len(f) > 3 else "") if n]
        for name in names:
            if joaat(name) == h32:  # other_names are proposals: take only one that hashes to the row
                if ANIMAL_PREFIX.match(name.lower()):
                    yield "animal", name, h32, name, animal_class("", "")
                else:
                    yield "ped", name, h32, name, ped_class(name, "")
                break


def docx_cells(path: pathlib.Path) -> list[str]:
    with zipfile.ZipFile(path) as z:
        xml = z.read("word/document.xml").decode("utf-8")
    xml = re.sub(r"</w:p>|</w:tc>", "\n", xml)
    cells = (html.unescape(re.sub(r"<[^>]+>", "", line)).strip() for line in xml.splitlines())
    return [c for c in cells if c]


def docx_rows(cells: list[str], width_after_hash: int):
    for i, cell in enumerate(cells):
        if not HEX32.match(cell) or not cell.startswith("0x"):
            continue
        for j in range(i - 1, max(i - 4, -1), -1):
            if NAME.match(cells[j]):
                yield j, cells[j], int(cell, 16), cells[j + 1:i], cells[i + 1:i + 1 + width_after_hash]
                break


def from_docs(folder: pathlib.Path):
    docs = {p.name[:2]: p for p in folder.glob("*.docx")}
    if "01" in docs:  # vehicles: name, hex, dec, display name, make
        for _, name, h32, _, after in docx_rows(docx_cells(docs["01"]), 3):
            display = after[1] if len(after) > 1 and after[1] not in ("", "—") else ""
            yield "vehicle", name, h32, f"{display} ({name})" if display else name, ""
    if "03" in docs:  # sections: peds, animals, props
        cells = docx_cells(docs["03"])
        marks = [(i, "ped") for i, c in enumerate(cells) if c.startswith("NPCs / Peds")]
        marks += [(i, "animal") for i, c in enumerate(cells) if c.startswith("Tiere")]
        marks += [(i, "object") for i, c in enumerate(cells) if c.startswith("Props / World")]
        for idx, name, h32, between, _ in docx_rows(cells, 1):
            section = ""
            for pos, sec in sorted(marks):
                if pos <= idx: section = sec
            if section == "ped":
                yield "ped", name, h32, name, ped_class(name, between[0] if between else "")
            elif section == "animal":
                species = between[0] if between else ""
                family = between[1] if len(between) > 1 else ""
                yield "animal", name, h32, f"{species} ({name})" if species else name, animal_class(species, family)
            elif section == "object":
                yield "object", name, h32, name, ""


# --- gta6.house crawler archive (vehicles): class column only ---------------------------------------
# The archive has no model names or hashes, only display names ("Declasse Vamos", "'95 Grotti Cheetah").
# A crawler entry is used only when its name matches exactly ONE game model's display name (with or
# without make, year-aware); special liveries ("Pegassi Lustrous Toros") are not matched to a model.
YEAR = re.compile(r"^'(\d\d)\s+|\s+'(\d\d)$")
HOUSE_CLASS = [  # first matching pattern wins; tokens must be in CatalogLogger::ClassOptions("vehicle")
    (r"tank|military", "military"), (r"emergency|police|ambulance|fire", "emergency"),
    (r"helicopter", "helicopter"), (r"plane|seaplane|blimp", "plane"), (r"aircraft", "aircraft"),
    (r"boat|jet ski|speedboat", "boat"),
    (r"^cycles?$|bicycle|bmx", "bicycle"), (r"motorcycle|bike", "motorcycle"),
    (r"super", "super"), (r"sport", "sports"), (r"muscle|lowrider", "muscle"),
    (r"pickup", "pickup"), (r"off-road|offroad|4x4|buggy|monster", "offroad"), (r"suv", "suv"),
    (r"coupe", "coupe"), (r"sedan", "sedan"), (r"compact", "compact"), (r"^vans?$", "van"),
    (r"bus", "bus"), (r"industrial|commercial|truck", "truck"), (r"utility|service", "service"),
]


def house_class(text: str) -> str:
    t = text.lower()
    for pattern, token in HOUSE_CLASS:
        if re.search(pattern, t):
            return token
    return ""


def _norm(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "", text.lower().replace("&", "and"))


def _year(text: str) -> str:
    m = YEAR.search(text)
    return (m.group(1) or m.group(2)) if m else ""


def match_gta6house(archive: pathlib.Path, vehicles_tsv: pathlib.Path) -> dict[str, str]:
    """model name -> crawler class text, for unambiguous matches only."""
    return {model: item.get("facts", {}).get("Class", "")
            for model, (_, item) in gta6house_unique(archive, vehicles_tsv).items()
            if item.get("facts", {}).get("Class", "")}


def gta6house_unique(archive: pathlib.Path, vehicles_tsv: pathlib.Path) -> dict[str, tuple[pathlib.Path, dict]]:
    """model name -> (crawler folder, Daten.json) where exactly one crawler entry names exactly one game model.
    Entries matching several models, and models named by several entries, are left out."""
    import json
    games = []
    for line in vehicles_tsv.read_text(encoding="utf-8").splitlines()[1:]:
        f = line.split("\t") + ["", ""]
        display = f[2].strip()
        games.append((f[1], display, YEAR.sub("", display).strip(), f[3].strip()))
    index: dict[str, list[tuple[str, str]]] = {}
    for model, display, base, make in games:
        keys = {_norm(model)}
        if base:
            keys |= {_norm(base), _norm(make + base)}
        for k in keys:
            index.setdefault(k, []).append((model, _year(display)))
    found: dict[str, list[tuple[pathlib.Path, dict]]] = {}
    # "Fahrzeuge/<name>/Daten.json" is the layout the gta6.house crawler writes (German folder and file names).
    for data in sorted((archive / "Fahrzeuge").glob("*/Daten.json")):
        item = json.loads(data.read_text(encoding="utf-8"))
        name, maker = item.get("name", ""), item.get("facts", {}).get("Maker", "")
        bare = YEAR.sub("", name).strip()
        tries = [_norm(bare)] + ([_norm(bare[len(maker):])] if maker and bare.lower().startswith(maker.lower()) else [])
        for t in tries:
            cands = {m: y for m, y in index.get(t, [])}
            if len(cands) > 1:  # year-aware: '55 Stanier vs '98 Stanier
                cands = {m: y for m, y in cands.items() if y == _year(name)}
            if len(cands) == 1:
                found.setdefault(next(iter(cands)), []).append((data.parent, item))
                break
            if cands:
                break
    return {model: hits[0] for model, hits in found.items() if len(hits) == 1}


# --- six.mics.dev explorer index (vehicles.json): the game's own class slots, keyed by model name ---------
# Used for a vehicle only when the entry's 32-bit hash equals joaat(model name) and every entry of that name
# agrees on the class. It overrides the gta6.house class (that one is matched by display name).
EXPLORER_CLASS = {"Super": "super", "Sports": "sports", "Sports classics": "sportsclassic", "Muscle": "muscle",
                  "Coupes": "coupe", "Sedans": "sedan", "Compacts": "compact", "SUVs": "suv", "Off-road": "offroad",
                  "Pickups": "pickup", "Vans": "van", "Motorcycles": "motorcycle", "Bicycles": "bicycle",
                  "Emergency": "emergency", "Military": "military", "Service": "service", "Commercial": "commercial",
                  "Industrial": "industrial", "Utility": "utility", "Trailers": "trailer", "Trains": "train",
                  "Boats": "boat", "Helicopters": "helicopter", "Planes": "plane", "Other": "other"}


def explorer_classes(path: pathlib.Path) -> dict[str, str]:
    """model name -> class token, only hash-verified and unambiguous entries."""
    import json
    seen: dict[str, set[str]] = {}
    for m in json.loads(path.read_text(encoding="utf-8")).get("models", []):
        name = str(m.get("name", "")).lower()
        token = EXPLORER_CLASS.get(str(m.get("sub", "")), "")
        try:
            ok = int(str(m.get("hashHex", "")), 16) == joaat(name)
        except ValueError:
            ok = False
        if NAME.match(name) and token and ok:
            seen.setdefault(name, set()).add(token)
    return {name: next(iter(t)) for name, t in seen.items() if len(t) == 1}


# --- ragetools/vi-data (exact-build game data dumps; credited in NOTICE.md) ---------------------------------
# These files carry the game's own model names (no 32-bit hash to check against): the name IS the source, so the
# 64-bit key is computed from it directly. Props: only families meant to be placed on their own. prop_am_* is the
# ambient prop family (the in-game confirmed spawn prop_am_gurney_01a is one), mint_* the modular interior items;
# map pieces, prefabs, LOD batches, glass and collision models are left out.
VIDATA_PROP_PREFIXES = ("prop_am_", "mint_")
VIDATA_SKIP_GROUPS = {"batchslod", "code", "secmotion_hair", "destruction", "structures", "vfx", "cvar"}


def prop_class(group: str) -> str:
    """vi-data group "roadside/am_bins" -> class token "roadside-bins": the category (one word, no hyphen) and,
    after the first hyphen, the subgroup. The menu accepts [a-z0-9-], at most 24 characters (plainClassToken);
    a subgroup that does not fit is dropped, never cut."""
    parts = [p for p in group.lower().split("/") if p]
    if not parts:
        return ""
    top = re.sub(r"[^a-z0-9]", "", parts[0])
    sub = re.sub(r"^(am_)?(ld_)?", "", parts[-1]) if len(parts) > 1 else ""
    sub = re.sub(r"[^a-z0-9]+", "-", sub).strip("-")
    if sub.startswith(top):
        sub = sub[len(top):].strip("-")
    token = f"{top}-{sub}" if sub else top
    return token if len(token) <= 24 else top[:24]


def from_vidata(folder: pathlib.Path):
    import json
    veh = folder / "vehicles.json"
    if veh.exists():
        for v in json.loads(veh.read_text(encoding="utf-8")).get("vehicles", []):
            name = str(v.get("name", "")).lower()
            disp = str(v.get("displayName") or "").strip()
            yield "vehicle", name, joaat(name), f"{disp} ({name})" if disp else name, ""
    peds = folder / "peds.json"
    if peds.exists():
        for k in json.loads(peds.read_text(encoding="utf-8")).get("kits", []):
            name = str(k.get("name", "")).lower()
            if ANIMAL_PREFIX.match(name):
                yield "animal", name, joaat(name), name, animal_class("", "")
            else:
                yield "ped", name, joaat(name), name, ped_class(name, "")
    objs = folder / "objects.json"
    if objs.exists():
        for o in json.loads(objs.read_text(encoding="utf-8")).get("objects", []):
            name = str(o.get("name", "")).lower()
            group = str(o.get("group", "")).lower()
            if (name.startswith(VIDATA_PROP_PREFIXES) and group.split("/")[0] not in VIDATA_SKIP_GROUPS
                    and not re.search(r"_(s?lod|hd|proxy)(_|$)", name)):
                yield "object", name, joaat(name), name, prop_class(str(o.get("group", "")))


def from_verified(path: pathlib.Path):
    """data/reference/verified_in_game.tsv: names whose 64-bit key was matched against a key recorded in game."""
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        f = line.split("\t")
        if len(f) >= 2:
            yield f[0], f[1].lower(), joaat(f[1]), f[1].lower(), ped_class(f[1].lower(), "") if f[0] == "ped" else ""


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--docs", type=pathlib.Path, help="folder with the reference .docx tables")
    ap.add_argument("--ref", type=pathlib.Path, default=REF, help="folder with the downloaded reference data")
    ap.add_argument("--gta6house", type=pathlib.Path, help="gta6.house crawler archive folder: vehicle classes")
    ap.add_argument("--explorer", type=pathlib.Path,
                    help="six.mics.dev explorer index vehicles.json (GTA6_Explorer_Index/data): vehicle classes")
    ap.add_argument("--vidata", type=pathlib.Path,
                    help="ragetools/vi-data folder (vehicles.json, peds.json, objects.json): game model names, "
                         "prop categories; added after the sources above (they win on the same key)")
    ap.add_argument("--out", type=pathlib.Path, default=pathlib.Path("ViceHook_ModelNames.tsv"))
    args = ap.parse_args()

    sources = [
        ("NotHGM vehicles.tsv", args.ref / "nothgm" / "vehicles.tsv", from_nothgm_vehicles),
        ("SixStarMods animals", args.ref / "sixstarmods" / "animals.html", from_sixstar_animals),
        ("SixStarMods peds", args.ref / "sixstarmods" / "peds.html", from_sixstar_peds),
        ("NotHGM game_data.tsv", args.ref / "nothgm" / "game_data.tsv", from_nothgm_game_data),
    ]
    if args.docs:
        sources.append(("reference docs", args.docs, from_docs))
    sources.append(("verified in game", args.ref / "verified_in_game.tsv", from_verified))
    if args.vidata:
        sources.append(("vi-data", args.vidata, from_vidata))

    entries: dict[tuple[str, int], tuple[str, str]] = {}
    skipped: list[str] = []
    used: list[str] = []
    for label, path, reader in sources:
        if not path.exists():
            continue
        added = 0
        for entity, name, h32, text, cls in reader(path):
            if NAME.match(name.lower()) and name != name.lower():  # e.g. CS_Pooch: the game hashes lower-case
                text = text.replace(name, name.lower())
                name = name.lower()
            if not NAME.match(name):
                skipped.append(f"{label}: {name!r} is not a model name")
                continue
            if joaat(name) != h32:
                skipped.append(f"{label}: {entity} {name}: source hash 0x{h32:08X} != joaat 0x{joaat(name):08X}")
                continue
            key = (entity, mm3_lo64(name.lower().encode("utf-8")))
            if key not in entries:
                entries[key] = (text, cls)
                added += 1
        used.append(f"{label} +{added}")

    vehicles_tsv = args.ref / "nothgm" / "vehicles.tsv"
    if args.gta6house and vehicles_tsv.exists():
        classed = 0
        for model, text in match_gta6house(args.gta6house, vehicles_tsv).items():
            token = house_class(text)
            key = ("vehicle", mm3_lo64(model.lower().encode("utf-8")))
            if token and key in entries and not entries[key][1]:
                entries[key] = (entries[key][0], token)
                classed += 1
        used.append(f"gta6.house classes {classed}")

    if args.explorer and args.explorer.exists():
        classed = 0
        for model, token in explorer_classes(args.explorer).items():
            key = ("vehicle", mm3_lo64(model.encode("utf-8")))
            if key in entries:
                entries[key] = (entries[key][0], token)
                classed += 1
        used.append(f"explorer classes {classed}")

    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open("w", encoding="utf-8", newline="") as f:
        f.write("# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\tclass\n")
        f.write("# Generated by tools/names_from_reference_docs.py. Spawn key = MurmurHash3 x64_128 low64 of the\n")
        f.write("# lower-case model name (verified against in-game keys, build 1794606036).\n")
        f.write("# Sources: " + ", ".join(used) + "\n")
        for (entity, key), (text, cls) in sorted(entries.items()):
            f.write(f"{entity}\tspawn_key64\t0x{key:016X}\t{text}" + (f"\t{cls}" if cls else "") + "\n")
    counts: dict[str, int] = {}
    for entity, _ in entries:
        counts[entity] = counts.get(entity, 0) + 1
    print(f"Wrote {len(entries)} names to {args.out}: {counts}  ({'; '.join(used)})")
    for s in skipped:
        print("skipped:", s, file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
