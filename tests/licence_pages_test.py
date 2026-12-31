"""The licence pages: LICENSE.md, LICENSE-EXPLAINED.md, NOTICE.md, CREDITS.md, licences.tsv, docs/LEGAL.md, CONTRIBUTING.md, SECURITY.md.

Run: python -I tests/licence_pages_test.py. Every new file needs a row in licences.tsv: python -I tools/check_licences.py says which one has none.
"""
import contextlib
import hashlib
import importlib.util
import io
import pathlib
import re
import sys

sys.dont_write_bytecode = True
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGES = ["LICENSE.md", "LICENSE-EXPLAINED.md", "NOTICE.md", "CREDITS.md", "docs/LEGAL.md", "CONTRIBUTING.md", "SECURITY.md"]
OUR_ADDRESS = "https://github.com/BattleOnTheRock/VINCO/blob/main/"
SHIPPED = ["LICENSE.md", "LICENSE-EXPLAINED.md", "NOTICE.md", "CREDITS.md"]
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def text(name):
    path = ROOT / name
    check(path.is_file(), f"{name} is missing")
    return path.read_text(encoding="utf-8").replace("\r\n", "\n") if path.is_file() else ""


def flat(t):
    return " ".join(re.sub(r"<!--.*?-->", "", t, flags=re.S).split())


page = {name: text(name) for name in PAGES}
notice, credits = flat(page["NOTICE.md"]), flat(page["CREDITS.md"])

# ---- 1. the texts the author of VINCØ settled word for word. A new wording needs a new number here, on purpose ----------------------------
for name, number in (("LICENSE.md", "a17213dcf4e8c699a2a3b5ccab8d58ddc5afe1ebd8e601fa6201b34acaba62b5"), ("LICENSE-EXPLAINED.md", "9f7f5863801e2dfae89e319477e7fe000e4f46ee8d12e54212dd3953d1661676")):
    check(hashlib.sha256(page[name].encode("utf-8")).hexdigest() == number, f"{name}: the settled text was changed")
body = page["LICENSE.md"].partition("\n---\n")[2]
check(hashlib.sha256(flat(body).encode("utf-8")).hexdigest() == "5a8c01b594ed382352228ff35852cfd03575600027949beceff63c6c10dd3677", "LICENSE.md: the text of the PolyForm licence was changed")
check("\nRequired Notice: Copyright (c) 2026 BattleOnTheRock (https://github.com/BattleOnTheRock/VINCO)\n" in page["LICENSE.md"], "LICENSE.md: the line everybody has to pass on")

# ---- 2. the table: every published file has one licence, and NOTICE.md goes with it ------------------------------------------------------
spec = importlib.util.spec_from_file_location("check_licences", ROOT / "tools" / "check_licences.py")
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)
says = io.StringIO()
with contextlib.redirect_stdout(says):
    self_test = tool.self_test()
check(self_test == 0, "check_licences.py --self-test: " + "; ".join(line for line in says.getvalue().splitlines() if line.startswith("FAIL")))
faults, rows, belongs, _, _ = tool.check(ROOT, ROOT / "licences.tsv", False)
for fault in faults:
    if fault.endswith(tool.STALE):  # a file is gone: tidying up, no missing licence. check_licences.py itself insists on it
        print("NOTE", fault)
    else:
        failed.append(fault)
# The root holds nothing without a row either: test pictures and build notes lay there once (2026-12-23), and no list of published files names them.
unread = tool.ignore_rules(ROOT)
loose = [p.name for p in ROOT.iterdir() if p.is_file() and p.name != ".git" and not tool.ignored(unread, p.name) and not any(r["regex"].match(p.name) for r in rows)]
check(not loose, "in the root, but no part of the source: " + ", ".join(sorted(loose)))
for row in rows:
    check(row["state"] != "permission", f"{row['pattern']}: nothing waits for an answer, see the pictures and tables in NOTICE.md")
    if row["pattern"].startswith("thumbs/"):
        check(row["state"] == "final" and row["licence"] in tool.EXCLUDED, f"{row['pattern']}: the pictures stay, and are excluded from our licence")
