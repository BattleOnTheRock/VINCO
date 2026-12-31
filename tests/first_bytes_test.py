"""tools/first_bytes.py with a small made-up program, and with the user's own game file when VINCO_GAME_EXE names it (only read).
Run: python -I tests/first_bytes_test.py"""
import contextlib
import importlib.util
import io
import os
import pathlib
import re
import struct
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("first_bytes", ROOT / "tools" / "first_bytes.py")
fb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fb)
failed, passed = [], 0


def check(name, ok, why=""):
    global passed
    passed += bool(ok)
    if not ok:
        failed.append(f"{name}: {why}")


def run(*args):
    says = io.StringIO()
    with contextlib.redirect_stdout(says):
        code = fb.main([str(a) for a in args])
    return code, says.getvalue()


STAMP = 1700000000
CODE = bytes(range(1, 251)) + bytes(6)  # what stands at 0x1000 and after: 01 02 03 ...


def program(stamp=STAMP, moved=((10, 0x1024),), code=CODE, magic=0x20B, table=None, directories=16):
    """A program of 64 bits with two sections: code at 0x1000, and at 0x2000 the list of what depends on where it is loaded."""
    if table is None:
        entries = b"".join(struct.pack("<H", kind << 12 | place & 0xFFF) for kind, place in moved)
        entries += b"\0" * (len(entries) % 4)
        table = struct.pack("<II", 0x1000, 8 + len(entries)) + entries if moved else b""
    optional = bytearray(112 + 8 * 16)
    struct.pack_into("<H", optional, 0, magic)
    struct.pack_into("<I", optional, 108, directories)
    struct.pack_into("<II", optional, 112 + 5 * 8, 0x2000 if table else 0, len(table))
    head = b"MZ".ljust(0x3C, b"\0") + struct.pack("<I", 0x80)
    head = head.ljust(0x80, b"\0") + b"PE\0\0" + struct.pack("<HHIIIHH", 0x8664, 2, stamp, 0, 0, len(optional), 0x22) + optional
    for name, size, place, at in ((b".text", len(code), 0x1000, 0x400), (b".reloc", len(table), 0x2000, 0x800)):
        head += name.ljust(8, b"\0") + struct.pack("<IIIIIIHHI", size, place, 0x200, at, 0, 0, 0, 0, 0)
    return head.ljust(0x400, b"\0") + code.ljust(0x400, b"\0") + table.ljust(0x200, b"\0")


def table(*rows):
    return ("// a head\r\n#pragma once\r\ninline constexpr Row kRows[] = {\r\n" + "".join(f'    {{"{n}", 0x{r:07X}, {{{{0x{r:07X}, code("{b}")}}}}}},\r\n' for n, r, b in rows)
            + "};\r\n// a tail\r\n").replace("\r\n", "\n")


def hexes(first, count=16):
    return " ".join(f"{b:02X}" for b in CODE[first:first + count])


