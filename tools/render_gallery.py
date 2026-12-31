"""Writes the gallery pages from the picture list, and renders every menu page offline.

--pages: reads docs/gallery-1.0/index.tsv (file, thumb, kind, titles and captions in three languages) and writes
   docs/GALLERY.md, docs/GALLERY.de.md and docs/GALLERY.es.md (all pictures) and the short gallery between the
   <!-- gallery:start --> and <!-- gallery:end --> markers of the three main pages. A picture that is listed but missing,
   or there but not listed, stops it. With --check nothing is written: exit 1 when a page is not current.

Without --pages:
1. Prepares an installation in build/pagerender/run (mods/VINCO and mods/scripts): the menu's files from package/bin/VINCO, the Lua mods,
   the picture atlas (a junction to package/bin/VINCO/thumbs) and, with --library-data, the libraries' model lists
   (VINCO_Catalog.tsv, VINCO_ModelTraits.tsv and VINCO_Candidates.tsv only: never settings, saved positions
   or user names).
2. Runs build/pagerender/Release/pagerender.exe (tests/pagerender_hook.cpp): the real VINCO.asi without the game, in English, with somebody
   who plays, because the Lua mods load only then. No mods in the menu: it stops.
3. Names each picture after its page (the group table in menu/menu.cpp, the views of the mod library below) and saves it as WebP in
   build/pagerender/pictures (--out: somewhere else). A page that is missing, or that is not the one it should be, stops it.
   docs/gallery and docs/gallery-0.4 are the galleries of older versions: they are never touched.

Usage: python -I tools/render_gallery.py --pages [--check]
       python -P -E tools/render_gallery.py [--library-data <mods folder>] [--build <build folder>] [--out <folder>]
(the second form needs Pillow; build first. -P -E instead of -I so a Pillow installed with "pip install --user" is found.)
"""
import argparse
import csv
import html
import os
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from shared import install_menu, renderer_said, unlink_pages  # noqa: E402
LIBRARY_FILES = ["VINCO_Catalog.tsv", "VINCO_ModelTraits.tsv", "VINCO_Candidates.tsv"]
WIDTH = 1600  # gallery pictures: 1600 x 900 WebP
LIBRARY, SCREENS = "Library", ["Order of loading", "Profiles", "Made for other loaders", "Check and tools"]  # MODS while SETTINGS > Menu > Mod library is on New (menu/mod_library.inc)
LAST_LEFT, SEARCH = "Classic view of this page", "Search mods"
HEADINGS = {"Spawn": "People & animals"}  # tabs whose page has another heading

GALLERY = ROOT / "docs" / "gallery-1.0"
MAIN_PAGES = {"en": "README.md", "de": "docs/README.de.md", "es": "docs/README.es.md"}
GALLERY_PAGES = {"en": "docs/GALLERY.md", "de": "docs/GALLERY.de.md", "es": "docs/GALLERY.es.md"}
# The pictures on the main pages: file names without number and ending, and how many stand in a row. Everything else is on the gallery pages.
BEST_GAME = (["game-vehicle-front", "game-wardrobe", "game-spawned-vehicle",
              "game-widgets-driving", "game-talk", "game-call"], 2)
BEST_RENDERED = (["mod-library", "menu-vehicle-hangar", "launch-profile",
                  "studio-weapon-parts", "studio-inspector-people", "phone-apps"], 3)
