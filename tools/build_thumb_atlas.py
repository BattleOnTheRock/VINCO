#!/usr/bin/env python3
"""Build the thumbnail atlas (VINCO_Thumbs.tsv + thumbs/<type>_<page>.png) from the local crawler archives.

Only clearly assigned models get a tile; everything else is left out and listed, to be added later.
  vehicle (--archive, gta6.house crawler): the crawler entry names exactly one game model and no other entry names it
          (vehicles_with_one_page), and the picture's caption names the vehicle.
          Liveries, ambiguous and unmatched entries are left out.
  animal  (--explorer, six.mics.dev crawler, Peds/Animals and Peds/Creatures): the entry's item_id is the model name
          itself; it is used only when JOAAT(item_id) equals the entry's hash (typo guard), the dictionary
          (VINCO_ModelNames.tsv) lists the model as an animal, and the stored picture is that item's own
          thumbnail (its file name is "<kind>_[<hex>_]<item_id>[_<view>]").
  ped     (--explorer, Peds/Story characters): same rules, the dictionary must list a ped; player models (cs_jason,
          cs_lucia, player_*) never get a tile. Street people are assembled by the site from wardrobe pieces and
          have no model name: left out.
  object  (--explorer, Props/*): same rules, the dictionary must list an object. Props it does not know are left
          out: their in-game key is not verified.
  --index (cache of the site's own model lists explorer/data/{characters,weapons,vehicles}.json and their thumbnails,
          filled by --fetch): completes animals and story characters past the crawler's first 100, gives vehicles
          the site's own render (name = model, JOAAT check, dictionary lists a vehicle; preferred over the gta6.house
          pictures unless --vehicle-photos) and the weapon models the crawler did not reach. A weapon without a
          titled model may take a generic index label ("Klose Pistol", "Baton (Melee)") only when the label is the
          weapon id's own word or "<maker of its page title> <its category>", no other weapon claims it, and it
          names exactly one model.
  weapon  (--explorer, Weapons/Stand-ins and Weapons/Weapons): keyed by the menu's 32-bit weapon hash
          (JOAAT of the weapon id; the ids follow from the words in menu/game/goods_groups.h and menu/forward/MD.weapons.h). The weapon page must name exactly one weapon id ("from the
          game's weapon data for weapon_..."); when two pages name the same id, the one the game's ballistics data lists
          as that id's default spec wins. The page's name must title exactly one model page (w_..., its "_mid" detail
          variant aside), and that model page's own picture is used.

  clothing (--clothing-map, a reviewed table "item_hash<TAB>picture" -> tile): keyed by the item's 32-bit id
          (native_hash32, "0x" + 8 upper-case hex) as listed in VINCO_Clothing.tsv. There is no automatic matching:
          no source known so far links a picture to a catalog item id or name (six.mics.dev's Clothes section lists
          generic garment meshes, not the shop items), so only rows somebody has verified go in. Rows that name the
          same picture file share one tile (variants of one base garment); unknown hashes and missing pictures are
          left out and listed.

Format (menu/thumb_atlas.h): pages of 1024 x 1024, 4 x 7 tiles of 240 x 135 on a 244 x 139 grid; the 2 px gutter
repeats the tile's edge so bilinear filtering never bleeds a neighbour in. Pages are filled in (class, name) order, so
the models of one class sit on as few pages as possible: the menu keeps only 3 pages decoded at a time.
Vehicle pictures are centre-cropped to 16:9. Animal pictures are square cut-outs on transparency: they are trimmed to
the animal and fitted whole into the tile on the card colour (nothing is cut off). Pages are RGB PNG (no alpha).

Building one type keeps the other types' rows in VINCO_Thumbs.tsv and their pages.
Image sources gta6.house / six.mics.dev are credited in NOTICE.md.
Needs Pillow with WebP support, e.g. the crawler's own venv:
  python -I tools/build_thumb_atlas.py --archive <gta6.house cache> --out package/bin
  python -I tools/build_thumb_atlas.py --explorer <six.mics.dev cache> --out package/bin
"""
from __future__ import annotations

import argparse
import collections
import json
import pathlib
import re
import sys

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import model_names  # noqa: E402  (run with -I, so the folder of the tools is not searched by itself)
from shared import joaat  # noqa: E402

REF = HERE.parent / "data" / "reference"


# --- which vehicle a page of the picture archive shows ----------------------------------------------------------------
# The archive has no model names, only names to show ("Declasse Vamos", "'95 Grotti Cheetah").
YEAR = re.compile(r"^'(\d\d)\s+|\s+'(\d\d)$")
HOUSE_CLASS = (  # words of the page's class -> our word; the first that fits counts, so the narrow ones stand first
    ("tank|military", "military"), ("emergency|police|ambulance|fire", "emergency"), ("helicopter", "helicopter"),
    ("plane|blimp", "plane"), ("aircraft", "aircraft"), ("boat|jet ski", "boat"), ("^cycles?$|bicycle|bmx", "bicycle"),
    ("motorcycle|bike", "motorcycle"), ("super", "super"), ("sport", "sports"), ("muscle|lowrider", "muscle"), ("pickup", "pickup"),
    ("off-?road|4x4|buggy|monster", "offroad"), ("suv", "suv"), ("coupe", "coupe"), ("sedan", "sedan"), ("compact", "compact"),
    ("^vans?$", "van"), ("bus", "bus"), ("industrial|commercial|truck", "truck"), ("utility|service", "service"))


def house_class(text: str) -> str:
    return next((word for pattern, word in HOUSE_CLASS if re.search(pattern, text.lower())), "")