for pattern in ("thumbs/clothing_*", "thumbs/vehicle_*", "thumbs/animal_*", "thumbs/ped_*", "thumbs/object_*", "thumbs/weapon_*", "docs/gallery/**", "docs/gallery-0.4/**", "docs/gallery-1.0/**"):
    check(any(r["pattern"] == pattern and r["state"] == "final" for r in rows), f"licences.tsv: {pattern} is not settled")

# The copyright lines are other people's words: MIT and BSD ask to pass them on as they are.
for line in ("Copyright (C) 1994-2026 Lua.org, PUC-Rio.", "Copyright 2013-2014 RAD Game Tools and Valve Software;", "Copyright 2010-2014 Rich Geldreich and Tenacious Software LLC. All Rights Reserved.",
             "Copyright (c) 2026 ACDevkit and the Kerosene contributors (https://github.com/ACDevkit/Kerosene, https://kerosene.gg)", "Copyright (c) 2026 NotHGM", "Copyright (c) 2026 the Street Names authors",
             "Copyright (c) 2026 Ethan Aldrich", "Copyright (C) 2009-2017 Tsuda Kageyu. All rights reserved.", "Portions of this software are Copyright (c) 2008-2009, Vyacheslav Patkov.",
             "Hacker Disassembler Engine 32 C Copyright (c) 2008-2009, Vyacheslav Patkov. All rights reserved.", "Hacker Disassembler Engine 64 C Copyright (c) 2008-2009, Vyacheslav Patkov. All rights reserved."):
    check(line in notice, f"NOTICE.md does not hold the line: {line}")

# Does the check notice what is taken out of the real NOTICE.md, while its file is still published?
whole_page = page["NOTICE.md"]


def noticed(what, short, word):
    """word: a part of the fault that has to come"""
    check(short != whole_page, f"NOTICE.md has nothing to take out for: {what}")
    said = tool.notice_faults(ROOT, ROOT / "licences.tsv", rows, belongs, short)
    check(any(word in f for f in said), f"nobody notices when NOTICE.md loses {what}: {said[:2]}")


check(not tool.notice_faults(ROOT, ROOT / "licences.tsv", rows, belongs, whole_page), "NOTICE.md is not complete")
marks = [m for m in tool.MARK.finditer(whole_page) if m.group(1)]
check(len(marks) >= 2, "NOTICE.md: the marked parts are gone")
for m in marks:  # every part between "keep while" marks, or the one line with such a mark
    begin = whole_page.rfind("\n", 0, m.start()) + 1
    in_line = whole_page[begin:m.start()].strip()
    end = whole_page.index("\n", m.end()) if in_line else next(e.end() for e in tool.MARK.finditer(whole_page, m.end()) if e.group(2))
    wanted = [tool.to_regex(p.strip()) for p in m.group(1).split(",") if p.strip()]
    kept = [f for f in belongs if any(w.match(f) for w in wanted)]
    if kept:  # its file is published
        noticed(f"the part marked with {m.group(1)}", whole_page[:begin] + whole_page[end + 1:], "NOTICE.md")
for heading in ("MinHook", "Lua", "miniz", "GTA VI NativeDB", "GTA 6 hash database", "Kerosene's lists", "Mission starts", "Colours of markers", "Street Names", "Map data", "Pictures in the libraries", "Tables without a stated licence"):
    noticed(f"the section {heading}", re.sub(rf"^(#+) {re.escape(heading)}\n.*?(?=^#+ |^---$)", "", whole_page, count=1, flags=re.M | re.S), "NOTICE.md")
# Old names on purpose: the credit line names the project the mission starts come from.
for who in ("Lua", "miniz", "Kerosene, Riptide", "gta6-hash-database", "street-names", "ViceHook (mission starts, colours of markers)"):
    noticed(f"the copyright line of {who}", re.sub(rf"^\| {re.escape(who)} \| Copyright.*\n", "", whole_page, flags=re.M), "no copyright line of")
noticed("the copyright lines of the MIT parts", re.sub(r"^\| Part \| Copyright line \|\n(?:\|.*\n)+", "", whole_page, flags=re.M), "no copyright line of NotHGM")
noticed("the end of the BSD text", re.sub(r"(Redistributions in binary form must reproduce).*?(?=^## CC BY)", r"\1\n```\n\n", whole_page, flags=re.M | re.S), "the text of BSD-2-Clause")
noticed("MinHook's own copy of it", re.sub(r"(?s)Redistribution and use in source and binary forms, with or without.*?(?=^={20,}$)", "", whole_page, count=1, flags=re.M), "of Tsuda Kageyu")
noticed("the end of its last copy", "".join(whole_page.rpartition("IN NO EVENT SHALL THE REGENTS")[::2]), "the text of BSD-2-Clause")
noticed("the middle of the MIT text", whole_page.replace("without limitation the rights to use", "", 1), "the text of MIT")

