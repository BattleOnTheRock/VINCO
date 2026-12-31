#!/usr/bin/env python3
"""The pages of the menu in English, German and Spanish, measured without eyes (tests/pagerender_check.inc).

Every tab, the garage, the hangar, the mod library, Home with many switches on, the Arrange screen, and where the lists of the game stand:
the uniforms, the clothing library, the wardrobe, the weapon workshop and the vehicle workshop, each also with the longest name of its list.
No text may stick out of its box, lie on another one, leave the screen or show an internal note. Each of those lists has to be in the
pictures: otherwise nothing of it was measured. It also walks out of the hangar with NUM 7 and NUM 9, and takes what was tried on in the
wardrobe off again, in the character editor and on the wardrobe's own screen. At last tools/render_gallery.py renders every page.

Needs a build (target pagerender and VINCO) and the pictures beside it; without them it is skipped.
  python -X utf8 tests/page_fit_test.py [--build build] [--keep folder] [--game-lists game-lists.tsv]
"""
import argparse
import concurrent.futures
import pathlib
import re
import subprocess
import sys
import tempfile
import types

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests")]
import picture_walk_test  # noqa: E402
# Which list of the game a walk has to show: at least `some` of its names in the pictures (all of a shorter list), and one about as long as the longest, except
# of the uniforms: for those you would have to walk through every look. "pieces" are those of the look the walk goes to.
UNIFORMS = [("uniforms", 3, False), ("pieces", 3, False)]
LISTS = {"uniforms": UNIFORMS, "short": UNIFORMS, "clothes": [("clothes", 8, True)], "wardrobe": [("clothes", 8, True)], "weapon": [("weapon", 8, True)], "vehicle": [("vehicle", 12, True)]}
# The studio button and where the title of a page stands, by look: at the same place in every language
STUDIO, TITLE = {1: ("at", 1212, 38), 2: ("at", 110, 812)}, {1: (270, 80, 800, 130), 2: (20, 112, 900, 172)}


def jobs(g, words, short):
    """short: a file with many uniforms and the pieces of one look, as the release test writes it."""
    out = {}
    lab, car = {"labs": 1}, {"VH_RENDER_VEHICLE": g.CAR}
    for lang in ("en", "de", "es"):
        steps = list(g.WORLD)
        for group, tab in [(a, "Mod tests" if b == "Release test" else b) for a, b in g.TABS]:  # the last tab of the settings: its name in the version for players
            steps += g.go(words, lang, group, tab) + [("shot", g.name_of(group, tab))]
        # Home, with more switches on than its first line can hold
        for tab, rows in (("Moves", ["Super jump", "Silent footsteps"]), ("Wanted", ["Never wanted"]), ("Vitals", ["Fast health regeneration"])):
            steps += g.go(words, lang, "ME", tab)
            for row in rows:
                steps += [("right", words.text(lang, row), 1), ("key", "NUM5"), ("settle", 5)]
        steps += g.go(words, lang, "HOME") + [("settle", 40), ("shot", "home.png")]
        steps += g.go(words, lang, "MODS") + [("settle", 40), ("shot", "mods.png")]  # last: the mod manager has no way to another group on it
        out[f"tabs_{lang}"] = (lang, lab, {}, steps)
        steps = list(g.WORLD)
        for group, tab in g.CAR_TABS:
            steps += g.go(words, lang, group, tab) + [("shot", g.name_of(group, tab))]
        steps += [("key", "NUM7"), ("settle", 20), ("shot", "hangar_num7.png"), ("clickin", *TITLE[g.LOOK], words.text(lang, "Garage"))]
        steps += g.go(words, lang, "VEHICLE", "Hangar") + [("key", "NUM9"), ("settle", 20), ("shot", "hangar_num9.png"),
                                                           ("clickin", *TITLE[g.LOOK], words.text(lang, "Workshop"))]
        out[f"car_{lang}"] = (lang, lab, car, steps)
        out[f"arrange_{lang}"] = (lang, {}, {"backdrop": 1, "VINCO_STUDIO_START": "status00"},
                                  g.go(words, lang, "VEHICLE", "Workshop") +
                                  [("click", words.text(lang, "Vehicle workshop")), ("key", "NUM5"), ("settle", 25),
                                   ("click", words.text(lang, "Open the workshop studio")), ("key", "NUM5"), ("settle", 60), ("shot", "widgets.png"),
                                   ("at", 1780, 900), ("settle", 20), ("shot", "panel.png")])
        out.update({f"{name}_{lang}": job for name, job in list_jobs(g, words, lang, not short).items()})
        if short:
            _, lab, _, steps = out[f"uniforms_{lang}"]
            out[f"short_{lang}"] = (lang, lab, {"VH_RENDER_GAME_LISTS": short}, steps)
    # The renderer's own walk through the wardrobe: something tried on, off, and everything back. Once on the wardrobe's own screen.
    for lang in ("en", "de", "es"):
        out[f"undo_{lang}"] = (lang, {}, {"VH_RENDER_WARDROBE": 1, "VINCO_WARDROBE_EMBED": 1, "VINCO_WARDROBE_DEMO": "2"}, None)
    out["ownscreen_en"] = ("en", {}, {"VH_RENDER_WARDROBE": 1, "VINCO_STUDIO_START": "wardrobe", "VINCO_WARDROBE_DEMO": "2"}, None)
    return out


