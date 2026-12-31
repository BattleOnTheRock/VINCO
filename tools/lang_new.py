#!/usr/bin/env python3
"""Makes a file for a new language of the menu, or brings an older one up to date (docs/TRANSLATING.md).

    python -I tools/lang_new.py pl "Polski"                 writes pl.txt here: every English text, nothing behind the "=>"
    python -I tools/lang_new.py pl "Polski" --beside de      with the German line as a note over each one
    python -I tools/lang_new.py pl "Polski" --file D:/pl.txt another place

When the file is there already, its translations stay: texts that are new come in empty, texts the menu no longer has go to the end.
The most important texts come first: rows and buttons, then messages, then descriptions, then the built-in mods. A line without a
translation is no mistake, that text stays English.
"""
import argparse
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CODE = re.compile(r"[a-z]{2,3}(-[a-z0-9]{2,8})?")  # goodCode in menu/lang_list.h
NUMBER = re.compile(r"[0-9](?:[0-9]|[.,](?=[0-9]))*")  # what the menu writes as # in a key
BUILT_IN = ("en", "de", "es")
GROUPS = (  # a headline, and the kinds of tools/lang_coverage.py that belong under it
    ("1. Rows, choices and buttons of the menu", ("label", "value", "drawn", "host")),
    ("2. Messages of the menu", ("notification",)),
    ("3. Descriptions in the menu", ("description",)),
    ("4. Rows and choices of the built-in mods", ("mod label", "mod value")),
    ("5. Messages of the built-in mods", ("mod notification",)),
    ("6. Guides and pages of the built-in mods", ("mod guide", "mod text")),
    ("7. Everything else: pieces of sentences, lists of parts, the credits", ()),
)
OLD = "Texts the menu no longer has"


def split(line):
    """The two sides of a line as they are written, or nothing for a note or an empty line."""
    line = line.rstrip("\r\n")
    if not line.strip() or line.startswith("#"):
        return None
    key, arrow, value = line.partition(" =>")
    return (key, value[1:] if value.startswith(" ") else value) if arrow else None


def table(path):
    """English => translation of a file, as they are written there (\\n and \\# stay)."""
    out = {}
    for line in path.read_text(encoding="utf-8-sig").split("\n"):
        both = split(line)
        if both:
            out[both[0]] = both[1]
    return out


def english(root=ROOT):
    """Every English text the menu looks up, in the order of the German file."""
    keys = dict.fromkeys(table(root / "lang" / "de.txt"))
    keys.update(dict.fromkeys(table(root / "lang" / "es.txt")))
    return list(keys)


def kinds(root=ROOT):
    """What kind of text each one is, read from the sources: {text as the tables write it: number of its group}."""
    spec = importlib.util.spec_from_file_location("lang_coverage", root / "tools" / "lang_coverage.py")
    cov = importlib.util.module_from_spec(spec)
    sys.modules["lang_coverage"] = cov
    spec.loader.exec_module(cov)
    number = {kind: n for n, (_, of) in enumerate(GROUPS) for kind in of}
    out = {}
    for t in cov.collect():
        if t.kind in number:
            key = str(t.text).replace("\n", "\\n")
            key = "\\" + key if key.startswith("#") else key
            out[key] = min(out.get(key, 99), number[t.kind])
    return out


def build(code, name, have, beside, keys, group):
    rows = [[] for _ in GROUPS]
    for key in keys:
        rows[group.get(key, len(GROUPS) - 1)].append(key)
    done = sum(1 for key in keys if have.get(key, "").strip())
    out = [f"# VINC\u00d8: {name}. One text per line: English => translation. Saved as UTF-8.",
           f"# language: {name}",
           "# The line above is the name in the settings. The name of this file is the code of the language: " + code + ".txt",
           "# Put it into the folder VINCO\\lang beside the menu; a running game finds it within two seconds, also after every change.",
           "# A line without a translation stays English. Keep # (a number), {} (a changing word), *...*, $ and \\n. docs/TRANSLATING.md tells more.",
           f"# {done} of {len(keys)} texts translated when this file was made.", ""]
    for (head, _), part in zip(GROUPS, rows):
        if part:
            out += [f"# --- {head} ---"]
            for key in part:
                if beside and beside.get(key):
                    out.append(f"#   {beside[key]}")
                out.append(f"{key} => {have.get(key, '')}".rstrip() + ("" if have.get(key) else " "))
            out.append("")
    known = set(keys)
    gone = [(k, v) for k, v in have.items() if k not in known and v.strip()]
    if gone:
        out += [f"# --- {OLD} ---"] + [f"{k} => {v}" for k, v in gone] + [""]
    return "\n".join(out), done, len(keys), len(gone)


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    ask = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ask.add_argument("code", help="pl, cs, tr, pt-br ...")
    ask.add_argument("name", help="the language in its own words: Polski")
    ask.add_argument("--file", type=Path)
    ask.add_argument("--beside", choices=("de", "es"), help="write this translation as a note over each line")
    ask.add_argument("--plain", action="store_true", help="in the order of the German file, without groups (faster)")
    a = ask.parse_args()
    if not CODE.fullmatch(a.code):
        return print(f"{a.code!r} is no code: two or three small letters, such as pl, or pt-br") or 1
    if a.code in BUILT_IN:
        return print(f"{a.code} is built in: its texts are in lang/{a.code}.txt") or 1
    path = a.file or Path(f"{a.code}.txt")
    if path.stem.lower() != a.code:
        return print(f"the file has to be named {a.code}.txt") or 1
    have = table(path) if path.exists() else {}
    beside = table(ROOT / "lang" / f"{a.beside}.txt") if a.beside else None
    text, done, all_of_them, gone = build(a.code, a.name, have, beside, english(), {} if a.plain else kinds())
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{path}: {all_of_them} texts, {done} of them translated" + (f", {gone} the menu no longer has are at the end" if gone else ""))
    return 0


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.exit(main())
