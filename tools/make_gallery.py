"""Makes the picture gallery of the release: docs/gallery-1.0/*.webp, their thumbnails and index.tsv.

    python -X utf8 tools/make_gallery.py --library-data <mods folder> --game-shots <VINCO/logs folder> [another one]

One call makes everything again from a finished build (tools/build-windows.ps1). Nothing is drawn by hand and nothing
here starts the game:

1. Rendered pictures. build/pagerender/Release/pagerender.exe loads the real VINCO.asi with a stand-in for VINCOHook
   and walks through the menu. Most jobs below are a list of steps (clicks on texts, keys, pictures) that this script
   writes to a file and hands over with VH_RENDER_SCRIPT (tests/pagerender_script.inc); a few use the renderer's own test
   walks. The launch screen, the notification panels and the phone's apps come from the preview programs (launch_preview,
   notes_preview, phone_preview): they draw with the menu's own code, tools/launch_preview.py turns that into pictures.
   Values such as the health, the clock or the money are examples.
2. Pictures from the game. SETTINGS > Release test in the game writes them (menu/release_showcase.inc and the older
   steps). --game-shots names one or more folders with release-test-* folders; the newest showcase picture wins, unless the
   row names a better one (PINNED). They are cut to size and never retouched. Without --game-shots, or when a picture is
   not there, the one already in the gallery stays.
3. Every picture is saved as WebP (quality 82, at most 1600 pixels wide), its thumbnail 800 pixels wide, without any
   metadata. index.tsv lists them with titles and captions in English, German and Spanish for the READMEs. Pictures
   that an older index.tsv lists and this script no longer makes are deleted; other files in the folder are left alone.

--library-data fills the model libraries as in play: a mods folder with VINCO_Catalog.tsv, VINCO_Candidates.tsv and
VINCO_ModelTraits.tsv. Only those three files are read, never settings, saved positions or names. Without it the
libraries show the models that come with VINCO.

--game-lists <game-lists.tsv> fills the studios (clothes, uniforms, the weapon, the vehicle) with the lists of the real game: SETTINGS >
Release test writes that file beside its pictures (menu/release_lists.inc). Without it they show lists made up for this (tests/sample_lists.h).
The file speaks the language of that game. For the English pictures a copy gets the names VINCO_Clothing.tsv has for the same pieces, and the
few words of the weapon that are seen are translated here (WEAPON_WORDS). In that copy the parts of the weapon lie among your things, so that
the walk can fit some.

Needs Windows and Pillow. Exit 1 when a picture could not be made, a step of a walk did not find its text or a text sticks out of its box.
"""
import argparse
import concurrent.futures
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from launch_preview import records, render, shifted  # noqa: E402
from shared import install_menu, renderer_said, tell_once, text_faults, unlink_pages  # noqa: E402

OUT = ROOT / "docs" / "gallery-1.0"
LIBRARY_FILES = ["VINCO_Catalog.tsv", "VINCO_ModelTraits.tsv", "VINCO_Candidates.tsv"]
COLUMNS = ["file", "thumb", "kind", "title_en", "title_de", "title_es", "caption_en", "caption_de", "caption_es"]
WIDTH, THUMB, QUALITY = 1600, 800, 82
FONT = "C:/Windows/Fonts/seguisb.ttf"
PINNED = {"widgets-driving", "talk", "arrange", "evening"}  # the named picture, or its cut, is better than the one of the showcase part
CAR = "0x1E4C5B339626C217"  # Gauntlet Hellfire
RIFLE = "0x298D4E30"        # Duke 556 assault rifle
WEAPON_WORDS = [("Dienstpistole", "Service Pistol"), ("Halbautomatisch", "Semi-Automatic"), ("Gewindeschutzkappe", "Thread Protector"),
                ("Mündungsbremse", "Muzzle Brake"), ("-Schalldämpfer", " Suppressor"), ("-Kompensator", " Compensator"), (", mikro", " Micro"),
                (", kompakt", " Compact"), ("Nachtleuchten", "Night Sights"), ("Wettkampf", "Competition"), ("Schwer", "Heavy"), (" Schuss", " Rounds")]


# ------------------------------------------------------------------------------------------------ walks through the menu
def pair(a, b=0.0):
    return struct.unpack("<Q", struct.pack("<ff", a, b))[0]


# What the stand-in answers: a player in the world (health 164 of 200) on a Friday in March at 14:32, a light wind. The sky is the made-up
# game's (tests/sample_weather.h). Natives: sdk/vinco/natives.h.
PLAYER = [("native", "0x6471F11FF69D8A77", 2), ("native", "0xD1F0E9882BD42914", 1),
          ("native", "0x158C3F087DC97878", 164), ("native", "0x92E8F3C3EA28A89F", 200),
          ("native", "0x76C5574A88A5E358", "f:82"), ("native", "0x49EC11AA34BD501D", "f:100"),  # stamina
          ("native", "0xCB46515410D66217", "f:0.45"),                                             # focus
          ("native", "0x3D4E6E6637D30DF7", 14), ("native", "0x47DC2440B1E9DDCE", 32),
          ("native", "0x86154E53D2BB1703", 2), ("native", "0x804CFF89B22FD2B3", 5), ("native", "0xFBEEAF5B004818B1", "f:3.1")]
WORLD = PLAYER + [("native", "0x6C660BB25792A0F9", pair(-1248.4, 612.7), pair(4.2)), ("settle", 60)]
# The needs come from a mod in the game. For the pictures of the widgets this small one says them.
NEEDS = """vh.meter("food", "Hunger", 0.72, "food")
vh.meter("drink", "Thirst", 0.58, "drink")
vh.meter("rest", "Rest", 0.66, "sleep")
"""


class Words:
    """The menu's own translations, for clicks in German and Spanish."""

    def __init__(self):
        self.of = {"en": {}}
        for lang in ("de", "es"):
            words = {}
            for line in (ROOT / "lang" / f"{lang}.txt").read_text(encoding="utf-8").splitlines():
                key, sep, value = line.partition(" => ")
                if sep and not line.startswith("#"):
                    words[key] = value
            self.of[lang] = words

    def upper(self, lang, text):
        words = self.of[lang]
        return words.get(text.upper(), words.get(text, text)).upper()

    def text(self, lang, text):
        return self.of[lang].get(text, text)


LOOK = 1  # the look of the walks (menu/theme.h): 1 Studio, whose places the crops of the gallery know, 2 Modern. tests/page_fit_test.py sets it


def go(words, lang, group, tab=None):
    """Clicks a group in the sidebar and a tab above the page; in the look Modern a tab at the top and a page on the left."""
    if LOOK == 2:
        steps = [("clickin", 330, 32, 1820, 108, words.upper(lang, group)), ("settle", 15)]
        return steps + ([("clickin", 24, 216, 256, 720, words.text(lang, tab)), ("settle", 30)] if tab else [])
    steps = [("clickin", 0, 0, 240, 900, words.upper(lang, group)), ("settle", 15)]
    if tab:
        steps += [("clickin", 240, 165, 1500, 215, words.upper(lang, tab)), ("settle", 30)]
    return steps


TABS = [("ME", "Vitals"), ("ME", "Moves"), ("ME", "Wanted"), ("ME", "Look"), ("ME", "View"),
        ("INVENTORY", "Weapons"), ("INVENTORY", "Items & money"),
        ("TRAVEL", "Go to"), ("TRAVEL", "Places"),
        ("PEOPLE", "Nearby"), ("PEOPLE", "Crowd"), ("PEOPLE", "Bodyguards"), ("PEOPLE", "Spawn"),
        ("WORLD", "Time & weather"), ("WORLD", "City"), ("WORLD", "Build"),
        ("RESEARCH", "Discovery"), ("RESEARCH", "Libraries"), ("RESEARCH", "Explorer"), ("RESEARCH", "Signals"),
        ("SETTINGS", "Menu"), ("SETTINGS", "Labs"), ("SETTINGS", "System"), ("SETTINGS", "About"),
        ("SETTINGS", "Release test")]  # this tab is in the test version only: --build build-test (tools/build-test-version.ps1)
CAR_TABS = [("VEHICLE", "This vehicle"), ("VEHICLE", "Handling"), ("VEHICLE", "Garage"), ("VEHICLE", "Workshop"),
            ("VEHICLE", "Hangar")]


def name_of(group, tab):
    return f"{group} {tab}".lower().replace(" & ", " ").replace(" ", "_") + ".png"


# The Arrange screen: since 2026-12-22 the widgets have places of their own, nothing has to be dragged apart any more.
SPREAD = [("settle", 40)]


