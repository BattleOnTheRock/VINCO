#!/usr/bin/env python3
"""The setup assistant's two pages about the interface and what the menu makes of them, without the game: somebody walks over the pages
(tests/setupwalk.cpp, the pages themselves), then the real menu starts on the files that were saved (the page renderer). Each display has to
stand where its copy stood, at the first start and after the next one, and whoever changed nothing finds everything as it was.

Needs a build (targets setupwalk, pagerender and VINCO) and Windows; without them it is skipped.
  python -X utf8 tests/interface_walk_test.py [--build build] [--keep folder] [--only words]
"""
import argparse
import concurrent.futures
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
WORLD = ["native 0x6471F11FF69D8A77 2", "native 0xD1F0E9882BD42914 1", "native 0x158C3F087DC97878 186", "native 0x92E8F3C3EA28A89F 200"]  # a player
SCREENS = {"16:9": 16 / 9, "21:9": 21 / 9, "4:3": 4 / 3}
KEYS = ["weather", "speedometer", "navigation", "meters", "modmeters", "status", "wanted", "weapon", "money", "compass", "mirror",
        "flight", "action", "cabin", "carried", "clock", "finds", "minimap", "radio", "trip"]

# A player of 0.11, before there were pages about the interface: VINCO_Widgets.ini as that menu wrote it, and the rows about the displays.
OLD_PLACES = {"weather": "0.0000,0.0000", "speedometer": "0.8764,0.7786", "navigation": "0.3878,0.9234", "meters": "0.0000,0.7416", "modmeters": "0.2774,0.2510",
              "status": "0.0000,0.8205", "wanted": "0.4186,0.0375", "weapon": "0.8944,0.0509", "money": "0.8920,0.0000", "compass": "0.3254,0.0000", "mirror": "0.4041,0.8811"}
OLD_SIZES = {"meters": 80, "weapon": 80}
OLD_LOOKS = {"money": 0, "compass": 0, "mirror": 0}
OLD_WIDGETS = "\n".join(
    ["; VINCO widget places (screen fractions, top left; -1 = the default place). Keep it when you update.", "[places]"] + [f"{k}={v}" for k, v in OLD_PLACES.items()] +
    ["[sizes]"] + [f"{k}_size={OLD_SIZES.get(k, 100)}" for k in OLD_PLACES] +
    ["[looks]"] + [f"{k}_design={OLD_LOOKS.get(k, 3)}\n{k}_opacity={95 if k == 'status' else 100}" for k in OLD_PLACES] + ["[story meters]", "jason_criminal=-9", "lucia_criminal=5", ""])
OLD_ROWS = [("choice", "Weather", "Weather widget", 1), ("choice", "Weather", "Widget position", 0), ("toggle", "Display", "Speedometer", 1), ("choice", "Display", "Speedometer look", 0),
            ("choice", "Display", "Speedometer position", 0), ("choice", "Display", "Navigation widget", 1), ("choice", "Display", "Story meters widget", 2),
            ("toggle", "Display", "Mod meters widget", 1), ("toggle", "Display", "Status widget", 1), ("choice", "Display", "Wanted widget", 1), ("choice", "Display", "Weapon widget", 1),
            ("choice", "Display", "Money widget", 2), ("choice", "Display", "Compass widget", 1), ("choice", "Display", "Rear-view widget", 1), ("choice", "Display", "Status widget layout", 0),
            ("toggle", "Display", "Hide all widgets", 0)]
# old names on purpose: the first line as an older version wrote it
OLD_SETTINGS = "# ViceMenu saved settings: kind<TAB>page<TAB>row<TAB>value (toggle 0/1, choice index). Put back at start.\n" + "".join("\t".join(map(str, r)) + "\n" for r in OLD_ROWS)
OLD = {"VINCO_Widgets.ini": OLD_WIDGETS, "VINCO_Settings.ini": OLD_SETTINGS, "VINCO_Launch.ini": "lang=en\nshow=1\nsetup=1\nprofile=2\nseen=0.11.0\napply=0\n"}


