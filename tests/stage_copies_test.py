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
# Smaller files are shared the same way: job.lua (ranks and orders of the jobs), pursuit.lua (who is after somebody) and animals.lua.
for name, least in (("job.lua", 5), ("pursuit.lua", 2), ("animals.lua", 2)):
    found = sorted(SCRIPTS.rglob(name))
    assert len(found) >= least, f"{name}: {len(found)} copies of {least}"
    for copy in found:
        assert copy.read_bytes().replace(b"\r\n", b"\n") == found[0].read_bytes().replace(b"\r\n", b"\n"), f"{copy.parent.name}: {name} is not the same as in {found[0].parent.name}"
        code = "\n".join(p.read_text(encoding="utf-8") for p in copy.parent.glob("*.lua") if p.name != name)
        assert uses(name, code), f"{copy.parent.name} has a {name} and does not use it"
print(f"stage copies: {len(copies)} the same")
