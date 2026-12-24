#!/usr/bin/env python3
"""Every published file belongs to exactly one licence. The table licences.tsv says which.

    python -I tools/check_licences.py                    is the table complete and without contradiction?
    python -I tools/check_licences.py --release          ... and is everything in it settled? (release gate)
    python -I tools/check_licences.py --list             also prints file, licence and row, one line each
    python -I tools/check_licences.py --notice <file>    the same with a draft instead of the NOTICE.md there
    python -I tools/check_licences.py --self-test        does the check notice the faults it is there for?
--source <folder> looks at another copy of the repository, --table <file> takes another table than the licences.tsv in it.

The table (tab separated, first line = names of the columns):
  pattern  a path from the root of the repository. "*" stands for anything inside one folder, "**" also crosses folders.
           Of several patterns that fit, the one with the most fixed letters counts. Two equally good ones are a fault.
           There is no pattern for everything: a new folder, a new data file and a new picture need a row of their own. So a pattern with a
           "*" names a folder, or a part of the file's name, with three letters or digits at least: neither "**" nor "*.*", "*/*.*" or "*.tsv".
           "+name" stands for a library that is no file of the repository but is fetched by the build (FetchContent_Declare(name ...)
           in a CMakeLists.txt) and compiled into the DLLs. Everything fetched needs such a row.
  licence  an SPDX name, or one of the LicenseRef names below. What others made without stating a licence (LicenseRef-None-Stated) and pictures used
           with permission (LicenseRef-Picture-Permission) may ship when the row is final, says why in its note, and NOTICE.md names the makers
           and excludes the files from the licence of VINCØ.
  holder   who has the rights. For everything of others NOTICE.md must name each file and its holder in one and the same section, and for MIT and
           BSD it must have the holder's copyright line and the whole text of the licence
  source   where it came from, with the version
  notice   the file with the licence text or the credit that has to be published with it, or "-"
  state    final       settled
           rewrite     holds code or text of others that is being replaced
           remake      a table that is made anew from open sources
           permission  waits for an answer
           remove      goes before the release
           planned     does not exist yet; must exist at the release
  note     free text. When the note of a file of ours points to NOTICE.md, the file must be named there

What fits no file: a final row is a fault, its file is gone or the pattern is wrong. Not a fault before the release, only a note: a row that is not
final (the work was done, or has not begun), and one whose whole folder is missing (a copy without the pictures).

NOTICE.md and CREDITS.md can hold parts that are only true as long as a file exists. Between
  <!-- keep while: menu/table.inc, thumbs/** --> and <!-- end -->
stands such a part; a first mark at the end of a line is for that line alone and has no end. When none of its files is published any more, the part has to go.
Gone too early is a fault as well, marked or not: see "holder" and "note".
A SHA-256 in NOTICE.md belongs to the file named last before it in the same paragraph and has to be right.

Which files are published: what tools/export_public_repo.py would copy. In a public copy, which does not have that script, all files are
but those .gitignore leaves out: what a build or the running menu leaves there is not published.
Nothing is written, nothing is started, no network. Exit code 0: in order, 1: faults found, 2: could not run.
"""
import argparse
import collections
import hashlib
import importlib.util
import os
import pathlib
import re
import sys
import tempfile

sys.dont_write_bytecode = True  # importing the export script must not leave a __pycache__ in the source
COLUMNS = ["pattern", "licence", "holder", "source", "notice", "state", "note"]
STATES = {"final", "rewrite", "remake", "permission", "remove", "planned"}
OURS = "PolyForm-Noncommercial-1.0.0"
UNCLEAR = "LicenseRef-None-Stated"
LICENCES = {OURS, "MIT", "BSD-2-Clause", "CC-BY-4.0",
            "LicenseRef-VINCO-Brand",         # name and logo: reserved, LICENSE-EXPLAINED.md
            "LicenseRef-Picture-Permission",  # pictures of others, used with their permission and credit
            "LicenseRef-Licence-Text",        # the text of a licence itself
            UNCLEAR}                          # its makers state no licence: named in NOTICE.md and excluded from ours
EXCLUDED = {"LicenseRef-Picture-Permission", UNCLEAR}
WRITTEN_BY_EXPORT = ["LIBRARY-SHA256SUMS.txt"]
# NOTICE.md must say this much about the licence of everybody who is still in the table
EXCLUSION = "excluded from the licence of VINCØ"
TEXTS = {"CC-BY-4.0": "creativecommons.org/licenses/by/4.0", "LicenseRef-Picture-Permission": EXCLUSION, UNCLEAR: EXCLUSION}
# ... and of these the whole text, with a copyright line for each holder: first words, last words, and SHA-256 of all between (one space between two
# words) -> whose text it is, "" for a text all share. BSD asks for the text of each holder, and the two differ in one line.
WHOLE = {"MIT": ("Permission is hereby granted, free of charge", "OTHER DEALINGS IN THE SOFTWARE.", {"fe2a9817987f862eaced948f0468c7f51d2fedfc48c5c505b246a49a3870e9a5": ""}),
         "BSD-2-Clause": ("Redistribution and use in source and binary forms", "POSSIBILITY OF SUCH DAMAGE.",
                          {"971850f7f84e5dc88bd6b52e0d0c1fbffdaec4eae2fd311b1511d42bf7855c51": "Tsuda Kageyu",         # MinHook: "the copyright holder"
                           "d7cb3cff77d04b5a07599ce36b6c68e356f7207eac65851506089b829cccfe43": "Vyacheslav Patkov"})}  # Hacker Disassembler Engine: "the regents"
