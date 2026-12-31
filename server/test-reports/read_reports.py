"""Fetches the numbers of one version from the server and writes an overview of its faults, in German, the most frequent one first.

Usage: python -I server/test-reports/read_reports.py [VERSION]                 the overview in this window; without VERSION: the one of this source
       python -I server/test-reports/read_reports.py [VERSION] --json          the numbers as JSON instead
       python -I server/test-reports/read_reports.py [VERSION] --to <folder>   both as files, faults-<version>.txt and .json

The secret comes from READ_SECRET in the environment; without it the program asks for it. It is no argument on purpose: those can be read by others.

Everything the server says is checked as strictly as the server checks a report (FORMAT.md): one thing that is not the format, and nothing is shown.
What is left are words of small letters, numbers and places in a program. Nothing of it is run, looked up as a file or put into a page. The words can
still be made up by a stranger who sent a report; one that this source does not know has a "?" behind it.
The server deletes a version 180 days after its opening. Your copies go the same day: the overview says when.
"""
import argparse
import datetime
import getpass
import json
import os
import pathlib
import re
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from check_server import fetch  # noqa: E402
from open_version import HERE, release_time  # noqa: E402

ANSWER_MOST = 48 << 20   # bytes. The server stops keeping samples and new words of a version at 32 MB (MOST.bytes in counter.mjs)
FAULTS_MOST, SAMPLES_MOST, SHOWN_FROM = 2000, 20, 3
VALUES_MOST = {"game": 10, "native": 50, "trail": 300}
KEEP = datetime.timedelta(days=180)
VERSION = r"[0-9]+\.[0-9]+\.[0-9]+[0-9a-z.-]{0,30}"
W = r"[a-z][a-z0-9-]{0,39}"
P = r"(?:(?:menu|hook|studio|game|layer|windows)\+[0-9a-f]{1,8}|other)"
CODE = {"crash": "[0-9a-f]{8}", "script": "nil|call|type|args|memory|time|other", "guard": W, "stall": "250|500|1000|3000"}
AT = {"crash": P, "script": rf"{W}/{W}:[1-9][0-9]{{0,4}}", "guard": W, "stall": P}
AGO = {"long": "länger davor", "5m": "bis 5 min davor", "30s": "bis 30 s davor", "5s": "bis 5 s davor"}  # oldest first
STEP = rf"row:[0-9a-f]{{8}}|(?!row(?::|$)){W}(?::{W})?"
# The words of a state and how they read. Those in ORDINARY say nothing when there is no other fault to compare with.
STATE = {
    "on": {"foot": "zu Fuß", "car": "im Auto", "bike": "auf dem Motorrad", "boat": "im Boot", "plane": "im Flugzeug", "heli": "im Hubschrauber", "other": "in etwas anderem"},
    "mission": {"yes": "in einer Mission", "no": "außerhalb einer Mission"},
    "screen": {"play": "im Spiel", "load": "beim Laden", "film": "in einer Filmszene", "pause": "in der Pause"},
    "day": {"day": "am Tag", "night": "bei Nacht"},
    "weather": {"clear": "bei klarem Himmel", "clouds": "bei Wolken", "rain": "bei Regen", "storm": "bei Sturm", "fog": "bei Nebel", "other": "bei anderem Wetter"},
    "stars": {"0": "ohne Sterne", "1-2": "mit 1-2 Sternen", "3+": "mit 3 oder mehr Sternen"},
    "fps": {"0-30": "unter 30 Bildern/s", "30-60": "bei 30-60 Bildern/s", "60+": "über 60 Bildern/s"},
    "memory": {"ok": "mit genug Speicher", "low": "bei knappem Speicher"},
    "menu": {"open": "bei offenem Menü", "closed": "bei geschlossenem Menü"},
}
SINGLE = {
    "thread": {"menu": "im Thread des Menüs", "other": "in einem anderen Thread"},
    "played": {"0-5": "in den ersten 5 Minuten", "5-30": "nach 5-30 Minuten", "30-120": "nach 30-120 Minuten", "120+": "nach mehr als 2 Stunden"},
    "foreign": {"0": "ohne fremde Mods", "1-3": "mit 1-3 fremden Mods", "4+": "mit 4 oder mehr fremden Mods"},
}
WORDS = SINGLE | STATE
ORDINARY = {("on", "foot"), ("mission", "no"), ("screen", "play"), ("day", "day"), ("weather", "clear"), ("weather", "clouds"), ("stars", "0"), ("fps", "30-60"), ("fps", "60+"), ("memory", "ok"), ("menu", "closed"),
            ("thread", "menu"), ("foreign", "0"), ("played", "5-30"), ("played", "30-120")}
