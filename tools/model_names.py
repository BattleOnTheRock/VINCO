#!/usr/bin/env python3
"""Makes the list of model names (VINCO_ModelNames.tsv) from open lists and from what our own logger has seen in the game.

    python -I tools/model_names.py --index <gta6-hash-database>/data/community --kerosene <Kerosene>/data --riptide <Riptide>/data
                                   [--vehicles ...] [--groups ...] [--seen ...] [--catalog ...] [--out ...] [--old <another list>] [--check]
    python -I tools/model_names.py --self-test

The three folders are downloaded by hand and lie outside of the source: data/README.md says where from and which version. What stands in
[] has its place in the source. --old compares with another list and prints what went, what came and whose group changed.
--check writes nothing; exit code 1 when the file is not what this program would write. No network.

A name is a fact of the game, and it proves itself: the 64-bit key the game uses for a model is a checksum of its name. What is taken:
  vehicles         every vehicle of Kerosene's list, which was read from the game's own archives (327 of 327)
  people, animals  every model of Kerosene's list; a name that starts with "cr", one letter and "_" is an animal, "shops_" is an object
  objects          names of the index that carry the tag "game-files", have no dot, start with "prop_" or "mint_" and are no level of
                   detail; with them the names of Riptide's props.txt and of Kerosene's objects.txt
  names_seen.txt   names no list has. Each must be in the catalogue our own logger wrote in the running game, else the program stops
Only the tag "game-files" of the index counts: its maker says that the lists behind some other tags have no licence.
"""
import argparse
import collections
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import shared  # noqa: E402  (run with -I, so the folder of the tools is not searched by itself)

MASK = 0xFFFFFFFFFFFFFFFF
# versions of a model for the distance; nobody wants to place them
DETAIL = re.compile(r"_(hd|lod|slod\d*|sslod|slo|hi|mid|low|coll|children\d+|batchs?lod\d*)$|_(slod|lod|hd|batchs?lod)\d*_")
PLAIN = re.compile(r"[a-z0-9_]{2,80}")


def spawn_key(name):
    """Lower half of MurmurHash3 x64 128 with seed 0 over the name in small letters."""
    data = name.lower().encode()
    c1, c2, h1, h2 = 0x87C37B91114253D5, 0x4CF5AD432745937F, 0, 0

    def turn(x, r):
        return ((x << r) | (x >> (64 - r))) & MASK

    def mix(k):
        k ^= k >> 33
        k = k * 0xFF51AFD7ED558CCD & MASK
        k ^= k >> 33
        k = k * 0xC4CEB9FE1A85EC53 & MASK
        return k ^ k >> 33

    whole = len(data) // 16 * 16
    for at in range(0, whole, 16):
        a, b = int.from_bytes(data[at:at + 8], "little"), int.from_bytes(data[at + 8:at + 16], "little")
        h1 = (turn(h1 ^ turn(a * c1 & MASK, 31) * c2 & MASK, 27) + h2) * 5 + 0x52DCE729 & MASK
        h2 = (turn(h2 ^ turn(b * c2 & MASK, 33) * c1 & MASK, 31) + h1) * 5 + 0x38495AB5 & MASK
    rest = data[whole:]
    h2 ^= turn(int.from_bytes(rest[8:], "little") * c2 & MASK, 33) * c1 & MASK
    h1 ^= turn(int.from_bytes(rest[:8], "little") * c1 & MASK, 31) * c2 & MASK
    h1, h2 = h1 ^ len(data), h2 ^ len(data)
    h1 = h1 + h2 & MASK
    h2 = h2 + h1 & MASK
    h1, h2 = mix(h1), mix(h2)
    return h1 + h2 & MASK


def lines(path):
    for text in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if text and not text.startswith("#"):
            yield text


def bar_list(path):
    """Lists of the form group|name|...|title=Shown name: name -> (group, shown name)."""
    out = {}
    for text in lines(path):
        cells = text.split("|")
        if len(cells) < 2 or not PLAIN.fullmatch(cells[1].strip().lower()):
            continue
        shown = next((c.split("=", 1)[1].strip() for c in cells[2:] if c.startswith(("title=", "name="))), "")
        out.setdefault(cells[1].strip().lower(), (cells[0].strip(), shown))
    return out


def index_objects(folder):
    out = set()
    files = sorted(folder.glob("hashes_?.tsv"))
    if len(files) != 16:
        raise SystemExit(f"{folder}: 16 files hashes_0.tsv to hashes_f.tsv expected, {len(files)} found")
    for path in files:
        for text in lines(path):
            cells = text.split("\t")
            if len(cells) < 3 or "game-files" not in cells[2].split(","):
                continue
            for name in re.split(r"[|;, ]+", cells[1].lower()):
                if name.startswith(("prop_", "mint_")) and PLAIN.fullmatch(name) and not DETAIL.search(name):
                    out.add(name)
    return out


