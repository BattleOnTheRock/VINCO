"""Makes studio/data/studio_parts.inc: which models the parts of weapons and vehicles are, where they sit, and what they hide.

    python tools/make_studio_parts.py --game-dir <folder with levels.rpf, data.rpf and packs.rpf> --build 1.0.2.1 [--range A-B] [--packs-range A-B] [--check]
    python tools/make_studio_parts.py --selftest

Run by us after every game update, never by a player, together with make_model_index.py (its reading of the archives is used here). Reads the archives
only and writes only the one file, and that only when everything fits. Nothing of the game's models or pictures goes into it: places, sizes, numbers.

What it reads, all of it stored open in the archives:
  packs.rpf   tables of records with their own description of every field: weapon items, their component tables with a condition per version, part
              items with their finish; and per vehicle its parts, their models, the bones they sit on and the bones they hide
  data.rpf    one table of finishes (eight colours per finish) and one of materials
  both        the models: page, sizes and name

For game build 1.0.2.1: --range 0x1008000000-0x11B4000000 --packs-range 0x8A00000-0xC500000
Exit code: 0 good, 1 something does not fit (nothing is written), 2 wrong usage.
"""
import argparse
import collections
import io
import multiprocessing
import pathlib
import re
import struct
import sys
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import make_model_index as index  # noqa: E402
from shared import joaat  # noqa: E402
from make_model_index import PAGE, START, SYSTEM, Archive, Refused  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[1]
U = struct.unpack_from

# ------------------------------------------------------------------------------------------------ the names of the game's fields: hashes, as they are stored
NAME = 0xACEC22BE                                       # every weapon record's own hash
WEAPON_ITEM, WEAPON, TABLE = 0xBC92474A, 0x454C2E3B, 0x5AD6772F
COMPONENT, PART_ITEM, FINISH = 0x85492DC3, 0xA5791C62, 0x6724161C
OF_WEAPON, OF_TABLE, SLOTS = 0xA99C100B, 0x20FA4150, 0xD566F590
SLOT, SLOT_KIND, OPTIONS, OPTION_COMPONENT, CONDITION = 0x5CCEFFC2, 0x4B621302, 0xC87176C1, 0xCAC8083D, 0x86C3D806
IS_FITTED, ALL_OF, ANY_OF, NOT = 0x38D9AD3A, 0xE6B9CF20, 0xFED5F24B, 0x53EB52D6
FITTED_ITEM = 0x285CCECA
BY_NAME, ITS_NAME, NAMED = 0xF91DF340, 0xEB6B8771, 0x037DB4F9  # a condition that is written once per weapon and used by its name
PART_SET, SET_OF, SET_ITEMS = 0x8D690CCF, 0xBA466B50, 0x8BE4F909
MODEL, STOCK_FINISH, HANGS_ON, EFFECTS = 0xE7CB9E1B, 0x72F5E33E, 0xD0D58799, 0xC897AF02  # HANGS_ON: the bone, 0 when the plug's own name says it
FINISH_SLOT, FINISH_TINT = 0xC763EDB4, 0x14B064C2
TINT_MATERIALS, TINT_COLOURS, TINT_PARAMETER, TINT_COLOUR, TINT_LAYER, TINT_ZONE = 0x4A1EBC36, 0xFC24D9C5, NAME, 0xF4E53011, 0x3DBCF2F4, 0xAADEB53E
TINT_FLOATS = 0x1652FCE8
BASE_COLOUR, ROUGHNESS, METALNESS = 0xF574261B, 0x83472381, 0x545A21F2
CAR_NAME, CAR_PART, CAR_COMPONENT, CAR_CHOICE, CAR_HIDE, CAR_TAG = 0xE6E17F14, 0x0CAEF606, 0x77F2B89E, 0x6191DDC2, 0x165ED3CD, 0xB21FA2E2
PLACE, CAR_COMPONENTS, CAR_EFFECTS = 0x37A6F9EF, 0x7E5D1612, 0x61E1E572
BONE, CAR_MODEL, HIDDEN = 0x079BABA7, 0x8605BF0E, 0x2B490AB7
CHOICES, CHOICE_DEFAULT, WITH, AND_WITH, TAKE, TAG = 0x99773916, 0x89F7B2C6, 0x3FFE5FBC, 0x295C3278, 0x58994E97, 0xC3AFD061
RECORDS = 0xB411FA7E
PRESETS, MATERIALS = 0x107, 0x103                       # the two tables of finishes

NONE = 0xFFFF
MOST_HIDDEN = 255


