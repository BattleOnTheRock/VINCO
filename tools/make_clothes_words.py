#!/usr/bin/env python3
"""Makes menu/clothes_words.h: what the library of clothes needs besides the game's own list of goods.

The running game knows every piece: number, type, for whom, name. Three things it does not say, and they stand here:
what a type is called on our page, which tops are tank tops, crop tops or corsets, and which colour a word means.

    python -I tools/make_clothes_words.py --index <gta6-hash-database> [--out menu/clothes_words.h]
    python -I tools/make_clothes_words.py --index <gta6-hash-database> --check                   exit code 1 when the file is not what this writes
    python -I tools/make_clothes_words.py --index <gta6-hash-database> --old <file>              compares, writes nothing
    python -I tools/make_clothes_words.py --self-test

--old takes the present menu/clothes_words.h and says what a newer version of the names would change, or a list of clothes (item, name,
variant, as VINCO_Clothing.tsv) and says how many of its pieces the words fit.

The kinds and the colours are our own words. The tops come from the game's own names of the goods ("garment_s01_<word>_..."),
taken from gta6-hash-database by NotHGM (MIT); each name proves itself, because its joaat is the number of the piece.
"""
import argparse
import collections
import pathlib
import re
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import shared  # noqa: E402  (run with -I, so the folder of the tools is not searched by itself)

NAME_FILES = ("contributions/ram-extracted-names.tsv", "data/save/items.tsv")
TOPS = 0xE1452659
# Type of a good of the class clothing -> our title. A type that is not here is no piece to wear: two bodies (0xEF6BCA4D), a phone
# (0x08FF18F5), nails, teeth, piercings. The page leaves it out and writes its number into the log once.
KINDS = {
    0xCE9D7306: "Shoes", 0x53215604: "Pants", 0x851EBBD3: "Hats & caps", 0x3D13303B: "Glasses", 0x192CC69E: "Shorts",
    0x290B0496: "Shirts", 0x6F58734F: "Jackets", 0x341EAB3C: "Bikini tops & bras", 0x04D4C7F4: "Masks & bandanas",
    0xDBA10E76: "Sweaters", 0x5E5F46BD: "Hoodies", 0x4A82D6BD: "Watches", 0x983D1002: "Dresses", 0x782A5093: "Skirts",
    0xF49EA382: "Bikini bottoms & leggings", 0xD6D02F82: "Bikini bottoms & leggings", 0x918A2899: "Swimsuits & bodysuits",
    0x2FC8935F: "Bracelets", 0x47D7C9DA: "Helmets", 0xD6F7C02E: "Necklaces", 0x84C9A47F: "Headphones", 0x0C1E65EE: "Earrings",
    0x1D2C5001: "Body armor", 0xCBD6DCE3: "Unitards & suits", 0x1385E609: "Rings", 0x857A36BB: "Outfits", 0x74F87004: "Vests",
    0xEB0A5F65: "Socks", 0x9989398B: "Gloves", 0x9D0E96C2: "Bags", TOPS: "T-shirts & tops",
}
# Word in the game's name of a top -> title. Every other top stays under "T-shirts & tops".
TOP_WORDS = {
    "tanktopcasual": "Tank tops", "tanktopsports": "Tank tops", "tshirtcrop": "Crop tops", "tanktopcropped": "Crop tops",
    "bodicecorset": "Corsets", "bodicebustier": "Corsets",
}
# Colour word -> RRGGBB, typical values of our own. The first word of a text that stands here decides.
COLOURS = dict(x.split() for x in """
black 1C1C1E|onyx 1C1C1E|white F2F2EF|platinum DADBDC|gray 85878A|grey 85878A|charcoal 3A3C40|anthracite 34373B|gunmetal 4A4F55|pewter 7F8486|stone A9A297
silver B9BCC0|navy 1F2A47|indigo 2E3A63|denim 3F5A80|blue 2F62B5|teal 1D7C7C|turquoise 2FB5AE|aqua 4CC3CC|aquamarine 6FD3BE|cyan 3DBBD8
green 3A7A45|forest 24472F|olive 6B6B38|sage 9AA585|khaki A79A6B|camo 5E6146|lime A6CF3A|chartreuse B9D332|mint A9DCC0|emerald 1E8A5F
red BE2A2E|scarlet C5282B|burgundy 6A1F2E|maroon 5E1C22|crimson A31D33|wine 5B2132|rust A24E2A|russet 8A4A2C|orange E2762B|tangerine EA7A2A|coral F0785F
peach F3B596|apricot F2B27A|yellow EDCB3C|mustard C99A2E|ocher C0892F|gold C8A24A|bronze 8F6A3A|copper B26A3F|cream EFE6CF|ivory EFEADB|ecru E3D8BF
beige D3C2A2|sand CDB891|sandstone C6AA82|taupe 8C7E70|almond D9C3A5|tan BE9A6C|camel B98A55|leopard B08A55|cheetah B08A55|snakeskin A3988A|cinnamon 9A5B35
brown 6B4A33|earthy 7A5C42|walnut 5B4030|chestnut 6E3F2A|cedar 87492F|chocolate 4A3024|ginger B5652B|pink EE9DB9|rose E08FA0|fuchsia CF2F86|magenta B9287F
purple 6D428F|violet 74509F|lavender B7A3D6|lilac C3A9D8|plum 5F2E50
""".replace("\n", "|").strip("|").split("|"))
SHADES = {"dark": 0.62, "deep": 0.75, "light": 1.35, "pale": 1.4, "faded": 1.2}  # below 1 darker, above 1 towards white