class Groups:
    """The lines of model_groups.tsv in their order; the first that fits a name wins."""

    def __init__(self, path):
        self.rank, self.starts, self.parts = {}, collections.defaultdict(list), collections.defaultdict(list)
        for number, text in enumerate(lines(path)):
            cells = text.split("\t")
            if cells == ["from", "match", "group"]:
                continue
            if len(cells) != 3:
                raise SystemExit(f"{path.name}: three columns expected: {text}")
            source, match, group = cells
            if source.endswith("-start"):
                self.starts[source[:-6]].append((number, match, group))
            elif source.endswith("-part"):
                self.parts[source[:-5]].append((number, match, group))
            else:
                self.rank.setdefault((source, match), (number, group))

    def of(self, kind, name, also=()):
        """also: pairs of list and group in it, for example ("riptide", "Lights")."""
        found = [self.rank[pair] for pair in also if pair in self.rank]
        found += [self.rank[(kind + "-word", w)] for w in re.split(r"[0-9_]+", name) if (kind + "-word", w) in self.rank]
        words = name.split("_")
        for number, match, group in self.starts[kind]:
            # a start without "_" is the first word ("a", "cs") or its first letters when it is two letters or more and the kind is animal
            if name.startswith(match) if match.endswith("_") or kind == "animal" else words[0] == match:
                found.append((number, group))
        found += [(number, group) for number, match, group in self.parts[kind] if match in name]
        return min(found)[1] if found else ""


def build(a):
    kero_people, kero_objects = bar_list(a.kerosene / "peds.txt"), bar_list(a.kerosene / "objects.txt")
    kero_vehicles, rip = bar_list(a.kerosene / "vehicles.txt"), bar_list(a.riptide / "props.txt")
    shown = {}
    for text in lines(a.vehicles):
        cells = text.split("\t")
        if len(cells) >= 3 and cells[2] and cells[1] != "model":
            shown[cells[1].lower()] = cells[2]
    kinds = {"vehicle": set(kero_vehicles), "object": index_objects(a.index), "animal": set(), "ped": set()}
    kinds["object"] |= {n for n in set(rip) | set(kero_objects) if not DETAIL.search(n)}
    for name in kero_people:
        kinds["animal" if re.match(r"cr[a-z]_", name) else "object" if name.startswith("shops_") else "ped"].add(name)
    catalog = {}
    for text in lines(a.catalog):
        cells = text.split("\t")
        if len(cells) >= 3 and cells[1] == "spawn_key64":
            catalog[int(cells[2], 16)] = cells[0]
    for name in (t.strip() for t in lines(a.seen)):
        kind = catalog.get(spawn_key(name))
        if not kind:
            raise SystemExit(f"{a.seen.name}: {name} is not in {a.catalog.name}: only names our own logger has seen belong here")
        kinds["animal" if re.match(r"cr[a-z]_", name) else kind].add(name)
    groups = Groups(a.groups)
    rows, keys = [], {}
    for kind in ("vehicle", "ped", "animal", "object"):
        for name in sorted(kinds[kind]):
            key = spawn_key(name)
            if key in keys:
                raise SystemExit(f"{name} and {keys[key]} have the same key")
            keys[key] = name
            if kind == "vehicle":
                label, group = shown.get(name) or kero_vehicles[name][1], groups.of(kind, name, [("vehicle", kero_vehicles[name][0])])
            elif kind == "object":
                label = ""
                group = groups.of("prop", name, [("riptide", rip.get(name, ("", ""))[0]), ("kerosene", kero_objects.get(name, ("", ""))[0])])
            else:
                label, group = kero_people.get(name, ("", ""))[1], groups.of(kind, name)
            rows.append((kind, "spawn_key64", f"0x{key:016X}", f"{label} ({name})" if label else name, group))
    return rows


def problems(rows):
    seen, out = set(), []
    for kind, how, key, name, group in rows:
        if (kind, key) in seen:
            out.append(f"twice: {name}")
        seen.add((kind, key))
        if not re.fullmatch(r"0x[0-9A-F]{16}", key) or len(name.encode()) > 120 or "\t" in name or not re.fullmatch(r"[a-z0-9-]{0,24}", group):
            out.append(f"bad row: {name}")
    # keys read in the running game (our log, 2026-12-08 to 11)
    for kind, key, name in (("vehicle", "0x81C17FD1616D25F4", "akane"), ("ped", "0xAC322D97811B1901", "cs_mia_caminos"), ("animal", "0xC938B3B02E22482C", "crb_pigeon_rock_m_00"),
                            ("object", "0x12A9C71EF5A236F6", "prop_am_atm_bankofliberty_01a")):
        if (kind, key) not in seen:
            out.append(f"missing: {name}, seen in the game")
    return out


