#!/usr/bin/env python3
"""Makes menu/region_data.h: the towns, districts and areas of the map with their exact shapes, from open data only.

    python -I tools/make_regions.py [--shapes <geocoding.json of gtageolib>] [--out <region_data.h>] [--places <places.txt>]
    python -I tools/make_regions.py --check       writes nothing; exit code 1 when the file is not what this program would write
    python -I tools/make_regions.py --self-test

--places also counts how many of the open places of the part "Map markers" lie in a border.

Source: "GTA VI Landmarks Data" by gtadb.org and its contributors, gtageolib (https://github.com/rolux/gtageolib), CC BY 4.0.
The file describes the map as pieces; each piece knows its county, town, area, district and quarter. Here pieces of the same place are put
together: an edge two of them share is inside and goes, what is left is the border. Positions are rounded to metres.
A place is called by its finest name. Its parent is what a player would write behind the comma: the town for a district, the county for the rest.
"""
import argparse
import collections
import json
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import shared  # noqa: E402  (run with -I, so the folder of the tools is not searched by itself)

COUNTY, TOWN, AREA = "administrative_area_level_2", "locality", "administrative_area_level_3"
DISTRICT, QUARTER = "sublocality_level_1", "neighborhood"
FINEST_FIRST = (QUARTER, DISTRICT, TOWN, AREA, COUNTY)
HEAD = """// Made by tools/make_regions.py: do not edit.
// Towns, districts and areas with their borders: "GTA VI Landmarks Data" by gtadb.org and its contributors, gtageolib
// (https://github.com/rolux/gtageolib), licensed CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).
// Changed: pieces of one place put together, positions rounded to metres. This file stays under CC BY 4.0.
#pragma once
#include <cstdint>

namespace vhstreet {
struct Place { const char* name; int parent; };                                  // parent: the town or county it lies in, -1: none
struct Border { uint16_t first, count; int16_t x0, y0, x1, y1; uint8_t place; };  // corners first ... first + count - 1, closed; the box around them
struct Corner { int16_t x, y; };                                                 // metres, x east, y north
"""


def read(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    for key in ("fields", "strings", "nodes", "pieces"):
        if key not in data:
            raise SystemExit(f"{path.name}: no '{key}' in it")
    return data


def address(data, piece):
    return {field: data["strings"][v] for field, v in zip(data["fields"], piece["properties"]) if v is not None}


def build(data):
    """-> (places [(name, parent index)], borders [(place index, [(x, y), ...])])"""
    votes, edges = collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter)
    for piece in data["pieces"]:
        at = address(data, piece)
        if COUNTY not in at:
            continue  # the open sea
        chain = [at[f] for f in FINEST_FIRST if f in at and (f != AREA or TOWN not in at)]  # finest first; an area beside a town is its other name
        name = chain[0]
        for child, above in zip(chain, chain[1:]):
            if child != above:
                votes[child][above] += 1
        votes[at[COUNTY]][None] += 1
        for polygon in piece["polygons"]:
            for ring in polygon:
                corners = [tuple(round(v) for v in data["nodes"][i][:2]) for i in ring]
                corners = [c for i, c in enumerate(corners) if c != corners[i - 1]]
                for a, b in zip(corners, corners[1:] + corners[:1]):
                    edges[name][min(a, b), max(a, b)] += 1
    # a lake can lie in two counties: the one with more pieces of it counts
    parents = {name: min(v, key=lambda above: (-v[above], above or "")) for name, v in votes.items()}
    order = sorted(parents)
    index = {name: i for i, name in enumerate(order)}
    places = [(name, index[parents[name]] if parents[name] else -1) for name in order]
    borders = []
    for name in order:
        borders += [(index[name], ring) for ring in rings({e for e, n in edges[name].items() if n % 2})]
    return places, borders


def rings(edges):
    """Edges in any order -> closed rows of corners. Every corner has an even number of edges, so a walk always comes back."""
    near = collections.defaultdict(set)
    for a, b in edges:
        near[a].add(b)
        near[b].add(a)
    out = []
    while edges:
        start = min(edges)[0]
        row, here = [start], start
        while True:
            there = min(near[here])
            near[here].discard(there)
            near[there].discard(here)
            edges.discard((min(here, there), max(here, there)))
            if there == start:
                break
            row.append(there)
            here = there
        # a corner in the middle of a straight line says nothing
        keep = [p for i, p in enumerate(row) if (p[0] - row[i - 1][0]) * (row[(i + 1) % len(row)][1] - p[1]) != (p[1] - row[i - 1][1]) * (row[(i + 1) % len(row)][0] - p[0])]
        if len(keep) > 2:
            out.append(keep)
    return out