def key64(name):
    """The game's 64-bit key of a model: MurmurHash3 x64_128 of the small name with seed 0, the first half. studio/src/game_files.cpp has the same."""
    mask, data = (1 << 64) - 1, name.lower().encode()
    c1, c2, h1, h2 = 0x87C37B91114253D5, 0x4CF5AD432745937F, 0, 0
    turn = lambda x, r: ((x << r) | (x >> (64 - r))) & mask

    def mix(k):
        k ^= k >> 33
        k = k * 0xFF51AFD7ED558CCD & mask
        k ^= k >> 33
        k = k * 0xC4CEB9FE1A85EC53 & mask
        return k ^ (k >> 33)

    for i in range(len(data) // 16):
        k1, k2 = U("<QQ", data, i * 16)
        h1 ^= turn(k1 * c1 & mask, 31) * c2 & mask
        h1 = ((turn(h1, 27) + h2) * 5 + 0x52DCE729) & mask
        h2 ^= turn(k2 * c2 & mask, 33) * c1 & mask
        h2 = ((turn(h2, 31) + h1) * 5 + 0x38495AB5) & mask
    k1, k2 = U("<QQ", data[len(data) // 16 * 16:] + bytes(16))
    if len(data) % 16 > 8:
        h2 ^= turn(k2 * c2 & mask, 33) * c1 & mask
    if len(data) % 16:
        h1 ^= turn(k1 * c1 & mask, 31) * c2 & mask
    h1, h2 = h1 ^ len(data), h2 ^ len(data)
    h1 = (h1 + h2) & mask
    h2 = (h2 + h1) & mask
    h1, h2 = mix(h1), mix(h2)
    return (h1 + h2) & mask


# ------------------------------------------------------------------------------------------------ tables that describe themselves
class Records:
    """A resource of records. Two packings carry the same: "PSIN" (data, then its description) and the one that begins with a head at 0x10 ("0DRP").
    A field: (hash, offset, type, number of the field that describes the elements, hash of the structure)."""

    def __init__(self, data):
        self.data, self.structures, self.blocks = data, {}, []
        if data[:4] == b"PSIN":
            self._stream()
        elif data[0x10:0x14] == b"0DRP":
            self._head()
        else:
            raise Refused("no records")
        self.packed = data[:4] == b"PSIN"

    def _fields(self, data, at, count):
        return [U("<IIHHI", data, at + i * 16) for i in range(count)]

    def _stream(self):
        size = int.from_bytes(self.data[4:8], "big")
        if self.data[size:size + 4] != b"LSCH":
            raise Refused("records without their description")
        schema = self.data[size:size + int.from_bytes(self.data[size + 4:size + 8], "big")]
        heads, at = [], 8
        while at + 32 <= len(schema) and U("<I", schema, at + 16)[0] == 0xAAAAAAAA:
            h, _, _, _, _, _, bytes_, _, count = U("<7IHH", schema, at)
            heads.append((h, bytes_, count))
            at += 32
        for h, bytes_, count in heads:
            self.structures[h] = (bytes_, self._fields(schema, at, count))
            at += count * 16
        at = 8
        while True:
            kind, length = U("<II", self.data, at)
            self.blocks.append([kind, length, 0])
            if self.data[at + 8:at + 12] != b"\xaa" * 4:
                at += 8
                break
            at += 16
        at = (at + 15) & ~15
        for b in self.blocks:
            b[2] = at
            at = (at + b[1] + 15) & ~15

    def _head(self):
        d = self.data
        _, structures, blocks, _ = U("<4H", d, 0x48)
        table, places = U("<Q", d, 0x28)[0] - SYSTEM, U("<Q", d, 0x38)[0] - SYSTEM
        for i in range(structures):
            h, _, _, _, fields, bytes_, _, count = U("<IIIIQIHH", d, table + i * 32)
            self.structures[h] = (bytes_, self._fields(d, fields - SYSTEM, count) if count else [])
        for i in range(blocks):
            kind, length, place = U("<IIQ", d, places + i * 16)
            self.blocks.append([kind, length, place - SYSTEM])

    def size(self, field):
        kind = field[2] & 0xFF
        if kind == 0x05:
            return self.structures[field[4]][0] if field[4] in self.structures else 0
        return {0x07: 8, 0x4F: 8, 0x12: 2, 0x13: 2, 0x63: 2, 0x01: 1, 0x10: 1, 0x11: 1, 0x4A: 4, 0x62: 4, 0x4D: 4, 0x21: 4, 0x14: 4, 0x15: 4, 0x65: 16}.get(kind, 16)

    def follow(self, pointer):
        """A pointer: the number of a block from 1 on in the low 20 bits, the offset above them."""
        number = pointer & 0xFFFFF
        return (self.blocks[number - 1], self.blocks[number - 1][2] + (pointer >> 20)) if pointer and number <= len(self.blocks) else None

    def value(self, at, field, fields, depth):
        kind, d = field[2] & 0xFF, self.data
        if kind in (0x4A, 0x62, 0x4D, 0x14, 0x15):
            return U("<I", d, at)[0]
        if kind == 0x4F:
            return U("<Q", d, at)[0]
        if kind == 0x21:
            return U("<f", d, at)[0]
        if kind in (0x12, 0x13, 0x63):
            return U("<H", d, at)[0]
        if kind in (0x01, 0x10, 0x11):
            return d[at]
        if kind == 0x05:
            return self.record(at, field[4], depth + 1)
        if kind == 0x07:
            to = self.follow(U("<Q", d, at)[0])
            return self.record(to[1], to[0][0], depth + 1) if to and to[0][0] in self.structures else None
        if kind in (0x5C, 0x52):  # a list: how many and where, in either order
            pointer, count = (U("<Q", d, at + 8)[0], U("<I", d, at)[0]) if kind == 0x5C and self.packed else (U("<Q", d, at)[0], U("<H", d, at + 8)[0])
            if kind == 0x5C and not self.packed:
                pointer, count = U("<Q", d, at + 8)[0], U("<I", d, at)[0]
            to = self.follow(pointer)
            step = self.size(fields[field[3]])
            return [self.value(to[1] + i * step, fields[field[3]], fields, depth + 1) for i in range(count)] if to and step else []
        if kind == 0x75:  # a table: see table()
            to = self.follow(U("<Q", d, at + 8)[0])
            return self.table(to[0][0], to[0]) if to else {}
        if kind == 0x50:  # a list of a fixed length, in place
            step = self.size(fields[field[3]])
            return [self.value(at + i * step, fields[field[3]], fields, depth + 1) for i in range(field[4])]
        return None

    def record(self, at, kind, depth=0):
        out = {"kind": kind}
        if kind in self.structures and depth < 16:
            fields = self.structures[kind][1]
            for f in fields:
                if f[0] >= 0x1000:
                    out[f[0]] = self.value(at + f[1], f, fields, depth)
        return out

    def whole(self):
        """The records of the first list that is called RECORDS."""
        for kind, _, at in self.blocks:
            if kind in self.structures and any(f[0] == RECORDS for f in self.structures[kind][1]):
                return [r for r in self.record(at, kind).get(RECORDS) or [] if isinstance(r, dict)]
        return []

    def table(self, kind, only=None):
        """A table, all of its kind or the one in the block `only`: groups of sixteen, a mark per place (0xFF empty), then the places: a hash and its value."""
        out = {}
        if kind not in self.structures or kind - 1 not in self.structures:
            return out
        group, (place, inside) = self.structures[kind][0], self.structures[kind - 1]
        value = inside[1]
        for k, length, at in self.blocks:
            if k != kind or (only and at != only[2]):
                continue
            for begin in range(at, at + length // group * group, group):
                for j in range(16):
                    here = begin + 16 + j * place
                    if self.data[begin + j] != 0xFF and U("<I", self.data, here)[0]:
                        out[U("<I", self.data, here)[0]] = self.value(here + value[1], value, inside, 1)
        return out


def whole_resource(archive, start, first):
    """Everything from this stream on that belongs together."""
    out, at = [], first
    while at is not None:
        try:
            data, end = archive.stream(at)
        except zlib.error:
            break
        out.append(data)
        at = archive.follows(end, start)
    return b"".join(out)


# ------------------------------------------------------------------------------------------------ looking through the archives, in several processes
def look_names(job):
    path, number, begin, end = job
    archive, out, at = Archive(path), [], begin
    try:
        while (at := archive.map.find(START, at, min(end + len(START) - 1, archive.size))) >= 0 and at < end:
            if at % PAGE == 0:
                try:
                    if name := index.name_of(index.system_part(archive, at)):
                        out.append((name, number, at // PAGE))
                except (zlib.error, struct.error):
                    pass
            at += 1
    finally:
        archive.close()
    return out


def look_records(job):
    """Records of every resource that begins in this block."""
    path, _, begin, end = job
    archive, out, at = Archive(path), [], begin
    try:
        while (at := archive.map.find(b"\x78\xda", at, min(end + 32, archive.size))) >= 0:
            for start in (at, at - 16):
                if start % PAGE == 0 and begin <= start < end and (start == at or archive.map[start:at] == bytes(16)):
                    head = zlib.decompressobj().decompress(archive.map[at:at + 4096], 64)
                    if head[:4] == b"PSIN" or head[0x10:0x14] == b"0DRP":
                        out.append((start, whole_resource(archive, start, at)))
            at += 1
    except zlib.error:
        pass
    finally:
        archive.close()
    return out


def look_measure(job):
    path, rows = job
    archive, out = Archive(path), []
    try:
        for name, page in rows:
            try:
                out.append((name, index.measure(archive, page * PAGE)))
            except zlib.error:
                out.append((name, None))
    finally:
        archive.close()
    return out


def spread(work, jobs, processes):
    if processes > 1 and len(jobs) > 1:
        with multiprocessing.Pool(min(processes, len(jobs))) as pool:
            return [x for part in pool.map(work, jobs, chunksize=1) for x in part]
    return [x for j in jobs for x in work(j)]


def blocks_of(path, number, span, step=index.BLOCK):
    size = path.stat().st_size
    begin, end = span or (0, size)
    begin, end = begin // PAGE * PAGE, min(end, size)
    return [(str(path), number, a, min(a + step, end)) for a in range(begin, end, step)]


# ------------------------------------------------------------------------------------------------ what the records say
def words(condition, named=None, depth=0):
    """A condition as numbers, in front of what it holds: 1 n all of n, 2 n one of n, 3 not, 4 item this item is fitted, 5 never.
    named: the conditions the table has a name for; one that only gives such a name is written out."""
    if not condition:
        return ()
    kind = condition["kind"]
    if kind == IS_FITTED and condition.get(FITTED_ITEM):
        return 4, condition[FITTED_ITEM]
    if kind in (ALL_OF, ANY_OF):
        inside = [words(c, named, depth) or (1, 0) for c in condition.get(SLOTS) or []]
        return (1 if kind == ALL_OF else 2, len(inside)) + tuple(x for i in inside for x in i)
    if kind == NOT:
        return (3,) + (words(condition.get(CONDITION), named, depth) or (1, 0))
    if kind == BY_NAME and depth < 8 and (named or {}).get(condition.get(ITS_NAME)):
        return words(named[condition[ITS_NAME]], named, depth + 1) or (1, 0)
    return (5,)


def finish_colours(preset, materials):
    """Eight numbers: gloss and metal as sixteenths in the top byte, RRGGBB below. The colour of a zone: what the finish says for it, else its material's."""
    out = []

    def said(record, parameter, zone, which):
        fits = [c for c in record.get(which) or [] if c.get(NAME) == parameter and c.get(TINT_ZONE, 255) in (zone, 255) and (c.get(TINT_LAYER) or 0) in (0, 255)]
        return max(fits, key=lambda c: (c.get(TINT_ZONE) == zone, not c.get(TINT_LAYER))).get(TINT_COLOUR) if fits else None  # the zone's own before all, the lowest layer first

    for zone in range(8):
        named = preset.get(TINT_MATERIALS) or []
        material = materials.get(named[zone]) if zone < len(named) else None
        numbers = []
        for parameter, which, usual in ((BASE_COLOUR, TINT_COLOURS, 0xFF808080), (ROUGHNESS, TINT_FLOATS, 0.5), (METALNESS, TINT_FLOATS, 0.2)):
            found = None
            for record in (preset, material):
                if found is None and record:
                    found = said(record, parameter, zone, which)
            numbers.append(usual if found is None else found)
        colour, rough, metal = numbers
        rgb = (colour & 255) << 16 | (colour & 0xFF00) | (colour >> 16 & 255)
        steps = lambda v: max(0, min(15, round(v * 15)))
        out.append(max(1, steps(1 - rough)) << 28 | steps(metal) << 24 | rgb)
    return tuple(out)


class Numbers:
    """Things that are written once and named by their number."""

    def __init__(self):
        self.rows, self.at = [], {}

    def of(self, row):
        if row not in self.at:
            self.at[row] = len(self.rows)
            self.rows.append(row)
        return self.at[row]


class Runs:
    """Short lists one behind the other in one long one; the same list stands there once."""

    def __init__(self):
        self.rows, self.at = [], {(): 0}

    def of(self, run):
        run = tuple(run)
        if run not in self.at:
            self.at[run] = len(self.rows)
            self.rows.extend(run)
        return self.at[run]


def collect(records):
    """kind -> hash -> record. The same hash twice has to be the same record."""
    out = collections.defaultdict(dict)
    for _, record in records:
        name = record.get(NAME) or record.get(CAR_NAME)
        if name:
            out[record["kind"]].setdefault(name, record)
    return out


def rim_kind(place):
    """0 a part of the body; 1 rim, 2 tyre, 3 rim behind, 4 tyre behind; 5 is not drawn."""
    return {joaat("rims"): 1, joaat("tyres"): 2, joaat("rims_rear"): 3, joaat("tyres_rear"): 4, joaat("calipers"): 5}.get(place, 0)


def make(folder, spans, processes, build, say=print):
    names = spread(look_names, blocks_of(folder / "levels.rpf", 0, spans[0]) + blocks_of(folder / "data.rpf", 1, None), processes)
    say(f"{len(names)} models with a name")
    by_key, by_name = {}, {}
    for name, archive, page in sorted(names, key=lambda n: (n[1], n[2])):
        by_name.setdefault(name, (archive, page))
        by_key.setdefault(key64(name), name)
    for name in list(by_name):  # what the game calls frame_01 is frame_01_hi where there is such a model: the finer one
        if name.endswith("_hi"):
            by_key[key64(name[:-3])] = name

    raw = spread(look_records, blocks_of(folder / "packs.rpf", 2, spans[1], 16 << 20), processes)
    tints = spread(look_records, blocks_of(folder / "data.rpf", 1, None, 16 << 20), processes)
    records, structures, files, trouble = [], {}, [], 0
    for start, data in raw:
        parts = [data]
        if data[:4] == b"PSIN":  # some hold several, one behind the other
            cuts = [m.start() for m in re.finditer(b"PSIN", data)]
            parts = [data[a:] for a in cuts]
        for part in parts:
            try:
                files.append((start, Records(part)))
            except (Refused, struct.error, IndexError):
                trouble += 1
    for _, r in files:  # a structure can be described in another file only
        for h, s in r.structures.items():
            if not r.packed:
                structures.setdefault(h, s)
    for start, r in files:
        if not r.packed:
            r.structures = {**structures, **r.structures}
        try:
            records += [(start, x) for x in r.whole()]
        except (struct.error, IndexError):
            trouble += 1
    of = collect(records)
    say(f"{len(files)} tables, {trouble} not readable, {len(records)} records")
    presets, materials = {}, {}
    for _, data in tints:
        try:
            r = Records(data)
            found = r.table(PRESETS), r.table(MATERIALS)
        except (Refused, struct.error, IndexError, KeyError, TypeError):
            continue
        if any(isinstance(v, dict) and TINT_MATERIALS in v for v in found[0].values()):
            presets, materials = found
    say(f"{len(presets)} finishes, {len(materials)} materials")
    if not of[WEAPON_ITEM] or not of[CAR_PART] or not presets:
        raise Refused(f"{len(of[WEAPON_ITEM])} weapons, {len(of[CAR_PART])} parts of vehicles, {len(presets)} finishes: something is missing")

    used, lost = set(), collections.Counter()

    def model(key, what):
        name = by_key.get(key)
        if name is None:
            lost[what] += bool(key)
            return None
        used.add(name)
        return name

    # weapons
    tint_rows, rule_runs = Numbers(), Runs()
    rule_runs.rows.append(0)  # 0: always

    def tint(name):
        return tint_rows.of(finish_colours(presets[name], materials)) if name in presets else NONE

    component_rows, components = Numbers(), {}
    for h, c in sorted(of[COMPONENT].items()):
        if name := model(c.get(MODEL), "components of weapons"):
            components[h] = component_rows.of((name, tint(c.get(STOCK_FINISH)), c.get(HANGS_ON) or 0))
    sold = {}  # the parts a weapon is sold with: the first of its sets, the others are those of shops and of people
    for _, x in records:
        if x["kind"] == PART_SET:
            sold.setdefault(x.get(SET_OF), [i for i in x.get(SET_ITEMS) or [] if i])
    weapons = []
    for h, w in sorted(of[WEAPON_ITEM].items()):
        table = of[TABLE].get(w.get(OF_TABLE) or (of[WEAPON].get(w.get(OF_WEAPON)) or {}).get(OF_TABLE))
        slots = []
        for s in (table or {}).get(SLOTS) or []:
            options = []
            for o in s.get(OPTIONS) or []:
                rule = words(o.get(CONDITION), (table or {}).get(NAMED))
                options.append((components.get(o.get(OPTION_COMPONENT), NONE), rule_runs.of(rule) if rule else 0))
            if options:
                slots.append((s.get(SLOT) or 0, 1 if s.get(SLOT_KIND) == 2 else 0, tuple(options)))
        if slots:
            weapons.append((h, tuple(sorted(slots, key=lambda s: -s[1])), tuple(sold.get(h, ()))))  # the base first
    asked = {rule_runs.rows[i + 1] for i in range(len(rule_runs.rows) - 1) if rule_runs.rows[i] == 4}
    finishes = []
    for h, p in sorted(of[PART_ITEM].items()):
        for e in p.get(EFFECTS) or []:
            f = of[FINISH].get(e)
            if f and (t := tint(f.get(FINISH_TINT))) != NONE:
                finishes.append((h, f.get(FINISH_SLOT) or 0, t))

    # vehicles
    hidden_runs, component_runs, choice_runs, car_components, car_parts, bodies = Runs(), Runs(), Runs(), Numbers(), [], []

    def car_component(h):
        c = of[CAR_COMPONENT].get(h)
        name = model(c.get(CAR_MODEL), "parts of vehicles") if c else None
        if not name:
            return NONE
        hides = [b for b in c.get(HIDDEN) or [] if b][:MOST_HIDDEN]
        return car_components.of((name, c.get(BONE) or 0, hidden_runs.of(hides), len(hides)))

    for start, p in records:
        if p["kind"] == CAR_PART and p.get(PLACE) == joaat("chassis") and (c := of[CAR_COMPONENT].get(next(iter(p.get(CAR_COMPONENTS) or []), 0))):
            if name := by_key.get(c.get(CAR_MODEL)):
                bodies.append((joaat(index.family_of(name)), p[CAR_NAME]))
    body_models = {n for n in by_name if n.endswith("_hi") and joaat(index.family_of(n)) in {b[0] for b in bodies}}
    for h, p in sorted(of[CAR_PART].items()):
        kind = rim_kind(p.get(PLACE))
        effects = [(e, of) for e in p.get(CAR_EFFECTS) or []]
        chosen, choices, hides, tags = set(), [], [], []
        for e, _ in effects:
            if c := of[CAR_CHOICE].get(e):
                rows = []
                for o in c.get(CHOICES) or []:
                    chosen.add(o.get(TAKE))
                    rows.append((o.get(WITH) or 0, o.get(AND_WITH) or 0, car_component(o.get(TAKE)) if o.get(TAKE) else NONE))
                chosen.add(c.get(CHOICE_DEFAULT))
                usual = car_component(c.get(CHOICE_DEFAULT)) if c.get(CHOICE_DEFAULT) else NONE
                if any(r[2] != NONE for r in rows) or usual != NONE:
                    choices.append([(0, 0, usual)] + rows)
            elif c := of[CAR_HIDE].get(e):
                hides += [b for b in c.get(HIDDEN) or [] if b]
            elif c := of[CAR_TAG].get(e):
                tags.append(c.get(TAG) or 0)
        always = []
        for c in p.get(CAR_COMPONENTS) or []:
            if c in chosen or kind == 5:
                continue
            number = car_component(c)
            if number != NONE and car_components.rows[number][0] not in body_models:
                always.append(number)
        if kind == 5:
            choices = []
        flat = [x for c in choices for x in [(len(c), 0, NONE)] + c]
        hides = hides[:MOST_HIDDEN]
        tags = [t for t in tags if t]
        if always or flat or hides or tags:
            car_parts.append((h, kind, component_runs.of(always), len(always), hidden_runs.of(hides), len(hides), hidden_runs.of(tags), len(tags), choice_runs.of(flat), len(flat)))
    say(f"{len(weapons)} weapons, {len(asked)} parts that change one, {len(car_parts)} parts of vehicles, {len(used)} models")
    for what, n in lost.items():
        say(f"  {n} {what} have a model that is not in the archives: they are left out")

    # the models: sizes
    paths = [str(folder / a) for a in index.ARCHIVES]
    jobs = []
    for archive in (0, 1):
        rows = sorted(((n, by_name[n][1]) for n in used if by_name[n][0] == archive), key=lambda r: r[1])
        jobs += [(paths[archive], rows[i:i + 200]) for i in range(0, len(rows), 200)]
    sizes = dict(spread(look_measure, jobs, processes))
    broken = sorted(n for n in used if not sizes.get(n))
    if broken:
        raise Refused("damaged: " + ", ".join(broken[:20]))
    order = sorted(used, key=lambda n: by_name[n])
    number = {n: i for i, n in enumerate(order)}
    if max(len(order), len(car_components.rows), len(component_rows.rows), len(tint_rows.rows), len(rule_runs.rows)) >= NONE:
        raise Refused("too many rows for 16 bits")

    out = io.StringIO()

    def rows(head, note, lines, per):
        out.write(f"static const {head}[] = {{{'  // ' + note if note else ''}\n")
        for i in range(0, len(lines), per):
            out.write("".join(lines[i:i + per]) + "\n")
        out.write("};\n")

    size = lambda f: (folder / f).stat().st_size
    out.write("// Made by tools/make_studio_parts.py from the game's archives. Do not edit: run it again after a game update.\n")
    out.write(f"// Game build {build}; levels.rpf {size('levels.rpf')} bytes, data.rpf {size('data.rpf')} bytes, packs.rpf {size('packs.rpf')} bytes.\n")
    out.write(f"// {len(order)} models, {len(weapons)} weapons, {len(asked)} parts that change a weapon, {len(set(f[0] for f in finishes))} finishes of parts, "
              f"{len(car_parts)} parts of vehicles, {len({b for b, _ in bodies})} vehicles.\n")
    hexes = lambda values, w=8: [f"0x{v:0{w}X}," for v in values]
    rows("ModelRow kModels", "key, page (top bit: data.rpf), packed, system and graphics bytes",
         [f"{{0x{key64(n):016X},{by_name[n][1] | by_name[n][0] << 31}u,{','.join(map(str, sizes[n]))}}}," for n in order], 4)
    rows("uint32_t kRules", "conditions", hexes(rule_runs.rows), 16)
    rows("ComponentRow kComponents", "model, finish, the bone it hangs on or 0", [f"{{{number[n]},{t},{f'0x{b:08X}' if b else 0}}}," for n, t, b in component_rows.rows], 12)
    options, slots, items = [], [], []
    for h, ss, with_it in weapons:
        items.append(f"{{0x{h:08X},{len(slots)},{len(ss)},{hidden_runs.of(with_it)},{len(with_it)}}},")
        for s, base, oo in ss:
            slots.append(f"{{0x{s:08X},{len(options)},{len(oo)}}},")
            options += [f"{{{c},{r}}}," for c, r in oo]
    rows("OptionRow kOptions", "component, condition; the first that is true counts", options, 16)
    rows("SlotRow kSlots", "slot, first option, options; the base first", slots, 8)
    rows("WeaponRow kWeapons", "item, first slot, slots, parts it is sold with", items, 8)
    rows("FinishRow kFinishes", "part item, slot, finish", [f"{{0x{h:08X},0x{s:08X},{t}}}," for h, s, t in finishes], 8)
    rows("uint32_t kTints", "eight per finish: gloss, metal, RRGGBB", hexes([x for t in tint_rows.rows for x in t]), 16)
    rows("uint32_t kHashes", "bones, marks and parts a weapon is sold with", hexes(hidden_runs.rows), 16)
    rows("CarComponentRow kCarComponents", "model, bone, first hidden bone, how many", [f"{{{number[n]},0x{b:08X},{f},{c}}}," for n, b, f, c in car_components.rows], 8)
    rows("uint16_t kCarRuns", "", [f"{x}," for x in component_runs.rows], 32)
    rows("ChoiceRow kChoices", "with, and with, component; the head of a choice has its length first", [f"{{0x{a:X},0x{b:X},{c}}}," for a, b, c in choice_runs.rows], 8)
    rows("CarPartRow kCarParts", "item, kind, components, hidden bones, marks, choices", [f"{{0x{p[0]:08X},{','.join(map(str, p[1:]))}}}," for p in car_parts], 6)
    first = {}
    for body, part in bodies:
        first.setdefault(body, part)
    rows("BodyRow kBodies", "vehicle, its body as a part", [f"{{0x{b:08X},0x{p:08X}}}," for b, p in sorted(first.items())], 8)
    return out.getvalue().encode("ascii"), dict(models=len(order), weapons=len(weapons), vehicles=len(first))


def run(game, out, spans, processes, build, check, say=print):
    """Makes the file and writes or compares it. Gives the exit code."""
    old = out.read_bytes().replace(b"\r\n", b"\n") if out.exists() else b""
    if check and not build:
        m = re.search(rb"^// Game build ([^;]*);", old, re.M)
        build = m[1].decode() if m else ""
    try:
        text, counts = make(game, spans, processes, build, say)
    except (Refused, OSError) as e:
        say(f"REFUSED, nothing was written:\n{e}")
        return 1
    say(", ".join(f"{v} {k}" for k, v in counts.items()))
    if check:
        say(f"{out}: " + ("the same" if text == old else "DIFFERS from what the archives give now"))
        return 0 if text == old else 1
    if text != old:
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(text)
    say(f"{out}: {len(text)} bytes, " + ("written" if text != old else "nothing new"))
    return 0


# ------------------------------------------------------------------------------------------------ the same on made tables
def made_records(packed):
    """One list of two records, each with a hash, a number and a list of hashes, in one of the two packings."""
    outer, inner = 0x11110001, CAR_HIDE
    lists = [(0x100, 0, 0x4A, 0, 0)]
    fields = {outer: [(0x100, 0, 0x05, 0, inner), (RECORDS, 0, 0x5C, 0, 0)],
              inner: lists + [(CAR_NAME, 0, 0x4A, 0, 0), (TAG, 4, 0x15, 0, 0), (HIDDEN, 8, 0x5C, 0, 0)]}
    size = {outer: 16, inner: 24}

    def a_list(block, offset, count):
        pointer = offset << 20 | block if count else 0
        return struct.pack("<I4xQ", count, pointer)

    hashes = struct.pack("<3I", 0xAAAA0001, 0xBBBB0002, 0xCCCC0003)
    records = struct.pack("<II", 0x5001, 7) + a_list(3, 4, 2) + struct.pack("<II", 0x5002, 9) + a_list(3, 0, 0)
    blocks = [(outer, a_list(2, 0, 2)), (inner, records), (0x4A, hashes)]
    if packed:
        head = b"PSIN\0\0\0\0"
        for i, (kind, data) in enumerate(blocks):
            head += struct.pack("<II", kind, len(data)) + (b"\xaa" * 8 if i + 1 < len(blocks) else b"\0" * 8)
        head = bytearray(head[:8 + 16 * len(blocks) - 8])
        for _, data in blocks:
            head += bytes(-len(head) % 16) + data
        head += bytes(-len(head) % 16)
        head[4:8] = len(head).to_bytes(4, "big")
        schema = bytearray(b"LSCH\0\0\0\0")
        for h in fields:
            schema += struct.pack("<7IHH", h, 0, 0, 0, 0xAAAAAAAA, 0xAAAAAAAA, size[h], 0, len(fields[h]))
        for h in fields:
            schema += b"".join(struct.pack("<IIHHI", *f) for f in fields[h])
        schema[4:8] = len(schema).to_bytes(4, "big")
        return bytes(head + schema)
    out = bytearray(0x60)
    out[0x10:0x14] = b"0DRP"
    struct.pack_into("<4H", out, 0x48, 0, len(fields), len(blocks), 0)

    def put(data):
        out.extend(bytes(-len(out) % 16))
        out.extend(data)
        return SYSTEM + len(out) - len(data)

    at = {h: put(b"".join(struct.pack("<IIHHI", *f) for f in fields[h])) for h in fields}
    struct.pack_into("<Q", out, 0x28, put(b"".join(struct.pack("<IIIIQIHH", h, 0, 0, 0, at[h], size[h], 0, len(fields[h])) for h in fields)))
    placed = [(kind, len(data), put(data)) for kind, data in blocks]
    struct.pack_into("<Q", out, 0x38, put(b"".join(struct.pack("<IIQ", *b) for b in placed)))
    return bytes(out)


def selftest():
    failed = []

    def expect(what, ok, detail=""):
        print(("pass  " if ok else "FAIL  ") + what + ("" if ok else f"  -> {detail}"))
        if not ok:
            failed.append(what)

    expect("the 32-bit hash", joaat("Adder") == 0xB779A091, hex(joaat("Adder")))
    expect("the 64-bit key does not mind capitals and changes with every letter", key64("Prop_One") == key64("prop_one") != key64("prop_two") and key64("a" * 40) != key64("a" * 39))
    for packed, what in ((True, "one stream with its description behind it"), (False, "a head with pointers")):
        got = Records(made_records(packed)).whole()
        expect(f"records out of {what}", [(r[CAR_NAME], r[TAG], r[HIDDEN]) for r in got] == [(0x5001, 7, [0xBBBB0002, 0xCCCC0003]), (0x5002, 9, [])], got)
    item = lambda h: {"kind": IS_FITTED, FITTED_ITEM: h}
    expect("a condition as numbers", words({"kind": ALL_OF, SLOTS: [item(7), {"kind": NOT, CONDITION: {"kind": ANY_OF, SLOTS: [item(8), item(9)]}}]}) == (1, 2, 4, 7, 3, 2, 2, 4, 8, 4, 9))
    by_name = lambda n: {"kind": BY_NAME, ITS_NAME: n}
    expect("a condition by its name", words({"kind": ALL_OF, SLOTS: [item(7), by_name(5)]}, {5: {"kind": ANY_OF, SLOTS: [item(8), item(9)]}}) == (1, 2, 4, 7, 2, 2, 4, 8, 4, 9)
           and words(by_name(6), {5: item(8)}) == (5,) and words(by_name(5), {5: by_name(5)}) == (5,))
    expect("no condition is always, an unknown one never", words(None) == () and words({"kind": 1}) == (5,))
    colour = lambda zone, value, layer=0: {NAME: BASE_COLOUR, TINT_COLOUR: value, TINT_LAYER: layer, TINT_ZONE: zone}
    number = lambda which, value: {NAME: which, TINT_COLOUR: value, TINT_LAYER: 255, TINT_ZONE: 255}
    material = {TINT_COLOURS: [colour(255, 0xFF332211)], TINT_FLOATS: [number(ROUGHNESS, 0.2), number(METALNESS, 1.0)]}
    got = finish_colours({TINT_MATERIALS: [5, 5] + [0] * 6, TINT_COLOURS: [colour(1, 0xFF0000FF), colour(1, 0xFF00FF00, 1), colour(255, 0xFFFFFFFF, 1)]}, {5: material})
    expect("a finish: its own colour, else the material's, red in the low byte", got[:3] == (0xCF112233, 0xCFFF0000, 0x83808080), [hex(x) for x in got])
    runs = Runs()
    expect("the same list stands there once", (runs.of([1, 2]), runs.of([3]), runs.of([1, 2]), runs.of([])) == (0, 2, 0, 0) and runs.rows == [1, 2, 3])
    try:
        Records(b"nothing of the kind" * 9)
        expect("anything else is refused", False)
    except Refused:
        expect("anything else is refused", True)
    print(f"make_studio_parts selftest: {'PASS' if not failed else 'FAIL'}, {len(failed)} failed")
    return 1 if failed else 0


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--game-dir", type=pathlib.Path)
    p.add_argument("--range", dest="span")
    p.add_argument("--packs-range", dest="packs")
    p.add_argument("--build", default="")
    p.add_argument("--check", action="store_true")
    p.add_argument("--processes", type=int, default=min(10, max(1, (multiprocessing.cpu_count() or 2) // 2)))
    p.add_argument("--out", type=pathlib.Path, default=ROOT / "studio" / "data" / "studio_parts.inc")
    p.add_argument("--selftest", action="store_true")
    a = p.parse_args()
    if a.selftest:
        return selftest()
    if not a.game_dir:
        p.error("--game-dir is missing")
    if not a.build and not a.check:
        p.error("--build is missing: the version of the game these files are from")
    spans = []
    for text in (a.span, a.packs):
        m = re.fullmatch(r"(0x[0-9A-Fa-f]+|\d+)-(0x[0-9A-Fa-f]+|\d+)", text or "0-1")
        if not m or int(m[1], 0) >= int(m[2], 0):
            p.error("a range is two numbers with a minus between them, the smaller one first")
        spans.append((int(m[1], 0), int(m[2], 0)) if text else None)
    return run(a.game_dir, a.out, spans, a.processes, a.build, a.check)


if __name__ == "__main__":
    sys.exit(main())