def plain(text: str) -> str:
    return re.sub("[^a-z0-9]", "", text.lower().replace("&", "and"))


def year_of(text: str) -> str:
    m = YEAR.search(text)
    return m[1] or m[2] if m else ""


def vehicles_with_one_page(archive: pathlib.Path, vehicles_tsv: pathlib.Path) -> dict[str, tuple[pathlib.Path, dict]]:
    """model -> (folder, facts) of the one page that names it. A page that fits several models names none of them, unless the year
    in its title tells them apart; a model that several pages name is left out."""
    models: dict[str, dict[str, str]] = {}  # plain name -> {model: year}
    for line in vehicles_tsv.read_text(encoding="utf-8").splitlines()[1:]:
        _, model, shown, make = (line.split("\t") + ["", ""])[:4]
        bare = YEAR.sub("", shown.strip()).strip()
        for key in {plain(model)} | ({plain(bare), plain(make + bare)} if bare else set()):
            models.setdefault(key, {})[model] = year_of(shown.strip())
    pages: dict[str, list[tuple[pathlib.Path, dict]]] = {}
    for facts_file in sorted((archive / "Fahrzeuge").glob("*/Daten.json")):  # the archive's own names of folder and file
        page = json.loads(facts_file.read_text(encoding="utf-8"))
        title, maker = page.get("name", ""), page.get("facts", {}).get("Maker", "")
        bare = YEAR.sub("", title).strip()
        keys = [plain(bare)]
        if maker and bare.lower().startswith(maker.lower()):
            keys.append(plain(bare[len(maker):]))
        fits = next((models[k] for k in keys if k in models), {})
        if len(fits) > 1:
            fits = {model: year for model, year in fits.items() if year == year_of(title)}
        if len(fits) == 1:
            pages.setdefault(next(iter(fits)), []).append((facts_file.parent, page))
    return {model: found[0] for model, found in pages.items() if len(found) == 1}


PAGE = 1024
TILE_W, TILE_H, CELL_W, CELL_H = 240, 135, 244, 139
COLS, ROWS = 4, 7
PER_PAGE = COLS * ROWS
CARD = (0x17, 0x22, 0x31)  # vinco_ui.h kCardAlt: animal cut-outs sit on the card colour
INDEX_HEADER = ["# entity_type\tmodel_id_kind\tmodel_hash\tpage\ttile",
                "# Generated by tools/build_thumb_atlas.py from the crawler archives (sources: see NOTICE.md)."]


