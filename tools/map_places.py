"""Brings places.txt and finds.txt of the Better Life part "Map markers" up to date: the real places of the game, and what there is to find and to do.

    python tools/map_places.py <folder with the sources> [the part's folder]

The folder needs (all three are CC BY 4.0, credit in NOTICE.md and in the head of places.txt):
    locations.json  https://github.com/fbritoferreira/gta6  public/data/locations.json     "Open GTA 6 Map"
    gtadb6.json     https://github.com/rolux/gtadb.org      map/data/6/landmarks.json      "GTA VI Landmarks Data"
    heights.json    {"x,y": metres}; what is missing is asked from https://api.gtadb.org/elevation and added
What stands in places.txt stays as it is, with its heights, some of which are our own; only places that are new in the sources come in. finds.txt is
made anew. Only facts are taken: name, position, kind. No text, no pictures, no addresses. Missions, events and requests of the story are left out.
"""
import json
import math
import pathlib
import re
import sys
import urllib.request

# type in Open GTA 6 Map -> our kind
TYPES = {
    "Hospital": "hospital", "Police station": "police", "Fire station": "fire", "Bank": "bank", "ATM": "atm", "Payday loan": "loan",
    "Convenience store": "shop", "Liquor store": "shop", "Phone Store": "electronics", "Electronics": "electronics", "Ammu-Nation": "gun",
    "Shooting range": "range", "Clothes shop": "clothes", "Shoe shop": "clothes", "Clothing Souvenir": "clothes", "Clothing Sportswear": "clothes",
    "Hair salon": "hair", "Tattoo parlour": "tattoo", "Gym": "gym", "Street food": "snack", "Bar": "bar", "Café and takeout": "food",
    "Cafe Takeout": "food", "Food and drink": "food", "Nightclub": "club", "Golf": "fun", "Mini golf": "fun", "Cinema": "fun",
    "Gas station": "gas", "EV charger": "charger", "Pay 'n' Spray": "repair", "Mod shop": "repair", "Car wash": "wash", "Garage": "garage",
    "Car Dealership": "dealer", "Vehicle rental": "rental", "Parking Garage": "parking", "Bus stop": "bus", "Station": "train",
    "Airport": "plane", "Helipad": "heli", "Marina": "boat", "Ferry": "boat", "Gang operation": "gang"}
# tag in the landmarks data (with or without #) -> our kind
TAGS = {
    "hospital": "hospital", "pharmacy": "pharmacy", "police": "police", "prison": "prison", "bank": "bank", "loans": "loan", "guns": "gun",
    "gunrange": "range", "clothes": "clothes", "casual": "clothes", "formal": "clothes", "sportswear": "clothes", "shoes": "clothes",
    "thrift": "clothes", "streetwear": "clothes", "clothing": "clothes", "electronics": "electronics", "pawn": "pawn", "jewels": "pawn",
    "hair": "hair", "tattoos": "tattoo", "gym": "gym", "bar": "bar", "beer": "bar", "restaurant": "food", "fastfood": "food", "food": "food",
    "deli": "food", "juice": "snack", "ice": "snack", "streetfood": "snack", "nightclub": "club", "stripclub": "club", "racetrack": "stadium",
    "golf": "fun", "gas": "gas", "paynspray": "repair", "pay'n'spray": "repair", "modshop": "repair", "carwash": "wash", "garage": "garage",
    "airport": "plane", "airbase": "guard", "marina": "boat", "ferry": "boat", "train": "train", "metro": "train", "metromover": "train",
    "convenience": "shop", "liquor": "shop", "supermarket": "shop", "souvenirs": "shop", "bargain": "shop", "church": "church", "hotel": "hotel"}
