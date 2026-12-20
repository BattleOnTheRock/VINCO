"""Regression test for confirmed features (ROADMAP.md, P0 quality).

Every row whose text records an in-game confirmation (maturity Stable) is listed in tests/regression_stable.tsv with
the natives the menu calls. The test fails when such a row disappears, loses its confirmation, or when a native the
menu used before is no longer called or no longer in the NativeDB table. A row removed on purpose is taken out with
    python -I tests/regression_test.py --update
and the change shows in the diff of the .tsv for review.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import list_features as lf  # noqa: E402
import used_natives as un  # noqa: E402

SNAP = ROOT / "tests" / "regression_stable.tsv"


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
    return stable, natives, db


def main():
    stable, natives, db = current()
    if "--update" in sys.argv:
        SNAP.write_text("# kind\tgroup\ttab\trow (or native NAME) - written by tests/regression_test.py --update\n"
                        + "\n".join(sorted(stable | natives)) + "\n", encoding="utf-8", newline="\n")
        print(f"regression_test: snapshot written ({len(stable)} stable rows, {len(natives)} natives)")
        return 0
    if not SNAP.exists():
        print("regression_test: FAIL - no snapshot, run with --update once")
        return 1
    want = {l for l in SNAP.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")}
    lost = sorted(want - stable - natives)
    for l in lost:
        kind, rest = l.split("\t", 1)
        print(f"regression_test: {'confirmed row' if kind == 'row' else 'native'} gone or no longer confirmed: {rest.replace(chr(9), ' > ')}")
    names_in_db = set(db.values())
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