def compare(rows, path):
    plain = lambda name: name[name.rindex("(") + 1:-1] if name.endswith(")") else name
    old = {}
    for text in lines(path):
        cells = text.split("\t")
        old[(cells[0], plain(cells[3]))] = (cells[3], cells[4] if len(cells) > 4 else "")
    new = {(r[0], plain(r[3])): (r[3], r[4]) for r in rows}
    for kind in ("vehicle", "ped", "animal", "object"):
        a, b = {k for k in old if k[0] == kind}, {k for k in new if k[0] == kind}
        both = a & b
        same = sum(old[k][1].split("-")[0] == new[k][1] for k in both)
        print(f"{kind}: old {len(a)}, new {len(b)}, gone {len(a - b)}, added {len(b - a)}; with a name to show {sum(1 for k in a if '(' in old[k][0])} -> {sum(1 for k in b if '(' in new[k][0])}; "
              f"with a group {sum(1 for k in a if old[k][1])} -> {sum(1 for k in b if new[k][1])}, same group {same} of {len(both)}")
        if len(a - b) < 80:
            print("   gone:", ", ".join(sorted(k[1] for k in a - b)) or "-")


def self_test():
    ok = spawn_key("akane") == 0x81C17FD1616D25F4 and spawn_key("cs_mia_caminos") == 0xAC322D97811B1901
    ok = ok and spawn_key("Crb_Duck_Mottled_M_00") == 0x13ABF047DDA07FBD  # 21 letters: more than one block
    ok = ok and bool(DETAIL.search("prop_am_aerial_01a_batchlod")) and bool(DETAIL.search("prop_x_slod2_a")) and not DETAIL.search("prop_am_highchair_01a")
    ok = ok and problems([("vehicle", "spawn_key64", "0x81c1", "a", "")]) != []
    print("self-test", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    places = {"vehicles": HERE.parent / "data/reference/nothgm/vehicles.tsv", "groups": HERE / "model_groups.tsv", "seen": HERE / "names_seen.txt",
              "catalog": HERE.parent / "VINCO_BaseCatalog.tsv", "out": HERE.parent / "VINCO_ModelNames.tsv"}
    for name in ("index", "vehicles", "kerosene", "riptide", "groups", "seen", "catalog", "out", "old"):
        p.add_argument("--" + name, type=pathlib.Path, default=places.get(name))
    p.add_argument("--check", action="store_true")
    p.add_argument("--self-test", action="store_true")
    a = p.parse_args()
    if a.self_test:
        return self_test()
    missing = [n for n in ("index", "kerosene", "riptide") if getattr(a, n) is None]
    if missing:
        p.error("needed: --" + " --".join(missing))
    rows = build(a)
    faults = problems(rows)
    if faults:
        print("\n".join(faults))
        return 1
    head = ("# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\tclass\n"
            "# Made by tools/model_names.py: do not edit. The key is a checksum of the name (lower half of MurmurHash3 x64 128, small letters).\n"
            "# Names and shown names: gta6-hash-database (NotHGM) and Kerosene with its fork Riptide (ACDevkit and the Kerosene contributors), all MIT, texts in NOTICE.md. Changed: chosen, joined, sorted into groups of our own. This file stays under the MIT licence.\n"
            "# Groups: vehicles by the archives of the game, everything else by our own table (tools/model_groups.tsv).\n")
    text = head + "".join("\t".join(r).rstrip("\t") + "\n" for r in rows)
    if a.check:
        same = a.out.exists() and a.out.read_bytes() == text.encode("utf-8")
        print(f"{a.out.name}:", "in order" if same else "not what this program writes")
        return 0 if same else 1
    if a.old and a.old.resolve() == a.out.resolve():
        compare(rows, a.old)  # before it is written over
    shared.write_whole(a.out, text)
    count = collections.Counter(r[0] for r in rows)
    print(f"{a.out.name}: {len(rows)} models:", ", ".join(f"{count[k]} {k}s" for k in ("vehicle", "ped", "animal", "object")))
    if a.old and a.old.resolve() != a.out.resolve():
        compare(rows, a.old)
    return 0


if __name__ == "__main__":
    sys.exit(main())