# Sections of the gallery pages by the first word of the file name.
SECTIONS = ["game", "mod", "studio", "menu", "widget", "phone", "launch", "lang"]
TEXT = {
    "en": {"title": "Gallery", "langs": "**English** · [Deutsch](GALLERY.de.md) · [Español](GALLERY.es.md)",
           "intro": "All {n} pictures of VINCØ 1.0.0. Click a picture to see it large.",
           "how": "| Kind | How it was made |\n|---|---|\n| **In the game** ({g}) | real pictures from the game, some of them "
                  "cropped |\n| **Rendered** ({r}) | the real menu, drawn without the game, partly with example values. No game "
                  "scene is imitated |",
           "back": "[Back to the main page](../README.md) · [Older galleries](../README.md#older-galleries)",
           "note": "A picture shows that something is drawn. It does not say that it is confirmed: see "
                   "[FEATURES.md](FEATURES.md) and [MODS.md](MODS.md).",
           "game": "In the game", "mod": "Mods", "studio": "Studios", "menu": "The menu page by page", "widget": "Widgets and "
           "messages", "phone": "Apps on the phone", "launch": "Launch screen", "lang": "German and Spanish",
           "real": "real pictures", "drawn": "rendered without the game",
           "best_game": "Real pictures from the game", "best_rendered": "Rendered from the menu, without the game",
           "all": "All {n} pictures of this version"},
    "de": {"title": "Galerie", "langs": "[English](GALLERY.md) · **Deutsch** · [Español](GALLERY.es.md)",
           "intro": "Alle {n} Bilder von VINCØ 1.0.0. Ein Klick zeigt das Bild groß.",
           "how": "| Art | Wie es entstanden ist |\n|---|---|\n| **Im Spiel** ({g}) | echte Bilder aus dem Spiel, zum Teil "
                  "zugeschnitten |\n| **Gerendert** ({r}) | das echte Menü, ohne das Spiel gezeichnet, zum Teil mit "
                  "Beispielwerten. Keine Spielszene ist nachgestellt |",
           "back": "[Zurück zur Hauptseite](README.de.md) · [Ältere Galerien](README.de.md#ältere-galerien)",
           "note": "Ein Bild zeigt, dass etwas gezeichnet wird. Es heißt nicht, dass es bestätigt ist: siehe "
                   "[FEATURES.md](FEATURES.md) und [MODS.md](MODS.md) (beide auf Englisch).",
           "game": "Im Spiel", "mod": "Mods", "studio": "Studios", "menu": "Das Menü Seite für Seite", "widget": "Widgets und "
           "Mitteilungen", "phone": "Apps auf dem Handy", "launch": "Startbildschirm", "lang": "Deutsch und Spanisch",
           "real": "echte Bilder", "drawn": "ohne das Spiel gerendert",
           "best_game": "Echte Bilder aus dem Spiel", "best_rendered": "Aus dem Menü gerendert, ohne das Spiel",
           "all": "Alle {n} Bilder dieser Version"},
    "es": {"title": "Galería", "langs": "[English](GALLERY.md) · [Deutsch](GALLERY.de.md) · **Español**",
           "intro": "Las {n} imágenes de VINCØ 1.0.0. Haz clic en una para verla en grande.",
           "how": "| Tipo | Cómo se hizo |\n|---|---|\n| **En el juego** ({g}) | imágenes reales del juego, algunas "
                  "recortadas |\n| **Generadas** ({r}) | el menú real, dibujado sin el juego, en parte con valores de ejemplo. "
                  "No se imita ninguna escena del juego |",
           "back": "[Volver a la página principal](README.es.md) · [Galerías anteriores](README.es.md#galerías-anteriores)",
           "note": "Una imagen muestra que algo se dibuja. No significa que esté confirmado: mira "
                   "[FEATURES.md](FEATURES.md) y [MODS.md](MODS.md) (ambos en inglés).",
           "game": "En el juego", "mod": "Mods", "studio": "Estudios", "menu": "El menú página a página", "widget": "Widgets y "
           "avisos", "phone": "Aplicaciones del teléfono", "launch": "Pantalla de inicio", "lang": "Alemán y español",
           "real": "imágenes reales", "drawn": "generadas sin el juego",
           "best_game": "Imágenes reales del juego", "best_rendered": "Generadas con el menú, sin el juego",
           "all": "Las {n} imágenes de esta versión"},
}


def short_name(file):
    return re.sub(r"^([a-z]+)-\d+-(.+)\.webp$", r"\1-\2", file)


