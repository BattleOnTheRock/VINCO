"""Makes VINCO_BaseCatalog.tsv, the library every download starts with, from the files a menu has collected in the game.

    python -I tools/make_base_catalog.py --mods <folder with the menu's tables> [--out VINCO_BaseCatalog.tsv]     adds to the library that is there
    python -I tools/make_base_catalog.py --from <older VINCO_BaseCatalog.tsv> [--out ...]      only brings an older one into the present form
    python -I tools/make_base_catalog.py --self-test

A menu writes a model of the base library into its own tables only once its player has seen it. So --mods adds what was found to the library
at --out (is there none yet: to the one that ships), and no run writes a table that has lost a model: it stops and names them instead.
A model that must go, because it was rejected, is named; take its line out by hand.

Taken: every model of the library (VINCO_Catalog.tsv) and every candidate the logger calls Validated (VINCO_Candidates.tsv:
seen in several scan passes, no conflict). Left out: rejected candidates, the player's own models, everything seen only once or
twice. No time, no place and no count of the person who collected them gets in, and no name: that column stays empty, because the
menu finds the name by the key in VINCO_ModelNames.tsv. So this table holds nothing but what our own logger has read in the game.
"""
import argparse
import collections
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import shared  # noqa: E402  (run with -I, so the folder of the tools is not searched by itself)

KIND = {"npc": "ped", "prop": "object", "animal": "animal", "vehicle": "vehicle"}
TYPES = ("vehicle", "ped", "animal", "object")
KEY = re.compile(r"0x[0-9A-F]{16}")
HEAD = ("# The library VINCO starts with: models that were seen in the game, build 1794606036, and whose spawn keys were read there.\n"
        "# Read only: what you find yourself goes into VINCO_Catalog.tsv. Made by tools/make_base_catalog.py.\n"
        "# The names stand in VINCO_ModelNames.tsv: the menu finds them by the key.\n"
        "# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\ttraits\n")


def rows(path):
    for line in path.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            yield line.split("\t")


def collected(folder):
    """-> {(kind, key): traits}, number of models of the library, the rejected ones"""
    models, rejected = {}, set()
    candidates = [r for r in rows(folder / "VINCO_Candidates.tsv") if r[0] in KIND and len(r) > 7]
    for r in candidates:
        if r[2] == "Rejected":
            rejected.add((KIND[r[0]], r[1]))
    for r in rows(folder / "VINCO_Catalog.tsv"):
        if len(r) > 3 and r[0] in TYPES and r[1] == "spawn_key64":
            models[r[0], r[2]] = r[3]
    library = len(models)
    for r in candidates:
        if r[2] == "Validated" and r[7] == "0":
            models.setdefault((KIND[r[0]], r[1]), r[3])
    traits = {(r[0], r[2]): r[3] for r in rows(folder / "VINCO_ModelTraits.tsv") if len(r) > 3 and r[1] == "spawn_key64"}
    return {at: traits.get(at, "") for at, name in models.items()
            if at not in rejected and not name.lower().startswith("player_") and KEY.fullmatch(at[1])}, library, rejected


def older(path):
    out = {}
    for r in rows(path):
        if len(r) < 4 or r[0] not in TYPES or r[1] != "spawn_key64" or not KEY.fullmatch(r[2]):
            raise SystemExit(f"{path.name}: not a line of this table: {' '.join(r)}")
        out[r[0], r[2]] = r[4] if len(r) > 4 else ""
    return out


def together(base, found):
    """What the base library knows stays; words a new scan has for a model take the place of the old ones, none do not."""
    return {at: found.get(at) or base.get(at, "") for at in base.keys() | found.keys()}


