"""Finds a native of the game and shows how a Lua mod calls it; makes the file that code editors read.

    python -I tools/natives.py find entity coords      natives whose name has all these words, each with the call as it stands in Lua,
                                                        its answer, how sure the name is, and up to three places in our own mods
    python -I tools/natives.py find --id 0x6C660BB25792A0F9      the same by number
    python -I tools/natives.py stubs [--check]          writes examples/vinco-api.lua (--check: is it up to date?)
    python -I tools/natives.py self-test                do the finding and the reading of the rows do what they promise?

The database has no names for arguments, only their kinds. Exit code 1: nothing found, or not up to date.
"""
import argparse
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import lua_api  # noqa: E402
import lua_docs  # noqa: E402
import native_lists  # noqa: E402
import shared  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
STUBS, MODS, MOST = "examples/vinco-api.lua", "mods-builtin/scripts", 40
WORDS = {"int": "integer", "uint": "hash", "float": "number", "bool": "bool", "any": "any", "entity": "entity", "vector3": "vector", "uint64": "integer"}
# Natives that want an address, and the function of vh that calls them or does the same for a mod (menu/lua/*.cpp, menu/platform_pages.inc).
MADE, CLOSE = "what your mod has made", "around the player"
INSTEAD = {**{f"{space}::DELETE_{what}": ("vh.delete(entity)", MADE) for space, what in (("ENTITY", "ENTITY"), ("PED", "PED"), ("VEHICLE", "VEHICLE"), ("OBJECT", "OBJECT"))},
           **{f"ENTITY::SET_{what}_AS_NO_LONGER_NEEDED": ("vh.release(entity)", MADE) for what in ("ENTITY", "PED", "VEHICLE", "OBJECT")},
           "WEAPON::GET_CURRENT_PED_WEAPON": ("vh.weapon(ped)", ""), "PED::GET_PED_LAST_DAMAGE_BONE": ("vh.hit_bone(ped)", ""),
           "PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING": ("vh.road_near(vector)", ""), "PATHFIND::GET_STREET_NAME_AT_COORD": ("vh.street(vector)", ""),
           "AUDIO::PLAY_PED_AMBIENT_SPEECH_NATIVE": ("vh.say(ped, line)", ""), "GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD": ("vh.world_to_screen(x, y, z)", ""),
           "PED::GET_PED_NEARBY_PEDS": ("vh.nearby_people()", CLOSE), "PED::GET_PED_NEARBY_VEHICLES": ("vh.nearby_vehicles()", CLOSE),
           "HUD::REMOVE_BLIP": ("vh.marker_remove(id)", MADE)}
ANY = "any: nobody has written down what belongs there. Often it is an address, and a native that wants one cannot be called from Lua"
SURE = [("verified", "tried in the game"), ("ours-seen", "a name of ours, seen in the game"), ("ours-unconfirmed", "a name of ours: read in the game's code, not tried"),
        ("corroborated", "follows from the game's code"), ("inferred", "follows from the game's code"),
        ("guide-order-conflict", "its place in the game's code speaks against this name: do not rely on it"),
        ("unnamed", "nobody knows its name"), ("", "named by somebody else, not checked")]


def sure(native): return next(i for i, (start, _) in enumerate(SURE) if native.confidence.startswith(start))
def takes(native): return [WORDS[p] for p in native.params]
def gives(native): return "integer" if native.ret == "any" else WORDS.get(native.ret, "nothing" if not native.ret else f"integer (the first of {native_lists.raw_cells(native.ret)} cells)")
def call(native): return f"vh.native({', '.join([chr(34) + native.full + chr(34), *takes(native)])}) -> {gives(native)}"


def how(native):
    """What an author has to know to call it: the call itself, or what to take instead."""
    if native.full in INSTEAD:
        function, where = INSTEAD[native.full]
        return [f"not from Lua: it wants an address. Take {function}" + (f", for {where}" if where == MADE else f", {where}" if where else "")]
    return [call(native), *([ANY] if "any" in native.params else [])]


def find(data, words=(), number=None):
    """The natives of today and the old names that fit, the surest first."""
    every = [*data.today, *data.old]
    if number is not None:
        return [n for n in every if n.id == number]
    return sorted((n for n in every if all(w.lower() in n.full.lower() for w in words)), key=lambda n: (bool(n.now), sure(n), n.full))


