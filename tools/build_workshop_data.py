"""Build ViceHook_Workshop.tsv (weapon and vehicle workshop lists) from ragetools/vi-data.

Sources (local copy, pinned commit 83e3ab27, build xboxsx-930 = 1.0.2.1, no licence stated; the generated file ships with credit, see NOTICE.md):
  weapons.json  per weapon: slots -> [{model, condition}], condition = the item hash(es) that switch the part on
  items.json    21k items with display names: weapon_mod, weapon_decoration, vehicle_mod (subcategoryHash = category)

Output rows (tab separated, '#' comments):
  W  weapon_hash  WEAPON_NAME  slot  item_hash  item name        weapon attachment the weapon's own data lists
  D  item_hash    item name                                       weapon decoration (camo/finish), weapon unknown
  V  category     item_hash    item name  swatch                  vehicle mod item (swatch '#RRGGBB' or '-')

Only items whose hash appears in the data are written; nothing is guessed. Category labels for vehicle mods are
derived from the item names (most common last word) plus a few fixed labels below; they are display text only.
"""
import argparse
import collections
import json
import pathlib
import re
import sys

HEX = re.compile(r"(!?)0x([0-9A-Fa-f]{1,8})")

# Readable labels for the large vehicle-mod categories whose names say little on their own (checked against the
# item names in items.json; the hash is the item's subcategoryHash).
FIXED_VEHICLE_LABELS = {
    0x12D416B7: "Liveries and stripes",
    0x98037E21: "Paint jobs",
    0x0D7DA873: "Paint colours A",
    0xE6E1CDA5: "Paint colours B",
    0x33F9B3A7: "Paint colours C",
    0x2C6074F5: "Brand decals",
    0x8C02B348: "Window decals",
    0xADF11BD5: "Performance builds",
    0x336F2D56: "Badges",
    0x5DFAF8F2: "Engine upgrades",
    0x651762BB: "Window tint",
    0x9F74F7AC: "Window tint (dark)",
    0x75DE45B1: "Nitrous",
    0x331035CE: "Tyre lettering",
    0xB467DF79: "Rim finishes",
    0x104083B3: "Trim finish A",
    0x260C2F62: "Trim finish B",
    0xD69EF375: "Trim finish C",
    0x01C64A38: "Trim finish D",
    0x13C82F9E: "Trim finish E",
    0x6319D10E: "Trim finish F",
    0x6F29BB9C: "Trim finish G",
    0x9EEAA25B: "Upholstery",
    0xC9FAD96F: "Light colours",
    0x5CD712E0: "Wheel sizing",
}


def clean(text):
    return re.sub(r"[\t\r\n]+", " ", str(text)).strip()


def plural(word):
    if not word:
        return "Other"
    if word.endswith(("s", "x")):
        return word
    return word + "s"


def vehicle_label(items):
    words = collections.Counter()
    for x in items:
        parts = re.sub(r"[^A-Za-z ]", " ", x.get("displayName", "")).split()
        if parts:
            words[parts[-1].capitalize()] += 1
    return plural(words.most_common(1)[0][0]) if words else "Other"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--vidata", required=True, help="folder with weapons.json and items.json")
    ap.add_argument("--out", required=True, help="output TSV path")
    a = ap.parse_args()
    root = pathlib.Path(a.vidata)
    items = json.loads((root / "items.json").read_text(encoding="utf-8"))["items"]
    weapons = json.loads((root / "weapons.json").read_text(encoding="utf-8"))["weapons"]
    by_id = {int(x["id"], 16): x for x in items if str(x.get("id", "")).startswith("0x")}

    rows = ["# ViceHook workshop lists, built by tools/build_workshop_data.py from ragetools/vi-data (1.0.2.1).",
            "# W weapon_hash WEAPON slot item_hash name | D item_hash name | V category item_hash name swatch"]
    weapon_rows = 0
    for w in sorted(weapons, key=lambda w: w["name"]):
        seen = set()
        for slot, parts in w.get("slots", {}).items():
            for part in parts:
                for neg, h in HEX.findall(part.get("condition") or ""):
                    if neg:
                        continue
                    item = by_id.get(int(h, 16))
                    if not item or item.get("category") != "weapon_mod" or (slot, item["id"]) in seen:
                        continue
                    seen.add((slot, item["id"]))
                    rows.append("\t".join(["W", "0x%08X" % int(w["hash"], 16), clean(w["name"]), clean(slot),
                                           "0x%08X" % int(item["id"], 16), clean(item.get("displayName", "?"))]))
                    weapon_rows += 1
    decorations = [x for x in items if x.get("category") == "weapon_decoration"]
    for x in sorted(decorations, key=lambda x: x.get("displayName", "")):
        rows.append("\t".join(["D", "0x%08X" % int(x["id"], 16), clean(x.get("displayName", "?"))]))

    vehicle = [x for x in items if x.get("category") == "vehicle_mod"]
    groups = collections.defaultdict(list)
    for x in vehicle:
        groups[int(x.get("subcategoryHash", "0x0"), 16)].append(x)
    labels, used = {}, collections.Counter()
    for sub, xs in sorted(groups.items(), key=lambda kv: -len(kv[1])):
        label = FIXED_VEHICLE_LABELS.get(sub) or vehicle_label(xs)
        used[label] += 1
        labels[sub] = label if used[label] == 1 else "%s %d" % (label, used[label])
    for sub, xs in sorted(groups.items(), key=lambda kv: labels[kv[0]].lower()):
        for x in sorted(xs, key=lambda x: x.get("displayName", "")):
            rows.append("\t".join(["V", labels[sub], "0x%08X" % int(x["id"], 16), clean(x.get("displayName", "?")),
                                   clean(x.get("swatch", "-"))]))

    pathlib.Path(a.out).write_text("\n".join(rows) + "\n", encoding="utf-8", newline="\n")
    print("workshop: %d weapon attachments for %d weapons, %d decorations, %d vehicle mods in %d categories -> %s"
          % (weapon_rows, len({r.split('\t')[1] for r in rows if r.startswith('W')}), len(decorations), len(vehicle),
             len(groups), a.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
