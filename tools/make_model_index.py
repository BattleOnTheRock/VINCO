"""Makes studio/data/model_index.inc: where the models of the 3D module lie in the game's two archives.

    python tools/make_model_index.py --game-dir <folder with levels.rpf and data.rpf> --build 1.0.2.1 [--range 0x1008000000-0x11B4000000] [--check]
    python tools/make_model_index.py --selftest

Run by us after every game update, never by a player. Reads the archives only, writes only the one file, and that only when everything fits.
The archives' own table of contents is not needed: every model begins on a page of 4096 bytes with 16 zeros and a zlib stream, and says its own name.
Which models are wanted stands in tools/studio_models/vehicles.tsv and weapons.tsv.

  --range A-B      look only at these bytes of levels.rpf (data.rpf is always read whole). For game build 1.0.2.1 the range above holds everything
  --build TEXT     the game's version, for the head of the file (with --check: taken from the file that is there)
  --check          compare with the file that is there, write nothing
  --processes N    how many processes look (at most 10 by itself)
  --tables, --out  other places for the two tables and the result
  --selftest       try all of it on small files made for this
Exit code: 0 good, 1 something does not fit (nothing is written), 2 wrong usage.
"""
import argparse
import csv
import hashlib
import io
import mmap
import multiprocessing
import os
import pathlib
import re
import struct
import sys
import tempfile
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
ARCHIVES = ("levels.rpf", "data.rpf")
MAGIC, PAGE, BLOCK = b"\x39\x46\x50\x52", 4096, 64 << 20
START = bytes(16) + b"\x78\xda"
SYSTEM = 0x50000000
STRUCTURAL = set("receiver frame body barrel bolt handguard stock arstock pgrip grip mag trigger slide sight_f sight_r fsights rsights rearsight dustcover lid "
                 "heatshield carryhandle safety cover bottle label rag selector charge pump barrel_rail handle muzzle ball basketball rod reel safetylever "
                 "safetypin follower".split())
NEVER = ("nostock", "_dmg", "reflexmount")
PLASTIC = ("stock", "grip", "handguard", "mag", "pump", "handle", "cheekriser")
BRIGHT = ("barrel", "bolt", "trigger", "muzzle", "charge", "selector", "safety", "follower", "sight", "pin", "lever")


class Refused(Exception):
    """Something does not fit: no file is written."""


# ------------------------------------------------------------------------------------------------ resources
class Archive:
    """One archive, mapped for reading. The mapping ends with the object."""

    def __init__(self, path):
        self.file = open(path, "rb")
        self.size = os.fstat(self.file.fileno()).st_size
        self.map = mmap.mmap(self.file.fileno(), 0, access=mmap.ACCESS_READ)
        if self.map[:4] != MAGIC:
            self.close()
            raise Refused(f"{path}: not an archive of the game")

    def close(self):
        self.map.close()
        self.file.close()

    def stream(self, at):
        """Unpacks the zlib stream at this place, checksum included. Gives the bytes and the place behind it."""
        unpack, out, step = zlib.decompressobj(), [], 1 << 18
        place = at
        while not unpack.eof:
            piece = self.map[place:place + step]
            if not piece:
                raise zlib.error("the file ends inside a stream")
            out.append(unpack.decompress(piece))
            place += len(piece)
        return b"".join(out), place - len(unpack.unused_data)

    def follows(self, end, start):
        """Where the next stream of the resource begins, or None. Streams begin at multiples of 16, counted from the resource's start."""
        at = start + (end - start + 15) // 16 * 16
        return at if self.map[at:at + 2] == b"\x78\xda" else None


def is_main(data):
    return len(data) % 65536 == 0


def system_part(archive, start):
    """The structures of a resource: its first stream, and the second too when the first is a whole number of 64 KB blocks and the second is not."""
    first, end = archive.stream(start + 16)
    if is_main(first) and (at := archive.follows(end, start)) is not None:
        second, _ = archive.stream(at)
        if not is_main(second):
            return first + second
    return first


def measure(archive, start):
    """The whole chain: packed length, bytes of the system part, bytes of the graphics part."""
    sizes, at, end = [], start + 16, start
    while at is not None:
        data, end = archive.stream(at)
        sizes.append((len(data), is_main(data)))
        at = archive.follows(end, start)
    both = len(sizes) > 1 and sizes[0][1] and not sizes[1][1]
    system = sizes[0][0] + (sizes[1][0] if both else 0)
    return end - start, system, sum(s for s, _ in sizes) - system