def places(root, name, most=3):
    """Lines of our own mods that name this native: up to `most`, each from another file as long as there are enough."""
    found = []
    for file in sorted((root / MODS).rglob("*.lua")):
        if file.name != "test.lua":
            hits = [(i, line.strip()) for i, line in enumerate(file.read_text(encoding="utf-8").splitlines(), 1) if f'"{name}"' in line]
            found += [(nth, file.relative_to(root).as_posix(), i, line) for nth, (i, line) in enumerate(hits)]
    return [f"{file}:{i}: {line[:160]}" for _, file, i, line in sorted(found, key=lambda hit: hit[0])[:most]]


def show(data, natives, root=ROOT):
    ending = {n.full for n in data.today if n.deny}
    for n in natives[:MOST]:
        if n.now:
            print(f"{n.full}\n  an old name, it still works. Today: {n.now}")
            continue
        print(f"{n.full}   0x{n.id:016X}   {n.confidence}: {SURE[sure(n)][1]}")
        for line in ["not for Lua mods: it ends the game on purpose"] if n.full in ending else how(n):
            print("  " + line)
        for place in places(root, n.full):
            print("  " + place)
    if len(natives) > MOST:
        print(f"... and {len(natives) - MOST} more: add a word")
    return 0 if natives else (print("no native has all of that in its name"), 1)[1]


# ---- the file for editors -----------------------------------------------------------------------------------------------------
# The words of the rows of menu/lua/*.cpp and what the host takes and gives for them. Every word has to be here: one that is not stops
# stubs, so that no answer goes missing and no kind is guessed. A word that means something else in one function stands in OWN.
TEXT = "string|number"  # where the host wants a text to show or a name of the mod's own, a number is good, too
KINDS = {"fn": "function", "ticket": "integer", "on_use": "function", "ms": "integer", "vector": "vinco.Vector", "page": "vinco.Page", "on": "boolean?", "bool": "boolean?",
         "tell": "boolean", "any": "boolean", "options": "table", "list": "vinco.Setting[]", "steps": "string[]", "lights": "vinco.Light[]", "camera": "vinco.Camera?", "ride": "vinco.Ride", "true": "true", "from": "vinco.Vector", "to": "vinco.Vector", "places": "vinco.Place[]", "value": "any", "default": "any", "...": "any", "model": "integer",
         "dictionary": "string", "clip": "string", "blend": "number", "code": "integer", "id": "integer", "hash": "integer", "key": TEXT, "line": "string|integer", "group": "string",
         "seconds": "number", "changed": "fun(id: string, value: any)", "at": "integer", "style": "string|integer",
         **dict.fromkeys("title label text body unit start caption".split(), TEXT),
         **dict.fromkeys("name tab row key_name icon path event kind".split(), "string"),
         **dict.fromkeys("x y z w h vx vy vz sx sy size angle opacity heading radius low high step ahead alpha reach".split(), "number"),
         "why": "string|table", "who": "string", "what": "string", "sum": "integer",
         **dict.fromkeys("amount count n max most flags part_id align take rgba plate within".split(), "integer"),
         **dict.fromkeys("entity ped towards".split(), "vinco.Entity?")}
OWN = {("horn", "how"): "|".join(f'"{w}"' for w in "short twice long".split()), ("native", "name"): "vinco.Native|string", ("settings", "options"): "vinco.Settings", ("bundle", "options"): "vinco.Bundle", ("ledger", "options"): "vinco.LedgerQuestion", ("ray", "options"): "vinco.RayOptions", ("model_size", "key"): "integer", ("camera_path", "steps"): "integer", ("ledger_note", "name"): '"tied"|"unexplained"',
       ("allowed", "group"): "|".join(f'"{w}"' for w in "look police world natives spawn bag cash files menu".split()), ("wear_uniform", "job"): "|".join(f'"{w}"' for w in "police tactical military fire ranger guard".split()), ("model_name", "key"): "integer?", ("page:key", "key"): "string",
       ("page:set", "row"): "integer", ("page:set", "value"): "boolean|number?", ("page:slider", "value"): "number", ("meter", "value"): "number", ("row", "value"): "boolean|integer",
       ("shown", "value"): "|".join(f'"{w}"' for w in "speed fuel belt speed_limit money stars ammunition weather time street turn health stamina values".split()),
       **{(name, "id"): TEXT for name in "page:key task_line meter phone_remove phone_badge phone_open".split()}}