with tempfile.TemporaryDirectory(prefix="vinco-first-bytes-") as folder:
    folder = pathlib.Path(folder)
    exe, rows, builds = folder / "made-up.exe", folder / "rows.h", folder / "builds.h"
    exe.write_bytes(program())
    builds.write_text(f'    {{{STAMP}u, "1.0", "made up"}},\n', encoding="utf-8")
    more = ("--table", rows, "--builds", builds)

    # The rule: 16 bytes; what a relocation touches is left out, also where it begins before the place or ends behind it.
    rows.write_bytes(table(("first", 0x1000, ""), ("inside", 0x1021, "FF"), ("cut in front", 0x1028, hexes(0)), ("cut behind", 0x1018, "")).replace("cut in front", "cutInFront").replace("cut behind", "cutBehind").encode())
    code, says = run(exe, *more, "--check")
    before = rows.read_bytes()
    check("check finds an empty table", code == 1 and "FAIL, 4 rows, 4 differ" in says and '"first" at 0x0001000: the table has nothing' in says, says)
    code, says = run(exe, *more)
    after = rows.read_text(encoding="utf-8")
    check("writing says so", code == 0 and "4 rows, 4 written anew" in says, says)
    check("the table as before but for the bytes", re.sub(r'code\("[^"]*"\)', "", after) == re.sub(r'code\("[^"]*"\)', "", before.decode()), after)
    check("16 bytes from the place on", f'{{"first", 0x0001000, {{{{0x0001000, code("{hexes(0)}")}}}}}},' in after, after)
    open_ = "?? " * 7 + "??"
    check("a moved place in the middle", f'code("{hexes(0x21, 3)} {open_} {hexes(0x2C, 5)}")' in after, after)
    check("one that begins before", f'code("{open_[:11]} {hexes(0x2C, 12)}")' in after, after)
    check("one that ends behind", f'code("{hexes(0x18, 12)} {open_[:11]}")' in after, after)
    check("no other byte is left out", after.count("??") == 8 + 4 + 4, after)
    code, says = run(exe, *more, "--check")
    check("check passes now", code == 0 and "PASS, 4 rows, 0 differ" in says and "note" not in says, says)
    stamp = rows.stat().st_mtime_ns
    code, says = run(exe, *more)
    check("nothing to write, nothing written", code == 0 and "0 written anew" in says and rows.stat().st_mtime_ns == stamp, says)

    # A checkout with CR LF at the end of the lines, or with both kinds
    for name, old in (("CR LF", before.replace(b"\n", b"\r\n")), ("both kinds of line ends", before.replace(b"\n", b"\r\n", 5))):
        rows.write_bytes(old)
        code, says = run(exe, *more, "--check")
        check(f"{name}: check reads it", code == 1 and "FAIL, 4 rows, 4 differ" in says, says)
        code, says = run(exe, *more)
        new = rows.read_bytes()
        check(f"{name}: filled in", code == 0 and new.replace(b"\r\n", b"\n") == after.encode(), says)
        check(f"{name}: the lines end as before", [x.endswith(b"\r") for x in new.split(b"\n")] == [x.endswith(b"\r") for x in old.split(b"\n")], new)
        code, says = run(exe, *more, "--check")
        check(f"{name}: check passes", code == 0 and "PASS, 4 rows" in says, says)

    # One wrong byte
    rows.write_text(after.replace(hexes(0), hexes(0)[:-1] + "F"), encoding="utf-8", newline="\n")
    code, says = run(exe, *more, "--check")
    check("one wrong byte is found", code == 1 and says.count("differs: ") == 1 and '"first" at 0x0001000' in says, says)
    check("check writes nothing", hexes(0)[:-1] + "F" in rows.read_text(encoding="utf-8"), "")

    # The same 16 bytes twice; few bytes left
    exe.write_bytes(program(code=CODE[:16] * 4, moved=((10, 0x1040), (10, 0x1048))))
    rows.write_bytes(table(("one", 0x1000, ""), ("other", 0x1010, "")).encode())
    code, says = run(exe, *more)
    check("two places with the same bytes", code == 0 and '"other" and "one" begin with the same 16 bytes' in says, says)
    exe.write_bytes(program(moved=((10, 0x1000), (3, 0x1008))))
    rows.write_bytes(table(("few", 0x1000, "")).encode())
    code, says = run(exe, *more)
    check("a row that shows little", code == 0 and '"few": only 4 bytes can be compared' in says, says)

    # The column of a second build
    builds.write_text(f'    {{1u, "0.9", "older"}},\n    {{{STAMP}u, "1.0", "made up"}},\n', encoding="utf-8")
    rows.write_bytes(b'    {"moved", 0x0000500, {{0x0000500, code("AA")}, {0x0001002, code("")}}},\n')
    exe.write_bytes(program(moved=()))
    code, says = run(exe, *more)
    check("only the column of this build", code == 0 and rows.read_text() == f'    {{"moved", 0x0000500, {{{{0x0000500, code("AA")}}, {{0x0001002, code("{hexes(2)}")}}}}}},\n', says + rows.read_text())
    rows.write_bytes(table(("alone", 0x1000, "")).encode())
    code, says = run(exe, *more)
    check("a row without this column", code == 2 and "no place for this build" in says, says)
    builds.write_text(f'    {{{STAMP}u, "1.0", "made up"}},\n', encoding="utf-8")

    # What cannot be used changes nothing
    def refused(name, data, word, text=None):
        rows.write_bytes(table(("first", 0x1000, "")).encode() if text is None else text)
        exe.write_bytes(data)
        old = rows.read_bytes()
        for args in ((), ("--check",)):
            code, says = run(exe, *more, *args)
            check(name, code == 2 and word in says and rows.read_bytes() == old, f"{code} {says}")

    refused("another build", program(stamp=STAMP + 1), "another build")
    refused("a program of 32 bits", program(magic=0x10B), "no program of 64 bits")
    refused("no program", b"hello, this is a text", "no program of 64 bits")
    refused("a program that ends too soon", program()[:0x90], "first_bytes: ")
    refused("an empty file", b"", "first_bytes: ")
    refused("a place outside of it", program(), "0x0009000 is not in this program", table(("far", 0x9000, "")).encode())
    refused("a place at its last bytes", program(), "is not in this program", table(("edge", 0x10F8, "")).encode())
    refused("a relocation of an unknown kind", program(moved=((7, 0x1020),)), "kind 7")
    refused("a damaged list of relocations", program(table=struct.pack("<II", 0x1000, 0)), "cannot be read")
    refused("a table without rows", program(), "no row", b"// nothing\n")
    refused("a row in another shape", program(), "1 rows of the table cannot be read, the first in line 7", table(("first", 0x1000, "")).encode() + b'    {"odd", 0x1010, {{0x1010, code("")}} },\n')
    code, says = run(folder / "nobody.exe", *more)
    check("no such file", code == 2, says)
    exe.write_bytes(program(directories=5, table=b"\xFF" * 8))
    rows.write_bytes(table(("first", 0x1000, "")).encode())
    code, says = run(exe, *more)
    check("a program without that list", code == 0 and hexes(0) in rows.read_text(), says)

