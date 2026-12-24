"""Generate menu/interior_sets_data.h from a local copy of ragetools/vi-data interiors.json.

The source repo carries no license: the JSON is not part of the repository (use a local clone of ragetools/vi-data) and the
data source is credited in NOTICE.md. Only facts the menu needs are kept: the MLO
archetype name hash (what GET_INTERIOR_LOCATION_AND_NAMEHASH returns), the name, the display name and the 32-bit
entity set hashes (duplicates within one interior removed). Interiors without entity sets are left out.

Usage: python -I tools/gen_interior_sets.py <path to interiors.json> [out header] [--check]
--check writes nothing; exit code 1 when the header is not what this program would write.
"""
import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from shared import joaat, write_whole  # noqa: E402


def set_hash(s: str) -> int:
    if s.startswith("hash_") and len(s) == 13:
        return int(s[5:], 16)
    return joaat(s)


def c_str(s: str) -> str:
    s = "".join(ch for ch in s if 32 <= ord(ch) < 127)
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path, nargs="?", default=Path(__file__).resolve().parent.parent / "menu" / "interior_sets_data.h")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    out = a.out
    data = json.loads(a.source.read_text(encoding="utf-8"))
    rows, sets = [], []
    bad_name = 0
    for it in data["interiors"]:
        if not it.get("entitySets"):
            continue
        h = int(it["hash"], 16)
        if joaat(it["name"]) != h:
            bad_name += 1
        first = len(sets)
        seen = set()
        for s in it["entitySets"]:
            sh = set_hash(s)
            if sh in seen:
                continue
            seen.add(sh)
            sets.append((sh, None if s.startswith("hash_") else s))
        rows.append((h, it["name"], it.get("displayName") or "", first, len(sets) - first))
    rows.sort(key=lambda r: r[0])
    assert len({r[0] for r in rows}) == len(rows), "interior name hashes are unique"
    assert len(sets) < 65536 and max(r[4] for r in rows) < 65536
    lines = [
        "// The interiors of the game and the sets of furniture that belong to each. Made by tools/gen_interior_sets.py, do not edit.",
        "// Not covered by the licence of VINCO: the table comes from interiors.json of ragetools/vi-data, https://github.com/ragetools/vi-data",
        "// (commit 83e3ab27, game build " + str(data.get("build", "?")) + "). Its maker states no licence, so nobody gets one here either: see NOTICE.md.",
        "// Changed: only the key and the names of each interior and the keys of its sets kept; doubles and interiors without sets left out.",
        "#pragma once",
        "#include <cstdint>",
        "",
        "namespace vhinterior {",
        "struct InteriorSetRow { uint32_t nameHash; const char* name; const char* display; uint16_t first, count; };",
        "struct EntitySetRow { uint32_t hash; const char* name; };  // name nullptr: only the hash is known",
        "constexpr uint32_t kInteriorCount = %d, kEntitySetCount = %d;" % (len(rows), len(sets)),
        "",
        "// Sorted by nameHash (binary search).",
        "inline constexpr InteriorSetRow kInteriors[kInteriorCount] = {",
    ]
    for h, name, disp, first, count in rows:
        lines.append("    {0x%08Xu, %s, %s, %d, %d}," % (h, c_str(name), c_str(disp), first, count))
    lines += ["};", "", "inline constexpr EntitySetRow kEntitySets[kEntitySetCount] = {"]
    for i in range(0, len(sets), 4):
        lines.append("    " + " ".join("{0x%08Xu, %s}," % (sh, c_str(n) if n else "nullptr") for sh, n in sets[i:i + 4]))
    lines += ["};", "}  // namespace vhinterior", ""]
    text = "\n".join(lines)
    if a.check:
        same = out.exists() and out.read_text(encoding="utf-8") == text
        print(f"{out.name}:", "in order" if same else "not what this program writes")
        return 0 if same else 1
    write_whole(out, text)
    print("interiors %d, entity sets %d, name-hash mismatches %d -> %s" % (len(rows), len(sets), bad_name, out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
