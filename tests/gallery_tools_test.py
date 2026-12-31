#!/usr/bin/env python3
"""What tools/make_gallery.py, tools/render_gallery.py and tests/page_fit_test.py read out of the page renderer's files, without a build.

A menu without its mods looks fine and is wrong: until 2026-12-24 render_gallery.py made such pictures without a word, and what was left out of
--game-lists stood only in a log that was deleted at the end.
"""
import contextlib
import io
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import render_gallery  # noqa: E402
import shared  # noqa: E402

problems = []


def same(what, got, wanted):
    if got != wanted:
        problems.append(f"{what}: {got} instead of {wanted}")


GOOD = "VINCO: Lua mods: 0 of 16 running\npagerender: done\n"
same("sixteen mods, none switched on", shared.renderer_said(GOOD), ([], []))
for what, log in (("no mods", "VINCO: Lua mods: 0 of 0 running\n"), ("nobody plays, so no line about mods", "pagerender: done\n"), ("no log", "")):
    if not shared.renderer_said(log)[0]:
        problems.append(f"{what}: not told")
same("all of the file is used", shared.renderer_said(GOOD + "game lists: 9 clothes, 1 uniforms, 2 parts of a weapon, 3 parts of a vehicle; not in the file and made up: nothing\n")[1], [])
same("a broken line and two kinds that are not there", shared.renderer_said(GOOD + "game lists: 1 lines left out, the first is line 286: a colour\ngame lists: 9 clothes, 0 uniforms, 2 parts of a weapon, "
     "0 parts of a vehicle; not in the file and made up: uniforms vehicle\n")[1],
     ["1 line of the file left out, the first is line 286: a colour", "not in the file, so the pictures show made-up ones: uniforms, vehicle"])
same("faults and shortened texts", shared.text_faults("check: a.png: CUT\tNight Fi...  (at 1, 2)\ncheck: a.png: WIDER\tlong  sticks 4 px out of its box  (at 1, 2)\ncheck: 1 faults, 1 texts cut\n"),
     (["a.png: WIDER\tlong  sticks 4 px out of its box  (at 1, 2)"], 1))

# MODS: the first page tells which views there are, and each picture has to be the one of its view.
LEFT = ["MOD MANAGER", "Order of loading", "Profiles", "CLOSE MENU", "Categories", "All mods", "16", "Life", "2", "Jobs", "1", "As one mod", "Every part", "Classic view of this page"]
LISTS = [*LEFT, "Search mods  (NUM /)"]
first = [*LISTS, "16 mods"]
views = render_gallery.library_views(first)
same("the views of the mod library", views, [("Library", 16), ("Life", 2), ("Jobs", 1), ("Order of loading", None), ("Profiles", None), ("Made for other loaders", None), ("Check and tools", None)])
pages = [first, [*LISTS, "2 mods"], [*LISTS, "1 mod"], [*LEFT, "Order of loading"], [*LEFT, "Profiles", "2 mods"], [*LEFT, "Made for other loaders"], [*LEFT, "Check and tools"]]
for i, (name, mods) in enumerate(views):
    same(f"the pages that show {name}", [k for k, texts in enumerate(pages) if render_gallery.shows_view(texts, name, mods)], [i])
same("a page of its own for each view", render_gallery.library_views(["CLOSE MENU", "Built-in", "BUILT-IN"]), [])
none = ["Categories", "All mods", "0", "As one mod", "Classic view of this page", "Search mods  (NUM /)", "NO MODS YET", "0 mods"]
same("an empty library", render_gallery.shows_view(none, *render_gallery.library_views(none)[0]), False)

# The groups and their tabs come from the menu's source.
groups, tabs, labels = render_gallery.menu_tables()
same("a list of tabs for each group", len(groups), len(tabs))
if "MODS" not in groups or not all(tabs):
    problems.append(f"menu/menu.cpp is no longer read: {groups} {tabs}")

told, said = set(), io.StringIO()
with contextlib.redirect_stdout(said):
    for _ in range(3):  # three walks
        shared.tell_once(["1 line of the file left out", "not in the file"], told)
same("told once", said.getvalue(), "--game-lists: 1 line of the file left out\n--game-lists: not in the file\n")

for p in problems:
    print("FAIL", p)
print(f"gallery_tools_test: {'FAILED' if problems else 'PASS'}")
sys.exit(1 if problems else 0)
