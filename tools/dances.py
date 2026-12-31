"""Writes the dances of the menu and of the mods out of the one table data/dances.tsv.

    python -I tools/dances.py            writes menu/dances.inc and dances.lua beside every dance.lua of the built-in mods
    python -I tools/dances.py --check    writes nothing; exit code 1 when one of them is not what the table says
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from shared import joaat  # noqa: E402

# key, the words of the menu. The menu keeps the number of a style: new ones only at the end.
STYLES = [("hiphop", "Hip-hop"), ("latin", "Latin"), ("rock", "Rock"), ("techno", "Techno"), ("hands", "Hands in the air"),
          ("rock_drink", "Rock, with a drink"), ("latin_drink", "Latin, with a drink"), ("awkward", "Awkward"), ("tipsy", "Tipsy")]
FIELDS = ["name", "style", "strength", "forms", "offer", "way", "after"]
MADE = "made by tools/dances.py out of data/dances.tsv: do not edit here"


def read(root: Path = ROOT) -> list[dict]:
    lines = [x for x in (root / "data" / "dances.tsv").read_text(encoding="utf-8").splitlines() if x and not x.startswith("#")]
    assert lines[0].split("\t") == FIELDS, "the head of data/dances.tsv"
    rows, keys, seen = [], [k for k, _ in STYLES], set()
    for line in lines[1:]:
        r = dict(zip(FIELDS, line.split("\t"), strict=True))
        assert r["style"] in keys, f"{r['name']}: no style {r['style']}"
        assert r["strength"] in "1234" and r["forms"] in ("m", "f", "mf") and r["offer"] in ("yes", "no") and r["way"] in ("scenario", "anim"), line
        assert 0 <= int(r["after"]) <= 20000, line
        assert "sexy" not in r["name"] and "twerk" not in r["name"], f"{r['name']}: not in VINCO"
        assert (r["style"], r["strength"]) not in seen and r["name"] not in {x["name"] for x in rows}, f"{r['name']}: twice"
        seen.add((r["style"], r["strength"]))
        rows.append(r)
    return rows


def inc(rows: list[dict]) -> str:
    out = [f"// {MADE}", "struct Dance { const char* scenario; uint32_t hash; int style, strength; bool man, woman; int after; };",
           "const char* const kDanceStyles[] = {" + ", ".join(f'"{t}"' for _, t in STYLES) + "};", "const Dance kDances[] = {"]
    keys = [k for k, _ in STYLES]
    for r in rows:  # the menu starts postures only
        if r["offer"] == "yes" and r["way"] == "scenario":
            flags = ", ".join("true" if f in r["forms"] else "false" for f in "mf")
            out.append(f'    {{"{r["name"]}", 0x{joaat(r["name"]):08X}u, {keys.index(r["style"])}, {r["strength"]}, {flags}, {r["after"]}}},')
    out += ["    {nullptr, 0, -1, 0, false, false, 0},  // the end; also there when nothing is offered", "};", ""]
    return "\n".join(out)


def lua(rows: list[dict]) -> str:
    out = [f"-- {MADE}", "return {"]
    for r in rows:
        if r["offer"] == "yes":
            out.append(f'  {{name = "{r["name"]}", style = "{r["style"]}", strength = {r["strength"]}, forms = "{r["forms"]}", way = "{r["way"]}", after = {r["after"]}}},')
    return "\n".join([*out, "}", ""])


def files(root: Path = ROOT) -> dict[Path, str]:
    rows = read(root)
    made = {root / "menu" / "dances.inc": inc(rows)}
    for p in sorted((root / "mods-builtin" / "scripts").rglob("dance.lua")): made[p.with_name("dances.lua")] = lua(rows)
    return made


def main() -> int:
    old = [p for p, text in files().items() if not p.exists() or p.read_text(encoding="utf-8") != text]
    if "--check" in sys.argv:
        for p in old: print(f"{p.relative_to(ROOT)} is not what data/dances.tsv says: python -I tools/dances.py")
        return 1 if old else 0
    made = files()
    for p in old: p.write_text(made[p], encoding="utf-8", newline="\n"); print("written:", p.relative_to(ROOT))
    return 0


if __name__ == "__main__":
    sys.exit(main())
