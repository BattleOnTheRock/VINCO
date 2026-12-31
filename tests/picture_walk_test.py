#!/usr/bin/env python3
"""The page renderer with the made-up game: what its pictures and its own walks say has to be true, in every language.

  - the wardrobe: its button for the own look takes off what was tried on, in the character editor and on the wardrobe's own screen
  - VH_RENDER_GAME_LISTS: every paint of such a file has its colour, whatever its place; one without a colour has the drop
  - the row "Uniform look" with a file as the release test writes it: many uniforms, and the pieces of one look only. The step `uniform` finds
    that look, its pieces come into the pictures, and the names count in the language of the menu
  - the measuring of texts: a notice stands on its pill, and the names of the lists are counted
  - the part of this test that reads colours out of a picture, on a small one made here with every filter a PNG can have

Needs a build (target pagerender and VINCO) and Windows; without them it is skipped.
  python -X utf8 tests/picture_walk_test.py [--build build] [--keep folder]
"""
import argparse
import concurrent.futures
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from shared import joaat  # noqa: E402

CAR = "0x1E4C5B339626C217"  # Gauntlet Hellfire
WORLD = ["native 0x6471F11FF69D8A77 2", "native 0xD1F0E9882BD42914 1", "native 0x158C3F087DC97878 186", "native 0x92E8F3C3EA28A89F 200"]  # a player
RED, MINT, GOLD = (0xC8, 0x20, 0x2B), (0x7F, 0xE3, 0xC0), (0xE0, 0xB0, 0x20)
PAINTS = [("paint1_colour", "Paint 1", [("Has red", RED), ("Has mint", MINT), ("Names no colour", None)]),
          ("paint2_colour", "Paint 2", [("Second red", RED), ("Second mint", MINT), ("Second gold", GOLD)]),
          ("paint3_premix", "Paint 3", [("Third gold", GOLD), ("Third none", None), ("Third red", RED)])]
# What a release test writes: every uniform of the game, and the pieces of the one it tried on. The number of the model (menu/features/people.rules.h,
# modelKey), the title the menu gives it, the looks. In the order of the row.
UNIFORMS = [("0x2E713F3A837DDE71", "Police officer (man)", 3), ("0xED75019EC9F6E151", "Police officer (woman)", 2), ("0xABE08065DD74F67D", "Beach patrol (man)", 2),
            ("0x124D49053A54E9DF", "Motorbike police (man)", 3), ("0xE30935864A8FDB5A", "SWAT, armoured (man)", 1), ("0x0F020235CF8C75C3", "Security guard (man)", 2),
            ("0x3FDCA8BFD9F800AE", "Navy, combat (man)", 2), ("0x6CDD53B4F85A54FC", "Navy pilot (man)", 2), ("0x7C1609848CA49D85", "Coast Guard (man)", 2),
            ("0x56FB9C4DD4510E01", "Firefighter, station wear (man)", 2), ("0x6134999300302880", "Paramedic (woman)", 1), ("0x4C7734F50820B5A9", "Airline pilot (man)", 1),
            ("0x73E2051847D2869A", "Postal worker (man)", 2), ("0x1C472CCDCB0CF27D", "Taxi driver (man)", 2), ("0x5C112C5E731C43FB", "Dock worker (man)", 2)]
PIECES = [("shirts", "Bright Riding Shirt with Reflecting Stripes"), ("pants", "Padded Riding Trousers"), ("boots", "Tall Riding Boots"), ("helmets", "White Riding Helmet"), ("gloves", "Riding Gloves")]
CARDS = [(133, 825), (316, 850), (476, 850)]  # the middle of the first three swatches in the shelf; a drop reaches it


