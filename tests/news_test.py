"""The window "What's new" of the launch screen: its two lists in menu/news.h (31 December 2026).

  present   there are points for the version the project has now, the newest stand on top
  short     at most twelve points and twelve plans; a title, one sentence, two to four more; each short enough for its line
  spoken    every text is in lang/de.txt and lang/es.txt
  honest    each plan names a point of ROADMAP.md that is there and not ticked off, promises no date and does not speak of the Swapper
  one list  no second list in the launch screen: menu/launch_news.h takes its texts from here

Usage:  python -I tests/news_test.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ITEM = re.compile(r'((?:    //[^\n]*\n)?)    \{"([^"]*)", (I_\w+), (true|false), ((?:"(?:[^"\\]|\\.)*",? ?)+)\s*\{((?:"(?:[^"\\]|\\.)*",?\s*)+)\}\}')
TEXT = re.compile(r'"((?:[^"\\]|\\.)*)"')
DATE = re.compile(r"\b(?:20\d\d|January|February|March|April|June|July|August|September|October|November|December|next (?:week|month|year)|soon)\b", re.I)


def plain(text):
    raw = re.sub(r"\\x([0-9A-F]{2})", lambda m: chr(int(m[1], 16)), text).replace('\\"', '"')
    return raw.encode("latin-1").decode("utf-8")


def items(source, name):
    body = source.split(f"NewsItem {name}[] = {{\n", 1)[1].split("\n};", 1)[0]
    found = [{"note": m[1].strip(), "since": m[2], "testing": m[4] == "true", "head": [plain(t) for t in TEXT.findall(m[5])], "more": [plain(t) for t in TEXT.findall(m[6])]}
             for m in ITEM.finditer(body)]
    return found, len(re.findall(r'^    \{"', body, re.M))


def faults(source, version, roadmap, tables):
    out = []
    lists = {}
    for name in ("kNews", "kPlans"):
        lists[name], count = items(source, name)
        if len(lists[name]) != count:
            out.append(f"{name}: {count} points, {len(lists[name])} can be read")
        if not 1 <= count <= 12:
            out.append(f"{name}: {count} points, 1 to 12 wanted")
        for item in lists[name]:
            title = item["head"][0]
            if len(item["head"]) != 2 or not 2 <= len(item["more"]) <= 4:
                out.append(f"{title}: a title, one sentence and two to four more are wanted")
            if len(title) > 40:
                out.append(f"{title}: the title is longer than 40 letters")
            for text in item["head"][1:]:
                if len(text) > 90:
                    out.append(f"{title}: the sentence is longer than 90 letters")
            for text in item["more"]:
                if len(text) > 130:
                    out.append(f"{title}: longer than 130 letters: {text}")
            for text in item["head"] + item["more"]:
                out += [f"{code}: not translated: {text}" for code, table in tables.items() if text not in table]
    news = [tuple(map(int, i["since"].split("."))) for i in lists["kNews"]]
    if version not in [i["since"] for i in lists["kNews"]]:
        out.append(f"nothing new for {version}")
    if news != sorted(news, reverse=True):
        out.append("the newest version has to stand on top")
    ticked = [line for line in roadmap.splitlines() if line.startswith("- [x]")]
    for item in lists["kPlans"]:
        title, point = item["head"][0], item["note"].removeprefix("// ROADMAP.md: ")
        words = " ".join(item["head"] + item["more"])
        if point == item["note"] or not re.search(r"(?:^#+ |\*\*)" + re.escape(point) + r"(?:\*\*|$)", roadmap, re.M):
            out.append(f"{title}: ROADMAP.md has no point \"{point}\"")
        if any(point in line for line in ticked):
            out.append(f"{title}: done, says ROADMAP.md")
        if DATE.search(words):
            out.append(f"{title}: a date or a promise")
        if re.search(r"swapper|live edit", words, re.I):
            out.append(f"{title}: speaks of what is locked")
    return out


def main():
    read = lambda path: (ROOT / path).read_text(encoding="utf-8")
    source, roadmap = read("menu/news.h"), read("ROADMAP.md")
    version = re.search(r"^project\(VINCO VERSION (\d+\.\d+\.\d+)", read("CMakeLists.txt"), re.M)[1]
    tables = {code: {line.partition(" => ")[0] for line in read(f"lang/{code}.txt").splitlines() if " => " in line} for code in ("de", "es")}
    found = faults(source, version, roadmap, tables)
    if '#include "news.h"' not in read("menu/launch_news.h") or "NewsItem kNews[]" in read("menu/launch_news.h"):
        found.append("menu/launch_news.h has to take its list from menu/news.h")
    # the test tests itself: each fault put in has to be found
    first = items(source, "kNews")[0][0]["head"][0]
    bad = {
        "a version without points": (source, "9.9.9", roadmap, tables),
        "a text without translation": (source.replace(first, first + " now", 1), version, roadmap, tables),
        "a plan that is not in the roadmap": (source.replace("// ROADMAP.md: More languages", "// ROADMAP.md: Flying cars", 1), version, roadmap, tables),
        "a date": (source.replace("Later, outside of missions.", "In March, outside of missions.", 1), version, roadmap, tables),
        "the Swapper": (source.replace("Later, outside of missions.", "With the Swapper.", 1), version, roadmap, tables),
        "a point that cannot be read": (source.replace("true, \"There are", "maybe, \"There are", 1), version, roadmap, tables),
    }
    for name, case in bad.items():
        if len(faults(*case)) <= len(found):
            found.append(f"the self test does not find: {name}")
    for fault in found:
        print("news_test:", fault)
    print(f"news_test: {'FAIL' if found else 'PASS'} ({len(items(source, 'kNews')[0])} points, {len(items(source, 'kPlans')[0])} plans, {len(bad)} cases of the self test)")
    return bool(found)


if __name__ == "__main__":
    sys.exit(main())
