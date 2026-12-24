# Renders every page of the launch screen in English, German and Spanish, and puts them on sheets (needs Pillow).
#   python tools/launch_sheets.py <launch_preview.exe> <out folder> [background picture]
# Out come one PNG per page and language (1920 x 1080), a sheet of the ten pages per language, and a sheet of the
# states: pointer, keyboard focus, choice, the long list, the empty list, the notes. The number of texts that had to
# be cut to fit is printed per page; it has to be 0 everywhere (tests/launchtest.cpp checks the same).
# Since the refined look (menu/launch_look.h, 2026-12-24) also a sheet of other windows (21:9, 32:9, 16:10, 4:3), a sheet of
# a page on its way in, frame by frame, a sheet of what the pointer does to a button, and four pages in 4K.
#   python tools/launch_sheets.py --compare <folder before> <folder after> <out folder>   pairs of the same page, side by side
import pathlib
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from launch_preview import FONT, render  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
LANGS = [("en", 0, "-"), ("de", 1, str(ROOT / "lang/de.txt")), ("es", 2, str(ROOT / "lang/es.txt"))]
PAGES = [
    ("01 Language", "lang", ["sel=1"]),
    ("02 Home, first start", "home", []),
    ("03 Home, set up", "home", ["done=1", "newver=1"]),
    ("04 Welcome", "welcome", []),
    ("05 What to see", "see", []),
    ("06 Where it stands", "place", ["pick=compass"]),
    ("07 Profile", "profile", []),
    ("08 Mods", "mods", ["sel=2"]),
    ("09 Tour", "tour", ["tour=2"]),
    ("10 Settings", "settings", ["sel=2", "theme=2"]),
    ("11 Summary", "summary", []),
    ("12 Loading", "cover", []),
]
STATES = [
    ("Home: focus on the second action", "home", ["sel=1"]),
    ("Home: just saved, pointer on Start", "home", ["done=1", "saved=1", "mx=0.5", "my=0.5"]),
    ("Home: the save failed", "home", ["done=1", "fail=1", "sel=2"]),
    ("Profile: choice top left, pointer bottom right", "profile", ["profile=0", "mx=0.70", "my=0.60"]),
    ("Mods: 40 mods, page 2, pointer on a line", "mods", ["own=24", "modpage=1", "sel=3", "mx=0.5", "my=0.46"]),
    ("Mods: none found", "mods", ["none=1"]),
    ("Tour: a mod of the player's own with a summary", "tour", ["own=3", "sum=1", "profile=3", "tour=1", "sel=1"]),
    ("Settings: pointer on a choice", "settings", ["sel=0", "mx=0.66", "my=0.44"]),
    ("Home: calm start screen", "home", ["calm=1"]),
    ("See: with help, the focus on a part", "see", ["set=1", "sel=103"]),
    ("See: your own, pointer on a mod's part", "see", ["set=0", "flip=arrows,mirror,finds", "mx=0.75", "my=0.49"]),
    ("See: everything, the focus on a set", "see", ["set=3", "sel=3"]),
    ("Place: with help", "place", ["set=1"]),
    ("Place: everything", "place", ["set=3", "pick=status"]),
    ("Place: one in the hand, on another", "place", ["set=1", "grab=money", "held=1", "mx=0.30", "my=0.66"]),
    ("Place: moved by hand, one centred", "place", ["set=0", "put=money:mid:0.30,weapon:0.60:0.50", "pick=money"]),
    ("Place: only the game's own", "place", ["set=2"]),
    ("Mods: the bundle off, the interface lacks", "mods", ["profile=1", "set=1", "sel=0"]),
]
# The loading page after "Start" and on a load, and the page over the game's pause menu (menu/esc_menu.h).
PAUSE = [
    ("11 Loading: start", "cover", ["phase=1", "screen=1"]),
    ("12 Loading: the place", "cover", ["phase=2"]),
    ("13 Loading: your key", "cover", ["phase=3"]),
    ("14 Pause: home", "escmenu", ["games=2"]),
    ("15 Pause: Save", "escmenu", ["games=2", "sel=3"]),
    ("16 Pause: Map", "escmenu", ["games=2", "sel=1", "mx=0.24", "my=0.47"]),
    ("17 Pause: the game's settings", "escsettings", ["games=1", "area=0", "row=Music volume"]),
    ("18 Pause: our settings", "escsettings", ["games=1", "area=1"]),
    ("19 Pause: the game's settings, not readable", "escsettings", ["area=0"]),
]
PAUSE_STATES = [
    ("Pause: Load, unknown build", "escmenu", ["sel=4"]),
    ("Pause: our menu", "escmenu", ["games=1", "sel=7"]),
    ("Pause: mod library", "escmenu", ["games=1", "sel=8"]),
    ("Pause: the game's menu", "escmenu", ["games=1", "sel=9"]),
    ("Pause: Settings, unknown build", "escmenu", ["sel=2"]),
    ("Pause: a value only the game can change", "escsettings", ["games=1", "area=0", "row=Screen area"]),
    ("Pause: our widgets, the last row", "escsettings", ["area=1", "row=Panels shown"]),
    ("Pause: our look", "escsettings", ["area=1", "row=Panel colours", "mx=0.80", "my=0.40"]),
    ("Pause: start and updates", "escsettings", ["area=1", "row=Sharp drawing on scaled displays"]),
    ("Pause: help and log, done", "escsettings", ["area=1", "row=Copy for bug report", "done=1"]),
    ("Pause: a change was not taken", "escsettings", ["area=1", "row=Menu look", "trouble=1"]),
    ("Pause: the scripts stand still", "escsettings", ["area=1", "row=Units", "asleep=1"]),
]