COPYRIGHT = re.compile(r"\bcopyright\s+(?:\(c\)\s*|©\s*)?\d{4}", re.I)
CODE = {".c", ".cpp", ".h", ".inc", ".asm", ".py", ".ps1", ".bat", ".lua", ".ini", ".toml", ".yml", ".txt", ".tsv"}
FETCHED = re.compile(r"^\s*(?:FetchContent_Declare|ExternalProject_Add)\s*\(\s*([\w.\-]+)", re.M | re.I)
# What the first lines of a file say about its licence: "VINCØ, MIT", "SPDX-License-Identifier: MIT", and in the heads of tables
# "this file stays under CC BY 4.0" or "excluded from the licence of VINCØ"
CLAIM = re.compile(r"SPDX-License-Identifier:\s*([\w.\-]+)|\bVINC(?:Ø|O)[,;]?\s+\(?(MIT|GPL[\w.\-]*|BSD[\w.\-]*)\b"
                   r"|(?i:\bfile stays under (?:the )?(MIT|CC.BY.4\.0|BSD.2.Clause)\b)|(?i:\b((?:excluded from|not covered by) (?:our|the|VINC(?:Ø|O)'s) licence)\b)")
MARK = re.compile(r"<!--\s*(?:keep while:\s*(.*?)|(end))\s*-->", re.S)
HEX = re.compile(r"\b(?:[0-9a-f]{64}|[0-9a-f]{40})\b")
STALE = "take the row out"  # how every fault about a row without a file ends; tests/licence_pages_test.py asks for it


def fixed(pattern):
    return len(pattern.replace("*", ""))


def too_wide(pattern):
    """Does it fit files nobody has thought of? Neither its folders nor the name (without the ending) say what it is about."""
    *folders, name = pattern.split("/")
    stem = name.rpartition(".")[0] or name
    return "*" in pattern and not any(re.search(r"[^\W_]{3}", p) for p in folders + [stem])


def to_regex(pattern):
    out = ""
    for part in re.split(r"(\*\*|\*)", pattern):
        out += ".*" if part == "**" else "[^/]*" if part == "*" else re.escape(part)
    return re.compile(out + r"\Z")


def read_table(path):
    faults, rows = [], []
    lines = path.read_text(encoding="utf-8-sig").splitlines()
    if not lines or lines[0].split("\t") != COLUMNS:
        return [], [f"{path.name}: the first line must be: {' '.join(COLUMNS)}"]
    seen = {}
    for n, line in enumerate(lines[1:], 2):
        if not line.strip():
            continue
        cells = line.split("\t")
        if len(cells) != len(COLUMNS):
            faults.append(f"{path.name}:{n}: {len(cells)} columns instead of {len(COLUMNS)}")
            continue
        row = dict(zip(COLUMNS, cells), line=n, files=0, size=0)
        if row["licence"] not in LICENCES:
            faults.append(f"{path.name}:{n}: unknown licence {row['licence']}")
        if row["state"] not in STATES:
            faults.append(f"{path.name}:{n}: unknown state {row['state']}")
        if not row["holder"].strip():
            faults.append(f"{path.name}:{n}: nobody holds the rights in {row['pattern']}")
        if (row["licence"] in TEXTS or row["licence"] in WHOLE) and row["notice"] in ("-", "LICENSE.md") and row["state"] == "final":
            faults.append(f"{path.name}:{n}: {row['pattern']} belongs to others: {row['notice']} is not where their licence or credit stands")
        if too_wide(row["pattern"]):
            faults.append(f"{path.name}:{n}: a pattern for everything hides what is missing")
        if row["pattern"] in seen:
            faults.append(f"{path.name}:{n}: the same pattern as line {seen[row['pattern']]}")
        seen[row["pattern"]] = n
        row["regex"] = re.compile(r"(?!)") if row["pattern"].startswith("+") else to_regex(row["pattern"])
        rows.append(row)
    return rows, faults


def ignore_rules(source):
    """The lines of .gitignore: (pattern, takes it back, folders only, looks at the whole path)."""
    path, rules = source / ".gitignore", []
    for line in path.read_text(encoding="utf-8-sig").splitlines() if path.is_file() else []:
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        back, line = line.startswith("!"), line.lstrip("!")
        folder, line = line.endswith("/"), line.rstrip("/")
        out = ""
        for piece in re.split(r"(\*\*/|\*\*|\*|\?|\[[^\]]+\])", line.lstrip("/")):
            out += {"**/": "(?:.*/)?", "**": ".*", "*": "[^/]*", "?": "[^/]"}.get(piece) or (piece.replace("[!", "[^") if re.match(r"\[.", piece) else re.escape(piece))
        rules.append((re.compile(out + r"\Z"), back, folder, "/" in line))
    return rules