LAYER = {"vodka": "VODKA", "cnf": "CNF", "other": "einem anderen Lader"}
GAME = r"(?=.{1,20}$)[0-9]+(?:\.[0-9]+)*|unknown"
KIND = {"crash": "Absturz", "script": "Fehler in einer Mod", "guard": "Schutz des Menüs", "stall": "Hänger"}
SCRIPT = {"nil": "leerer Wert", "call": "Aufruf von etwas, das keine Funktion ist", "type": "falsche Art von Wert", "args": "falsche Angaben an eine Funktion", "memory": "Speicher voll", "time": "zu lange gerechnet", "other": "anderer Fehler"}


class Refused(Exception):
    pass


# ---- the answer, checked field by field
def need(ok, what):
    if not ok:
        raise Refused(what)


def is_a(form, value):
    return isinstance(value, str) and re.fullmatch(form, value) is not None


def number(value, least, most):
    return type(value) is int and least <= value <= most


def exactly(value, names, what):
    need(isinstance(value, dict) and set(value) == set(names), what)


def once_each(pairs):
    names = [name for name, _ in pairs]
    need(len(set(names)) == len(names), "a field twice")
    return dict(pairs)


def no_other_number(_):
    raise Refused("a number that is no whole one")


def sample(s):
    exactly(s, ("stack", "trail", "state", "mods", "native", "thread"), "a sample")
    need(isinstance(s["stack"], list) and len(s["stack"]) <= 12 and all(is_a(P, p) for p in s["stack"]), "a stack")
    need(isinstance(s["mods"], list) and len(s["mods"]) <= 64 and all(is_a(W, m) for m in s["mods"]) and s["mods"] == sorted(set(s["mods"])), "the mods of a sample")
    trail = s["trail"]
    need(isinstance(trail, list) and len(trail) <= 30 and all(isinstance(t, list) and len(t) == 2 and is_a(STEP, t[0]) and is_a("|".join(AGO), t[1]) for t in trail), "a trail")
    order = [list(AGO).index(ago) for _, ago in trail]
    need(order == sorted(order), "the order of a trail")
    exactly(s["state"], STATE, "a state")
    need(all(isinstance(v, str) and (v == "unknown" or v in STATE[k]) for k, v in s["state"].items()), "a word of a state")
    need(is_a("[0-9a-f]{16}|none", s["native"]) and is_a("menu|other", s["thread"]), "native or thread")


def numbers(all_of, requests):
    exactly(all_of, ("game", "layer", "native", "mods", "trail", "more", *WORDS), "the numbers")
    exactly(all_of["more"], VALUES_MOST, "the rest of the numbers")
    need(all(number(n, 0, requests) for n in all_of["more"].values()), "the rest of the numbers")
    for field, pairs in all_of.items():
        if field == "more":
            continue
        need(isinstance(pairs, list) and all(isinstance(p, list) and len(p) == 2 and isinstance(p[0], str) and number(p[1], 1, requests) for p in pairs), field)
        need(len({word for word, _ in pairs}) == len(pairs) <= VALUES_MOST.get(field, 200), field)
        form = {"game": GAME, "layer": "|".join(LAYER), "native": "[0-9a-f]{16}|none", "mods": W, "trail": STEP}.get(field)
        need(all(re.fullmatch(form, word) if form else word in WORDS[field] or (field in STATE and word == "unknown") for word, _ in pairs), "a word of " + field)
        if field not in ("mods", "trail"):  # one of these stands in every report
            need(sum(n for _, n in pairs) + all_of["more"].get(field, 0) == requests, "the sum of " + field)


