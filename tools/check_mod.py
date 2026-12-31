"""Looks through a Lua mod before it is given to others: python -I tools/check_mod.py <folder of the mod>

The folder is the one that is installed (with main.lua in it). tools/pack-mod.ps1 calls this in front of the test; it can also be used alone.
FAULT: do not give it away like that (exit code 1). HINT: look at it. Nothing is changed, nothing is sent.

  manifest      a name, an id, a version; permissions named, known, used, and each with a reason for the player; api and requires readable;
                no key nobody knows
  permissions   what the code uses and the manifest forgets, and the other way round, out of the menu's own table (tools/lua_api.py)
  api           a function that is newer than the "api" line says
  files         no store or settings of yours, no private path or mail address, nothing larger than it should be, a name the menu can read
  test          a test.lua beside every main.lua
"""
import argparse
import pathlib
import re
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import lua_api  # noqa: E402
import lua_docs  # noqa: E402
# old names on purpose: a key of mods that are older than this menu
KEYS = {"min_vicehook", "id", "name", "version", "author", "min_vinco", "default", "permissions", "permission_reasons", "requires", "conflicts",
        "load_after", "api", "summary", "category", "status", "needs"}
GROUPS = ["look", "police", "world", "natives", "spawn", "bag", "cash", "files", "menu"]


def good_id(text):
    """goodId of menu/mod_order.h: letters, digits, - _ and . inside, 64 at most."""
    return bool(re.fullmatch(r"[A-Za-z0-9_-](?:[A-Za-z0-9_.-]{0,62}[A-Za-z0-9_-])?", text))


WITHIN = {"look": "natives", "police": "natives", "world": "natives", "bag": "cash"}  # the smaller group -> the one that holds it
LOOKS = re.compile(r"(?:VI_)?(?:GET_|IS_|HAS_|DOES_|ARE_|CAN_|COUNT_)|PLAYER_PED_ID$")  # as nativeSort in menu/mod_grants.h
OWN = {"store.json", "settings.json", "store.json.bad", "settings.json.bad", "store.before-reset.json", "settings.before-reset.json"}
PRIVATE = [(re.compile(r"[A-Za-z]:[\\/]+Users[\\/]+[^\\/\s\"'<]+", re.I), "a path with a user name"),
           (re.compile(r"/home/[a-z_][\w-]+/"), "a path with a user name"),
           (re.compile(r"(?<![\w.])[\w.+-]+@[\w-]+\.[a-z]{2,}(?![\w(])", re.I), "a mail address")]
MOST_FILE, MOST_ALL = 4 << 20, 50 << 20
TEXTS = {".lua", ".ini", ".txt", ".md", ".json", ".tsv", ".csv"}


def manifest(text):
    out = {}
    for line in text.lstrip("\ufeff").splitlines():
        if re.match(r"\s*[^;#\s]", line) and "=" in line:
            key, value = line.split("=", 1)
            out[key.strip().lower()] = re.sub(r"(^|\s)[;#].*$", "", value).strip()
    return out


def code_of(text):
    """Lua without comments; texts stay."""
    text = re.sub(r"--\[(=*)\[.*?\]\1\]", "", text, flags=re.S)
    return re.sub(r"""("(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')|--[^\n]*""", lambda m: m[1] or "", text)


def native_group(name):
    space, _, word = name.partition("::")
    word = word.lstrip("_")
    if LOOKS.match(word):
        return "look"
    word = word.removeprefix("VI_")
    if any(w in word for w in ("WANTED_LEVEL", "POLICE", "RANDOM_COPS", "PLAYER_ARREST")):
        return "police"
    if space == "CLOCK" or space == "MISC" and any(w in word for w in ("WEATHER", "WIND_", "SET_RAIN")):
        return "world"
    return "natives"


def used_groups(code, entries):
    """{group: the first thing that needs it}. vh.release asks for none of its own: who has something to give back has "natives" or "spawn"."""
    out = {}
    for e in entries:
        if e.permission and e.name not in ("native", "release") and re.search(r"\b(?:vh|vinco)\." + re.escape(e.name) + r"\b", code):
            out.setdefault(e.permission, "vh." + e.name)
    for name in re.findall(r"""["']([A-Z][A-Z_0-9]+::\w+)["']""", code):
        out.setdefault(native_group(name), name)
    if re.search(r"\b(?:vh|vinco)\.native\b", code) and not re.search(r"""["'][A-Z][A-Z_0-9]+::\w+["']""", code):
        out.setdefault("natives", "vh.native")
    return out


