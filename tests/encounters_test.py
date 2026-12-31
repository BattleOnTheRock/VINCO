# What comes to the player unasked (mod-planung/66-ZUFALLSBEGEGNUNGEN.md): every mod asks stage.lua first and says it afterwards, whoever means harm
# asks S.mayHarm, small talk waits longer than what has a reason, and nobody rings in the middle of the night.
import pathlib
import re

SCRIPTS = pathlib.Path(__file__).resolve().parent.parent / "mods-builtin" / "scripts"
PARTS = SCRIPTS / "better-life" / "parts"


def lines(path):
    return [l for l in path.read_text(encoding="utf-8").splitlines() if not l.lstrip().startswith("--")]


def find(path, pattern, what):
    found = [l for l in lines(path) if re.search(pattern, l)]
    assert found, f"{path.relative_to(SCRIPTS)}: {what}"
    return found


# whoever means harm is one of at most one in a while, of all mods together
harm = [PARTS / "street-life/mugger.lua", PARTS / "city-traffic/main.lua", PARTS / "prison/after.lua", PARTS / "street-life/back.lua",
        SCRIPTS / "bounty/standing.lua", SCRIPTS / "bounty/contract.lua", SCRIPTS / "courier/main.lua"]
told = {p for p in SCRIPTS.rglob("*.lua") if p.name not in ("stage.lua", "test.lua") and re.search(r"S\.called\((?:true|bad)\)", "\n".join(lines(p)))}
assert told == set(harm), f"who says that it means harm: {sorted(str(p) for p in told ^ set(harm))}"
for p in harm:
    find(p, r"S\.mayHarm\(", "says that it means harm and does not ask S.mayHarm first")

# small talk: a quarter of an hour after anybody else
for name in ("friends/main.lua", "friends/who.lua", "channel/main.lua", "neighbours/main.lua", "home/people.lua", "work/desk.lua"):
    find(PARTS / name, r"S\.mayCall\(15\)", "small talk asks for 15 minutes")
find(SCRIPTS / "match-day/main.lua", r"S\.mayCall\(15\)", "small talk asks for 15 minutes")
find(SCRIPTS / "street-race/modes.lua", r"S\.mayCall\(\)", "an invitation once an hour is rare: with 15 minutes it practically never came")

# a call or a visit has its hours
for p in (SCRIPTS / "cases/main.lua", SCRIPTS / "riddles/main.lua", SCRIPTS / "partner/life.lua", SCRIPTS / "crew/people.lua", SCRIPTS / "city-jobs/medic_after.lua", SCRIPTS / "taxi/lost.lua",
          SCRIPTS / "street-race/modes.lua", PARTS / "two-lives/main.lua", PARTS / "news/readers.lua", PARTS / "economy/more.lua", PARTS / "car-trade/folk.lua",
          PARTS / "friends/who.lua", PARTS / "friends/between.lua", PARTS / "friends/talks.lua", PARTS / "friends/sofa.lua"):
    find(p, r"hour(?:\(\))? (?:>=|<) \d+.*(?:S\.mayCall\(|offer\(\))", "rings or comes at any hour of the night")

find(PARTS / "police-supremacy/eyewitness.lua", r"S\.mayCall\(10, true\)", "it belongs to a scene and must not wait for its end")
find(PARTS / "home/main.lua", r'max = 20, step = 1, default = 5, unit = "%"', "2 % a day was one burglar in a hundred hours")

# nobody who comes unasked goes round the shared gap
for p in SCRIPTS.rglob("*.lua"):
    if p.name == "stage.lua" or p.name.endswith("test.lua"):
        continue
    code = "\n".join(lines(p))
    if '"uninvited"' in code:
        assert 'vh.emit("uninvited"' not in code, f"{p.relative_to(SCRIPTS)}: says \"uninvited\" itself; S.called() does it"
print(f"encounters: {len(harm)} files mean harm, small talk and hours in order")
