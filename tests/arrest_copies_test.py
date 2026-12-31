# arrest.lua (what becomes of somebody who was arrested) and cuffs.lua (the handcuffs that are seen on them) lie in seven mods, because a
# mod reads only its own folder. The copies must be the same, and each of the mods must use them, stop them and be allowed what they need.
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPTS = ROOT / "mods-builtin" / "scripts"
PARTS = SCRIPTS / "better-life" / "parts"
MODS = [PARTS / "police-supremacy", PARTS / "street-life", PARTS / "city-traffic", PARTS / "conversations", SCRIPTS / "police-duty", SCRIPTS / "partner", PARTS / "crime-scene"]
CUFFS = b"prop_am_ped_handcuffs_01a"


def read(file):
    return file.read_bytes().replace(b"\r\n", b"\n")


first = read(MODS[0] / "arrest.lua")
cuffs = read(MODS[0] / "cuffs.lua")
assert b"suspect_ready" in first and b"suspect_drop" in first
assert b'vh.read_file("cuffs.lua")' in first and b"cuffs.on(" in first and b"cuffs.off(" in first and b"cuffs.stop(" in first, "arrest.lua does not put the handcuffs on and take them off"
assert CUFFS in cuffs and b"IS_ENTITY_ATTACHED_TO_ENTITY" in cuffs
assert CUFFS in read(ROOT / "VINCO_ModelNames.tsv"), "the model of the handcuffs is not in the list of models"
for mod in MODS:
    assert read(mod / "arrest.lua") == first, f"{mod.name}: arrest.lua is not the same as in {MODS[0].name}"
    assert (mod / "cuffs.lua").is_file() and read(mod / "cuffs.lua") == cuffs, f"{mod.name}: cuffs.lua is not the same as in {MODS[0].name}"
    main = (mod / "main.lua").read_text(encoding="utf-8")
    assert 'vh.read_file("arrest.lua")' in main, f"{mod.name} does not use arrest.lua"
    assert "arrest.stop()" in main and 'arrest.stop("the game was loaded")' in main, f"{mod.name} does not stop it when switched off or after a load"
    assert "arrest.text" in main, f"{mod.name}: no row says what became of them"
    rights = [line for line in (mod / "manifest.ini").read_text(encoding="utf-8").splitlines() if line.startswith("permissions")]
    assert rights and "files" in rights[0], f"{mod.name}: arrest.lua cannot be read without the permission \"files\""
    assert "spawn" in rights[0], f"{mod.name}: no handcuffs without the permission \"spawn\""
assert "wrong_way" not in (PARTS / "police-supremacy" / "main.lua").read_text(encoding="utf-8")
# They are measured in one place, in the test of Police duty.
assert (SCRIPTS / "police-duty" / "cuffs_test.lua").is_file()
assert 'vh.read_file("cuffs_test.lua")' in (SCRIPTS / "police-duty" / "test.lua").read_text(encoding="utf-8"), "test.lua of police-duty does not run cuffs_test.lua"
print(f"arrest copies: {len(MODS)} the same, with the handcuffs")
