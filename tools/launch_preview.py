"""Turns what a preview program draws into a picture of 1920 x 1080, without the game (needs Pillow).

    launch_preview.exe home 1 lang/de.txt | python tools/launch_preview.py out.png [background picture or -] [3440x1440]

The programs (launch_preview, notes_preview, phone_preview) print one JSON object a line; tools/preview_records.h writes them and
describes the fields. Texts are set as the overlay sets them: Segoe UI Semibold, `y` is the top of the line, and the font itself says how
far below it the letters stand.
"""
import functools
import json
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFont

FONT = "C:/Windows/Fonts/seguisb.ttf"
SIZE = 1920, 1080
FINE = 2  # drawn this many times larger and made small again: smooth edges
BEFORE = {"left": 0, "centre": 0.5, "right": 1}  # how much of a text's width lies before its x


def records(text):
    """The records in the output of a preview program."""
    return [json.loads(line) for line in text.split("\n") if line.strip()]


def shifted(record, x):
    """The same thing, this much further to the right."""
    if "points" in record:
        return {**record, "points": [[left + x, top] for left, top in record["points"]]}
    return {**record, "x": record["x"] + x}


@functools.lru_cache(maxsize=None)
def font(size):
    return ImageFont.truetype(FONT, size)


@functools.lru_cache(maxsize=None)
def ascent():
    """From the top of a line to the line the letters stand on, for a size of 1."""
    return font(2048).getmetrics()[0] / 2048  # 2048: the font's own units, so nothing is rounded


def colour(rgba):
    return tuple(rgba.to_bytes(4, "big"))


