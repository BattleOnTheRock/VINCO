# The questions of the rounds (mods-builtin/scripts/probe/rounds.txt) that name cases of a mod: "mod:<id>/<case> ; <case>". The menu looks for each
# name in the text of that mod's test.lua and in no other file (menu/release_rounds.h, brings()). A name it does not find is skipped with one line in
# a log: on 2026-12-30 seven questions were never asked, because their cases lie in files of their own. Such a file is named in test.lua by a
# comment, --   T.case("the beginning of the name"), and this test sees to it. A comment for a case that is not there would be as bad: the name has
# to stand in a line of the mod's tests that is no comment, too.
# Run: python -I -B tests/rounds_cases_test.py
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPTS = ROOT / "mods-builtin" / "scripts"
PARTS = SCRIPTS / "better-life" / "parts"
FOUND = ('T.case("', 'Case("', 'K.real("')      # as brings() looks for them
rule = (ROOT / "menu" / "release_rounds.h").read_text(encoding="utf-8")
for begin in FOUND:
    assert '"' + begin.replace('"', '\\"') + '"' in rule, f"menu/release_rounds.h no longer looks for {begin}: this test has to follow"


def folder(mod):
    for place in (SCRIPTS / mod, PARTS / mod):
        if (place / "manifest.ini").is_file():
            return place
    return None


def real(name, text):                            # a few names are put together by a function of the test: story("a start..."), "tour " .. number
    if '"' + name in text:
        return True
    tail = name.rsplit(": ", 1)[-1]
    return bool(tail) and ('"' + tail in text or bool(re.search(r"\d$", tail)) and '"' + tail.rstrip("0123456789") + '"' in text)


def code(place):                                 # the lines of the mod's tests without the comments
    out = []
    for file in sorted(place.glob("*test*.lua")):
        out += [line for line in file.read_text(encoding="utf-8").splitlines() if not line.lstrip().startswith("--")]
    return "\n".join(out)


wrong, asked, tests, lines = [], 0, {}, {}
for line in (SCRIPTS / "probe" / "rounds.txt").read_text(encoding="utf-8").splitlines():
    cells = line.split("|")
    if len(cells) < 5 or cells[1] not in ("a", "b") or not cells[3].startswith("mod:"):
        continue
    mod, _, rest = cells[3][4:].partition("/")
    place = folder(mod)
    if not place or not (place / "test.lua").is_file():
        wrong.append(f"{cells[0]}: no mod with a test: {mod}")
        continue
    rest = re.sub(r"@-?[\d.]+,-?[\d.]+,-?[\d.]+$", "", rest)
    if mod not in tests:
        tests[mod], lines[mod] = (place / "test.lua").read_text(encoding="utf-8"), code(place)
    without = rest.startswith("!")               # all but these: the menu does not look for them, but a wrong name would leave nothing out
    for name in filter(None, rest.lstrip("!").split(" ; ")):
        asked += 1
        if not without and not any(begin + name in tests[mod] for begin in FOUND):
            wrong.append(f'{cells[0]}: the menu does not find "{name}" in the test.lua of {mod}: name it there, --   T.case("{name}")')
        elif not real(name, lines[mod]):
            wrong.append(f'{cells[0]}: no case of {mod} begins with "{name}"')
assert asked > 100, f"only {asked} names of cases read"
assert not wrong, "questions that would never be asked:\n  " + "\n  ".join(wrong)
print(f"rounds_cases_test: PASS ({asked} names of cases in {len(tests)} mods)")