def tile_origin(tile: int) -> tuple[int, int]:
    return (tile % COLS) * CELL_W, (tile // COLS) * CELL_H


def cropped_thumbnail(path: pathlib.Path) -> Image.Image:
    with Image.open(path) as src:
        img = src.convert("RGB")
    w, h = img.size
    target = TILE_W / TILE_H
    if w / h > target:  # too wide: crop the sides
        cw = round(h * target)
        img = img.crop(((w - cw) // 2, 0, (w - cw) // 2 + cw, h))
    else:  # too tall: crop top and bottom
        ch = round(w / target)
        img = img.crop((0, (h - ch) // 2, w, (h - ch) // 2 + ch))
    return img.resize((TILE_W, TILE_H), Image.Resampling.LANCZOS)


def fitted_thumbnail(path: pathlib.Path, pad: int = 6) -> Image.Image:
    """Cut-out on transparency: trim to the visible pixels, fit whole into the tile, centred on the card colour."""
    with Image.open(path) as src:
        img = src.convert("RGBA")
    box = img.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    if box:
        img = img.crop(box)
    w, h = img.size
    scale = min((TILE_W - 2 * pad) / w, (TILE_H - 2 * pad) / h)
    img = img.resize((max(1, round(w * scale)), max(1, round(h * scale))), Image.Resampling.LANCZOS)
    tile = Image.new("RGB", (TILE_W, TILE_H), CARD)
    tile.paste(img, ((TILE_W - img.width) // 2, (TILE_H - img.height) // 2), img)
    return tile


def with_gutter(tile: Image.Image) -> Image.Image:
    """244 x 139 cell: the tile centred, its edge rows and columns repeated into the 2 px gutter."""
    gx, gy = (CELL_W - TILE_W) // 2, (CELL_H - TILE_H) // 2
    cell = Image.new("RGB", (CELL_W, CELL_H))
    cell.paste(tile.resize((CELL_W, CELL_H), Image.Resampling.NEAREST), (0, 0))  # edges, stretched by 2 px
    cell.paste(tile, (gx, gy))
    return cell


def picture_shows_vehicle(item: dict, display: str) -> bool:
    """The crawler stored the page's main picture, which is sometimes a generic one (cover art, a map, another vehicle).
    Use it only when its caption names this vehicle: the catalogue shots' caption is the vehicle's name, screenshots
    describe it ("In-game screenshot of a grey Vapid Aleutian SUV ...")."""
    caption = plain(item.get("image_alt_or_caption", ""))
    if not caption:
        return False
    base = plain(YEAR.sub("", display).strip())
    words = [plain(w) for w in YEAR.sub("", item.get("name", "")).split()]
    last = words[-1] if words else ""
    return bool((base and base in caption) or (len(last) >= 4 and last in caption))


def load_dictionary(path: pathlib.Path) -> dict[tuple[str, int], tuple[str, str]]:
    """(entity_type, spawn key) -> (name, class) from VINCO_ModelNames.tsv."""
    out = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        f = line.split("\t") + [""]
        if f[1] == "spawn_key64":
            out[(f[0], int(f[2], 16))] = (f[3], f[4])
    return out


def model_of(text: str) -> str:
    """Dictionary label -> model name: "Rabbit (crm_rabbit_marsh_m_00)" -> the part in brackets, else the label."""
    m = re.search(r"\(([a-z0-9_]+)\)$", text)
    return (m.group(1) if m else text).lower()


def street_bridge(dictionary: dict) -> dict[int, tuple[str, int]]:
    """JOAAT(model name) -> (model name, spawn key) for the dictionary's peds. The site lists its "Street people" by
    JOAAT(model name) only (the name is not stored with them); a dictionary name whose JOAAT equals that hash names the
    entry, and its 64-bit key is computed from the same name. A hash claimed by two names is dropped."""
    out, clash = {}, set()
    for (etype, key), (text, _) in dictionary.items():
        if etype != "ped":
            continue
        name = model_of(text)
        h = joaat(name)
        if h in out and out[h][0] != name:
            clash.add(h)
        out[h] = (name, key)
    for h in clash:
        del out[h]
    return out


def street_order(model: dict) -> tuple[int, int]:
    """Look 0 first: a street entry is "<hash>_<look>"."""
    m = re.fullmatch(r"([0-9a-f]{8})_(\d+)", (model.get("name") or "").lower())
    return (int(m.group(1), 16), int(m.group(2))) if m else (0, 1 << 30)


def vehicle_rows(archive: pathlib.Path, ref: pathlib.Path):
    vehicles_tsv = ref / "nothgm" / "vehicles.tsv"
    unique = vehicles_with_one_page(archive, vehicles_tsv)
    display = {}
    for line in vehicles_tsv.read_text(encoding="utf-8").splitlines()[1:]:
        f = line.split("\t") + ["", ""]
        display[f[1]] = f[2].strip() or f[1]
    rows, left_out = [], {}
    for model, (folder, item) in unique.items():
        # "Fahrzeugbild.webp" is the file name the gta6.house crawler writes (its archive uses German names).
        image = folder / item.get("local_image", "Fahrzeugbild.webp")
        if not image.is_file():
            left_out.setdefault("no image file", []).append(model)
        elif not picture_shows_vehicle(item, display.get(model, model)):
            left_out.setdefault("picture does not show the vehicle", []).append(model)
        else:
            cls = house_class(item.get("facts", {}).get("Class", "")) or "~"
            key = model_names.spawn_key(model)
            rows.append((cls, display.get(model, model).lstrip("'0123456789 ").lower(), key, image))
    return rows, left_out


def own_picture(info: dict, item_id: str) -> pathlib.Path | None:
    """A stored picture whose file name is this item's own thumbnail: "<kind>_[<hex>_]<item>[_<view>]" (ped_, pd_,
    props_0302_, vehicles_d488b95e_ ...), so a neighbour's or a variant's picture (..._mid) never qualifies."""
    own = re.compile(r"^[a-z]+_(?:[0-9a-f]{4,8}_)?" + re.escape(item_id.lower()) + r"(?:_[a-z]\d+)?$")
    for saved in info.get("saved_images") or []:
        stem = saved.get("url", "").rsplit("/", 1)[-1].rsplit(".", 1)[0].lower()
        if saved.get("file") and own.match(stem) and saved.get("alt") in ("", item_id):
            return pathlib.Path(saved["file"])
    return None


# Player models never get a picture: they are blocked from the NPC library.
PLAYER_MODELS = re.compile(r"^(cs_jason|cs_lucia|player_.*)$")
# six.mics.dev group -> atlas type, for the crawled folders and the site's own index (characters.json, "sub").
PED_GROUPS = {"Animals": ("animal",), "Creatures": ("animal", "ped"), "Story characters": ("ped",)}
INDEX_FILES = ("characters", "weapons", "vehicles", "props")
INDEX_BASE = "https://six.mics.dev/explorer/"
# The site's thumbnail paths: three folders, newer renders with a "?v=<n>" suffix (not part of the cached file name).
THUMB_PATH = re.compile(r"assets/thumbs(?:_hq|_all)?/[A-Za-z0-9_.-]+\.webp(?:\?v=\d+)?")


def thumb_file(thumb: str) -> str:
    return thumb.split("?", 1)[0].rsplit("/", 1)[-1]


def load_index(cache: pathlib.Path | None, section: str) -> list[dict]:
    """The site's own model list (explorer/data/<section>.json), saved by --fetch; [] when not fetched."""
    path = cache / "data" / f"{section}.json" if cache else None
    if not path or not path.is_file():
        return []
    return json.loads(path.read_text(encoding="utf-8")).get("models") or []


def index_picture(cache: pathlib.Path, model: dict) -> pathlib.Path | None:
    """The index entry's own thumbnail in the cache; the file name must carry the model name."""
    thumb = model.get("thumb") or ""
    name = (model.get("name") or "").lower()
    if not THUMB_PATH.fullmatch(thumb) or name not in thumb.lower():
        return None
    path = cache / "thumbs" / thumb_file(thumb)
    return path if path.is_file() else None


def hash_matches(name: str, hash_hex) -> bool:
    try:
        return joaat(name) == int(str(hash_hex), 16)
    except ValueError:
        return False


def explorer_ped_rows(explorer: pathlib.Path | None, cache: pathlib.Path | None, dictionary: dict, etype: str):
    """Animals or story characters: crawled folders first, then the site's index (--index). The item id is the model
    name; JOAAT(item id) must equal the site's hash, the dictionary must list the model as this type, and the picture
    must be the item's own."""
    rows, left_out, seen = [], {}, set()

    def consider(model: str, hash_hex, image: pathlib.Path | None, origin: str):
        if not model or model in seen:
            return
        if not hash_matches(model, hash_hex):
            left_out.setdefault("hash does not match the name", []).append(model)
            return
        key = model_names.spawn_key(model)
        if (etype, key) not in dictionary:
            left_out.setdefault(f"not a {etype} in VINCO_ModelNames.tsv", []).append(model)
            return
        if etype == "ped" and PLAYER_MODELS.match(model):
            left_out.setdefault("player model", []).append(model)
            return
        if image is None or not image.is_file():
            left_out.setdefault(f"no own picture ({origin})", []).append(model)
            return
        seen.add(model)
        name, cls = dictionary[(etype, key)]
        rows.append((cls or "~", name.lower(), key, image))

    groups = [g for g, types in PED_GROUPS.items() if etype in types]
    for group in groups:
        folder = explorer / "Peds" / group.replace(" ", "_") if explorer else None
        for entry in sorted(folder.iterdir()) if folder and folder.is_dir() else []:
            info_file = entry / "info.json"
            if info_file.is_file():
                info = json.loads(info_file.read_text(encoding="utf-8"))
                item_id = info.get("item_id", "")
                rel = own_picture(info, item_id)
                consider(item_id.lower(), info.get("hash_hex", ""), explorer / rel if rel else None, "crawl")
    for model in load_index(cache, "characters"):
        if model.get("sub") in groups:
            name = (model.get("name") or "").lower()
            consider(name, model.get("hashHex", ""), index_picture(cache, model), "index")
        elif etype == "ped" and model.get("sub") == "Animals":
            # some models the dictionary lists as peds (crabs, flies) are in the site's animal group
            name = (model.get("name") or "").lower()
            if ("ped", model_names.spawn_key(name)) in dictionary:
                consider(name, model.get("hashHex", ""), index_picture(cache, model), "index")
    if etype == "ped":  # street people: named through JOAAT(dictionary name) == the site's hash, look 0 preferred
        bridge = street_bridge(dictionary)
        street = [m for m in load_index(cache, "characters") if m.get("sub") == "Street people"]
        for model in sorted(street, key=street_order):
            try:
                hit = bridge.get(int(str(model.get("hashHex", "")), 16))
            except ValueError:
                hit = None
            if hit and hit[0] not in seen:
                consider(hit[0], model.get("hashHex", ""), index_picture(cache, model), "index street")
    # a model listed as missing but found by the other source is not missing
    for reason in list(left_out):
        left_out[reason] = sorted(set(left_out[reason]) - seen)
        if not left_out[reason]:
            del left_out[reason]
    return rows, left_out


def object_rows(explorer: pathlib.Path, dictionary: dict):
    """Props from the crawled Props folders: item id = model name, JOAAT check, the dictionary lists it as an
    object, own picture. Props the dictionary does not know are left out: their in-game key is not verified."""
    rows, left_out, seen = [], collections.Counter(), set()
    for folder in sorted((explorer / "Props").iterdir()) if (explorer / "Props").is_dir() else []:
        for entry in sorted(folder.iterdir()):
            info_file = entry / "info.json"
            if not info_file.is_file():
                continue
            info = json.loads(info_file.read_text(encoding="utf-8"))
            item_id = info.get("item_id", "")
            model = item_id.lower()
            if not model or model in seen:
                continue
            seen.add(model)
            key = model_names.spawn_key(model)
            if not hash_matches(model, info.get("hash_hex", "")):
                left_out["hash does not match the name"] += 1
            elif ("object", key) not in dictionary:
                left_out["not an object in VINCO_ModelNames.tsv"] += 1
            else:
                rel = own_picture(info, item_id)
                if rel is None or not (explorer / rel).is_file():
                    left_out["no own picture"] += 1
                else:
                    name, cls = dictionary[("object", key)]
                    rows.append((cls or "~", name.lower(), key, explorer / rel))
    return rows, {reason: [f"{n} props"] for reason, n in left_out.items()}


def index_object_rows(cache: pathlib.Path, dictionary: dict, have: set[int]):
    """Props from the site's index (explorer/data/props.json): name = model, JOAAT check, the dictionary lists it as
    an object (its class = the game's prop group), the entry's own render. Crawled props (have) come first."""
    rows, left_out = [], collections.Counter()
    for model in load_index(cache, "props"):
        name = (model.get("name") or "").lower()
        key = model_names.spawn_key(name) if name else 0
        if not name or key in have:
            continue
        if not hash_matches(name, model.get("hashHex", "")):
            left_out["hash does not match the name"] += 1
        elif ("object", key) not in dictionary:
            left_out["not an object in VINCO_ModelNames.tsv"] += 1
        elif (image := index_picture(cache, model)) is None:
            left_out["no own picture in the cache"] += 1
        else:
            have.add(key)
            disp, cls = dictionary[("object", key)]
            rows.append((cls or "~", disp.lower(), key, image))
    return rows, {reason: [f"{n} props"] for reason, n in left_out.items()}


def index_vehicle_rows(cache: pathlib.Path, dictionary: dict, have: set[int]):
    """Vehicles the gta6.house crawl did not cover, from the site's index: name = model, JOAAT check, the dictionary
    lists it as a vehicle, the entry's own render."""
    rows, left_out = [], {}
    for model in load_index(cache, "vehicles"):
        name = (model.get("name") or "").lower()
        if not name:
            continue
        key = model_names.spawn_key(name)
        if key in have:
            continue
        # a few entries carry the hash of their detail model "<name>_mid" (inflatabletowring)
        if not (hash_matches(name, model.get("hashHex", "")) or hash_matches(name + "_mid", model.get("hashHex", ""))):
            left_out.setdefault("hash does not match the name", []).append(name)
        elif ("vehicle", key) not in dictionary:
            left_out.setdefault("not a vehicle in VINCO_ModelNames.tsv", []).append(name)
        elif (image := index_picture(cache, model)) is None:
            left_out.setdefault("no own picture (index)", []).append(name)
        else:
            have.add(key)
            disp, cls = dictionary[("vehicle", key)]
            rows.append((cls or "~", disp.lstrip("'0123456789 ").lower(), key, image))
    return rows, left_out


def game_data_weapon_pictures(vidata: pathlib.Path | None, cache: pathlib.Path | None, ids) -> dict:
    """32-bit weapon hash -> (title, picture) from the game's own weapon data (vi-data weapons.json: weapon name,
    hash, primary model). The entry's hash must equal JOAAT(weapon id) and the menu's hash; the picture is the site's
    own render of exactly that model (weapons or props index)."""
    path = vidata / "weapons.json" if vidata else None
    if not path or not path.is_file() or not cache:
        return {}
    import json as _json
    entries = {str(w.get("name", "")).lower(): w for w in _json.loads(path.read_text(encoding="utf-8")).get("weapons", [])}
    renders = {}
    for section in ("weapons", "props"):
        for model in load_index(cache, section):
            name = (model.get("name") or "").lower()
            if name and name not in renders and hash_matches(name, model.get("hashHex", "")):
                renders[name] = model
    out = {}
    for wid, _, hex_hash in ids:
        w, key = entries.get(wid), int(hex_hash, 16)
        model = str((w or {}).get("model") or "").lower()
        try:
            same = w is not None and int(str(w.get("hash", "")), 16) == key == joaat(wid)
        except ValueError:
            same = False
        if not same or model not in renders:
            continue
        image = index_picture(cache, renders[model])
        if image is not None:
            r = renders[model]
            title = (r.get("displayName") or r.get("prettyName") or wid).split(" · ")[0]
            out[key] = (title, image)
    return out


def weapon_ids(menu: pathlib.Path) -> list:
    """(weapon id, class, hash) of every type of weapon the menu knows, as vhweapons::typeOf works it out."""
    guns = (menu / "game" / "goods_groups.h").read_text(encoding="utf-8")
    guns = re.findall(r'"(\w+)"', guns[guns.index("kGuns[] = {"):].split("};", 1)[0])
    other = dict(re.findall(r'of\("weaponspec_(\w+)", "(\w+)"\)', (menu / "forward" / "MD.weapons.h").read_text(encoding="utf-8")))
    words = {w for w in guns if w not in other and w + "_default" not in other} | set(other.values())
    named = {"autorifle": "Assault Rifle", "tacrifle": "Rifle", "smg": "SMG", "heavy": "Machine Gun"}
    return [("weapon_" + w, named.get(w.split("_")[0], w.split("_")[0].capitalize()), "%08X" % joaat("weapon_" + w)) for w in sorted(words)]


def weapon_rows(explorer: pathlib.Path, menu: pathlib.Path, cache: pathlib.Path | None = None,
                vidata: pathlib.Path | None = None):
    """(class, name, 32-bit hash, picture) for the Weapon Library, see the module doc. With the site's index (--index)
    the model list is complete; a weapon id without a crawled weapon page is matched to the index entry whose own
    page is /weapons/<id without "weapon_">, accepted only when that rule agrees with every crawled match."""
    root = explorer / "Weapons"
    ids = weapon_ids(menu)
    left_out = {}
    # weapon id -> default spec name, from the game's ballistics data (page "ballistics").
    default_name = {}
    ballistics = root / "Stand-ins" / "ballistics" / "info.json"
    if ballistics.is_file():
        text = json.loads(ballistics.read_text(encoding="utf-8")).get("page_text") or ""
        for wid, name, spec in re.findall(r"\n(weapon_[a-z0-9_]+)\n([^\n]+)\n(weaponspec_[a-z0-9_]+)", text):
            if spec == "weaponspec_" + wid[len("weapon_"):] + "_default":
                default_name[wid] = name.strip()
    # weapon id -> names of the weapon pages that cite it
    pages = collections.defaultdict(set)
    for entry in sorted((root / "Stand-ins").iterdir()) if (root / "Stand-ins").is_dir() else []:
        info_file = entry / "info.json"
        if not info_file.is_file():
            continue
        info = json.loads(info_file.read_text(encoding="utf-8"))
        found = set(re.findall(r"weapon data for (weapon_[a-z0-9_]+)", info.get("page_text") or ""))
        if len(found) == 1 and info.get("name"):
            pages[found.pop()].add(info["name"].strip())
    # page name -> model pages titled "<name> (w_...)", and each model page's own picture
    models, picture = collections.defaultdict(list), {}
    for entry in sorted((root / "Weapons").iterdir()) if (root / "Weapons").is_dir() else []:
        info_file = entry / "info.json"
        if not info_file.is_file():
            continue
        info = json.loads(info_file.read_text(encoding="utf-8"))
        item = info.get("item_id", "")
        m = re.search(r"\n([^\n]+) \(" + re.escape(item) + r"\)\n", info.get("page_text") or "")
        if m:
            models[m.group(1).strip()].append(item)
        for saved in info.get("saved_images") or []:
            if saved.get("alt") == item and f"_{item}_" in saved.get("url", "") and saved.get("file"):
                picture[item] = explorer / saved["file"]
                break
    # The site's index: weapon models with a title (same as a weapon page) and models with only a generic label
    # ("Klose Pistol", "Baton (Melee)"), each label with its model stems.
    generic = collections.defaultdict(set)
    for model in load_index(cache, "weapons"):
        item = model.get("name") or ""
        title, label = (model.get("displayName") or "").strip(), (model.get("prettyName") or "").strip()
        if model.get("sub") != "Weapons" or not item or not hash_matches(item, model.get("hashHex", "")):
            continue
        if item not in picture and (image := index_picture(cache, model)) is not None:
            picture[item] = image
        if title and item not in models[title]:
            models[title].append(item)
        elif not title and label:
            generic[label].add(item[:-len("_mid")] if item.endswith("_mid") else item)
    norm = lambda s: re.sub(r"[^a-z0-9]", "", s.lower())

    def generic_labels(wid: str, category: str, title: str | None) -> set[str]:
        """Labels that name this weapon without guessing: the label is the weapon id's own word ("Baton (Melee)" for
        weapon_melee_baton, "Speargun Launcher" for weapon_launched_speargun), or "<maker> <class>" where the class is
        the weapon's category and the weapon page's title starts with that maker ("Klose K17" -> "Klose Pistol")."""
        tail = wid.split("_", 2)[2] if wid.count("_") >= 2 else ""
        out = set()
        for label in generic:
            base = label.split(" (")[0].split(" · ")[0]
            if "·" in label:
                continue  # a variant of a family ("Golf (Melee) · Putter")
            if tail and norm(tail) in (norm(base), norm(" ".join(base.split()[:-1]))):
                out.add(label)
                continue
            if title and "(" not in label:
                for cls in (category, category + " rifle"):
                    n_label, n_cls = norm(label), norm(cls)
                    maker = n_label[:-len(n_cls)] if n_label.endswith(n_cls) else ""
                    if maker and norm(title).startswith(maker):
                        out.add(label)
        return out

    claims = collections.defaultdict(set)  # label -> weapon ids that would take it; used only when unique
    for wid, category, _ in ids:
        titles = pages.get(wid, set())
        title = default_name.get(wid) if len(titles) > 1 else next(iter(titles), None)
        if not models.get(title or ""):
            for label in generic_labels(wid, category, title):
                claims[label].add(wid)
    rows = []
    game_data = game_data_weapon_pictures(vidata, cache, ids)
    for wid, category, hex_hash in ids:
        key = int(hex_hash, 16)
        if joaat(wid) != key:
            left_out.setdefault("hash does not match the id", []).append(wid)
            continue
        if key in game_data:  # the game's own weapon -> model link wins over page matching
            title, image = game_data[key]
            rows.append((category.lower(), title.lower(), key, image))
            continue
        titles = pages.get(wid, set())
        if len(titles) > 1 and default_name.get(wid) in titles:
            titles = {default_name[wid]}
        title = next(iter(titles)) if len(titles) == 1 else None
        found = models.get(title, []) if title else []
        if not found:  # no titled model: a generic label that only this weapon claims, with exactly one model
            labels = {label for label, who in claims.items() if who == {wid}}
            if len(labels) == 1 and len(generic[next(iter(labels))]) == 1:
                label = labels.pop()
                title = title or re.sub(r"\s*\(.*\)$", "", label)
                found = sorted(generic[label])
            elif labels or any(wid in who for who in claims.values()):
                left_out.setdefault("generic label not unique", []).append(
                    f"{wid} ({', '.join(sorted(label for label, who in claims.items() if wid in who))})")
                continue
        if not title:
            left_out.setdefault("no weapon page" if not titles else "several weapon pages", []).append(wid)
            continue
        stems = {x[:-len("_mid")] if x.endswith("_mid") else x for x in found}
        if not found:
            left_out.setdefault("model page not crawled", []).append(f"{wid} ({title})")
            continue
        if len(stems) != 1:  # one model, its "_mid" detail variant aside
            left_out.setdefault("several models", []).append(f"{wid} ({title})")
            continue
        stem = stems.pop()
        image = picture.get(stem) or picture.get(stem + "_mid")
        if image is None or not image.is_file():
            left_out.setdefault("no own picture", []).append(wid)
            continue
        rows.append((category.lower(), title.lower(), key, image))
    return rows, left_out


def clothing_rows(map_path: pathlib.Path, clothing_tsv: pathlib.Path):
    """(category, base name, item hash, picture) from the reviewed map; an item must be in VINCO_Clothing.tsv."""
    known = {}
    for line in clothing_tsv.read_text(encoding="utf-8").splitlines():
        f = line.split("\t") + [""] * 4
        if line and not line.startswith("#") and re.fullmatch(r"0x[0-9A-F]{8}", f[0]):
            known[int(f[0], 16)] = ("~", f[1].lower())
    rows, left_out = [], {}
    for line in map_path.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        f = line.split("\t")
        try:
            key = int(f[0], 16)
        except ValueError:
            left_out.setdefault("bad hash", []).append(f[0])
            continue
        image = (map_path.parent / f[1]) if len(f) > 1 else None
        if key not in known:
            left_out.setdefault("not an item in VINCO_Clothing.tsv", []).append(f[0])
        elif image is None or not image.is_file():
            left_out.setdefault("picture file missing", []).append(f[0])
        elif any(r[2] == key for r in rows):
            left_out.setdefault("listed twice", []).append(f[0])
        else:
            rows.append((known[key][0], known[key][1], key, image))
    return rows, left_out


def write_pages(etype: str, rows, thumbs: pathlib.Path) -> list[str]:
    thumbs.mkdir(parents=True, exist_ok=True)
    for old in thumbs.glob(f"{etype}_*.png"):
        old.unlink()
    def make(path: pathlib.Path) -> Image.Image:
        # Photos (gta6.house) are cropped to 16:9; renders and cut-outs are fitted whole.
        if etype == "vehicle":
            with Image.open(path) as probe:
                if "A" not in probe.getbands():
                    return cropped_thumbnail(path)
        return fitted_thumbnail(path)

    index, page_img = [], None
    if etype == "clothing":  # rows that name one picture share its tile (variants of a base garment)
        tiles = {}
        for cls, name, key, image in sorted(rows, key=lambda r: (r[0], r[1], str(r[3]), r[2])):
            tiles.setdefault(image, (cls, name, []))[2].append(key)
        for n, (image, (_, _, keys)) in enumerate(tiles.items()):
            page, tile = divmod(n, PER_PAGE)
            if tile == 0:
                if page_img is not None:
                    page_img.save(thumbs / f"{etype}_{page - 1}.png", optimize=True)
                page_img = Image.new("RGB", (PAGE, PAGE), CARD)
            page_img.paste(with_gutter(make(image)), tile_origin(tile))
            index += [f"{etype}\tnative_hash32\t0x{key:08X}\t{page}\t{tile}" for key in keys]
        if page_img is not None:
            page_img.save(thumbs / f"{etype}_{(len(tiles) - 1) // PER_PAGE}.png", optimize=True)
        return index
    for n, (_, _, key, image) in enumerate(sorted(rows)):
        page, tile = divmod(n, PER_PAGE)
        if tile == 0:
            if page_img is not None:
                page_img.save(thumbs / f"{etype}_{page - 1}.png", optimize=True)
            page_img = Image.new("RGB", (PAGE, PAGE), CARD)
        page_img.paste(with_gutter(make(image)), tile_origin(tile))
        if etype == "weapon":
            index.append(f"{etype}\tnative_hash32\t0x{key:08X}\t{page}\t{tile}")
        else:
            index.append(f"{etype}\tspawn_key64\t0x{key:016X}\t{page}\t{tile}")
    if page_img is not None:
        page_img.save(thumbs / f"{etype}_{(len(rows) - 1) // PER_PAGE}.png", optimize=True)
    return index


def fetch_index(cache: pathlib.Path, dictionary: dict, delay: float = 0.3) -> None:
    """--fetch: save the site's model lists and only the thumbnails the atlas can use (models the dictionary knows,
    player models excluded, every weapon model). Only https://six.mics.dev/explorer/ is contacted (robots.txt allows
    it); every thumbnail must decode as an image or it is not kept. Files already in the cache are not loaded again."""
    import time
    import urllib.request

    def get(rel: str, limit: int) -> bytes:
        req = urllib.request.Request(INDEX_BASE + rel, headers={"User-Agent": "VINCOHook-atlas/1.0 (personal, local use)"})
        with urllib.request.urlopen(req, timeout=60) as resp:
            data = resp.read(limit + 1)
        if len(data) > limit:
            raise ValueError(f"{rel}: larger than {limit} bytes")
        time.sleep(delay)
        return data

    (cache / "data").mkdir(parents=True, exist_ok=True)
    (cache / "thumbs").mkdir(parents=True, exist_ok=True)
    wanted = []
    for section in INDEX_FILES:
        target = cache / "data" / f"{section}.json"
        if not target.is_file():
            target.write_bytes(get(f"data/{section}.json", 16 << 20))
        for model in load_index(cache, section):
            name = (model.get("name") or "").lower()
            if not name or not (hash_matches(name, model.get("hashHex", ""))
                                or section == "vehicles" and hash_matches(name + "_mid", model.get("hashHex", ""))):
                continue
            key = model_names.spawn_key(name)
            if section == "characters":
                types = PED_GROUPS.get(model.get("sub"), ()) + (("ped",) if model.get("sub") == "Animals" else ())
                ok = any((t, key) in dictionary for t in types) and not PLAYER_MODELS.match(name)
            elif section == "vehicles":
                ok = ("vehicle", key) in dictionary
            elif section == "props":
                ok = ("object", key) in dictionary
            else:
                ok = model.get("sub") in ("Weapons", "Gear & sports")
            thumb = model.get("thumb") or ""
            if ok and THUMB_PATH.fullmatch(thumb) and name in thumb.lower():
                wanted.append(thumb)
    # Street people: the entry's name is "<hash>_<look>", so it only qualifies through a dictionary name whose JOAAT is
    # that hash (street_bridge); look 0 only, and only for player-free ped names.
    bridge, taken = street_bridge(dictionary), set()
    street = [m for m in load_index(cache, "characters") if m.get("sub") == "Street people"]
    for model in sorted(street, key=street_order):
        try:
            hit = bridge.get(int(str(model.get("hashHex", "")), 16))
        except ValueError:
            continue
        thumb = model.get("thumb") or ""
        if (hit and hit[0] not in taken and not PLAYER_MODELS.match(hit[0])
                and THUMB_PATH.fullmatch(thumb)
                and (model.get("name") or "").lower() in thumb.lower()):
            taken.add(hit[0])
            wanted.append(thumb)
    loaded = failed = 0
    for thumb in sorted(set(wanted)):
        target = cache / "thumbs" / thumb_file(thumb)
        if target.is_file():
            continue
        try:
            data = get(thumb, 4 << 20)
            tmp = target.with_suffix(".part")
            tmp.write_bytes(data)
            with Image.open(tmp) as img:
                img.verify()
            tmp.replace(target)
            loaded += 1
        except Exception as exc:  # a missing or broken picture only costs that tile
            failed += 1
            print(f"  fetch failed: {thumb}: {exc}", file=sys.stderr)
            target.with_suffix(".part").unlink(missing_ok=True)
    print(f"Fetch: {len(set(wanted))} thumbnails wanted, {loaded} loaded, {failed} failed, cache {cache}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--archive", type=pathlib.Path, help="gta6.house crawler archive folder: vehicles")
    ap.add_argument("--explorer", type=pathlib.Path,
                    help="six.mics.dev crawler cache folder: animals, story characters, props, weapons")
    ap.add_argument("--index", type=pathlib.Path,
                    help="cache folder with the site's own model lists (six.mics.dev explorer/data/*.json) and their "
                         "thumbnails: completes animals, story characters, weapons and (with --archive) vehicles")
    ap.add_argument("--fetch", action="store_true", help="load the missing lists and thumbnails into --index first")
    ap.add_argument("--vehicle-photos", action="store_true",
                    help="with --index: prefer the gta6.house pictures over the site's renders for vehicles")
    ap.add_argument("--vidata", type=pathlib.Path,
                    help="ragetools/vi-data folder: weapons.json links each weapon to its model (pictures for melee, "
                         "sports, tools and the stun gun)")
    ap.add_argument("--clothing-map", type=pathlib.Path,
                    help="reviewed table 'item_hash<TAB>picture' (picture relative to the table): clothing tiles; "
                         "needs VINCO_Clothing.tsv (--clothing-list)")
    ap.add_argument("--clothing-list", type=pathlib.Path, default=HERE.parent / "VINCO_Clothing.tsv")
    ap.add_argument("--weapons", type=pathlib.Path, default=HERE.parent / "menu", help="the menu's source folder: the types of weapons")
    ap.add_argument("--ref", type=pathlib.Path, default=REF)
    ap.add_argument("--names", type=pathlib.Path, default=HERE.parent / "VINCO_ModelNames.tsv")
    ap.add_argument("--out", type=pathlib.Path, required=True, help="folder for VINCO_Thumbs.tsv and thumbs/")
    ap.add_argument("--allow-empty", action="store_true", help="a type for which nothing is found loses its rows and pages (else nothing is written)")
    args = ap.parse_args()
    if not args.archive and not args.explorer and not args.clothing_map:
        ap.error("give --archive (vehicles), --explorer (animals, story characters, props, weapons) and/or "
                 "--clothing-map (clothing)")
    if args.fetch and not args.index:
        ap.error("--fetch needs --index <cache folder>")

    dictionary = load_dictionary(args.names)
    if args.fetch:
        fetch_index(args.index, dictionary)
    built = {}
    if args.archive:
        photos, left_out = vehicle_rows(args.archive, args.ref)
        if args.index:
            # The site's renders are uniform cut-outs; the gta6.house pictures are partly in-game screenshots with HUD.
            # Renders first, photos for the rest (--vehicle-photos: the other way round).
            if args.vehicle_photos:
                renders, render_left = index_vehicle_rows(args.index, dictionary, {key for _, _, key, _ in photos})
                rows = photos + renders
            else:
                renders, render_left = index_vehicle_rows(args.index, dictionary, set())
                have = {key for _, _, key, _ in renders}
                rows = renders + [row for row in photos if row[2] not in have]
            left_out.update({f"{reason} (index)": models for reason, models in render_left.items()})
        else:
            rows = photos
        built["vehicle"] = rows, left_out
    if args.explorer:
        built["animal"] = explorer_ped_rows(args.explorer, args.index, dictionary, "animal")
        built["ped"] = explorer_ped_rows(args.explorer, args.index, dictionary, "ped")
        crawled, left_out = object_rows(args.explorer, dictionary)
        if args.index:
            more, more_left = index_object_rows(args.index, dictionary, {key for _, _, key, _ in crawled})
            crawled += more
            left_out.update({f"{reason} (index)": n for reason, n in more_left.items()})
        built["object"] = crawled, left_out
        built["weapon"] = weapon_rows(args.explorer, args.weapons, args.index, args.vidata)

    if args.clothing_map:
        built["clothing"] = clothing_rows(args.clothing_map, args.clothing_list)

    index_path = args.out / "VINCO_Thumbs.tsv"
    kept, had = [], collections.Counter()
    if index_path.exists():
        for line in index_path.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#") and line.split("\t")[0] not in built:
                kept.append(line)
            elif line and not line.startswith("#"):
                had[line.split("\t")[0]] += 1
    index = INDEX_HEADER + kept
    thumbs = args.out / "thumbs"
    # A type is written anew as a whole: its old pages go first. With a wrong path nothing is found, and that would take every picture
    # of the type out of the library. So nothing at all is written then.
    lost = [f"{etype} ({had[etype]} rows, {len(list(thumbs.glob(f'{etype}_*.png')))} pages)" for etype, (rows, _) in built.items()
            if not rows and (had[etype] or any(thumbs.glob(f"{etype}_*.png")))]
    if lost and not args.allow_empty:
        print("build_thumb_atlas: nothing found for " + ", ".join(lost) + f" in {args.out}: a wrong path? Nothing was written. "
              "--allow-empty takes these types out of the library on purpose.", file=sys.stderr)
        return 2
    for etype, (rows, left_out) in built.items():
        index += write_pages(etype, rows, thumbs)
        pages = (len(rows) + PER_PAGE - 1) // PER_PAGE
        print(f"Atlas {etype}: {len(rows)} on {pages} page(s) in {thumbs}")
        for reason, models in sorted(left_out.items()):
            print(f"  left out, {reason} ({len(models)}): {', '.join(sorted(models))}", file=sys.stderr)
    index_path.write_text("\n".join(index) + "\n", encoding="utf-8", newline="\n")
    print(f"Index {index_path}: {len(index) - len(INDEX_HEADER)} rows")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
