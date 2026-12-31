"""Makes every list of the game's natives out of the NativeDB, so that a correction counts everywhere.

Usage: python -I tools/native_lists.py [--check] [--out FOLDER]

Reads   data/natives-<build>.json            the database, never changed by us
        data/natives-compat-<build>.json     old names (_0x...) of natives that have a name today
        data/natives-corrections.tsv         what we know better: name, id, place ("ret" or number of the parameter), type, seen.
                                             name is always the database's. With the place "name" the type is a name of our own for a
                                             native whose name says something else than it does: it begins with VINCO_, so that nobody
                                             takes it for one of the game's makers, and the database's goes on as an old name
Writes  sdk/vinco/natives.h                  a C++ function for each native
        hook/native_table.inc                names and kinds of values for the hook's name table
        menu/luanatives.h                    what vh.native of the Lua mods can call

--check writes nothing and ends with 1 when a list is not what would be written. --out writes (or checks) below another folder.
Data that does not add up stops the tool before anything is written. Other tools take the natives from read_natives().
"""
import argparse
import csv
import dataclasses
import json
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shared  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD = "1794606036"
DATABASE, OLD_NAMES, CORRECTIONS = f"natives-{BUILD}.json", f"natives-compat-{BUILD}.json", "natives-corrections.tsv"
CREDIT = "GTA VI NativeDB 0.6.0 of ScriptHook VI by modpapi and its contributors, CC BY 4.0, https://creativecommons.org/licenses/by/4.0/"


@dataclasses.dataclass(frozen=True)
class Kind:
    cells: int      # 64-bit cells it takes as an argument
    cpp: str        # its type in natives.h
    lua: str        # its letter in luanatives.h
    table: str      # its letter in native_table.inc ("" for uint64: the database's word stays there)


KINDS = {
    "int": Kind(1, "int", "i", "i"),
    "uint": Kind(1, "Hash", "h", "h"),
    "float": Kind(1, "float", "f", "f"),
    "bool": Kind(1, "BOOL", "b", "b"),
    "any": Kind(1, "Any", "a", "a"),
    "entity": Kind(2, "Entity", "E", "e"),
    "vector3": Kind(2, "Vector3", "V", "v"),
    "uint64": Kind(1, "uint64_t", "a", ""),     # only as a result, only in corrections
}
NOTHING = Kind(0, "void", "v", "")


OURS = "VINCO_"         # how a name of our own begins
OURS_SURE = {"in the game": "ours-seen", "not confirmed": "ours-unconfirmed"}  # how "seen" begins, and the word for it in the lists


class Fault(Exception):
    """The data does not add up."""


@dataclasses.dataclass
class Native:
    space: str              # ENTITY
    name: str               # GET_ENTITY_COORDS
    id: int
    params: list            # words of KINDS
    ret: str                # a word of KINDS, "" for no result, or "cellsN" for N raw cells
    ret_in_database: str    # the same before the corrections
    confidence: str
    deny: bool              # it ends the game on purpose
    now: str = ""           # only for an old name: the name of today, NAMESPACE::NAME

    @property
    def full(self): return f"{self.space}::{self.name}"


@dataclasses.dataclass
class Natives:
    build: dict             # exe, version, pe_timestamp
    today: list             # one Native for each function of the game
    old: list               # one more for each old name


def raw_cells(word):
    m = re.fullmatch(r"cells([1-9][0-9]?)", word)
    return int(m[1]) if m else 0


def result(word):
    """The kind of a result. Of raw cells a caller gets the first one."""
    if not word:
        return NOTHING
    n = raw_cells(word)
    return dataclasses.replace(KINDS["any"], cells=n, table=f"c{n}") if n else KINDS[word]


def read_json(path):
    def once(pairs):
        seen = dict(pairs)
        if len(seen) != len(pairs):
            names = [k for k, _ in pairs]
            raise Fault(f"{path.name}: twice in one object: {', '.join(sorted({n for n in names if names.count(n) > 1})[:5])}")
        return seen
    try:
        return json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=once)
    except (OSError, ValueError) as e:
        raise Fault(f"{path}: cannot be read: {e}") from e


def read_id(text, whose):
    if not isinstance(text, str) or not re.fullmatch(r"0x[0-9A-Fa-f]{1,16}", text):
        raise Fault(f"{whose}: this is no id: {text!r}")
    return int(text, 16)


def is_word(text): return isinstance(text, str) and re.fullmatch(r"[A-Za-z_]\w*", text, re.ASCII) is not None


def native_of(name, row):
    if not is_word(name) or not is_word(row["namespace"]):
        raise Fault(f"{row['namespace']}::{name}: this is no name for C++")
    ret, params = row["ret"] or "", list(row["params"])
    for word in params + ([ret] if ret and not raw_cells(ret) else []):
        if word not in KINDS or word == "uint64":
            raise Fault(f"{name}: unknown type {word!r}")
    if (cells := sum(KINDS[p].cells for p in params)) != row["args"]:
        raise Fault(f"{name}: the parameters take {cells} cells, the database says {row['args']}")
    if not re.fullmatch(r"[a-z-]+", row["confidence"]):
        raise Fault(f"{name}: unknown confidence {row['confidence']!r}")
    return Native(row["namespace"], name, read_id(row["id"], name), params, ret, ret, row["confidence"], bool(row.get("deny")))


