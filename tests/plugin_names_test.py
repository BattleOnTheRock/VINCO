"""The names the pages tell authors of plugins are names of the SDK (sdk/vinco).

    python -I tests/plugin_names_test.py [root]

  every page       no drawing call of the time before 1.0.0
  the change log   whatever stands as code in a point "For plugins" or "For plugin authors" is in a header of the SDK
The history of the releases up to 0.10.0 may name what there was then.
"""
import pathlib
import re
import sys

GONE = re.compile(r"\bdraw(?:Rect|Text|TextStyled|TextTurned|Polygon|PolygonGradient|Image|ImageRegion)\b")
FOR_PLUGINS = re.compile(r"\bFor (?:plugins|plugin authors)\b")
HISTORY = re.compile(r"Release 0\.\d+\.\d+")


def faults(name, text, sdk):
    """(line number, what is wrong) for a page; sdk: all words of the headers"""
    out = []
    for n, line in enumerate(text.splitlines(), 1):
        if name == "CHANGELOG.md" and HISTORY.search(line):
            break
        out += [(n, f"{word} is gone") for word in GONE.findall(line)]
        if name == "CHANGELOG.md" and FOR_PLUGINS.search(line):
            words = {w for code in re.findall(r"`([^`]+)`", line) if "." not in code for w in re.findall(r"[A-Za-z_]\w+", code)}
            out += [(n, f"{word} is not in the SDK") for word in sorted(words - sdk) if not GONE.fullmatch(word)]
    return out


def self_test():
    sdk = {"Look", "around"}
    cases = [("CHANGELOG.md", "- For plugins: `drawTextTurned`", 1), ("CHANGELOG.md", "- For plugins: `Look::around` in `VINCOHook.dll`", 0),
             ("CHANGELOG.md", "- For plugin authors: `Look::turned`", 1), ("CHANGELOG.md", "- For mods: `vh.street`", 0),
             ("CHANGELOG.md", "- **Release 0.10.0**\n- For plugins: `drawPolygon`", 0), ("docs/a.md", "`drawImageRegion(id)`", 1), ("docs/a.md", "`vh.draw_rect`, `drawRectangle`", 0)]
    for name, text, wanted in cases:
        assert len(faults(name, text, sdk)) == wanted, (name, text, faults(name, text, sdk))


def main():
    self_test()
    root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent)
    sdk = {w for f in (root / "sdk/vinco").glob("*.h") for w in re.findall(r"[A-Za-z_]\w+", f.read_text(encoding="utf-8"))}
    pages = [p for p in [*root.glob("*.md"), *(root / "docs").rglob("*.md"), *(root / "examples").rglob("*.md")]
             if not re.match(r"0\.", p.name)]  # docs/releases/0.x.y.md is history
    wrong = [f"FAIL {name}:{n}: {what}" for p in sorted(pages) for name in [p.relative_to(root).as_posix()]
             for n, what in faults(name, p.read_text(encoding="utf-8"), sdk)]
    print("\n".join(wrong + [f"plugin_names_test: {f'FAIL ({len(wrong)})' if wrong else 'PASS'} ({len(pages)} pages)"]))
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main())
