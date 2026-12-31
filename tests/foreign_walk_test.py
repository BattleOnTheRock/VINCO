#!/usr/bin/env python3
"""MODS > Library > Made for other loaders, in the real menu without the game: small plugins of ours lie in the mods folder as foreign ones would
(tests/foreignplugin.cpp), the page renderer walks to the page, reads why each does not run, says no and yes to the warning, uses a row of a plugin
and starts the menu again after a "crash" and after a file has changed.

Needs a build (targets VINCO, VINCOForeign, pagerender, foreignplugin_*) and Windows; without them it is skipped.
  python -X utf8 tests/foreign_walk_test.py [--build build] [--keep folder]
"""
# old names on purpose, whole file: it names the loaders those mods were made for
import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
WORLD = ["native 0x6471F11FF69D8A77 2", "native 0xD1F0E9882BD42914 1", "native 0x158C3F087DC97878 186", "native 0x92E8F3C3EA28A89F 200"]  # a player
OPEN = ["click\tMODS", "settle\t60", "click\tOther loaders", "settle\t40"]


class Player:
    def __init__(self, build, base):
        self.build, self.base, self.faults, self.starts = build, base, [], 0
        self.mods = base / "game" / "mods"
        self.data = self.mods / "VINCO"
        (self.data / "foreign").mkdir(parents=True)
        (self.mods / "plugins").mkdir()
        (self.mods / "scripts" / "hello").mkdir(parents=True)
        (self.mods / "scripts" / "hello" / "main.lua").write_text('vh.log("hello")\n')
        shutil.copy2(build / "Release" / "VINCO.asi", self.data)
        shutil.copy2(build / "foreign" / "Release" / "ViceHook.dll", self.data / "foreign")
        (self.data / "VINCO_Launch.ini").write_text("lang=en\nshow=0\nsetup=1\n")

    def plugin(self, role, name):
        shutil.copy2(self.build / "Release" / f"foreignplugin_{role}.dll", self.mods / name)

    def check(self, what, ok, more=""):
        print(f"{'pass' if ok else 'FAIL'}: {what}{'' if ok else '  ' + str(more)}")
        if not ok:
            self.faults.append(what)

    def start(self, *steps):  # {picture: its texts}, the log
        self.starts += 1
        out = self.base / f"out{self.starts}"
        out.mkdir()
        walk = self.base / "steps.txt"
        walk.write_text("\n".join([w.replace(" ", "\t") for w in WORLD] + ["settle\t200", *steps]) + "\n", encoding="utf-8")
        got = subprocess.run([str(self.build / "pagerender" / "Release" / "pagerender.exe"), str(self.data), str(out)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300,
                             env={**os.environ, "VH_RENDER_GAME": "1", "VH_RENDER_SCRIPT": str(walk)})
        log = (out / "render.log").read_text(encoding="utf-8", errors="replace")
        self.check(f"start {self.starts} went through", got.returncode == 0, [got.returncode, log[-1500:]])
        pages = {}
        for line in (out / "pages.tsv").read_text(encoding="utf-8-sig", errors="replace").splitlines():
            cells = line.split("\t")
            pages[cells[0]] = cells[1:]
        return pages, log

    def book(self):
        path = self.data / "VINCO_Foreign.txt"
        return path.read_text(encoding="utf-8") if path.exists() else ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=pathlib.Path, default=ROOT / "build")
    ap.add_argument("--keep", type=pathlib.Path)
    args = ap.parse_args()
    build = args.build.resolve()
    if os.name != "nt" or not all((build / p).exists() for p in ("Release/VINCO.asi", "foreign/Release/ViceHook.dll", "pagerender/Release/pagerender.exe", "Release/foreignplugin_GOOD.dll")):
        print("foreign_walk_test: skipped, there is no build")
        return 0
    base = args.keep.resolve() if args.keep else pathlib.Path(tempfile.mkdtemp(prefix="vinco-foreign-"))
    if args.keep and base.exists():
        shutil.rmtree(base)
    base.mkdir(parents=True, exist_ok=True)
    p = Player(build, base)
    p.plugin("GOOD", "good.asi"), p.plugin("THREAD", "plugins/thread.asi")
    (p.mods / "Trainer.asi").write_bytes(b"MZ" + bytes(300))
    (p.mods / "cars.rpf").write_bytes(b"RPF8" + bytes(300))
    good = [*OPEN, "click\tgood", "settle\t10"]

    pages, log = p.start(*good, "shot\tpage.png", "click\tSWITCH ON", "settle\t10", "shot\tasks.png", "click\tCANCEL", "settle\t30", "shot\tno.png",
                         "click\tcars.rpf", "settle\t10", "shot\tfiles.png")
    page = pages["page.png"]
    p.check("the page is there, with what each file is", "Made for other loaders" in page and "Plugin for ViceHook" in page and "Game files" in page and "Damaged file" in page, page)
    p.check("they are off", page.count("OFF") >= 3 and "ON" not in page, page)
    p.check("the warning says it plainly", any("made by someone else" in t for t in pages["asks.png"]), pages["asks.png"])
    p.check("no means no", "on\t" not in p.book() and "good.asi" in p.book() and "SWITCH ON" in pages["no.png"], p.book())
    p.check("a file that cannot run says why and what to do", "WHAT TO DO" in pages["files.png"] and any("replace parts of the game" in t for t in pages["files.png"]), pages["files.png"])
    p.check("nothing of it was loaded", "good.asi: begins" not in log and "foreign plugin" not in log, log[-800:])

    pages, log = p.start(*good, "click\tSWITCH ON", "settle\t10", "click\tCONFIRM", "slow\t40\t50", "shot\ton.png", "click\tLamp", "slow\t10\t50", "shot\tlamp.png")
    p.check("yes: it runs", "on\t" in p.book() and "good.asi: begins" in log and "ON" in pages["on.png"], [pages["on.png"], log[-1500:]])
    p.check("its rows are on the page, and one can be used", "Lamp" in pages["on.png"] and "row 0 is" in log, [pages["on.png"], log[-1500:]])

    pages, log = p.start(*good, "slow\t40\t50", "shot\tagain.png")
    p.check("it is on at the next start by itself", "good.asi: begins" in log and "SWITCH OFF" in pages["again.png"], [pages["again.png"], log[-1500:]])

    p.plugin("REFUSES", "good.asi")
    pages, log = p.start(*good, "slow\t20\t50", "shot\tchanged.png")
    p.check("another file under the same name asks again and is not started", "ASKS AGAIN" in pages["changed.png"] and "good.asi: starts" not in log, [pages["changed.png"], log[-1500:]])

    p.plugin("GOOD", "good.asi")
    (p.data / "VINCO_ForeignMark.txt").write_text("loading good.asi\n")
    pages, log = p.start(*good, "slow\t20\t50", "shot\tcrash.png")
    p.check("after a game that ended with it, it is off and says why", "STOPPED" in pages["crash.png"] and any("game ended shortly" in t for t in pages["crash.png"]) and "on\t" not in p.book(),
            [pages["crash.png"], p.book()])
    if not args.keep:
        shutil.rmtree(base, ignore_errors=True)
    print("foreign_walk_test:", "PASS" if not p.faults else f"FAIL, {len(p.faults)}")
    return 1 if p.faults else 0


if __name__ == "__main__":
    sys.exit(main())