# a name that says it, in this order; the first that fits counts
NAMES = [(re.compile(p, re.I), k) for p, k in (
    (r"animal hospital", "service"), (r"helipad", "heli"), (r"parking garage|car park\b", "parking"), (r"metro(mover)? station|train station|\bamtrain\b", "train"),
    (r"coast guard|air force|air station|radar (base|station|tower)|weather radar|^control tower|customs and border|\bbunker$|\bnoose\b", "guard"),
    (r"(correctional|state prison|penitentiary)", "prison"),
    (r"fire (rescue|station|dep)|volunteer fire", "fire"), (r"\bpolice (dep|station)|\bsheriff|^belville police|^vice beach police", "police"),
    (r"pharmacy", "pharmacy"), (r"medical center|\bhospital\b|health clinic|health care", "hospital"),
    (r"court ?house", "court"), (r"public library|\bcollege\b|school", "school"),
    (r"city hall|town hall|postal|mail service|community cent|tax office", "civic"),
    (r"^church|church$|chapel|cathedral|synagogue", "church"),
    (r"^(fleeca|lombank|shorefront|leonida national bank|gibson brothers bank|leonida credit union)\b(?!.*(field|parking|ave))", "bank"),
    (r"dealership|auto imports|premium autos|marlin motors|westview motors|paul fisher autos|yacht showroom", "dealer"),
    (r"stadium$|\barena$|(race|speed)way( park)?$|racetrack$|^fleeca field$", "stadium"),
    (r"museum|gallery$|theat(er|re)$|\bzoo$|aquarium", "fun"), (r"casino", "fun"), (r"laundr", "service"),
    (r"^(docks?|dry dock|.*shipping terminal|.*ferry terminal)$|marina$", "boat"), (r"gun range", "range"), (r"jewell?er", "pawn"),
    (r"tattoo", "tattoo"), (r"barber|beauty salon|hair salon|hair & nail", "hair"), (r"\bgym$", "gym"), (r"^car wash$", "wash"), (r"rent-a-car|^jiffirent$", "rental"),
    (r"auto ?(repair|care)|transmission|\btires$|^repair & salvage", "repair"), (r"^bus (station|loop)$", "bus"), (r"metro ?mover station", "train"),
    (r"\bair(port|field)$", "plane"), (r"^boat ramp$", "boat"))]
# kind or type in Open GTA 6 Map -> our kind in finds.txt
FINDS = {
    "package": "package", "loot": "loot", "scoop": "scoop", "safe": "safe", "meteorite": "meteor", "card": "card", "magazine": "magazine", "flamingo": "flamingo",
    "doubloon": "treasure", "treasure": "treasure", "bottle": "treasure", "Shipwreck": "treasure", "watch": "watch", "weapon": "weapon", "clothing": "wear",
    "easteregg": "curious", "waink": "curious", "bookswap": "magazine", "streetart": "art", "mural": "art", "towatm": "tow",
    "race": "race", "drone": "race", "stunt": "stunt", "knife": "stunt", "bridge": "stunt", "basejump": "chute", "hunting": "hunt", "fishing": "fish",
    "hoop": "game", "arcade": "game", "meditation": "game", "underwater": "dive"}
HOME_GYM = re.compile(r"^(Weight Bench|Stationary Bike|(Garage|Patio|Beach) Gym)\b")  # nothing with a door and hours
FIND_ORDER = "package loot scoop safe meteor card magazine flamingo treasure watch weapon wear curious art tow race stunt chute hunt fish game dive".split()
# two entries of one kind this near to each other (metres) are one place
NEAR = {"atm": 8, "bus": 12, "charger": 25, "snack": 12, "plane": 450, "prison": 450, "stadium": 200, "guard": 200, "hospital": 110, "police": 90,
        "fire": 110, "boat": 80, "gas": 60, "train": 70, "heli": 25, "range": 60, "gang": 30, "dealer": 60}
ORDER = ("hospital pharmacy police fire prison court guard civic school bank atm loan gas charger repair garage wash dealer rental parking gun range clothes shop "
         "electronics pawn hair tattoo gym food bar snack club fun stadium sight church hotel service bus train plane heli boat transport gang").split()
SKIP = {"closed", "demolished", "unconfirmed", "uncomfirmed", "construction", "//may-not-exist", "//not-on-the-map", "//doesnt_exist",
        "//doesnt-exist?", "events", "#construction"}


def by_name(name):
    return next((k for p, k in NAMES if p.search(name)), None)


