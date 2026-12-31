#!/usr/bin/env python3
"""Makes tables of what the mod Game probe measured: the answers, the screens of the shops, the prices, the doors. The text is German, for the user.

    python -I tools/read_measurements.py <log or folder with logs> [--data out.json]

The lines it reads (written by mods-builtin/scripts/probe):
    measure: M<nr> yes|no|open <values>
    measure: data place|nr|kind|name|x y|n doors|nearest door|room n|clock
    measure: data visit|kind|place|metres|screens|x y z|street|part of town|clock|wallet before>after|account before>after|what came|seconds|by a mod
    measure: data price|kind|place|thing|dollars
    measure: data car|model|plate 0x..|stolen ..|x y z
    measure: screen <name> open|closed
    measure: data field|name|x y z|ground|loaded|small|medium|large|flat metres|best x y z|what was in the way      small to large: yes, no or open
    measure: data plane|field|model|stands|upright|moved|there|what was in the way
    measure: data sight|place|usable|what the game's sight said
    measure: data hit|with what|way|happened|named|hurt by you
    measure: data law|field|how|seconds|stars|x y
    measure: data way|field|way|held|stars again without it|a crime counts
    measure: data gate|place|x y z|locked|lockable|fixed
    measure: data pad|name|x y|map z|top|stands|upright|on its wheels|height read
    measure: data dock|name|x y|water x y|depth|surface
    measure: data land|name|kind|x y|ground|level metres|water x y|depth|doors|stars|what was in the way
    measure: data spot|kind|name|x y|map z|ground|inside
    measure: data reach|metres|ground loaded|metres to the nearest road
    mirror: VERDICT, mirror: turning: second, real mirror: ... frames late, RESULT ... Real mirror: / Reversing camera:   the rear-view mirror (M82)
    mirror-compare: STEP, AGAINST, VERDICT  the reflection of the real mirror against the game's own mirror picture (M83)
    ROUND <a or b> ...                      the rounds of the release test (docs/mod-tests.md)
Lines of 2026-12-25 have a cell less at the end: they are read, too.
and the lines "value" of mod-values.tsv, which the tests of the mods write.
A line it does not understand is counted and named, never guessed. --data writes everything as JSON for whoever builds on it.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
QUESTIONS = ROOT / "mods-builtin/scripts/probe/questions.lua"
ROUNDS = ROOT / "mods-builtin/scripts/probe/rounds.txt"
WORD = {"yes": "JA", "no": "NEIN", "open": "offen"}
GERMAN = {
    1: "Haltungen", 2: "Polizei jagt andere", 3: "Viele Personen", 4: "Begehbare Räume", 5: "Gegenstände geben und nehmen", 6: "Auto auf Auto", 7: "Dinge bleiben stehen",
    8: "Abgestellte Autos", 9: "Licht und Sirene", 10: "Bilder aufnehmen", 11: "Boote und Fahrgäste", 12: "Viertelnamen", 13: "Tiere in der Nähe", 14: "Verdienst je Stunde",
    15: "Fallschirm", 16: "Luft unter Wasser", 17: "Wer schoss, wer tötete", 18: "Wer stahl", 19: "Waffe weg, zu Fuß", 20: "Waffe weg, im Auto", 21: "Waffe weg, im Wasser",
    22: "Waffe weg, in Deckung", 23: "Neue Waffe bemerken", 24: "Eigene Tiere", 25: "Wer ein Tier tötete", 26: "Kolonne", 27: "Faustkampf endet rechtzeitig", 28: "Türen: Waffenläden",
    29: "Türen: Schießstände", 30: "Türen: Autohändler", 31: "Türen: Gemeindezentren", 32: "Türen: Ämter und Gerichte", 33: "Auto wiedererkennen", 34: "Was wo aufgeht",
    35: "Echte Preise", 36: "Tauchtiefe", 37: "Tier zerlegt", 38: "Deine eigenen Treffer", 39: "Nicht deine Treffer", 40: "Alter Treffer ist kein neuer", 41: "Mit dem Auto angefahren",
    42: "Flugplätze: Boden und Platz", 43: "Flugzeug bleibt stehen", 44: "Polizei am Flugplatz, zu Fuß", 45: "Polizei am Flugplatz, im Auto", 46: "Flugplatz-Polizei fernhalten",
    47: "Tore an Flugplätzen", 48: "Landeplätze", 49: "Anleger: Wassertiefe", 50: "Boot vor Anker", 51: "Auto einer Mod bleibt", 52: "Scheibe heruntergelassen", 53: "Motorrad und Hubschrauber am Boden",
    54: "Auto schiebt Dinge weg", 55: "Ist ein Platz frei", 56: "Hände dauerhaft hoch", 57: "Wer sieht wen", 58: "Polizist sieht deine Waffe", 59: "Fester Boden an Treffpunkten",
    60: "Aus dem Hubschrauber", 61: "Dinge unter Wasser", 62: "Boden in 150 m", 63: "Tür abschließen", 64: "Munition setzen", 65: "Puste beim Laufen", 66: "Laden erkannt",
    67: "Fahrspur der Pfeile", 68: "Hupe", 69: "Eigener Bildschirm statt des Spiels", 70: "Mission erkannt", 71: "Abgenutzte Bremsen", 72: "Land, Stellplätze und Anleger zum Kauf", 73: "Hupe durch eine Mod", 74: "Ins Auto einsteigen", 75: "Elektroschocker", 76: "Straßen nach einem Sprung", 77: "Die Sicht schwankt",
}
# What follows: (yes, no). Which switch or package the answer decides. Unclear never decides anything.
FOLLOWS = {
    1: ("Haltungen freigeben", "Haltungen aus der Liste nehmen, die nicht liefen"),
    3: ("Straßenleben darf 18 bis 24 Personen stellen", "Straßenleben auf weniger Personen begrenzen"),
    15: ("Fallschirm für Culture und City jobs nutzbar", "kein Sprung mit Fallschirm anbieten"),
    16: ("Atemluft beim Tauchen einstellbar", "Tauchen ohne längere Luft"),
    17: ("Bug 8: Täter wird erkannt", "Bug 8: nur eigene Beobachtung, kein Eintrag"),
    18: ("gestohlene Autos dem Dieb zuordnen", "Diebstahl nur über den eigenen Griff zählen"),
    27: ("Faustkämpfe in der Arena freigeben", "Kampf früher abbrechen"),
    38: ("Bug 8: eigene Tötungen eintragen", "Bug 8: nicht eintragen, der Name ist nicht sicher"),
    39: ("Bug 8: fremde Taten bleiben draußen", "Bug 8 bleibt offen: Fremdes würde dir angerechnet"),
    40: ("Bug 8: der Verfolgung zuordnen", "Bug 8: nicht der Verfolgung zuordnen"),
    41: ("Unfälle mit Verletzten eintragen", "Unfälle nicht als Tat eintragen"),
    42: ("my-plane: alle Flugplätze als Stellplatz", "my-plane: nur Plätze mit ja in der Tabelle FLUGPLÄTZE"),
    43: ("my-plane: Flugzeuge stehen lassen", "my-plane: beim Zurückkommen neu hinstellen"),
    44: ("my-plane: Ausweis am Tor nötig, siehe M46", "my-plane: zu Fuß ist kein Schutz nötig"),
    45: ("my-plane: auch im Auto schützen", "my-plane: im Auto ist kein Schutz nötig"),
    46: ("my-plane und Immobilien: den Weg mit ja und Verbrechen ja einschalten", "my-plane: Zutritt ohne Polizei aus lassen"),
    47: ("my-plane: Ausweis am echten Tor", "my-plane: Ausweis an einer Marke statt am Tor"),
    48: ("Hubschrauber auf Landeplätzen anbieten", "nur Plätze mit ja in der Tabelle LANDEPLÄTZE"),
    49: ("my-boat und Immobilien: alle Anleger", "nur Anleger mit genug Tiefe in der Tabelle ANLEGER"),
    50: ("my-boat: Boot vor Anker liegen lassen", "my-boat: Boot festhalten oder neu hinstellen"),
    51: ("Autohandel und Markt: Autos stehen lassen", "Autos beim Zurückkommen neu hinstellen"),
    52: ("car-care: Scheiben dürfen gelesen werden", "car-care: offene Scheibe nicht als kaputt zählen"),
    53: ("Landung über die Räder erkennen", "Landung über Höhe und Tempo erkennen"),
    54: ("Autos schieben Dinge weg: nach jedem Auto neu hinstellen", "Dinge bleiben stehen, Autos fahren hindurch: Deko, kein Hindernis"),
    55: ("freie Plätze aus der Ferne wählen", "erst in der Nähe prüfen"),
    56: ("Hände hoch ohne Erneuern", "Hände hoch alle paar Sekunden erneuern"),
    57: ("Sicht der Polizei nutzen", "Sicht nur über Entfernung"),
    58: ("gun-law: das Spiel reagiert selbst", "gun-law: eigene Reaktion einschalten"),
    59: ("alle Treffpunkte bleiben", "Orte ohne Boden aus der Liste nehmen"),
    60: ("Absprung aus dem Hubschrauber anbieten", "keinen Absprung anbieten"),
    61: ("Schätze unter Wasser möglich", "Dinge nur an der Oberfläche"),
    62: ("Dinge außer Sicht hinstellen", "erst hinstellen, wenn du nah bist"),
    63: ("Türen abschließen: Immobilien, Ämter, doors", "Türen nicht abschließen"),
    64: ("Munition setzen: sandbox-guns, gun-law", "Munition nicht anbieten"),
    65: ("Puste des Spiels lesen: needs, body-feel", "eigene Puste rechnen"),
    66: ("Mods folgen deinem Spielstand", "Stände der Mods nachbessern, vor der Veröffentlichung"),
    67: ("Pfeile liegen richtig", "Spurversatz der Pfeile ändern"),
    68: ("Hupe spricht Leute an", "eigene Taste für die Hupe"),
    69: ("eigene Bildschirme in Läden an", "eigene Bildschirme in Läden aus lassen"),
    70: ("Mods halten in Missionen still", "vor der Veröffentlichung beheben"),
    71: ("car-care: abgenutzte Bremsen bleiben an", "car-care: Bremswirkung ändern oder nur den Wert zeigen"),
    72: ("home und my-plane: alle Orte dürfen im Angebot bleiben", "home: Orte ohne Platz, ohne Wasser oder mit Polizei aus grounds.txt nehmen oder verschieben, siehe Tabelle LAND"),
    76: ("Wartezeit nach einem Sprung auf den längsten Wert setzen", "Eingänge der Orte fest hinterlegen, siehe Zeilen data road"),
    77: ("Schwanken und Zittern über die eigene Kameradrehung bauen", "Schwanken und Zittern weglassen, nur Herzschlag und Farbe zeigen"),
    75: ("Elektroschocker im Polizeidienst freigeben", "police-duty: Schocker nicht mehr anbieten"),
    74: ("Mods lassen Leute auf dem gefundenen Weg einsteigen", "alle Mods: zur Tür gehen lassen und dann hineinsetzen"),
    73: ("Mods dürfen hupen", "keine Mod hupt selbst; nur deine eigene Hupe zählt"),
    80: ("Ladereihenfolge freigeben", "Zeilen mod loader, mod profile und mod order lesen"),
    82: ("echter Spiegel bleibt die Voreinstellung", "Spiegel nachbessern, siehe SPIEGEL"),
    83: ("Das eigene Spiegelbild des Spiels bleibt als Auswahl, siehe SPIEGELVERGLEICH", "die Auswahl wieder herausnehmen, siehe SPIEGELVERGLEICH"),
    81: ("Mods in einem Bild einschalten", "Mods nacheinander einschalten"),
}
# The verdicts of the comparison of the mirrors: what is asked, then yes, no and open.
COMPARED = {
    "whole glass": ("Ganzer Spiegel gefüllt", "ja, links, Mitte und rechts", "nein, nur ein Teil davon", "nicht sicher"),
    "ground": ("Boden unter dem Horizont", "ja, die Straße und das Auto dahinter sind zu sehen", "nein, dort fehlt das Bild", "nicht sicher"),
    "sharper": ("Schärfer als die Spiegelung", "ja", "nein", "nicht sicher, bitte die Bilder vergleichen"),
    "cost": ("Kosten an Bildrate", "vertretbar", "zu hoch", "nicht gemessen"),
    "steady": ("Hält nach Menü und Blick zurück", "ja, auch die Spiegelung kam zurück", "nein", "nicht gemessen"),
}
OVERALL = {"KEEP": "BEHALTEN", "REMOVE": "ENTFERNEN", "LOOK": "ANSEHEN, noch keine Entscheidung"}
KINDS = {
    "shop": "Laden", "snack": "Imbiss", "food": "Restaurant", "bar": "Bar", "clothes": "Kleidung", "hair": "Friseur", "tattoo": "Tattoo", "gun": "Waffenladen", "pawn": "Pfandhaus",
    "electronics": "Elektronik", "gas": "Tankstelle", "charger": "Ladesäule", "wash": "Waschanlage", "repair": "Werkstatt", "dealer": "Autohändler", "rental": "Autovermietung",
    "atm": "Geldautomat", "bank": "Bank", "hotel": "Hotel", "pharmacy": "Apotheke", "hospital": "Krankenhaus", "gym": "Fitnessstudio", "unknown": "unbekannter Ort",
    "range": "Schießstand", "civic": "Amt", "court": "Gericht", "plane": "Flugplatz", "heli": "Landeplatz", "boat": "Anleger",
}


def questions():
    """number -> (title, known verdict, known text)"""
    text = QUESTIONS.read_text(encoding="utf-8")
    out = {}
    for block in re.split(r"(?=\{nr = )", text)[1:]:
        nr = int(re.match(r"\{nr = (\d+)", block)[1])
        known = re.search(r'known = \{"(\w+)", "([^"]*)"\}', block)
        out[nr] = (re.search(r'title = "([^"]*)"', block)[1], *(known.groups() if known else (None, None)))
    return out


def rounds():
    """number -> (round, seconds, who, title, who waits)"""
    out = {}
    for line in ROUNDS.read_text(encoding="utf-8").splitlines():
        c = line.split("|")
        if len(c) >= 5 and c[0].isdigit():
            out[int(c[0])] = (c[1], int(c[2]), c[3], c[4], c[5] if len(c) > 5 else "")
    return out


def stands():
    """numbers of the questions whose measuring was changed (rounds.txt, "stand|<n>|<numbers>")"""
    return {int(nr) for m in re.finditer(r"^stand\|\d+\|([\d ]+)$", ROUNDS.read_text(encoding="utf-8"), re.M) for nr in m[1].split()}


def logs(path):
    if path.is_dir():
        return sorted((p for p in path.rglob("*") if (p.suffix.lower() in (".log", ".txt") or p.name == "mod-values.tsv") and p.is_file()), key=lambda p: (p.stat().st_mtime, p.name))
    return [path]


def number(text):
    found = re.search(r"-?\d+(?:\.\d+)?", text)
    return float(found[0]) if found else None


def pair(text):
    a, b = text.split(">")
    return int(a), int(b)


def yes(text):
    if text not in ("yes", "no"):
        raise ValueError(text)
    return text == "yes"


def maybe(text):
    return None if text == "open" else yes(text)


def floats(text):
    return None if text == "none" else [float(v) for v in text.split()]


def one(text):
    return None if text == "none" else float(text)


def said_of(words):  # a cell that begins with words of its own
    return lambda text: text.removeprefix(words).removeprefix(words.rstrip())


# the lines "data ..." that are a plain table: name -> (cell, how it is read) ...
TABLES = {
    "field": (("name", str), ("at", floats), ("ground", one), ("loaded", yes), ("small", maybe), ("medium", maybe), ("large", maybe), ("flat", int), ("best", floats), ("why", str)),
    "plane": (("name", str), ("model", str), ("stands", yes), ("upright", float), ("moved", float), ("there", yes), ("why", str)),
    "sight": (("name", str), ("usable", yes), ("said", str)),
    "hit": (("weapon", str), ("way", str), ("happened", yes), ("named", str), ("hurt", yes)),
    "law": (("name", str), ("how", str), ("seconds", one), ("stars", int), ("at", floats)),
    "way": (("name", str), ("way", str), ("held", maybe), ("again", str), ("crime", str)),
    "gate": (("name", str), ("at", floats), ("state", str), ("lockable", yes), ("fixed", yes)),
    "pad": (("name", str), ("at", floats), ("map_z", float), ("top", one), ("stands", yes), ("upright", float), ("wheels", yes), ("height", float)),
    "dock": (("name", str), ("at", floats), ("water", floats), ("depth", float), ("surface", one)),
    "land": (("name", str), ("kind", str), ("at", floats), ("ground", one), ("level", int), ("water", floats), ("depth", float), ("doors", int), ("stars", int), ("why", str)),
    "spot": (("kind", str), ("name", str), ("at", floats), ("map_z", float), ("ground", one), ("inside", yes)),
    "reach": (("metres", int), ("loaded", yes), ("road", one)),
    "aim": (("track", str),),
    "mouse": (("gun", said_of("gun in hand ")), ("ready", said_of("ready to shoot ")), ("shot", said_of("shot "))),
    "bullets": (("weapon", said_of("gun ")), ("pictures", said_of("pictures with a shot ")), ("rounds", said_of("rounds ")), ("struck", said_of("a bullet struck within 1 m of them ")), ("sight", said_of("clear sight "))),
    "road": (("name", str), ("known", str), ("after", said_of("after ")), ("first", said_of("first answer ")), ("last", said_of("last answer ")), ("around", said_of("from the sides and higher "))),
}
NEWER = {"field": "-", "plane": "-", "dock": "none", "land": "-"}  # the last cell came later: what stands there in older logs
ROUND = re.compile(r"\bROUND ([ab]) (.+)$")


def heard(d, text):
    """One line of a round. Of each question the last word counts."""
    which, said = ROUND.search(text).groups()
    r = d["rounds"].setdefault(which, {"blocks": 0, "stopped": [], "left": None, "waits": []})
    if m := re.match(r"question (\d+) begun$", said):
        if int(m[1]) in stands():  # what an older way of measuring said counts for nothing once it is measured again
            d["answers"].pop(int(m[1]), None)
    if said.startswith("begun:"):
        r["blocks"] += 1
    elif m := re.match(r"question (\d+) begun$", said):
        d["asked"].setdefault(int(m[1]), {"how": None, "seconds": 0})["how"] = "begun"
    elif m := re.match(r"question (\d+) done: (answered|unclear|skipped) (\d+) s$", said):
        d["asked"][int(m[1])] = {"how": m[2], "seconds": int(m[3])}
    elif m := re.match(r"over: \d+ answered, \d+ unclear, \d+ skipped, (\d+) left$", said):
        r["left"] = int(m[1])
    elif said.startswith("stopped: "):
        r["stopped"].append(said[9:])
    elif said.startswith("waits: "):
        r["waits"].append(said[7:])
    elif not said.startswith("alive "):
        raise ValueError(said)


def read(files):
    d = {"answers": {}, "places": [], "visits": [], "prices": [], "cars": [], "screens": {}, "not_understood": [], "rounds": {}, "asked": {}, "why_skipped": {}, "values": {}, "mirror": {"verdict": None, "turning": [], "late": [], "results": []}, "mirror_compare": {}, "pictures": [], **{name: [] for name in TABLES}}
    for path in files:
        if path.name == "mod-values.tsv":
            for line in path.read_text(encoding="utf-8", errors="replace").splitlines()[1:]:
                cells = line.split("\t")
                if len(cells) == 4 and cells[2] == "value":
                    what, _, value = cells[3].partition(" = ")
                    d["values"].setdefault(cells[0], {})[what] = value
            continue
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            if m := re.search(r"mirror: VERDICT (.+)$", line):
                d["mirror"]["verdict"] = m[1]
            elif m := re.search(r"mirror: turning: (second \d+: .+)$", line):
                d["mirror"]["turning"].append(m[1])
            elif m := re.search(r"real mirror: (.*frames late.*)$", line):
                d["mirror"]["late"].append(m[1])
            elif re.search(r"STEP mirrorcompare: begin$", line):
                d["mirror_compare"] = {}  # the newest run counts, whole
            elif m := re.search(r"mirror-compare: (STEP|AGAINST) (.+)$", line):
                d["mirror_compare"].setdefault("numbers", []).append(f"{m[1]} {m[2]}")
            elif m := re.search(r"mirror-compare: VERDICT overall (KEEP|REMOVE|LOOK): (.+)$", line):
                d["mirror_compare"]["overall"] = (m[1], m[2])
            elif m := re.search(r"mirror-compare: VERDICT ([a-z ]+) (yes|no|open): (.+)$", line):
                d["mirror_compare"].setdefault("said", {})[m[1]] = (m[2], m[3])
            elif "mirror-compare: MADE-UP" in line:
                d["mirror_compare"]["made_up"] = True
            elif m := re.search(r"RESULT (PASS|FAIL|LOOK|SKIP) ((?:Real mirror|Reversing camera): .+)$", line):
                d["mirror"]["results"].append((m[1], m[2]))
            if ROUND.search(line):
                try:
                    heard(d, line.strip())
                except ValueError:
                    d["not_understood"].append(f"{path.name}: {line.strip()[:160]}")
                continue
            if m := re.search(r"rounds: M(\d+) is skipped, (.+)$", line):
                d["why_skipped"][int(m[1])] = m[2].removesuffix(". It is asked when a package brings it")
                continue
            if m := re.search(r"rounds: left out, they ended the game twice:(.+)$", line):
                for nr in re.findall(r" (\d+) \(", m[1]):
                    d["why_skipped"][int(nr)] = "beendete das Spiel zweimal"
                continue
            at = line.find("measure: ")
            if at < 0:
                continue
            said = line[at + 9:].strip()
            try:
                if m := re.match(r"M(\d+) (yes|no|open) ?(.*)$", said):
                    nr, verdict, text = int(m[1]), m[2], m[3]
                    old = d["answers"].get(nr)
                    if not (old and verdict == "open" and old["answer"] != "open"):  # a yes or a no stays when a later run could not tell
                        d["answers"][nr] = {"answer": verdict, "values": text, "log": path.name}
                elif said.startswith("data "):
                    what, *cells = said[5:].split("|")
                    if what == "place":
                        nr, kind, name, spot, doors, door, room, clock = cells
                        x, y = map(float, spot.split())
                        near = re.match(r"([\d.]+) m, (locked|not locked), at (\S+) (\S+) (\S+)$", door)
                        if door != "none" and not near:
                            raise ValueError("door")
                        d["places"].append({"question": int(nr), "kind": kind, "name": name, "x": x, "y": y, "doors": int(number(doors)), "room": room.removeprefix("room "), "clock": clock,
                                            "door": {"metres": float(near[1]), "locked": near[2] == "locked", "x": float(near[3]), "y": float(near[4]), "z": float(near[5])} if near else None})
                    elif what == "visit":
                        kind, name, far, screens, spot, street, area, clock, wallet, account, came, seconds, mod = cells
                        (a, b), (c, e) = pair(wallet), pair(account)
                        d["visits"].append({"kind": kind, "place": name, "metres": int(far), "screens": [] if screens == "none" else screens.split(), "at": [float(v) for v in spot.split()], "street": street,
                                            "area": area, "clock": clock, "wallet": [a, b], "account": [c, e], "paid": a + c - b - e, "came": came, "seconds": int(seconds), "by_mod": mod != "no mod"})
                    elif what == "price":
                        kind, name, thing, dollars = cells
                        d["prices"].append({"kind": kind, "place": name, "thing": thing, "dollars": int(dollars)})
                    elif what == "car":
                        model, plate, stolen, spot = cells
                        d["cars"].append({"model": model, "plate": plate.removeprefix("plate "), "stolen": stolen.removeprefix("stolen "), "at": [float(v) for v in spot.split()]})
                    elif what in TABLES:
                        if what in NEWER and len(cells) == len(TABLES[what]) - 1:
                            cells.append(NEWER[what])
                        if len(cells) != len(TABLES[what]):
                            raise ValueError(what)
                        d[what].append({name: how(cell) for (name, how), cell in zip(TABLES[what], cells)})
                    else:
                        raise ValueError(what)
                elif m := re.match(r"screen (\S+) (open|closed)$", said):
                    if m[2] == "open":
                        d["screens"][m[1]] = d["screens"].get(m[1], 0) + 1
            except (ValueError, TypeError):  # the line is cut off, or another version wrote it
                d["not_understood"].append(f"{path.name}: {said[:160]}")
    return d


def table(head, rows):
    if not rows:
        return "  (nichts)"
    rows = [[str(c) for c in r] for r in rows]
    wide = [max(len(r[i]) for r in [head, *rows]) for i in range(len(head) - 1)]  # the last column runs free
    show = lambda r: "  " + "  ".join([*(c.ljust(w) for c, w in zip(r, wide)), r[-1]]).rstrip()
    return "\n".join([show(head), "  " + "-" * (sum(wide) + 2 * len(wide) + len(head[-1])), *map(show, rows)])


HOW = {"answered": "gelaufen", "unclear": "gelaufen, unklar", "skipped": "übersprungen", "begun": "abgebrochen", None: "nicht gelaufen"}


def j(ok):
    return "offen" if ok is None else "ja" if ok else "nein"


def newest(rows, *keys):
    return list({tuple(str(r[k]) for k in keys): r for r in rows}.values())


def compared(c, pictures):
    """The comparison of the two pictures of the mirror, in plain words. Without a verdict it is no pass."""
    out = ["", "SPIEGELVERGLEICH: die Spiegelung (A) gegen das eigene Spiegelbild des Spiels (B)", ""]
    if c.get("made_up"):
        out += ["  ERFUNDENE BILDER: das war nur eine Probe ohne das Spiel", ""]
    word, why = c.get("overall", (None, ""))
    said = c.get("said", {})
    back = re.search(r"it went back to the reflection by itself (once|\d+ times): ([^;]+)", why)
    faults = re.match(r"(\d+) faults$", why)
    reasons = []
    if back:
        reasons.append(f"das Spiel zeigte sein Bild nicht und die Spiegelung kam von selbst zurück ({'einmal' if back[1] == 'once' else back[1].replace('times', 'mal')}: {back[2]})")
    if faults:
        reasons.append(f"{faults[1]} Fehler dabei")
    if word == "KEEP":
        reasons.append("alles gemessen und in Ordnung")
    elif word and not (word == "REMOVE" and reasons):
        want = "no" if word == "REMOVE" else None
        for what, (head, _, no, unsure) in COMPARED.items():
            answer = said.get(what, ("open", ""))[0]
            if answer == want or want is None and answer != "yes":
                reasons.append(f"{head}: {no if answer == 'no' else unsure}")
        if drawn := re.search(r"(?:drawn|drew it) in (\d+) % of the pictures only", why):
            reasons.append(f"das Spiel zeichnete es nur in {drawn[1]} % der Bilder")
    out.append("  ERGEBNIS: " + (f"{OVERALL[word]}. Grund: {'; '.join(reasons) or why}" if word else "keines, der Vergleich kam nicht bis zum Ende"))
    out.append("")
    rows = []
    for what, (head, yes, no, unsure) in COMPARED.items():
        answer, values = said.get(what, ("open", "nicht gelaufen"))
        rows.append((head, {"yes": yes, "no": no, "open": unsure}[answer], values))
    out.append(table(("Frage", "Antwort", "Werte"), rows))
    if c.get("numbers"):
        out += ["", "  Messungen:", *("    " + x for x in c["numbers"])]
    out += ["", "  Die Schärfe ist ohne das Rauschen gerechnet. Das letzte Wort hat dein Auge: A und B stehen in den Bildern nebeneinander" + (":" if pictures else ", sie liegen im Ordner release-test-...")]
    return out + ["    " + p for p in pictures]


def report(d, asked, listed):
    out = []
    if d["rounds"]:
        out += ["RUNDEN", ""]
        for which, r in sorted(d["rounds"].items()):
            mine = [nr for nr in d["asked"] if listed.get(nr, ("?",))[0] == which]
            out.append(f"  Runde {which.upper()}: {r['blocks']} Blöcke, " + (f"noch {r['left']} Fragen offen" if r["left"] is not None else "nicht zu Ende gekommen") + f", {len(mine)} eigene Fragen gestellt"
                       + (f". Angehalten: {'; '.join(r['stopped'])}" if r["stopped"] else "") + (f". Gewartet: {'; '.join(sorted(set(r['waits'])))}" if r["waits"] else ""))
        out.append("")
    out += ["ANTWORTEN", ""]
    rows, count, tests = [], {"yes": 0, "no": 0, "open": 0}, []
    for nr, (title, known, text) in sorted(asked.items()):
        a = d["answers"].get(nr)
        if a:
            state = WORD[a["answer"]] if a["answer"] != "open" else "unklar"
        elif known:
            a, state = {"answer": known, "values": f"schon früher beantwortet: {text}"}, WORD[known]
        else:
            ran = d["asked"].get(nr, {}).get("how")
            a = {"answer": "open", "values": d["why_skipped"].get(nr) or (HOW[ran] if ran else "")}
            state = "nicht gelaufen"
        count[a["answer"]] += 1
        rows.append((f"M{nr}", GERMAN.get(nr, title), state, a["values"]))
    for nr in sorted(set(d["answers"]) - set(asked)):
        if listed.get(nr, ("", 0, ""))[2].startswith("mod:"):
            continue
        a = d["answers"][nr]
        rows.append((f"M{nr}", listed[nr][3] if nr in listed else "?", WORD[a["answer"]], a["values"]))
    out += [table(("Nr", "Frage", "Antwort", "Werte"), rows), "", f"  {count['yes']} ja, {count['no']} nein, {count['open']} offen", "", "WAS DARAUS FOLGT", ""]
    out.append(table(("Nr", "Antwort", "Folge"), [(f"M{nr}", WORD[a["answer"]], FOLLOWS[nr][a["answer"] == "no"]) for nr, a in sorted(d["answers"].items()) if nr in FOLLOWS and a["answer"] != "open"]))
    for nr, (_, _, who, title, waits) in sorted(listed.items()):
        if who == "probe" or nr in FOLLOWS or nr not in d["asked"] and nr not in d["why_skipped"]:
            continue
        a, ran = d["answers"].get(nr), d["asked"].get(nr, {}).get("how")
        tests.append((f"M{nr}", title, d["why_skipped"].get(nr) or HOW[ran], waits or "-", a["values"] if a else ""))
    if tests:
        out += ["", "TESTS DER MODS UND DES MENÜS", "", table(("Nr", "Test", "Stand", "Wartet darauf", "Ergebnis"), tests)]
    m = d["mirror"]
    if m["verdict"] or m["results"]:
        out += ["", "SPIEGEL", "", "  VERDICT " + (m["verdict"] or "kam nicht")]
        for head, lines in (("Beim Drehen der Kamera", m["turning"]), ("Bilder zu spät", m["late"]), ("Ergebnisse", [f"{v} {t}" for v, t in m["results"]])):
            if lines:
                out += [f"  {head}:", *("    " + x for x in lines)]
        out.append("  Schärfe wird nicht gemessen: bitte die Bilder ansehen" + (":" if d["pictures"] else ", sie liegen im Ordner release-test-..."))
        out += ["    " + p for p in d["pictures"] if "mirror-compare" not in p]
    if d["mirror_compare"]:
        out += compared(d["mirror_compare"], [p for p in d["pictures"] if "mirror-compare" in p])
    if d["field"]:
        out += ["", "FLUGPLÄTZE", "", table(("Flugplatz", "Boden da", "klein", "mittel", "groß", "eben", "Bester Platz", "Im Weg"),
                [(f["name"], j(f["loaded"]), j(f["small"]), j(f["medium"]), j(f["large"]), f"{f['flat']} m", " ".join(f"{v:.1f}" for v in f["best"]), f["why"]) for f in newest(d["field"], "name")])]
    if d["plane"]:
        out += ["", "FLUGZEUGE ABGESTELLT", "", table(("Flugplatz", "Modell", "steht", "verschoben", "noch da", "Im Weg"), [(p["name"], p["model"], j(p["stands"]), f"{p['moved']:.1f} m" if p["moved"] >= 0 else "-", j(p["there"]), p["why"]) for p in newest(d["plane"], "name")])]
    if d["hit"]:
        ways = {"your controls": "deine Steuerung", "the task": "Aufgabe", "none": "kein Schuss", "made by the mod": "von der Mod, zählt nicht"}
        out += ["", "EIGENE TREFFER", "", table(("Womit", "Weg", "tot", "Das Spiel nennt"), [({"gun": "Waffe", "fists": "Fäuste"}.get(h["weapon"], "nur eine Kugel in deinem Namen"), ways.get(h["way"], h["way"]), j(h["happened"]), {"you": "dich", "nobody": "niemand"}.get(h["named"], "jemand anderen")) for h in newest(d["hit"], "weapon")])]
    for a in d["aim"][-1:]:
        out += ["", "  Wohin gezielt wurde (Seite/Höhe im Bogenmaß, Entfernung, Gesundheit):", "    " + a["track"]]
    for m in d["mouse"][-1:]:
        out.append(f"  Waffe in der Hand {j(m['gun'] == 'yes')}, schussbereit {j(m['ready'] == 'yes')}, geschossen {j(m['shot'] == 'yes')}")
    for r in d["bullets"][-1:]:
        out.append(f"  Bilder mit Schuss {r['pictures']}, Munition {r['rounds'].replace('then', 'dann')}, Einschlag bis 1 m neben der Person {r['struck'].replace('within', 'bis').replace('yes', 'ja').replace('no', 'nein')}, freie Sicht {j(r['sight'] == 'yes')}")
    if d["road"]:
        out += ["", "STRASSEN NACH EINEM SPRUNG", "", table(("Ort", "Straße bekannt", "nach", "erste Antwort", "letzte Antwort", "von den Seiten und höher"), [(p["name"], j(p["known"] == "known"), p["after"], p["first"], p["last"], p["around"] or "-") for p in newest(d["road"], "name")])]
    if d["law"]:
        out += ["", "POLIZEI AN FLUGPLÄTZEN", "", table(("Flugplatz", "Wie", "Erster Stern"), [(p["name"], "im Auto" if p["how"] == "in a car" else "zu Fuß", f"nach {p['seconds']:.0f} s" if p["seconds"] is not None else "keiner") for p in newest(d["law"], "name", "how")])]
    if d["way"]:
        ways = {"highest level 0": "Höchststufe 0", "police ignore you": "Polizei beachtet dich nicht", "everyone ignores you": "alle beachten dich nicht", "stars wiped at once": "Sterne sofort löschen", "none": "ohne alles"}
        out += ["", "POLIZEI FERNHALTEN", "", table(("Flugplatz", "Weg", "hält", "Verbrechen zählt"), [(p["name"], ways.get(p["way"], p["way"]), j(p["held"]) if p["way"] != "none" else "Stern kam wieder" if p["again"] == "yes" else "kein Stern", {"yes": "ja", "no": "nein"}.get(p["crime"], "-")) for p in newest(d["way"], "name", "way")])]
    if d["gate"]:
        states = {"locked": "zu", "not locked": "offen", "not told": "unbekannt", "locked and opened again": "schließt und öffnet", "unlocked and locked again": "öffnet und schließt", "does not follow": "folgt nicht"}
        out += ["", "TORE UND TÜREN", "", table(("Ort", "Stelle", "Zustand", "abschließbar"), [(p["name"], " ".join(f"{v:.1f}" for v in p["at"]), states.get(p["state"], p["state"]), j(p["lockable"])) for p in newest(d["gate"], "name", "at")])]
    if d["pad"]:
        out += ["", "LANDEPLÄTZE", "", table(("Platz", "Höhe", "steht", "auf den Rädern"), [(p["name"], f"{p['top']:.1f}" if p["top"] is not None else "kein Boden", j(p["stands"]), j(p["wheels"])) for p in newest(d["pad"], "name", "at")])]
    if d["dock"]:
        out += ["", "ANLEGER", "", table(("Anleger", "Tiefe", "Stelle im Wasser", "Wasserhöhe"), [(p["name"], f"{p['depth']:.1f} m" if p["water"] else "kein Wasser gefunden", " ".join(f"{v:.1f}" for v in p["water"] or []), f"{p['surface']:.1f}" if p["surface"] is not None else "-") for p in newest(d["dock"], "name", "at")])]
    if d["land"]:
        sorts = {"airstrip": "Flugplatz", "helipad": "Landeplatz", "hangar": "Stellplatz", "dock": "Anleger", "boathouse": "Bootshaus", "shop": "Laden", "plot": "Grundstück"}
        out += ["", "LAND, STELLPLÄTZE UND ANLEGER DER AGENTUR", "", table(("Ort", "Art", "Boden", "eben und frei", "Wasser", "Türen", "Polizei"), [
            (p["name"], sorts.get(p["kind"], p["kind"]), f"{p['ground']:.1f}" if p["ground"] is not None else "keiner", f"{p['level']} m" if p["level"] else "-", f"{p['depth']:.1f} m" if p["water"] else "-", p["doors"], f"{p['stars']} Sterne" if p["stars"] else "nein") for p in newest(d["land"], "name", "at")])]
    if d["spot"]:
        off = [p for p in newest(d["spot"], "name", "at") if p["ground"] is None or abs(p["ground"] - p["map_z"]) > 2]
        out += ["", "TREFFPUNKTE OHNE FESTEN BODEN IN DER HÖHE DER KARTE", "", table(("Art", "Ort", "Karte", "Boden"), [(KINDS.get(p["kind"], p["kind"]), p["name"], f"{p['map_z']:.0f}", f"{p['ground']:.1f}" if p["ground"] is not None else "keiner") for p in off])]
    if d["reach"]:
        out += ["", "WIE WEIT BODEN UND STRASSEN BEKANNT SIND", "", table(("Entfernung", "Boden geladen", "nächste Straße"), [(f"{p['metres']} m", j(p["loaded"]), f"{p['road']:.0f} m" if p["road"] is not None else "keine") for p in newest(d["reach"], "metres")])]
    out += ["", "WELCHER BILDSCHIRM WO AUFGEHT", ""]
    kinds = {}
    for v in d["visits"]:
        k = kinds.setdefault(v["kind"], {"n": 0, "screens": set()})
        k["n"] += 1
        k["screens"] |= set(v["screens"])
    out.append(table(("Art", "Besuche", "Bildschirme"), [(KINDS.get(k, k), v["n"], ", ".join(sorted(v["screens"])) or "keiner") for k, v in sorted(kinds.items())]))
    missing = [KINDS[k] for k in list(KINDS)[:22] if k not in kinds]
    out += ["", "  Noch nicht besucht: " + (", ".join(missing) or "nichts"), "", "PREISE", ""]
    prices = {}
    for p in d["prices"]:
        prices.setdefault((p["kind"], p["thing"]), []).append(p["dollars"])
    out.append(table(("Art", "Ware", "Preis", "Käufe"), [(KINDS.get(k, k), thing, f"${min(v)}" + (f" bis ${max(v)}" if max(v) != min(v) else ""), len(v)) for (k, thing), v in sorted(prices.items())]))
    single = {(p["kind"], p["place"], p["dollars"]) for p in d["prices"]}
    rest = [v for v in d["visits"] if v["paid"] > 0 and (v["kind"], v["place"], v["paid"]) not in single]
    out += ["", "  Bezahlt, aber nicht genau eine neue Ware:", table(("Art", "Ort", "Betrag", "Was dazukam"), [(KINDS.get(v["kind"], v["kind"]), v["place"], f"${v['paid']}", v["came"] + (" (eine Mod nahm auch Geld)" if v["by_mod"] else "")) for v in rest])]
    out += ["", "TÜREN AN DEN ORTEN DER KARTE", ""]
    last = {(p["question"], p["name"], p["x"], p["y"]): p for p in d["places"]}  # the newest look at each place
    out.append(table(("Art", "Ort", "Türen", "Nächste Tür"), [(KINDS.get(p["kind"], p["kind"]), p["name"], p["doors"], f"{p['door']['metres']:.1f} m, {'zu' if p['door']['locked'] else 'offen'}" if p["door"] else "keine") for p in last.values()]))
    if d["values"]:
        out += ["", "WERTE AUS DEN TESTS DER MODS", ""]
        for mod, values in sorted(d["values"].items()):
            if not mod.endswith("Game probe"):  # its values are the answers above
                out += [f"  {mod}", *(f"    {what} = {value}" for what, value in values.items())]
    if d["not_understood"]:
        out += ["", f"NICHT VERSTANDEN: {len(d['not_understood'])} Zeilen", *("  " + x for x in d["not_understood"][:20])]
    return "\n".join(out)


def main(args):
    data = None
    if "--data" in args:
        i = args.index("--data")
        if i + 1 >= len(args):
            print(__doc__)
            return 2
        data = Path(args[i + 1])
        del args[i:i + 2]
    if len(args) != 1 or not Path(args[0]).exists():
        print(__doc__)
        return 2
    asked = questions()
    d = read(logs(Path(args[0])))
    if Path(args[0]).is_dir():
        d["pictures"] = [str(p) for p in sorted(Path(args[0]).rglob("*.jpg")) if re.search(r"mirror|reversing", p.name, re.I)]
    print(report(d, asked, rounds()))
    if data:
        d["questions"] = {nr: {"title": q[0], "known": q[1], "known_values": q[2]} for nr, q in asked.items()}
        data.write_text(json.dumps(d, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
        print(f"\nDaten: {data}")
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main(sys.argv[1:]))