def look(folder, entries, since):
    """[(FAULT or HINT, text)]"""
    found, folder = [], pathlib.Path(folder)
    fault, hint = (lambda t: found.append(("FAULT", t))), (lambda t: found.append(("HINT", t)))
    if not (folder / "main.lua").is_file():
        return [("FAULT", "there is no main.lua")]
    if not (folder / "manifest.ini").is_file():
        return [("FAULT", "there is no manifest.ini: the player has to be asked about everything")]
    keys = manifest((folder / "manifest.ini").read_text(encoding="utf-8", errors="replace"))
    for key in ("name", "id", "version", "author"):
        if not keys.get(key):
            fault(f"manifest.ini: {key} is missing")
    if keys.get("author") == "Your name":
        fault('manifest.ini: author is still "Your name"')
    if keys.get("version") and not re.fullmatch(r"\d{1,3}\.\d{1,3}\.\d{1,3}", keys["version"]):
        fault(f'manifest.ini: version "{keys["version"]}" is not three numbers with dots')
    for key in sorted(keys.keys() - KEYS):
        hint(f'manifest.ini: nobody knows the key "{key}"')
    if not keys.get("summary"):
        hint("manifest.ini: a summary tells the player in one sentence what it does")
    if keys.get("api") and not re.fullmatch(r"\d{1,3}\.\d{1,3}", keys["api"]):
        fault(f'manifest.ini: api "{keys["api"]}" is not two numbers with a dot, like 1.1')
    # The lines by which mods name each other, as menu/mod_order.h reads them (goodId, parseNeed, linksOf): with one it cannot read the mod stays off.
    own = keys.get("id", "")
    if own and not good_id(own):
        fault(f'manifest.ini: id "{own}" has to be letters, digits, - _ and . (no dot at an end, 64 at most): the menu cannot read it, and the mod stays off')
    elif "." in own:
        hint(f'manifest.ini: id "{own}" has a dot: the menu takes it, tools/pack-mod.ps1 packs only ids of letters, digits, - and _')
    own = (own if good_id(own) else folder.resolve().name).lower()
    for need in filter(None, (n.strip() for n in keys.get("requires", "").split(","))):
        name, sign, least = (part.strip() for part in need.partition(">="))
        if not good_id(name) or sign and not re.fullmatch(r"\d{1,3}\.\d{1,3}\.\d{1,3}", least):
            fault(f'manifest.ini: requires "{need}" is not an id, or an id >= 1.2.3')
        elif name.lower() == own:
            fault(f'manifest.ini: requires "{need}" names the mod itself: the menu cannot follow that line, and the mod stays off')
    for line in ("conflicts", "load_after"):
        for name in filter(None, (n.strip() for n in keys.get(line, "").split(","))):
            if not good_id(name):
                fault(f'manifest.ini: {line} "{name}" is not an id (write it like crew, partner): the mod stays off')

    files = [f for f in sorted(folder.rglob("*")) if f.is_file()]
    code = "\n".join(code_of(f.read_text(encoding="utf-8", errors="replace")) for f in files if f.suffix == ".lua" and f.name != "test.lua")
    used = used_groups(code, entries)
    if "permissions" not in keys:
        fault("manifest.ini: there is no permissions line, so the mod waits until the player has answered. It uses: " + (", ".join(used) or "none, so write permissions = none"))
    else:
        named = [g.strip().lower() for g in keys["permissions"].split(",") if g.strip() and g.strip().lower() != "none"]
        reasons = {part.split(":", 1)[0].strip().lower() for part in keys.get("permission_reasons", "").split("|") if ":" in part}
        for group in named:
            if group not in GROUPS:
                fault(f'manifest.ini: there is no permission "{group}"')
            elif group not in used and not any(WITHIN.get(u) == group for u in used):
                hint(f'manifest.ini: permission "{group}" is named, but nothing in the code uses it')
            elif group not in used:
                small = [u for u in used if WITHIN.get(u) == group]
                hint(f'manifest.ini: "{" and ".join(small)}" would be enough in place of "{group}"')
            if group in GROUPS and group not in reasons:
                hint(f'manifest.ini: permission_reasons does not say why it wants "{group}"')
        for group, by in used.items():
            if group not in named and WITHIN.get(group) not in named:
                fault(f'manifest.ini: permission "{group}" is missing, {by} needs it')
    level = tuple(map(int, keys["api"].split("."))) if re.fullmatch(r"\d+\.\d+", keys.get("api", "")) else (1, 0)
    for name, version in since.items():
        short = name.split(":")[-1] if ":" in name else name.removeprefix("vh.")
        pattern = rf"\w:{re.escape(short)}\(" if ":" in name else r"\b(?:vh|vinco)\." + re.escape(short) + r"\b"
        if tuple(map(int, version.split("."))) > level and re.search(pattern, code) and f'has("{short}")' not in code:
            hint(f"{name} is new in {version}: write api = {version} into manifest.ini, or ask vh.has first")

    for file in files:
        name, size = file.relative_to(folder).as_posix(), file.stat().st_size
        if file.name.lower() in OWN:
            hint(f"{name}: what your own game has kept. It is left out of the zip")
            continue
        if size > MOST_FILE:
            fault(f"{name}: {size / (1 << 20):.1f} MB, the menu reads 4 MB at most")
        if file.suffix.lower() in {".exe", ".dll", ".asi", ".bat", ".cmd", ".ps1", ".vbs", ".js", ".scr", ".lnk"}:
            fault(f"{name}: no programs in a mod")
        if any(not re.fullmatch(r"[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)*", part) for part in name.split("/")):
            hint(f"{name}: vh.read_file cannot open a file with this name")
        if file.suffix.lower() in TEXTS and size <= MOST_FILE:
            text = file.read_text(encoding="utf-8", errors="replace")
            for pattern, what in PRIVATE:
                if hit := pattern.search(text):
                    fault(f"{name}, line {text[:hit.start()].count(chr(10)) + 1}: {what}")
    if sum(f.stat().st_size for f in files) > MOST_ALL:
        hint("it is larger than 50 MB")
    for main in files:
        if main.name == "main.lua" and not (main.parent / "test.lua").is_file():
            hint(f"{main.relative_to(folder).as_posix()}: there is no test.lua beside it (docs/mod-tests.md)")
    return found