ANSWERS = {**dict.fromkeys(["text", "text a.b", "text a.b.c", "message", "name", "kind", "why"], "string"), **dict.fromkeys(["bool", "true", "false", "ok"], "boolean"),
           **dict.fromkeys(["id", "count", "integer", "hash", "dollars", "key", "row number", "integer ms", "number", "natives called", "frames", "missed"], "integer"),
           **dict.fromkeys(["sx", "sy", "height", "heading", "ms with fractions", "ms waited"], "number"), **dict.fromkeys(["road", "crossing", "area", "region"], "string?"),
           **dict.fromkeys(["value", "default", "what the native gives"], "any"), "state": "boolean|integer?", "nil": "nil",
           "entity": "vinco.Entity", "ticket": "integer", "page": "vinco.Page", "vector": "vinco.Vector", "table id -> value": "table<string, any>", "list": "table[]",
           "sums": "vinco.Sums", "list of entities": "vinco.Entity[]", "list of texts": "string[]", "list of part ids": "integer[]", "list of hashes": "integer[]"}
FIELDS = {**dict.fromkeys("size opacity design pieces known number hash day n".split(), "integer"), "warm": "number", **dict.fromkeys("jacket mask heard matched older asked on".split(), "boolean"),
          **dict.fromkeys("say name kind from".split(), "string"), "uniform": "string?", "group": "string?", "about": "string?", "weapon": "table?", "next": "integer?", "next_name": "string?", "part": "number?", **dict.fromkeys("xywhz", "number"), **dict.fromkeys("pitch yaw lens turned_pitch turned_yaw nx ny nz far".split(), "number"), "shown": "boolean", "done": "boolean", "at": "integer", "total": "integer", "times": "integer[]", "places": "vinco.PathPlace[]", "entity": "vinco.Entity?",
          "running": "fun(id: string): boolean", "switch": "fun(id: string, on: boolean)", "page": "vinco.Page"}  # of a table that is an answer
CLASSES = """---A person, a vehicle or a thing of the game. nil stands for nobody. Compare with ==, use tostring(entity) as the key of a table.
---@class vinco.Entity: userdata

---@class vinco.Vector
---@field x number
---@field y number
---@field z number

---One entry of page:settings: options makes a choice, else min a slider, else it is a switch.
---@class vinco.Setting
---@field id string
---@field label string|number
---@field section? string|number
---@field help? string|number
---@field default? boolean|number
---@field was? any
---@field options? string[]
---@field min? number
---@field max? number
---@field step? number
---@field unit? string|number

---One entry of vh.settings. Without an id it is a heading; options makes a choice, min a number, neither of them a switch.
---@class vinco.SettingsEntry
---@field id? string
---@field label string|number
---@field type? "switch"|"number"|"choice"|"text"|"key"|"colour"|"section"
---@field help? string|number
---@field default? any
---@field when? string|{[1]: string, [2]: any}|fun(cfg: table<string, any>): boolean?
---@field min? number
---@field max? number
---@field step? number
---@field unit? string|number
---@field options? (string|number|{[1]: string|number, [2]: string|number})[]
---@field most? integer
---@field press? fun()

---@class vinco.Settings
---@field title? string
---@field rows? fun(page: vinco.Page, cfg: table<string, any>)
---@field changed? fun(id: string, value: any, cfg: table<string, any>)
---@field [integer] vinco.SettingsEntry

---A heading {area = "..."} or a part, whose code stands in parts/<id>/main.lua.
---@class vinco.BundlePart
---@field area? string
---@field id? string
---@field name? string
---@field on? boolean
---@field about? string

---@class vinco.Bundle
---@field title? string
---@field top? fun(page: vinco.Page)
---@field changed? fun(id: string, on: boolean)
---@field [integer] vinco.BundlePart

---@class vinco.LedgerQuestion
---@field since? number
---@field to? number
---@field from? string
---@field pot? "cash"|"bank"|"tied"|"unexplained"
---@field who? "jason"|"lucia"
---@field max? integer

---A place of vh.map_places. icon: a symbol as in vh.draw_icon; group: the word in the legend; note: a short line on the card; inside: you can walk in.
---@class vinco.Place
---@field name string
---@field x number
---@field y number
---@field icon? string
---@field colour? "red"|"green"|"light_blue"|"yellow"|"gold"|"orange"|"purple"|"pink"|"white"|"grey"
---@field group? string
---@field note? string
---@field inside? boolean

---A light of vh.hold_lights: colours 0 to 255, range 0 to 60 m, intensity 0 to 100,000.
---@class vinco.Light
---@field x number
---@field y number
---@field z number
---@field r? number
---@field g? number
---@field b? number
---@field range? number
---@field intensity? number

---The camera of vh.hold_camera. pitch and yaw in radians, lens in degrees, reach in metres round middle, speed in metres a second.
---@class vinco.Camera
---@field x number
---@field y number
---@field z number
---@field pitch? number
---@field yaw? number
---@field lens? number
---@field middle? vinco.Vector
---@field reach? number
---@field speed? number
---@field move? boolean
---@field turn? boolean
---@field jump? boolean

---A point of a camera ride: lens in degrees, world the pace of the world (0.1 to 1), ms the time to the next point.
---@class vinco.RidePoint
---@field x number
---@field y number
---@field z number
---@field pitch? number
---@field yaw? number
---@field lens? number
---@field world? number
---@field ms? number

---Where the camera of a ride is after ms.
---@class vinco.PathPlace
---@field x number
---@field y number
---@field z number
---@field ms integer

---What vh.play_camera and vh.camera_path take.
---@class vinco.Ride
---@field points vinco.RidePoint[]
---@field soft? boolean
---@field even? boolean
---@field hand? number
---@field bars? number
---@field quiet? boolean
---@field from? integer
---@field wait? integer

---@class vinco.RayOptions
---@field ignore? vinco.Entity
---@field what? string "all", or "world", "things" and "vehicles" with a + between

---@class vinco.Sums
---@field cash integer
---@field bank integer
---@field tied integer
---@field unexplained integer
---@field count integer
---@field waits integer

---@class vinco.Page
local page = {}

---@class vinco.Api
---@field mod {folder: string, name: string, version: string, author: string}
---@field part? {id: string, bundle: string, running: function, switch: function}
"""


