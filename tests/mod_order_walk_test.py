#!/usr/bin/env python3
"""MODS > Library > Order of loading, played with the real menu: the page renderer (tests/pagerender_script.inc) clicks, drags and types, this
file reads the names in the order they are drawn, the file VINCO_ModOrder.txt and in which order the mods were really loaded. The rules
alone: tests/modloadertest.cpp.

Needs a build (target pagerender and VINCO) and Windows; without them it is skipped.
  python -X utf8 tests/mod_order_walk_test.py [--build build] [--keep folder] [--lang de] [--lang-folder lang] [--real]
--real: the mods that come with VINCO instead of the made-up ones, only for pictures.
"""
import argparse
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
WORLD = ["native 0x6471F11FF69D8A77 2", "native 0xD1F0E9882BD42914 1", "native 0x158C3F087DC97878 186", "native 0x92E8F3C3EA28A89F 200"]  # a player
MODS = {  # folder: more lines of its manifest
    "alpha": "", "bravo": "requires = delta", "charlie": "", "delta": "", "echo": "load_after = alpha", "foxtrot": "default = off"}
FOREIGN = "old.asi|Oldplugin|asi|on"
ORDER, PROFILES = "clickin 276 640 512 1000 Order of loading", "clickin 276 640 512 1000 Profiles"  # in the list on the left
NORMAL = "Alpha Charlie Delta Bravo Echo Oldplugin"
X, TOP, PITCH = 528, 280, 78  # the page: kMidX, kOrderTop, kRowPitch in menu/mod_library.inc


def row(number):
    return TOP + (number - 1) * PITCH + 35


# what is done, then the names on the page from 1 on, then texts that have to be there
WALK = [
    (["clickin 0 0 240 900 MODS"], None, ["ORDER"]),
    (["click ORDER"], "Alpha Charlie Delta Bravo Echo Oldplugin", ["Order of loading", "It needs Delta, so it comes after it.", "It asks to come after Alpha.", "GAME START"]),
    ([f"at {X + 400} {row(2)}", "key NUM4"], "Charlie Alpha Delta Bravo Echo Oldplugin", ["Number 1 of 6"]),
    ([f"at {X + 400} {row(5)}", "key NUM6"], "Charlie Alpha Delta Bravo Echo Oldplugin", ["Echo: number 5. The mods below it are no Lua mods and start after them."]),
    ([f"drag {X + 300} {row(5)} {X + 300} {row(1)} drag.png"], "Charlie Alpha Echo Delta Bravo Oldplugin", ["HELD BACK", "You put it at 1. It asks to come after Alpha."]),
    ([f"at {X + 55} {row(5)}", "key 1", "shot typing.png", "key ENTER"], "Charlie Alpha Echo Delta Bravo Oldplugin", ["You put it at 1. It needs Delta, so it comes after it."]),
    (["key NUM5", "key NUM4", "key ESC"], "Charlie Alpha Echo Delta Bravo Oldplugin", []),
    ([f"at {X + 673} {row(3)}"], "Charlie Alpha Delta Echo Bravo Oldplugin", ["Number 4 of 6", "Changed: it counts from the next loading, or now with the button below."]),
    (["key NUM+", "settle 40"], "Charlie Alpha Delta Echo Bravo Oldplugin", ["Your mods run in this order."]),
    ([f"at {X + 200} {row(3)}", "key NUM5", "key NUM1", "key ENTER"], "Delta Charlie Alpha Echo Bravo Oldplugin", ["Number 1 of 6"]),
    ([PROFILES, "click Save what is on now as a profile"], None, ["Keeps the order of loading", "SAVE AS A PROFILE"]),
    (["click SAVE AS A PROFILE"], None, ["My profile 1", "Keeps the order of loading", "Nothing: your mods are already like this."]),
    ([ORDER, "key NUM-", "settle 20"], None, ["Back to the normal order? The numbers you gave your mods are gone then."]),
    (["key NUM6", "key NUM5", "settle 40"], NORMAL, []),
    ([PROFILES], None, ["My profile 1", "CHANGED"]),
    (["click USE THIS PROFILE", "settle 20"], None, ["The order of loading changes: the mods are loaded again."]),
    (["key NUM6", "key NUM5", "settle 60", ORDER], "Delta Charlie Alpha Echo Bravo Oldplugin", ["Your mods run in this order."]),
    ([PROFILES, "click UNDO THE LAST ONE", "settle 60", ORDER], NORMAL, ["Your mods run in the normal order, by the names of their folders."]),
    (["key NUM0"], None, ["ORDER", "All mods"]),
]