def text_at(system, pointer):
    at = pointer - SYSTEM
    if not 0 <= at < len(system):
        return None
    end = system.find(b"\0", at, at + 256)
    try:
        return system[at:end].decode("ascii").lower() if end > at else None
    except UnicodeDecodeError:
        return None


def name_of(system):
    """buffalo_hi for a resource that calls itself buffalo_hi.#ft; some leave the ending out."""
    text = text_at(system, struct.unpack_from("<Q", system, 0xA8)[0]) if len(system) >= 0xB0 else None
    return text.split(".#")[0] if text else None


def number(system, form, at):
    if not 0 <= at <= len(system) - struct.calcsize(form):
        raise Refused("a structure points outside of its model")
    return struct.unpack_from(form, system, at)[0]


def drawable_at(system):
    """A drawable lies at the beginning or where the pointer at 0x18 leads: at least one list of models is there, all lists lie in the system part,
    and the radius makes sense."""
    behind = number(system, "<Q", 0x18) - SYSTEM
    for at in (0, behind):
        if 0 <= at <= len(system) - 0x70:
            lists, radius = [x for x in struct.unpack_from("<4Q", system, at + 0x50) if x], number(system, "<f", at + 0x2C)
            if lists and all(0 <= x - SYSTEM < len(system) for x in lists) and 0 < radius < 500:
                return at
    raise Refused("no drawable in it")


def bone_names(system):
    skeleton = number(system, "<Q", drawable_at(system) + 0x18)
    if not skeleton:
        return []
    skeleton -= SYSTEM
    bones, count = number(system, "<Q", skeleton + 0x28) - SYSTEM, number(system, "<H", skeleton + 0x6C)
    return [text_at(system, number(system, "<Q", bones + i * 0x50 + 0x30)) or "" for i in range(count)]


# ------------------------------------------------------------------------------------------------ looking through the archives
_names, _families = frozenset(), ()


def _set_wanted(names, families):
    global _names, _families
    _names, _families = names, families


def wanted(name):
    return name in _names or (name.endswith("_hi") and name.startswith(_families))