def ignored(rules, path, folder=False):
    """What git does not take. The last line that fits counts; nothing brings back what lies in a folder that is left out."""
    parts = path.split("/")
    for n in range(1, len(parts) + 1):
        out, is_folder = False, folder or n < len(parts)
        for regex, back, only_folders, whole in rules:
            if (is_folder or not only_folders) and regex.match("/".join(parts[:n]) if whole else parts[n - 1]):
                out = not back
        if out:
            return True
    return False


def published(source):
    script = source / "tools" / "export_public_repo.py"
    if script.is_file():
        spec = importlib.util.spec_from_file_location("export_public_repo", script)
        export = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(export)  # lists and functions only; the export itself starts from its main()
        files = [f for entry in export.INCLUDE + export.LOCAL_DATA for f in export.files_for(entry)]
        twice = [f for f, n in collections.Counter(files).items() if n > 1]
        return sorted(set(files)), [f"tools/export_public_repo.py lists {f} twice" for f in twice]
    files, rules = [], ignore_rules(source)
    for root, folders, names in os.walk(source):
        here = pathlib.Path(root).relative_to(source)
        folders[:] = [d for d in folders if d != ".git" and not ignored(rules, (here / d).as_posix(), True)]
        files += [f for f in ((here / n).as_posix() for n in names if n != ".git") if not ignored(rules, f)]
    return sorted(files), []


def fetched(source, files):
    """Names of the libraries the build downloads, with the file that says so."""
    found = {}
    for f in files:
        if (f.rsplit("/", 1)[-1] == "CMakeLists.txt" or f.endswith(".cmake")) and (source / f).is_file():
            for name in FETCHED.findall((source / f).read_text(encoding="utf-8", errors="replace")):
                found.setdefault(name, f)
    return found


def assign(files, rows, source):
    faults, belongs = [], {}
    for f in files:
        fits = [r for r in rows if r["regex"].match(f)]
        if not fits:
            faults.append(f"{f}: no licence")
            continue
        most = max(fixed(r["pattern"]) for r in fits)
        best = [r for r in fits if fixed(r["pattern"]) == most]
        if len(best) > 1:
            faults.append(f"{f}: two rows fit equally well: {best[0]['pattern']} and {best[1]['pattern']}")
            continue
        belongs[f] = best[0]
        best[0]["files"] += 1
        path = source / f
        best[0]["size"] += path.stat().st_size if path.is_file() else 0
    return belongs, faults


def claims(source, belongs):
    """Files whose first lines name another licence than the table does."""
    found = []
    for f, row in belongs.items():
        path = source / f
        if path.suffix.lower() not in CODE or not path.is_file():
            continue
        with open(path, encoding="utf-8", errors="replace") as text:
            top = [line for _, line in zip(range(12), text)]
        for n, line in enumerate(top, 1):
            m = CLAIM.search(line)
            if not m:
                continue
            if m.group(4):
                fits = row["licence"] not in (OURS, "LicenseRef-VINCO-Brand")  # a table of others, whatever its makers allow
            else:
                fits = plain(m.group(1) or m.group(2) or m.group(3)) == plain(row["licence"])
            if not fits:
                found.append(f"{f}:{n}: says {next(g for g in m.groups() if g)}, the table says {row['licence']}")
                break
    return found


def plain(licence):
    return re.sub(r"[^a-z0-9.]+", "-", licence.lower())


def folder_there(source, pattern):
    """Is the folder of this pattern in this copy? Files in the root: always."""
    folder = pattern.split("*")[0].rpartition("/")[0]
    return not folder or (source / folder).is_dir()


def parts(name, text, files):
    """The parts of a page that hang on files: faults in the marks, and parts whose files are gone."""
    faults, gone, begun = [], [], None
    for m in MARK.finditer(text):
        where = f"{name}:{text.count(chr(10), 0, m.start()) + 1}"
        in_line = text[text.rfind("\n", 0, m.start()) + 1:m.start()].strip()
        if m.group(2):
            if begun is None:
                faults.append(f"{where}: an end without its beginning")
            begun = None
            continue
        if not in_line and begun is not None:
            faults.append(f"{where}: the part that begins at {begun} has no end")
        begun = begun if in_line else where
        wanted = [to_regex(p.strip()) for p in m.group(1).split(",") if p.strip()]
        if not any(r.match(f) for r in wanted for f in files):
            gone.append(f"{where}: this part names files that are not published any more ({m.group(1)}); take it out")
    if begun is not None:
        faults.append(f"{begun}: this part has no end")
    return faults, gone


def whole_text(licence, notice):
    """Whose texts of this licence are there? Nobody's, when a copy of it is not complete, word for word."""
    first, last, known = WHOLE[licence]
    there = set()
    for m in re.finditer(re.escape(first), notice):
        end = notice.find(last, m.start())
        number = hashlib.sha256(notice[m.start():end + len(last)].encode("utf-8")).hexdigest() if end >= 0 else None
        if number not in known:
            return set()
        there.add(known[number])
    return there