# Other windows than 16:9, a page on its way in (seconds since the page changed), and the states of a button.
WINDOWS = [
    ("21:9, 3440 x 1440: home", "home", [], (3440, 1440)),
    ("21:9, 3440 x 1440: profile", "profile", [], (3440, 1440)),
    ("32:9, 5120 x 1440: home, set up", "home", ["done=1", "saved=1"], (5120, 1440)),
    ("32:9, 5120 x 1440: settings", "settings", ["sel=1"], (5120, 1440)),
    ("16:10, 1920 x 1200: mods", "mods", ["sel=2"], (1920, 1200)),
    ("4:3, 1600 x 1200: summary", "summary", [], (1600, 1200)),
    ("21:9, 3440 x 1440: what to see", "see", ["set=1"], (3440, 1440)),
    ("21:9, 3440 x 1440: where it stands", "place", ["set=1", "pick=navigation"], (3440, 1440)),
    ("4:3, 1600 x 1200: what to see", "see", ["sel=205"], (1600, 1200)),
    ("4:3, 1600 x 1200: where it stands", "place", ["set=3"], (1600, 1200)),
    ("32:9, 5120 x 1440: where it stands", "place", ["set=3"], (5120, 1440)),
]
MOTION = [(f"{name}, after {ms} ms", page, flags + ["motion=1", f"at={ms / 1000}"])
          for name, page, flags in [("Home appears", "home", []), ("Welcome to profile", "profile", ["from=welcome"]), ("Settings back to mods", "mods", ["from=settings", "sel=2"])]
          for ms in (0, 40, 90, 150, 230)]
POINTER = [
    ("Main action: resting", "home", ["sel=1"]),
    ("Main action: under the pointer", "home", ["sel=1", "mx=0.5", "my=0.53"]),
    ("Main action: held", "home", ["sel=1", "mx=0.5", "my=0.53", "held=1"]),
    ("Second action: under the pointer", "home", ["done=1", "mx=0.5", "my=0.655"]),
    ("Back: held; the focus on the main action", "welcome", ["mx=0.20", "my=0.836", "held=1"]),
    ("A hook that cannot blend: bands", "home", ["noblend=1"]),
]
LARGE = [("home", []), ("profile", []), ("settings", ["sel=2"]), ("tour", ["tour=2"])]  # in 3840 x 2160: is it still round and sharp?


def shot(exe, page, lang, table, flags, picture, size=None):
    if size:
        flags = flags + [f"wide={size[0] / size[1]}"]
    run = subprocess.run([exe, page, str(lang), table] + flags, capture_output=True)
    cuts = int(run.stderr.decode("utf-8", "replace").split("cuts")[-1].split()[0])
    return render(run.stdout.decode("utf-8"), picture, size), cuts


def compare(before, after, out):
    """Each page that is in both folders, before at the left and after at the right; three pairs a sheet."""
    out.mkdir(parents=True, exist_ok=True)
    names = sorted(p.name for p in after.glob("??-??-*.png") if (before / p.name).exists())
    font, wide, high, pad = ImageFont.truetype(FONT, 22), 960, 540, 14
    for code in sorted({n[:2] for n in names}):
        mine = [n for n in names if n.startswith(code)]
        for first in range(0, len(mine), 3):
            part = mine[first:first + 3]
            im = Image.new("RGB", (2 * wide + 3 * pad, len(part) * (high + pad + 34) + pad), (17, 20, 23))
            d = ImageDraw.Draw(im)
            for row, name in enumerate(part):
                top = pad + row * (high + pad + 34)
                d.text((pad, top), f"{name[:-4]}   before", font=font, fill=(170, 181, 177))
                d.text((2 * pad + wide, top), "after", font=font, fill=(139, 211, 197))
                for col, folder in enumerate((before, after)):
                    im.paste(Image.open(folder / name).convert("RGB").resize((wide, high), Image.LANCZOS), (pad + col * (wide + pad), top + 32))
            im.save(out / f"compare-{code}-{first // 3 + 1}.png")
    print(len(names), "pairs")


