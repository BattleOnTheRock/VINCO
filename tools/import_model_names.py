#!/usr/bin/env python3
"""Import verified 64-bit GTA VI model-name rows into VINCO_ModelNames.tsv.

Input TSVs must contain a 16-hex-digit `mm3_lo64`/`spawn_key64` column plus
one model-name column (`model`, `model_name`, `name`, or `label`). Optional
`display_name`/`display` and `make` columns are incorporated for vehicles.
32-bit JOAAT-only tables are deliberately rejected because GET_ENTITY_MODEL
returns the 64-bit model key used by this catalog.
"""
from __future__ import annotations

import argparse
import csv
import re
import sys
from pathlib import Path

HASH_RE = re.compile(r"^(?:0x)?([0-9a-fA-F]{16})$")


def first(row: dict[str, str], names: tuple[str, ...]) -> str:
    for key in names:
        value = (row.get(key) or "").strip()
        if value:
            return value
    return ""


def import_file(path: Path, entity_type: str) -> list[tuple[str, str, str, str]]:
    rows: list[tuple[str, str, str, str]] = []
    with path.open("r", encoding="utf-8-sig", newline="") as handle:
        reader = csv.DictReader(handle, delimiter="\t")
        if not reader.fieldnames:
            raise ValueError(f"{path}: missing TSV header")
        for line_no, row in enumerate(reader, 2):
            raw_hash = first(row, ("mm3_lo64", "spawn_key64", "model_key64", "model_hash64"))
            match = HASH_RE.fullmatch(raw_hash)
            if not match:
                # Reject JOAAT32 or other identifiers rather than silently
                # producing a name that will never match GET_ENTITY_MODEL.
                continue
            model = first(row, ("model", "model_name", "name", "label", "asset"))
            display = first(row, ("display_name", "display", "label", "ped_name", "name"))
            make = first(row, ("make", "manufacturer"))
            if not model and not display:
                continue
            if entity_type == "vehicle":
                name = display or model
                if make:
                    name = f"{make} {name}".strip()
                if model and model.lower() not in name.lower():
                    name = f"{name} ({model})"
            else:
                name = display or model
                if model and display and model.lower() not in name.lower():
                    name = f"{name} ({model})"
            rows.append((entity_type, "spawn_key64", "0x" + match.group(1).upper(), name))
    return rows


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vehicles", type=Path, help="TSV with verified vehicle mm3_lo64 values")
    parser.add_argument("--peds", type=Path, help="TSV with verified ped mm3_lo64 values")
    parser.add_argument("--props", type=Path, help="TSV with verified object/prop mm3_lo64 values")
    parser.add_argument("--out", type=Path, default=Path("VINCO_ModelNames.tsv"))
    args = parser.parse_args()

    imported: list[tuple[str, str, str, str]] = []
    for field, entity in ((args.vehicles, "vehicle"), (args.peds, "ped"), (args.props, "object")):
        if field:
            if not field.is_file():
                parser.error(f"file not found: {field}")
            imported.extend(import_file(field, entity))
    # The table of names in the source is made by tools/model_names.py and has a column more: this tool writes a table of its own.
    if not imported:
        parser.error(f"nothing to import: give --vehicles, --peds or --props with at least one row. {args.out} is left as it is")
    if args.out.is_file():
        with args.out.open(encoding="utf-8", errors="replace") as handle:
            head = "".join(line for line, _ in zip(handle, range(8)) if line.startswith("#"))
        if maker := re.search(r"[Mm]ade by (tools/\w+\.py)", head):
            parser.error(f"{args.out} is made by {maker[1]} and is left as it is: give another file with --out")

    # Keep one deterministic name per (type, key). Ambiguous collisions are
    # excluded and printed instead of silently choosing a potentially wrong name.
    grouped: dict[tuple[str, str, str], set[str]] = {}
    for entity, kind, key, name in imported:
        grouped.setdefault((entity, kind, key), set()).add(name)
    conflicts = [key for key, names in grouped.items() if len(names) > 1]
    if conflicts:
        for entity, kind, key in conflicts:
            print(f"AMBIGUOUS: {entity} {key} has {len(grouped[(entity, kind, key)])} names; skipped", file=sys.stderr)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open("w", encoding="utf-8", newline="") as handle:
        handle.write("# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\n")
        for key in sorted(grouped):
            if key in conflicts:
                continue
            entity, kind, model_hash = key
            name = next(iter(grouped[key])).replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")
            handle.write(f"{entity}\t{kind}\t{model_hash}\t{name}\n")

    total = sum(1 for _ in grouped) - len(conflicts)
    print(f"Wrote {total} unambiguous exact 64-bit name mappings to {args.out}")
    print(f"Skipped {len(conflicts)} ambiguous keys")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