def notice_faults(source, table, rows, belongs, page):
    """What NOTICE.md does not say, but has to, about the files that are published."""
    faults = []
    notice = " ".join(page.split())
    copyrights = [line for line in page.splitlines() if COPYRIGHT.search(line)]
    whole = {licence: whole_text(licence, notice) for licence in WHOLE}
    sections = []  # (text, the paths and patterns in it)
    for section in re.split(r"^(?=#{1,6} )", re.sub(r"<!--.*?-->", "", page, flags=re.S), flags=re.M):
        words = re.findall(r"`([\w.*\-/]+)`", section)
        sections.append((" ".join(section.split()), [to_regex(w + ("**" if w.endswith("/") else "")) for w in words if re.search(r"\w", w)]))
    files_of = collections.defaultdict(list)
    for f, r in belongs.items():
        files_of[r["pattern"]].append(f)
    for r in rows:
        pattern, licence = r["pattern"], r["licence"]
        where = f"{table.name}:{r['line']}: {pattern}"
        library = pattern.startswith("+")
        # what is still to be replaced and has no licence cannot stay as it is anyway: it is no matter for NOTICE.md
        if r["state"] == "remove" or licence == UNCLEAR and r["state"] in ("rewrite", "remake"):
            continue
        files = files_of[pattern] or ([pattern] if library or r["state"] == "final" and not folder_there(source, pattern) else [])

        def names(section, f):
            if library:  # by its name, and with the commit or checksum we build with
                return re.search(rf"\b{re.escape(f[1:])}\b", section[0], re.I) and all(number in section[0] for number in HEX.findall(r["source"]))
            return any(w.match(f) for w in section[1])

        if licence == OURS and "NOTICE.md" in r["note"]:
            lost = [f for f in files if not any(names(s, f) for s in sections)]
            if lost:
                faults.append(f"{where}: its note points to NOTICE.md, which does not name {lost[0]}")
        if licence not in TEXTS and licence not in WHOLE or not (files or r["state"] == "final"):
            continue
        if licence in WHOLE and not whole[licence]:
            faults.append(f"{where}: NOTICE.md does not hold the text of {licence}, whole and word for word")
        if licence in TEXTS and TEXTS[licence] not in notice:
            faults.append(f"{where}: NOTICE.md does not " + (f"say \"{EXCLUSION}\"" if licence in EXCLUDED else f"hold the text of {licence}"))
        about = []  # the sections that name one of the holders
        for holder in re.split(r";\s*", r["holder"]):
            known = [holder.split(" (")[0].split(" and ")[0]] + re.findall(r"\(([^)]*\.\w+)\)", holder)  # "Akrew (gtafits.com)": one of the two is enough
            if not any(k in notice for k in known):
                faults.append(f"{where}: NOTICE.md does not name {holder}")
                continue
            if licence in WHOLE and not any(k in line for k in known for line in copyrights):
                faults.append(f"{where}: NOTICE.md has no copyright line of {holder}")
            if licence in WHOLE and whole[licence] and holder in WHOLE[licence][2].values() and holder not in whole[licence]:
                faults.append(f"{where}: NOTICE.md does not hold the text of {licence} of {holder}, only that of others")
            his = [s for s in sections if any(k in s[0] for k in known)]
            about += his
            lost = [f for f in files if not any(names(s, f) for s in his)]
            if lost:
                faults.append(f"{where}: no section of NOTICE.md names {lost[0].lstrip('+')} together with {holder}: missing, or taken out too early")
        lost = [f for f in files if about and licence in EXCLUDED and not any(EXCLUSION in s[0] and names(s, f) for s in about)]
        if lost and EXCLUSION in notice:
            faults.append(f"{where}: NOTICE.md does not say \"{EXCLUSION}\" where it names {lost[0]}")
    return faults


def checksums(source, notice):
    """Every SHA-256 in NOTICE.md that belongs to a file of the repository is the one of that file."""
    faults = []
    for paragraph in re.split(r"\n\s*\n", notice):
        named = None
        for word in re.findall(r"`([^`\n]+)`", paragraph):
            if re.fullmatch(r"[0-9a-f]{64}", word):
                if named and hashlib.sha256((source / named).read_bytes()).hexdigest() != word:
                    faults.append(f"NOTICE.md: the SHA-256 of {named} is another one")
                named = None
            elif re.fullmatch(r"[\w.\-/]+", word) and (source / word).is_file():
                named = word
    return faults