def look(job):
    """One block of one archive: (resources, unreadable, [(name, archive, page)])."""
    path, number, begin, end = job
    archive, found, seen, bad = Archive(path), [], 0, 0
    try:
        at = begin
        while True:
            at = archive.map.find(START, at, min(end + len(START) - 1, archive.size))
            if at < 0 or at >= end:
                break
            if at % PAGE == 0:
                seen += 1
                try:
                    name = name_of(system_part(archive, at))
                    if name and wanted(name):
                        found.append((name, number, at // PAGE))
                except zlib.error:
                    bad += 1
            at += 1
    finally:
        archive.close()
    return seen, bad, found


def scan(folder, span, processes, names, families):
    jobs = []
    for number, file in enumerate(ARCHIVES):
        size = (folder / file).stat().st_size
        begin, end = (span if span and number == 0 else (0, size))
        begin, end = begin // PAGE * PAGE, min(end, size)
        jobs += [(str(folder / file), number, a, min(a + BLOCK, end)) for a in range(begin, end, BLOCK)]
    if processes > 1 and len(jobs) > 1:
        with multiprocessing.Pool(min(processes, len(jobs)), _set_wanted, (names, families)) as pool:
            done = pool.map(look, jobs, chunksize=1)
    else:
        _set_wanted(names, families)
        done = [look(j) for j in jobs]
    found = {}
    for _, _, rows in done:
        for name, number, page in rows:
            found.setdefault(name, []).append((number, page))
    return sum(d[0] for d in done), sum(d[1] for d in done), found


# ------------------------------------------------------------------------------------------------ the two tables
def read_table(path):
    lines = [l for l in path.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")]
    return [{k: v.strip() for k, v in row.items() if k} for row in csv.DictReader(lines, delimiter="\t", quoting=csv.QUOTE_NONE, restval="")]


def split_list(text):
    return [x.strip() for x in text.split(",") if x.strip()]


def family_of(model):
    return model[:-3] if model.endswith("_hi") else model


def prefixes_of(model):
    """What the names of a family's parts begin with. Grenades name their parts without the number."""
    family = family_of(model)
    return (family + "_",) + ((family[:-3] + "_",) if family.startswith("w_ex_") and family.endswith("_01") else ())


def last_number(name):
    digits = re.findall(r"\d+", name[:-3] if name.endswith("_hi") else name)
    return int(digits[-1]) if digits else 0


def walk(row, bones, parts):
    """Which parts a stock weapon carries: follows the sockets from the root, breadth first.
    bones: name -> names of the bones. parts: all candidates of the family. Gives the names in the order they are placed, the root first."""
    model, number = row["model"], int(row["number"] or 1)
    left_out, lend = set(split_list(row["leave_out"])), dict(x.split("=", 1) for x in split_list(row["lend"]))
    placed, filled = [model], set()
    for part in placed:  # grows while it is walked
        for socket in sorted({b[4:] for b in bones(part) if b.startswith("wap_")}):
            if socket not in STRUCTURAL or socket in left_out or socket in filled:
                continue
            fits = [p for p in parts if p not in placed and "aap_" + socket in bones(p)]
            if fits:
                placed.append(min(fits, key=lambda p: (socket not in p, last_number(p) != number, last_number(p), p)))
            elif socket in lend:
                placed.append(lend[socket])
            else:
                continue
            filled.add(socket)
    return placed


def tone(part, prefixes):
    """1 plastic, 2 bright metal, 3 dark metal, by the part's name behind the family's name."""
    tail = next((part[len(p):] for p in prefixes if part.startswith(p)), part)
    return 1 if any(w in tail for w in PLASTIC) else 2 if any(w in tail for w in BRIGHT) else 3


# ------------------------------------------------------------------------------------------------ making the file
def make(folder, tables, span, processes, build, say=print):
    vehicles, weapons = read_table(tables / "vehicles.tsv"), read_table(tables / "weapons.tsv")
    trouble = []
    names, families = set(), set()
    for v in vehicles:
        names |= {v[k] for k in ("body", "bed", "rim", "tyre") if v[k]}
        if not v["body"]:
            trouble.append(f"{v['name']}: no body in the table")
    for w in weapons:
        if w["kind"] == "-":
            continue
        if w["kind"] not in ("single", "family") or not w["model"]:
            trouble.append(f"{w['key']}: kind {w['kind']!r} with model {w['model']!r} in the table")
            continue
        names.add(w["model"])
        if w["kind"] == "family":
            names |= {x.split("=", 1)[1] for x in split_list(w["lend"])}
            families |= set(prefixes_of(w["model"]))
    for what, keys in (("vehicles.tsv", [v["name"] for v in vehicles]), ("weapons.tsv", [w["key"] for w in weapons])):
        trouble += [f"{what}: {k} stands there twice" for k in sorted({k for k in keys if keys.count(k) > 1})]
    if trouble:
        raise Refused("\n".join(trouble))

    seen, bad, found = scan(folder, span, processes, frozenset(names), tuple(sorted(families)))
    say(f"{seen} resources seen, {bad} unreadable, {len(found)} names of interest")
    trouble += [f"{n}: not in the archives" for n in sorted(names) if n not in found]

    archives = [Archive(folder / a) for a in ARCHIVES]
    sizes = [a.size for a in archives]
    try:
        rows, bone_cache = {}, {}

        def row_of(name):
            if name not in rows:
                sums = {}
                for number, page in sorted(found[name]):
                    try:
                        packed, system, graphics = measure(archives[number], page * PAGE)
                    except zlib.error as e:
                        raise Refused(f"{name}: damaged at {ARCHIVES[number]} {page * PAGE:#x} ({e})")
                    content = hashlib.sha256(archives[number].map[page * PAGE:page * PAGE + packed]).digest()
                    sums.setdefault(content, (number, page, packed, system, graphics))
                if len(sums) > 1:
                    raise Refused(f"{name}: stands there {len(sums)} times with different content")
                rows[name] = next(iter(sums.values()))
            return rows[name]

        def bones(name):
            if name not in bone_cache:
                number, page = min(found[name])
                try:
                    bone_cache[name] = set(bone_names(system_part(archives[number], page * PAGE)))
                except Refused as e:
                    raise Refused(f"{name}: {e}")
            return bone_cache[name]

        items, notes = [], []
        for w in sorted(weapons, key=lambda w: int(w["key"], 16)):
            if w["kind"] == "-":
                notes.append(f"{w['key']} {w['title']}")
                continue
            if w["model"] not in found or any(x.split("=", 1)[1] not in found for x in split_list(w["lend"])):
                continue  # already in the list of what is missing
            if w["kind"] == "single":
                items.append((w["key"], w["title"], [(w["model"], 0)]))
                continue
            prefixes = prefixes_of(w["model"])
            parts = sorted(n for n in found if n.startswith(prefixes) and n.endswith("_hi") and n != w["model"] and not any(x in n for x in NEVER))
            placed = walk(w, bones, parts)
            got = " ".join("~" + n[len(prefixes[0]):] if n.startswith(prefixes[0]) else n for n in placed[1:])
            if got != w["expected_parts"]:
                trouble.append(f"{w['key']} {w['title']}: the sockets give\n    {got}\n  expected\n    {w['expected_parts']}")
            items.append((w["key"], w["title"], [(n, tone(n, prefixes) if len(placed) > 1 else 0) for n in placed]))

        used = {v[k] for v in vehicles for k in ("body", "bed", "rim", "tyre") if v[k]} | {n for _, _, ps in items for n, _ in ps}
        files = []
        for name in sorted(used):
            if name in found:
                try:
                    files.append((name, *row_of(name)))
                except Refused as e:
                    trouble.append(str(e))
    finally:
        for a in archives:
            a.close()
    if trouble:
        raise Refused("\n".join(trouble))

    number = {f[0]: i for i, f in enumerate(files)}
    kinds = [len({v[k] for v in vehicles if v[k]}) for k in ("body", "bed", "rim", "tyre")]
    out = io.StringIO()
    put = lambda line="": out.write(line + "\n")
    put("// Made by tools/make_model_index.py from the game's archives and tools/studio_models/*.tsv. Do not edit: run it again after a game update.")
    put("// The rims and tyres of 225 vehicles follow a list of Kerosene by ACDevkit and the Kerosene contributors, https://github.com/ACDevkit/Kerosene, MIT licence, text in")
    put("// NOTICE.md. Changed: only the first rim and the first tyre kept. This file stays under the MIT licence.")
    put(f"// Game build {build}; levels.rpf {sizes[0]} bytes, data.rpf {sizes[1]} bytes.")
    put(f"// {len(files)} models ({kinds[0]} bodies, {kinds[1]} beds, {kinds[2]} rims, {kinds[3]} tyres, {len({n for _, _, ps in items for n, _ in ps})} of items), "
        f"{len(vehicles)} vehicles, {len(items)} items with {sum(len(p) for _, _, p in items)} parts.")
    for n in notes:
        put(f"// Left out, its model is not known: {n}")
    put("static const FileRow kFiles[] = {  // name, archive (0 levels.rpf, 1 data.rpf), page of 4096 bytes, packed bytes, system bytes, graphics bytes")
    for name, archive, page, packed, system, graphics in files:
        put(f'{{"{name}",{archive},{page},{packed},{system},{graphics}}},')
    put("};")
    put("static const VehicleRow kVehicles[] = {  // name, then body, bed, rim, tyre as numbers into the rows above")
    for v in sorted(vehicles, key=lambda v: v["name"]):
        put(f'{{"{v["name"]}",' + ",".join(str(number[v[k]]) if v[k] else "-1" for k in ("body", "bed", "rim", "tyre")) + "},")
    put("};")
    put("static const PartRow kParts[] = {  // model, tone (0 plain, 1 plastic, 2 bright metal, 3 dark metal)")
    for key, title, parts in items:
        put("".join(f"{{{number[n]},{t}}}," for n, t in parts))
    put("};")
    put("static const ItemRow kItems[] = {  // hash of the thing, first part, number of parts")
    first = 0
    for key, title, parts in items:
        put(f"{{0x{key},{first},{len(parts)}}},  // {title}")
        first += len(parts)
    put("};")
    return out.getvalue().encode("utf-8"), dict(models=len(files), vehicles=len(vehicles), items=len(items))


def run(game, tables, out, span, processes, build, check, say=print):
    """Makes the file and writes or compares it. Gives the exit code."""
    old = out.read_bytes().replace(b"\r\n", b"\n") if out.exists() else b""
    if check and not build:
        m = re.search(rb"^// Game build ([^;]*);", old, re.M)
        build = m[1].decode() if m else ""
    try:
        text, counts = make(game, tables, span, processes, build, say)
    except (Refused, OSError) as e:
        say(f"REFUSED, nothing was written:\n{e}")
        return 1
    say(", ".join(f"{v} {k}" for k, v in counts.items()))
    if check:
        same = text == old
        say(f"{out}: " + ("the same" if same else "DIFFERS from what the archives give now"))
        return 0 if same else 1
    if text != old:
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(text)
    say(f"{out}: {len(text)} bytes, " + ("written" if text != old else "nothing new"))
    return 0


# ------------------------------------------------------------------------------------------------ the same on made files
def made_model(name, bones=(), graphics=b"", split=False, fill=0, ending=".#dr", behind=False):
    """A resource that holds what this program reads: a name, a drawable and its bones.
    split: the structures lie in two streams. behind: the drawable is not at the beginning, a pointer leads to it."""
    system = bytearray((65536 if split else 0) + 0x300)
    base = len(system) - 0x300  # with split everything but the head lies in the second stream
    drawable = base + 0x100 if behind or split else 0

    def text(s):
        system.extend(s.encode() + b"\0")
        return SYSTEM + len(system) - len(s) - 1

    struct.pack_into("<Q", system, 0xA8, text(name + ending))
    if drawable:
        struct.pack_into("<Q", system, 0x18, SYSTEM + drawable)
    struct.pack_into("<fQ", system, drawable + 0x4C, 0, SYSTEM + base + 0x280)
    struct.pack_into("<f", system, drawable + 0x2C, 1.5)
    if bones:
        skeleton, places = base + 0x200, [text(b) for b in bones]
        system.extend(bytes(-len(system) % 16))
        struct.pack_into("<Q", system, drawable + 0x18, SYSTEM + skeleton)
        struct.pack_into("<Q", system, skeleton + 0x28, SYSTEM + len(system))
        struct.pack_into("<H", system, skeleton + 0x6C, len(bones))
        for p in places:
            system.extend(struct.pack("<48xQ24x", p))
    system.extend(bytes([fill]) * 100)
    streams = [bytes(system[:65536]), bytes(system[65536:])] if split else [bytes(system)]
    out = bytearray(16)
    for s in streams + ([graphics] if graphics else []):
        out.extend(bytes(-len(out) % 16) + zlib.compress(s, 9))
    return bytes(out)


def made_archive(path, resources):
    data = bytearray(MAGIC + b"\x01" * (PAGE - 4))
    for r in resources:
        data.extend(r + bytes(-len(r) % PAGE))
    path.write_bytes(data)


def selftest():
    failed = []

    def expect(what, ok, detail=""):
        print(("pass  " if ok else "FAIL  ") + what + ("" if ok else f"  -> {detail}"))
        if not ok:
            failed.append(what)

    with tempfile.TemporaryDirectory(prefix="vinco-index-") as temp:
        home = pathlib.Path(temp)
        said = []
        vehicles = "# a line about the table\nname\tbody\tbed\trim\ttyre\twheels_from\ncart\tcart_hi\t\trim_hi\ttyre_hi\tlist\nboat\tboat_hi\t\t\t\tnone\n"
        heads = "key\ttitle\tkind\tmodel\tnumber\tleave_out\tlend\texpected_parts\n"
        weapons = (heads + "0000BEEF\tTest rifle\tfamily\tw_ar_test_01_hi\t2\tpgrip\tmag=w_at_mag_hi\t~receiver_01_hi ~barrel_02_hi w_at_mag_hi ~stock_01_hi ~sight_f_01_hi\n"
                   "000000AB\tTest grenade\tfamily\tw_ex_bang_01_hi\t1\t\t\tw_ex_bang_body_01_hi\n00000011\tTest hammer\tsingle\tprop_hammer\t\t\t\t\n"
                   "0000AAAA\tTest unknown\t-\t-\t\t\t\t\n")
        gun = [made_model("w_ar_test_01_hi", ["root", "wap_receiver", "wap_scope", "wap_pgrip"]),
               made_model("w_ar_test_01_receiver_01_hi", ["aap_receiver", "wap_barrel", "wap_mag", "wap_stock", "wap_receiver"], split=True),
               made_model("w_ar_test_01_barrel_01_hi", ["aap_barrel"]), made_model("w_ar_test_01_barrel_02_hi", ["aap_barrel", "wap_sight_f", "wap_muzzle"], graphics=b"\1" * 70000, behind=True),
               made_model("w_ar_test_01_barrel_02_dmg_hi", ["aap_barrel"]), made_model("w_ar_test_01_stock_01_hi", ["aap_stock"]), made_model("w_ar_test_01_nostock_02_hi", ["aap_stock"]),
               made_model("w_ar_test_01_scope_01_hi", ["aap_scope"]), made_model("w_ar_test_01_pgrip_01_hi", ["aap_pgrip"]), made_model("w_ar_test_01_sight_f_01_hi", ["aap_sight_f"]),
               made_model("w_at_mag_hi", ["aap_mag"]), made_model("w_ex_bang_01_hi", ["wap_body"]), made_model("w_ex_bang_body_01_hi", ["aap_body"]), made_model("Prop_Hammer")]
        cars = [made_model("cart_hi", graphics=b"\2" * 65536), made_model("rim_hi"), made_model("tyre_hi", ending=""), made_model("boat_hi", ending=".#ft"), made_model("somebody_else_hi")]

        def attempt(levels=cars, data=gun, v=vehicles, w=weapons, check=False, clean=True, processes=1, span=None, build="7.7"):
            made_archive(home / "levels.rpf", levels)
            made_archive(home / "data.rpf", data)
            (home / "vehicles.tsv").write_text(v, encoding="utf-8")
            (home / "weapons.tsv").write_text(w, encoding="utf-8")
            out = home / "result" / "index.inc"
            if clean:
                out.unlink(missing_ok=True)
            said.clear()
            code = run(home, home, out, span, processes, build, check, said.append)
            return code, (out.read_text(encoding="utf-8") if out.exists() else None), "\n".join(said)

        code, text, log = attempt()
        expect("a good run writes the file", code == 0 and text is not None, log)
        text = text or ""
        rows = re.findall(r'^\{"(\w+)",(\d),(\d+),(\d+),(\d+),(\d+)\},$', text, re.M)
        names = [r[0] for r in rows]
        expect("only what is used, sorted by name", names == sorted(names) and "w_ar_test_01_barrel_01_hi" not in names and "somebody_else_hi" not in names and "prop_hammer" in names, names)
        by = {r[0]: [int(x) for x in r[1:]] for r in rows}
        packed = {name_of(system_part_of(r)): len(r) for r in cars + gun}
        expect("packed lengths end with the last stream", all(by[n][2] == packed[n] for n in names), (by, packed))
        expect("place and archive", by["cart_hi"][:2] == [0, 1] and by["w_ar_test_01_hi"][:2] == [1, 1], by)
        expect("graphics part apart", by["cart_hi"][4] == 65536 and by["w_ar_test_01_barrel_02_hi"][4] == 70000 and by["boat_hi"][4] == 0, by)
        expect("a system part in two streams is one", by["w_ar_test_01_receiver_01_hi"][3] > 65536 and by["w_ar_test_01_receiver_01_hi"][4] == 0, by)
        at = {n: i for i, n in enumerate(names)}
        expect("vehicles by name, -1 for none", f'{{"boat",{at["boat_hi"]},-1,-1,-1}},\n{{"cart",{at["cart_hi"]},-1,{at["rim_hi"]},{at["tyre_hi"]}}},' in text, text)
        order = ["w_ar_test_01_hi", "w_ar_test_01_receiver_01_hi", "w_ar_test_01_barrel_02_hi", "w_at_mag_hi", "w_ar_test_01_stock_01_hi", "w_ar_test_01_sight_f_01_hi"]
        expect("parts with their tones", "".join(f"{{{at[n]},{t}}}," for n, t in zip(order, (3, 3, 2, 1, 1, 2))) in text, text)
        expect("items sorted by hash", re.findall(r"^\{0x(\w+),(\d+),(\d+)\}", text, re.M) == [("00000011", "0", "1"), ("000000AB", "1", "2"), ("0000BEEF", "3", "6")], text)
        expect("a weapon without a model is named", "// Left out, its model is not known: 0000AAAA Test unknown" in text, text)
        expect("the head says build and sizes", "// Game build 7.7; levels.rpf " in text and f"data.rpf {(home / 'data.rpf').stat().st_size} bytes." in text, text[:300])
        expect("the same input gives the same bytes, also with two processes", attempt(processes=2)[1] == text)
        code, _, log = attempt(check=True, clean=False, build="")
        expect("--check finds nothing to say", code == 0, log)
        code, now, log = attempt(levels=[made_model("filler_hi")] + cars, check=True, clean=False, build="")
        expect("--check sees a moved model and writes nothing", code == 1 and now == text and "DIFFERS" in log, log)
        expect("--range leaves out what lies outside", (r := attempt(span=(0, 2 * PAGE)))[0] == 1 and "boat_hi: not in the archives" in r[2], r)

        def refused(what, needle, **how):
            code, text, log = attempt(**how)
            expect(what, code == 1 and text is None and needle in log, log)

        refused("a missing model", "tyre_hi: not in the archives", levels=cars[:2] + cars[3:])
        refused("a missing root", "w_ex_bang_01_hi: not in the archives", data=[g for g in gun if g != gun[11]])
        refused("two of one name that differ", "boat_hi: stands there 2 times", levels=cars + [made_model("boat_hi", fill=9)])
        code, twice, log = attempt(levels=cars + [cars[3]])
        expect("two of one name that are equal: the first counts", code == 0 and re.search(r'"boat_hi",0,4,', twice or ""), log)
        hurt = bytearray(cars[0])
        hurt[-1] ^= 1  # the checksum of the last stream
        refused("a damaged stream", "cart_hi: damaged at levels.rpf 0x1000", levels=[bytes(hurt)] + cars[1:])
        refused("a walk that gives other parts", "Test rifle: the sockets give", w=weapons.replace("~barrel_02_hi", "~barrel_01_hi"))
        refused("a hash twice in the table", "stands there twice", w=weapons + "00000011\tAgain\tsingle\tprop_hammer\t\t\t\t\n")
        refused("an unknown kind", "kind 'pair'", w=weapons.replace("single", "pair"))
        attempt()
        (home / "levels.rpf").write_bytes(b"nothing of the kind" * 1000)
        said.clear()
        expect("a file that is no archive", run(home, home, home / "x.inc", None, 1, "1", False, said.append) == 1 and "not an archive" in "\n".join(said), said)
    print(f"make_model_index selftest: {'PASS' if not failed else 'FAIL'}, {len(failed)} failed")
    return 1 if failed else 0


def system_part_of(resource):
    """For the selftest: the structures of a made resource, unpacked in the plain way."""
    unpack = zlib.decompressobj()
    first = unpack.decompress(resource[16:])
    if not is_main(first):
        return first
    at = 16 + -(-(len(resource) - 16 - len(unpack.unused_data)) // 16) * 16
    return first + zlib.decompressobj().decompress(resource[at:])


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--game-dir", type=pathlib.Path)
    p.add_argument("--range", dest="span")
    p.add_argument("--build", default="")
    p.add_argument("--check", action="store_true")
    p.add_argument("--processes", type=int, default=min(10, max(1, (os.cpu_count() or 2) // 2)))
    p.add_argument("--tables", type=pathlib.Path, default=ROOT / "tools" / "studio_models")
    p.add_argument("--out", type=pathlib.Path, default=ROOT / "studio" / "data" / "model_index.inc")
    p.add_argument("--selftest", action="store_true")
    a = p.parse_args()
    if a.selftest:
        return selftest()
    if not a.game_dir:
        p.error("--game-dir is missing")
    if not a.build and not a.check:
        p.error("--build is missing: the version of the game these files are from")
    span = None
    if a.span:
        m = re.fullmatch(r"(0x[0-9A-Fa-f]+|\d+)-(0x[0-9A-Fa-f]+|\d+)", a.span)
        if not m or int(m[1], 0) >= int(m[2], 0):
            p.error("--range is two numbers with a minus between them, the smaller one first")
        span = int(m[1], 0), int(m[2], 0)
    return run(a.game_dir, a.tables, a.out, span, a.processes, a.build, a.check)


if __name__ == "__main__":
    sys.exit(main())
