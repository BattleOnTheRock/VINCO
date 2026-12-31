"""Draws the coloured symbols of the inventory, food and drinks first, and writes them to menu/bag_food.h, and which good of the game gets which into
mods-builtin/scripts/better-life/parts/inventory/signs.txt.

    python -I tools/bag_food.py            write both
    python -I tools/bag_food.py --check    are they as this file says?

Ours: every symbol is drawn below, none is taken from the game. A box is 64 x 40. The names of the goods are facts from
gta6-hash-database by NotHGM (MIT, NOTICE.md); "sign: words" says which part of a name leads to which symbol, the first that fits counts.
Changed: only the keys and names of what one eats, drinks, smokes or takes. The list GOODS: this file is under the licence of VINCO, its rows stay under the MIT licence, text in NOTICE.md.
The list THINGS was made with the names in data/items.txt of Kerosene 0.13.5 by ACDevkit and the Kerosene contributors, https://github.com/ACDevkit/Kerosene (MIT, NOTICE.md).
Changed: only the keys, sorted by symbol. Its rows stay under the MIT licence, too.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
HEADER, LIST = ROOT / "menu/bag_food.h", ROOT / "mods-builtin/scripts/better-life/parts/inventory/signs.txt"
BROWN, AMBER, RED, GREEN, CREAM, WHITE, ORANGE, BLUE, BREAD, PINK = range(10)
PALETTE = "6E4530 E0A03A D8504A 5FA862 F3E3B5 EEF1F2 EC8544 5B9BD5 D9A566 D98BB0".split()
out, signs = [], {}


def fill(colour, points): out.append((60 + colour, points))
def line(points, thick=2): out.append((30 + thick, points))
def edge(points, thick=2): out.append((40 + thick, points))
def dot(x, y, size=3): out.append((50 + size, [(x, y)]))
def box(x, y, w, h): return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
def oval(x, y, rx, ry=None, a=0, b=360, n=20):
    ry, whole = ry or rx, b - a >= 360
    return [(x + rx * math.cos(math.radians(a + (b - a) * i / n)), y + ry * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n if whole else n + 1)]
def turned(points, degrees, x=32, y=20):
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return [(x + (a - x) * c - (b - y) * s, y + (a - x) * s + (b - y) * c) for a, b in points]
def hull(points):
    """The convex shape around them: the overlay fills no others."""
    ends = []
    for way in (sorted(set(points)), sorted(set(points), reverse=True)):
        side = []
        for p in way:
            while len(side) > 1 and (side[-1][0] - side[-2][0]) * (p[1] - side[-2][1]) - (side[-1][1] - side[-2][1]) * (p[0] - side[-2][0]) <= 0: side.pop()
            side.append(p)
        ends += side[:-1]
    return ends
def both(colour, points, thick=2): fill(colour, hull(points)), edge(points, thick)
def sign(name):
    def keep(draw):
        out.clear(), draw()
        signs[name] = list(out)
    return keep


def bottle(glass, label, x=32, wide=6, neck=2.5, shoulder=15, cork=None):
    body = [(x - neck, 3), (x + neck, 3), (x + neck, 10), (x + wide, shoulder), (x + wide, 37), (x - wide, 37), (x - wide, shoulder), (x - neck, 10)]
    fill(glass, box(x - neck, 3, 2 * neck, 8)), fill(glass, [(x - neck, 10), (x + neck, 10), (x + wide, shoulder), (x - wide, shoulder)]), fill(glass, box(x - wide, shoulder, 2 * wide, 37 - shoulder))
    fill(label, box(x - wide, 21, 2 * wide, 9)), edge(body)
    if cork is not None: fill(cork, box(x - neck, 3, 2 * neck, 3.5))


@sign("beer")
def _(): bottle(BROWN, CREAM, cork=AMBER)
@sign("winebottle")
def _(): bottle(RED, CREAM, wide=5.5, neck=2, shoulder=17, cork=BROWN)
@sign("champagne")
def _(): bottle(GREEN, CREAM, wide=7, neck=2.5, shoulder=19, cork=AMBER)
@sign("shake")
def _(): both(WHITE, box(25, 11, 14, 26)), fill(BLUE, box(25, 19, 14, 10)), edge(box(25, 11, 14, 26)), both(BLUE, box(27, 4, 10, 7))
@sign("sodabottle")
def _(): bottle(RED, WHITE, wide=6.5, neck=2.5, shoulder=16, cork=WHITE)
@sign("whiskey")
def _(): both(AMBER, box(23, 14, 18, 23)), fill(CREAM, box(23, 20, 18, 10)), edge(box(23, 14, 18, 23)), both(BROWN, box(28.5, 4, 7, 10))
def can(body, band, mark=None):
    fill(body, box(24, 7, 16, 28)), fill(band, box(24, 16, 16, 10))
    edge([(26, 4), (38, 4), (40, 8), (40, 33), (38, 37), (26, 37), (24, 33), (24, 8)]), line([(24, 8), (40, 8)])
    if mark: line(mark)
@sign("beercan")
def _(): can(AMBER, WHITE)
@sign("energy")
def _(): can(GREEN, GREEN, [(34, 13), (29, 21), (35, 21), (30, 30)])
@sign("sixpack")
def _():
    for x in (17, 27, 37): fill(BROWN, box(x + 3, 5, 4, 9)), edge(box(x + 3, 5, 4, 9))
    both(AMBER, box(15, 14, 34, 22)), fill(CREAM, box(15, 21, 34, 8)), edge(box(15, 14, 34, 22))
@sign("flute")
def _(): fill(AMBER, [(28, 11), (36, 11), (35, 21), (32, 25), (29, 21)]), edge([(27, 4), (37, 4), (35, 21), (32, 25), (29, 21)]), line([(32, 25), (32, 36)]), line([(26, 36), (38, 36)]), dot(31, 16, 2), dot(33, 20, 2)
@sign("wineglass")
def _(): fill(RED, [(24.5, 12), (39.5, 12), (38, 18), (34, 22), (30, 22), (26, 18)]), edge([(25, 4), (39, 4), (40, 13), (38, 18), (34, 22), (30, 22), (26, 18), (24, 13)]), line([(32, 22), (32, 36)]), line([(25, 36), (39, 36)])
@sign("coffee")
def _(): both(WHITE, [(23, 10), (41, 10), (38, 37), (26, 37)]), both(BROWN, [(24, 17), (40, 17), (39, 28), (25, 28)]), both(WHITE, box(21, 5, 22, 5))
@sign("mug")
def _(): line(oval(42, 23, 7, 7, -80, 80, 10), 3), both(BLUE, box(20, 12, 22, 23)), fill(BROWN, box(21, 13, 20, 4)), line([(27, 8), (28, 5), (27, 2)]), line([(35, 8), (36, 5), (35, 2)])
@sign("coffeebag")
def _(): both(BROWN, [(22, 9), (42, 9), (44, 37), (20, 37)]), both(CREAM, box(22, 4, 20, 5)), both(BREAD, oval(32, 23, 6, 7)), line([(33, 17), (31, 23), (33, 29)])
@sign("smoothie")
def _(): line([(35, 14), (39, 1)], 3), both(PINK, [(23, 14), (41, 14), (38, 37), (26, 37)]), both(WHITE, oval(32, 14, 10, 8, 180, 360, 12)), dot(29, 23), dot(35, 28), dot(30, 32)
@sign("plate")
def _(): both(WHITE, oval(32, 27, 24, 9)), both(GREEN, oval(22, 23, 5, 4)), both(BREAD, oval(33, 21, 6, 5)), both(RED, oval(43, 24, 4))
@sign("cake")
def _(): both(BREAD, box(16, 18, 32, 18)), fill(PINK, box(16, 25, 32, 4)), both(WHITE, [(16, 18), (44, 9), (48, 13), (48, 18)]), both(RED, oval(40, 7, 3.5, n=12))
@sign("candy")
def _(): both(PINK, [(23, 20), (11, 12), (11, 28)]), both(PINK, [(41, 20), (53, 12), (53, 28)]), both(RED, oval(32, 20, 10)), line([(27, 13), (32, 20), (30, 28)]), line([(35, 11), (39, 20), (37, 27)])
@sign("chocolate")
def _():
    both(BROWN, box(13, 9, 38, 22))
    for x in (22.5, 32, 41.5): line([(x, 9), (x, 31)], 1)
    line([(13, 20), (51, 20)], 1), both(RED, [(32, 7), (53, 7), (53, 33), (29, 33)])
@sign("cereal")
def _(): both(AMBER, box(21, 3, 22, 34)), fill(RED, box(21, 7, 22, 7)), both(WHITE, oval(32, 26, 8, 6, 0, 180, 12)), line([(23, 26), (41, 26)]), dot(29, 23), dot(34, 22), dot(37, 24)
def chips(bag, disc):
    both(bag, [(22, 3), (42, 3), (44, 20), (43, 37), (21, 37), (20, 20)]), line([(22, 7), (42, 7)], 1), line([(21, 33), (43, 33)], 1), both(disc, oval(32, 20, 8, 6))
@sign("chips")
def _(): chips(RED, AMBER)
@sign("chipsblue")
def _(): chips(BLUE, CREAM)
@sign("chipsgreen")
def _(): chips(GREEN, AMBER)
@sign("sauce")
def _(): both(RED, [(27, 14), (37, 14), (40, 19), (40, 37), (24, 37), (24, 19)]), both(WHITE, [(30.5, 4), (33.5, 4), (36, 14), (28, 14)]), both(CREAM, box(24, 22, 16, 9))
@sign("donut")
def _():
    both(BREAD, oval(32, 21, 17, 16)), fill(PINK, oval(32, 19, 15, 13)), both(CREAM, oval(32, 20, 5, 4.5))
    for x, y in ((22, 14), (30, 9), (40, 11), (44, 20), (38, 28), (26, 28), (20, 21)): dot(x, y, 2)
@sign("empanada")
def _():
    both(BREAD, oval(32, 29, 22, 20, 180, 360, 20))
    for x in range(14, 52, 6): line([(x, 29), (x + 2, 25)], 1)
@sign("energybar")
def _(): both(ORANGE, box(14, 12, 36, 16)), both(ORANGE, [(14, 12), (9, 10), (9, 30), (14, 28)]), both(ORANGE, [(50, 12), (55, 10), (55, 30), (50, 28)]), line([(35, 14), (29, 21), (35, 20), (29, 27)])
@sign("apple")
def _(): both(RED, [(32, 11), (40, 9), (47, 14), (47, 24), (41, 34), (35, 37), (29, 37), (23, 34), (17, 24), (17, 14), (24, 9)]), line([(32, 11), (33, 4)]), both(GREEN, [(33, 7), (38, 2), (43, 3), (39, 8)], 1)
@sign("strawberry")
def _():
    both(RED, [(22, 11), (42, 11), (46, 17), (42, 28), (32, 38), (22, 28), (18, 17)]), both(GREEN, [(32, 3), (43, 9), (37, 14), (27, 14), (21, 9)])
    for x, y in ((25, 20), (32, 19), (39, 20), (29, 27), (36, 27), (32, 33)): dot(x, y, 2)
@sign("hotdog")
def _(): both(BREAD, oval(32, 25, 23, 10)), both(RED, oval(32, 19, 26, 6)), line([(12, 19), (17, 16), (22, 21), (27, 16), (32, 21), (37, 16), (42, 21), (47, 16), (52, 19)])
@sign("bowl")
def _(): both(AMBER, oval(32, 19, 19, 9, 180, 360, 14)), both(BLUE, oval(32, 19, 22, 17, 0, 180, 16)), dot(25, 14), dot(33, 13), dot(40, 15)
@sign("noodles")
def _(): both(WHITE, [(20, 13), (44, 13), (40, 37), (24, 37)]), fill(RED, [(21.5, 21), (42.5, 21), (41, 29), (23, 29)]), edge([(20, 13), (44, 13), (40, 37), (24, 37)]), line([(24, 13), (26, 8), (30, 13), (34, 8), (38, 13)]), line([(36, 12), (47, 1)]), line([(40, 12), (51, 3)])
@sign("meat")
def _(): both(RED, [(15, 16), (25, 8), (40, 7), (50, 14), (51, 24), (42, 33), (26, 34), (15, 27)]), both(WHITE, oval(39, 18, 5, 4)), line([(20, 25), (28, 21), (32, 28)], 1)
@sign("meal")
def _(): both(BLUE, box(12, 11, 40, 23)), both(BREAD, box(15, 14, 18, 17)), both(GREEN, box(36, 14, 13, 7)), both(AMBER, box(36, 24, 13, 7)), line([(24, 6), (22, 3)]), line([(32, 6), (30, 3)]), line([(40, 6), (38, 3)])
@sign("sandwich")
def _(): both(BREAD, [(12, 21), (32, 5), (52, 21)]), both(GREEN, box(11, 21, 42, 4)), both(RED, box(13, 25, 38, 4)), both(BREAD, box(12, 29, 40, 7))
@sign("syringe")
def _():
    t = lambda p: turned(p, -35)
    both(WHITE, t(box(20, 15, 24, 10))), fill(RED, t(box(30, 16, 13, 8))), line(t([(44, 20), (57, 20)])), line(t([(20, 20), (10, 20)]), 3), line(t([(10, 14), (10, 26)]), 3)
@sign("cigarettes")
def _():
    for x in (24, 30, 36): both(ORANGE, box(x, 3, 5, 6), 1), both(WHITE, box(x, 7, 5, 8), 1)
    both(WHITE, box(21, 14, 22, 23)), both(RED, [(21, 14), (43, 14), (43, 22), (32, 28), (21, 22)])
@sign("cigar")
def _():
    t = lambda p: turned(p, -20)
    both(BROWN, t(box(12, 15, 38, 9))), both(AMBER, t(box(20, 15, 6, 9))), both(RED, t(box(47, 15, 5, 9)), 1), line([(53, 9), (56, 5), (53, 2)])
@sign("joint")
def _():
    t = lambda p: turned(p, -25)
    both(CREAM, t([(12, 18), (50, 14), (50, 24), (12, 21)])), both(RED, t(box(47, 14, 4, 10)), 1), line([(52, 6), (55, 3), (52, 0.5)]), line(t([(24, 17), (24, 22)]), 1)
@sign("vape")
def _(): both(BLUE, box(26, 13, 12, 24)), both(WHITE, box(29, 5, 6, 8)), dot(32, 19), line([(41, 7), (45, 4), (49, 7), (53, 4)])
@sign("stick")
def _(): both(PINK, box(27, 8, 10, 29)), both(WHITE, box(27, 3, 10, 7)), line([(32, 17), (32, 27)]), line([(28, 22), (36, 22)])


# ---- things that are no food (names of the goods: see THINGS)
@sign("pizza")
def _():
    both(BREAD, [(10, 9), (54, 9), (56, 15), (8, 15)]), both(AMBER, [(10, 15), (54, 15), (32, 39)])
    for x, y in ((24, 20), (39, 20), (32, 29)): both(RED, oval(x, y, 3.5, n=12), 1)
@sign("bread")
def _(): both(BREAD, [(14, 18), (20, 10), (46, 10), (52, 18), (50, 34), (14, 34)]), line([(25, 11), (22, 19)]), line([(34, 11), (31, 19)]), line([(43, 11), (40, 19)])
@sign("taco")
def _(): both(GREEN, oval(33, 28, 21, 21, 180, 360, 16)), both(RED, oval(27, 13, 4, n=12)), both(RED, oval(42, 17, 4, n=12)), both(AMBER, oval(30, 32, 21, 20, 180, 360, 16))
@sign("lure")
def _(): line(oval(45, 7, 3, n=12)), both(ORANGE, turned(oval(33, 18, 14, 5), -40)), dot(40, 12, 2), line([(23, 26), (20, 31), (14, 33), (11, 28), (14, 24)]), line([(14, 24), (15, 28)])
@sign("usb")
def _(): both(BLUE, box(12, 13, 26, 14)), both(AMBER, box(38, 15, 13, 10)), line([(43, 18), (47, 18)]), line([(43, 22), (47, 22)]), dot(18, 20, 2)
@sign("jammer")
def _():
    for x in (24, 32, 40): line([(x, 15), (x, 3)], 3)
    both(BLUE, box(18, 15, 28, 22)), both(GREEN, box(23, 20, 18, 7)), dot(25, 32, 2), dot(32, 32, 2), dot(39, 32, 2)
@sign("scanner")
def _(): line([(25, 13), (25, 2)], 3), both(BLUE, box(21, 11, 22, 27)), both(GREEN, box(25, 15, 14, 7)), line([(26, 27), (38, 27)]), line([(26, 30.5), (38, 30.5)]), line([(26, 34), (38, 34)])
@sign("parachute")
def _(): line([(10, 18), (30, 36)], 1), line([(54, 18), (34, 36)], 1), line([(25, 18), (31, 36)], 1), line([(39, 18), (33, 36)], 1), both(ORANGE, oval(32, 18, 23, 15, 180, 360, 16)), fill(CREAM, [(25, 17), (27, 8), (32, 3.5), (37, 8), (39, 17)]), edge([(25, 18), (27, 8), (32, 3), (37, 8), (39, 18)], 1), both(BROWN, box(28, 33, 8, 6))
@sign("coin")
def _(): both(AMBER, oval(32, 20, 16)), edge(oval(32, 20, 11.5), 1), line([(32, 13), (32, 27)]), line([(25, 20), (39, 20)])
@sign("necklace")
def _():
    line([(14, 4), (17, 14), (23, 22), (32, 26), (41, 22), (47, 14), (50, 4)], 3)
    both(PINK, [(32, 25), (38, 31), (32, 39), (26, 31)])
@sign("gem")
def _(): both(BLUE, [(20, 6), (44, 6), (54, 17), (32, 38), (10, 17)]), line([(10, 17), (54, 17)]), line([(20, 6), (25, 17), (32, 38)]), line([(44, 6), (39, 17), (32, 38)])
@sign("meteorite")
def _():
    line([(39, 13), (54, 3)], 3), line([(44, 20), (58, 12)], 3), line([(32, 9), (42, 2)], 3)
    both(BROWN, [(18, 12), (29, 9), (39, 13), (44, 23), (39, 33), (27, 37), (15, 32), (11, 21)])
    for x, y in ((22, 20), (32, 19), (28, 29)): fill(ORANGE, oval(x, y, 3, n=10))
@sign("baggie")
def _(): both(WHITE, [(18, 8), (46, 8), (48, 36), (16, 36)]), both(BLUE, box(17, 4, 30, 6)), both(GREEN, [(20, 25), (44, 25), (46, 36), (18, 36)])
@sign("brick")
def _(): both(BREAD, [(10, 17), (18, 9), (56, 9), (48, 17)]), both(BREAD, box(10, 17, 38, 17)), both(BREAD, [(48, 17), (56, 9), (56, 26), (48, 34)]), both(WHITE, box(24, 17, 9, 17))
@sign("ingot")
def _(): both(AMBER, [(17, 9), (46, 9), (56, 30), (45, 34), (8, 34)]), line([(17, 9), (22, 14), (41, 14), (46, 9)]), line([(22, 14), (14, 34)], 1), line([(41, 14), (45, 34)])
@sign("cash")
def _(): both(GREEN, box(13, 7, 42, 20)), both(GREEN, box(9, 13, 42, 20)), both(CREAM, oval(30, 23, 6, 6)), dot(15, 23, 2), dot(45, 23, 2)
@sign("cashbag")
def _(): both(BREAD, [(26, 13), (38, 13), (49, 26), (47, 37), (17, 37), (15, 26)]), both(BREAD, [(23, 4), (41, 4), (38, 11), (26, 11)]), line([(26, 12), (38, 12)], 3), both(GREEN, oval(32, 26, 6))
@sign("paint")
def _(): line(oval(32, 12, 15, 10, 180, 360, 14)), both(WHITE, box(17, 12, 30, 25)), fill(BLUE, box(18, 13, 28, 9)), fill(BLUE, [(23, 21), (30, 21), (30, 30), (26.5, 33), (23, 30)]), edge(box(17, 12, 30, 25)), line([(17, 12), (47, 12)], 3)
@sign("battery")
def _(): both(RED, box(17, 5, 8, 6)), both(AMBER, box(39, 5, 8, 6)), both(BLUE, box(11, 11, 42, 25)), line([(17, 21), (25, 21)]), line([(21, 17), (21, 25)]), line([(39, 21), (47, 21)])
@sign("book")
def _(): both(CREAM, [(17, 30), (48, 30), (48, 37), (17, 37)]), both(RED, box(14, 4, 34, 28)), fill(AMBER, box(23, 10, 18, 6)), line([(19, 4), (19, 32)]), edge(box(14, 4, 34, 28)), line([(14, 32), (17, 37), (48, 37)])
@sign("map")
def _(): both(CREAM, [(8, 9), (24, 4), (24, 31), (8, 36)]), both(GREEN, [(24, 4), (40, 9), (40, 36), (24, 31)]), both(CREAM, [(40, 9), (56, 4), (56, 31), (40, 36)]), line([(12, 28), (20, 21), (30, 24), (40, 17)]), line([(45, 12), (51, 18)]), line([(51, 12), (45, 18)])
@sign("letter")
def _():
    both(CREAM, box(18, 3, 28, 34))
    for y, x in ((11, 41), (17, 41), (23, 41), (29, 33)): line([(23, y), (x, y)])
@sign("photo")
def _(): both(WHITE, box(14, 3, 36, 34)), fill(BLUE, box(18, 7, 28, 21)), fill(GREEN, [(18, 28), (28, 17), (38, 28)]), fill(AMBER, oval(39, 13, 3, n=12)), edge(box(18, 7, 28, 21), 1)
@sign("ticket")
def _(): both(AMBER, box(8, 10, 48, 20)), line([(40, 10), (40, 30)], 1), line([(14, 17), (33, 17)]), line([(14, 23), (28, 23)]), dot(48, 20, 3)
@sign("jug")
def _(): line([(25, 14), (25, 7), (37, 7), (37, 14)], 3), both(RED, box(38, 4, 8, 6)), both(BLUE, [(19, 14), (44, 14), (48, 20), (48, 37), (16, 37), (16, 18)]), both(CREAM, box(21, 21, 22, 11))
@sign("cabletie")
def _(): line(oval(34, 19, 15, 13, 0, 300, 22), 4), both(BLUE, box(43, 14, 9, 10)), line([(47, 24), (47, 37)], 4)
@sign("crowbar")
def _(): line([(48, 13), (47, 6), (40, 4), (36, 9), (17, 33), (12, 36)], 5)
@sign("screwdriver")
def _():
    t = lambda p: turned(p, -35)
    line(t([(31, 20), (54, 20)]), 3), line(t([(54, 17), (54, 23)]), 3), both(RED, t([(8, 15), (28, 14), (32, 18), (32, 22), (28, 26), (8, 25)])), line(t([(12, 20), (26, 20)]), 1)
@sign("grinder")
def _(): both(AMBER, oval(18, 25, 12, n=18)), dot(18, 25, 3), both(GREEN, [(17, 11), (30, 9), (30, 21), (17, 21)]), both(GREEN, box(30, 10, 25, 11)), line([(36, 13), (36, 18)]), line([(41, 13), (41, 18)])
@sign("boltcutter")
def _(): line([(8, 36), (34, 18)], 4), line([(20, 39), (40, 14)], 4), both(RED, [(8, 33), (18, 27), (20, 31), (10, 38)], 1), both(RED, [(17, 38), (25, 29), (28, 32), (22, 39.5)], 1), both(BLUE, [(34, 18), (39, 5), (50, 4), (41, 14)]), both(BLUE, [(40, 14), (53, 8), (53, 17), (38, 22)])
@sign("strip")
def _(): both(BLUE, turned(box(6, 17, 52, 6), -30)), line(turned([(10, 20), (46, 20)], -30), 1), dot(*turned([(52, 20)], -30)[0], 2)
@sign("snapgun")
def _(): both(AMBER, box(20, 8, 28, 11)), both(BLUE, [(38, 19), (48, 19), (54, 36), (44, 36)]), line([(20, 13), (6, 13)], 3), line([(34, 19), (32, 25), (38, 27)])
@sign("cloner")
def _(): line([(42, 12), (42, 2)], 3), both(BLUE, box(19, 10, 27, 27)), both(AMBER, oval(28, 19, 4, n=12)), line([(32, 19), (41, 19)]), line([(38, 19), (38, 23)]), dot(26, 31, 2), dot(33, 31, 2), dot(40, 31, 2)
@sign("platecar")
def _(): both(AMBER, box(7, 9, 50, 22)), fill(BLUE, box(8, 10, 48, 5)), dot(13, 26, 2), dot(51, 26, 2), line([(19, 19), (19, 27)]), line([(25, 19), (25, 27)]), line([(32, 19), (32, 27)]), line([(38, 19), (45, 19), (39, 27)])
@sign("gasbottle")
def _(): both(WHITE, box(25, 3, 14, 7)), line([(32, 6), (32, 12)], 3), both(WHITE, [(20, 14), (25, 10), (39, 10), (44, 14), (44, 33), (39, 38), (25, 38), (20, 33)]), fill(RED, box(21, 20, 22, 6)), edge([(20, 14), (25, 10), (39, 10), (44, 14), (44, 33), (39, 38), (25, 38), (20, 33)])
@sign("sack")
def _(): both(BREAD, [(17, 9), (47, 9), (50, 36), (14, 36)]), both(CREAM, box(18, 4, 28, 6)), both(GREEN, oval(32, 23, 8, 7)), line([(32, 28), (32, 20)]), line([(32, 23), (36, 20)])
@sign("tube")
def _(): both(BREAD, turned(box(9, 13, 44, 14), -25)), both(WHITE, turned(oval(53, 20, 4, 7), -25)), line(turned([(16, 13), (16, 27)], -25))
@sign("handbag")
def _(): line(oval(32, 16, 9, 12, 180, 360, 14), 3), both(PINK, [(16, 15), (48, 15), (53, 36), (11, 36)]), both(CREAM, box(28, 15, 8, 8))
@sign("tub")
def _(): line(oval(32, 12, 17, 10, 180, 360, 12)), both(BLUE, [(14, 13), (50, 13), (46, 37), (18, 37)]), both(WHITE, box(12, 9, 40, 6)), both(AMBER, [(32, 18), (40, 32), (24, 32)]), line([(32, 23), (32, 28)])
@sign("airbag")
def _(): both(BREAD, oval(40, 15, 17, 13)), both(BLUE, box(10, 24, 20, 13)), line([(36, 9), (44, 9)]), line([(47, 13), (47, 20)])
@sign("screws")
def _():
    for x, a in ((20, -18), (43, 14)): both(AMBER, turned(box(x - 6, 5, 12, 6), a, x, 20)), line(turned([(x, 11), (x, 36)], a, x, 20), 4), line(turned([(x - 3, 19), (x + 3, 17)], a, x, 20), 1), line(turned([(x - 3, 26), (x + 3, 24)], a, x, 20), 1)
@sign("paw")
def _():
    for x, y in ((18, 17), (27, 9), (38, 9), (47, 17)): both(BREAD, oval(x, y, 4.5, 5.5))
    both(BREAD, [(32, 18), (39, 22), (44, 30), (41, 37), (32, 35), (23, 37), (20, 30), (25, 22)])
@sign("chalice")
def _(): both(AMBER, [(18, 4), (46, 4), (44, 14), (37, 22), (27, 22), (20, 14)]), line([(32, 22), (32, 32)], 4), both(AMBER, [(26, 32), (38, 32), (43, 37), (21, 37)]), dot(26, 11, 2), dot(32, 13, 2), dot(38, 11, 2)
@sign("mask")
def _(): both(AMBER, [(16, 5), (48, 5), (50, 18), (43, 32), (32, 38), (21, 32), (14, 18)]), both(BROWN, oval(24, 16, 4, 2.5, n=12), 1), both(BROWN, oval(40, 16, 4, 2.5, n=12), 1), line([(32, 16), (30, 23), (34, 23)]), line([(26, 29), (38, 29)])
@sign("statue")
def _(): both(AMBER, oval(32, 8, 5, n=14)), both(AMBER, [(24, 14), (40, 14), (38, 30), (26, 30)]), line([(24, 16), (19, 25), (26, 24)], 3), line([(40, 16), (45, 25), (38, 24)], 3), both(BROWN, box(20, 31, 24, 6))
@sign("spyglass")
def _():
    t = lambda p: turned(p, -20)
    both(AMBER, t(box(8, 16, 14, 8))), both(BROWN, t(box(22, 14, 16, 12))), both(AMBER, t(box(38, 12, 16, 16))), both(WHITE, t(oval(54, 20, 3, 8)))
@sign("dial")
def _(): line([(32, 3), (32, 7)], 4), both(AMBER, oval(32, 22, 15)), both(CREAM, oval(32, 22, 11)), both(RED, [(32, 14), (34.5, 22), (29.5, 22)], 1), both(BLUE, [(32, 30), (29.5, 22), (34.5, 22)], 1)
@sign("dish")
def _(): both(AMBER, oval(32, 21, 25, 14)), edge(oval(32, 21, 17, 8.5)), dot(32, 21, 3), dot(11, 21, 2), dot(53, 21, 2)
@sign("pipe")
def _(): line([(52, 9), (42, 11), (32, 24)], 5), both(BROWN, [(14, 13), (32, 13), (31, 30), (26, 36), (19, 36), (14, 29)]), line([(13, 13), (33, 13)], 3), line([(20, 9), (22, 6), (20, 3)])
@sign("bell")
def _(): both(AMBER, [(26, 8), (38, 8), (43, 25), (48, 32), (16, 32), (21, 25)]), line(oval(32, 6, 3, n=10)), both(BROWN, oval(32, 34, 4, n=12))
@sign("flask")
def _(): both(AMBER, box(28, 3, 8, 6)), both(BLUE, [(21, 11), (25, 8), (39, 8), (43, 11), (43, 34), (39, 38), (25, 38), (21, 34)]), line([(26, 15), (26, 31)])
@sign("clippers")
def _(): both(BLUE, turned(box(20, 13, 34, 13), -20)), both(AMBER, turned([(9, 11), (20, 11), (20, 28), (9, 28)], -20)), line(turned([(9, 15), (15, 15)], -20), 1), line(turned([(9, 19.5), (15, 19.5)], -20), 1), line(turned([(9, 24), (15, 24)], -20), 1), line(turned([(27, 19), (35, 19)], -20), 3)
@sign("trophy")
def _(): line(oval(22, 12, 7, n=14)), line(oval(42, 12, 7, n=14)), both(AMBER, [(21, 4), (43, 4), (41, 17), (36, 23), (28, 23), (23, 17)]), line([(32, 23), (32, 31)], 4), both(BROWN, box(22, 31, 20, 6))


WORDS = [  # sign: words in the game's name of the good
    ("sixpack", "beer_pack"), ("beercan", "beer_can"), ("beer", "beer_bottle"), ("shake", "protein_shake"), ("flute", "champagne_glass"), ("champagne", "champagne_bottle"),
    ("coffeebag", "coffee_grounds"), ("mug", "coffee_mug cappuccino"), ("coffee", "drink_coffee"), ("energy", "energy_drink"), ("smoothie", "smoothie"),
    ("sodabottle", "soda_bottle"), ("soda", "soda_can"), ("water", "water_bottle"), ("whiskey", "whiskey"), ("wineglass", "wine_glass"), ("winebottle", "wine_bottle"),
    ("plate", "appetizer"), ("cake", "food_cake"), ("chocolate", "candy_bar"), ("candy", "food_candy"), ("cereal", "cereal"), ("chipsblue", "chips_maizeballs chips_quads"),
    ("chipsgreen", "chips_phatchips"), ("chips", "food_chips"), ("sauce", "condiment"), ("donut", "donut"), ("empanada", "empanada"), ("energybar", "energy_bar health_bar"),
    ("strawberry", "strawberry"), ("apple", "apple"), ("hotdog", "hotdog"), ("bowl", "mac_and_cheese"), ("noodles", "noodles"), ("meat", "raw_meat"), ("meal", "ready_meal"),
    ("sandwich", "sandwich"), ("syringe", "bullshark"), ("cigarettes", "cigarettes"), ("cigar", "cigars"), ("pills", "pills"), ("vape", "vape"), ("joint", "weed"), ("stick", "manifestick")]
# What the game calls health, and is something to eat or to smoke
GOODS = """
9a004546 drink_beer_bottle|a3e67035 drink_beer_bottle|a8b4c17a drink_beer_bottle|1b00d542 drink_beer_bottle|367de062 drink_beer_bottle|644970a6 drink_beer_bottle
f6267653 drink_beer_bottle|bd76596e drink_beer_bottle|6ce9804c drink_beer_can|a97b9828 drink_beer_pack|0c6e5db4 drink_beer_pack|aef4a2d2 drink_beer_pack
e7db948f drink_beer_pack|1b91fbfb drink_beer_pack|5377ebc6 drink_beer_pack|559c7b9f drink_bottle_protein_shake|507f402d drink_champagne_bottle|dd0ac33a drink_champagne_glass
b1162090 drink_coffee_cappuccino|d36b5c2b drink_coffee_grounds|980a7e5e drink_coffee_high|08c43c79 drink_coffee_low|f6f998e4 drink_coffee_low|422829a1 drink_coffee_mid
eb2f2d22 drink_coffee_mug|f1141769 drink_energy_drink|258b0101 drink_smoothie|24e8ffc5 drink_smoothie|b6332257 drink_smoothie|c16ec68a drink_soda_bottle
74d97430 drink_soda_can|3f9c09b6 drink_soda_can|140fb29a drink_soda_can|65f8d66f drink_soda_can|aa685f49 drink_soda_can|40e3c482 drink_soda_can_cbd
69bc5388 drink_water_bottle|2a91a3b2 drink_whiskey_bottle|2e232a99 drink_wine_bottle|c6d70677 drink_wine_glass|b04826ad drink_wine_glass|4c3a3065 drink_wine_glass
9323dac4 food_appetizer|ef98fd0e food_cake|9acf60dc food_candy|016f1802 food_candy_bar|306775f6 food_candy_bar|8c89f165 food_cereal_box
36e74621 food_cereal_box|590ff684 food_chips_bocadillos|c2af49a0 food_chips_flamingos|f3b3957b food_chips_maizeballs|1bfbee46 food_chips_phatchips|e4679774 food_chips_quads
a73aaf14 food_condiment|b8399391 food_donut|835296dd food_empanada|2beda44a food_energy_bar|fb46c2fd food_energy_bar|f7680b7a food_fruit_apple
24ef3d35 food_fruit_strawberry|342c6fb4 food_hotdog|5cfd3336 food_mac_and_cheese|cfa0513a food_noodles|f4fb87a5 food_raw_meat|084e4017 food_ready_meal
b34b51f9 food_sandwich|11b52f05 pocket_bullshark|3c9c3511 pocket_cigarettes|2c9435b6 pocket_cigars|71368dcf pocket_health_bar|06210773 pocket_manifestick
38586be1 pocket_manifestick|2d06662e pocket_pills|dbeca8c0 pocket_vape|a1de5a95 pocket_weed"""
# Things to use, to sell, to keep and to read: symbol, then the keys of the goods. The names behind the keys: items.txt of Kerosene
# (above); only the keys stand here. A good without a row has the sign of its group (parts/inventory/main.lua).
OTHERS = "ammo bandage can card fish flare knife medkit phone pick pills ring shirt watch film".split()  # drawn in menu/bag_signs.h
THINGS = """
pizza cc307e0f
bread 708fef72
taco 548ebf93
empanada 0092c032
sandwich 36e0394f
noodles 5d894813
bowl 04a2759b
winebottle 3996c5ba
whiskey 58477df4 b15e672f
cereal ce97e188
cake dda6b549
coffee ec34dd35
bandage a059b91c
pills 3adcab33 b81389fe a6d437af
medkit d2801c3f 5d2bdb2e
ammo bfd0c5c4
flare 083e46a4
lure 0fd29421 7ade4a3f 145128d1 fdff976a d6bb7c59 4ffa2a05
usb ddfaae18 7572a56f 11b6ea1e 84443a8f 2f8097e5 8c3a2101
jammer 00829e1b 311b5b76 8642d967
scanner cbbc1170
parachute 02874ce7
pick 54e65fba
strip b1a3c751
snapgun ee916660
cloner 80718941 a15e194b
platecar 2dec0628
boltcutter 291f11d3
grinder 4585125a
crowbar 7f0af9fe
screwdriver c7b2d735
cabletie ad4c3faf
coin 104bdbd5 1c9df479 35f3a724 48efcd1c 9c8c62b3 c20b6692 fceaca6e ead810ee
meteorite 11fc3a9d 328e0cea 37f297a7 3999f575 45e33394 737ff884 8ccf7914 acebf38c b7e806a8 ef0585ce 7da0a3df 8d711e9e c200a887
gem b705af17 364d2918 0dbbeca3
necklace 2cfab88f 42356b56 1eb41c02 69ed8f60 ae3a3b10 b47d4796 c1b6e209 c79e8afa dfeb1efd eebcbca0 32ef3ddb 5dfb9ad8
ring d8fa9db4 0984f1a4 961ede90 c7e59bac f0c21b48 8f07f1c7 da6c12d7 bd6e8542
watch fb475529 d8010e9d 51f0e05f
phone 6fd2d455 84648fa4
card 8db5310b
chalice 2e0bba15 1f3e1c7a fca95751 45a7ea75
mask 53348466
statue 28568d2b b34045a8 c21ee365 eda94909 32f543e8
spyglass 48287e02
dial a2e48245 442944d0 f19f1fbd
dish a57b2a1e 37ea4efa ff7bbb76
knife fc805827
pipe ffeeed94
bell 22a3b2f9
flask 4b390423
fish 616f20db
baggie 1447376b afe9dbaa 446b2ffd 849efa14 8f9d8cfa befb879f ed5fee9f f7e34c21 86c4f67d 09b0ec87 f772480a 49128045 b86e6a13
vape b09043fb
sodabottle 2344ad8c
brick e60d02f5 c4068de5 d298fd10
ingot e546288b b6fb86ed
cash cd1039bd 661b9048 0e75d177 20b875fc 38aa25df 4d394efd faef2a6a 700874c8
cashbag 0c464432 1e04e7af 6dd5a792
champagne f60e30db
paint 25ae7e2e e7e30298 f8a4a41b
battery e03c56ba
jug 92e263e5 9ce8d88d
can 0043fa87
gasbottle af8c8d6d e3248cd4
sack 8df809c7 fbabe0bc
tube 22e270ef
handbag 2d3b4f13 7c1785f6 c8f1c812
tub 9a821808
airbag 6cc40f2c
screws e31bb532
clippers ed87d6df
shirt 0b16134b 5f1f5ae2
film 6275720b 51aad076 6feb0cfa
book eaec5130 adae640a f0e6ecbe fb198127 1f58499c 5c80bf4b 313aed61 c3aa3e23 39a9fe47 0d6325ba 335fdd2b 900e3256 ae625b4b 664bd2e1 27859bb9 765372f0 653b53a4
book 756ec16a dd2402eb f4cb69f2 0dc504a8 7433d770 26dfc36f 8eaf02e9 01ac89a4 489899dc d61db72c 57bfc3ae 7578f39c
map c29d0991 8b6cc709 2f333856 af4b8ec6 12baa7ed 70d9c7a4 7d6c60c9 94632d1e
photo 4dfa3464 f0faca1d f796b140 0e53deba 3e383b8c afb48cb0 b1e79a9e c9e2410b 81a2c746 89772893 c2dcc479 e319db62
letter 44a8b066 533cd1dc d4a62854 fc26258e 7c2728f1 c42d5da7 33d398af 51c0bd1a 65b2166b 6dcfb5ca 9537a293 a615fa32 76449cb9 03b56f92 0e057681 f729d944 92478c55
letter a802b7cb 0d55b7d4 fb21b6c2 380dcb97 67b614f1 9897f6b4 c9fbb5e2 e2dbaadd 4d0685dc 596d9ea6 b7aecf48 0b193c16 3ccef009 42bc6e89 811bbf34 9414807f e7a9992e
letter 7513e5a8 1e664227 cf7b2452 5803af0d ef431f14 af005bdf 0ba0394d 8d562090 188e09f9 0a5ec77b 25386041 2e6df2b4 35ca9e52 65357d27 1d41ea13 2fad5817 1e8b06f4
letter 16f17e79 7ca4ec49 4ab597e2 9a28460c 5924a0ca d44b35e9 0d7d96f7 3aae16aa 65a6e76c 8d1eeeab ca08471c 14bca759 7db06b59 f73e3b89
trophy 239d3495
ticket 61e925fc 8c335d91 0216c468 decf76cb"""


def convex(points):
    turns = {round((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]), 3) for a, b, c in zip(points, points[1:] + points[:1], points[2:] + points[:2])}
    return not (any(t > 0.01 for t in turns) and any(t < -0.01 for t in turns))


def header():
    numbers, places = [], []
    for name, shapes in signs.items():
        places.append(f'{{"{name}", {len(numbers)}}}')
        for kind, points in shapes:
            assert len(points) < 64 and (kind < 60 or convex(points)), name
            assert all(-1 <= x <= 65 and -1 <= y <= 41 for x, y in points), name
            numbers += [kind, len(points)] + [round(v * 8) for p in points for v in p]
        numbers.append(0)
    def rows(items, width):
        text, line_ = [], "   "
        for i in items:
            if len(line_) + len(i) + 2 > width: text.append(line_), (line_ := "   ")
            line_ += " " + i + ","
        return "\n".join(text + [line_])
    return ("// The symbols of food and drinks in the inventory, in colour. Made by tools/bag_food.py, which draws them: change them there.\n"
            "// Shapes as in bag_signs.h, with one kind more: 60 + n is filled with the colour n of kFoodColours.\n#pragma once\n#include <cstdint>\n#include <string_view>\n\nnamespace vhbag {\n"
            "inline constexpr uint32_t kFoodColours[] = {" + ", ".join(f"0x{c}FF" for c in PALETTE) + "};\n"
            "inline constexpr int16_t kFoods[] = {\n" + rows([str(n) for n in numbers], 150).rstrip(",") + "};\n"
            "struct FoodSign { std::string_view name; int at; };\ninline constexpr FoodSign kFoodSigns[] = {\n" + rows(places, 150).rstrip(",") + "};\n}  // namespace vhbag\n")


def goods():
    text = "# Which symbol a good of the game gets in the inventory: hash|symbol|kind. Made by tools/bag_food.py.\n# The names behind it: gta6-hash-database by NotHGM, https://github.com/NotHGM/gta6-hash-database, MIT licence (NOTICE.md).\n# Rows of the kind \"thing\": found with the names in data/items.txt of Kerosene 0.13.5 by ACDevkit and the Kerosene contributors, https://github.com/ACDevkit/Kerosene, MIT licence (NOTICE.md).\n# Changed: only the key of each good; the symbols and kinds are ours. This file stays under the MIT licence.\n"
    for g in GOODS.replace("\n", "|").strip("|").split("|"):
        key, name = g.split()
        found = next(s for s, words in WORDS if any(w in name for w in words.split()))
        kind = "drink" if name.startswith("drink") and "grounds" not in name else "food" if name.startswith("food") or "health_bar" in name else "smoke" if any(w in name for w in ("cig", "vape", "weed")) else "health"
        text += f"{key}|{found}|{kind}\n"
    for row in THINGS.strip().splitlines():
        found, *keys = row.split()
        assert found in signs or found in OTHERS, found
        text += "".join(f"{key}|{found}|thing\n" for key in keys)
    return text


if __name__ == "__main__":
    bad = 0
    for path, text in ((HEADER, header()), (LIST, goods())):
        if "--check" in sys.argv:
            if not path.exists() or path.read_text(encoding="utf-8") != text: bad += 1; print(f"{path.name} is not what tools/bag_food.py makes")
        else: path.write_text(text, encoding="utf-8", newline="\n")
    print(f"bag_food: {'FAIL' if bad else 'PASS'} ({len(signs)} symbols)")
    sys.exit(bool(bad))
