"""Regression test for confirmed features (ROADMAP.md, P0 quality).

Every row whose text records an in-game confirmation (maturity Stable) is listed in tests/regression_stable.tsv with
the natives the menu calls. The test fails when such a row disappears, loses its confirmation, or when a native the
menu used before is no longer called or no longer in the NativeDB table. Natives are compared by their number: the same one is
TASK::IS_PED_RUNNING in one file and vh::invoke<bool>(0x...) in the next. A row removed on purpose is taken out with
    python -I tests/regression_test.py --update
and the change shows in the diff of the .tsv for review.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import list_features as lf  # noqa: E402
import used_natives as un  # noqa: E402

SNAP = ROOT / "tests" / "regression_stable.tsv"
# Taken out although the menu still does what it was called for, and the reason is not to be seen in the change itself.
GONE = {
    "WEAPON::IS_WEAPON_VALID": "it was asked for the number of a weapon type, which the library gave out where it knew no item. Now every weapon of the library is "
                               "an item, from the list in the menu or the game's own (libraryWeapons), and that has another number. Nothing else checks "
                               "a number: the hook refuses only 0, and what a mod gives to vh.give_weapon goes to the game as it is, as it always did",
}


def current():
    groups, rows_by_page = lf.collect()
    stable = set()
    for group, pages in groups:
        for name, page, entries in pages:
            for e in entries or []:
                if e[0] == "row" and e[2] and e[2][2].startswith("Stable"):
                    stable.add(f"row\t{group}\t{name}\t{e[1]}")
                elif e[0] == "open":
                    for r in rows_by_page.get(e[2]) or []:
                        if r[2].startswith("Stable"):
                            stable.add(f"row\t{group}\t{name}\t› {lf.c_text(r[0])}")
    used, db = un.collect()
    natives = {f"native\t{name}" for name in used.values()}
    return stable, natives, db, set(used)


def number_of(name, sdk, by_name):
    """The number of a native from NAMESPACE::NAME, NAMESPACE::_0x<number> or raw::NAME; None: no list knows it."""
    short = name.split("::", 1)[1]
    if name in sdk:
        return sdk[name]
    if m := re.fullmatch(r"_?0x([0-9A-Fa-f]{16})", short):
        return int(m.group(1), 16)
    return by_name.get(short)


def lost_natives(names, called, sdk, db):
    """Of these names the ones whose native is not called any more, with the reason."""
    by_name = {name.split("::", 1)[1]: number for name, number in sdk.items()}  # the old names as well, which go on working
    by_name.update({name: number for number, name in db.items()})
    out = []
    for name in sorted(names):
        number = number_of(name, sdk, by_name)
        if number not in called:
            out.append((name, "in no list of natives" if number is None else f"0x{number:016X}"))
    return out


def lost_natives_names(names, called, db):
    return [name for name, _ in lost_natives(names, called, un.sdk_map(), db)]


def self_test():
    sdk, db = {"TASK::RUNS": 0x11, "TASK::STOPS": 0x22}, {0x11: "RUNS", 0x22: "STOPS", 0x33: "WALKS"}
    names = ["TASK::RUNS", "TASK::STOPS", "raw::WALKS", "PED::_0x00000000000000AB", "raw::0x00000000000000CD", "PED::NEVER_WAS"]
    lost = [name for name, _ in lost_natives(names, {0x11, 0x33, 0xAB, 0xCD}, sdk, db)]
    return lost == ["PED::NEVER_WAS", "TASK::STOPS"]


def main():
    if not self_test():
        print("regression_test: FAIL - the comparison by number does not find what is lost")
        return 1
    stable, natives, db, called = current()
    if "--update" in sys.argv:
        SNAP.write_text("# kind\tgroup\ttab\trow (or native NAME) - written by tests/regression_test.py --update\n"
                        + "\n".join(sorted(stable | natives)) + "\n", encoding="utf-8", newline="\n")
        print(f"regression_test: snapshot written ({len(stable)} stable rows, {len(natives)} natives)")
        return 0
    if not SNAP.exists():
        print("regression_test: FAIL - no snapshot, run with --update once")
        return 1
    want = {l for l in SNAP.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")}
    lost = sorted(l for l in want - stable if l.startswith("row\t"))
    for l in lost:
        print(f"regression_test: confirmed row gone or no longer confirmed: {l.split(chr(9), 1)[1].replace(chr(9), ' > ')}")
    for name, number in lost_natives({l.split("\t", 1)[1] for l in want if l.startswith("native\t")}, called, un.sdk_map(), db):
        print(f"regression_test: native no longer called: {name} ({number})")
        lost.append(name)
    for name, reason in GONE.items():
        if f"native\t{name}" in want or name not in lost_natives_names([name], called, db):
            print(f"regression_test: {name} is called or listed again, so its reason in GONE is out of date: {reason}")
            lost.append(name)
    names_in_db = set(db.values()) | {name.split("::", 1)[1] for name, number in un.sdk_map().items() if number in db}
    for n in sorted(natives):
        name = n.split("\t", 1)[1]
        short = name.split("::", 1)[1]
        if not name.startswith("raw::") and short not in names_in_db and not short.startswith("_0x"):
            print(f"regression_test: {name} is not in the NativeDB table")
            lost.append(n)
    gained = len(stable - want)
    print(f"regression_test: {'FAIL' if lost else 'PASS'} ({len(stable)} confirmed rows, {len(natives)} natives"
          + (f", {gained} newly confirmed: run --update to keep them" if gained else "") + ")")
    return 1 if lost else 0


if __name__ == "__main__":
    sys.exit(main())