def sheet(tiles, cols, title):
    tw, th, pad, top = 640, 360, 16, 54
    rows = (len(tiles) + cols - 1) // cols
    im = Image.new("RGB", (cols * (tw + pad) + pad, top + rows * (th + pad + 26)), (17, 20, 23))
    d = ImageDraw.Draw(im)
    d.text((pad, 14), title, font=ImageFont.truetype(FONT, 24), fill=(233, 239, 237))
    small = ImageFont.truetype(FONT, 15)
    for i, (name, picture) in enumerate(tiles):
        x, y = pad + (i % cols) * (tw + pad), top + (i // cols) * (th + pad + 26)
        d.text((x, y), name, font=small, fill=(170, 181, 177))
        im.paste(picture.resize((tw, th), Image.LANCZOS), (x, y + 24))
    return im


def main():
    if sys.argv[1] == "--compare":
        return compare(pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]), pathlib.Path(sys.argv[4]))
    exe, out = str(pathlib.Path(sys.argv[1]).resolve()), pathlib.Path(sys.argv[2])
    picture = Image.open(sys.argv[3]) if len(sys.argv) > 3 else None
    out.mkdir(parents=True, exist_ok=True)
    bad = 0
    for code, lang, table in LANGS:
        tiles = []
        for name, page, flags in PAGES:
            im, cuts = shot(exe, page, lang, table, flags + (["back=1"] if picture else []), picture)
            im.save(out / f"{code}-{name[:2]}-{page}.png")
            tiles.append((name + (f"   ({cuts} cut)" if cuts else ""), im))
            bad += cuts
        sheet(tiles, 3, f"VINCO launch screen: the ten pages ({code})").save(out / f"sheet-pages-{code}.png")
        tiles = []
        for name, page, flags in STATES:
            im, cuts = shot(exe, page, lang, table, flags, None)
            tiles.append((name + (f"   ({cuts} cut)" if cuts else ""), im))
            bad += cuts
        sheet(tiles, 3, f"VINCO launch screen: states ({code})").save(out / f"sheet-states-{code}.png")
        for title, file, group in [("loading page and pause menu", "sheet-pause", PAUSE), ("pause menu: states", "sheet-pause-states", PAUSE_STATES)]:
            tiles = []
            for name, page, flags in group:
                im, cuts = shot(exe, page, lang, table, flags, None)
                if group is PAUSE:
                    im.save(out / f"{code}-{name[:2]}-{page}.png")
                tiles.append((name + (f"   ({cuts} cut)" if cuts else ""), im))
                bad += cuts
            sheet(tiles, 3, f"VINCO {title} ({code})").save(out / f"{file}-{code}.png")
        tiles = []
        for name, page, flags, size in WINDOWS:
            im, cuts = shot(exe, page, lang, table, flags, None, size)
            if code == "en":
                im.save(out / f"window-{size[0]}x{size[1]}-{page}.png")
            frame = Image.new("RGB", (1920, 1080), (9, 11, 13))  # the window as it lies on a 16:9 tile
            small = im.resize((1920, round(1920 * size[1] / size[0])) if size[0] * 9 >= size[1] * 16 else (round(1080 * size[0] / size[1]), 1080), Image.LANCZOS)
            frame.paste(small, ((1920 - small.width) // 2, (1080 - small.height) // 2))
            tiles.append((name + (f"   ({cuts} cut)" if cuts else ""), frame))
            bad += cuts
        sheet(tiles, 2, f"VINCO launch screen: other windows ({code})").save(out / f"sheet-windows-{code}.png")
        if code == "en":
            tiles = [(name, shot(exe, page, lang, table, flags, None)[0]) for name, page, flags in MOTION]
            sheet(tiles, 5, "VINCO launch screen: a page on its way in").save(out / "sheet-motion.png")
            tiles = [(name, shot(exe, page, lang, table, flags, None)[0]) for name, page, flags in POINTER]
            sheet(tiles, 3, "VINCO launch screen: what the pointer does").save(out / "sheet-pointer.png")
            for page, flags in LARGE:
                shot(exe, page, lang, table, flags, None, (3840, 2160))[0].save(out / f"large-{page}.png")
        print(code, "done")
    print("texts cut to fit:", bad)
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
