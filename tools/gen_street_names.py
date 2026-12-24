"""Writes menu/street_data.h: the roads of the game by the code GET_STREET_NAME_AT_COORD gives.

    python -I tools/gen_street_names.py STREETS_INC [OUT] [--check]

--check      writes nothing; exit code 1 when the file is not what this program would write

STREETS_INC  src/streets.inc of github.com/DarthPotato/street-names (MIT)

The towns and districts are a table of their own: tools/make_regions.py.
"""
import argparse
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import shared  # noqa: E402  (run with -I, so the folder of the tools is not searched by itself)

HEAD = """// The roads of the game: code and name. Made by tools/gen_street_names.py, do not edit. Game build 1.0.2.1.
// From street-names 0.7.0 by the Street Names authors, https://github.com/DarthPotato/street-names, MIT licence, text in NOTICE.md.
// Changed: only the code and the name of each road kept, sorted by code. This file stays under the MIT licence.
#pragma once
#include <cstdint>

namespace vhstreet {
struct Road { uint32_t code; const char* name; };  // sorted by code
"""


def main(streets_file, out, check):
    streets = {}
    for code, text in re.findall(r'\{0x([0-9A-F]{8}), 0x[0-9A-F]{8}, ("[^}]*")\}', pathlib.Path(streets_file).read_text(encoding="utf-8")):
        text = text.replace('" "', "")[1:-1]  # an accent is written there as pieces: "Calle Para" "\xc3" "\xad" "so"
        streets[int(code, 16)] = re.sub(r"\\x([0-9a-f]{2})", lambda m: chr(int(m[1], 16)), text).encode("latin-1").decode("utf-8")
    if len(streets) < 400:
        sys.exit(f"unexpected input: {len(streets)} roads")
    rows = [f'    {{0x{code:08X}u, "{name}"}},' for code, name in sorted(streets.items())]
    text = "\n".join([HEAD + "\ninline const Road kRoads[] = {", *rows, "};", "}  // namespace vhstreet", ""])
    if check:
        same = out.exists() and out.read_text(encoding="utf-8") == text
        print(f"{out.name}:", "in order" if same else "not what this program writes")
        return 0 if same else 1
    shared.write_whole(out, text)
    print(f"{out.name}: {len(streets)} roads")
    return 0


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("streets", type=pathlib.Path)
    p.add_argument("out", type=pathlib.Path, nargs="?", default=HERE.parent / "menu" / "street_data.h")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    sys.exit(main(a.streets, a.out, a.check))