def tidy(name, most=48):
    name = name.replace("|", "/").replace("\u2019", "'").strip().rstrip("?").strip()
    name = re.sub(r"^(Criminals|Final Chapter|PTT Youngin\$|San4San|M7|La Polilla Negra):\s*", "", name)  # no word about the story
    name = re.sub(r"\s*\((\$\d+|estimated|GTA\+)\)$|\s+Administration Building$| and Port Gellhorn Fire Station$", "", name)
    name = re.sub(r"\s*#\d+$", "", name).strip()
    if len(name) > most:  # not in the middle of a word, and no bracket left open
        name = name[:most].rsplit(" ", 1)[0].rstrip(" (,-")
        name = name.rsplit(" (", 1)[0] if name.count("(") > name.count(")") and most < 50 else name + ("...)" if name.count("(") > name.count(")") else "")
    return name


def words(name):
    small = {"vice", "city", "beach", "station", "store", "shop", "center", "house", "county", "north", "south", "street", "the"}
    return {w for w in re.findall(r"[a-z0-9]{4,}", name.lower()) if w not in small}


def collect(folder):
    rows = []  # kind, x, y, name, area
    for p in json.loads((folder / "locations.json").read_text("utf8")):
        kind = TYPES.get(p["type"])
        if not kind:
            continue
        x, y, name = p["x"] * 32 - 16384, 16384 - p["y"] * 32, tidy(p["name"])
        if kind == "gang" and name.lower().startswith("robbery opportunity"):
            name = "Hideout" + name[len("Robbery Opportunity"):]
        if kind == "police" and by_name(name) == "guard":
            kind = "guard"
        if name.startswith("Animal Hospital"):
            kind = "service"
        if kind == "atm":
            name = "Cash machine"
        elif kind == "charger" and re.search(r"charg", name, re.I):
            name = "Charging point"
        elif kind == "gun" and re.search(r"pawn", name, re.I) is None and by_name(name) == "range":
            kind = "range"
        if not HOME_GYM.search(name):
            rows.append((kind, x, y, name, p.get("area") or ""))
    for full, at, _, _, _, _, tags, *_ in json.loads((folder / "gtadb6.json").read_text("utf8")).values():
        tags = {t.lower() for t in tags}
        parts = [s.strip() for s in full.split(",")]
        name = tidy(parts[0])
        if not at or tags & SKIP or not name or name.startswith("?") or "?" in parts[0]:
            continue
        kind = by_name(name) or next((TAGS[t.lstrip("#")] for t in sorted(tags) if t.lstrip("#") in TAGS), None)
        if name.lower() == "main gate" or re.match(r"prison (tower|building)", name, re.I):
            continue
        if kind:
            rows.append((kind, at[0], at[1], name, parts[-1] if len(parts) > 1 else ""))
    return rows


def before(part):  # what is there already: rows, and the heights as they stand
    rows, z = [], {}
    for line in (part / "places.txt").read_text("utf8").splitlines():
        if line and not line.startswith("#"):
            kind, x, y, height, name = line.split("|", 4)
            rows.append((kind, float(x), float(y), name, "")), z.update({f"{float(x):.1f},{float(y):.1f}": height})
    return rows, z


def finds(folder):
    out = set()
    for p in json.loads((folder / "locations.json").read_text("utf8")):
        kind = "game" if HOME_GYM.search(p["name"]) else FINDS.get(p["type"]) or FINDS.get(p["kind"])
        if not kind:
            continue
        name = re.sub(r"\s+", " ", re.sub(r"\s*\([^)]*\brequest\)|^Easter Egg: |^(Tattoo|Styling) Magazine: ", "", p["name"]))
        name = tidy(re.sub(r" card(?=:|$)", "", name) if kind == "card" else name, 56)
        x, y = p["x"] * 32 - 16384, 16384 - p["y"] * 32
        out.add((kind, f"{x:.1f}", f"{y:.1f}", name))
    return sorted(out, key=lambda r: (FIND_ORDER.index(r[0]), r[3].lower(), float(r[1]), float(r[2])))