# A table of others travels: whoever copies the file alone has to see whose it is, what was changed and what it stays under. Not in it: files we
# pass on unchanged or that have no place for a line; NOTICE.md speaks for them.
BARE = {"data/natives-1794606036.json", "data/natives-compat-1794606036.json", "data/natives-corrections.tsv", "data/maps/geocoding.json", "data/reference/nothgm/vehicles.tsv"}
# holder in licences.tsv -> the maker, the source by its name, and its address as the head writes them. A head without the address has to lead to NOTICE.md, which has it.
MAKERS = {"gtadb.org and contributors": (r"gtadb\.org and (?:its )?contributors", r"GTA VI Landmarks Data", r"https://(?:map\.gtadb\.org|github\.com/rolux/gtageolib)"),
          "fbritoferreira and contributors": (r"fbritoferreira and contributors", r"Open GTA 6 Map", r"https://github\.com/fbritoferreira/gta6"),
          "the Street Names authors": (r"Street Names authors", r"street-names", r"https://github\.com/DarthPotato/street-names"),
          "NotHGM": (r"\bby NotHGM|\(NotHGM\)", r"gta6-hash-database", r"https://github\.com/NotHGM/gta6-hash-database"),
          "ACDevkit and the Kerosene contributors": (r"ACDevkit and (?:the Kerosene|its) contributors", r"(?:of|and) Kerosene\b", r"https://github\.com/ACDevkit/Kerosene"),
          "Ethan Aldrich": (r"Ethan Aldrich", r"ViceHook", r"https://github\.com/0x000NULL/vicehook"),  # old names on purpose: the credit for its lists
          "ragetools": (r"\bragetools/", r"vi-data", r"https://github\.com/ragetools/vi-data"),
          "modpapi and the GTA VI NativeDB contributors": (r"modpapi and its contributors", r"GTA VI NativeDB", "")}  # its page is no longer online
LICENCE_NAMES = {"MIT": r"\bMIT\b", "CC-BY-4.0": r"\bCC BY 4\.0\b", tool.UNCLEAR: r"states no licence"}


def head_wants(row):
    """[(what a head has to say, how it says it)]"""
    out = [("where its licence stands", r"creativecommons\.org/licenses/by/4\.0" if row["licence"] == "CC-BY-4.0" else r"NOTICE\.md"), ("the name of its licence", LICENCE_NAMES.get(row["licence"], r"(?!)")),
           ("what was changed", r"\b[Cc]hanged:"), ("what it stays under", r"(?i)\b(?:file (?:stays|is) under|rows stay under|under the same licence|not covered by the licence of VINC)")]
    for who in (h.strip() for h in row["holder"].split(";")):
        if who == "BattleOnTheRock":
            continue
        maker, source, address = MAKERS.get(who, (r"(?!)", r"(?!)", ""))
        out += [(f"its maker, {who}", maker), (f"the source of what {who} made", source)] + ([(f"the address of what {who} made, or NOTICE.md", address + r"|NOTICE\.md")] if address else [])
    return out


def head_faults(lines, row):
    head = " ".join(line.strip("/#- \t") for line in lines[:14])
    return [what for what, how in head_wants(row) if not re.search(how, head)]


looked_at = 0
for f, row in belongs.items():
    if row["licence"] in (tool.OURS, "LicenseRef-VINCO-Brand", "LicenseRef-Licence-Text", "LicenseRef-Picture-Permission") or f in BARE or f.startswith(("studio/third_party/", "thumbs/")):
        continue
    lines = (ROOT / f).read_text(encoding="utf-8").splitlines()
    for what in head_faults(lines, row):
        check(False, f"{f}: its head does not say {what} ({row['licence']}, {row['holder']})")
    looked_at += 1
    for what, how in head_wants(row):  # and is each of them missed when it is gone?
        joined = " ".join(line.strip("/#- \t") for line in lines[:14])
        check(what in head_faults([re.sub(how, "x", joined)], row), f"{f}: nobody notices a head that does not say {what}")
