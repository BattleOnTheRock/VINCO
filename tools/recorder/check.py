"""Checks the recorder with its own test window. Never while the game runs, and only the test window is filmed; the films are deleted.

    python -X utf8 tools/recorder/check.py <folder with the two programs> <work folder> [--keep]      (needs Pillow)

It counts lost and repeated pictures by the number that stands in each one, looks for both layers (the window and what lies over it), and
measures how far the tone lies from the flash. The pictures it leaves in the work folder are to be looked at.
"""
import argparse
import array
import pathlib
import re
import subprocess
import sys
import time

from PIL import Image

args = argparse.ArgumentParser()
args.add_argument("programs", type=pathlib.Path)
args.add_argument("work", type=pathlib.Path)
args.add_argument("--keep", action="store_true", help="do not delete the films")
args = args.parse_args()
args.programs, args.work = args.programs.resolve(), args.work.resolve()
RECORDER, WINDOW = args.programs / "vinco-recorder.exe", args.programs / "recorder-testwindow.exe"
bad = []


def check(what, ok, more=""):
    print(("ok    " if ok else "FAIL  ") + what + (f": {more}" if more else ""))
    if not ok:
        bad.append(what)


def recorder(*words, **more):
    done = subprocess.run([str(RECORDER), *map(str, words)], capture_output=True, text=True, encoding="utf-8", timeout=600, **more)
    return done.returncode, done.stdout + done.stderr


def game_runs():
    return any(re.search(r"^vodka\.exe\s", line) for line in subprocess.run(["tasklist"], capture_output=True, text=True, errors="replace").stdout.splitlines())


def film(name, seconds, *words, window=()):
    folder = args.work / name
    shown = subprocess.Popen([str(WINDOW), str(seconds + 6), *map(str, window)])
    time.sleep(1.2)
    try:
        code, said = recorder("record", "--pid", shown.pid, "--seconds", seconds, "--out", folder, *words)
    finally:
        shown.terminate()
        shown.wait()
    print(said)
    files = sorted(folder.glob("*.mp4"))
    check(f"{name}: a film was made", code == 0 and len(files) == 1)
    return files[0] if files else None


def pictures(file, every=0.0001):
    folder = file.parent / (file.stem + "-pictures")
    print(recorder("frames", file, "--every", every, "--out", folder)[1].strip())
    return sorted(folder.glob("*.png"))


def apart_of(numbers):
    return [b - a for a, b in zip(numbers, numbers[1:])]


def number(im):
    w, h = im.size
    return sum(1 << i for i in range(16) if im.getpixel((w - (i + 1) * 32 - 16, h - 48))[1] > 110)


def look(name, file, seconds, pauses=False):
    shots = pictures(file)
    check(f"{name}: length", abs(len(shots) - seconds * 60) <= 1, f"{len(shots)} pictures")
    numbers, white = [], []
    for shot in shots:
        with Image.open(shot) as im:
            im = im.convert("RGB")
            numbers.append(number(im))
            white.append(im.getpixel((im.width // 2, 12))[2] > 200)
    steps = apart_of(numbers)
    again, lost = steps.count(0), int(sum(s - 1 for s in steps if s > 1))
    check(f"{name}: no picture runs backwards", min(steps) >= 0)
    if not pauses:
        if again > 6 or lost > 6: print("where:", [(i, s) for i, s in enumerate(steps) if s != 1][:24])
        check(f"{name}: hardly any lost or repeated picture", again <= 6 and lost <= 6, f"{again} repeated, {lost} lost of {len(shots)}")
    with Image.open(shots[len(shots) // 2]) as im:
        im = im.convert("RGB")
        panel = im.getpixel((im.width // 20 + 6, im.height * 3 // 4 + 6))
        check(f"{name}: the layer over the window is in the film", sum(abs(a - b) for a, b in zip(panel, im.getpixel((im.width // 20 - 6, im.height * 3 // 4 + 6)))) > 25, str(panel))
    raw = file.with_suffix(".raw")
    recorder("sound", file, raw)
    loud = [i for i, v in enumerate(array.array("h", raw.read_bytes())[::2]) if abs(v) > 700]
    begins = [i / 48000 for before, i in zip([-9999] + loud, loud) if i - before > 4800]
    flashes = [i / 60 for i in range(1, len(white)) if white[i] and not white[i - 1]]
    apart = [min((b - f for b in begins), key=abs) for f in flashes if begins]
    check(f"{name}: a tone with every flash", bool(apart) and max(map(abs, apart)) < 0.06, " ".join(f"{a * 1000:.0f}" for a in apart) + " ms")
    raw.unlink()
    for i, shot in enumerate(shots):  # some to be looked at
        if i not in (len(shots) // 3, len(shots) // 2, len(shots) - 1):
            shot.unlink()
    return numbers


if game_runs():
    sys.exit("the game runs: nothing may lie over it, so there is no check now")
args.work.mkdir(parents=True, exist_ok=True)
one = film("plain", 10)
if one:
    look("plain", one, 10)
two = film("cover", 6, window=(1280, 720, "cover"))
if two:
    numbers = look("cover", two, 6, pauses=True)
    check("cover: what lay over the window was left out", max(apart_of(numbers)) > 90, f"a jump of {max(apart_of(numbers))} pictures")
four = film("heaps", 5, window=(1280, 720, "heaps"))
if four:  # frame generation: three pictures at once, then nothing. All that fit are in the film, one after the other
    shots = pictures(four)
    numbers = []
    for shot in shots:
        with Image.open(shot) as im:
            numbers.append(number(im.convert("RGB")))
        shot.unlink()
    steps = apart_of(numbers)[30:]
    new = sum(s > 0 for s in steps) / len(steps)
    check("heaps: nearly every picture of the film is a new one", new > 0.9, f"{new * 60:.0f} new ones a second")
    print("steps:", *steps[:80])
    check("heaps: an even movement", max(steps) <= 3 and min(steps) >= 0, f"steps of {min(steps)} to {max(steps)}, mean {sum(steps) / len(steps):.2f}")
three = film("half", 3, "--height", 360, "--hevc")
if one and three:
    film_list = args.work / "list.txt"
    film_list.write_text(f'size 1280 720\ntitle 2 | VINCØ | A mod menu and mods for your game\nclip "{one.as_posix()}" from 1 for 3 | Caption with a line under it | The second line\ncard 2 | One sentence on a card.\nclip "{three.as_posix()}"\n',
                         encoding="utf-8")
    made = args.work / "cut.mp4"
    made.unlink(missing_ok=True)
    code, said = recorder("cut", film_list, made)
    print(said)
    check("cut: made", code == 0 and made.exists())
    print(recorder("frames", made, "--at", "0.05,1,2.1,3.5,5.5,8", "--out", args.work / "cut-pictures")[1])
if not args.keep:
    for file in args.work.rglob("*.mp4"):
        file.unlink()
print("recorder check: " + ("PASS" if not bad else "FAIL: " + "; ".join(bad)))
sys.exit(bool(bad))