def list_jobs(g, words, lang, real=False):
    """The pages with names out of the lists of the game (or of --game-lists)."""
    def say(text):
        return words.upper(lang, text)

    def tabs(name, count, *more):  # every tab of a studio, NUM 9 from one to the next
        return [step for i in range(count) for step in ((("settle", 25), ("shot", f"{name}_{i + 1:02d}.png")) + more + (("key", "NUM9"),))]

    lab, look = {"labs": 1}, g.WORLD + g.go(words, lang, "ME", "Look")
    read = [("settle", 500)] if real else []  # the real list of clothes is long: the menu reads it bit by bit
    out = {}
    row, piece = words.text(lang, "Uniform look"), words.text(lang, "Uniform piece")
    steps = look + [("right", row, 1)]
    for i in range(7):
        steps += [("key", "NUM6"), ("settle", 45), ("shot", f"look_{i + 1}.png")]
    steps += [("uniform", 7), ("shot", "look_with_pieces.png")]
    steps += [("right", piece, 1), ("key", "NUM6"), ("settle", 90), ("key", "NUM4"), ("settle", 20), ("key", "NUM."), ("settle", 5)]  # it reads the pieces of that look; NUM . goes to their control
    steps += [s for i in range(8) for s in (("shot", f"piece_{i + 1}.png"), ("key", "NUM6"), ("settle", 8))]
    out["uniforms"] = (lang, lab, {}, steps)
    steps = look + [("key", "NUM8"), ("settle", 5), ("key", "NUM5"), ("settle", 30), *read, ("shot", "library.png")]
    steps += [s for i in range(6) for s in (("key", "PGDN"), ("settle", 25), ("shot", f"category_{i + 1}.png"))]
    steps += [("key", "PGUP", 6), ("settle", 10), ("key", "NUM/"), ("longest", "clothes"), ("settle", 25), ("shot", "longest.png")]
    out["clothes"] = (lang, lab, {}, steps)
    steps = g.WORLD + [STUDIO[g.LOOK], ("settle", 20), ("click", say("CHARACTER")), ("settle", 20), ("click", words.text(lang, "Wardrobe")), ("settle", 80), *read]
    places = [s for i in range(7) for s in (("settle", 15), ("shot", f"place_{i + 1}.png"), ("key", "PGDN"))]
    searched = [s for i in range(7) for s in (("settle", 15), ("shot", f"longest_{i + 1}.png"), ("key", "PGDN"))]
    out["wardrobe"] = (lang, lab, {}, steps + places + [("key", "NUM/"), ("longest", "clothes"), ("settle", 15), ("key", "ENTER")] + searched)
    steps = [("weapon", 0), ("settle", 60)] + g.go(words, lang, "INVENTORY", "Workshop") + [("click", say("OPEN")), ("settle", 20), ("shot", "empty.png"), ("weapon", g.RIFLE), ("settle", 70)]
    steps += tabs("tab", 14, ("key", "NUM6", 3), ("settle", 5)) + [("click", say("PICTURES")), ("settle", 30), ("shot", "pictures.png")]
    out["weapon"] = (lang, {}, {"VH_RENDER_WEAPON": g.RIFLE}, steps)
    steps = g.WORLD + [STUDIO[g.LOOK], ("settle", 70)] + tabs("group", 7, ("key", "NUM2"), ("settle", 10))
    steps += [("key", "NUM/"), ("longest", "vehicle"), ("settle", 20), ("shot", "longest.png"), ("key", "ENTER"), ("key", "NUM5"), ("settle", 40), ("shot", "fitted.png")]
    out["vehicle"] = (lang, {}, {"VH_RENDER_VEHICLE": g.CAR}, steps)
    return out


def not_shown(name, log):
    """What is missing of the lists this walk is about, by the last lines of render.log."""
    return "; ".join(filter(None, (not_shown_of(*one, log) for one in LISTS[name])))