check(looked_at >= 20, f"only {looked_at} tables of others were looked at")

# What a build and the running menu leave in a clone is not published, and everything that is published goes into a clone: .gitignore says both.
rules = tool.ignore_rules(ROOT)
for left in ("mods/VINCOHook.dll", "mods/VINCO/NOTICE.md", "mods/VINCO/VINCO_Thumbs.tsv", "mods/VINCO/de.txt", "build/x.txt", "build-debug/CMakeCache.txt", "out/build/x.json", "package/bin/VINCO/VINCO.ini",
             "logs/setup-1.log", ".vs/x.json", ".vscode/settings.json", "studio/build/x.txt", "tests/__pycache__/a.pyc", "VINCO_Catalog.tsv", "VINCO_Candidates.tsv", "private_terms.local"):
    check(tool.ignored(rules, left), f".gitignore does not leave out {left}")
for f in belongs:
    check(not tool.ignored(rules, f), f".gitignore leaves out {f}, which is published")
for f in ("thumbs/vehicle_0.webp", "docs/gallery/a.webp", "studio/mods/a.txt", "tools/package/a.py"):
    check(not tool.ignored(rules, f), f".gitignore leaves out {f}")

# ---- 3. links: every page and every heading they lead to is there ------------------------------------------------------------------------