def check(source, table, release, notice_file=None):
    """faults, rows, which file belongs to which row, files that say something else, notes"""
    rows, faults = read_table(table)
    notes = []
    if not rows:
        return faults or [f"{table.name}: no rows"], rows, {}, [], notes
    files, twice = published(source)
    faults += twice
    everything = files + [f for f in WRITTEN_BY_EXPORT if f not in files]
    belongs, more = assign(everything, rows, source)
    faults += more
    notice_file = notice_file or source / "NOTICE.md"
    page = notice_file.read_text(encoding="utf-8", errors="replace") if notice_file.is_file() else ""
    notice = " ".join(page.split())
    planned = {r["pattern"] for r in rows if r["state"] == "planned"}
    libraries = fetched(source, files)
    for name, where in sorted(libraries.items()):
        if not any(r["pattern"] == "+" + name for r in rows):
            faults.append(f"{where}: the build fetches {name}, which has no row +{name}")
    unpublished = {}
    for r in rows:
        where = f"{table.name}:{r['line']}: {r['pattern']}"
        library = r["pattern"].startswith("+")
        used = r["files"] or library
        if library:
            fetches = libraries.get(r["pattern"][1:])
            if not fetches:
                faults.append(f"{where}: no CMakeLists.txt fetches it; {STALE}")
            else:  # the version we name is the version we build with
                text = (source / fetches).read_text(encoding="utf-8", errors="replace")
                for number in HEX.findall(r["source"]):
                    faults += [f"{where}: {number} does not stand in {name}" for name, t in ((fetches, text), ("NOTICE.md", notice)) if number not in t]
        if not used and r["state"] != "planned":
            there = folder_there(source, r["pattern"])
            if release or (there and r["state"] == "final"):
                faults.append(f"{where}: fits no published file; {STALE}")
            else:
                notes.append(f"{where}: " + (f"fits no published file any more; {STALE}" if there else "its folder is not in this copy"))
        if r["notice"] != "-" and r["notice"] not in everything and r["notice"] not in planned:
            unpublished.setdefault(r["notice"], []).append(where)
        if r["licence"] in EXCLUDED and r["state"] == "final" and (r["note"].strip() in ("", "-") or r["notice"] != "NOTICE.md"):
            faults.append(f"{where}: {r['licence']} needs a note that says why it may ship, and NOTICE.md in the column notice")
    faults += [f"{name} is not published, but {len(at)} rows name it as their licence text or credit, for example {at[0]}" for name, at in unpublished.items()]
    faults += notice_faults(source, table, rows, belongs, page)
    faults += checksums(source, page)
    for name, text in (("NOTICE.md", page), ("CREDITS.md", (source / "CREDITS.md").read_text(encoding="utf-8", errors="replace") if (source / "CREDITS.md").is_file() else "")):
        wrong, gone = parts(name, text, everything)
        faults += wrong + (gone if release else [])
        notes += [] if release else gone
    says = claims(source, belongs)
    if release:
        for r in rows:
            where = f"{table.name}:{r['line']}: {r['pattern']}"
            if r["state"] == "planned" and not r["files"]:
                faults.append(f"{where}: does not exist yet ({r['note']})")
            elif r["state"] not in ("final", "planned"):
                faults.append(f"{where}: {r['state']}, {r['files']} files ({r['note']})")
        faults += says
        for name in ("NOTICE.md", "CREDITS.md"):  # both began as drafts with notes for the lead at the top
            text = notice if name == "NOTICE.md" else (source / name).read_text(encoding="utf-8", errors="replace") if (source / name).is_file() else ""
            if re.search(r"<!--\s*Draft for", text):
                faults.append(f"{name} still holds the note of its draft")
        for path in sorted(set(re.findall(r"`([\w.*\-/]+\.\w{1,4}|[\w.*\-/]+/)`", notice))):  # `a/b.txt`, `*/b.txt`, `a/`
            if re.search(r"\.(dll|asi)$", path):
                continue  # built, not published as source
            regex = to_regex(path + ("**" if path.endswith("/") else ""))
            if not any(regex.match(f) for f in everything):
                faults.append(f"NOTICE.md names {path}, which is not published")
    return faults, rows, belongs, says, notes


def report(rows, belongs):
    per = collections.OrderedDict()
    for r in rows:
        n = per.setdefault(r["licence"], [0, 0, collections.Counter()])
        n[0] += r["files"]
        n[1] += r["size"]
        n[2][r["state"]] += r["files"]
    print(f"{len(belongs)} published files")
    for licence, (files, size, states) in sorted(per.items(), key=lambda x: -x[1][0]):
        parts = ", ".join(f"{s} {n}" for s, n in states.most_common() if n)
        print(f"  {licence:32} {files:5} files {size / 1e6:8.1f} MB   {parts}")


def self_test():
    """Made-up repositories, each with one fault. They bring a short text of their own for the licence MIT."""
    text = f"{WHOLE['MIT'][0]}, as long as it is made up. {WHOLE['MIT'][1]}"
    number = hashlib.sha256(text.encode("utf-8")).hexdigest()
    WHOLE["MIT"][2][number] = ""
    try:
        return run_cases(text)
    finally:
        del WHOLE["MIT"][2][number]


