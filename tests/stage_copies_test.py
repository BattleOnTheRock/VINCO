# stage.lua (people, things, postures, what the mods tell each other) lies in every mod that uses it, because a mod reads only its own
# folder. The copies must be the same, and each of these mods must use it and be allowed to.
import pathlib
import re

SCRIPTS = pathlib.Path(__file__).resolve().parent.parent / "mods-builtin" / "scripts"


def uses(name, code):
    """vh.read_file("stage.lua"), or a function of the mod around it: part("stage.lua")."""
    return re.search(r'^(?!\s*--).*\b(?:vh\.read_file|part|file|tool|piece)\("' + re.escape(name) + r'"\)', code, re.M)


copies = sorted(SCRIPTS.rglob("stage.lua"))
assert copies, "no mod has a stage.lua"
first = copies[0].read_bytes().replace(b"\r\n", b"\n")
for copy in copies:
    mod = copy.parent
    assert copy.read_bytes().replace(b"\r\n", b"\n") == first, f"{mod.name}: stage.lua is not the same as in {copies[0].parent.name}"
    code = "\n".join(p.read_text(encoding="utf-8") for p in mod.glob("*.lua") if p.name != "stage.lua")
    assert uses("stage.lua", code), f"{mod.name} has a stage.lua and does not use it"
    rights = [line for line in (mod / "manifest.ini").read_text(encoding="utf-8").splitlines() if line.startswith("permissions")]
    assert rights and "files" in rights[0] and "natives" in rights[0], f"{mod.name}: stage.lua needs the permissions files and natives"
    if "S.person" in code or "S.things" in code:
        assert "spawn" in rights[0], f"{mod.name}: people and things need the permission spawn"
# Smaller files are shared the same way: job.lua (ranks and orders of the jobs), pursuit.lua (who is after somebody), animals.lua,
# record.lua (what the police know), permit.lua (the gun permit), free.lua (is there room for a car), stand.lua (a car beside the road),
# sway.lua (the view sways) and receipts.lua (what an older save does not turn back). onejob.lua: one job at a time across the job mods ("job_on"). sky.lua: is a storm coming or on, for those who fly and sail.
# billed.lua: a bill for Economy, or paid at once without it.
# police.lua: is somebody an officer. sober.lua: a sobriety test at the roadside. fall.lua: somebody is brought down, and stands up again. strip.lua: a spike strip on the road.
# funnel.lua: the look of a tornado. window.lua: a question of a mod as a window. wheels.lua: does a vehicle put on a road stand and roll.
# lane.lua: does the player drive against the lane they are in. aside.lua: a better place for a car that was stopped in the way.
for name, least in (("fall.lua", 2), ("strip.lua", 2), ("police.lua", 16), ("funnel.lua", 2), ("job.lua", 5), ("pursuit.lua", 2), ("animals.lua", 2), ("record.lua", 2), ("permit.lua", 2), ("free.lua", 12), ("tickets.lua", 2), ("sober.lua", 2), ("stand.lua", 3), ("sway.lua", 3), ("receipts.lua", 15), ("bills.lua", 5), ("billed.lua", 5), ("inside.lua", 7), ("indoors.lua", 3), ("stationroom.lua", 3), ("register.lua", 2), ("whose.lua", 8), ("doctor.lua", 2), ("round.lua", 2), ("letters.lua", 6), ("flight.lua", 2), ("purse.lua", 4), ("tank.lua", 2), ("vouch.lua", 13), ("house.lua", 3), ("onejob.lua", 6), ("sky.lua", 4), ("window.lua", 10), ("wheels.lua", 3), ("lane.lua", 3), ("aside.lua", 2), ("firstaid.lua", 2), ("kneel.lua", 2), ("describe.lua", 3), ("eyes_test.lua", 5)):
    found = sorted(SCRIPTS.rglob(name))
    assert len(found) >= least, f"{name}: {len(found)} copies of {least}"
    for copy in found:
        assert copy.read_bytes().replace(b"\r\n", b"\n") == found[0].read_bytes().replace(b"\r\n", b"\n"), f"{copy.parent.name}: {name} is not the same as in {found[0].parent.name}"
        code = "\n".join(p.read_text(encoding="utf-8") for p in copy.parent.glob("*.lua") if p.name != name)
        assert uses(name, code), f"{copy.parent.name} has a {name} and does not use it"
print(f"stage copies: {len(copies)} the same")