def correct(natives, path):
    """Lays our corrections over the natives (name -> Native). Gives back the natives under the names that ours took the place of."""
    try:
        with open(path, encoding="utf-8", newline="") as f:
            rows = list(csv.reader(f, delimiter="\t", quoting=csv.QUOTE_NONE))
    except (OSError, ValueError) as e:
        raise Fault(f"{path}: cannot be read: {e}") from e
    if not rows or rows[0] != ["name", "id", "place", "type", "seen"]:
        raise Fault(f"{path.name}: the first line has to name the columns name, id, place, type, seen")
    done, before_ours = set(), []
    for number, row in enumerate(rows[1:], 2):
        at = f"{path.name}, line {number}"
        if len(row) != 5 or not all(c.strip() for c in row):
            raise Fault(f"{at}: five filled columns are needed")
        name, id_text, place, word, seen = row
        if name not in natives:
            raise Fault(f"{at}: the database has no native {name}")
        native = natives[name]
        if read_id(id_text, at) != native.id:
            raise Fault(f"{at}: {name} has the id 0x{native.id:016X}, not {id_text}")
        if place == "name":
            if native.name != name:
                raise Fault(f"{at}: {name} is named twice")
            if not re.fullmatch(OURS + r"[A-Z0-9]+(_[A-Z0-9]+)*", word):
                raise Fault(f"{at}: a name of ours is written as {OURS}SET_SOMETHING, not {word!r}")
            if (sure := OURS_SURE.get(seen.split(":")[0])) is None:
                raise Fault(f"{at}: what was seen has to begin with {' or '.join(repr(s + ':') for s in OURS_SURE)}")
            if any(word == n.name for n in natives.values()):   # the hook's table has names without their namespace
                raise Fault(f"{at}: two natives with one name: {word}")
            before_ours.append(name)
            native.name, native.confidence = word, sure
            continue
        if word not in KINDS:
            raise Fault(f"{at}: unknown type {word!r}")
        # One way to write a number: with "01" beside "1" two rows could correct the same parameter.
        if place != "ret" and (not re.fullmatch(r"0|[1-9][0-9]?", place) or int(place) >= len(native.params)):
            raise Fault(f"{at}: {name} has no parameter {place}")
        if (name, place) in done:
            raise Fault(f"{at}: {name} {place} is corrected twice")
        done.add((name, place))
        if place == "ret":
            native.ret = word
            continue
        if word == "uint64":
            raise Fault(f"{at}: uint64 is only for results; for a parameter write any")
        before = native.params[int(place)]
        if KINDS[before].cells != KINDS[word].cells:
            raise Fault(f"{at}: {name}, parameter {place}: {word} takes another number of cells than {before}")
        native.params[int(place)] = word
    return before_ours


def old_name(native, space, name):
    return dataclasses.replace(native, space=space, name=name, params=list(native.params), now=native.full)


def read_natives(folder=ROOT / "data"):
    """All natives of the data files in this folder, checked and corrected. Raises Fault when something does not add up."""
    folder = pathlib.Path(folder)
    try:
        database, old = read_json(folder / DATABASE), read_json(folder / OLD_NAMES)
        build = {k: database["build"][k] for k in ("exe", "version", "pe_timestamp")}
        natives = {name: native_of(name, row) for name, row in database["natives"].items()}
        aliases = {name: (row["id"], row["namespace"], row["now"]) for name, row in old["aliases"].items()}
    except (KeyError, TypeError, AttributeError) as e:
        raise Fault(f"{folder}: the data has another form than expected: {type(e).__name__} {e}") from e
    ids = {}
    for n in natives.values():
        if ids.setdefault(n.id, n.name) != n.name:
            raise Fault(f"{n.name} and {ids[n.id]} have the same id 0x{n.id:016X}")
    renamed = [old_name(natives[name], natives[name].space, name) for name in correct(natives, folder / CORRECTIONS)]
    for name, (id_text, space, now) in aliases.items():
        if now not in natives:
            raise Fault(f"old name {name}: the database has no native {now}")
        if read_id(id_text, name) != natives[now].id:
            raise Fault(f"old name {name}: {now} has another id")
        if not is_word(name) or not is_word(space):
            raise Fault(f"{space}::{name}: this is no name for C++")
        renamed.append(old_name(natives[now], space, name))
    seen = set()
    for n in [*natives.values(), *renamed]:
        if n.full in seen:
            raise Fault(f"two natives with one name: {n.full}")
        seen.add(n.full)
    return Natives(build, list(natives.values()), renamed)


# ---- the three lists ----------------------------------------------------------------------------------------------------------