def checked(data, version):
    """The answer of the server as a value, or Refused. One mistake anywhere, and nothing of it is taken."""
    need(len(data) <= ANSWER_MOST, "too long")
    need(re.search(rb"[^\n\x20-\x5b\x5d-\x7e]", data) is None, "letters that no answer has")
    try:
        answer = json.loads(data, object_pairs_hook=once_each, parse_float=no_other_number, parse_constant=no_other_number)
    except (ValueError, RecursionError):
        raise Refused("no JSON") from None
    exactly(answer, ("ok", "version", "opened", "rest", "faults"), "the answer")
    need(answer["ok"] is True and answer["version"] == version, "another version than asked for")
    need(answer["opened"] is None or number(answer["opened"], 0, 1 << 33), "the opening")
    need(number(answer["rest"], 0, 10**6) and isinstance(answer["faults"], list) and len(answer["faults"]) <= FAULTS_MOST, "the faults")
    seen = set()
    for f in answer["faults"]:
        need(isinstance(f, dict) and number(f.get("requests"), 1, 10**6), "a fault")
        shown = f["requests"] >= SHOWN_FROM
        exactly(f, ("kind", "code", "at", "requests", "times", "numbers", "samples") if shown else ("kind", "code", "at", "requests"), "a fault")
        need(isinstance(f["kind"], str) and f["kind"] in CODE and is_a(CODE[f["kind"]], f["code"]) and is_a(AT[f["kind"]], f["at"]), "kind, code or place of a fault")
        key = (f["kind"], f["code"], f["at"])
        need(key not in seen, "a fault twice")
        seen.add(key)
        if shown:
            need(number(f["times"], f["requests"], f["requests"] * 999), "how often")
            numbers(f["numbers"], f["requests"])
            need(isinstance(f["samples"], list) and len(f["samples"]) <= min(SAMPLES_MOST, f["requests"]), "the samples")
            for s in f["samples"]:
                sample(s)
    return answer


# ---- words of this source: labels of rows, our mods, the steps
def fnv(text):
    h = 0x811C9DC5
    for b in text.encode("utf-8"):
        h = (h ^ b) * 0x01000193 & 0xFFFFFFFF
    return h


def plain(text):
    """One line without signs that move the cursor; these texts are our own."""
    return "".join(c if c.isprintable() else " " for c in text.replace("\\n", " "))


def rows(root, wanted):
    """{hash: [(English, German), ...]} for the rows in WANTED. A label is found by the hash of its English text, the keys of lang/de.txt."""
    found = {}
    if not wanted:
        return found
    wanted, texts = {int(w, 16): w for w in wanted}, {}
    for line in (root / "lang" / "de.txt").read_text(encoding="utf-8").splitlines():
        key, arrow, german = line.partition(" => ")
        if arrow and not line.startswith("#"):
            texts[key[1:] if key.startswith("\\#") else key] = german

    def look(english, german):
        if (name := wanted.get(fnv(english.replace("\\n", "\n")))) and all(plain(english) != e for e, _ in found.get(name, [])):
            found.setdefault(name, []).append((plain(english), plain(german)))

    for key, german in texts.items():
        look(key, german)
    if len(found) < len(wanted):  # "Slot #" stands for "Slot 1", "Slot 2" and so on
        for key, german in texts.items():
            for n in range(101) if key.count("#") == 1 else ():
                look(key.replace("#", str(n)), german.replace("#", str(n)))
    return found


def known_words(root):
    """(ids of our mods, words of the steps) of this source; None where it has no such list."""
    scripts, steps = root / "mods-builtin" / "scripts", root / "menu" / "fault_steps.h"
    mods = {f.parent.name for f in (*scripts.glob("*/manifest.ini"), *scripts.glob("*/parts/*/manifest.ini"))} or None
    return mods, {w.rstrip(":") for w in re.findall(rf'"({W}:?)"', steps.read_text(encoding="utf-8"))} if steps.exists() else None