def picture_list():
    with (GALLERY / "index.tsv").open(encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))
    if not rows:
        sys.exit("render_gallery: docs/gallery-1.0/index.tsv is empty")
    named = [r[k] for r in rows for k in ("file", "thumb")]
    there = {p.name for p in GALLERY.glob("*.webp")}
    problems = [f"listed but missing: {n}" for n in named if n not in there]
    problems += [f"there but not listed: {n}" for n in sorted(there - set(named))]
    problems += [f"named twice: {n}" for n in sorted({n for n in named if named.count(n) > 1})]
    problems += [f"{r['file']}: no {k}" for r in rows for k, v in r.items() if not (v or "").strip()]
    problems += [f"{r['file']}: no section for it" for r in rows if r["file"].split("-")[0] not in SECTIONS]
    problems += [f"not in the list: {n}" for n in BEST_GAME[0] + BEST_RENDERED[0]
                 if n not in {short_name(r["file"]) for r in rows}]
    problems += [f"{r['file']}: only pictures of the kind 'game' are called real" for r in rows
                 if (r["kind"] == "game") != r["file"].startswith("game-")]
    if problems:
        sys.exit("render_gallery: " + "\n  ".join(problems))
    return rows


def table(rows, lang, folder, columns, captions):
    cells = []
    for r in rows:
        title, caption = html.escape(r[f"title_{lang}"]), html.escape(r[f"caption_{lang}"], quote=False)
        text = f"<b>{title}</b>" + (f"<br><sub>{caption}</sub>" if captions else "")
        cells.append(f'<td align="center" valign="top" width="{100 // columns}%"><a href="{folder}{r["file"]}">'
                     f'<img src="{folder}{r["thumb"]}" alt="{title}"></a><br>{text}</td>')
    lines = ["<tr>" + "".join(cells[i:i + columns]) + "</tr>" for i in range(0, len(cells), columns)]
    return "<table>\n" + "\n".join(lines) + "\n</table>"


def gallery_pages(check):
    rows = picture_list()
    by_name = {short_name(r["file"]): r for r in rows}
    real = sum(1 for r in rows if r["kind"] == "game")
    stale = []

    def put(name, text):
        path = ROOT / name
        if path.is_file() and path.read_text(encoding="utf-8") == text:
            return
        stale.append(name)
        if not check:
            path.write_text(text, encoding="utf-8", newline="\n")

    for lang, t in TEXT.items():
        parts = [f"# {t['title']}", t["langs"], t["intro"].format(n=len(rows)), t["how"].format(g=real, r=len(rows) - real),
                 t["note"], t["back"]]
        for section in SECTIONS:
            some = [r for r in rows if r["file"].split("-")[0] == section]
            if some:
                parts += [f"## {t[section]}", f"*{t['real'] if section == 'game' else t['drawn']}*",
                          table(some, lang, "gallery-1.0/", 2, True)]
        put(GALLERY_PAGES[lang], "\n\n".join(parts) + "\n")

        folder = "docs/gallery-1.0/" if lang == "en" else "gallery-1.0/"
        page = GALLERY_PAGES[lang] if lang == "en" else pathlib.PurePosixPath(GALLERY_PAGES[lang]).name
        short = []
        for key, (names, columns) in (("best_game", BEST_GAME), ("best_rendered", BEST_RENDERED)):
            short += [f"**{t[key]}**", table([by_name[n] for n in names], lang, folder, columns, columns == 2)]
        short.append(f"**[{t['all'].format(n=len(rows))}]({page})**")
        text = (ROOT / MAIN_PAGES[lang]).read_text(encoding="utf-8")
        begin, end = "<!-- gallery:start -->", "<!-- gallery:end -->"
        if text.count(begin) != 1 or text.count(end) != 1:
            sys.exit(f"render_gallery: {MAIN_PAGES[lang]} has no gallery markers")
        put(MAIN_PAGES[lang], text[:text.index(begin) + len(begin)] + "\n" + "\n\n".join(short) + "\n" + text[text.index(end):])
    if check and stale:
        sys.exit("render_gallery: not current: " + ", ".join(stale) + " (run tools/render_gallery.py --pages)")
    print(f"render_gallery: {len(rows)} pictures ({real} from the game), "
          + ("all pages current" if check else f"{len(stale)} pages written"))