def merge(rows, old):
    out = list(old)
    for kind, x, y, name, area in rows:
        near, w = NEAR.get(kind, 35), words(name)
        same = False
        for i, (k, ox, oy, oname, oarea) in enumerate(out):
            if abs(ox - x) > 450 or abs(oy - y) > 450:
                continue
            d = math.hypot(ox - x, oy - y)
            # the same kind close by, or another kind with the same name close by (an old "service" that is a bank now)
            if (k == kind and d <= near) or (d <= 60 and w & words(oname) and (k == kind or len(w) == len(w & words(oname)))) or (d < 1.5 and k not in ("atm", "bus", "charger")):
                same = True
                if k == kind == "hospital":  # "Rockridge Hospital" is the first source's own word, the sign says Vice City Hospital
                    out[i] = (k, ox, oy, name, oarea)
                break
        if not same:
            out.append((kind, x, y, name, area))
    many = {}
    for _, _, _, name, _ in out:
        many[name] = many.get(name, 0) + 1
    done = []
    for kind, x, y, name, area in out:  # "Bar" twenty times says nothing: with the district it does
        short = area.split(",")[0].strip()
        done.append((kind, x, y, name + ", " + short if many[name] > 1 and short and short.lower() not in name.lower() else name))
    return sorted(done, key=lambda r: (ORDER.index(r[0]), r[3].lower(), r[1], r[2]))


def heights(rows, file):
    known = json.loads(file.read_text("utf8")) if file.exists() else {}
    todo = [f"{x:.1f},{y:.1f}" for _, x, y, _ in rows if f"{x:.1f},{y:.1f}" not in known]
    for i in range(0, len(todo), 100):
        part = todo[i:i + 100]
        url = "https://api.gtadb.org/elevation?v=1&gta=6&key=none&locations=" + "|".join(part)
        with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "map-places/1"}), timeout=60) as r:
            for key, e in zip(part, json.load(r)["results"], strict=True):
                known[key] = e["elevation"]
    if todo:
        file.write_text(json.dumps(known), "utf8")
    return known


def main():
    folder = pathlib.Path(sys.argv[1])
    part = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else pathlib.Path(__file__).resolve().parent.parent / "mods-builtin/scripts/better-life/parts/map-markers"
    old, z = before(part)
    rows = merge(collect(folder), old)
    fresh = [r for r in rows if f"{r[1]:.1f},{r[2]:.1f}" not in z]
    for key, e in heights(fresh, folder / "heights.json").items():
        z.setdefault(key, "-" if e is None else format(max(e, 0.0), ".0f"))
    head = """\
# Real places of the game for Map markers: kind|x|y|z|name (z: the ground there, metres, a little off; - = not known)
# Made by tools/map_places.py from two open collections, both licensed CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/):
#   "Open GTA 6 Map" by fbritoferreira and contributors, https://github.com/fbritoferreira/gta6
#   "GTA VI Landmarks Data" by gtadb.org and its contributors, https://map.gtadb.org (and the heights, https://api.gtadb.org)
# Changed: the heights of the helicopter pads are our own measurements in the game (2026-12-25); only places that are open and have a position, joined, sorted into kinds, names shortened; no texts or pictures. State of 2026-12-29. This file stays under CC BY 4.0.
# Placed by people on a map, so some are a little off.
"""
    body = ""
    count = {}
    for kind, x, y, name in rows:
        body += f"{kind}|{x:.1f}|{y:.1f}|{z.get(f'{x:.1f},{y:.1f}', '-')}|{name}\n"
        count[kind] = count.get(kind, 0) + 1
    (part / "places.txt").write_bytes((head + body).encode("utf8"))
    things = finds(folder)
    (part / "finds.txt").write_bytes(("""\
# What there is to find and to do in the game, for Map markers: kind|x|y|name
# Made by tools/map_places.py from "Open GTA 6 Map" by fbritoferreira and contributors, https://github.com/fbritoferreira/gta6 (commit 79416f55, 2026-12-27),
# licensed CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).
# Changed: only name, position and kind, sorted into kinds of ours, names shortened; nothing of missions, events and requests, no texts or pictures. This file stays under CC BY 4.0.
# Placed by people on a map, so some are a little off.
""" + "".join("|".join(r) + "\n" for r in things)).encode("utf8"))
    print(len(things), "finds:", ", ".join(f"{k} {sum(r[0] == k for r in things)}" for k in FIND_ORDER))
    print(len(fresh), "new places,", len(rows), "places,", len(body), "bytes:", ", ".join(f"{k} {count.get(k, 0)}" for k in ORDER))


if __name__ == "__main__":
    main()
