#!/usr/bin/env python3
"""Looks at a finished language file before it goes to others (docs/TRANSLATING.md). Changes nothing.

    python -I tools/lang_check.py D:/pl.txt [--all]

Mistakes: the menu leaves the whole file out, or this line of it. Hints: the line is used, but somebody should look at it. --all: every one
of them instead of the first twenty of each sort. The program ends with 1 when there are mistakes.
"""
import argparse
import collections
import difflib
import re
import sys
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.dont_write_bytecode = True
import lang_new  # noqa: E402

LARGEST = 8 << 20  # kLargest in menu/lang_list.h
# How the menu copes with a writing (seen in pictures, docs/TRANSLATING.md).
WRITINGS = {"ARABIC": "from right to left", "HEBREW": "from right to left", "CJK": "without blanks", "HIRAGANA": "without blanks", "KATAKANA": "without blanks",
            "THAI": "without blanks", "LAO": "without blanks", "KHMER": "without blanks", "MYANMAR": "without blanks"}
WHY = {"from right to left": "is written from right to left: the letters are drawn, but the menu sets every line at the left and puts sentences together from left to right",
       "without blanks": "has no blanks between its words: the menu breaks a line only at blanks, so long texts are cut or broken at any letter"}


def gaps(s):
    return len(re.findall(r"\{\}|\{[1-9]\}", s))


def fits(key, value):
    """files::fits in menu/lang_list.h: with another number of # or {} the menu leaves the line out."""
    return key.count("#") == value.count("#") and gaps(key) == gaps(value) and value.strip(" \t") != ""


def look(path, root=ROOT):
    """(mistakes, hints, what it has): lists of (sort, text)."""
    bad, hints, name = [], [], ""
    raw = path.read_bytes()
    if len(raw) > LARGEST:
        return [("the file", "it is larger than 8 MB")], [], {}
    if not lang_new.CODE.fullmatch(path.stem.lower()) or path.suffix.lower() != ".txt":
        bad.append(("the file", f"its name has to be a short code, such as pl.txt, not {path.name}"))
    try:
        if raw[:2] in (b"\xff\xfe", b"\xfe\xff") or b"\0" in raw:
            raise ValueError
        text = raw.decode("utf-8-sig")
    except ValueError as e:
        at = raw[: getattr(e, "start", 0)].count(b"\n") + 1
        return bad + [("the file", f"it is not saved as UTF-8 (line {at})")], [], {}
    known = {c: lang_new.table(root / "lang" / f"{c}.txt") for c in ("de", "es")}
    english = set(known["de"]) | set(known["es"])
    seen, strange, writings, texts, same = {}, [], collections.Counter(), 0, 0
    for n, line in enumerate(text.split("\n"), 1):
        line = line.rstrip("\r")
        if n <= 60 and not name:
            m = re.match(r"#[ \t]*language:(.*)", line, re.I)
            name = m.group(1).strip() if m else ""
        if not line.strip():
            continue
        if line.startswith("#"):
            if "\\" + line.partition(" => ")[0] in english:
                hints.append(("a note that looks like a text", f"{n}: a text that begins with # is written \\#: {line[:80]}"))
            continue
        both = lang_new.split(line)
        if not both or (both[1] and " => " not in line):
            bad.append(("no translation", f"{n}: there is no ' => ' in it: {line[:80]}"))
            continue
        key, value = both
        if not value.strip():
            continue
        if key in seen:
            hints.append(("twice", f"{n}: also in line {seen[key]}, the later one counts: {key[:80]}"))
        seen[key] = n
        if not fits(key, value):
            bad.append(("a # or a {} too many or missing", f"{n}: {line[:140]}"))
            continue
        texts += 1
        same += key == value and bool(re.search(r"[A-Za-z]{3}", key))
        numbered = lang_new.NUMBER.sub("#", key)  # "2 days" beside "# days": an exact number, which is meant
        if key not in english and (numbered == key or not {numbered, "\\" + numbered} & english):
            strange.append((n, key))
        for what in ("$", "*", "\\n"):
            if key.count(what) != value.count(what):
                hints.append((f"another number of {what}", f"{n}: {line[:140]}"))
        if (key[:1], key[-1:]).count(" ") != (value[:1], value[-1:]).count(" "):
            hints.append(("a blank at the beginning or the end", f"{n}: {line[:140]}"))
        longest = max(len(t) for t in (key, known["de"].get(key, ""), known["es"].get(key, "")))
        if len(key) <= 40 and len(value) > max(longest * 1.3, longest + 6):
            hints.append(("much longer than in the other languages", f"{n}: {len(value)} letters, the longest of the others has {longest}: {line[:120]}"))
        for c in value:
            if c > "\u024f" and c.isalpha():
                writings[unicodedata.name(c, "?").split(" ")[0]] += 1
    if not name:
        bad.append(("the file", "the line with its name is missing (# language: ...)"))
    if not texts:
        bad.append(("the file", "it has no line with a translation"))
    for n, key in strange:
        near = difflib.get_close_matches(key, english, 1, 0.9) if len(strange) <= 40 else []
        hints.append(("a text the menu does not have", f"{n}: {key[:80]}" + (f"   it has: {near[0][:80]}" if near else "")))
    for writing, count in writings.items():
        if writing in WRITINGS and count > 20:
            hints.append(("the writing", f"{writing} {WHY[WRITINGS[writing]]}"))
    return bad, hints, {"name": name, "texts": texts, "of": len(english), "same": same, "known": len([k for k in seen if k in english])}


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    ask = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ask.add_argument("file", type=Path)
    ask.add_argument("--all", action="store_true")
    a = ask.parse_args()
    if not a.file.is_file():
        return print(f"there is no {a.file}") or 1
    bad, hints, has = look(a.file)
    for title, found in (("MISTAKES", bad), ("HINTS", hints)):
        sorts = collections.OrderedDict()
        for sort, text in found:
            sorts.setdefault(sort, []).append(text)
        for sort, all_of_them in sorts.items():
            print(f"{title}: {sort} ({len(all_of_them)})")
            for text in all_of_them if a.all else all_of_them[:20]:
                print("  " + text)
            if len(all_of_them) > 20 and not a.all:
                print(f"  ... {len(all_of_them) - 20} more (--all)")
    if has:
        print(f"{has['name'] or '(no name)'}: {has['known']} of {has['of']} texts translated ({100 * has['known'] / max(1, has['of']):.1f} %), {has['same']} of them the same as in English")
    print("The menu can use it." if not bad else "The menu leaves these lines out." if has.get("texts") and has.get("name") and not any(s == "the file" for s, _ in bad) else "The menu cannot use this file yet.")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