def menu_tables():
    src = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
    start = src.index("vhhub::Groups g_groups{")
    block = src[start:src.index("{0, 0, 0", start)]
    groups = re.findall(r'"([A-Z]+)"', block.split("\n")[1])
    pages = [re.findall(r"\w+", g) for g in re.findall(r"\{([A-Z_, ]+)\}", block)]
    body = src[src.index("const char* pageTabLabel"):]
    labels = dict(re.findall(r'case (\w+): return "([^"]*)";', body[:body.index("default:")]))
    # Menu redesign (2026-12-19): the tabs are named in menu/redesign_layout.inc and redesign_view.inc (MODS > Built-in).
    for name in ("redesign_layout.inc", "redesign_view.inc"):
        layout = (ROOT / "menu" / name).read_text(encoding="utf-8")
        labels.update(re.findall(r'(?:RD_TAB|rdTabBegin)\((\w+_P), "[A-Z]+", "([^"]*)"', layout))
    return groups, pages, labels


def prepare(run, library_data, asi):
    if run.exists():
        unlink_pages(run)
        shutil.rmtree(run)
    files = [library_data / name for name in LIBRARY_FILES] if library_data else []
    menu = install_menu(run, ROOT, asi, [f for f in files if f.is_file()])
    (menu / "VINCO_Theme.ini").write_text("look=1\nlooks=3\n")  # what is read here from the texts of a page is their order in the look Studio
    (menu / "VINCO_Launch.ini").write_text("lang=en\nshow=0\nsetup=1\n")
    return menu


def heading(texts):
    """The heading of a page, from its texts in the order they are drawn."""
    return texts[texts.index("CLOSE MENU") + 1] if "CLOSE MENU" in texts[:-1] else ""


def shown(texts):
    """What the middle of the mod library shows: the text after the last button of its left side, the search field of a list or the heading of a screen."""
    return texts[texts.index(LAST_LEFT) + 1] if LAST_LEFT in texts[:-1] else ""


def library_views(texts):
    """The views NUM 9 goes through on MODS, from the texts of the first: all mods, each category that has some, then the screens.
    [(name, how many mods the view lists, None for a screen)]"""
    if not shown(texts).startswith(SEARCH) or "Categories" not in texts or "As one mod" not in texts:
        return []
    at = texts.index("Categories") + 1
    names = texts[at:texts.index("As one mod", at)]
    counts = [int(n.replace(",", "")) if n.replace(",", "").isdigit() else 0 for n in names[1::2]]
    return [(LIBRARY, counts[0])] + [(n, c) for n, c in zip(names[2::2], counts[1:])] + [(n, None) for n in SCREENS]


