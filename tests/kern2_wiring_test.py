#!/usr/bin/env python3
"""Small places of the menu core that the second part of the audit put right, read from the source: each of them has its rule tested
elsewhere (named below), and this says that the menu still goes through it.

    python -I tests/kern2_wiring_test.py [source folder]
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
bad = []


def check(what, ok):
    if not ok:
        bad.append(what)


def body(name):
    at = menu.index("void " + name + "() {")
    return menu[at:menu.index("\n}\n", at)]


# The weapon and the clothing library search as the other libraries do: every word somewhere, in any order (word_search.h, keywordstest).
for name, fields in (("rebuildWeaponFilter", "{w.name, w.group, vhweapons::typeWords(w.item)}"), ("rebuildClothingFilter", "{c.base, c.variant, c.category, c.who}")):
    text = body(name)
    check(name + " searches by words", "wordsearch::wordsOf(" in text and "wordsearch::finds(typed, " + fields + ")" in text and "containsInsensitive(" not in text)
# The words are split once for the list, not once for each entry.
for name in ("rebuildWeaponFilter", "rebuildClothingFilter"):
    text = body(name)
    check(name + " splits what was typed before the loop", text.index("wordsearch::wordsOf(") < text.index("for (size_t i = 0;"))

# vh.adopt keeps a car of the story out. The game's sign for "of the story" is that a script holds the person, and that is so for everybody a
# mod made or took over and for your bodyguards as well: with your partner at the wheel your own car was called one of the story (2026-12-26).
pages = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
at = pages.index("std::string adopt(Entity e) override {")
rule = pages[at:pages.index("\n    }\n", at)]
check("vh.adopt: a car is of the story by who sits in it, not by a person of a mod or a bodyguard",
      "inside == otherCharacter() || (vhgs::storyPerson(inside) && !::modOwns(inside) && !isGuard(inside))" in rule)

for line in bad:
    print("FAIL", line)
print("kern2_wiring_test: " + ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