def split(text, at=","):
    """The parts between the commas (or another sign) that stand in no bracket."""
    parts, depth, begin = [], 0, 0
    for i, c in enumerate(text):
        depth += (c in "[{(") - (c in "]})")
        if not depth and i >= begin and text.startswith(at, i):
            parts.append(text[begin:i].strip())
            begin = i + len(at)
    return [p for p in [*parts, text[begin:].strip()] if p]


def look_up(table, word):
    if word not in table:
        name = next(name for name, one in globals().items() if one is table)
        raise native_lists.Fault(f'a row of menu/lua/*.cpp has the word "{word}": tell {name} in tools/natives.py which type that is')
    return table[word]


def one_of(kinds):
    """The union of kinds as the language server writes it: "string", "string?", "string|integer|nil"."""
    every = [k for kind in kinds for k in (*split(kind.removesuffix("?"), "|"), *(["nil"] if kind.endswith("?") else []))]
    if "any" in every:
        return "any"
    solid = list(dict.fromkeys(k for k in every if k != "nil" and not (k == "integer" and "number" in every)))
    return "|".join(solid) + ("" if "nil" not in every else "?" if len(solid) == 1 else "|nil")


def parameters(text, function=""):
    """[(name, type, may be left out)] of the arguments of a row."""
    out, parts = [], []
    for part in split(text):
        free = part.startswith("[")
        while part.startswith("["):  # [a, b, [c]]: all three may be left out
            inner = split(part[1:-1])
            parts += [(p, True) for p in inner[:-1]]
            part = inner[-1]
        parts.append((part, free))
    for part, free in parts:
        words = split(re.sub(r" = .*", "", part), " or ")  # "hash or name": one argument, either of both
        plain = ["options" if w[0] == "{" else "name" if w[0] == '"' else w if w == "..." else re.sub(r"\W+", "_", w) for w in words if w != "nil"]
        kinds = [OWN.get((function, w)) or look_up(KINDS, w) for w in plain]
        name = plain[0]
        while name in [p[0] for p in out]:
            name += "2"
        out.append((name, one_of(kinds), free or "nil" in words))
    return out


def shape(text):
    """The type of a table that is an answer: "{a, b}" -> "{a: integer, b?: string}"."""
    fields = [(name, look_up(FIELDS, name)) for name in split(text[1:-1])]
    return "{" + ", ".join(f"{name}{'?' if kind.endswith('?') else ''}: {kind.removesuffix('?')}" for name, kind in fields) + "}"


def answer(word):
    if word[0] == '"':
        return word
    of = word.removeprefix("list of ")
    return shape(of) + ("[]" if of != word else "") if of[0] == "{" else look_up(ANSWERS, word)