def text_of(places, borders):
    out, corners = [HEAD, "inline const Place kPlaces[] = {"], []
    out += [f'    {{"{name}", {parent}}},' for name, parent in places]
    out += ["};", "", "inline const Border kBorders[] = {"]
    for place, ring in borders:
        xs, ys = [p[0] for p in ring], [p[1] for p in ring]
        out.append(f"    {{{len(corners)}, {len(ring)}, {min(xs)}, {min(ys)}, {max(xs)}, {max(ys)}, {place}}},")
        corners += ring
    out += ["};", "", "inline const Corner kCorners[] = {"]
    out += ["    " + " ".join(f"{{{x}, {y}}}," for x, y in corners[i:i + 12]) for i in range(0, len(corners), 12)]
    return "\n".join(out + ["};", "}  // namespace vhstreet", ""])


def inside(ring, x, y):
    odd = False
    for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
        if (ay > y) != (by > y) and x < ax + (y - ay) * (bx - ax) / (by - ay):
            odd = not odd
    return odd


def beside(ring, x, y):
    best = float("inf")
    for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
        best = min(best, (ax + t * dx - x) ** 2 + (ay + t * dy - y) ** 2)
    return best


def place_at(borders, x, y, most=300.0):
    """The rule for the C++ side, too: inside an odd number of borders of a place, else the nearest border within `most` metres, else -1."""
    count = collections.Counter(place for place, ring in borders if inside(ring, x, y))
    found = [p for p, n in count.items() if n % 2]
    if found:
        return found[0]
    near = min(((beside(ring, x, y), place) for place, ring in borders), default=(float("inf"), -1))
    return near[1] if near[0] <= most * most else -1


def problems(places, borders):
    out, names = [], [p[0] for p in places]
    if len(set(names)) != len(names) or len(names) > 255:
        out.append("a name twice, or more than 255 places")
    for i, (name, parent) in enumerate(places):
        steps, up = 0, i
        while up >= 0 and steps < 6:
            up, steps = places[up][1], steps + 1
        if up >= 0:
            out.append(f"{name}: goes round in a circle")
        if not re.fullmatch(r"[A-Za-z][A-Za-z .'-]{1,38}", name):
            out.append(f"{name}: a name the menu cannot show")
    if sum(len(r) for _, r in borders) > 65535 or any(abs(v) > 32767 for _, r in borders for p in r for v in p):
        out.append("numbers too large for the table")
    # places everybody can check on the map
    for x, y, name, above in ((-2762, -3392, "Hamlet", "Vice-Dale County"), (-6330, 4108, "Port Gellhorn", "Kelly County"), (-2372, -6130, "Key Lento", "Mariana County"), (20000, 20000, None, None)):
        at = place_at(borders, x, y)
        got = (places[at][0], places[places[at][1]][0]) if at >= 0 else (None, None)
        if got != (name, above):
            out.append(f"{x}, {y}: {got} instead of {name}, {above}")
    return out


def count_places(places, borders, path):
    count = collections.Counter()
    for line in path.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            x, y = (float(v) for v in line.split("|")[1:3])
            exact = any(inside(ring, x, y) for _, ring in borders)
            count["inside a border" if exact else "beside one" if place_at(borders, x, y) >= 0 else "nowhere"] += 1
    print(f"{path.name}:", ", ".join(f"{n} {k}" for k, n in count.most_common()))


def self_test():
    square = lambda x, y: {((x, y), (x + 10, y)), ((x + 10, y), (x + 10, y + 10)), ((x, y + 10), (x + 10, y + 10)), ((x, y), (x, y + 10))}
    one = rings(square(0, 0) ^ square(10, 0))  # two squares side by side: one border of four corners
    ok = len(one) == 1 and sorted(one[0]) == [(0, 0), (0, 10), (20, 0), (20, 10)]
    borders = [(0, one[0]), (1, [(100, 0), (110, 0), (110, 10), (100, 10)])]
    ok = ok and place_at(borders, 12, 5) == 0 and place_at(borders, 105, 5) == 1 and place_at(borders, 90, 5) == 1 and place_at(borders, 900, 5) == -1
    print("self-test", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--shapes", type=pathlib.Path, default=HERE.parent / "data" / "maps" / "geocoding.json")
    p.add_argument("--out", type=pathlib.Path, default=HERE.parent / "menu" / "region_data.h")
    p.add_argument("--places", type=pathlib.Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--self-test", action="store_true")
    a = p.parse_args()
    if a.self_test:
        return self_test()
    places, borders = build(read(a.shapes))
    faults = problems(places, borders)
    if faults:
        print("\n".join(faults))
        return 1
    text = text_of(places, borders)
    if a.check:
        same = a.out.exists() and a.out.read_text(encoding="utf-8") == text
        print(f"{a.out.name}:", "in order" if same else "not what this program writes")
        return 0 if same else 1
    shared.write_whole(a.out, text)
    print(f"{a.out.name}: {len(places)} places, {len(borders)} borders, {sum(len(r) for _, r in borders)} corners, {len(text) // 1024} KB")
    if a.places:
        count_places(places, borders, a.places)
    return 0


if __name__ == "__main__":
    sys.exit(main())