def cpp_header(data):
    spaces = {}
    for n in [*data.today, *data.old]:
        spaces.setdefault(n.space, []).append(n)
    b = data.build
    out = [
        "// Every native of the game as a C++ function. Made by tools/native_lists.py: do not edit.",
        f"// Source: {CREDIT};",
        "// changed: put into the form of C++ functions, types and some names corrected (data/natives-corrections.tsv). This file stays under CC BY 4.0.",
        "// How sure a name is stands above each function. verified: tried in the game. corroborated, inferred: the name follows from where the",
        "// function lies in the game's code. guide, scout, vi-natives: named by somebody else and not checked; guide-order-conflict: its place in",
        "// the code even speaks against the name. unnamed: _0x and the id. An old name goes on working beside the one of today.",
        "// VINCO_: a name of ours, not one of the game's makers, where the one it had says something else than the function does. ours-seen:",
        "// what it does was seen in the game; ours-unconfirmed: read in the game's code, not tried.",
        f"// Build: {b['exe']} {b['version']}, time stamp {b['pe_timestamp']}.",
        "#pragma once",
        '#include "invoke.h"',
    ]
    for space in sorted(spaces):
        out += ["", f"namespace {space} {{"]
        for n in sorted(spaces[space], key=lambda n: n.name):
            ret, more = result(n.ret).cpp, (f", old name of {n.now}" if n.now else "") + (", ends the game on purpose" if n.deny else "")
            takes = ", ".join(f"{KINDS[p].cpp} p{i}" for i, p in enumerate(n.params))
            gives = "".join(f", p{i}" for i in range(len(n.params)))
            asks = "bool" if ret == "BOOL" else ret     # BOOL is an int for the compiler, but the game fills only the lowest byte of a yes or no
            out += [f"\t// {n.confidence}{more}",
                    f"\tstatic inline {ret} {n.name}({takes}) {{ {'return ' if n.ret else ''}vh::invoke<{asks}>(0x{n.id:016X}ull{gives}); }}"]
        out.append("}")
    return "\n".join(out) + "\n"


def hook_table(data):
    out = [f"// Made by tools/native_lists.py: do not edit. Source: {CREDIT}; changed: only names, kinds of values and confidence, some types and names corrected. This file stays under CC BY 4.0."]
    for n in sorted(data.today, key=lambda n: n.name):
        # There is no letter for uint64: the watcher shows a value that does not fit its letter raw and whole.
        letters, ret = "".join(KINDS[p].table for p in n.params), n.ret_in_database if n.ret == "uint64" else n.ret
        out.append(f'{{0x{n.id:016X}ull, "{n.name}", "{letters}", "{result(ret).table}", "{n.confidence}"}},')
    return "\n".join(out) + "\n"


def lua_list(data):
    rows = sorted((n for n in [*data.today, *data.old] if not n.deny), key=lambda n: n.full.encode())
    out = ["// What vh.native of the Lua mods can call. Made by tools/native_lists.py: do not edit.",
           f"// Source: {CREDIT};",
           "// changed: only names, ids and kinds of values, types and some names corrected (data/natives-corrections.tsv), without those that end the game. This file stays under CC BY 4.0.",
           "// Sorted by the bytes of the name, for a search by halving. kinds: the result, then the arguments, one letter each: v nothing,",
           "// E entity, V vector, i int, h unsigned int, f float, b bool, a 64 bits as they are (of a longer result the first 64).",
           "#pragma once", "#include <cstdint>", "",
           "struct NativeRow { const char* name; uint64_t id; const char* kinds; };",
           "inline const NativeRow kNativeRows[] = {"]
    out += [f'    {{"{n.full}", 0x{n.id:016X}ull, "{result(n.ret).lua}{"".join(KINDS[p].lua for p in n.params)}"}},' for n in rows]
    return "\n".join([*out, "};"]) + "\n"


LISTS = {"sdk/vinco/natives.h": cpp_header, "hook/native_table.inc": hook_table, "menu/luanatives.h": lua_list}


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    a.add_argument("--check", action="store_true", help="write nothing; end with 1 when a list is not what would be written")
    a.add_argument("--out", type=pathlib.Path, default=ROOT, help="folder to write into or to check (default: this source)")
    a = a.parse_args(argv)
    try:
        data = read_natives()
        texts = {name: make(data) for name, make in LISTS.items()}
    except Fault as e:
        print(f"native_lists: {e}")
        return 1
    if a.check:
        def stands(path):   # a checkout may have changed the ends of the lines
            return path.exists() and path.read_bytes().replace(b"\r\n", b"\n") == texts[path.relative_to(a.out).as_posix()].encode("utf-8")
        old = [name for name in texts if not stands(a.out / name)]
        for name in old:
            print(f"native_lists: {name} is not current: run tools/native_lists.py")
        print(f"native_lists: {'FAIL' if old else 'PASS'} - {len(data.today)} natives, {len(data.old)} old names")
        return int(bool(old))
    for name, text in texts.items():
        print(f"native_lists: {name} {'written' if shared.write_whole(a.out / name, text) else 'is current'}")
    print(f"native_lists: {len(data.today)} natives, {len(data.old)} old names")
    return 0


if __name__ == "__main__":
    sys.exit(main())