# ---- The menu's own table ------------------------------------------------------------------------------------------------
text = fb.TABLE.read_text(encoding="utf-8")
own = [(m[1], [s[2].split() for s in fb.SPOT.finditer(m[3])]) for m in fb.ROW.finditer(text)]
check("every row has 16 bytes", len(own) > 50 and all(len(b) == 16 and all(re.fullmatch(r"[0-9A-F]{2}|\?\?", x) for x in b) for _, spots in own for b in spots), [n for n, s in own if any(len(b) != 16 for b in s)])
check("the head says the rule and the tool", "always 16" in text and "tools/first_bytes.py" in text and "relocations" in text)
building = (ROOT / "docs" / "BUILDING.md").read_text(encoding="utf-8")
check("the page for builders names the tool", "tools/first_bytes.py" in building)
# No other list of such bytes beside it, neither in the menu nor in a stand-in game of the tests: that was the state in which every list had
# lengths of its own.
LISTED = re.compile(r"(?:\b(?:0x)?[0-9A-Fa-f]{2}\b(?:, ?| )){5,}(?:0x)?[0-9A-Fa-f]{2}\b")
rows_ = {n: spots[0] for n, spots in own}


def as_row(line):
    """The rows whose code a list of six bytes or more in this line begins with."""
    for m in LISTED.finditer(line):
        bytes_ = [b.upper() for b in re.findall(r"(?:0x)?([0-9A-Fa-f]{2})\b", m[0])][:16]
        yield from (n for n, row in rows_.items() if all(a in (b, "??") for a, b in zip(row, bytes_)))


check("such a list would be found", all(list(as_row(x)) == ["lockGive"] for x in ('g.hex(unlock, "48 8B 01 FF 49 10")', "{0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75}")))
SOURCE = {f: f.read_text(encoding="utf-8", errors="replace") for part in ("menu", "tests") for f in (ROOT / part).rglob("*.*") if f.suffix in (".h", ".inc", ".cpp") and f != fb.TABLE}
# The tests of the hook write down how functions usually begin: what fits several rows is none of them.
second = [f"{f.name}:{i} {hits[0]}" for f, t in SOURCE.items() for i, line in enumerate(t.splitlines(), 1)
          if (hits := list(as_row(line))) and (len(hits) == 1 or f.is_relative_to(ROOT / "menu"))]
check("no second list", not second, second)
# What else is compared by its bytes in the menu is code that it changes: the bytes it replaces.
CHANGED = {"weather_care.cpp": 2, "viewing.cpp": 1, "snow.cpp": 4}  # the last: a constant and what a car counts as, for as long as snow lies
found = {f.name: n for f, t in SOURCE.items() if f.is_relative_to(ROOT / "menu") and (n := len(re.findall(r'\bcode\("', re.sub(r"//.*", "", t))))}
check("bytes outside of the table only where code is changed", found == CHANGED, found)


def routines_without_row(data):
    """The numbers in the menu's source that are the first byte of a routine of the game, but have no row."""
    not_called = {0x00E9F40, 0x4F566A0,  # the getters of the two densities: a distance in them is changed (vhstate::Reader)
                  0x2370F50,             # the weather's update: is there a jump of the layer at its start?
                  0x4DF8430,             # only the address is compared
                  0x001A4E0, 0x0343A50, 0x5070B70, 0x020FF20, 0x0001200}  # no address at all: an offset, three colours, a version number of the hook
    program, known = fb.Program(data), not_called | {int(m[2], 16) for m in fb.ROW.finditer(text)}
    known |= {int(x, 16) for x in re.findall(r'^    \{"\w+", (0x[0-9A-F]+), \{\{0x', (ROOT / "menu" / "game" / "image.cpp").read_text(encoding="utf-8"), re.M)}
    size, start = program.sections[0][:2]
    missing = {}
    for f, t in SOURCE.items():
        if not f.is_relative_to(ROOT / "menu") or f.name.endswith("_data.h"):
            continue
        for number in re.findall(r"\b0x0*([1-9A-Fa-f][0-9A-Fa-f]{3,7})(?:u|ull)?\b", re.sub(r'//.*|"[^"\n]*"', "", t)):
            at = int(number, 16)
            if at % 16 or at in known or not start + 4 <= at < start + size - 16:
                continue
            code = program.bytes_at(at - 2, 3)
            if code[:2] == b"\xCC\xCC" and code[2] != 0xCC:  # filling in front of it
                missing[f"0x{at:07X}"] = f.name
    return missing


game = os.environ.get("VINCO_GAME_EXE")
if game and pathlib.Path(game).is_file():
    code, says = run(game, "--check")
    if code == 2 and "another build" in says:
        print("not run: the table against the real game file, which is another build")
    else:
        check("the menu's table against the real game file", code == 0 and "PASS" in says, says)
        missing = routines_without_row(pathlib.Path(game).read_bytes())
        check("every routine that the menu names has a row", not missing, missing)
else:
    print("not run: the table against the real game file (VINCO_GAME_EXE is not set)")

for line in failed:
    print("FAIL  " + line)
print(f"first_bytes_test: {'FAIL' if failed else 'PASS'}, {passed} passed, {len(failed)} failed")
sys.exit(1 if failed else 0)