class Run:
    """One player: a data folder, the mods beside it, and what was said."""

    def __init__(self, build, base, name, files, life):
        self.build, self.name, self.faults = build, name, []
        self.work = base / re.sub(r"\W+", "-", name)
        self.data, self.scripts = self.work / "mods" / "VINCO", self.work / "mods" / "scripts"
        self.data.mkdir(parents=True)
        self.scripts.mkdir()
        shutil.copy2(build / "Release" / "VINCO.asi", self.data / "VINCO.asi")
        for f in ("VINCO_BaseCatalog.tsv", "VINCO_ModelNames.tsv", "VINCO_Workshop.tsv"):
            shutil.copy2(ROOT / f, self.data)
        shutil.copytree(ROOT / "mods-builtin" / "scripts" / "better-life", self.scripts / "better-life")
        for f, text in {"VINCO_LuaMods.ini": f"better-life={'on' if life else 'off'}\n", "VINCO_Launch.ini": "lang=en\nshow=0\n", **files}.items():
            (self.data / f).write_bytes(text.encode())
        self.starts = 0
        # A new player starts in the made-up game, where no mission runs: a menu that cannot tell brings the game's own displays back after
        # five seconds. An old one starts without it: the made-up game knows no story values, and those of the file have to stay.
        self.world = {} if "VINCO_Widgets.ini" in files else {"VH_RENDER_GAME": "1"}

    def say(self, ok, what):
        if not ok:
            self.faults.append(what)
        return ok

    def text(self, name):
        path = self.data / name
        return path.read_bytes().decode("utf-8", "replace") if path.exists() else ""

    def pages(self, *steps, wide=16 / 9):  # over the pages; what they show at the end: {display: (x, y, w, h, how)}
        out = subprocess.run([str(self.build / "Release" / "setupwalk.exe"), str(self.data), str(self.scripts), f"wide={wide:.4f}", *steps],
                             capture_output=True, text=True, encoding="utf-8", timeout=60)
        self.say(out.returncode == 0, f"the walk ended with {out.returncode}: {out.stdout.strip().splitlines()[-1:]} {out.stderr[-200:]}")
        lines = [line.split() for line in out.stdout.splitlines()]
        self.begins = next((w[1:] for w in lines if w[0] == "begins"), [])
        self.wrote = [w[1] for w in lines if w[0] == "wrote"]
        return {w[1]: (*map(float, w[2:6]), w[6]) for w in lines if w[0] == "copy"}

    def start(self, seconds=17):  # the menu, as long as it takes to put the rows back, to take over and to look again ten seconds later
        self.starts += 1
        out = self.work / f"out{self.starts}"
        out.mkdir()
        steps = [w.replace(" ", "\t") for w in WORLD] + [f"slow\t{seconds * 10}\t100", "shot\tend.png"]
        (self.work / "steps.txt").write_text("\n".join(steps) + "\n", encoding="utf-8")
        got = subprocess.run([str(self.build / "pagerender" / "Release" / "pagerender.exe"), str(self.data), str(out)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300,
                             env={**os.environ, "VH_RENDER_HIDES": "1", **self.world, "VH_RENDER_SCRIPT": str(self.work / "steps.txt")})
        log = (out / "render.log").read_text(encoding="utf-8", errors="replace") if (out / "render.log").exists() else ""
        self.say(got.returncode == 0 and log, f"start {self.starts}: the renderer ended with {got.returncode}")
        self.log = [line for line in log.splitlines() if "interface:" in line or "widgets:" in line]
        return log

    def said(self, words):
        return [line.split(words, 1)[1].strip() for line in self.log if words in line]


def boxes(line):  # {display: (x, y, w, h, mid/own/self, it has nothing to show just now)}
    out = {}
    for word in line.split():
        key, _, rest = word.partition("=")
        v = rest.split(",")
        out[key] = (*map(float, v[:4]), next((h for h in v[4:] if h != "waits"), "self"), "waits" in v)
    return out


def differs(copy, real):
    """What is not where its copy stood. The page has the largest each display can be; the real one may be smaller, and then what stands
    beyond it at the same edge of the screen has closed up by as much."""
    out = []
    if set(copy) != set(real):
        out.append(f"on the page {sorted(set(copy) - set(real))} more, in the menu {sorted(set(real) - set(copy))} more")
    by_hand = any(c[4] != "self" and real.get(k, c)[4] == "own" for k, c in copy.items())
    for key in sorted(set(copy) & set(real)):
        (x, y, w, h, how), (rx, ry, rw, rh, rhow, waits) = copy[key], real[key]
        if waits and by_hand:
            continue  # it goes out of the others' way as soon as it has something to show
        if how == "mid" and abs(rx + rw / 2 - 0.5) > 0.001:
            out.append(f"{key} is not in the middle: {rx + rw / 2:.4f}")
        if how == "own":  # at the right or the lower edge of the screen it is that edge it keeps
            near = lambda a, wide, b, now: abs(a - b) < 0.0006 or (a + wide > 0.9995 and abs(a + wide - b - now) < 0.0006)
            if rhow != "own" or not near(x, w, rx, rw) or not near(y, h, ry, rh):
                out.append(f"{key} was put at {x:.4f},{y:.4f} and stands at {rx:.4f},{ry:.4f} ({rhow})")
        if how != "own" and rhow == "own":
            out.append(f"{key} has a place nobody gave it")
        up = down = 0.004
        for other in set(copy) & set(real) - {key}:
            (ox, oy, ow, oh, _), less = copy[other], copy[other][3] - real[other][3]
            if less > 0 and (other == "minimap" or (ox < x + w and x < ox + ow)):  # with the game's map beside ours the status stands above both
                up, down = up + (less if oy < y < 0.5 else 0), down + (less if oy > y > 0.4 else 0)
        if rx < x - 0.004 or ry < y - up or rx + rw > x + w + 0.004 or ry + rh > y + h + down:
            out.append(f"{key} leaves its copy: {rx:.4f},{ry:.4f} {rw:.4f}x{rh:.4f}, the copy {x:.4f},{y:.4f} {w:.4f}x{h:.4f}")
    return out


def displays(run):  # the rows about the displays as the menu has written them
    return {tuple(line.split("\t")[1:3]): line.split("\t")[3] for line in run.text("VINCO_Settings.ini").splitlines() if line.count("\t") == 3 and line.split("\t")[1] in ("Display", "Weather")}


def sits(run, copy):
    """The menu has taken over what the pages showed: at once, and ten seconds later, with the mods running."""
    run.say(len(run.said("taken over:")) == 1, f"taken over {len(run.said('taken over:'))} times")
    first = run.said("stands:")
    if not run.say(len(first) == 1, "no word on where the displays stand"):
        return
    later = (run.said("10 s later:") or ["nothing"])[0]
    run.say(later != "nothing", "no word on where they stand ten seconds later")
    for when, line in (("at once", first[0]), ("ten seconds later", first[0] if later == "the same" else later)):
        real = boxes(line)
        if "cabin" in real and "radio" in real:  # no music here: the cabin stands where the radio would
            x, y, w, h, how = copy["cabin"]
            if how == "self" and copy["radio"][4] == "self":
                copy = {**copy, "cabin": (x, y, w, h + 0.0107 + copy["radio"][3], how)}
        for fault in differs(copy, real):
            run.say(False, f"{when}: {fault}")


def again(run, copy, begins):
    """The next start: nothing is taken over a second time, and the pages begin with what is there, every display where it was."""
    run.start(8)
    run.say(not run.said("taken over:"), "taken over again at the next start")
    now = run.pages()
    run.say(run.begins == begins, f"the pages begin with {run.begins}, not with {begins}")
    run.say(set(now) == set(copy), f"after the next start: {sorted(set(now) ^ set(copy))} on or off")
    for key in set(now) & set(copy):
        run.say(max(abs(a - b) for a, b in zip(now[key][:2], copy[key][:2])) < 0.0006, f"after the next start {key} is at {now[key][:2]}, it was at {copy[key][:2]}")


def new_player(run, screen, begins, *steps):
    copy = run.pages(*steps, "save", wide=SCREENS[screen])
    run.say(run.wrote == ["1"], f"wrote {run.wrote}")
    run.start(20)
    sits(run, copy)
    again(run, copy, begins)


def untouched(run, moved=()):
    """Every line of the player's own file is still there. MOVED: what the menu puts into the middle, once."""
    now, lost = run.text("VINCO_Widgets.ini").splitlines(), []
    for line in OLD_WIDGETS.splitlines():
        key = line.split("=")[0]
        want = f"{key}=mid,{line.split(',')[1]}" if key in moved and "," in line else line
        if want not in now:
            lost.append(f"{line} (now {[n for n in now if n.startswith(key + '=')]})")
    run.say(not lost, "changed in VINCO_Widgets.ini: " + "; ".join(lost))
    rows = displays(run)
    for _, page, row, value in OLD_ROWS:
        run.say(rows.get((page, row)) == str(value), f"{row} was {value} and is {rows.get((page, row))}")
    run.say(not run.said("taken over:"), "an interface was taken over")


# What stands almost in the middle goes into it once; the user asked for that. Everything else stays.
MIDDLE = ("navigation", "wanted", "compass", "mirror")


def old_player(run, *steps):
    if steps:
        run.pages(*steps, "save")
        run.say(run.begins[:1] == ["1"], f"the pages do not begin with the interface there is: {run.begins}")
        run.say(run.wrote == ["0"], "something about the interface was written though it is as it was")
        run.say("hud_" not in run.text("VINCO_Launch.ini"), "VINCO_Launch.ini has got hud_ keys")
    run.start(20)
    untouched(run, MIDDLE)


def old_player_changes(run):
    """He switches one off, one on, and moves one. Everybody else stays where he had put them, the one that is off keeps its place."""
    copy = run.pages("flip=mirror", "flip=minimap", "ground", "drag=money:0.75,0.40", "save")
    run.say(run.wrote == ["1"], f"wrote {run.wrote}")
    run.start(20)
    sits(run, copy)
    now = {line.split("=")[0]: line.split("=")[1] for line in run.text("VINCO_Widgets.ini").splitlines() if "=" in line}
    for key, place in OLD_PLACES.items():
        if key == "money":
            run.say(abs(float(now[key].split(",")[0]) - copy[key][0]) < 0.0006, f"money is at {now[key]}, its copy at {copy[key][:2]}")
        else:
            run.say(now[key] in (place, "mid," + place.split(",")[1]) and (now[key] == place or key in MIDDLE), f"{key} was at {place} and is at {now[key]}")
    rows = displays(run)
    for (page, row), want in {("Display", "Rear-view widget"): "0", ("Display", "Minimap"): "1", ("Display", "Money widget"): "2", ("Display", "Navigation widget"): "1",
                              ("Display", "Status widget"): "1", ("Weather", "Weather widget"): "1", ("Display", "Compass widget"): "1"}.items():
        run.say(rows.get((page, row)) == want, f"{row} is {rows.get((page, row))}, not {want}")
    run.pages()
    run.say(run.begins[:1] == ["1"], "the pages do not begin with it the next time")


def low_mirror(run):
    """A real mirror put into the lower half: there your own car hides it or does not, by the car. It hangs at the top, its place stays in the file."""
    copy = run.pages("flip=mirror", "ground", "drag=mirror:0.52,0.60", "save")
    run.start(20)
    first = run.said("stands:")
    if run.say(len(first) == 1, "no word on where the displays stand"):
        x, y, w, h = boxes(first[0])["mirror"][:4]
        run.say(copy["mirror"][1] > 0.5, f"the copy was not put low: {copy['mirror'][:2]}")
        run.say(y + h / 2 < 0.5 and abs(x + w / 2 - 0.5) < 0.001, f"the mirror hangs at {x:.4f},{y:.4f}")
    run.say(f"mirror=mid,{copy['mirror'][1]:.4f}" in run.text("VINCO_Widgets.ini"), "its place in the file is another one")


OWN = ("flip=mirror", "flip=clock", "flip=radio", "flip=arrows", "ground", "drag=money:0.30,0.45", "drag=mirror:0.52,0.40", "keys=status:up,6", "keys=clock:right,9")
CASES = {
    "Standard as it is proposed": lambda r: new_player(r, "16:9", ["1", "standard", "12", "0"], "ground"),
    "Standard with help": lambda r: new_player(r, "16:9", ["1", "help", "18", "0"], "set=help", "ground"),
    "Only the game's own": lambda r: new_player(r, "16:9", ["1", "game", "0", "0"], "set=game", "ground"),
    "Everything": lambda r: new_player(r, "16:9", ["1", "all", "21", "0"], "set=all", "ground"),
    "an own choice, some by hand": lambda r: new_player(r, "16:9", ["1", "own", "14", "4"], *OWN),
    "the same on 21:9": lambda r: new_player(r, "21:9", ["1", "own", "14", "4"], *OWN),
    "the same on 4:3": lambda r: new_player(r, "4:3", ["1", "own", "14", "4"], *OWN),
    "a real mirror put low hangs at the top": low_mirror,
    "the game's own displays stay": lambda r: new_player(r, "16:9", ["1", "own", "12", "0"], "flip=gamehud", "flip=minimap", "ground"),
    "an old player, no setup": lambda r: old_player(r),
    "an old player, setup without a change": lambda r: old_player(r, "ground", "choice"),
    "an old player, there and back": lambda r: old_player(r, "set=help", "ground", "choice", "back"),
    "an old player, one that was taken over before": lambda r: old_player(r),
    "an old player who changes three": old_player_changes,
}


def pages_alike(build, base):  # without the menu: a set has the same places on every screen, in shares of it
    faults = []
    for name in ("standard", "help", "all"):
        got = {}
        for screen, wide in SCREENS.items():
            run = Run(build, base, f"alike {name} {screen}", {}, False)
            got[screen] = run.pages(*(() if name == "standard" else (f"set={name}",)), "ground", wide=wide)
            faults += run.faults
        if not got["16:9"] or any(g != got["16:9"] for g in got.values()):
            faults.append(f"{name} does not stand the same on every screen")
    return faults


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", default=str(ROOT / "build"))
    parser.add_argument("--keep", help="a folder that keeps every player's files, pictures and logs")
    parser.add_argument("--only", default="", help="only the cases with these words")
    args = parser.parse_args()
    build = pathlib.Path(args.build).resolve()
    needs = [build / "Release" / "VINCO.asi", build / "Release" / "setupwalk.exe", build / "pagerender" / "Release" / "pagerender.exe"]
    if os.name != "nt" or not all(p.exists() for p in needs):
        print("SKIP: no build with setupwalk, pagerender and VINCO.asi")
        return 0
    base = pathlib.Path(args.keep).resolve() if args.keep else pathlib.Path(tempfile.mkdtemp(prefix="vinco-interface-"))
    base.mkdir(parents=True, exist_ok=True)

    def play(name):
        files = {}
        if name.startswith("an old player"):
            files = dict(OLD)
            if "taken over before" in name:
                files["VINCO_Launch.ini"] += "hud_set=help\nhud_parts=status compass minimap gamehud\nhud_places=money:0.3000,0.3000\nhud_apply=3\nhud_applied=3\n"
        run = Run(build, base, name, files, False)
        try:
            CASES[name](run)
        except (KeyError, ValueError, subprocess.SubprocessError) as e:
            run.faults.append(f"{type(e).__name__}: {e}")
        return run

    failed = 0
    names = [n for n in CASES if args.only in n]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:  # they mostly wait
        for name, run in zip(names, pool.map(play, names)):
            print(f"{'FAIL' if run.faults else 'PASS'}: {name}")
            for fault in run.faults:
                print("   " + fault)
            failed += bool(run.faults)
    if not args.only:
        faults = pages_alike(build, base)
        print(f"{'FAIL' if faults else 'PASS'}: every set stands the same on 16:9, 21:9 and 4:3")
        for fault in faults:
            print("   " + fault)
        failed += bool(faults)
    if not args.keep:
        shutil.rmtree(base, ignore_errors=True)
    print(f"{len(names) + (not args.only) - failed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
