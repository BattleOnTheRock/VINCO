"""The bytes that show the menu a routine of the game is where it looks for it: menu/game/first_bytes.h.

Usage: python -I tools/first_bytes.py <game program> [--check] [--table <file>]

The rule is in the head of the table: the first 16 bytes of every place, and "??" for a byte that depends on where Windows loads the
program. This takes them out of your own copy of the game (game_scarlett_master.exe, only read) and writes them into the table; with
--check it writes nothing and says which rows differ. Names and addresses are the table's own and stay as they are.
It also says when two places begin with the same 16 bytes: they are told apart by their address alone.

Which column of a row it fills is decided by the program's own time stamp, looked up in menu/compat.h. Another build changes nothing.
Exit code: 0 done or as it should be, 1 --check found a difference, 2 this program or this table cannot be used.
Needs nothing but Python itself.
"""
import argparse
import mmap
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TABLE = ROOT / "menu" / "game" / "first_bytes.h"
BUILDS = ROOT / "menu" / "compat.h"
COUNT = 16  # bytes of each place
FEW = 8     # with fewer than so many compared bytes a row shows little
MOVED = {0: 0, 1: 2, 2: 2, 3: 4, 10: 8}  # kind of a relocation -> how many bytes Windows may change there; 0 only fills up a block

ROW = re.compile(r'^    \{"(\w+)", (0x[0-9A-F]+), \{(.*)\}\},(?=\r?$)', re.M)  # a checkout may give the table lines that end with CR LF: they stay as they are
SPOT = re.compile(r'\{(0x[0-9A-F]+), code\("([^"]*)"\)\}')


class Unusable(Exception):
    pass


class Program:
    """A program of 64 bits as it lies on the disk."""

    def __init__(self, data):
        self.data = data
        pe = self.number("<I", 0x3C) if data[:2] == b"MZ" else 0
        if not pe or data[pe:pe + 4] != b"PE\0\0" or self.number("<H", pe + 24) != 0x20B:
            raise Unusable("this is no program of 64 bits")
        sections, self.stamp = struct.unpack_from("<HI", data, pe + 6)
        size = self.number("<H", pe + 20)
        first = pe + 24 + size
        self.sections = [struct.unpack_from("<IIII", data, first + 40 * i + 8) for i in range(sections)]  # size and place in memory, then in the file
        self.moved = self.relocations(pe + 24, self.number("<I", pe + 24 + 108))

    def number(self, form, at):
        return struct.unpack_from(form, self.data, at)[0]

    def bytes_at(self, rva, count):
        for size, start, in_file, at in self.sections:
            if start <= rva and rva + count <= start + min(in_file, size or in_file):
                return self.data[at + rva - start:at + rva - start + count]
        raise Unusable(f"0x{rva:07X} is not in this program")

    def relocations(self, head, directories):
        """Every byte that Windows changes when it loads the program somewhere else than it was made for."""
        place, size = struct.unpack_from("<II", self.data, head + 112 + 5 * 8) if directories > 5 else (0, 0)
        if not place or not size:
            return set()
        table, moved, at = self.bytes_at(place, size), set(), 0
        while at + 8 <= size:
            page, length = struct.unpack_from("<II", table, at)
            if length < 8 or at + length > size:
                raise Unusable("its table of relocations cannot be read")
            for (entry,) in struct.iter_unpack("<H", table[at + 8:at + length - length % 2]):
                kind = entry >> 12
                if kind not in MOVED:
                    raise Unusable(f"its table of relocations has a kind {kind}, which is not known here")
                start = page + (entry & 0xFFF)
                moved.update(range(start, start + MOVED[kind]))
            at += length
        return moved

    def first_bytes(self, rva):
        return " ".join("??" if rva + i in self.moved else f"{b:02X}" for i, b in enumerate(self.bytes_at(rva, COUNT)))


def column_of(stamp, builds):
    """Which column of the table belongs to a program with this time stamp."""
    known = re.findall(r'^    \{(\d+)u, "([^"]+)"', builds.read_text(encoding="utf-8"), re.M)
    for column, (number, _) in enumerate(known):
        if int(number) == stamp:
            return column
    raise Unusable(f"this is another build of the game (time stamp {stamp}); the menu knows " + ", ".join(f"{name} ({number})" for number, name in known))


def filled(text, program, column):
    """The table with the bytes of this program, and what there is to say about its rows: (table, rows, differences, notes)."""
    differs, notes, seen, rows = [], [], {}, 0

    def row(match):
        nonlocal rows
        name, spots = match[1], list(SPOT.finditer(match[3]))
        if column >= len(spots):
            raise Unusable(f'the row "{name}" has no place for this build')
        rows += 1
        spot = spots[column]
        want = program.first_bytes(int(spot[1], 16))
        if spot[2] != want:
            differs.append(f'"{name}" at {spot[1]}: the table has {spot[2] or "nothing"}, the program has {want}')
        if want in seen:
            notes.append(f'"{name}" and "{seen[want]}" begin with the same {COUNT} bytes: only the address tells them apart')
        seen.setdefault(want, name)
        if (left := COUNT - want.count("??")) < FEW:
            notes.append(f'"{name}": only {left} bytes can be compared')
        start = match.start(3) + spot.start(2) - match.start()
        whole = match[0]
        return whole[:start] + want + whole[start + len(spot[2]):]

    # Every line with an address and bytes has to be a row: one that is written in another way would otherwise be left out without a word.
    lines = [(n, line) for n, line in enumerate(text.splitlines(), 1) if line.lstrip().startswith("{") and "code(" in line]
    if odd := [n for n, line in lines if not ROW.match(line)]:
        raise Unusable(f"{len(odd)} rows of the table cannot be read, the first in line {odd[0]}")
    new = ROW.sub(row, text)
    if not rows or rows != len(lines):
        raise Unusable(f"only {rows} of the {len(lines)} rows of the table were found" if lines else "there is no row in the table")
    return new, rows, differs, notes


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("program", type=pathlib.Path, help="game_scarlett_master.exe, your own copy")
    ap.add_argument("--check", action="store_true", help="only compare")
    ap.add_argument("--table", type=pathlib.Path, default=TABLE, help="another table")
    ap.add_argument("--builds", type=pathlib.Path, default=BUILDS, help="another list of builds")
    args = ap.parse_args(argv)
    try:
        text = args.table.read_bytes().decode("utf-8")
        with open(args.program, "rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
            program = Program(data)
            new, rows, differs, notes = filled(text, program, column_of(program.stamp, args.builds))
    except (Unusable, OSError, ValueError, struct.error) as why:  # ValueError: an empty file, or a table that is no text
        print(f"first_bytes: {why}")
        return 2
    for line in notes:
        print("note: " + line)
    if args.check:
        for line in differs:
            print("differs: " + line)
        print(f"first_bytes: {'FAIL' if differs else 'PASS'}, {rows} rows, {len(differs)} differ")
        return 1 if differs else 0
    if new != text:
        args.table.write_bytes(new.encode("utf-8"))
    print(f"first_bytes: {rows} rows, {len(differs)} written anew")
    return 0


if __name__ == "__main__":
    sys.exit(main())