def short_lists(uniform="Motorbike police (man)", look=0):
    """Such a file. uniform None: nobody tried one on."""
    rows = [f"uniform\t{model}\t{title}\t{'woman' if 'woman' in title else 'man'}\t{looks}" for model, title, looks in UNIFORMS]
    rows += [f"uniform-piece\t{model}\t{look}\t0x{joaat('walk ' + name):08X}\t0x00000000\t0x{joaat(place):08X}\t{name}"
             for model, title, _ in UNIFORMS if title == uniform for place, name in PIECES]
    return "\n".join(rows) + "\n"


# ---- the colours at a few points of a picture --------------------------------------------------------------------------
# A PNG file is a mark and then chunks. The chunks IDAT together are one packed text: row after row, each with the number of its filter in front.

PNG_MARK = b"\x89PNG\r\n\x1a\n"
# The end of the head: bits of a channel, kind of colour, packing, filters, interlacing. What the page renderer saves, and the bytes of a point there.
POINT_BYTES = {bytes([8, 2, 0, 0, 0]): 3, bytes([8, 6, 0, 0, 0]): 4}


class PictureRefused(Exception):
    """This file is not a picture as the page renderer saves them; the text says why."""


def png_chunks(file):
    """Kind and content of each chunk, in the order of the file."""
    rest = memoryview(file.read_bytes())
    if rest[:8] != PNG_MARK:
        raise PictureRefused(f"{file.name} is no PNG file")
    rest = rest[8:]
    while rest:
        end = 8 + int.from_bytes(rest[:4], "big")
        told = rest[4:end]
        if rest[end:end + 4] != zlib.crc32(told).to_bytes(4, "big"):
            raise PictureRefused(f"{file.name} is damaged or cut off, {len(rest)} bytes before its end")
        yield bytes(told[:4]), told[4:]
        rest = rest[end + 4:]


def closest(left, above, corner):
    """Whichever is nearest to left + above - corner; of equally near ones the first in this order."""
    goal = left + above - corner
    return min((left, above, corner), key=lambda known: abs(known - goal))


# A filter guesses a byte from the same channel of three points that are known: to the left, above, and above to the left. The file has the difference.
GUESSES = [lambda left, above, corner: 0,
           lambda left, above, corner: left,
           lambda left, above, corner: above,
           lambda left, above, corner: (left + above) // 2,
           closest]


def unfiltered(guess, differences, upper, step):
    """One row as it was. In front of every row stands a black point: the left neighbour of the first one."""
    row = bytearray(step)
    for i, difference in enumerate(differences):  # row[i] is the byte one point to the left of the new one
        row.append((guess(row[i], upper[i + step], upper[i]) + difference) & 0xFF)
    return row


def colours_at(file, points):
    """(red, green, blue) at each of these points (x, y). What lies below or to the right of all of them is not worked out."""
    chunks = list(png_chunks(file))
    head = dict(chunks).get(b"IHDR", b"")
    step = POINT_BYTES.get(bytes(head[8:]))
    if not step:
        raise PictureRefused(f"{file.name}: bits, colour, packing, filters, interlacing are {list(head[8:])}, but this test reads 8 bits a channel, "
                             "red, green, blue with or without alpha, not interlaced")
    size = [int.from_bytes(head[:4], "big"), int.from_bytes(head[4:8], "big")]
    for x, y in points:
        if x >= size[0] or y >= size[1]:
            raise PictureRefused(f"{file.name} has {size[0]} x {size[1]} points, none at {x}, {y}")
    lowest = max(y for _, y in points)
    needed = step * (1 + max(x for x, _ in points))  # bytes of a row
    length = 1 + step * size[0]
    rows = zlib.decompressobj().decompress(b"".join(content for kind, content in chunks if kind == b"IDAT"), length * (lowest + 1))
    if len(rows) < length * (lowest + 1):
        raise PictureRefused(f"{file.name} ends before row {lowest}")
    found = {}
    row = bytes(step + needed)  # above the first row all is black
    for y in range(lowest + 1):
        start = y * length
        if rows[start] >= len(GUESSES):
            raise PictureRefused(f"{file.name}: row {y} has the filter {rows[start]}, which does not exist")
        row = unfiltered(GUESSES[rows[start]], rows[start + 1:start + 1 + needed], row, step)
        found.update({(x, y): tuple(row[(x + 1) * step:][:3]) for x, there in points if there == y})
    return [found[point] for point in points]