def kind_of(type_, item, tops):
    """Title of a piece, or None when it is nothing to wear."""
    return tops.get(item, KINDS[TOPS]) if type_ == TOPS else KINDS.get(type_)


def colour_of(text):
    """0xRRGGBB of the first colour word in a text, or None. A shade counts when it stands right before the colour."""
    before = ""
    for word in re.findall(r"[a-z]+", text.lower()):
        if word in COLOURS:
            rgb = [int(COLOURS[word][i:i + 2], 16) for i in (0, 2, 4)]
            share = SHADES.get(before, 1.0)
            rgb = [round(c * share) if share <= 1 else round(c + (255 - c) * (share - 1)) for c in rgb]
            return rgb[0] << 16 | rgb[1] << 8 | rgb[2]
        before = word
    return None


def read_tops(index):
    tops = {}
    for name in NAME_FILES:
        for line in (index / name).read_text(encoding="utf-8", errors="replace").splitlines():
            cells = line.split("\t")
            m = re.fullmatch(r"garment_s\d+_([a-z0-9]+)_\w+", cells[1].lower()) if len(cells) > 1 else None
            if m and m[1] in TOP_WORDS:
                if shared.joaat(cells[1]) != int(cells[0], 16):
                    raise SystemExit(f"{name}: {cells[1]} does not belong to {cells[0]}")
                tops[int(cells[0], 16)] = TOP_WORDS[m[1]]
    return tops


def header(tops):
    titles = sorted(set(TOP_WORDS.values()))
    out = ["// GENERATED by tools/make_clothes_words.py. Do not edit by hand.",
           "// Kinds and colours: our own words. Which top is which: from the game's names of the goods in gta6-hash-database by NotHGM,",
           "// MIT licence, https://github.com/NotHGM/gta6-hash-database. Changed: only the kind of a top is kept. This file stays under that licence, see NOTICE.md.",
           "#pragma once", "#include <cstdint>", "", "namespace vhclothes {",
           "struct Kind { uint32_t type; const char* title; };  // sorted by type",
           "inline constexpr Kind kKinds[] = {"]
    out += [f'    {{0x{t:08X}, "{KINDS[t]}"}},' for t in sorted(KINDS)]
    out += ["};", f"inline constexpr uint32_t kTops = 0x{TOPS:08X};  // the type that is split",
            "inline constexpr const char* kTopTitles[] = {" + ", ".join(f'"{t}"' for t in titles) + "};",
            "struct Top { uint32_t item; uint8_t title; };  // sorted by item", "inline constexpr Top kTopKinds[] = {"]
    cells = [f"{{0x{h:08X}, {titles.index(tops[h])}}}," for h in sorted(tops)]
    out += ["    " + " ".join(cells[i:i + 6]) for i in range(0, len(cells), 6)]
    out += ["};", "struct Colour { const char* word; uint32_t rgb; };  // sorted by word", "inline constexpr Colour kColours[] = {"]
    cells = [f'{{"{w}", 0x{COLOURS[w]}}},' for w in sorted(COLOURS)]
    out += ["    " + " ".join(cells[i:i + 5]) for i in range(0, len(cells), 5)]
    out += ["};", "struct Shade { const char* word; double share; };  // below 1: darker, above 1: towards white",
            "inline constexpr Shade kShades[] = {" + ", ".join(f'{{"{w}", {s}}}' for w, s in sorted(SHADES.items())) + "};",
            "}  // namespace vhclothes", ""]
    return "\n".join(out)


def read_header(text):
    """What a clothes_words.h says: titles of the kinds by type, of the tops by piece, colour words"""
    titles = re.findall(r'"([^"]*)"', re.search(r"kTopTitles\[\] = \{(.*)\}", text)[1])
    return ({int(k, 16): v for k, v in re.findall(r'\{0x([0-9A-F]{8}), "([^"]*)"\}', text)},
            {int(k, 16): titles[int(v)] for k, v in re.findall(r"\{0x([0-9A-F]{8}), (\d+)\}", text)},
            dict(re.findall(r'\{"([a-z]+)", 0x([0-9A-F]{6})\}', text)))