# ---- the overview
class Overview:
    def __init__(self, answer, root):
        self.answer, self.faults = answer, sorted(answer["faults"], key=lambda f: (-f["requests"], f["kind"], f["code"], f["at"]))
        self.full = [f for f in self.faults if "numbers" in f]
        steps = {step for f in self.full for step, _ in f["numbers"]["trail"]} | {step for f in self.full for s in f["samples"] for step, _ in s["trail"]}
        self.rows = rows(root, {s[4:] for s in steps if s.startswith("row:")})
        self.mods, self.steps = known_words(root)
        self.sums, self.requests = {}, sum(f["requests"] for f in self.full)
        for f in self.full:
            for field, pairs in f["numbers"].items():
                for word, n in pairs if field != "more" else ():
                    self.sums[field, word] = self.sums.get((field, word), 0) + n

    def mod(self, name):
        return name if self.mods is None or name in self.mods else name + "?"

    def step(self, step):
        name, _, more = step.partition(":")
        if name == "row":
            labels = " oder ".join(f"„{german}“ ({english})" for english, german in self.rows.get(more, []))
            return "Zeile " + (labels or f"{more} (nicht in lang/de.txt)")
        if name == "row-own":
            return "Zeile mit eigenem Text"
        first = name if self.steps is None or name in self.steps else name + "?"
        return first + (":" + (self.mod(more) if name.startswith("mod") else more) if more else "")

    def title(self, f):
        if f["kind"] == "stall":
            return f"Hänger ab {f['code']} ms bei {f['at']}"
        if f["kind"] == "script":
            mod, _, place = f["at"].partition("/")
            return f"Fehler in der Mod {self.mod(mod)}, {place}: {SCRIPT[f['code']]}"
        return f"{KIND[f['kind']]} {f['code']} bei {f['at']}"

    def noticed(self, f, field, word, n):
        """Text when WORD stands with this fault much more often than with the others of this version, else None. With too few others: when it is
        frequent and not what is ordinary."""
        others = self.requests - f["requests"]
        if n < 3 or n / f["requests"] < 0.6 or word == "unknown":
            return None
        if others < 10:
            return "" if (field, word) not in ORDINARY else None
        share = (self.sums[field, word] - n) / others
        return f" (sonst {share * 100:.0f} %)" if n / f["requests"] >= share + 0.25 else None

    def runs_on(self, f):
        """The layer and the version of the game: "alle mit VODKA; nur Spiel 1.0.2.1", or how many with each."""
        of = f["requests"]
        for field, everyone, some in (("layer", lambda w: "alle mit " + LAYER[w], lambda w: "mit " + LAYER[w]),
                                      ("game", lambda w: "Spielversion immer unbekannt" if w == "unknown" else "nur Spiel " + w, lambda w: "Spielversion unbekannt" if w == "unknown" else "Spiel " + w)):
            pairs = sorted(f["numbers"][field], key=lambda p: (-p[1], p[0]))
            for word, n in pairs:
                yield (everyone(word) if n == of else f"{some(word)} {n} von {of}") + (self.noticed(f, field, word, n) or "")
        if more := f["numbers"]["more"]["game"]:
            yield f"noch andere Spielversionen {more} von {of}"

    def often(self, f, field, say, least=0.5, most=12):
        of, more = f["requests"], f["numbers"]["more"].get(field, 0)
        pairs = sorted(f["numbers"][field], key=lambda p: (-p[1], p[0]))
        shown = [(w, n) for w, n in pairs if n / of >= least][:most]
        parts = [f"{say(w)} {n} von {of}{self.noticed(f, field, w, n) or ''}" for w, n in shown]
        if len(pairs) > len(shown):
            parts.append(f"{len(pairs) - len(shown)} andere seltener")
        if more:
            parts.append(f"in {more} Sendungen auch solche, die der Server nicht mehr einzeln zählt")
        return parts

    def lines(self):
        a = self.answer
        yield f"Fehlerberichte zu VINCØ {a['version']}"
        if a["opened"] is not None:
            opened = datetime.datetime.fromtimestamp(a["opened"], datetime.timezone.utc)
            yield f"Geöffnet am {opened:%d.%m.%Y %H:%M} UTC. Der Server löscht alles dazu am {opened + KEEP:%d.%m.%Y}; lösche auch diese Kopie an dem Tag."
        few = [f for f in self.faults if "numbers" not in f]
        yield f"Verschiedene Fehler: {len(self.faults)}, davon {len(few)} in weniger als {SHOWN_FROM} Sendungen." + (f" Über der Grenze von {FAULTS_MOST}, nur gezählt: {a['rest']}." if a["rest"] else "")
        yield "Eine Sendung ist eine Sitzung. Ein ? steht hinter einem Wort, das dieser Quellstand nicht kennt: andere Version, oder erfunden."
        for i, f in enumerate(self.full, 1):
            of, counted = f["requests"], f["numbers"]
            yield ""
            yield f"{i}. {self.title(f)}"
            yield f"   in {of} Sendungen, zusammen {f['times']}-mal"
            yield "   läuft auf: " + "; ".join(self.runs_on(f))
            noticed = [(n, f"{n} von {of} {WORDS[field][word]}{how}") for field in WORDS for word, n in counted[field] if (how := self.noticed(f, field, word, n)) is not None]
            yield "   auffällig oft: " + ("; ".join(text for _, text in sorted(noticed, key=lambda x: -x[0])) or "nichts")
            for name, parts in (("Native", self.often(f, "native", lambda word: "keine" if word == "none" else word)), ("Mods an", self.often(f, "mods", self.mod)), ("Schritte davor", self.often(f, "trail", self.step))):
                if parts:
                    yield f"   {name}: " + "; ".join(parts)
            if f["samples"]:
                yield "   Beispiele:"
            for s in f["samples"]:
                times = [(AGO[ago], [self.step(step) for step, other in s["trail"] if other == ago]) for ago in AGO]
                yield "   - " + " | ".join([f"{ago}: {', '.join(what)}" for ago, what in times if what] + [KIND[f["kind"]]])
                yield "     " + ", ".join(STATE[k].get(v, f"{k} unbekannt") for k, v in s["state"].items()) + f"; {SINGLE['thread'][s['thread']]}; Native {s['native'].replace('none', 'keine')}"
                yield "     Mods: " + (", ".join(map(self.mod, s["mods"])) or "keine") + ("; Stapel: " + " < ".join(s["stack"]) if s["stack"] else "")
        if few:
            yield ""
            yield f"In weniger als {SHOWN_FROM} Sendungen (mehr gibt der Server davon nicht her):"
            for f in few:
                yield f"   {f['requests']}x {self.title(f)}"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("version", nargs="?")
    ap.add_argument("--to", type=pathlib.Path)
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--root", type=pathlib.Path, default=HERE.parent.parent)
    ap.add_argument("--local", metavar="PORT", type=int, help="a test: ask 127.0.0.1 instead")
    args = ap.parse_args()
    sys.stdout.reconfigure(errors="replace")
    rt = release_time(args.root)
    version = args.version or rt.version_id(args.root)
    if not is_a(VERSION, version):
        sys.exit("that is no version; they look like 1.0.1 or 1.0.0-preview-alpha")
    folder = args.to and args.to.resolve()
    if folder and (folder == args.root.resolve() or args.root.resolve() in folder.parents):
        sys.exit("--to: a folder outside of the source, so that nothing of it is ever published with it")
    address = f"http://127.0.0.1:{args.local}" if args.local else rt.address(args.root)
    if not args.local and not address.startswith("https://"):
        sys.exit("this source has no https address for test reports: there is nobody to ask")
    secret = os.environ.get("READ_SECRET", "")
    if not secret and all(end and end.isatty() for end in (sys.stdin, sys.stderr)):  # both: on Windows an input of nothing calls itself a terminal, too
        secret = getpass.getpass("READ_SECRET (is not shown): ")
    if not re.fullmatch(r"[!-~]+(?: [!-~]+)*", secret):
        sys.exit("READ_SECRET is not set in the environment")
    status, data = fetch(address, "/v1/faults?version=" + version, secret, ANSWER_MOST + 1)
    if status != 200:
        sys.exit(f"the server does not give the numbers ({status or 'no answer'}). Is the secret right? Is a quota of the day used up?")
    try:
        overview = Overview(checked(data, version), args.root)
    except Refused as why:
        sys.exit(f"read_reports: refused, the answer is not one of our server: {why}")
    text = "\n".join(overview.lines()) + "\n"
    labels = {name: [english for english, _ in found] for name, found in sorted(overview.rows.items())}
    as_json = json.dumps(overview.answer | {"rows": labels}, ensure_ascii=False, indent=1) + "\n"
    if folder:
        folder.mkdir(parents=True, exist_ok=True)
        for ending, what in ((".txt", text), (".json", as_json)):
            (folder / f"faults-{version}{ending}").write_text(what, encoding="utf-8", newline="\n")
        print(f"read_reports: {len(overview.faults)} faults of {version}, written to {folder}")
    else:
        print(as_json if args.json else text, end="")


if __name__ == "__main__":
    main()