def run_cases(mit):
    head = "\t".join(COLUMNS)
    good = [("a.txt", OURS, "us", "-", "LICENSE.md", "final", "-"), ("LICENSE.md", "LicenseRef-Licence-Text", "us", "-", "-", "final", "-"),
            ("NOTICE.md", OURS, "us", "-", "LICENSE.md", "final", "-"), ("LIBRARY-SHA256SUMS.txt", OURS, "us", "-", "LICENSE.md", "final", "-"),
            ("data/**", "MIT", "Somebody", "x", "data/LICENSE", "final", "-"), ("data/LICENSE", "LicenseRef-Licence-Text", "Somebody", "-", "-", "final", "-")]
    base = {"a.txt": "hello", "LICENSE.md": "text", "NOTICE.md": f"thanks to Somebody for `data/x/*`. {mit}\nCopyright (c) 2026 Somebody\n", "data/x/list.tsv": "1", "data/LICENSE": "MIT"}
    cases = [("in order", good, base, True, []),
             ("a file without a row", good, {**base, "new.png": "?"}, False, ["new.png: no licence"]),
             ("a row without a file", good + [("gone.txt", OURS, "us", "-", "-", "final", "-")], base, False, ["fits no published file"]),
             ("two rows that fit equally", good + [("data/x/*.tsv", "MIT", "Somebody", "-", "data/LICENSE", "final", "-"), ("data/*/x.tsv", OURS, "us", "-", "-", "final", "-")],
              {**base, "data/x/x.tsv": "1"}, False, ["two rows fit equally"]),
             ("a pattern for everything", good + [("**", OURS, "us", "-", "-", "final", "-")], base, False, ["hides what is missing"]),
             ("the same with a dot", good + [("*.*", OURS, "us", "-", "-", "final", "-")], {**base, "new.xyz": "?"}, False, ["hides what is missing"]),
             ("the same in any folder", good + [("*/*.*", OURS, "us", "-", "-", "final", "-")], {**base, "new/a.xyz": "?"}, False, ["hides what is missing"]),
             ("the same for one ending", good + [("**/*.png", OURS, "us", "-", "-", "final", "-")], {**base, "new/a.png": "?"}, False, ["hides what is missing"]),
             ("the same with a letter", good + [("*e*", OURS, "us", "-", "-", "final", "-")], {**base, "new.xyz": "?"}, False, ["hides what is missing"]),
             ("patterns that say what they are about", good + [("*_Names.tsv", OURS, "us", "-", "-", "final", "-"), ("docs/*.md", OURS, "us", "-", "-", "final", "-")],
              {**base, "X_Names.tsv": "1", "docs/a.md": "1"}, False, []),
             ("what a build and the running menu leave", good + [(".gitignore", OURS, "us", "-", "-", "final", "-")],
              {**base, ".gitignore": "/build-*/\n/mods/\n.vs/\nVINCO_*.tsv\n*.wave[0-9]\n", "mods/VINCO/de.txt": "1", "build-debug/x.txt": "1", "studio/.vs/x.json": "1", "VINCO_Catalog.tsv": "1", "a.wave1": "1", ".git/x": "1"},
              False, []),
             ("a new file beside them", good + [(".gitignore", OURS, "us", "-", "-", "final", "-")],
              {**base, ".gitignore": "/mods/\nVINCO_*.tsv\n!/VINCO_New.tsv\n", "studio/mods/x.txt": "1", "VINCO_New.tsv": "1"}, False, ["studio/mods/x.txt: no licence", "VINCO_New.tsv: no licence"]),
             ("a licence text that is not published", good + [("b.txt", "MIT", "Somebody", "-", "LICENSE-B.txt", "final", "-")], {**base, "b.txt": "1"}, False, ["LICENSE-B.txt is not published"]),
             ("a file NOTICE.md does not name", good, {**base, "NOTICE.md": base["NOTICE.md"].replace("`data/x/*`", "")}, False, ["names data/x/list.tsv together with Somebody"]),
             ("a file whose part of the notice went too early", good + [("b.txt", "MIT", "Somebody", "-", "NOTICE.md", "final", "-")], {**base, "b.txt": "1"}, False,
              ["names b.txt together with Somebody"]),
             ("a file that is named, but not beside its holder", good + [("b.txt", "MIT", "Somebody", "-", "NOTICE.md", "final", "-")],
              {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + "\n## Others\n\n`b.txt`\n"}, False, ["names b.txt together with Somebody"]),
             ("one of two holders without the file", good + [("b.txt", UNCLEAR, "Maker; Somebody", "-", "NOTICE.md", "final", "stays")],
              {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + f"`b.txt`\n## Tables\n\nMaker, {EXCLUSION}\n"}, False, ["names b.txt together with Maker"]),
             ("a file that is not excluded where it is named", good + [("b.txt", UNCLEAR, "Somebody", "-", "NOTICE.md", "final", "stays")],
              {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + f"`b.txt`\n## Pictures\n\n{EXCLUSION}\n"}, False, ["where it names b.txt"]),
             ("a file of ours whose note points to the notice", good + [("own.txt", OURS, "us", "-", "LICENSE.md", "final", "holds a list of others: NOTICE.md")], {**base, "own.txt": "1"}, False,
              ["does not name own.txt"]),
             ("a licence text that is cut off", good, {**base, "NOTICE.md": base["NOTICE.md"].replace("as long as it is", "")}, False, ["whole and word for word"]),
             ("a licence text without its end", good, {**base, "NOTICE.md": base["NOTICE.md"].replace(WHOLE["MIT"][1], "")}, False, ["whole and word for word"]),
             ("a second copy of it that is cut off", good, {**base, "NOTICE.md": base["NOTICE.md"] + WHOLE["MIT"][0]}, False, ["whole and word for word"]),
             ("a holder without a copyright line", good, {**base, "NOTICE.md": base["NOTICE.md"].replace("Copyright", "")}, False, ["no copyright line of Somebody"]),
             ("a file without a holder", good + [("b.txt", OURS, "", "-", "-", "final", "-")], {**base, "b.txt": "1"}, False, ["nobody holds the rights in b.txt"]),
             ("a file of others with our licence as its notice", good + [("b.txt", "MIT", "Somebody", "-", "LICENSE.md", "final", "-")], {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + "`b.txt`"},
              False, ["b.txt belongs to others"]),
             ("a holder NOTICE.md does not name", good + [("b.txt", "MIT", "Nobody", "-", "data/LICENSE", "final", "-")], {**base, "b.txt": "1"}, False, ["does not name Nobody"]),
             ("a notice without the licence text", good, {**base, "NOTICE.md": "thanks to Somebody"}, False, ["does not hold the text of MIT"]),
             ("a notice about a file that is gone", good, {**base, "NOTICE.md": base["NOTICE.md"] + " and `data/old.tsv`"}, True, ["names data/old.tsv"]),
             ("a notice that is still a draft", good, {**base, "NOTICE.md": "<!--\nDraft for 9.9\n-->\n" + base["NOTICE.md"]}, True, ["still holds the note of its draft"]),
             ("a library the build fetches, with a row", good + [("CMakeLists.txt", OURS, "us", "-", "-", "final", "-"), ("+fastlib", "MIT", "Somebody", "1.2", "NOTICE.md", "final", "-")],
              {**base, "CMakeLists.txt": "FetchContent_Declare(fastlib\n  URL x)", "NOTICE.md": base["NOTICE.md"] + "fastlib"}, False, []),
             ("a library the build fetches, without a row", good + [("CMakeLists.txt", OURS, "us", "-", "-", "final", "-")],
              {**base, "CMakeLists.txt": "FetchContent_Declare(fastlib\n  URL x)"}, False, ["the build fetches fastlib"]),
             ("a library nobody fetches any more", good + [("+oldlib", "MIT", "Somebody", "1.0", "NOTICE.md", "final", "-")], base, False, ["no CMakeLists.txt fetches it"]),
             ("an unknown licence", good + [("b.txt", "Beerware", "us", "-", "-", "final", "-")], {**base, "b.txt": "1"}, False, ["unknown licence"]),
             ("something open at the release", good + [("b.txt", UNCLEAR, "us", "-", "-", "permission", "ask")], {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + f" us, {EXCLUSION}"}, True, ["permission, 1 files"]),
             ("a table without a licence, named and excluded", good + [("b.txt", UNCLEAR, "Maker", "-", "NOTICE.md", "final", "stays")],
              {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + f" Maker, {EXCLUSION}, `b.txt`"}, True, []),
             ("a table without a licence, not excluded", good + [("b.txt", UNCLEAR, "Maker", "-", "NOTICE.md", "final", "stays")], {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + " Maker"}, False,
              ["does not say"]),
             ("a table without a licence, no reason given", good + [("b.txt", UNCLEAR, "Maker", "-", "NOTICE.md", "final", "-")],
              {**base, "b.txt": "1", "NOTICE.md": base["NOTICE.md"] + f" Maker, {EXCLUSION}, `pictures/`"}, False, ["needs a note"]),
             ("pictures in a copy without them", good + [("pictures/a_*", "LicenseRef-Picture-Permission", "Maker", "-", "NOTICE.md", "final", "stays")],
              {**base, "NOTICE.md": base["NOTICE.md"] + f" Maker, {EXCLUSION}, `pictures/`"}, False, []),
             ("pictures whose makers nobody names", good + [("pictures/a_*", "LicenseRef-Picture-Permission", "Maker", "-", "NOTICE.md", "final", "stays")],
              {**base, "NOTICE.md": base["NOTICE.md"] + f" {EXCLUSION}, `pictures/`"}, False, ["does not name Maker"]),
             ("a release without its pictures", good + [("pictures/a_*", "LicenseRef-Picture-Permission", "Maker", "-", "NOTICE.md", "final", "stays")],
              {**base, "NOTICE.md": base["NOTICE.md"] + f" Maker, {EXCLUSION}, `pictures/`"}, True, ["fits no published file"]),
             ("old code that is gone", good + [("old.txt", "MIT", "Nobody", "-", "-", "remove", "-")], base, False, []),
             ("a part of the notice whose file is there", good, {**base, "NOTICE.md": base["NOTICE.md"] + "\n<!-- keep while: data/x/* -->\nx\n<!-- end -->\n"}, True, []),
             ("a part of the notice whose file is gone", good, {**base, "NOTICE.md": base["NOTICE.md"] + "\n<!-- keep while: data/y/* -->\nx\n<!-- end -->\n"}, True, ["this part names files"]),
             ("the same for one line", good, {**base, "NOTICE.md": base["NOTICE.md"] + "\n\n| a | b |\n|---|---|\n| c | d <!-- keep while: data/y/* --> |\n"}, True, ["NOTICE.md:7: this part names files"]),
             ("a part of the notice without an end", good, {**base, "NOTICE.md": base["NOTICE.md"] + "\n<!-- keep while: data/x/* -->\nx\n"}, False, ["has no end"]),
             ("a checksum that is right", good, {**base, "NOTICE.md": base["NOTICE.md"] + "\n\n`data/x/list.tsv`, SHA-256 `" + hashlib.sha256(b"1").hexdigest() + "`"}, False, []),
             ("a checksum that is old", good, {**base, "NOTICE.md": base["NOTICE.md"] + "\n\n`data/x/list.tsv`, SHA-256 `" + "0" * 64 + "`"}, False, ["is another one"]),
             ("a library in another version than the table says", good + [("CMakeLists.txt", OURS, "us", "-", "-", "final", "-"), ("+fastlib", "MIT", "Somebody", "a" * 40, "NOTICE.md", "final", "-")],
              {**base, "NOTICE.md": base["NOTICE.md"] + " " + "a" * 40, "CMakeLists.txt": "FetchContent_Declare(fastlib\n  GIT_TAG " + "b" * 40 + ")"}, False, ["does not stand in CMakeLists.txt"]),
             ("a table that says it has another licence", good + [("b.txt", OURS, "us", "-", "-", "final", "-")], {**base, "b.txt": "# This file stays under CC BY 4.0"}, True, ["says CC BY 4.0"]),
             ("a table that says it is not ours", good + [("b.txt", OURS, "us", "-", "-", "final", "-")], {**base, "b.txt": "# excluded from our licence"}, True, ["says excluded from our licence"]),
             ("the same in other words", good + [("b.txt", OURS, "us", "-", "-", "final", "-")], {**base, "b.txt": "// Not covered by the licence of VINCO: a table of others"}, True, ["says Not covered by"]),
             ("a table of others that says it is not ours", good, {**base, "data/x/list.tsv": "# Not covered by the licence of VINCO: MIT licence, its text stands in NOTICE.md"}, True, []),
             ("a table that says the same as the row", good, {**base, "data/x/list.tsv": "# This file stays under the MIT licence"}, True, []),
             ("something planned at the release", good + [("CREDITS.md", OURS, "us", "-", "-", "planned", "draft")], base, True, ["does not exist yet"]),
             ("a file that says something else", good + [("b.lua", OURS, "us", "-", "-", "final", "-")], {**base, "b.lua": "-- a mod (VINCØ, MIT)"}, True, ["b.lua:1: says MIT"])]
    failed = 0
    for name, table, files, release, wanted in cases:
        with tempfile.TemporaryDirectory(prefix=f"vinco-licences-{os.getpid()}-") as tmp:
            root = pathlib.Path(tmp) / "repository"
            for f, text in files.items():
                (root / f).parent.mkdir(parents=True, exist_ok=True)
                (root / f).write_text(text, encoding="utf-8", newline="\n")
            path = pathlib.Path(tmp) / "licences.tsv"
            path.write_text("\n".join([head] + ["\t".join(r) for r in table]) + "\n", encoding="utf-8")
            faults = check(root, path, release)[0]
        ok = all(any(w in f for f in faults) for w in wanted) and (bool(faults) == bool(wanted))
        failed += not ok
        print("pass" if ok else "FAIL", name, "" if ok else faults)
    print("check_licences self-test:", "PASS" if not failed else f"FAIL ({failed})")
    return 1 if failed else 0


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--source", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    a.add_argument("--table", type=pathlib.Path)
    a.add_argument("--notice", type=pathlib.Path)
    a.add_argument("--release", action="store_true")
    a.add_argument("--list", action="store_true")
    a.add_argument("--self-test", action="store_true")
    a = a.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    if a.self_test:
        return self_test()
    a.table = a.table or a.source / "licences.tsv"
    if not a.source.is_dir() or not a.table.is_file():
        print(f"check_licences: cannot run: no table {a.table}", file=sys.stderr)
        return 2
    faults, rows, belongs, says, notes = check(a.source.resolve(), a.table, a.release, a.notice)
    if a.list:
        for f, r in sorted(belongs.items()):
            print(f"{f}\t{r['licence']}\t{r['pattern']}\t{r['state']}")
    report(rows, belongs)
    if says and not a.release:
        print(f"{len(says)} files name another licence in their first lines (a fault at the release), for example:")
        print("\n".join("  " + s for s in says[:5]))
    still = [r for r in rows if r["state"] not in ("final", "planned") and r["files"]]
    if still and not a.release:
        print(f"{len(still)} rows are not settled yet; --release names them")
    for n in notes:
        print("NOTE", n)
    for f in faults:
        print("FAULT", f)
    print("check_licences:", "PASS" if not faults else f"FAIL ({len(faults)} faults)")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