def anchors(markdown):
    out, seen = set(), {}
    for line in re.sub(r"```.*?```", "", markdown, flags=re.S).splitlines():
        m = re.match(r"#{1,6}\s+(.+?)\s*$", line)
        if m:
            slug = re.sub(r"[^\w\- ]", "", re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", m.group(1)).lower()).replace(" ", "-")
            n = seen[slug] = seen.get(slug, -1) + 1
            out.add(slug + (f"-{n}" if n else ""))
    return out


for name, t in page.items():
    for target in re.findall(r"\]\(([^)\s]+)\)", re.sub(r"```.*?```", "", t, flags=re.S)):
        if target.startswith(OUR_ADDRESS):  # a page of ours by its full address: it has to be there, too
            check((ROOT / target[len(OUR_ADDRESS):].partition("#")[0]).exists(), f"{name}: the link {target} leads nowhere")
        if re.match(r"[a-z]+:", target):
            continue
        file, _, anchor = target.partition("#")
        path = (ROOT / name).parent / file if file else ROOT / name
        check(name not in SHIPPED or not file or file in SHIPPED, f"{name}: the link {target} leads nowhere in the package of a player, which has only {', '.join(SHIPPED)}: give the full address")
        if path.name in tool.WRITTEN_BY_EXPORT:
            continue
        check(path.exists(), f"{name}: the link {target} leads nowhere")
        if anchor and path.is_file():
            check(anchor in anchors(path.read_text(encoding="utf-8")), f"{name}: there is no heading for the link {target}")

# ---- 4. what the pages have to say -------------------------------------------------------------------------------------------------------
for what in ("WAN Interactive Network", "viced.gg", "Akrew", "gtafits.com", "six.mics.dev", "gta6.house", "gta6.gg", "LeonidaPedia", "VicePreviews", "afkarxyz", "ragetools", "They are excluded from the licence of VINCØ",
             "The tables are excluded from the licence of VINCØ", "Rockstar Games and Take-Two", "used unchanged"):
    check(what in notice, f"NOTICE.md does not say: {what}")
for what in ("as a menu on ViceHook by Ethan Aldrich", "For 1.0.0 every part that came from another project was written anew.", "The logo was made with an AI picture program.", "Claude Code", "To cyberleak",
             "Name and logo stay reserved"):
    check(what in re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", credits).replace("**", ""), f"CREDITS.md does not say: {what}")
for name, whats in {"docs/LEGAL.md": ("PolyForm Noncommercial License 1.0.0", "32 days", "§ 97", "§ 106", "§ 108a", "VINCØ's own code", "0.3.4 to 0.10.0", "This page is no legal advice", "without warranty of any kind"),
                    "CONTRIBUTING.md": ("Signed-off-by:", "No code of others", "Mods and the licence", "SETTINGS › About › Copy for bug report"),
                    "SECURITY.md": ("security/advisories/new", "SETTINGS › About › Copy for bug report", "checksums in [NOTICE.md]")}.items():
    for what in whats:
        check(what in flat(page[name]), f"{name} does not say: {what}")

# Everybody who was ever named stays named: these projects and people showed the way.
PEOPLE = """Ethan Aldrich; XandarNull; Woovie; ACDevkit; realKarasu; Storm; SixEyedVixen; nvianin; Maxello1; akarakalp; Gamen0ut; dschmidt10; D-E-N-U; chendaleiQ; Daniel210191; codeApe-7; Syarx;
DeVerino-DVR; Maksim1235678901; letilav0; Dev-gu; sn7d; Lorkydey; tv7; vicerpf; oakboat; KillianG; a0yark; erfet; ChuangHoward902; first_person_native contributors; DaRealHansForSure; pictoe;
LeonidaInteractiveMap; Dimouch-Mod; hpz937; dazacode; DarthPotato; skuza; modpapi; worldsmithh; Raxu14; NotHGM; NeonTideVI; ghstace; keiranross; LPDFRMOD; LarpCity; ragetools; JoacoRea; OnlyMoisties;
openrage; RAGEngineer; Zia-ullah-khan; DurtyFree; hexm.net; FearLess; SixStarMods; KLVS; Z-ROX; Modmee; lowbit; VI-Patch; sov87; maxdoorman; bizkut; Lechefdev; mikakod; Alexander Blade; Sam Lantinga;
VI-MP; docs.fivem.net; Homestead; The Savehouse Mod; SH-Mod; Sleep In Car; RealLifeDailyExpenses; RealBank; GunShot Wound 2; Dynamic Body Damage System; Los Santos RED; Buddy Control; Nosee; HUD Meters; Valve;
gta6-load-where-saved; Protagonist Swap Mod; VIctory; allthings.how; gtadb.org; fbritoferreira; Tsuda Kageyu; Vyacheslav Patkov; Lua.org; Rich Geldreich; Tenacious Software; cyberleak; keyboard pirates"""
for who in re.split(r";\s*", PEOPLE.strip()):
    check(who in notice or who in credits, f"nobody names {who} any more")

# ---- 5. what they must not say any more --------------------------------------------------------------------------------------------------
# old names on purpose: the pages must not hold them
OLD = {"must not ship": "every picture and table stays", "Building blocks": "mods and examples have the licence of the menu", "never to ViceHook": "", "independent of ViceHook": "", "third_party/LICENSE": "its texts are in NOTICE.md",
       "SOURCES.md": "NOTICE.md or CREDITS.md", "SYSTEM ›": "the group is called SETTINGS", "CNF-Larp": "the layer is VODKA", "a ViceHook inspired": "", "MIT licence of this repository": "",
       "km/h": "kph", "Draft for": "", "](LICENSE)": "LICENSE.md", "ViceMenu": "", "ViceHook.dll": ""}
for name, t in page.items():
    for old, new in OLD.items():
        check(old not in t, f"{name} still says \"{old}\"" + (f": {new}" if new else ""))
for gone in ("LICENSE", "third_party", "docs/SOURCES.md"):
    check(not (ROOT / gone).is_file() and not any((ROOT / gone).glob("*")), f"{gone} is back: LICENSE.md, NOTICE.md and CREDITS.md took its place")

# ---- 6. the pages go along: in the package of a player and in the public copy ------------------------------------------------------------
cmake = text("CMakeLists.txt")
if "install(" in cmake:
    for name in SHIPPED:
        check(re.search(rf"(?<![\w-]){re.escape(name)}", cmake), f"CMakeLists.txt does not install {name}")
if (ROOT / "tools" / "export_public_repo.py").is_file():  # not in the public copy itself
    public, _ = tool.published(ROOT)
    for name in SHIPPED + ["licences.tsv", "docs/LEGAL.md", "CONTRIBUTING.md", "SECURITY.md", "tools/check_licences.py", "tests/licence_pages_test.py"]:
        check(name in public, f"tools/export_public_repo.py does not publish {name}")

for what in failed:
    print("FAIL", what)
print(f"licence_pages_test: {'PASS' if not failed else f'FAIL ({len(failed)})'} ({len(belongs)} files, {len(rows)} rows)")
sys.exit(1 if failed else 0)