def walks(words):
    """name -> (language, options, environment, steps). Without steps the renderer's own walk of that environment runs."""
    out = {}
    lab, car = {"labs": 1}, {"VH_RENDER_VEHICLE": CAR}
    steps = list(WORLD)
    for group, tab in TABS:
        steps += go(words, "en", group, tab)
        if tab == "Spawn":  # the list of people begins with characters of the story: show the animals
            steps += [("clickin", 240, 300, 520, 1010, "ALL ANIMALS"), ("settle", 60)]
        steps += [("shot", name_of(group, tab))]
    out["tabs"] = ("en", lab, {}, steps)
    steps = list(WORLD) + [("native", "0x5ACC207E04945AEF", "f:29.5")]
    for group, tab in CAR_TABS:
        steps += go(words, "en", group, tab) + [("shot", name_of(group, tab))]
    out["car"] = ("en", lab, car, steps)
    # Home with rows pinned to it, the quick switch, the search, the clothing catalogue and the item list
    steps = list(WORLD)
    for group, tab, rows in (("ME", "Vitals", ["Fast health regeneration", "Body armour"]),
                             ("VEHICLE", "Handling", ["Trip computer (NUM 3)"]), ("TRAVEL", "Go to", ["Map waypoint"]),
                             ("PEOPLE", "Nearby", ["Talk menu"]), ("WORLD", "Time & weather", ["Weather", "Hour"])):
        steps += go(words, "en", group, tab)
        for row in rows:
            steps += [("right", row, 1), ("settle", 4), ("key", "NUM+"), ("settle", 4)]
    steps += go(words, "en", "ME", "Moves") + [("right", "Silent footsteps", 1), ("key", "NUM5"), ("settle", 5),
                                               ("key", "NUM5"), ("settle", 5),  # off again, still under RECENT
                                               ("right", "Super jump", 1), ("key", "NUM5"), ("settle", 5)]
    steps += go(words, "en", "HOME") + [("settle", 260), ("shot", "home.png"), ("key", "NUM*"), ("settle", 30),
                                        ("shot", "quick_switch.png"), ("key", "ESC"), ("settle", 15),
                                        ("key", "NUM/"), ("type", "COLOUR"), ("settle", 20), ("shot", "search.png"),
                                        ("key", "ESC"), ("settle", 15)]
    steps += go(words, "en", "ME", "Look") + [("key", "NUM8"), ("settle", 5), ("key", "NUM5"), ("settle", 500),  # the game's own list takes a while
                                              ("key", "PGDN"), ("settle", 60), ("shot", "clothing.png")]
    out["home"] = ("en", lab, {}, steps)
    looks = list(WORLD) + go(words, "en", "WORLD", "Time & weather") + [("shot", "look.png")]
    for name, options in (("look_dark", {}), ("look_slate", {"skin": 1}), ("look_light", {"theme": 1}),
                          ("look_contrast", {"theme": 2})):
        out[name] = ("en", {**lab, **options}, {}, looks)
    for lang in ("de", "es"):
        steps = list(WORLD)
        for group, tab in (("ME", "Vitals"), ("WORLD", "Time & weather"), ("WORLD", "City"), ("VEHICLE", "Garage")):
            steps += go(words, lang, group, tab) + [("shot", name_of(group, tab))]
        steps += go(words, lang, "MODS") + [("settle", 40), ("shot", "mods.png")]
        out[lang] = (lang, lab, {}, steps)
    # The mini bar, over the drawn backdrop
    out["bar"] = ("en", {"style": 1}, {"backdrop": 1}, WORLD + [("shot", "bar.png")])
    # The widgets: all of them on the Arrange screen in each skin, the five layouts of the status widget, one panel
    def arrange(more):
        return PLAYER + [("click", "VEHICLE"), ("click", "WORKSHOP"), ("click", "Vehicle workshop"), ("key", "NUM5"),
                ("settle", 25), ("click", "Open the workshop studio"), ("key", "NUM5"), ("settle", 30)] + SPREAD + more
    for skin in range(6):
        out[f"skin{skin}"] = ("en", {"needs": 1}, {"backdrop": 1, "VINCO_STUDIO_START": f"status0{skin}"},
                              arrange([("shot", "widgets.png")] + ([("at", 1780, 900), ("settle", 20), ("shot", "panel.png")] if skin == 0 else [])))
    for layout in range(1, 5):
        out[f"layout{layout}"] = ("en", {"needs": 1}, {"backdrop": 1, "VINCO_STUDIO_START": f"status{layout}0"},
                                  arrange([("shot", "widgets.png")]))
    # The weapon workshop with a picture of the gun and three parts fitted
    out["weapon"] = ("en", {}, {"VH_RENDER_WEAPON": RIFLE},
                     [("weapon", 0), ("click", "INVENTORY"), ("settle", 15), ("click", "WORKSHOP"), ("settle", 20),
                      ("click", "OPEN"), ("settle", 20), ("weapon", RIFLE), ("settle", 70), ("click", "PICTURES"),
                      ("settle", 20), ("key", "NUM6", 2), ("key", "NUM5"), ("settle", 10), ("key", "NUM5"),
                      ("settle", 90), ("key", "NUM9", 2), ("key", "NUM6", 2), ("key", "NUM5"), ("settle", 80),
                      ("key", "NUM9"), ("key", "NUM6"), ("key", "NUM5"), ("settle", 160), ("key", "NUM7", 3),
                      ("key", "NUM6", 2), ("settle", 160), ("shot", "parts.png"), ("key", "NUM9", 7), ("settle", 10),
                      ("shot", "finish.png")])
    # The renderer's own test walks
    out["vehicle"] = ("en", {}, car, None)
    out["character"] = ("en", {}, {"VH_RENDER_CHARACTER": 1, "VINCO_STUDIO_SAMPLE": 1}, None)
    out["wardrobe"] = ("en", {}, {"VH_RENDER_WARDROBE": 1, "VINCO_WARDROBE_EMBED": 1, "VINCO_WARDROBE_DEMO": "2"}, None)
    out["inspect"] = ("en", lab, {"VH_RENDER_INSPECT": 1}, None)
    out["library"] = ("en", {}, {"VH_RENDER_LIBRARY": 1}, None)
    return out