# A picture of 3 x 7 points: the filter of a row, what the file holds, the colours that Windows' own reader finds in it. No rule above was used for it.
SAMPLE = [(4, "3ac9fc 5346a4 c9f260", "3ac9fc 8d0fa0 560100"),
          (1, "692a76 3371f2 daa977", "692a76 9c9b68 7644df"),
          (3, "702b07 4ba5f0 f2ebec", "a44042 eb1245 a2167e"),
          (0, "53a4c4 27683b 652ed9", "53a4c4 27683b 652ed9"),
          (2, "11c004 51f2cf 9ad3a7", "6464c8 785a0a ff0180"),
          (4, "f61456 e2e3f0 01fd0d", "5a781e 5a5bfa 00fe07"),
          (3, "7ab6ed 2dfa8c 34d300", "a7f2fc ada087 8aa247")]


def own_reader(work):
    """The reader finds every colour of that picture, and refuses what it cannot read."""
    def chunk(kind, content):
        return len(content).to_bytes(4, "big") + kind + content + zlib.crc32(kind + content).to_bytes(4, "big")

    def read(name, points, width=3, end=(8, 2, 0, 0, 0), until=None):
        head = width.to_bytes(4, "big") + len(SAMPLE).to_bytes(4, "big") + bytes(end)
        packed = zlib.compress(b"".join(bytes([number]) + bytes.fromhex(held) for number, held, _ in SAMPLE))
        whole = PNG_MARK + chunk(b"IHDR", head) + chunk(b"IDAT", packed[:9]) + chunk(b"IDAT", packed[9:]) + chunk(b"IEND", b"")
        (work / f"{name}.png").write_bytes(whole[:until])
        return colours_at(work / f"{name}.png", points)

    work.mkdir(parents=True, exist_ok=True)
    bad = []
    for y, (number, _, colours) in enumerate(SAMPLE):
        seen = " ".join("%02x%02x%02x" % colour for colour in read("sample", [(x, y) for x in range(3)]))
        if seen != colours:
            bad.append(f"reader: row {y} with filter {number} is {seen} instead of {colours}")
    for name, change in [("16 bits a channel", {"end": (16, 2, 0, 0, 0)}), ("with a palette", {"end": (8, 3, 0, 0, 0)}), ("interlaced", {"end": (8, 2, 0, 0, 1)}),
                         ("too narrow", {"width": 2}), ("cut off", {"until": -20}), ("no PNG", {"until": 7})]:
        try:
            read(name, [(2, 0)], **change)
            bad.append(f"reader: the picture '{name}' is not refused")
        except PictureRefused:
            pass
    return bad


def like(seen, wanted):
    """A swatch is lighter at its top and darker at its bottom: the middle is close to the colour, but not the colour."""
    return all(abs(a - b) <= 24 for a, b in zip(seen, wanted))


