"""Finds rows the game logs prove working whose quality data is missing (ROADMAP.md P0 quality, since 2026-12-20).

Usage: python -I tools/log_evidence.py <ViceLogs folder> [<more ViceLogs folders>]

Each rule below names a row as docs/FEATURES.md lists it and a log line that only appears when the game did what the
row asks (a value read back from the game, a measured speed, a position reached) - never a line that only says a
request was sent. The report lists, per rule, how often and on which days the proof appears, and the row's maturity.
Rows with proof that are not *Stable* are the ones to mark "Confirmed in game <date> (log: ...)" in their description
(then tests/regression_test.py --update). Logs stay on your PC: the report holds dates and counts, no paths.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]

# row label in docs/FEATURES.md, the proving log line, what it proves
RULES = [
    ("Map waypoint › TELEPORT", r"teleport: Teleported to the waypoint at .* after \d+ ms", "the player arrived at the waypoint"),
    ("Teleport on map click", r"teleport on map click: new waypoint", "a map click was seen (the teleport line follows)"),
    ("Fast run › ON", r"fast run: sprint at x[0-9.]+ reaches (1\d|[2-9]\d)\.\d m/s", "a sprint measured above 10 m/s (normal 7)"),
    ("Recruit as bodyguard", r"bodyguard recruited: .*\(in your group\)", "the person is in the player's group"),
    ("Warn when the game saves with mods on", r"save warning: the game finished saving", "a game save was seen"),
    ("Recording", r"Signals: recording ON", "the signal recorder wrote its log"),
    ("Saved settings › SAVE", r"Settings saved: \d+ switches and choices", "the settings file was written"),
    ("Saved settings › LOAD", r"Saved settings put back: \d+ changed", "saved values were put back in the game"),
    ("All garages: 10 spots", r"Garages: 10 with 10 spots .*the game counts \d+ spots", "the game's own spot count read back"),
    ("Hold both criminal statuses at the targets", r"criminal hold \w+: .*\(held\)", "the status read back at the target"),
    ("Freeze world AI › ON", r"Freeze world AI: OFF, \d+ people released", "people were frozen and released"),
    ("Navigation widget", r"GPS slot 0: \d+ points, length \d+ m, last point \d+ m from the waypoint", "the game's GPS route was read"),
    ("Story meters widget", r"Story: relationship tier \d+; Jason 0x[0-9A-F]+ tier \d+", "the story values were read"),
]
NEGATIVE = [
    (r"the game ignored the set", "a weapon set the game ignored"),
    (r"fast run: sprint at x[0-9.]+ reaches [0-6]\.\d m/s", "a fast-run sprint slower than a normal one"),
]


def maturity():
    states = {}
    for line in (ROOT / "docs" / "FEATURES.md").read_text(encoding="utf-8").splitlines():
        m = re.match(r"\| (.+?) \| [^|]+ \| ([^|]+) \|$", line)
        if m:
            states.setdefault(m.group(1).strip(), m.group(2).strip())
    return states


def main():
    folders = [pathlib.Path(a) for a in sys.argv[1:]]
    if not folders:
        print(__doc__)
        return 2
    seen, lines = set(), []  # the same session can be in two layer folders: count each line once
    for d in folders:
        for f in sorted(d.glob("ViceHook_2*.log")):
            day = f.stem[9:19]
            for line in f.read_text(encoding="utf-8", errors="replace").splitlines():
                key = (day, line)
                if key not in seen:
                    seen.add(key)
                    lines.append((day, line))
    states = maturity()
    print(f"# Log evidence ({len(lines)} log lines)\n")
    print("| Row | Proof | Lines | Days | First | Last | Maturity now | Missing QA data |")
    print("|---|---|---|---|---|---|---|---|")
    missing = 0
    for row, pattern, proves in RULES:
        hits = [d for d, l in lines if re.search(pattern, l)]
        days = sorted(set(hits))
        state = states.get(row, "not in docs/FEATURES.md")
        gap = bool(hits) and "Stable" not in state
        missing += gap
        print(f"| {row} | {proves} | {len(hits)} | {len(days)} | {days[0] if days else '-'} | {days[-1] if days else '-'} | {state} | "
              f"{'yes' if gap else ''} |")
    print("\n## Lines that point the other way\n")
    for pattern, what in NEGATIVE:
        days = sorted({d for d, l in lines if re.search(pattern, l)})
        print(f"- {what}: {len(days)} day(s) {', '.join(days)}")
    print(f"\n{missing} row(s) with proof in the logs but without the quality data (not Stable).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