def compare(path, tops):
    """What would be different, as lines. path: an older clothes_words.h, or a list of clothes (item, name, variant)."""
    text = path.read_text(encoding="utf-8")
    if "kTopTitles" in text:
        out = []
        for what, was, now in zip(("kinds", "tops", "colour words"), read_header(text), (KINDS, tops, COLOURS)):
            moved = collections.Counter(f"{was[k]} -> {now[k]}" for k in was.keys() & now.keys() if was[k] != now[k])
            out.append(f"{what}: {len(was)} then, {len(now)} now, {len(now.keys() - was.keys())} new, {len(was.keys() - now.keys())} gone, "
                       f"{sum(moved.values())} changed" + (f" {dict(moved)}" if moved else ""))
        return out
    rows = [r.split("\t") for r in text.splitlines() if r.strip() and not r.startswith("#")]
    odd = [r for r in rows if len(r) not in (2, 3) or not re.fullmatch("0x[0-9A-Fa-f]{8}", r[0])]
    if odd or not rows:
        raise SystemExit(f"{path.name} is neither a clothes_words.h nor a list of clothes with item, name and variant" + (": " + " | ".join(odd[0]) if odd else ""))
    pieces = {int(r[0], 16) for r in rows}
    kinds = collections.Counter(tops[k] for k in pieces & tops.keys())
    coloured = sum(any(colour_of(cell) is not None for cell in r[1:]) for r in rows)
    return [f"{len(rows)} pieces; tops with a kind of their own among them: {len(pieces & tops.keys())} of {len(tops)} {dict(sorted(kinds.items()))}",
            f"with a colour word: {coloured} ({100 * coloured / len(rows):.1f} %)"]


def self_test():
    assert shared.joaat("clothing") == 0xC2286F01
    assert len(KINDS) == 31 and all(re.fullmatch("[0-9A-F]{6}", v) for v in COLOURS.values())
    assert kind_of(0xCE9D7306, 1, {}) == "Shoes" and kind_of(TOPS, 1, {}) == "T-shirts & tops"
    assert kind_of(TOPS, 7, {7: "Corsets"}) == "Corsets" and kind_of(0xEF6BCA4D, 1, {}) is None
    assert colour_of("Navy & White") == 0x1F2A47 and colour_of("Tangerines, covered") is None
    assert colour_of("Dark Gray") == 0x525456 and colour_of("Light Black") == 0x6B6B6D and colour_of("Dark, very red") == 0xBE2A2E
    assert colour_of("") is None and colour_of("Blau") is None
    every = 2166136261  # every colour alone and with every shade, in one number: tests/clotheslivetest.cpp has the same one of the menu
    for shade in ["", *sorted(SHADES)]:
        for word in sorted(COLOURS):
            every = (every ^ colour_of(f"{shade} {word}")) * 16777619 & 0xFFFFFFFF
    assert every == 0x257DAFA4, f"colours or shades are others: 0x{every:08X}. Write it here and into tests/clotheslivetest.cpp"
    text = header({5: "Tank tops", 2: "Corsets"})
    assert text.index("{0x00000002, 0}") < text.index("{0x00000005, 2}") and '"black", 0x1C1C1E' in text
    assert all(ord(c) < 128 for c in text)
    with tempfile.TemporaryDirectory(prefix="vinco-clothes-") as name:
        file = pathlib.Path(name) / "x"
        file.write_text(text, encoding="utf-8")
        assert read_header(text) == (KINDS, {5: "Tank tops", 2: "Corsets"}, COLOURS)
        assert compare(file, {5: "Crop tops", 9: "Corsets"})[1] == "tops: 2 then, 2 now, 1 new, 1 gone, 1 changed {'Tank tops -> Crop tops': 1}"
        file.write_text("# item\tname\tvariant\n0x00000005\tPlain Tank\tDark Gray\n0x00000007\tNavy Cap\t\n0x00000008\tCap\tStriped\n", encoding="utf-8")
        assert compare(file, {5: "Tank tops", 2: "Corsets"}) == [
            "3 pieces; tops with a kind of their own among them: 1 of 2 {'Tank tops': 1}", "with a colour word: 2 (66.7 %)"]
    print("make_clothes_words self-test: PASS")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--index", type=pathlib.Path)
    a.add_argument("--out", type=pathlib.Path, default=HERE.parent / "menu" / "clothes_words.h")
    a.add_argument("--check", action="store_true")
    a.add_argument("--old", type=pathlib.Path)
    a.add_argument("--self-test", action="store_true")
    o = a.parse_args()
    if o.self_test:
        return self_test()
    if not o.index:
        a.error("--index is needed: the folder of gta6-hash-database (data/README.md)")
    tops = read_tops(o.index)
    print(f"{len(KINDS)} kinds, {len(tops)} tops with a kind of their own {dict(collections.Counter(tops.values()))}, {len(COLOURS)} colour words")
    if o.old:
        print("\n".join(compare(o.old, tops)))
        return 0
    text = header(tops)
    if o.check:
        same = o.out.exists() and o.out.read_text(encoding="utf-8") == text
        print(f"{o.out.name}:", "in order" if same else "not what this program writes")
        return 0 if same else 1
    shared.write_whole(o.out, text)
    print(f"{o.out.name}: {len(text.encode('utf-8'))} bytes")


if __name__ == "__main__":
    sys.exit(main())