def install(work, args):
    menu, scripts = work / "game" / "mods" / "VINCO", work / "game" / "mods" / "scripts"
    menu.mkdir(parents=True)
    shutil.copy2(args.build / "Release" / "VINCO.asi", menu)
    for f in ("VINCO_BaseCatalog.tsv", "VINCO_ModelNames.tsv", "VINCO_Workshop.tsv"):
        shutil.copy2(ROOT / f, menu)
    shutil.copytree(args.lang_folder, menu / "lang")
    (menu / "VINCO_Theme.ini").write_text("theme=0\nstyle=0\nbarplay=0\nlook=1\nskin=0\nmodlib=0\n")
    (menu / "VINCO_ModLibrary.ini").write_text("classic=1\n")  # the page beside the menu's own column: its places are the ones below
    (menu / "VINCO_Launch.ini").write_text(f"lang={args.lang}\nshow=0\nsetup=1\n")
    if args.real:
        shutil.copytree(ROOT / "mods-builtin" / "scripts", scripts)
        (menu / "VINCO_LuaMods.ini").write_text("".join(f"{m.name}=on\n" for m in scripts.iterdir() if m.is_dir()))
        return menu
    for folder, more in MODS.items():
        (scripts / folder).mkdir(parents=True)
        (scripts / folder / "manifest.ini").write_text(f"name = {folder.capitalize()}\nauthor = Tests\npermissions =\n{more}\n")
        (scripts / folder / "main.lua").write_text(f"vh.log('loaded {folder}')\n")
    return menu


def in_language(args, text):
    file = args.lang_folder / f"{args.lang}.txt"
    lines = file.read_text(encoding="utf-8").splitlines() if file.is_file() else []
    return dict(x.split(" => ", 1) for x in lines if " => " in x).get(text, text)


def play(args, renderer, work):
    menu, out = install(work, args), work / "out"
    out.mkdir()
    lines = [w.replace(" ", "\t") for w in WORLD] + ["settle\t90"]
    for i, (steps, _, _) in enumerate(WALK):
        for s in steps:
            what, _, rest = s.partition(" ")
            if what == "clickin":
                *four, text = rest.split(" ", 4)
                lines.append("\t".join([what, *four, in_language(args, text)]))
            else:
                lines.append("\t".join([what, in_language(args, rest)] if what == "click" else [what, *rest.split(" ")]))
            lines.append("settle\t10")
        lines.append(f"shot\t{i:02d}.png")
    steps = work / "steps.txt"
    steps.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    env = {**os.environ, "VH_RENDER_SCRIPT": str(steps), "VH_RENDER_GAME": "1", "VINCO_TEST_FOREIGN": FOREIGN}
    code = subprocess.run([str(renderer), str(menu), str(out)], env=env, timeout=300, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode
    log = (out / "render.log").read_text(encoding="utf-8", errors="replace") if (out / "render.log").is_file() else ""
    return menu, out, code, log


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=pathlib.Path, default=ROOT / "build")
    ap.add_argument("--keep", type=pathlib.Path, help="keep the pictures and logs here (a new folder)")
    ap.add_argument("--lang", default="en")
    ap.add_argument("--lang-folder", type=pathlib.Path, default=ROOT / "lang")
    ap.add_argument("--real", action="store_true")
    args = ap.parse_args()
    renderer = args.build / "pagerender" / "Release" / "pagerender.exe"
    missing = [p for p in (renderer, args.build / "Release" / "VINCO.asi") if not p.exists()]
    if sys.platform != "win32" or missing:
        print(f"mod_order_walk_test: SKIPPED (missing: {missing[0] if missing else 'Windows'})")
        return 0
    with tempfile.TemporaryDirectory(prefix="vinco_order_", ignore_cleanup_errors=True) as tmp:
        work = (args.keep or pathlib.Path(tmp)).resolve()
        work.mkdir(parents=True, exist_ok=True)
        menu, out, code, log = play(args, renderer, work)
        bad = [x for x in log.splitlines() if "NOT DONE" in x or "script exception" in x]
        if code and not bad:
            bad.append(f"the page renderer ended with {code}")
        if args.lang != "en" or args.real:
            print("\n".join(bad) or f"mod_order_walk_test: pictures in {out}")
            return bool(bad)
        pages = {}
        for line in (out / "pages.tsv").read_text(encoding="utf-8-sig", errors="replace").splitlines():
            cells = line.split("\t")
            pages[cells[0]] = [c for c in cells[1:] if c]
        names = ["Oldplugin", *(f.capitalize() for f in MODS)]
        for i, (steps, want, texts) in enumerate(WALK):
            page = pages.get(f"{i:02d}.png", [])
            title = page.index("Order of loading", page.index("Order of loading") + 1) if page.count("Order of loading") > 1 else 0
            got = " ".join([c for c in page[title:] if c in names][:len(want.split())]) if want else None
            if want and (got != want or not title):
                bad.append(f"step {i + 1} ({'; '.join(steps)}): {got} instead of {want}")
            whole = " ".join(page)
            bad += [f"step {i + 1} ({'; '.join(steps)}): not on the page: {t}" for t in texts if t not in whole]
        kept = (menu / "VINCO_ModOrder.txt").read_text(encoding="utf-8")
        if [x for x in kept.splitlines() if not x.startswith("#")] or "normal order" not in kept:
            bad.append("back to the normal order leaves names in the file: " + kept)
        loaded = re.findall(r": loaded (\w+)", log)
        if loaded != ["alpha", "charlie", "delta", "bravo", "echo", "charlie", "alpha", "delta", "echo", "bravo",
                      "delta", "charlie", "alpha", "echo", "bravo", "alpha", "charlie", "delta", "bravo", "echo"]:
            bad.append("loaded in the order " + " ".join(loaded))
        if args.keep:
            print("pictures: ", out)
    for b in bad:
        print("FAIL", b)
    print(f"mod_order_walk_test: {'FAILED' if bad else 'PASS'} ({len(WALK)} steps, {len(bad)} faults)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