def make(mods, old, out, ships):
    """The whole run, writes `out`. -> exit code"""
    present = older(out) if out.exists() else {}
    if mods:
        base = present if out.exists() or not ships.exists() else older(ships)
        found, library, rejected = collected(mods)
        models = together(base, found)
        print(f"{len(base)} models were there, {len(found)} found in {mods.name} ({library} of its library, the rest validated candidates), {len(models) - len(base)} are new")
        doubtful = sorted(rejected & base.keys())
        if doubtful:
            print(f"{len(doubtful)} models of the base library are rejected in {mods.name} and stay: " + ", ".join(" ".join(at) for at in doubtful[:20]))
    else:
        models = older(old)
    lost = sorted(present.keys() - models.keys())
    if lost:
        print(f"ERROR: {len(lost)} of the {len(present)} models of {out.name} would be lost, nothing written: " + ", ".join(" ".join(at) for at in lost[:5]))
        return 1
    shared.write_whole(out, table(models))
    print(f"{out.name}: {len(models)} models:", ", ".join(f"{n} {k}" for k, n in collections.Counter(kind for kind, _ in models).items()))
    return 0


def table(models):
    order = sorted(models, key=lambda at: (TYPES.index(at[0]), at[1]))
    return HEAD + "".join(f"{kind}\tspawn_key64\t{key}\t\t{models[kind, key]}\n" for kind, key in order)


def self_test():
    import tempfile
    a, b, c, d = ("0x" + x * 16 for x in "ABCD")
    with tempfile.TemporaryDirectory(prefix="vinco-base-") as name:
        folder = pathlib.Path(name)
        (folder / "VINCO_Catalog.tsv").write_text(
            f"entity_type\t...\nped\tspawn_key64\t{b}\ta_name\tdictionary\nped\tspawn_key64\t{c}\tplayer_zero\t\nped\tnative_hash32\t0x00000001\tx\t\n", encoding="utf-8")
        (folder / "VINCO_Candidates.tsv").write_text("".join(
            f"{kind}\t{key}\t{state}\tname\t\t\t\t{clash}\n" for kind, key, state, clash in
            (("vehicle", a, "Validated", 0), ("prop", a, "Seen", 0), ("prop", b, "Validated", 1), ("npc", d, "Validated", 0), ("npc", d, "Rejected", 0))), encoding="utf-8")
        (folder / "VINCO_ModelTraits.tsv").write_text(f"ped\tspawn_key64\t{b}\tHuman\n", encoding="utf-8")
        models, library, rejected = collected(folder)
        text = table(models)
        (folder / "again.tsv").write_text(text, encoding="utf-8", newline="\n")
        ok = library == 2 and text == HEAD + f"vehicle\tspawn_key64\t{a}\t\t\nped\tspawn_key64\t{b}\t\tHuman\n" and table(older(folder / "again.tsv")) == text
        # a player who has seen one model of the base library: the other two stay, a rejected one too; words of a new scan win, none do not
        base, ships, other = folder / "base.tsv", folder / "ships.tsv", folder / "other.tsv"
        text = table({("ped", b): "Old", ("vehicle", a): "Car", ("object", c): "Box", ("ped", d): ""})
        base.write_text(text, encoding="utf-8", newline="\n")
        full = {("ped", b): "Human", ("vehicle", a): "Car", ("object", c): "Box", ("ped", d): ""}
        ok = ok and rejected == {("ped", d)} and make(folder, None, base, ships) == 0 and older(base) == full
        ships.write_text(text, encoding="utf-8", newline="\n")
        ok = ok and make(folder, None, other, ships) == 0 and older(other) == full  # a new file begins with the library that ships
        ok = ok and make(None, folder / "again.tsv", other, ships) == 1 and older(other) == full  # an older one never takes the place of a longer one
        ok = ok and make(None, folder / "again.tsv", folder / "form.tsv", ships) == 0 and older(folder / "form.tsv") == models
    print("make_base_catalog self-test:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--mods", type=pathlib.Path)
    p.add_argument("--from", type=pathlib.Path, dest="older")
    p.add_argument("--out", type=pathlib.Path, default=HERE.parent / "VINCO_BaseCatalog.tsv")
    p.add_argument("--self-test", action="store_true")
    a = p.parse_args()
    if a.self_test:
        return self_test()
    if (a.mods is None) == (a.older is None):
        p.error("one of --mods and --from is needed")
    return make(a.mods, a.older, a.out, HERE.parent / "VINCO_BaseCatalog.tsv")


if __name__ == "__main__":
    sys.exit(main())