def returns(text):
    """The @return lines of a row's answer: one for each value it can give. "a; or b, c": two ways to answer, and the second value of
    the first way is nil. "a, b or nil": two values. "three texts": three."""
    if text == "nothing":
        return []
    ways = [split(re.sub(r"^or ", "", re.sub(r"\bthree (\w+)s\b", r"\1, \1, \1", way))) for way in split(text, ";")]
    out = []
    for i in range(max(map(len, ways))):
        words = [split(way[i], " or ") if i < len(way) else ["nil"] for way in ways]
        said = " or ".join(dict.fromkeys(w for some in words for w in some))
        out.append(f"---@return {one_of([answer(w) for some in words for w in some])} # {said}")
    return out


def stubs(entries, data):
    named = [n for n in data.today if n.confidence != "unnamed" and "::_0x" not in n.full and not n.deny]
    out = ["---@meta",
           "-- The functions of VINCØ for Lua mods and the natives of the game, for code editors with the Lua language server.",
           "-- Made by tools/natives.py stubs: do not edit, and do not copy it into a mod. How to use it: examples/README.md.",
           f"-- The names and kinds of the natives: {native_lists.CREDIT};",
           "-- changed: put into this form, some kinds corrected, without unnamed ones and those that end the game. The rest of this file is",
           "-- by BattleOnTheRock (VINCØ), under the same licence.", "", CLASSES.rstrip(), "vh = {}",
           "---The same table under its long name.", "vinco = vh", ""]
    out += [f"vh.{table} = {{}}" for table in dict.fromkeys(e.name.split(".")[0] for e in entries if "." in e.name)]
    chapter, told, source = "", lua_docs.descriptions((ROOT / lua_docs.GUIDE).read_text(encoding="utf-8")), lua_docs.read_source((ROOT / lua_docs.SOURCE).read_text(encoding="utf-8"))[0]
    for e in entries:
        if e.chapter != chapter:
            chapter = e.chapter
            out += ["", f"-- {chapter}"]
        given = parameters(e.arguments, e.name)
        out += ["", f"---{e.full}({e.arguments}) -> {e.answer}" + (f"  \n---needs `permissions = {e.permission}`" if e.permission else "")]
        if e.full in told:
            out.append("---\n---" + re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", told[e.full]).replace("\\|", "|"))
        if e.full in source:
            out += ["---", *(f"---{error}  " for error in source[e.full].errors), f"---Since interface {source[e.full].since}."]
        out += [f"---@param {n}{'?' if free and n != '...' else ''} {k}" for n, k, free in given]
        out += returns(e.answer)
        out.append(f"function {e.full} ({', '.join(n for n, _, _ in given)}) end".replace(" (", "("))
    out += ["", "---What vh.native takes first. Behind the name: the kinds of its arguments and its answer, or the function of vh to take instead.", f"---{ANY}.", "---@alias vinco.Native"]
    out += [f"---| '\"{n.full}\"' # " + (f"not from Lua, take {INSTEAD[n.full][0]}" if n.full in INSTEAD else f"({', '.join(takes(n))}) -> {gives(n)}") for n in sorted(named, key=lambda n: n.full)]
    return "\n".join(out) + "\n"


def stops(read, text):
    try:
        read(text)
    except native_lists.Fault as fault:
        return "gizmo" in str(fault)
    return False


def self_test(data):
    entries, _ = lua_api.read_api(ROOT)
    text, coords = stubs(entries, data), next(n for n in data.today if n.full == "ENTITY::GET_ENTITY_COORDS")
    old = data.old[0]
    cases = {
        "all words, in any order": coords in find(data, ["coords", "ENTITY"]) and coords not in find(data, ["coords", "nosuchword"]),
        "by number": find(data, number=coords.id)[0] is coords,
        "the call as it stands in Lua": call(coords) == 'vh.native("ENTITY::GET_ENTITY_COORDS", entity, bool) -> vector',
        "one that wants an address: what to take instead": how(find(data, number=0x42E65B68B32C7387)[0]) == ["not from Lua: it wants an address. Take vh.delete(entity), for what your mod has made"],
        "each of those is in the database, takes an any, and its function is there": all(
            any(n.full == name and "any" in n.params for n in data.today) and function.split("(")[0] in {e.full for e in entries} for name, (function, _) in INSTEAD.items()),
        "an argument nobody knows is no integer": all("any" in takes(n) and "integer" not in how(n)[0].split(") -> ")[0] and how(n)[1:] == [ANY] for n in find(data, ["SET_STREAMED_TXD_AS_NO_LONGER_NEEDED"])),
        "nothing is said of an address where every kind is known": how(coords) == [call(coords)],
        "an old name knows the one of today": old.now in {n.full for n in find(data, [old.name]) + data.today},
        "places in our own mods": 1 <= len(places(ROOT, coords.full)) <= 3 and all(re.match(MODS + r"/[^:]+\.lua:\d+: ", p) for p in places(ROOT, coords.full)),
        "arguments: kinds, optional ones, tables": parameters("n, [{left, mid}]") == [("n", "integer", False), ("options", "table", True)]
        and parameters('vector, [style = "waypoint"]') == [("vector", "vinco.Vector", False), ("style", "string|integer", True)]
        and [p[0::2] for p in parameters("id, [label, value, [icon = 1]]")] == [("id", False), ("label", True), ("value", True), ("icon", True)]
        and parameters("fn or nil") == [("fn", "function", True)] and parameters("text or {kind, title}") == [("text", "string|number|table", False)],
        "arguments: one that can be several things, one that means something else here": parameters("hash or name") == [("hash", "integer|string", False)]
        and parameters("id, name or hash or nil") == [("id", "integer", False), ("name", "string|integer", True)] and parameters("id", "meter") == [("id", "string|number", False)]
        and parameters('name or "*", fn') == [("name", "string", False), ("fn", "function", False)],
        "answers: one, none, two": returns("nothing") == [] and returns("entity or nil") == ["---@return vinco.Entity? # entity or nil"]
        and returns("ok, message") == ["---@return boolean # ok", "---@return string # message"],
        "answers: another number of them on the other way": returns("true; or false, why") == ["---@return boolean # true or false", "---@return string? # nil or why"]
        and [r.split()[1] for r in returns("false; or true, number, name or nil")] == ["boolean", "integer?", "string?"]
        and [r.split()[1] for r in returns("value; or nil, why")] == ["any", "string?"] and [r.split()[1] for r in returns("name, kind; or nil")] == ["string?", "string?"],
        "answers: several of a kind, lists, tables": [r.split()[1] for r in returns("three texts")] == ["string"] * 3 and returns("list of hashes or nil")[0].startswith("---@return integer[]? #")
        and returns("list of {name, heard}")[0].startswith("---@return {name: string, heard: boolean}[] #") and returns("{warm, uniform} or nil")[0].startswith("---@return {warm: number, uniform?: string}? #"),
        "a word it does not know stops it": all(stops(*row) for row in ((parameters, "gizmo"), (returns, "gizmo"), (returns, "id, gizmo or nil"), (returns, "{gizmo}"))),
        "every function stands in the file": all(f"function {e.full}(" in text for e in entries),
        "natives without a name and those that end the game do not": "::_0x" not in text and "VI_CRASH_NOW" not in text and text.count("---| '\"") > 2000,
        "the notice of the database": native_lists.CREDIT in text[:1500],
    }
    for what, fine in cases.items():
        print(f"{'pass' if fine else 'FAIL'}  {what}")
    print(f"natives self-test: {'PASS' if all(cases.values()) else 'FAIL'} ({len(cases)} cases)")
    return 0 if all(cases.values()) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parts = parser.add_subparsers(dest="what", required=True)
    finder, maker = parts.add_parser("find"), parts.add_parser("stubs")
    parts.add_parser("self-test")
    finder.add_argument("words", nargs="*")
    finder.add_argument("--id", type=lambda text: int(text, 16))
    maker.add_argument("--check", action="store_true")
    options = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    data = native_lists.read_natives(ROOT / "data")
    if options.what == "find":
        if not options.words and options.id is None:
            finder.error("words of the name, or --id")
        return show(data, find(data, options.words, options.id))
    if options.what == "self-test":
        return self_test(data)
    text = stubs(lua_api.read_api(ROOT)[0], data)
    if options.check:
        fine = (ROOT / STUBS).exists() and (ROOT / STUBS).read_text(encoding="utf-8") == text
        print(f"natives stubs: {'PASS' if fine else f'FAIL, {STUBS} is not up to date: python -I tools/natives.py stubs'}")
        return 0 if fine else 1
    print(f"{STUBS}: {'written' if shared.write_whole(ROOT / STUBS, text) else 'was up to date'}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except native_lists.Fault as fault:
        sys.exit(f"natives: {fault}")
