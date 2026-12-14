#!/usr/bin/env python3
"""Convert exact model-name lists into ViceHook's optional 64-bit model-key map.

Input TSV: entity_type<TAB>model_name
The key algorithm is MurmurHash3 x64_128, seed 0, low 64 bits, over the lower-case
UTF-8 model name. Use this only for model-name sources that document this exact key
algorithm. The generated dictionary will not match a different hashing scheme.
"""

from __future__ import annotations

import argparse
import pathlib
import struct
import sys

MASK64 = (1 << 64) - 1


def rotl64(value: int, shift: int) -> int:
    return ((value << shift) | (value >> (64 - shift))) & MASK64


def fmix64(value: int) -> int:
    value ^= value >> 33
    value = (value * 0xFF51AFD7ED558CCD) & MASK64
    value ^= value >> 33
    value = (value * 0xC4CEB9FE1A85EC53) & MASK64
    value ^= value >> 33
    return value & MASK64


def murmur3_x64_128_low64(data: bytes, seed: int = 0) -> int:
    c1 = 0x87C37B91114253D5
    c2 = 0x4CF5AD432745937F
    h1 = seed & MASK64
    h2 = seed & MASK64
    nblocks = len(data) // 16

    for block in range(nblocks):
        k1, k2 = struct.unpack_from("<QQ", data, block * 16)
        k1 = (k1 * c1) & MASK64
        k1 = rotl64(k1, 31)
        k1 = (k1 * c2) & MASK64
        h1 ^= k1
        h1 = rotl64(h1, 27)
        h1 = (h1 + h2) & MASK64
        h1 = (h1 * 5 + 0x52DCE729) & MASK64

        k2 = (k2 * c2) & MASK64
        k2 = rotl64(k2, 33)
        k2 = (k2 * c1) & MASK64
        h2 ^= k2
        h2 = rotl64(h2, 31)
        h2 = (h2 + h1) & MASK64
        h2 = (h2 * 5 + 0x38495AB5) & MASK64

    tail = data[nblocks * 16 :]
    k1 = 0
    k2 = 0
    if len(tail) > 8:
        for i, byte in enumerate(tail[8:]):
            k2 |= byte << (8 * i)
        k2 = (k2 * c2) & MASK64
        k2 = rotl64(k2, 33)
        k2 = (k2 * c1) & MASK64
        h2 ^= k2
    if tail:
        for i, byte in enumerate(tail[:8]):
            k1 |= byte << (8 * i)
        k1 = (k1 * c1) & MASK64
        k1 = rotl64(k1, 31)
        k1 = (k1 * c2) & MASK64
        h1 ^= k1

    length = len(data)
    h1 ^= length
    h2 ^= length
    h1 = (h1 + h2) & MASK64
    h2 = (h2 + h1) & MASK64
    h1 = fmix64(h1)
    h2 = fmix64(h2)
    h1 = (h1 + h2) & MASK64
    return h1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=pathlib.Path, help="TSV with entity_type and model_name columns")
    parser.add_argument("--output", type=pathlib.Path, default=pathlib.Path("ViceHook_ModelNames.tsv"))
    args = parser.parse_args()

    valid_types = {"vehicle", "ped", "object"}
    rows: dict[tuple[str, int], str] = {}
    with args.input.open("r", encoding="utf-8-sig", newline="") as handle:
        for line_no, raw in enumerate(handle, 1):
            line = raw.rstrip("\r\n")
            if not line or line.lstrip().startswith("#"):
                continue
            fields = line.split("\t", 1)
            if len(fields) != 2:
                print(f"{args.input}:{line_no}: expected entity_type<TAB>model_name", file=sys.stderr)
                return 2
            entity_type, model_name = (part.strip() for part in fields)
            entity_type = entity_type.lower()
            if entity_type not in valid_types or not model_name:
                print(f"{args.input}:{line_no}: invalid entity type or empty model name", file=sys.stderr)
                return 2
            key = murmur3_x64_128_low64(model_name.lower().encode("utf-8"))
            rows[(entity_type, key)] = model_name

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8", newline="") as handle:
        handle.write("# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\n")
        for (entity_type, key), model_name in sorted(rows.items()):
            safe_name = model_name.replace("\\", "\\\\").replace("\t", "\\t").replace("\r", "\\r").replace("\n", "\\n")
            handle.write(f"{entity_type}\tspawn_key64\t0x{key:016X}\t{safe_name}\n")

    print(f"Wrote {len(rows)} exact-name candidate(s) to {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