def play(name, lang, env, steps, renderer, menu, work):
    """(exit code, render.log, the folder of the pictures)"""
    run, out = work / name / "run", work / name / "out"
    run.mkdir(parents=True)
    out.mkdir()
    shutil.copy2(menu, run / "VINCO.asi")
    shutil.copytree(ROOT / "lang", run / "lang")
    (run / "VINCO_Theme.ini").write_text("look=1\nlooks=3\n")  # its clicks know the places of the look Studio
    (run / "VINCO_Launch.ini").write_text(f"lang={lang}\nshow=0\nsetup=1\n")
    more = {**env}
    if steps:
        (work / name / "steps.txt").write_text("\n".join(s if "\t" in s else s.replace(" ", "\t") for s in WORLD + steps) + "\n", encoding="utf-8", newline="\n")
        more["VH_RENDER_SCRIPT"] = str(work / name / "steps.txt")
    code = subprocess.run([str(renderer), str(run), str(out)], env={**os.environ, **more}, timeout=240, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode
    log = out / "render.log"
    return code, log.read_text(encoding="utf-8", errors="replace") if log.is_file() else "", out


def wardrobe(name, lang, env, says, *where):
    code, log, _ = play(name, lang, {"VH_RENDER_WARDROBE": "1", "VINCO_WARDROBE_DEMO": "2", **env}, [], *where)
    bad = [f"{name}: {line}" for line in log.splitlines() if line.startswith("wardrobe test: ") and line.endswith(" 0")]
    bad += [f"{name}: the walk does not say '{line}'" for line in says + ["wardrobe test: PASS"] if line not in log.splitlines()]
    if code:
        bad.append(f"{name}: the page renderer ended with {code}")
    # Until 2026-12-24 a notice was held against whatever rectangle lay behind its pill.
    return bad + [f"{name}: {line}" for line in log.splitlines() if line.startswith("check: ") and "\t" in line and ": CUT\t" not in line]


def paints(*where):
    work = where[-1]
    work.mkdir(parents=True, exist_ok=True)
    rows = [f"vehicle\t{CAR}\tGauntlet Hellfire"]
    for p, (place, shown, parts) in enumerate(PAINTS):
        for i, (part, colour) in enumerate(parts):
            told = "0x%02X%02X%02X" % colour if colour else "-"
            rows.append(f"vehicle-part\t0x{(p + 1) * 0x1000 + i:08X}\t0x{joaat(place):08X}\t{shown}\t{part}\t{told}\t{'own' if i else 'on'}")
    lists = work / "paints.tsv"
    lists.write_text("\n".join(rows) + "\n", encoding="utf-8", newline="\n")
    steps = ["settle 60", "at 1212 38", "settle 60"]
    for p in range(len(PAINTS)):
        steps += [f"shot paint_{p + 1}.png", "key NUM2", "settle 40"]
    code, log, out = play("paints", "en", {"VH_RENDER_VEHICLE": CAR, "VH_RENDER_GAME_LISTS": str(lists)}, steps, *where)
    if code:
        return [f"paints: the page renderer ended with {code}"]
    bad = []
    if "names in the pictures: vehicle: 9 of 9, the longest with 15 of 15 letters" not in log:
        bad.append("paints: the nine names of the list are not counted: " + "".join(x for x in log.splitlines() if x.startswith("names in the pictures: vehicle")))
    for p, (_, shown, parts) in enumerate(PAINTS):
        try:
            colours = colours_at(out / f"paint_{p + 1}.png", CARDS)
        except PictureRefused as why:
            bad.append(f"paints: {why}")
            continue
        for (part, colour), seen in zip(parts, colours):
            told = "#%02X%02X%02X" % seen
            if colour and not like(seen, colour):
                bad.append(f"paints: {shown}, '{part}' is {told} instead of #%02X%02X%02X" % colour)
            if not colour and (max(seen) - min(seen) > 40 or not 60 <= min(seen) <= max(seen) <= 180):  # the drop is grey; without it the paint looks black
                bad.append(f"paints: {shown}, '{part}' names no colour and is shown as {told}")
    return bad


def uniforms(name, lang, lists, pieces, *where):
    """Seven looks of the row, then those pieces the lists have, by the menu's own words in this language."""
    work = where[-1]
    work.mkdir(parents=True, exist_ok=True)
    file = work / f"{name}.tsv"
    file.write_text(lists, encoding="utf-8", newline="\n")
    said = {}
    if lang != "en":
        said = dict(line.split(" => ", 1) for line in (ROOT / "lang" / f"{lang}.txt").read_text(encoding="utf-8").splitlines() if " => " in line)

    def capitals(text):
        return said.get(text.upper(), said.get(text, text)).upper()

    steps = ["settle 60", f"clickin\t0\t0\t240\t900\t{capitals('ME')}", "settle 15", f"clickin\t240\t165\t1500\t215\t{capitals('Look')}", "settle 30",
             f"right\t{said.get('Uniform look', 'Uniform look')}\t1"]
    for i in range(7):
        steps += ["key NUM6", "settle 45", f"shot look_{i + 1}.png"]
    steps += ["uniform 7", f"right\t{said.get('Uniform piece', 'Uniform piece')}\t1", "key NUM6", "settle 90", "key NUM4", "settle 20", "key NUM.", "settle 5"]
    for i in range(6):
        steps += [f"shot piece_{i + 1}.png", "key NUM6", "settle 8"]
    code, log, _ = play(name, lang, {"VH_RENDER_GAME_LISTS": str(file)}, steps, *where)
    bad = [f"{name}: the page renderer ended with {code}"] if code else []
    bad += [f"{name}: {line}" for line in log.splitlines() if "NOT DONE" in line]
    counted = {kind: (int(shown), int(there)) for kind, shown, there in re.findall(r"^names in the pictures: (\w+): (\d+) of (\d+),", log, re.M)}
    if counted.get("uniforms", (0, 0))[0] < 7 or counted["uniforms"][1] != len(UNIFORMS):
        bad.append(f"{name}: of the {len(UNIFORMS)} uniforms the pictures show (shown, there) {counted.get('uniforms')}")
    if counted.get("pieces") != (pieces, pieces):
        bad.append(f"{name}: of the {pieces} pieces the pictures show (shown, there) {counted.get('pieces')}")
    if ("uniform-pieces" in log) != ("uniform-piece\t" not in lists):
        bad.append(f"{name}: it is not said rightly whether the pieces are made up")
    return bad


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=pathlib.Path, default=ROOT / "build")
    ap.add_argument("--keep", type=pathlib.Path, help="keep the pictures and logs here (a new folder)")
    a = ap.parse_args()
    renderer, menu = (a.build / "pagerender" / "Release" / "pagerender.exe").resolve(), (a.build / "Release" / "VINCO.asi").resolve()
    missing = [p for p in (renderer, menu) if not p.exists()]
    if sys.platform != "win32" or missing:
        print(f"picture_walk_test: SKIPPED (missing: {missing[0] if missing else 'Windows'})")
        return 0
    undone = ["wardrobe test: the button for the own look 1", "wardrobe test: undone: your own clothes 1"]
    with tempfile.TemporaryDirectory(prefix="vinco_pictures_", ignore_cleanup_errors=True) as tmp:
        where = renderer, menu, (a.keep or pathlib.Path(tmp)).resolve()
        walks = [lambda lang=lang: wardrobe(f"wardrobe_{lang}", lang, {"VINCO_WARDROBE_EMBED": "1"}, undone, *where) for lang in ("en", "de", "es")]
        walks += [lambda lang=lang: wardrobe(f"wardrobe_alone_{lang}", lang, {"VINCO_STUDIO_START": "wardrobe"}, [], *where) for lang in ("en", "de")]
        walks.append(lambda: own_reader(where[-1] / "reader"))
        walks.append(lambda: paints(*where))
        walks.append(lambda: uniforms("uniforms_de", "de", short_lists(), len(PIECES), *where))
        walks.append(lambda: uniforms("uniforms_en", "en", short_lists(look=2), len(PIECES), *where))  # a mod had asked for the third look
        walks.append(lambda: uniforms("uniforms_es", "es", short_lists(None), 6, *where))  # the made-up pieces of a police officer
        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            bad = [b for part in pool.map(lambda walk: walk(), walks) for b in part]
    for b in bad:
        print("FAIL", b)
    print(f"picture_walk_test: {'FAILED' if bad else 'PASS'} ({len(walks)} walks, {len(bad)} faults)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