def shows_view(texts, name, mods):
    """Whether a page of the mod library shows this view: a screen has its name as heading, a list says how many."""
    if mods is None:
        return shown(texts) == name
    return shown(texts).startswith(SEARCH) and mods > 0 and f"{mods} mod{'s' * (mods != 1)}" in texts


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--library-data", type=pathlib.Path, help="mods folder whose model lists fill the libraries")
    ap.add_argument("--build", type=pathlib.Path, default=ROOT / "build", help="the build folder (default: build)")
    ap.add_argument("--out", type=pathlib.Path, help="a new folder for the pictures (default: pagerender/pictures in the build folder)")
    ap.add_argument("--pages", action="store_true", help="write the gallery pages from docs/gallery-1.0/index.tsv")
    ap.add_argument("--check", action="store_true", help="with --pages: change nothing, exit 1 when a page is not current")
    args = ap.parse_args()
    if args.check and not args.pages:
        ap.error("--check needs --pages")
    if args.pages:
        return gallery_pages(args.check)
    from PIL import Image  # only the rendering needs Pillow
    build = args.build.resolve()
    exe, asi = build / "pagerender" / "Release" / "pagerender.exe", build / "Release" / "VINCO.asi"
    for need in (exe, asi):
        if not need.is_file():
            sys.exit(f"build first: tools/build-windows.ps1 (missing: {need})")
    run, out, gallery = (build / "pagerender" / name for name in ("run", "out", "pictures"))
    if args.out:
        gallery = args.out.resolve()
        if gallery.exists() and any(gallery.iterdir()):
            sys.exit(f"--out: {gallery} is not empty")
    menu = prepare(run, args.library_data, asi)
    if out.exists():
        shutil.rmtree(out)
    try:
        result = subprocess.run([str(exe), str(menu), str(out)], env={**os.environ, "VH_RENDER_GAME": "1"})
    finally:
        unlink_pages(run)
    if result.returncode != 0:
        sys.exit(f"pagerender failed ({result.returncode}): see {out / 'render.log'}")
    faults, _ = renderer_said((out / "render.log").read_text(encoding="utf-8", errors="replace"))
    if faults:
        sys.exit(f"render_gallery: {', '.join(faults)}: see {out / 'render.log'}")

    groups, pages, labels = menu_tables()
    texts = {}
    for line in (out / "pages.tsv").read_text(encoding="utf-8-sig").splitlines():
        name, *cells = line.split("\t")
        texts[name] = cells
    if not args.out and gallery.exists():
        shutil.rmtree(gallery)
    gallery.mkdir(parents=True, exist_ok=True)
    left = {p.name for p in out.glob("page_*.png")}
    for g, (group, ids) in enumerate(zip(groups, pages), start=1):
        views = library_views(texts.get(f"page_{g:02d}_01.png", [])) if group == "MODS" else []
        if group == "MODS" and not (views and views[0][1]):
            sys.exit("render_gallery: MODS shows no mod library with mods in it")
        if views:
            views_of_mods, mods_pages = views, f"page_{g:02d}_"
        extra = ["Mod tests"] if group == "SETTINGS" and (out / f"page_{g:02d}_{len(ids) + 1:02d}.png").is_file() else []  # vhrt::showTab: always there, beside the tabs of the list
        for p, label in enumerate([v[0] for v in views] or [labels.get(i, i) for i in ids] + extra, start=1):
            for suffix in ("", "_ws"):
                png = out / f"page_{g:02d}_{p:02d}{suffix}.png"
                if not png.is_file():
                    if suffix:
                        continue
                    sys.exit(f"{png.name}, the tab '{label}' of {group}, was not rendered")
                left.discard(png.name)
                cells = texts.get(png.name, [])
                if not (shows_view(cells, *views[p - 1]) if views else heading(cells) == HEADINGS.get(label, label)):
                    sys.exit(f"{png.name} does not show the tab '{label}' of {group}: page order changed?")
                slug = re.sub(r"[^a-z0-9]+", "-", f"{group} {label}{' workspace' if suffix else ''}".lower()).strip("-")
                target = gallery / f"{g:02d}-{p:02d}-{slug}.webp"
                img = Image.open(png).convert("RGB")
                img.resize((WIDTH, WIDTH * img.height // img.width), Image.LANCZOS).save(target, "WEBP", quality=82,
                                                                                         method=6)
    for name in [n for n in left if n.startswith(mods_pages)]:  # the renderer goes on until a page repeats, and the first one can come back with another mod chosen
        if shows_view(texts[name], *views_of_mods[0]):
            left.discard(name)
    if left:
        sys.exit(f"render_gallery: pages no tab of menu/menu.cpp belongs to: {', '.join(sorted(left))}")
    total = sum(1 for _ in gallery.glob("*.webp"))
    size = sum(f.stat().st_size for f in gallery.glob("*.webp")) / 1e6
    print(f"render_gallery: {total} pictures, {size:.1f} MB in {gallery.as_posix()}")


if __name__ == "__main__":
    main()