class Maker:
    def __init__(self, args, work):
        self.args, self.work, self.bad, self.told = args, work, [], set()
        self.build = args.build
        self.renderer = args.renderer or self.build / "pagerender" / "Release" / "pagerender.exe"
        self.words = Words()
        self.made = {}
        self.jobs = walks(self.words)
        self.lists = args.game_lists and args.game_lists.resolve()  # the gallery takes english_lists() instead, tests/page_fit_test.py this

    def tool(self, name):
        for folder in (self.renderer.parent, self.build / "Release"):
            if (folder / f"{name}.exe").is_file():
                return folder / f"{name}.exe"
        sys.exit(f"{name}.exe is missing: build first (tools/build-windows.ps1)")

    # -------------------------------------------------------------------------------------------- rendered with the menu
    def backdrop(self):
        """The evening skyline of the launch screen, without its texts."""
        file = self.work / "backdrop.png"
        if not file.is_file():
            drawn = self.drawn("launch_preview", "cover", "0", "-")
            texts = [i for i, record in enumerate(drawn) if record["draw"] == "text"]
            render(drawn[:texts[0]]).save(file)
        return file

    def run_folder(self, name, lang, options):
        library = [self.args.library_data / f for f in LIBRARY_FILES] if self.args.library_data else []
        run = install_menu(self.work / "run" / name, ROOT, self.build / "Release" / "VINCO.asi", [f for f in library if f.is_file()])
        (run / "VINCO_Theme.ini").write_text(f"theme={options.get('theme', 0)}\nstyle={options.get('style', 0)}\nbarplay=1\n"
                                                f"look={LOOK}\nlooks=3\nskin={options.get('skin', 0)}\nmodlib=0\n")
        (run / "VINCO_Launch.ini").write_text(f"lang={lang}\nshow=0\nsetup=1\n")
        if options.get("labs"):
            (run / "VINCO_Unlock.ini").write_text("unlock=1\n")
        if options.get("needs"):
            mod = run.parent / "scripts" / "example-values"
            mod.mkdir()
            (mod / "manifest.ini").write_text("id = example-values\nname = Example values\nversion = 1.0.0\n")
            (mod / "main.lua").write_text(NEEDS)
        return run

    def english_lists(self):
        """A copy of --game-lists with English names, for the walks."""
        names = {}
        for line in (ROOT / "VINCO_Clothing.tsv").read_text(encoding="utf-8").splitlines():
            cells = line.split("\t")
            if line.startswith("0x") and len(cells) == 3:
                names[cells[0].upper()] = cells[1:]
        lines = []
        for line in self.args.game_lists.read_text(encoding="utf-8").splitlines():
            cells = line.split("\t")
            if cells[0] == "clothes" and cells[1].upper() in names:
                cells[4:6] = names[cells[1].upper()]
            elif cells[0] in ("weapon", "weapon-part"):
                for word, english in WEAPON_WORDS:
                    cells = [c.replace(word, english) for c in cells]
                if cells[0] == "weapon-part" and cells[-1] == "-":
                    cells[-1] = "with"
            lines.append("\t".join(cells))
        file = self.work / "game-lists-en.tsv"
        file.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
        return file

    def render(self, name):
        lang, options, env, steps = self.jobs[name]
        run, out = self.run_folder(name, lang, options), self.work / "raw" / name
        out.mkdir(parents=True)
        env = {"VH_RENDER_GAME": "1", **{k: str(v) for k, v in env.items()}}
        if self.args.game_lists:
            env["VH_RENDER_GAME_LISTS"] = str(self.lists)
        if env.pop("backdrop", None):
            env["VH_RENDER_BACKDROP"] = str(self.backdrop())
        if steps is not None:
            script = self.work / f"{name}.steps"
            script.write_text("".join("\t".join(str(c) for c in s) + "\n" for s in steps), encoding="utf-8", newline="\n")
            env["VH_RENDER_SCRIPT"] = str(script)
        try:
            code = subprocess.run([str(self.renderer), str(run), str(out)], env={**os.environ, **env}, timeout=600,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
        finally:
            unlink_pages(self.work / "run" / name)
        log = (out / "render.log").read_text(encoding="utf-8", errors="replace") if (out / "render.log").is_file() else ""
        missed = [line for line in log.splitlines() if "NOT DONE" in line]
        if steps is not None and "script:" not in log:
            missed.append("the renderer does not know VH_RENDER_SCRIPT (tests/pagerender_script.inc): build again")
        faults, lists = renderer_said(log)
        missed += faults
        if code or missed:
            self.bad.append(f"walk {name}: exit {code} {missed[:3]}")
        self.bad += [f"walk {name}: {fault}" for fault in text_faults(log)[0]]
        if self.args.game_lists:
            tell_once(lists, self.told)
        print(f"  {name}: {len(list(out.glob('*.png')))} pictures", flush=True)

    # ---------------------------------------------------------------------------------------- the drawn previews
    def drawn(self, tool, *args):
        """What a preview program draws, as records (tools/preview_records.h)."""
        out = subprocess.run([str(self.tool(tool)), *map(str, args)], capture_output=True, check=True)
        return records(out.stdout.decode("utf-8"))

    def over_skyline(self, drawn):
        """On the evening skyline instead of on what the preview itself has behind it."""
        behind = {"draw": "picture", "x": 0, "y": 0, "w": 1, "h": 1}
        return render([behind] + [record for record in drawn if not record.get("standIn")], Image.open(self.backdrop()))

    def launch(self, page, lang="en", *flags):
        n = {"en": 0, "de": 1, "es": 2}[lang]
        table = "-" if n == 0 else ROOT / "lang" / f"{lang}.txt"
        return render(self.drawn("launch_preview", page, n, table, *flags))

    def notes(self, scene, lang="en"):
        """A panel over the skyline; the preview's own plain street and its two people are left out."""
        return self.over_skyline(self.drawn("notes_preview", scene, {"en": 0, "de": 1, "es": 2}[lang], ROOT))

    def phones(self, scenes, lang="en"):
        """Several of the phone's apps next to each other, over the skyline."""
        side_by_side = []
        for i, scene in enumerate(scenes):
            phone = self.drawn("phone_preview", scene, {"en": 0, "de": 1, "es": 2}[lang], ROOT, 440)
            side_by_side += [shifted(record, (i - (len(scenes) - 1) / 2) / 3) for record in phone]  # always as close as three are
        return self.over_skyline(side_by_side)

    # ---------------------------------------------------------------------------------------------- the pictures
    def raw(self, job, name):
        return Image.open(self.work / "raw" / job / name).convert("RGB")

    def parts(self):
        """How many parts Better Life has, as the pictures of the library say it."""
        file = self.work / "raw" / "library" / "texts.txt"
        found = re.search(r"\d+ of (\d+) parts on", file.read_text(encoding="utf-8", errors="replace") if file.is_file() else "")
        if not found:
            self.bad.append("the library does not say how many parts Better Life has")
        return found[1] if found else "?"

    def sheet(self, cells, cols, size, gap=24, label=None):
        """Pictures next to each other on the menu's dark ground, each with a name under it."""
        w, h = size
        rows = (len(cells) + cols - 1) // cols
        foot = 44 if label else 0
        im = Image.new("RGB", (cols * w + (cols + 1) * gap, rows * (h + foot) + (rows + 1) * gap), (13, 15, 22))
        d, font = ImageDraw.Draw(im), ImageFont.truetype(FONT, 24)
        for i, cell in enumerate(cells):
            x, y = gap + i % cols * (w + gap), gap + i // cols * (h + foot + gap)
            im.paste(cell.resize((w, h), Image.LANCZOS), (x, y))
            if label:
                d.text((x + w / 2, y + h + 6), label[i], font=font, fill=(214, 220, 229), anchor="ma")
        return im

    def skins(self):
        """The navigation, the weather and the speedometer in the six skins, cut from the Arrange screens."""
        cells = []
        for skin in range(6):
            im = self.raw(f"skin{skin}", "widgets.png")
            ground = im.crop((300, 860, 301, 861)).getpixel((0, 0))
            cell = Image.new("RGB", (760, 420), ground)
            cell.paste(im.crop((1668, 829, 1894, 1054)).resize((340, 338), Image.LANCZOS), (380, 40))
            cell.paste(im.crop((1640, 26, 1894, 136)), (60, 40))
            cell.paste(im.crop((26, 565, 266, 736)).resize((254, 181), Image.LANCZOS), (60, 176))
            cells.append(cell)
        return self.sheet(cells, 2, (760, 420), label=["VINCØ", "Game dark", "Game light", "No background", "Glass", "Pulse"])

    def layouts(self):
        cells = [self.raw("skin0" if i == 0 else f"layout{i}", "widgets.png").crop((10, 530, 410, 780)) for i in range(5)]
        return self.sheet(cells, 3, (480, 300), label=["Rows", "Compact", "Rings", "Icon row", "Slim bars"])

    def game(self, slug, folder, file, box):
        """A picture from the game: the newest showcase picture of that name, else the older one, cut to `box` (shares)."""
        roots = self.args.game_shots
        if not roots:
            return None
        now = {"vehicle-front": "vehicle-front", "vehicle-side": "vehicle-paint", "vehicle-wheel": "vehicle-wheels", "character-body": "character-body",
               "wardrobe": "wardrobe-outfit", "inspector-live": "inspector-animal", "weapon-studio": "weapon-part"}.get(slug)  # menu/release_studio_pics.inc
        names = [f"release-test-*/*showcase-{slug}.jpg"] + ([f"release-test-*/*showcase-studio-{now}.jpg"] if now else [])
        new = sorted((f for root in roots for name in names for f in root.glob(name)), key=lambda f: f.parent.name)
        if new and slug not in PINNED:
            return Image.open(new[-1]).convert("RGB")
        old = next((root / folder / file for root in roots if folder and (root / folder / file).is_file()), None)
        if not old:
            return None
        im = Image.open(old).convert("RGB")
        x0, y0, x1, y1 = box
        return im.crop((round(x0 * im.width), round(y0 * im.height), round(x1 * im.width), round(y1 * im.height)))

    def save(self, name, im):
        def write(picture, file, width):
            if picture.width > width:
                picture = picture.resize((width, round(width * picture.height / picture.width)), Image.LANCZOS)
            clean = Image.new("RGB", picture.size)  # the pixels only: no metadata comes along
            clean.paste(picture.convert("RGB"))
            clean.save(file, "WEBP", quality=QUALITY, method=6)
        write(im, OUT / f"{name}.webp", WIDTH)
        write(im, OUT / f"thumb-{name}.webp", THUMB)

    def index(self, rows):
        old = OUT / "index.tsv"
        before = set()
        if old.is_file():
            for line in old.read_text(encoding="utf-8").splitlines()[1:]:
                before |= set(line.split("\t")[:2])
        keep = {f for r in rows for f in r[:2]}
        for f in before - keep:
            if f.endswith(".webp") and "/" not in f and "\\" not in f:
                (OUT / f).unlink(missing_ok=True)
        old.write_text("\n".join("\t".join(r) for r in [COLUMNS] + rows) + "\n", encoding="utf-8", newline="\n")


def pictures(m):
    """(name, kind, a function that gives the picture, titles, captions) for every picture, in the order of index.tsv."""
    def page(job, file, box=None):
        return lambda: m.raw(job, file).crop(box) if box else m.raw(job, file)

    t, parts = [], m.parts()

    def add(name, kind, source, titles, captions):
        t.append((name, kind, source, titles, captions))

    # ---------------------------------------------------------------- the menu, tab by tab
    add("menu-01-home", "menu", page("home", "home.png"),
        ("Home", "Start", "Inicio"),
        ("What is on right now, the rows you pinned and the ones you used last.",
         "Was gerade an ist, deine angehefteten Zeilen und die zuletzt benutzten.",
         "Lo que está activo ahora, las filas que fijaste y las últimas que usaste."))
    add("menu-02-me-vitals", "menu", page("tabs", "me_vitals.png"),
        ("Me: vitals", "Ich: Werte", "Yo: estado"),
        ("Health, armour, regeneration and skill training. The panel on the right explains the selected row.",
         "Gesundheit, Rüstung, Regeneration und Training. Rechts steht, was die gewählte Zeile macht.",
         "Salud, blindaje, regeneración y entrenamiento. El panel derecho explica la fila elegida."))
    add("menu-03-me-moves", "menu", page("tabs", "me_moves.png"),
        ("Me: moves", "Ich: Bewegung", "Yo: movimiento"),
        ("Running, jumping, stealth and emotes.", "Laufen, Springen, Schleichen und Emotes.",
         "Correr, saltar, sigilo y gestos."))
    add("menu-04-me-wanted", "menu", page("tabs", "me_wanted.png"),
        ("Me: wanted", "Ich: Fahndung", "Yo: búsqueda"),
        ("The wanted level and how the police react to you.", "Die Fahndungsstufe und wie die Polizei auf dich reagiert.",
         "El nivel de búsqueda y cómo reacciona la policía."))
    add("menu-05-me-look", "menu", page("tabs", "me_look.png"),
        ("Me: look", "Ich: Aussehen", "Yo: aspecto"),
        ("Body shape, uniforms, outfits and the way into the character editor. Rows marked LAB are experimental.",
         "Körperform, Uniformen, Outfits und der Weg in den Figuren-Editor. Zeilen mit LAB sind experimentell.",
         "Forma del cuerpo, uniformes, conjuntos y el acceso al editor de personajes. Las filas LAB son experimentales."))
    add("menu-06-me-view", "menu", page("tabs", "me_view.png"),
        ("Me: view", "Ich: Sicht", "Yo: vista"),
        ("Widgets, crosshair, reversing camera, camera modes and a clean picture for recordings.",
         "Widgets, Fadenkreuz, Rückfahrkamera, Kameras und ein sauberes Bild für Aufnahmen.",
         "Widgets, punto de mira, cámara de marcha atrás, cámaras e imagen limpia para grabar."))
    add("menu-07-clothing-catalogue", "menu", page("home", "clothing.png"),
        ("Clothing catalogue", "Kleiderkatalog", "Catálogo de ropa"),
        ("4,855 pieces by category, nearly all with a picture.", "4.855 Teile nach Kategorie, fast alle mit Bild.",
         "4.855 prendas por categoría, casi todas con imagen."))
    add("menu-08-inventory-weapons", "menu", page("tabs", "inventory_weapons.png"),
        ("Inventory: weapons", "Inventar: Waffen", "Inventario: armas"),
        ("Weapon sets, ammunition and damage.", "Waffensets, Munition und Schaden.", "Conjuntos de armas, munición y daño."))
    add("menu-09-inventory-items", "menu", page("tabs", "inventory_items_money.png"),
        ("Inventory: items and money", "Inventar: Gegenstände und Geld", "Inventario: objetos y dinero"),
        ("Cash, bank and items. RISKY rows change your save and ask first.",
         "Bargeld, Bank und Gegenstände. RISKANTE Zeilen ändern den Spielstand und fragen vorher.",
         "Efectivo, banco y objetos. Las filas ARRIESGADAS cambian la partida y preguntan antes."))
    add("menu-10-vehicle-this-vehicle", "menu", page("car", "vehicle_this_vehicle.png"),
        ("Vehicle: this vehicle", "Fahrzeug: dieses Fahrzeug", "Vehículo: este vehículo"),
        ("Repair, protect and control the car you are in.", "Reparieren, schützen und steuern, was du gerade fährst.",
         "Repara, protege y controla el coche en el que estás."))
    add("menu-11-vehicle-handling", "menu", page("car", "vehicle_handling.png"),
        ("Vehicle: handling", "Fahrzeug: Fahrverhalten", "Vehículo: conducción"),
        ("Engine power, grip, cruise control, speedometer, trip computer and fuel.",
         "Motorleistung, Haftung, Tempomat, Tacho, Bordcomputer und Sprit.",
         "Potencia, agarre, control de crucero, velocímetro, ordenador de viaje y combustible."))
    add("menu-12-vehicle-hangar", "menu", page("car", "vehicle_hangar.png"),
        ("Vehicle: hangar", "Fahrzeug: Hangar", "Vehículo: hangar"),
        ("More than 300 vehicles with pictures, by class, with a search.",
         "Mehr als 300 Fahrzeuge mit Bildern, nach Klassen, mit Suche.",
         "Más de 300 vehículos con imágenes, por clase y con búsqueda."))
    add("menu-13-travel-go-to", "menu", page("tabs", "travel_go_to.png"),
        ("Travel: go to", "Reisen: Ziele", "Viaje: ir a"),
        ("Waypoint, places, auto-drive and short moves.", "Wegpunkt, Orte, automatisches Fahren und kurze Sprünge.",
         "Punto de ruta, lugares, conducción automática y movimientos cortos."))
    add("menu-14-people-nearby", "menu", page("tabs", "people_nearby.png"),
        ("People: nearby", "Leute: in der Nähe", "Gente: cerca"),
        ("Pick a person, talk to them or tell them what to do.",
         "Person auswählen, mit ihr reden oder ihr sagen, was sie tun soll.",
         "Elige a una persona, habla con ella o dale órdenes."))
    add("menu-15-people-bodyguards", "menu", page("tabs", "people_bodyguards.png"),
        ("People: bodyguards", "Leute: Leibwächter", "Gente: guardaespaldas"),
        ("Hire, arm and command your own guards.", "Eigene Leibwächter anheuern, bewaffnen und führen.",
         "Contrata, arma y dirige a tus propios guardaespaldas."))
    add("menu-16-people-animals", "menu", page("tabs", "people_spawn.png"),
        ("People and animals", "Leute und Tiere", "Gente y animales"),
        ("The library of people and animals with pictures. Spawning is experimental and has its own switch in Labs.",
         "Die Bibliothek der Leute und Tiere mit Bildern. Das Spawnen ist experimentell und hat in Labs einen eigenen Schalter.",
         "La biblioteca de personas y animales con imágenes. Generarlos es experimental y tiene su propio interruptor en Labs."))
    add("menu-17-world-time-weather", "menu", page("tabs", "world_time_weather.png"),
        ("World: time and weather", "Welt: Zeit und Wetter", "Mundo: hora y clima"),
        ("Clock, game speed, weather, waves, wet roads and seasons.",
         "Uhr, Spieltempo, Wetter, Wellen, nasse Straßen und Jahreszeiten.",
         "Reloj, velocidad del juego, clima, olas, carreteras mojadas y estaciones."))
    add("menu-18-world-city", "menu", page("tabs", "world_city.png"),
        ("World: city", "Welt: Stadt", "Mundo: ciudad"),
        ("Traffic, pedestrians, gravity and city-wide events.", "Verkehr, Fußgänger, Schwerkraft und Ereignisse in der ganzen Stadt.",
         "Tráfico, peatones, gravedad y sucesos en toda la ciudad."))
    add("menu-19-world-build", "menu", page("tabs", "world_build.png"),
        ("World: build", "Welt: Bauen", "Mundo: construir"),
        ("Place, turn and save props, and change the furnishing of interiors.",
         "Objekte setzen, drehen und speichern, Innenräume umgestalten.",
         "Coloca, gira y guarda objetos y cambia la decoración de interiores."))
    add("menu-20-research-discovery", "menu", page("tabs", "research_discovery.png"),
        ("Research: discovery", "Forschung: Entdeckung", "Investigar: descubrimiento"),
        ("The logger notes models the game shows you. Everything stays on your computer.",
         "Der Logger merkt sich Modelle, die dir das Spiel zeigt. Alles bleibt auf deinem Rechner.",
         "El registro anota los modelos que te muestra el juego. Todo se queda en tu ordenador."))
    add("menu-21-settings-menu", "menu", page("tabs", "settings_menu.png"),
        ("Settings: menu", "Optionen: Menü", "Ajustes: menú"),
        ("Colours, look, skin, panel size and the language: English, German or Spanish.",
         "Farben, Look, Skin, Größe und Sprache: Englisch, Deutsch oder Spanisch.",
         "Colores, estilo, tema, tamaño e idioma: inglés, alemán o español."))
    add("menu-22-settings-labs", "menu", page("tabs", "settings_labs.png"),
        ("Settings: Labs", "Optionen: Labs", "Ajustes: Labs"),
        ("Experimental rows stay locked until you switch Labs on.", "Experimentelle Zeilen bleiben gesperrt, bis du Labs einschaltest.",
         "Las filas experimentales están bloqueadas hasta que activas Labs."))
    add("menu-23-settings-release-test", "menu", page("tabs", "settings_release_test.png"),
        ("Settings: release test", "Optionen: Release-Test", "Ajustes: prueba de versión"),
        ("One START runs the checks inside the game by itself, with pictures and a report.",
         "Ein START lässt die Prüfungen im Spiel von selbst laufen, mit Bildern und Bericht.",
         "Un solo INICIO ejecuta las pruebas dentro del juego, con imágenes e informe."))
    add("menu-24-quick-switch", "menu", page("home", "quick_switch.png"),
        ("Quick switch", "Schnellwechsel", "Cambio rápido"),
        ("NUM * jumps to the catalogues and the research tools.", "NUM * springt zu den Katalogen und den Forschungswerkzeugen.",
         "NUM * salta a los catálogos y a las herramientas de investigación."))
    add("menu-25-search", "menu", page("home", "search.png"),
        ("Search", "Suche", "Búsqueda"),
        ("Type a word: every function that matches, usable right in the list.",
         "Ein Wort tippen: alle passenden Funktionen, direkt in der Liste bedienbar.",
         "Escribe una palabra: todas las funciones que coinciden, utilizables en la propia lista."))
    add("menu-26-looks", "menu",
        lambda: m.sheet([m.raw(j, "look.png") for j in ("look_dark", "look_slate", "look_light", "look_contrast")], 2, (960, 540),
                        label=["Dark", "Slate", "Light", "High contrast"]),
        ("Four looks", "Vier Looks", "Cuatro estilos"),
        ("Dark, Slate, light and high contrast, switched without a restart.",
         "Dunkel, Slate, hell und hoher Kontrast, ohne Neustart umschaltbar.",
         "Oscuro, Slate, claro y alto contraste, sin reiniciar."))
    add("menu-27-mini-bar", "menu", page("bar", "bar.png", (0, 200, 1200, 875)),
        ("Mini bar", "Mini-Leiste", "Minibarra"),
        ("The small version of the menu: the game keeps running while it is open.",
         "Die kleine Fassung des Menüs: Das Spiel läuft weiter, während sie offen ist.",
         "La versión pequeña del menú: el juego sigue mientras está abierta."))
    # ---------------------------------------------------------------- German and Spanish
    for lang, n in (("de", 1), ("es", 3)):
        add(f"lang-0{n}-{lang}-mods", "menu", page(lang, "mods.png"),
            *((("The menu in German", "Das Menü auf Deutsch", "El menú en alemán"),
               ("The mod library with the German language file.", "Die Mod-Bibliothek mit der deutschen Sprachdatei.",
                "La biblioteca de mods con el archivo de idioma alemán.")) if lang == "de" else
              (("The menu in Spanish", "Das Menü auf Spanisch", "El menú en español"),
               ("The mod library with the Spanish language file.", "Die Mod-Bibliothek mit der spanischen Sprachdatei.",
                "La biblioteca de mods con el archivo de idioma español."))))
        add(f"lang-0{n + 1}-{lang}-vitals", "menu", page(lang, "me_vitals.png"),
            *((("Vitals in German", "Werte auf Deutsch", "Estado en alemán"),
               ("Texts without a translation yet stay English.", "Texte ohne Übersetzung bleiben vorerst englisch.",
                "Los textos aún sin traducir se quedan en inglés.")) if lang == "de" else
              (("Vitals in Spanish", "Werte auf Spanisch", "Estado en español"),
               ("Texts without a translation yet stay English.", "Texte ohne Übersetzung bleiben vorerst englisch.",
                "Los textos aún sin traducir se quedan en inglés."))))
    # ---------------------------------------------------------------- the launch screen
    add("launch-01-home", "menu", lambda: m.launch("home"),
        ("Launch screen", "Startbildschirm", "Pantalla de inicio"),
        ("Before the game starts: set VINCØ up, or skip straight to the menu.",
         "Vor dem Spielstart: VINCØ einrichten oder direkt zum Menü.",
         "Antes de empezar: configura VINCØ o ve directo al menú."))
    add("launch-02-profile", "menu", lambda: m.launch("profile"),
        ("Launch screen: your kind of game", "Startbildschirm: deine Art zu spielen", "Pantalla de inicio: tu forma de jugar"),
        ("Four choices; each proposes a fitting set of mods.", "Vier Möglichkeiten, jede schlägt passende Mods vor.",
         "Cuatro opciones; cada una propone los mods adecuados."))
    add("launch-03-mods", "menu", lambda: m.launch("mods", "en", "sel=2"),
        ("Launch screen: choose your mods", "Startbildschirm: Mods auswählen", "Pantalla de inicio: elige tus mods"),
        ("Tick what you want. The list can be changed in the menu at any time.",
         "Ankreuzen, was du willst. Im Menü lässt sich die Liste jederzeit ändern.",
         "Marca lo que quieras. La lista se puede cambiar en el menú cuando quieras."))
    add("launch-04-tour", "menu", lambda: m.launch("tour", "en", "tour=2"),
        ("Launch screen: the tour", "Startbildschirm: die Tour", "Pantalla de inicio: la guía"),
        ("One page for each mod you switched on: what it does and where to find it.",
         "Eine Seite für jede eingeschaltete Mod: was sie macht und wo sie steht.",
         "Una página por cada mod activado: qué hace y dónde está."))
    add("launch-05-de-profile", "menu", lambda: m.launch("profile", "de"),
        ("Launch screen in German", "Startbildschirm auf Deutsch", "Pantalla de inicio en alemán"),
        ("The setup speaks German.", "Die Einrichtung auf Deutsch.", "La configuración en alemán."))
    add("launch-06-es-profile", "menu", lambda: m.launch("profile", "es"),
        ("Launch screen in Spanish", "Startbildschirm auf Spanisch", "Pantalla de inicio en español"),
        ("The setup speaks Spanish.", "Die Einrichtung auf Spanisch.", "La configuración en español."))
    # ---------------------------------------------------------------- the five studios
    add("studio-01-vehicle-paint", "studio", page("vehicle", "vehicle_04_fitted.png"),
        ("Vehicle studio: paint", "Fahrzeugstudio: Lack", "Estudio de vehículos: pintura"),
        ("Pick a colour, fit it, compare before and after, undo one part or all of them.",
         "Farbe wählen, anbringen, vorher und nachher vergleichen, ein Teil oder alles zurücknehmen.",
         "Elige un color, ponlo, compara antes y después y deshaz una pieza o todo."))
    add("studio-02-vehicle-wheels", "studio", page("vehicle", "vehicle_02_group2.png"),
        ("Vehicle studio: wheels", "Fahrzeugstudio: Räder", "Estudio de vehículos: ruedas"),
        ("Seven groups of parts, from rims and bumpers to the engine.", "Sieben Gruppen von Teilen, von Felgen und Stoßstangen bis zum Motor.",
         "Siete grupos de piezas, de llantas y parachoques al motor."))
    add("studio-03-weapon-parts", "studio", page("weapon", "parts.png"),
        ("Weapon studio: parts", "Waffenstudio: Teile", "Estudio de armas: piezas"),
        ("Every slot of the weapon in your hands, what each part changes, and saved builds.",
         "Jeder Platz der Waffe in deiner Hand, was ein Teil ändert, und gespeicherte Zusammenstellungen.",
         "Cada ranura del arma que llevas, lo que cambia cada pieza y configuraciones guardadas."))
    add("studio-04-character-body", "studio", page("character", "char_02_body_drawing.png"),
        ("Character studio: body", "Figurenstudio: Körper", "Estudio de personajes: cuerpo"),
        ("Sliders for the body and its parts, and looks you can save. The readings are example values.",
         "Regler für den Körper und seine Teile, dazu speicherbare Looks. Die Messwerte sind Beispiele.",
         "Controles para el cuerpo y sus partes y aspectos que puedes guardar. Las lecturas son ejemplos."))
    add("studio-05-wardrobe-search", "studio", page("wardrobe", "wardrobe_3_search.png", (700, 66, 1920, 1006)),
        ("Wardrobe studio: search", "Garderobe: Suche", "Estudio de vestuario: búsqueda"),
        ("Find clothes by name or colour and see every colour a piece comes in.",
         "Kleidung nach Name oder Farbe finden, mit allen Farben, die es davon gibt.",
         "Busca ropa por nombre o color y mira todos los colores de cada prenda."))
    add("studio-06-wardrobe-accessories", "studio", page("wardrobe", "wardrobe_5_accessories.png", (700, 66, 1920, 1006)),
        ("Wardrobe studio: accessories", "Garderobe: Accessoires", "Estudio de vestuario: accesorios"),
        ("Watches, bracelets, earrings and more, each with its colours.", "Uhren, Armbänder, Ohrringe und mehr, jeweils mit ihren Farben.",
         "Relojes, pulseras, pendientes y más, cada uno con sus colores."))
    add("studio-07-inspector-people", "studio", page("inspect", "inspect_01_people.png"),
        ("Inspector: people", "Inspektor: Leute", "Inspector: personas"),
        ("Every model the game has shown you, with picture, name and class.", "Jedes Modell, das dir das Spiel gezeigt hat, mit Bild, Name und Klasse.",
         "Cada modelo que el juego te ha mostrado, con imagen, nombre y clase."))
    add("studio-08-inspector-animals", "studio", page("inspect", "inspect_03_animals_large.png"),
        ("Inspector: animals", "Inspektor: Tiere", "Inspector: animales"),
        ("Large tiles for a closer look.", "Große Kacheln zum genauen Hinsehen.", "Fichas grandes para ver los detalles."))
    add("studio-09-inspector-props", "studio", page("inspect", "inspect_04_props.png"),
        ("Inspector: props", "Inspektor: Objekte", "Inspector: objetos"),
        ("1,796 things from the streets of Leonida, two thirds of them with a picture.",
         "1.796 Dinge von den Straßen Leonidas, zwei Drittel davon mit Bild.",
         "1.796 cosas de las calles de Leonida, dos tercios con imagen."))
    add("studio-10-inspector-search", "studio", page("inspect", "inspect_07_search.png"),
        ("Inspector: search", "Inspektor: Suche", "Inspector: búsqueda"),
        ("Type a word and only what fits stays.", "Ein Wort tippen, und nur was passt, bleibt stehen.",
         "Escribe una palabra y solo queda lo que coincide."))
    # ---------------------------------------------------------------- mods
    add("mod-01-library", "mod", page("library", "lib_01_list.png"),
        ("Mod library", "Mod-Bibliothek", "Biblioteca de mods"),
        ("Every mod in one place: switch it on, open it, set it up. The built-in mods are still in testing.",
         "Alle Mods an einem Ort: einschalten, öffnen, einstellen. Die eingebauten Mods sind noch im Test.",
         "Todos los mods en un sitio: actívalos, ábrelos, ajústalos. Los mods incluidos siguen en pruebas."))
    add("mod-02-overview", "mod", page("library", "lib_04_mod.png"),
        ("A mod's own page", "Die Seite einer Mod", "La página de un mod"),
        ("What the mod does, what it needs and how it works. Here: Taxi fares.",
         "Was die Mod macht, was sie braucht und wie sie funktioniert. Hier: Taxi fares.",
         "Qué hace el mod, qué necesita y cómo funciona. Aquí: Taxi fares."))
    add("mod-03-settings", "mod", page("library", "lib_05_mod_page.png"),
        ("Mod settings", "Einstellungen einer Mod", "Ajustes de un mod"),
        ("Sliders, choices and switches that a Lua mod gets from the menu.", "Regler, Auswahlen und Schalter, die eine Lua-Mod vom Menü bekommt.",
         "Controles, opciones e interruptores que el menú ofrece a un mod Lua."))
    add("mod-04-better-life", "mod", page("library", "lib_08_parts.png"),
        ("Better Life", "Better Life", "Better Life"),
        (f"A bundle of {parts} parts, each with its own switch: needs, injuries, economy, phone, traffic rules and more.",
         f"Ein Bündel aus {parts} Teilen, jeder mit eigenem Schalter: Bedürfnisse, Verletzungen, Wirtschaft, Handy, Verkehrsregeln und mehr.",
         f"Un paquete de {parts} partes, cada una con su interruptor: necesidades, heridas, economía, teléfono, normas de tráfico y más."))
    add("mod-05-better-life-parts", "mod", page("library", "lib_11_single.png"),
        ("Better Life: part by part", "Better Life: Teil für Teil", "Better Life: parte por parte"),
        ("The same list with every part of the bundle as an entry of its own.",
         "Dieselbe Liste, in der jeder Teil des Bündels einzeln steht.",
         "La misma lista con cada parte del paquete por separado."))
    add("mod-06-sets", "mod", page("library", "lib_12_sets.png"),
        ("Mod sets", "Mod-Sets", "Conjuntos de mods"),
        ("Several mods at once, from quiet role-play to chaos, or your own selection.",
         "Mehrere Mods auf einmal, von ruhigem Rollenspiel bis Chaos, oder deine eigene Auswahl.",
         "Varios mods a la vez, del rol tranquilo al caos, o tu propia selección."))
    # ---------------------------------------------------------------- phone
    add("phone-01-apps", "phone", lambda: m.phones(["home", "bank", "invest"]).crop((0, 110, 1920, 930)),
        ("Phone apps: home, bank, invest", "Handy-Apps: Start, Bank, Anlegen", "Apps del teléfono: inicio, banco, inversión"),
        ("VINCØ's own apps beside the game's phone, with example values. In testing.",
         "VINCØs eigene Apps neben dem Handy des Spiels, mit Beispielwerten. Im Test.",
         "Las apps de VINCØ junto al teléfono del juego, con valores de ejemplo. En pruebas."))
    add("phone-02-money", "phone", lambda: m.phones(["bill", "ask", "stock"]).crop((0, 110, 1920, 930)),
        ("Phone apps: loans and shares", "Handy-Apps: Kredit und Aktien", "Apps del teléfono: préstamos y acciones"),
        ("A credit score, a question before every contract, and shares with a price chart.",
         "Kreditwürdigkeit, eine Frage vor jedem Vertrag und Aktien mit Kursverlauf.",
         "Puntuación de crédito, una pregunta antes de cada contrato y acciones con gráfico."))
    add("phone-03-papers", "phone", lambda: m.phones(["papers", "mail"]).crop((250, 110, 1670, 930)),
        ("Phone apps: licences and mail", "Handy-Apps: Papiere und Post", "Apps del teléfono: licencias y correo"),
        ("Your licences and permits, and letters from the offices of Leonida.",
         "Führerschein und Genehmigungen, dazu Post von den Ämtern in Leonida.",
         "Tus licencias y permisos, y cartas de las oficinas de Leonida."))
    # ---------------------------------------------------------------- widgets
    add("widget-01-arrange", "widget", page("skin0", "widgets.png"),
        ("Arrange the widgets", "Widgets anordnen", "Organiza los widgets"),
        ("Drag every widget where you want it; they catch on each other. Example values.",
         "Jedes Widget dahin ziehen, wo du es willst, sie rasten aneinander ein. Beispielwerte.",
         "Arrastra cada widget adonde quieras; se ajustan entre sí. Valores de ejemplo."))
    add("widget-02-skins", "widget", m.skins,
        ("Six widget skins", "Sechs Widget-Skins", "Seis temas de widgets"),
        ("Weather, status and speedometer in every skin, for all widgets or one by one.",
         "Wetter, Status und Tacho in jedem Skin, für alle Widgets oder einzeln.",
         "Clima, estado y velocímetro en cada tema, para todos los widgets o uno a uno."))
    add("widget-03-status-layouts", "widget", m.layouts,
        ("Five status layouts", "Fünf Status-Anordnungen", "Cinco diseños de estado"),
        ("The same values as rows, compact, rings, icons or slim bars.", "Dieselben Werte als Zeilen, kompakt, Ringe, Symbole oder schmale Balken.",
         "Los mismos valores en filas, compactos, anillos, iconos o barras finas."))
    add("widget-04-widget-panel", "widget", page("skin0", "panel.png", (1360, 520, 1920, 1080)),
        ("One widget, set up", "Ein Widget einstellen", "Ajustar un widget"),
        ("Click a widget for its opacity, size and skin.", "Ein Klick auf ein Widget: Deckkraft, Größe und Skin.",
         "Haz clic en un widget: opacidad, tamaño y tema."))
    add("widget-05-notifications", "widget", lambda: m.notes("notes"),
        ("Notifications", "Mitteilungen", "Notificaciones"),
        ("Jobs at the top, warnings in amber, receipts below, a key prompt at the place itself.",
         "Aufträge oben, Warnungen in Bernstein, Quittungen unten, Tastenhinweise direkt am Ort.",
         "Trabajos arriba, avisos en ámbar, confirmaciones abajo y la tecla en el propio lugar."))
    add("widget-06-question", "widget", lambda: m.notes("decide").crop((400, 230, 1520, 780)),
        ("Questions", "Fragen", "Preguntas"),
        ("Big decisions in one clear panel, for mouse or keyboard.", "Große Entscheidungen in einem klaren Fenster, mit Maus oder Tastatur.",
         "Las decisiones importantes en un panel claro, con ratón o teclado."))
    # ---------------------------------------------------------------- real pictures from the game
    run, day, topics = "release-test-2026-12-22_", "release-test-2026-12-24_094856", "release-test-2026-12-24_131954"
    for n, (slug, folder, file, box, titles, captions) in enumerate((
        ("vehicle-front", run + "125526", "223-vehicle-Body.jpg", (0, 0, 1, .938),
         ("In game: the vehicle studio", "Im Spiel: das Fahrzeugstudio", "En el juego: el estudio de vehículos"),
         ("Your own car on the lift, filmed by the game's camera.", "Dein eigenes Auto auf der Bühne, gefilmt von der Kamera des Spiels.",
          "Tu propio coche en el elevador, filmado por la cámara del juego.")),
        ("vehicle-side", run + "125526", "225-vehicle-Interior.jpg", (0, 0, 1, .938),
         ("In game: another view", "Im Spiel: andere Ansicht", "En el juego: otra vista"),
         ("Front, side, rear, wheel, interior or free turning.", "Vorn, Seite, hinten, Rad, Innenraum oder frei drehen.",
          "Frente, lado, detrás, rueda, interior o giro libre.")),
        ("character-body", run + "125526", "211-character-body-fat.jpg", (0, 0, 1, .915),
         ("In game: the character studio", "Im Spiel: das Figurenstudio", "En el juego: el estudio de personajes"),
         ("The sliders change the character while you watch.", "Die Regler verändern die Figur, während du zusiehst.",
          "Los controles cambian al personaje mientras miras.")),
        ("wardrobe", run + "125526", "207-row-Look___Wardrobe_studio.jpg", (0, 0, 1, 1),
         ("In game: the wardrobe", "Im Spiel: die Garderobe", "En el juego: el vestuario"),
         ("What you wear on the left, the catalogue on the right.", "Links, was du trägst, rechts der Katalog.",
          "A la izquierda lo que llevas, a la derecha el catálogo.")),
        ("inspector-live", run + "083501", "021-Inspector_people.jpg", (.265, .055, 1, .935),
         ("In game: the inspector", "Im Spiel: der Inspektor", "En el juego: el inspector"),
         ("LIVE puts a model into the world to look at it. Experimental.", "LIVE stellt ein Modell zum Ansehen in die Welt. Experimentell.",
          "LIVE coloca un modelo en el mundo para verlo. Experimental.")),
        ("spawned-vehicle", run + "125526", "126-row-Garage___Police_and_service_version___SPAWN.jpg", (0, .11, 1, 1),
         ("In game: a service vehicle", "Im Spiel: ein Dienstfahrzeug", "En el juego: un vehículo de servicio"),
         ("The Police Brigade from the garage page, with speedometer, weather and status widgets.",
          "Der Police Brigade von der Garagenseite, dazu Tacho, Wetter- und Status-Widget.",
          "El Police Brigade de la página del garaje, con velocímetro y widgets de clima y de estado.")),
        ("widgets-city", run + "081123", "104-look-View___Skin_for_all_widgets-Game_dark.jpg", (0, .11, 1, 1),
         ("In game: widgets in town", "Im Spiel: Widgets in der Stadt", "En el juego: widgets en la ciudad"),
         ("The skin Game dark in Hamlet.", "Der Skin Game dark in Hamlet.", "El tema Game dark en Hamlet.")),
        ("widgets-driving", topics, "285-topics-driving-cruise.jpg", (0, 0, 1, 1),
         ("In game: on the road", "Im Spiel: unterwegs", "En el juego: en la carretera"),
         ("The street name at the top. Below: the speedometer with speed limit and cruise control.",
          "Oben der Straßenname. Unten der Tacho mit Tempolimit und Tempomat.",
          "Arriba, el nombre de la calle. Abajo, el velocímetro con límite de velocidad y control de crucero.")),
        ("reversing-camera", day, "124-row-View___Reversing_camera_view.jpg", (.245, .05, .87, .90),
         ("In game: reversing camera", "Im Spiel: Rückfahrkamera", "En el juego: cámara de marcha atrás"),
         ("With parking lines for the distance. Experimental.", "Mit Hilfslinien für den Abstand. Experimentell.",
          "Con líneas de aparcamiento para la distancia. Experimental.")),
        ("talk", topics, "245-topics-life-talk-close.jpg", (0, .03, 1, 1),
         ("In game: a talk in the street", "Im Spiel: ein Gespräch auf der Straße", "En el juego: una charla en la calle"),
         ("A stranger asks for food: buy a meal, take their money or say no.", "Jemand bittet um etwas zu essen: eine Mahlzeit spendieren, das Geld abnehmen oder ablehnen.",
          "Alguien te pide comida: invítale, quítale el dinero o di que no.")),
        ("call", run + "125526", "234-panel-call_yes.jpg", (.2, .1, 1, .845),
         ("In game: a friend calls", "Im Spiel: ein Anruf", "En el juego: una llamada"),
         ("Answer with a key or let it pass.", "Mit einer Taste antworten oder verstreichen lassen.", "Responde con una tecla o déjalo pasar.")),
        ("uniform", topics, "232-topics-police-uniform-close.jpg", (0, 0, 1, 1),
         ("In game: a police uniform", "Im Spiel: eine Polizeiuniform", "En el juego: un uniforme de policía"),
         ("Uniforms come from the look page. Here you stand beside a patrol car.",
          "Uniformen gibt es auf der Aussehen-Seite. Hier stehst du neben einem Streifenwagen.",
          "Los uniformes están en la página de aspecto. Aquí estás junto a un coche patrulla.")),
        ("prison-yard", topics, "279-topics-prison-yard-guards.jpg", (0, 0, 1, 1),
         ("In game: research for the prison", "Im Spiel: Vorarbeit für das Gefängnis", "En el juego: preparación de la prisión"),
         ("A test with a guard, inmates and a dog in the yard: work in progress.",
          "Ein Test mit einer Wache, Insassen und Hund im Hof: noch in Arbeit.",
          "Una prueba con una guardia, presos y un perro en el patio: en desarrollo.")),
        # from the showcase part of the release test only; not in the gallery until that has run
        ("menu-open", None, None, None,
         ("In game: the menu", "Im Spiel: das Menü", "En el juego: el menú"),
         ("F4 opens it at any time.", "F4 öffnet es jederzeit.", "F4 lo abre en cualquier momento.")),
        ("mini-bar", None, None, None,
         ("In game: the mini bar", "Im Spiel: die Mini-Leiste", "En el juego: la minibarra"),
         ("Small enough to keep playing.", "Klein genug, um weiterzuspielen.", "Lo bastante pequeña para seguir jugando.")),
        ("mod-library", None, None, None,
         ("In game: the mod library", "Im Spiel: die Mod-Bibliothek", "En el juego: la biblioteca de mods"),
         ("Mods are switched on and off while the game runs.", "Mods werden im laufenden Spiel ein- und ausgeschaltet.",
          "Los mods se activan y desactivan con el juego en marcha.")),
        ("weapon-studio", None, None, None,
         ("In game: weapon workshop", "Im Spiel: Waffenwerkstatt", "En el juego: taller de armas"),
         ("Live view of the weapon in your hands.", "Live-Ansicht der Waffe in deinen Händen.", "Vista en vivo del arma que llevas.")),
        ("arrange", day, "414-showcase-arrange.jpg", (.24, 0, 1, 1),
         ("In game: arranging widgets", "Im Spiel: Widgets anordnen", "En el juego: colocar los widgets"),
         ("Drag each widget where you want it.", "Jedes Widget dorthin ziehen, wo du es haben willst.", "Arrastra cada widget adonde quieras.")),
        ("arrest", day, "315-ownarrest-door.jpg", (.08, .17, .66, .78),
         ("In game: your own arrest", "Im Spiel: deine eigene Festnahme", "En el juego: tu propia detención"),
         ("Give yourself up: an officer cuffs you and walks you to the car, and it takes you to the station. Off at first.",
          "Gib auf: Ein Officer legt dir Handschellen an, führt dich zum Auto, und es bringt dich zur Wache. Anfangs aus.",
          "Entrégate: un agente te esposa, te acompaña al coche y te llevan a la comisaría. Desactivado al principio.")),
        ("evening", day, "413-showcase-evening.jpg", (0, .36, 1, 1),
         ("In game: evening", "Im Spiel: Abend", "En el juego: atardecer"),
         ("The skin Pulse at sunset.", "Der Skin Pulse bei Sonnenuntergang.", "El tema Pulse al atardecer.")),
        ("vehicle-wheel", None, None, None,
         ("In game: wheels", "Im Spiel: Räder", "En el juego: ruedas"),
         ("The studio camera moves to the part you choose.", "Die Studiokamera fährt zu dem Teil, das du wählst.",
          "La cámara del estudio va a la pieza que eliges.")),
        ("arrest-question", day, "318-ownarrest-question.jpg", (.13, .1, .87, .95),
         ("In game: fine or sentence", "Im Spiel: Bußgeld oder Haft", "En el juego: multa o condena"),
         ("At the station you decide: pay the fine or serve a short sentence.", "Auf der Wache entscheidest du: Bußgeld zahlen oder eine kurze Haft antreten.",
          "En la comisaría decides: pagar la multa o cumplir una condena corta.")),
        ("pause-menu", day, "escmenu-01-home.jpg", (0, .08, 1, 1),
         ("In game: the VINCØ pause menu", "Im Spiel: das VINCØ-Pausenmenü", "En el juego: el menú de pausa VINCØ"),
         ("A page over the game's own pause menu. In testing, off at first.", "Eine Seite über dem Pausenmenü des Spiels. Im Test, anfangs aus.",
          "Una página sobre el menú de pausa del juego. En pruebas, desactivada al principio.")),
        ("pause-settings", day, "escmenu-10-the_game_changed.jpg", (0, .08, 1, 1),
         ("In game: the game's settings", "Im Spiel: die Einstellungen des Spiels", "En el juego: los ajustes del juego"),
         ("19 settings of the game and the most used ones of VINCØ in one place.", "19 Einstellungen des Spiels und die wichtigsten von VINCØ an einem Ort.",
          "19 ajustes del juego y los más usados de VINCØ en un solo lugar.")),
        ("traffic-stop", topics, "237-topics-police-stop-at-the-window.jpg", (0, 0, 1, .9),
         ("In game: a traffic stop", "Im Spiel: eine Verkehrskontrolle", "En el juego: un control policial"),
         ("An officer stands at your window. Part of the mod Better Life, in testing.", "Ein Polizist steht an deinem Fenster. Teil der Mod Better Life, im Test.",
          "Un agente está junto a tu ventanilla. Parte del mod Better Life, en pruebas.")),
        ("ambulance", topics, "194-rescue-paramedics.jpg", (0, .235, .392, .78),
         ("In game: the ambulance crew", "Im Spiel: der Rettungsdienst", "En el juego: la ambulancia"),
         ("A paramedic looks after you. Part of the mod Better Life, in testing.", "Eine Sanitäterin kümmert sich um dich. Teil der Mod Better Life, im Test.",
          "Una sanitaria te atiende. Parte del mod Better Life, en pruebas.")),
        ("partner", topics, "241-topics-companions-partner-front.jpg", (0, 0, 1, .9),
         ("In game: a partner", "Im Spiel: eine Partnerin", "En el juego: una compañera"),
         ("The mod Partner: somebody at your side. In testing.", "Die Mod Partner: jemand an deiner Seite. Im Test.", "El mod Partner: alguien a tu lado. En pruebas.")),
        ("crew", topics, "243-topics-companions-crew-front.jpg", (.1, .05, .95, .9),
         ("In game: your crew", "Im Spiel: deine Crew", "En el juego: tu equipo"),
         ("The mod Crew: a group of your own. In testing.", "Die Mod Crew: eine eigene Gruppe. Im Test.", "El mod Crew: un grupo propio. En pruebas.")),
        ("route-arrows", topics, "259-topics-driving-arrows-two.jpg", (0, 0, 1, 1),
         ("In game: arrows on the road", "Im Spiel: Pfeile auf der Straße", "En el juego: flechas en la calle"),
         ("They show where your route turns. Part of the mod Better Life, in testing.", "Sie zeigen, wo deine Route abbiegt. Teil der Mod Better Life, im Test.",
          "Muestran dónde gira tu ruta. Parte del mod Better Life, en pruebas.")),
        ("map-names", topics, "266-topics-map-en-city.jpg", (.05, .40, .53, .93),
         ("In game: names on the map", "Im Spiel: Namen auf der Karte", "En el juego: nombres en el mapa"),
         ("Streets, roads and districts by name on the game's own map.", "Straßen und Stadtteile mit Namen auf der Karte des Spiels.",
          "Calles, carreteras y barrios con su nombre en el mapa del juego.")),
    ), 1):
        add(f"game-{n:02d}-{slug}", "game", lambda s=slug, d=folder, f=file, b=box: m.game(s, d, f, b), titles, captions)
    return t


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--library-data", type=pathlib.Path, help="mods folder whose model lists fill the libraries")
    ap.add_argument("--game-lists", type=pathlib.Path, help="game-lists.tsv of a release test: the studios show the lists of the real game")
    ap.add_argument("--game-shots", type=pathlib.Path, nargs="+", help="folders with the release-test-* folders of the game")
    ap.add_argument("--build", type=pathlib.Path, default=ROOT / "build", help="the build folder (default: build)")
    ap.add_argument("--renderer", type=pathlib.Path, help="another pagerender.exe, with the preview programs beside it")
    ap.add_argument("--work", type=pathlib.Path, help="folder for the raw pictures, kept afterwards (default: a temporary one)")
    ap.add_argument("--out", type=pathlib.Path, help="where the pictures and index.tsv go (default: docs/gallery-1.0)")
    ap.add_argument("--reuse", action="store_true", help="take the raw pictures that are already in --work")
    args = ap.parse_args()
    args.build = args.build.resolve()
    if args.renderer:
        args.renderer = args.renderer.resolve()
    if args.reuse and not args.work:
        ap.error("--reuse needs --work")
    if args.game_lists and not args.game_lists.is_file():
        ap.error(f"--game-lists: {args.game_lists} is not there")
    if args.out:
        global OUT
        OUT = args.out.resolve()
    OUT.mkdir(parents=True, exist_ok=True)
    if not args.game_lists:
        print("The studios show made-up lists of clothes, parts and uniforms. --game-lists takes those of the game (release test, game-lists.tsv).")
    work = args.work.resolve() / "make_gallery" if args.work else pathlib.Path(tempfile.mkdtemp(prefix="vinco-gallery-"))
    try:
        make(args, work)
    finally:
        for run in (work / "run").glob("*"):  # normally gone already
            unlink_pages(run)
        if not args.work:
            shutil.rmtree(work, ignore_errors=True)


def make(args, work):
    m = Maker(args, work)
    if not m.renderer.is_file():
        sys.exit(f"build first: {m.renderer} is missing (target pagerender)")
    todo = list(m.jobs)
    if args.reuse:
        todo = [n for n in todo if not (work / "raw" / n / "render.log").is_file()]
    for n in todo:
        unlink_pages(work / "run" / n)
        for old in (work / "run" / n, work / "raw" / n):
            if old.exists():
                shutil.rmtree(old)
    if todo:
        work.mkdir(parents=True, exist_ok=True)
        m.backdrop()
        if args.game_lists:
            m.lists = m.english_lists()
        print(f"{len(todo)} walks through the menu")
        with concurrent.futures.ThreadPoolExecutor(min(4, max(2, (os.cpu_count() or 4) // 2))) as pool:
            list(pool.map(m.render, todo))
    rows = []
    for name, kind, source, titles, captions in pictures(m):
        try:
            im = source()
        except (OSError, subprocess.CalledProcessError) as error:
            im = None
            m.bad.append(f"{name}: {error.__class__.__name__}")
        if im is not None:
            m.save(name, im)
        elif not (OUT / f"{name}.webp").is_file():
            if kind != "game":
                m.bad.append(f"{name}: no picture")
            continue
        row = [f"{name}.webp", f"thumb-{name}.webp", kind, *titles, *captions]
        if len(row) != len(COLUMNS) or any("\t" in c or "\n" in c for c in row):
            m.bad.append(f"{name}: its texts do not fit the table")
        rows.append(row)
    m.index(rows)
    size = sum(f.stat().st_size for f in OUT.glob("*.webp")) / 1e6
    print(f"make_gallery: {len(rows)} pictures, {size:.1f} MB in {OUT.as_posix()}")
    for line in m.bad:
        print("PROBLEM", line)
    if m.bad:
        sys.exit(1)


if __name__ == "__main__":
    main()
