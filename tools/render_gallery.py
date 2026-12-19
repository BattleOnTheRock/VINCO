"""Renders every menu page offline and writes the README gallery.

1. Prepares build/pagerender/run: the installed menu files from package/bin (without the real ViceHook.dll), the
   picture atlas (a junction to package/bin/thumbs) and, with --library-data, the libraries' model lists
   (ViceHook_Catalog.tsv, ViceHook_ModelTraits.tsv and ViceHook_Candidates.tsv only: never settings, saved positions
   or user names).
2. Runs build/pagerender/Release/pagerender.exe (tests/pagerender_hook.cpp): the real ViceMenu.asi without the game.
3. Names each picture after its page (the group table in menu/menu.cpp), saves it as WebP in docs/gallery/ and
   writes the gallery between the <!-- gallery:start --> and <!-- gallery:end --> markers of README.md.

Usage: python -P -E tools/render_gallery.py [--library-data <mods folder>]
(needs Pillow; build first. -P -E instead of -I so a Pillow installed with "pip install --user" is found.)
"""
import argparse
import pathlib
import re
import shutil
import subprocess
import sys

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
LIBRARY_FILES = ["ViceHook_Catalog.tsv", "ViceHook_ModelTraits.tsv", "ViceHook_Candidates.tsv"]
WIDTH = 1600  # gallery pictures: 1600 x 900 WebP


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


def prepare(run, library_data):
    if run.exists():
        subprocess.run(["cmd", "/c", "rmdir", str(run / "thumbs")], capture_output=True)
        shutil.rmtree(run)
    run.mkdir(parents=True)
    bin_dir = ROOT / "package" / "bin"
    for f in bin_dir.iterdir():
        if f.is_file() and f.name != "ViceHook.dll":
            shutil.copy2(f, run / f.name)
    subprocess.run(["cmd", "/c", "mklink", "/J", str(run / "thumbs"), str(bin_dir / "thumbs")], check=True,
                   capture_output=True)
    if library_data:
        for name in LIBRARY_FILES:
            if (library_data / name).is_file():
                shutil.copy2(library_data / name, run / name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--library-data", type=pathlib.Path, help="mods folder whose model lists fill the libraries")
    args = ap.parse_args()
    exe = ROOT / "build" / "pagerender" / "Release" / "pagerender.exe"
    if not exe.is_file():
        sys.exit("build first: tools/build-windows.ps1 (target pagerender)")
    run, out = ROOT / "build" / "pagerender" / "run", ROOT / "build" / "pagerender" / "out"
    prepare(run, args.library_data)
    if out.exists():
        shutil.rmtree(out)
    result = subprocess.run([str(exe), str(run), str(out)])
    if result.returncode != 0:
        sys.exit(f"pagerender failed ({result.returncode}): see {out / 'render.log'}")

    groups, pages, labels = menu_tables()
    texts = {}
    for line in (out / "pages.tsv").read_text(encoding="utf-8-sig").splitlines():
        cells = line.split("\t")
        texts[cells[0]] = {t.upper() for t in cells[1:]}
    gallery = ROOT / "docs" / "gallery"
    if gallery.exists():
        shutil.rmtree(gallery)
    gallery.mkdir(parents=True)
    sections = []
    for g, (group, ids) in enumerate(zip(groups, pages), start=1):
        shots = []
        for p, page_id in enumerate(ids, start=1):
            label = labels.get(page_id, page_id)
            for suffix, caption in (("", label), ("_ws", label + " – workspace")):
                png = out / f"page_{g:02d}_{p:02d}{suffix}.png"
                if not png.is_file():
                    continue
                if len(ids) > 1 and label.upper() not in texts.get(png.name, set()):
                    sys.exit(f"{png.name} does not show the tab '{label}': page order changed?")
                slug = re.sub(r"[^a-z0-9]+", "-", f"{group} {label}{' workspace' if suffix else ''}".lower()).strip("-")
                target = gallery / f"{g:02d}-{p:02d}-{slug}.webp"
                img = Image.open(png).convert("RGB")
                img.resize((WIDTH, WIDTH * img.height // img.width), Image.LANCZOS).save(target, "WEBP", quality=82,
                                                                                         method=6)
                shots.append((caption, target.relative_to(ROOT).as_posix()))
        if not shots:
            continue
        width = "100%" if len(shots) == 1 else "50%"
        cells = [f'<td align="center" width="{width}"><a href="{path}"><img src="{path}" alt="{group} › {cap}"></a>'
                 f"<br><sub>{group} › {cap}</sub></td>" for cap, path in shots]
        rows = ["<tr>" + "".join(cells[i:i + 2]) + "</tr>" for i in range(0, len(cells), 2)]
        open_attr = " open" if g == 1 else ""
        sections.append(f"<details{open_attr}>\n<summary><b>{group}</b> – {len(shots)} "
                        f"{'picture' if len(shots) == 1 else 'pictures'}</summary>\n\n<table>\n"
                        + "\n".join(rows) + "\n</table>\n\n</details>")
    readme = ROOT / "README.md"
    text = readme.read_text(encoding="utf-8")
    begin, end = "<!-- gallery:start -->", "<!-- gallery:end -->"
    if begin not in text or end not in text:
        sys.exit("README.md has no gallery markers")
    total = sum(1 for _ in gallery.glob("*.webp"))
    body = "\n\n".join(sections)
    text = text[:text.index(begin) + len(begin)] + "\n" + body + "\n" + text[text.index(end):]
    readme.write_text(text, encoding="utf-8", newline="\n")
    size = sum(f.stat().st_size for f in gallery.glob("*.webp")) / 1e6
    print(f"render_gallery: {total} pictures, {size:.1f} MB in docs/gallery, README gallery updated")


if __name__ == "__main__":
    main()
