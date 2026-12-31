#!/usr/bin/env python3
"""tools/lang_new.py and tools/lang_check.py: an empty file, one that is brought up to date, and every mistake the checker has to find.
What the checker calls a mistake is what menu/lang_list.h leaves out (tests/langfilestest.cpp).   python -I tests/lang_tools_test.py [source]"""
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
sys.path.insert(0, str(ROOT / "tools"))
import lang_check  # noqa: E402
import lang_new  # noqa: E402

bad = checks = 0


def check(ok, what):
    global bad, checks
    checks += 1
    if not ok:
        bad += 1
        print("FAIL:", what)


keys = lang_new.english(ROOT)
check(len(keys) > 20000 and len(keys) == len(set(keys)), f"{len(keys)} texts, each once")
text, done, every, gone = lang_new.build("pl", "Polski", {"Back": "Wstecz", "An old text": "Stary"}, {"Back": "Zur\u00fcck"}, keys, {"Settings": 0})
lines = text.split("\n")
check("# language: Polski" in lines and "Back => Wstecz" in lines and "#   Zur\u00fcck" in lines, "its name, what was translated, the German note")
check((done, every, gone) == (1, len(keys), 1) and lines.index("An old text => Stary") > lines.index("Back => Wstecz"), "the old text is at the end")
check(lines.index("Settings => ") < lines.index("Back => Wstecz"), "the important ones first")
check(sum(1 for line in lines if not line.startswith("#") and line.rstrip().endswith("=>")) == len(keys) - 1, "all others are empty")

with tempfile.TemporaryDirectory() as folder:
    def look(data, name="pl.txt"):
        path = Path(folder) / name
        path.write_bytes(data if isinstance(data, bytes) else data.encode("utf-8"))
        return lang_check.look(path, ROOT)

    def finds(where, sort):
        return any(sort in s or sort in t for s, t in where)

    faults, hints, has = look(text)
    check(not faults and has["name"] == "Polski" and has["texts"] == 2 and finds(hints, "does not have"), "a file made by lang_new, with one old text")
    check(lang_new.build("pl", "Polski", lang_new.table(Path(folder) / "pl.txt"), None, keys, {})[1:] == (1, len(keys), 1), "made again: nothing is lost")
    good = "# language: Polski\nBack => Wstecz\n"
    check(not look(good)[0] and not look(good)[1], "a small good file")
    for data, name, sort in ((good.replace("# language: Polski\n", ""), "pl.txt", "name is missing"), ("# language: Polski\nBack => \n", "pl.txt", "no line with a translation"),
                             (good.encode("utf-16"), "pl.txt", "UTF-8"), ("# language: Polski\nBack => Wr\u00f3\u0107\n".encode("cp1250"), "pl.txt", "UTF-8"),
                             (good, "polish.txt", "short code"), (good + "\\# days => dni\n", "pl.txt", "too many or missing"), (good + "{} is with you => z tob\u0105\n", "pl.txt", "too many or missing"),
                             (good + "Settings = Ustawienia\n", "pl.txt", "no translation")):
        check(finds(look(data, name)[0], sort), f"a mistake: {sort}")
    for data, sort in ((good + "Back => Cofnij\n", "twice"), (good + "Bakc to the menu that is not there => X\n", "does not have"), (good + "Language => Bardzo d\u0142ugi tekst zamiast jednego s\u0142owa\n", "much longer"),
                       (good + "# days => # dni\n", "looks like a text"), (good + "Settings => " + "\u0627" * 30 + "\n", "right to left")):
        faults, hints, _ = look(data)
        check(not faults and finds(hints, sort), f"a hint: {sort}")

for path in sorted((ROOT / "tests" / "lang").glob("*.txt")):
    faults, hints, has = lang_check.look(path, ROOT)
    check(not faults and not finds(hints, "does not have") and has["texts"] >= 25, f"the sample {path.name}: {faults} {hints}")
print(f"lang_tools_test: {'FAIL' if bad else 'PASS'} ({checks} checks, {bad} failed)")
sys.exit(1 if bad else 0)
