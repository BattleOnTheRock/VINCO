#!/usr/bin/env python3
"""Add names from plain model-name lists to ViceHook_ModelNames.tsv (existing rows always stay as they are).

  python tools/add_name_lists.py --peds <Kerosene data/peds.txt> --props <Riptide data/props.txt> \
                                 --extra data/reference/names_seen_in_game.tsv

--peds / --props: "category|model name[|...]" lists of ACDevkit/Kerosene and its fork Riptide (both MIT).
--extra: "entity_type<TAB>model name" rows whose 64-bit key was recorded in game and matches the name.
The key is computed from the name (MurmurHash3 x64_128 low64, as the game does), so a wrong name can only be unused: it
never labels another model. Player models are left out.
"""
from __future__ import annotations

import argparse
import importlib.util
import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("names_from_reference_docs", HERE / "names_from_reference_docs.py")
_n = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_n)
NAME = re.compile(r"^[a-z0-9_]{3,100}$")
PROP_CLASS = {"Trees & Plants": "nature", "Furniture": "furniture", "Barriers & Traffic": "barrier",
              "Containers & Junk": "container", "Signs & Flags": "sign"}
SECURITY = re.compile(r"security|bouncer|_grd_|guard")


def rows(path: pathlib.Path):
    for line in path.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#") and "|" in line:
            f = line.split("|")
            yield f[0].strip(), f[1].strip().lower()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--peds", type=pathlib.Path)
    ap.add_argument("--props", type=pathlib.Path)
    ap.add_argument("--extra", type=pathlib.Path)
    ap.add_argument("--out", type=pathlib.Path, default=HERE.parent / "ViceHook_ModelNames.tsv")
    a = ap.parse_args()
    old = a.out.read_text(encoding="utf-8")
    have = {tuple(l.split("\t")[:3:2]) for l in old.splitlines() if l and not l.startswith("#")}
    keys = {k for _, k in have}
    new: list[str] = []

    def add(kind: str, name: str, cls: str = "") -> None:
        if not NAME.match(name) or name.startswith("player_") or name in ("cs_jason", "cs_lucia"):
            return
        key = "0x%016X" % _n.mm3_lo64(name.encode())
        if key in keys:
            return
        keys.add(key)
        new.append("\t".join([kind, "spawn_key64", key, name] + ([cls] if cls else [])))

    if a.peds:
        for category, name in rows(a.peds):
            if category.startswith("Animals"):
                add("animal", name)
            elif category in ("Mannequins", "Arcade Games"):
                continue  # not people
            else:
                cls = ("police" if category in ("Police & Law", "SWAT & Tactical") else "gang" if category == "Gangs" else
                       "security" if category == "Security & Guards" or SECURITY.search(name) else
                       "story" if category.startswith("Story") else "civilian" if name.startswith("a_") else
                       "worker" if name.startswith("s_") else "")
                add("ped", name, cls)
    if a.props:
        for category, name in rows(a.props):
            add("object", name, PROP_CLASS.get(category, ""))
    if a.extra:
        for line in a.extra.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                add(*line.split("\t")[:2])
    if new:
        a.out.write_text(old.rstrip("\n") + "\n" + "\n".join(sorted(new)) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(new)} names added, {len(have)} kept -> {a.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