def self_test(entries, since):
    ini = "id = a\nname = A\nversion = 1.0.0\nauthor = B\nsummary = c\npermissions = look, cash\npermission_reasons = look: a | cash: b\n"
    lua = 'local p = vh.native("PLAYER::PLAYER_PED_ID") vh.cash_add(5) -- vh.spawn_ped\n'
    good = {"manifest.ini": ini, "main.lua": lua, "test.lua": "-- t"}
    cases = [("a good one", {}, None), ("no manifest", {"manifest.ini": None}, "no manifest.ini"), ("no main.lua", {"main.lua": None}, "no main.lua"),
             ("no permissions line", {"manifest.ini": ini.replace("permissions = look, cash\n", "")}, "It uses: cash, look"),
             ("a permission it forgets", {"main.lua": lua + "vh.write_file('a', 'b')"}, '"files" is missing, vh.write_file'),
             ("one it does not use", {"manifest.ini": ini.replace("look, cash", "look, cash, menu").replace("| cash", "| menu: x | cash")}, "nothing in the code uses it"),
             ("a smaller one is enough", {"manifest.ini": ini.replace("look", "natives")}, '"look" would be enough'),
             ("one nobody knows", {"manifest.ini": ini.replace("look, cash", "look, cash, money")}, 'no permission "money"'),
             ("no reason", {"manifest.ini": ini.replace("look: a | ", "")}, 'why it wants "look"'),
             ("the police", {"main.lua": lua + 'vh.native("PLAYER::SET_PLAYER_WANTED_LEVEL", 0, 1, false)'}, '"police" is missing'),
             ("newer than it says", {"main.lua": lua + "vh.settings{}"}, "vh.settings is new in 1.1"),
             ("newer, and it says so", {"main.lua": lua + "vh.settings{}", "manifest.ini": ini + "api = 1.1\n"}, None),
             ("newer, and it asks", {"main.lua": lua + 'if vh.has("settings") then vh.settings{} end'}, None),
             ("a private path", {"notes.txt": "see C:" + r"\Users" + r"\somebody\x"}, "notes.txt, line 1: a path with a user name"),
             ("a mail address", {"notes.txt": "\nme" + "@example.org"}, "line 2: a mail address"),
             ("a program", {"tool.exe": "x"}, "no programs"), ("its own store", {"store.json": "{}"}, "left out of the zip"),
             ("no test", {"test.lua": None}, "no test.lua"), ("a part without a test", {"parts/x/main.lua": "-- x"}, "parts/x/main.lua: there is no test.lua"),
             ("a key nobody knows", {"manifest.ini": ini + "colour = red\n"}, 'the key "colour"'), ("requires nobody can read", {"manifest.ini": ini + "requires = crew > 1\n"}, 'requires "crew > 1"'),
             ("a name the menu cannot read", {"my list.txt": "x"}, "cannot open"),
             ("an id the menu cannot read", {"manifest.ini": ini.replace("id = a\n", "id = my mod\n")}, 'id "my mod"'),
             ("an id that ends with a dot", {"manifest.ini": ini.replace("id = a\n", "id = a.\n")}, 'id "a."'),
             ("an id that cannot be packed", {"manifest.ini": ini.replace("id = a\n", "id = a.b\n")}, "pack-mod.ps1"),
             ("it requires itself", {"manifest.ini": ini + "requires = crew, A >= 1.0.0\n"}, 'requires "A >= 1.0.0" names the mod itself'),
             ("requires with a dot at the end", {"manifest.ini": ini + "requires = crew.\n"}, 'requires "crew."'),
             ("conflicts nobody can read", {"manifest.ini": ini + "conflicts = crew, big jobs\n"}, 'conflicts "big jobs"'),
             ("load_after nobody can read", {"manifest.ini": ini + "load_after = .crew\n"}, 'load_after ".crew"'),
             ("lists the menu reads", {"manifest.ini": ini + "requires = crew >= 1.2.0, partner\nconflicts = big-jobs\nload_after = crew, my.mod_2\n"}, None)]
    failed, header = 0, (ROOT / "menu" / "mod_grants.h").read_text(encoding="utf-8")
    header = header[header.index("nativeSort("):header.index("return NativeSort::other;\n}")]
    words = set(re.findall(r'"([A-Z_]{3,})"', header)) - {"VI_"}  # the menu sorts by the same words as native_group and LOOKS here
    here = {"GET_", "IS_", "HAS_", "DOES_", "ARE_", "CAN_", "COUNT_", "PLAYER_PED_ID", "WANTED_LEVEL", "POLICE", "RANDOM_COPS", "PLAYER_ARREST", "CLOCK", "MISC", "WEATHER", "WIND_", "SET_RAIN"}
    if words != here:
        failed += 1
        print(f"FAIL  menu/mod_grants.h sorts by other words: {sorted(words ^ here)}")
    for what, change, wanted in cases:
        with tempfile.TemporaryDirectory() as folder:
            for name, text in {**good, **change}.items():
                if text is not None:
                    (pathlib.Path(folder) / name).parent.mkdir(parents=True, exist_ok=True)
                    (pathlib.Path(folder) / name).write_text(text, encoding="utf-8")
            got = [text for _, text in look(folder, entries, since)]
        fine = got == [] if wanted is None else len(got) == 1 and wanted in got[0]
        failed += not fine
        print(f"{'pass' if fine else 'FAIL'}  {what}{'' if fine else ': ' + repr(got)}")
    print(f"check_mod self-test: {'FAIL' if failed else 'PASS'} ({len(cases)} cases)")
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", nargs="*")
    parser.add_argument("--self-test", action="store_true")
    options = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    entries = lua_api.read_api(ROOT)[0]
    since = {name: one.since for name, one in lua_docs.read_source((ROOT / lua_docs.SOURCE).read_text(encoding="utf-8"))[0].items()}
    if options.self_test:
        return self_test(entries, since)
    if not options.folder:
        parser.error("which folder?")
    faults = 0
    for folder in options.folder:
        found = look(folder, entries, since)
        for kind, text in found:
            print(f"{kind}  {text}")
        faults += sum(kind == "FAULT" for kind, _ in found)
    print(f"check_mod: {'FAIL, ' + str(faults) + ' to put right' if faults else 'PASS'}")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