def not_shown_of(kind, some, search, log):
    m = re.search(rf"^names in the pictures: {kind}: (\d+) of (\d+), the longest with (\d+) of (\d+) letters", log, re.M)
    if not m:
        return "the page renderer did not count the names (build it again)"
    shown, there, longest, letters = map(int, m.groups())
    if shown < min(some, there):
        return f"only {shown} of {there} names of the list '{kind}' are in the pictures: its texts are not measured"
    if search and longest * 10 < letters * 9:  # one that is nearly as long measures the same
        return f"no long name of the list '{kind}' is in the pictures: the longest has {letters} letters, the longest there {longest}"
    return ""


def all_pages(build, out):
    """tools/render_gallery.py on this build: every page, with mods. What went wrong, or nothing."""
    r = subprocess.run([sys.executable, "-P", "-E", str(ROOT / "tools" / "render_gallery.py"), "--build", str(build), "--out", str(out)], capture_output=True, text=True,
                       encoding="utf-8", errors="replace")
    return "" if not r.returncode and any(out.glob("*-mods-library.webp")) else f"render_gallery: exit {r.returncode}: " + " ".join((r.stdout + r.stderr).split())[-300:]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=pathlib.Path, default=ROOT / "build")
    ap.add_argument("--keep", type=pathlib.Path, help="keep the pictures and logs here (a new folder)")
    ap.add_argument("--game-lists", type=pathlib.Path, help="game-lists.tsv of a release test, for the lists of the real game")
    ap.add_argument("--only", help="only the walks whose name matches this regular expression, and no render_gallery.py")
    ap.add_argument("--look", type=int, choices=(1, 2), default=2, help="the look of the menu: 2 Modern, which the menu starts with, 1 Studio")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")  # the texts of three languages, also into a pipe
    if a.game_lists and not a.game_lists.is_file():
        ap.error(f"--game-lists: {a.game_lists} is not there")
    need = [a.build / "pagerender" / "Release" / "pagerender.exe", a.build / "Release" / "VINCO.asi", ROOT / "package" / "bin" / "VINCO" / "thumbs"]
    missing = [p for p in need if not p.exists()]
    try:
        import make_gallery as g
    except (ImportError, SystemExit) as e:  # Pillow
        missing.append(e)
    if sys.platform != "win32" or missing:
        print(f"page_fit_test: SKIPPED (missing: {missing[0] if missing else 'Windows'})")
        return 0
    g.LOOK = a.look
    if a.game_lists:  # the real list holds the parts of every gun: its longest name need not belong to the one of this walk
        LISTS["weapon"] = [("weapon", 8, False)]
    with tempfile.TemporaryDirectory(prefix="vinco_fit_", ignore_cleanup_errors=True) as tmp:
        work = (a.keep or pathlib.Path(tmp) / "work").resolve()
        work.mkdir(parents=True, exist_ok=True)
        m = g.Maker(types.SimpleNamespace(build=a.build.resolve(), renderer=None, library_data=None, game_shots=None, game_lists=a.game_lists), work)
        short = None if a.game_lists else work / "short-lists.tsv"
        if short:
            short.write_text(picture_walk_test.short_lists(), encoding="utf-8", newline="\n")
        m.jobs = {name: job for name, job in jobs(g, m.words, short).items() if re.search(a.only or "", name)}
        m.backdrop()
        with concurrent.futures.ThreadPoolExecutor(10) as pool:
            list(pool.map(m.render, m.jobs))
        bad, pictures, cut = list(m.bad), 0, 0
        for name in m.jobs:
            log = (work / "raw" / name / "render.log").read_text(encoding="utf-8", errors="replace")  # its faults are in m.bad already
            pictures += len(list((work / "raw" / name).glob("*.png")))
            cut += g.text_faults(log)[1]
            if not re.search(r"^check: \d+ faults, \d+ texts cut$", log, re.M):
                bad.append(f"{name}: the page renderer did not measure (build it again)")
            if name.startswith("arrange") and "widgets on each other: none" not in log:
                bad.append(f"{name}: widgets lie on each other at their default places")
            of = name.rpartition("_")[0]
            if of in LISTS and (why := not_shown(of, log)):
                bad.append(f"{name}: {why}")
        if not m.jobs:
            bad.append(f"no walk is called {a.only}")
        if not a.only and (why := all_pages(a.build.resolve(), work / "pages")):
            bad.append(why)
        for run in (work / "run").glob("*"):
            g.unlink_pages(run)
    for b in bad:
        print("FAIL", b)
    print(f"page_fit_test: {'FAILED' if bad else 'PASS'} ({len(m.jobs)} walks, {pictures} pictures, {len(bad)} faults, {cut} texts shortened)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