class Sheet:
    """The picture in work, FINE times larger than it comes out. One function for each kind of record; places are parts of the screen."""

    def __init__(self, back):
        self.back = back
        self.image = Image.new("RGB", (SIZE[0] * FINE, SIZE[1] * FINE))
        self.pen = ImageDraw.Draw(self.image, "RGBA")  # mixes a colour that lets something through with what is there

    @staticmethod
    def pixels(r):
        """Left, top, right and bottom of a record in whole pixels of the picture that comes out."""
        return (round(r["x"] * SIZE[0]), round(r["y"] * SIZE[1]), round((r["x"] + r["w"]) * SIZE[0]), round((r["y"] + r["h"]) * SIZE[1]))

    def rect(self, r):
        left, top, right, bottom = (edge * FINE for edge in self.pixels(r))
        if right > left and bottom > top:
            self.pen.rectangle((left, top, right - 1, bottom - 1), fill=colour(r["rgba"]))

    def shape(self, r):
        self.pen.polygon([(x * SIZE[0] * FINE, y * SIZE[1] * FINE) for x, y in r["points"]], fill=colour(r["rgba"]))

    def blend(self, r):
        """A polygon from one colour at x, y to another at x1, y1, as the overlay blends them: evenly, and the end's colour beyond both ends."""
        points = [(x * SIZE[0] * FINE, y * SIZE[1] * FINE) for x, y in r["points"]]
        left, top = int(min(x for x, _ in points)), int(min(y for _, y in points))
        right, bottom = int(max(x for x, _ in points)) + 1, int(max(y for _, y in points)) + 1
        left, top, right, bottom = max(left, 0), max(top, 0), min(right, SIZE[0] * FINE), min(bottom, SIZE[1] * FINE)
        if right <= left or bottom <= top:
            return
        x0, y0, x1, y1 = (r["x"] * SIZE[0] * FINE, r["y"] * SIZE[1] * FINE, r["x1"] * SIZE[0] * FINE, r["y1"] * SIZE[1] * FINE)
        first, last = colour(r["rgba"]), colour(r["to"])
        along = (x1 - x0) ** 2 + (y1 - y0) ** 2 or 1.0

        def at(x, y):
            t = min(1.0, max(0.0, ((x - x0) * (x1 - x0) + (y - y0) * (y1 - y0)) / along))
            return tuple(round(a + (b - a) * t) for a, b in zip(first, last))

        wide, high = right - left, bottom - top
        if x0 == x1:  # from top to bottom: one column, made as wide as the shape
            run = Image.new("RGBA", (1, high))
            run.putdata([at(x0, top + y + 0.5) for y in range(high)])
        elif y0 == y1:
            run = Image.new("RGBA", (wide, 1))
            run.putdata([at(left + x + 0.5, y0) for x in range(wide)])
        else:  # any other way: a small picture of it, made large
            small = 96
            run = Image.new("RGBA", (small, small))
            run.putdata([at(left + (x + 0.5) * wide / small, top + (y + 0.5) * high / small) for y in range(small) for x in range(small)])
        run = run.resize((wide, high), Image.BILINEAR)
        inside = Image.new("L", (wide, high), 0)
        ImageDraw.Draw(inside).polygon([(x - left, y - top) for x, y in points], fill=255)
        self.image.paste(run.convert("RGB"), (left, top), ImageChops.multiply(run.getchannel("A"), inside))

    def text(self, r):
        size = r["size"] * SIZE[1] * FINE
        letters = font(size)
        left = r["x"] * SIZE[0] * FINE - letters.getlength(r["text"]) * BEFORE[r["align"]]
        stand = r["y"] * SIZE[1] * FINE + ascent() * size
        if r["rgba"] & 0xFF == 0xFF:
            self.pen.text((left, stand), r["text"], font=letters, fill=colour(r["rgba"]), anchor="ls")
            return
        # a text that is partly see-through (a page on its way in): through a mask, as the game's layer blends it
        x0, y0, x1, y1 = (int(v) for v in letters.getbbox(r["text"], anchor="ls"))
        if x1 <= x0 or y1 <= y0:
            return
        mask = Image.new("L", (x1 - x0 + 2, y1 - y0 + 2), 0)
        ImageDraw.Draw(mask).text((1 - x0, 1 - y0), r["text"], font=letters, fill=r["rgba"] & 0xFF, anchor="ls")
        self.image.paste(colour(r["rgba"])[:3], (int(left) + x0 - 1, int(stand) + y0 - 1), mask)

    def picture(self, r):
        left, top, right, bottom = (edge * FINE for edge in self.pixels(r))
        if self.back and right > left and bottom > top:
            self.image.paste(self.back.convert("RGB").resize((right - left, bottom - top), Image.LANCZOS), (left, top))

    def tile(self, r):
        """A part of a page of the menu's libraries. The pages come with a release, not with the source: VINCO_PICTURES names their folder."""
        left, top, right, bottom = (edge * FINE for edge in self.pixels(r))
        if right <= left or bottom <= top:
            return
        page = os.path.join(os.environ.get("VINCO_PICTURES", ""), *r["page"].split("/"))
        if not os.environ.get("VINCO_PICTURES") or not os.path.isfile(page):
            self.pen.rectangle((left, top, right - 1, bottom - 1), fill=(58, 70, 78))
            return
        x, y, w, h = r["part"]
        with Image.open(page) as all_of_it:
            part = all_of_it.convert("RGBA").crop((x, y, x + w, y + h)).resize((right - left, bottom - top), Image.LANCZOS)
        self.image.paste(part.convert("RGB"), (left, top), part.getchannel("A"))

    def finished(self):
        return self.image.resize(SIZE, Image.LANCZOS)


def render(drawn, picture=None, size=None):
    """The picture for the output of a preview program, or for a list of its records. `picture` is the one behind everything.
    `size` is another size than 1920 x 1080, for this picture only."""
    global SIZE
    usual, SIZE = SIZE, size or SIZE
    try:
        sheet = Sheet(picture)
        for record in records(drawn) if isinstance(drawn, str) else drawn:
            getattr(sheet, record["draw"])(record)
        return sheet.finished()
    finally:
        SIZE = usual


def main():
    out = sys.argv[1]
    picture = Image.open(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[2] != "-" else None
    size = tuple(int(n) for n in sys.argv[3].split("x")) if len(sys.argv) > 3 else None
    render(sys.stdin.buffer.read().decode("utf-8"), picture, size).save(out)


if __name__ == "__main__":
    main()
