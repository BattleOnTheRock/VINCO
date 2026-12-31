"""The pages for players: every link leads somewhere, and the three main pages say the same.

Usage: python -I tests/page_links_test.py [folder of the source] [--strict]

Looked at are the main page in its three languages, the other pages in the top folder and all pages below docs/ that
tools/export_public_repo.py publishes. Checked:
  links      relative links, pictures and anchors, and full addresses of our own repository. The target has to be published as
             well: what is only in the working folder is a dead link for everybody else. Capitals count: GitHub tells them apart,
             Windows does not. In a copy of the public repository, which does not hold that script, everything in it is published
  main page  same build in English, German and Spanish, block by block: headings, paragraphs, points, table rows, commands, and
             in each of them the same numbers, code, bold type and about as much text, in the page's own language; the notice about the licence at the top, its section, its badge; both
             galleries of older versions complete, folded, closed
  programs   a program of tools/ or tests/ that a page names is there (not in the history: CHANGELOG.md, docs/releases/)
  words      what these pages must not say any more (OLD_WORDS)
  versions   the newest version is the one to use: no page recommends an older one, links to its download or calls the newest one a pre-release;
             the main pages and the text of the release name it near the top (NAME) and call those before it outdated
Working copies leave the galleries out. A missing gallery folder is a note, with --strict a fault; a gap in one that is there
always is a fault.
"""
import argparse
import ast
import os
import pathlib
import re
import sys
import tempfile
import urllib.parse

MAIN = {"en": "README.md", "de": "docs/README.de.md", "es": "docs/README.es.md"}
GALLERIES = {"docs/gallery": 37, "docs/gallery-0.4": 51}  # the galleries before 1.0.0, complete in all three languages
LEFT_OUT = ("docs/gallery/", "docs/gallery-0.4/", "docs/gallery-1.0/", "thumbs/")  # not in a working copy
MADE_BY_EXPORT = {"LIBRARY-SHA256SUMS.txt"}
MADE_BY_BUILD = set(".git build logs mods package".split())  # what may lie in a public copy without being published
OURS = "https://github.com/BattleOnTheRock/VINCO/"

# Faults of pages that a later package writes: a note until then, with --strict a fault. Whoever writes the page takes the line out.
WAITING = {}

# Pages this test also reads word by word. The others belong to generators and to the history (CHANGELOG, docs/releases).
OWN_PAGES = ["README.md", "docs/README.de.md", "docs/README.es.md", "ROADMAP.md", "docs/INSTALL.md", "docs/USING.md",
             "docs/TROUBLESHOOTING.md", "docs/KNOWN-ISSUES.md", "docs/WIDGETS.md", "docs/WEAPON-LIBRARY.md", "docs/UNIQUE-HASHES.md",
             "docs/BUILDING.md", "docs/DISCOVERY-LOGGER.md", "docs/GARAGE-RESEARCH.md", "docs/MOD-PLANS.md", "docs/map-names.md", "docs/radio.md",
             "docs/BETA.md", "docs/TESTING-WINDOWS.md"]
# The pages for players that exist in three languages beside the main page: X.md, X.de.md, X.es.md. tests/page_languages_test.py compares them
THREE = ["docs/INSTALL", "docs/DOWNLOAD", "docs/USING", "docs/TROUBLESHOOTING", "docs/KNOWN-ISSUES", "docs/COMPATIBILITY"]
OWN_PAGES += [f"{name}.{lang}.md" for name in THREE for lang in ("de", "es")] + ["docs/DOWNLOAD.md", "docs/COMPATIBILITY.md", "docs/MOD-GUIDE.de.md", "docs/MOD-GUIDE.es.md"]
# old names on purpose: the pages must not hold them
OLD_WORDS = [
    (r"not made, maintained or\s+supported|not to ViceHook|\(not at ViceHook\)|nicht bei ViceHook|no en ViceHook", "VINCØ apart from ViceHook"),
    (r"ViceMenu", "an old file name"),
    (r"VINCO/logs", "the log folder is mods\\VINCO\\logs"),
    (r"\bkm/?h\b", "speeds are kph and mph"),
    (r"SOURCES\.md|SPAWNING\.md|\(\.{0,2}/?LICENSE\)", "a page that is gone"),
    (r"VINCØ (?:is|stays|steht|ist|bleibt|está|es|sigue) (?:still )?(?:under|unter|bajo)[^.\n]{0,12}\bMIT\b", "the old licence"),
    (r"\b281\b|\bthe other 131\b", "a count from a table that is gone: the menu reads the standouts from the running game"),
    (r"licen[cs]e-MIT|Lizenz-MIT|licencia-MIT|under the \*\*MIT licence|unter der \*\*MIT-Lizenz|bajo la \*\*licencia MIT", "the old licence"),
    (r"not your Windows user name or folders|nicht deinen Windows-Namen oder deine Ordner|no tu nombre de Windows ni tus carpetas",
     "the path of the mods folder is in every log, with <user> for the name"),
    (r"not seen again, see|noch nicht wieder gesehen, siehe|aún sin volver a ver, consulta", "Collector was seen again on 2026-12-22"),
    (r"must not ship|native console|VINCO_Console", "something 1.0.0 does not have"),
    (r"\b[0-9]{2,} (?:functions|Funktionen|funciones)\b", "a number of functions written by hand"),
    (r"(?m)^\s*(?://|#|--) CUT ", "a line of the cutter"),
]
# The name of a version whose number does not say everything
NAME = {"1.0.0": "1.0 Preview Alpha", "1.1.0": "1.1"}
OLDER = r"(?:VINCØ )?v?0\.\d+\.(?:\d+|x)"  # a version before 1.0
# Advice to take an older version, in the words of the pages before 2026-12-24 and close to them. Read without links, stars and line ends
OLD_ADVICE = [re.compile(p, re.I) for p in (
    rf"\b(?:stay|remain|keep|stick) (?:on|with|to) (?:it\b|{OLDER})", rf"\bgo(?:ing)? back to {OLDER}", rf"(?<!do not )(?<!don't )\b(?:take|use|prefer|recommend|install) {OLDER}",
    r"\bversions? (?:that (?:was|were) |which (?:was|were) )?tested for long", r"\blong-tested version", rf"\btested for long:? {OLDER}", rf"{OLDER} (?:stays|remains|is) (?:still )?(?:available|the (?:stable|recommended|last))",
    rf"\bbleib (?:dabei|bei (?:der )?{OLDER})", rf"\bzurück zu(?:r)? {OLDER}", r"\bVersion, die lange getestet", r"\blange getestete Version", rf"\blange getestet:? {OLDER}", rf"\b(?:nimm|benutze) {OLDER}",
    rf"\bquédate con (?:ella|la {OLDER})", rf"\b(?:vuelve|volver) a (?:la )?{OLDER}", r"\bversión (?:que se probó|probada) durante mucho", rf"\bmás tiempo:? {OLDER}", rf"\b(?:usa|elige) (?:la )?{OLDER}",
    r"\bpre-release notice", r"\bread (?:it|this(?: release)?) as a pre-release", r"\bwie eine Vorabversion", r"\bcomo una versión preliminar|\bConsidérala una versión preliminar")]
OLD_DOWNLOAD = re.compile(re.escape(OURS) + r"releases/(?:tag|download)/v0\.\d+")
OUTDATED = {"en": "outdated and superseded", "de": "veraltet und überholt", "es": "anticuadas y reemplazadas"}
GERMAN = re.compile(r"\b(?:[Uu]nd|[Nn]icht|[Bb]itte|[Ww]erden|[Aa]nschließend|[Ff]ür)\b")

NOTICE = {
    "en": """> [!IMPORTANT]
> **Free to use, not for sale.** By downloading or using VINCØ you accept the [licence](LICENSE.md): no commercial use, neither of all of it nor of
> parts. This includes servers that sell anything. If you do not agree, please do not download or use it. [In plain words](LICENSE-EXPLAINED.md)
""",
    "de": """> [!IMPORTANT]
> **Kostenlos nutzbar, nicht zum Verkaufen.** Mit dem Herunterladen oder Benutzen von VINCØ akzeptierst du die [Lizenz](../LICENSE.md): keine kommerzielle
> Nutzung, weder ganz noch in Teilen. Das gilt auch für Server, die etwas verkaufen. Wenn du nicht einverstanden bist, lade VINCØ bitte nicht herunter
> und benutze es nicht. [In einfachen Worten](../LICENSE-EXPLAINED.md)
""",
    "es": """> [!IMPORTANT]
> **Uso gratuito, no para vender.** Al descargar o usar VINCØ aceptas la [licencia](../LICENSE.md): ningún uso comercial, ni completo ni en parte. Esto
> incluye los servidores que venden algo. Si no estás de acuerdo, no lo descargues ni lo uses. [En palabras sencillas](../LICENSE-EXPLAINED.md)
""",
}
SECTION = {
    "en": ("## Licence: free to use, not for sale", "**Why?**", "0.3.4 to 0.10.0"),
    "de": ("## Lizenz: frei nutzbar, aber nicht zum Verkaufen", "**Warum?**", "0.3.4 bis 0.10.0"),
    "es": ("## Licencia: de uso libre, pero no para vender", "**¿Por qué?**", "0.3.4 a 0.10.0"),
}
ORIGIN = {
    "en": "Since 1.0.0 the hook, the loader and the menu are VINCØ's own.",
    "de": "Seit 1.0.0 sind Hook, Loader und Menü eigener Code.",
    "es": "Desde la 1.0.0, el hook, el cargador y el menú son código propio.",
}
# The one paragraph that only the translations have: some of the pages behind the links are in English
ONLY_TRANSLATED = {"de": "Manche Seiten, die hier verlinkt sind, gibt es nur auf Englisch",
                   "es": "Algunas páginas que se enlazan aquí solo existen en inglés"}
# Small words that tell the languages apart; none of the English ones is a word of the other two
SMALL = {
    "en": "the and of is are with you your this that for to not it its from have which what when".split(),
    "de": "der die das den dem und ist sind nicht mit von ein eine für auf du dein im zu wird es was wenn aus nur".split(),
    "es": "el la los las de del que y un una con no para en se es son por tu su al lo si más".split(),
}
INSPIRED = {"en": "| **Inspired by** |", "de": "| **Vorbilder** |", "es": "| **Inspirado en** |"}


FENCE = r"^ *(```|~~~).*?^ *\1"  # a block of code


def without_code(text):
    text = re.sub(FENCE, "", text, flags=re.M | re.S)
    return re.sub(r"``.*?``|`[^`\n]*`", "", text)


def without_remarks(text):
    return re.sub(r"<!--.*?-->", "", text, flags=re.S)


def anchors(text):
    """The anchors GitHub makes from the headings of a page, and those the page sets itself."""
    out, seen = set(re.findall(r"""<a (?:id|name)=["']([^"']+)["']""", text)), {}
    for head in re.findall(r"^#{1,6} +(.+?) *#*$", re.sub(FENCE, "", text, flags=re.M | re.S), re.M):
        head = re.sub(r"!?\[([^\]]*)\]\([^)]*\)|<[^>]+>", r"\1", head)
        slug = re.sub(r"[^\w\- ]", "", head.lower()).replace(" ", "-")
        n = seen.get(slug, 0)
        seen[slug] = n + 1
        out.add(f"{slug}-{n}" if n else slug)
    return out


def targets(text):
    """Everything a page points to, in the order of the page: [words](target "title"), [name]: target, and HTML."""
    text = without_code(without_remarks(text))
    title = r"""(?:\s+(?:"[^"]*"|'[^']*'|\([^)]*\)))?"""
    found = []
    for pattern in (rf"\]\(\s*(?:<([^>\n]+)>|((?:[^()\s<>]|\([^()\s]*\))+)){title}\s*\)", rf"^ {{0,3}}\[(?!\^)[^\]\n]+\]:[ \t]*(?:<([^>\n]+)>|(\S+)){title}[ \t]*$",
                    r"""\b(?:src|href|srcset)\s*=\s*(?:"([^"]+)"|'([^']+)')"""):
        found += [(m.start(), m.group(1) or m.group(2)) for m in re.finditer(pattern, text, re.M)]
    return [t for _, t in sorted(found)]


def public_paths(root):
    """The allow-list of the export, read and not run. The script does not publish itself: where it is missing, the folder is a copy of the
    public repository, and everything in it is public but what a build makes."""
    script = root / "tools" / "export_public_repo.py"
    if not script.is_file():
        return [p.name + "/" * p.is_dir() for p in sorted(root.iterdir()) if p.name not in MADE_BY_BUILD]
    tree = ast.parse(script.read_text(encoding="utf-8"))
    lists = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and node.targets[0].id in ("INCLUDE", "LOCAL_DATA"):
            lists[node.targets[0].id] = ast.literal_eval(node.value)
    return lists["INCLUDE"] + lists.get("LOCAL_DATA", [])


def is_public(name, public):
    return any(name == p or (p.endswith("/") and (name + "/").startswith(p)) or p.startswith(name.rstrip("/") + "/") for p in public)


def published_pages(root, public):
    pages = [p.relative_to(root).as_posix() for p in list(root.glob("*.md")) + list((root / "docs").rglob("*.md"))]
    return sorted(p for p in pages if is_public(p, public))


class Report:
    def __init__(self):
        self.faults, self.notes = [], []

    def fault(self, text):
        if text not in self.faults:
            self.faults.append(text)

    def let_wait(self, waiting):
        """Known faults become notes; a known one that is gone has to leave the table."""
        for text, who in waiting.items():
            if text in self.faults:
                self.faults.remove(text)
                self.notes.append(f"waits for {who}: {text}")
            else:
                self.notes.append(f"mended, take it out of WAITING: {text}")


def check_links(root, pages, public, report, strict=False):
    cache, away, count = {}, {}, 0
    for name in pages:
        page = root / name
        text = page.read_text(encoding="utf-8")
        wiki = name.startswith("docs/wiki/")
        for target in targets(text):
            count += 1
            target = urllib.parse.unquote(target)
            ours = re.match(re.escape(OURS) + r"(?:blob|tree|raw)/main/([^#?]+)(?:#(.*))?$", target)
            if ours:
                path, frag, base = ours.group(1), ours.group(2) or "", root
            elif re.match(r"[a-z][a-z+.-]*:", target):
                continue
            else:
                path, _, frag = target.partition("#")
                base = page.parent
            file = (base / path).resolve() if path else page.resolve()
            if wiki and path and not file.exists() and "." not in path and (page.parent / (path + ".md")).exists():
                file = (page.parent / (path + ".md")).resolve()  # the wiki names its pages without an ending
            if file != root and root not in file.parents:
                report.fault(f"{name}: {target} leads out of the repository")
                continue
            rel = file.relative_to(root).as_posix() if file != root else ""
            written = pathlib.Path(os.path.normpath(base / path)) if path else file  # resolve() gives the capitals of the disk
            if file.exists() and written.name and file != root and written.relative_to(root).as_posix() not in (rel, rel.removesuffix(".md")):
                report.fault(f"{name}: {target}, but the file is {rel}: GitHub tells capitals apart")
            if not file.exists():
                folder = next((f for f in LEFT_OUT if (rel + "/").startswith(f)), None)
                if rel in MADE_BY_EXPORT:
                    continue
                if folder and not (root / folder).is_dir():
                    away[folder] = away.get(folder, 0) + 1
                    continue
                report.fault(f"{name}: {target} is not there")
                continue
            if rel and not is_public(rel, public):
                report.fault(f"{name}: {target} is there, but it is not published (tools/export_public_repo.py)")
            if frag and file.suffix == ".md":
                if file not in cache:
                    cache[file] = anchors(file.read_text(encoding="utf-8"))
                if frag not in cache[file]:
                    report.fault(f"{name}: {target}, no such heading in {rel}")
    for folder, n in sorted(away.items()):
        text = f"{folder} is not in this copy, {n} links into it were not looked at"
        report.fault(text) if strict else report.notes.append(text)
    return count


def build_of(text):
    """What has to be the same in the three languages: headings, tables, folded blocks, links without their language."""
    text = without_remarks(text)
    prose = re.sub(FENCE, "", text, flags=re.M | re.S)
    shape = []
    for line in prose.splitlines():
        line = re.sub(r"^> ?", "", line)
        head = re.match(r"(#{1,6}) ", line)
        if head:
            shape.append(head.group(1))
        elif line.startswith("|"):
            shape.append(f"table row with {len(re.findall(r'(?<!\\)\|', re.sub(r'`[^`]*`', '', line))) - 1} cells")
        elif line.startswith("<details") or line.startswith("</details") or line.startswith("[!"):
            shape.append(line)
    links = []
    for t in targets(text):
        path, _, frag = urllib.parse.unquote(t).partition("#")
        if t.startswith("https://img.shields.io"):
            links.append("a badge")
        elif re.match(r"[a-z]+:", t):
            links.append(t)
        elif not path:
            links.append("#")
        elif re.search(r"(?:^|/)README(?:\.(?:de|es))?\.md$", path):
            continue  # the way from one language to another
        else:
            path = re.sub(r"^(?:\.\./|docs/)+", "", path)
            path = re.sub(r"\.(?:de|es)\.md$", ".md", path)
            path = path.replace("MOD-GUIDE.md", "MODS.md")  # the English page about the mods has more than the guides and is written by hand
            path = re.sub(r"(map-leonida)-(?:en|de|es)\.", r"\1.", path)
            links.append(path)
    return shape, links


def blocks_of(text):
    """The page as [(kind, text)]: paragraphs, points, headings, rows of a table, lines of HTML, blocks of code."""
    out, current, code = [], None, None
    for line in without_remarks(text).splitlines():
        if re.match(r"^ *(?:```|~~~)", line):
            if code is None:
                code = []
            else:
                out.append(("code", "\n".join(code)))
                code = None
            current = None
            continue
        if code is not None:
            code.append(line.strip())
            continue
        line = re.sub(r"^ *> ?", "", line).strip()
        kind = next((k for k, p in (("heading", r"#{1,6} "), ("table row", r"\|"), ("point", r"[-*+] "), ("step", r"\d+\. "), ("HTML", r"<(?!/?(?:b|i|sub|sup)\b)"),
                                    ("picture", r"!\["), ("notice", r"\[!")) if re.match(p, line)), None)
        if not line:
            current = None
        elif kind:
            out.append([kind, line])
            current = out[-1] if kind in ("point", "step") else None
        elif current:
            current[1] += " " + line
        else:
            current = ["paragraph", line]
            out.append(current)
    return [tuple(b) for b in out]


def facts_of(text):
    """What a translation leaves as it is: numbers (1,234.5 is 1.234,5 in German), code without the words in <>, bold type."""
    shown = re.sub(r"\]\([^)]*\)|https?://\S+|<[^>]*>", "", re.sub(r"`[^`]*`", "", text))
    numbers = [re.sub(r"[.,  ](?=\d{3}\b)", "", n) for n in re.findall(r"\d+(?:[.,  ]\d+)*", shown)]
    numbers = [n.replace(",", ".") for n in numbers]
    code = [re.sub(r"\.(?:de|es)\.md", ".md", re.sub(r"<[^>]*>", "<>", c)) for c in re.findall(r"`([^`]+)`", text)]
    return {"numbers": sorted(numbers), "code": sorted(code), "bold type": [str(text.count("**") // 2)]}


def small_words(text, lang):
    words = re.findall(r"[^\W\d_]+", re.sub(r"\]\([^)]*\)|https?://\S+|<[^>]*>|`[^`]*`|\*[^*]+\*", " ", text).lower())
    return sum(w in SMALL[lang] for w in words)


def compare_texts(english, there, lang, page="README.md"):
    """The same page in two languages: what one says and the other does not. A person reads what the words mean; this sees text that is
    missing, not translated or has other facts."""
    a, b, out = blocks_of(english), blocks_of(there), []
    own = [n for n, (_, text) in enumerate(b) if text.startswith(ONLY_TRANSLATED[lang])]
    if len(own) != (page == "README.md"):
        out.append(f"the paragraph {ONLY_TRANSLATED[lang]!r} has to be there once")
    b = [block for n, block in enumerate(b) if n not in own]
    for (kind, text), (kind2, text2) in zip(a, b):
        where = f"{kind2} {text2[:60]!r}"
        if kind != kind2:
            out.append(f"{where} stands where {page} has the {kind} {text[:60]!r}")
            break  # everything behind it would be named, too
        if kind == "code":
            if page != "README.md":  # a list of files: the name, a gap, what it is
                text, text2 = (re.sub(r"(?m)(\S) {2,}.*$", r"\1", t) for t in (text, text2))
            if text != text2:
                out.append(f"{where}: other commands than {page}: {first_difference(text.splitlines(), text2.splitlines())}")
            continue
        facts, facts2 = facts_of(text), facts_of(text2)
        out += [f"{where}: other {what} than {page}, {facts2[what]} for {facts[what]}" for what in facts if facts[what] != facts2[what]]
        size, size2 = (len(re.sub(r"\]\([^)]*\)|<[^>]*>", "", t)) for t in (text, text2))
        if size > 60 and not 0.6 < size2 / size < 1.9:
            out.append(f"{where}: {size2} characters for {size} of {page}, something is missing")
        if small_words(text2, "en") >= 2 and small_words(text2, "en") > small_words(text2, lang):
            out.append(f"{where}: is in English")
    if len(a) != len(b) and not any("stands where" in line for line in out):
        out.append(f"{len(b)} blocks, {page} has {len(a)}")
    return out


def first_difference(a, b):
    for n, (x, y) in enumerate(zip(a, b)):
        if x != y:
            return f"number {n + 1}: {x!r} against {y!r}"
    return f"{len(a)} against {len(b)}: {(a[len(b):] or b[len(a):])[0]!r} has no partner"


def check_main_pages(root, report, strict=False):
    texts = {lang: (root / name).read_text(encoding="utf-8") for lang, name in MAIN.items()}
    shapes = {lang: build_of(t) for lang, t in texts.items()}
    for lang in ("de", "es"):
        for part, what in enumerate(("build", "links")):
            a, b = shapes["en"][part], shapes[lang][part]
            if what == "links":
                a, b = sorted(a), sorted(b)  # a sentence may name its links in another order
            if a != b:
                report.fault(f"{MAIN[lang]}: the {what} differ from README.md, {first_difference(a, b)}")
        for line in compare_texts(texts["en"], texts[lang], lang):
            report.fault(f"{MAIN[lang]}: {line}")
    for lang, text in texts.items():
        name = MAIN[lang]
        flat = " ".join(text.split())
        head = text.split("\n## ")[0]
        if NOTICE[lang] not in head:
            report.fault(f"{name}: the notice about the licence is not at the top, or its words differ")
        elif "releases/tag" in head.split("</div>")[-1].split(NOTICE[lang])[0]:
            report.fault(f"{name}: a download stands above the notice about the licence")
        for piece in SECTION[lang]:
            if piece not in text:
                report.fault(f"{name}: the section about the licence lacks {piece!r}")
        if "PolyForm%20Noncommercial-blue" not in head:
            report.fault(f"{name}: the badge of the licence is missing")
        if ORIGIN[lang] not in flat:
            report.fault(f"{name}: the sentence about the origin is missing: {ORIGIN[lang]}")
        if INSPIRED[lang] not in text:
            report.fault(f"{name}: the row {INSPIRED[lang]} is missing")
        folded = re.findall(r"^<details>\n(.*?)^</details>", text, re.M | re.S)
        if re.search(r"<details[^>]*open", text):
            report.fault(f"{name}: a folded gallery is open from the start")
        for folder, wanted in GALLERIES.items():
            short = folder if lang == "en" else folder.removeprefix("docs/")
            shown = set(re.findall(rf'<img src="{re.escape(short)}/([^"]+)"', text))
            inside = set(re.findall(rf'<img src="{re.escape(short)}/([^"]+)"', "".join(folded)))
            if len(shown) != wanted:
                report.fault(f"{name}: {len(shown)} pictures of {folder}, there are {wanted}")
            if shown != inside:
                report.fault(f"{name}: pictures of {folder} outside of a folded block")
            if (root / folder).is_dir():
                there = {p.name for p in (root / folder).iterdir() if p.suffix == ".webp"}
                if there != shown:
                    report.fault(f"{name}: not shown or not there, {folder}: {sorted(there ^ shown)[:5]}")


def check_programs(root, pages, report):
    """A page that says "made by tools/x.py" sends its reader there."""
    for name in pages:
        if name == "CHANGELOG.md" or name.startswith("docs/releases/"):
            continue
        for program in sorted(set(re.findall(r"(?<![\w/])(?:tools|tests)/[\w/-]+\.(?:py|ps1)\b", (root / name).read_text(encoding="utf-8")))):
            if not (root / program).exists():
                report.fault(f"{name}: names {program}, which is not there")


def check_words(root, report):
    for name in OWN_PAGES:
        page = root / name
        if not page.exists():
            report.fault(f"{name} is missing")
            continue
        text = page.read_text(encoding="utf-8")
        for pattern, why in OLD_WORDS:
            # old names on purpose: the update from 0.10.0 or older has to name the old files
            if pattern == "ViceMenu" and re.fullmatch(r"docs/INSTALL(?:\.de|\.es)?\.md", name):
                continue
            if "km/" in pattern and name.endswith((".de.md", ".es.md")):  # kph is English
                continue
            for m in re.finditer(pattern, text):
                report.fault(f"{name}:{text.count(chr(10), 0, m.start()) + 1}: {' '.join(m.group(0).split())!r} ({why})")
        if not name.endswith((".de.md", ".es.md")):
            m = GERMAN.search(without_code(re.sub(r"^\s*(?:town|street).*$", "", text, flags=re.M)))
            if m:
                report.fault(f"{name}: German in an English page: {m.group(0)!r}")


def plain(text):
    """The words of a page in one line: no addresses, brackets, stars or marks of a quotation."""
    text = re.sub(r"(?m)^ *> ?", "", without_remarks(text))
    return " ".join(re.sub(r"[*`\[\]|]", "", re.sub(r"\]\([^)]*\)", "]", text)).split())


def version_faults(name, text):
    words = plain(text)
    found = [m for pattern in OLD_ADVICE for m in pattern.finditer(words)]
    return [f"{name}: recommends an older version, or calls the newest one a pre-release: '...{words[max(0, m.start() - 40):m.end() + 20]}...'" for m in found] + [
        f"{name}: links to the download of an older version: {m[0]}" for m in OLD_DOWNLOAD.finditer(text)]


def top_faults(name, text, lang, shown):
    """Near the top: before the first heading of the second level."""
    top = plain(text.split("\n## ")[0])
    return [f"{name}: does not say {words!r} near the top" for words in (f"VINCØ {shown}", OUTDATED[lang]) if words not in top]


def check_versions(root, pages, report):
    more = [p.relative_to(root).as_posix() for p in sorted((root / ".github").rglob("*.yml"))]
    for name in pages + more:
        for line in version_faults(name, (root / name).read_text(encoding="utf-8")):
            report.fault(line)
    number = re.search(r"(?m)^project\(VINCO VERSION (\d+\.\d+\.\d+)", (root / "CMakeLists.txt").read_text(encoding="utf-8"))[1]
    for lang, name in MAIN.items():
        for page in (name, f"docs/releases/{number}{'' if lang == 'en' else '.' + lang}.md"):
            if not (root / page).is_file():
                report.fault(f"{page} is missing")
                continue
            for line in top_faults(page, (root / page).read_text(encoding="utf-8"), lang, NAME.get(number, number)):
                report.fault(line)


def self_test():
    """The checks find what they are made for: small pages with one fault each."""
    def run(pages, export=("README.md", "docs/"), extra=()):
        with tempfile.TemporaryDirectory(prefix="vinco_pages_") as tmp:
            root = pathlib.Path(tmp).resolve()
            script = [("tools/export_public_repo.py", f"INCLUDE = {list(export)!r}\nLOCAL_DATA = []\n")] if export else []
            for name, text in list(pages.items()) + script:
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(text, encoding="utf-8")
            for name in extra:
                (root / name).mkdir(parents=True, exist_ok=True)
            report = Report()
            public = public_paths(root)
            check_links(root, published_pages(root, public), public, report)
            check_programs(root, published_pages(root, public), report)
            return report

    good = {"README.md": "# A\n[b](docs/B.md#was-ist-vincø-100) [c](#a)\n```\n[no](no.md)\n```\n<!-- [no](no.md) -->\n",
            "docs/B.md": "# Was ist VINCØ 1.0.0?\n## Twice\n## Twice\n[up](../README.md#a) [t](#twice-1) "
                         "[full](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/B.md#twice) [out](https://example.org/x#y)\n"}
    cases = [
        ("good pages", good, {}, 0, 0),
        ("a missing page", {**good, "docs/C.md": "[x](D.md)"}, {}, 1, 0),
        ("a missing heading", {**good, "docs/C.md": "[x](B.md#three)"}, {}, 1, 0),
        ("a missing heading in the same page", {**good, "docs/C.md": "[x](#here)"}, {}, 1, 0),
        ("a missing picture", {**good, "docs/C.md": '<img src="images/x.png">'}, {}, 1, 0),
        ("a dead link in single quotes", {**good, "docs/C.md": "<a href='none.md'>x</a>"}, {}, 1, 0),
        ("a dead link with a title", {**good, "docs/C.md": "[x](none.md 'a') [x](none2.md \"a\") [x](B.md 'a')"}, {}, 2, 0),
        ("a dead link by name", {**good, "docs/C.md": "[x][ref] [y][up]\n\n[ref]: none.md\n[up]: B.md 'a'\n[^1]: a note\n"}, {}, 1, 0),
        ("a dead link with brackets in the name", {**good, "docs/C.md": "[x](none_(a).md)"}, {}, 1, 0),
        ("other capitals than the file", {**good, "docs/C.md": "[x](b.md) [y](../Docs/B.md) [z](./B.md) [d](../docs)"}, {}, 2, 0),
        ("other capitals in a full address", {**good, "docs/C.md": "[x](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/b.md)"}, {}, 1, 0),
        ("code between waves is no link", {**good, "docs/C.md": "~~~\n[x](none.md)\n~~~\n"}, {}, 0, 0),
        ("a target out of the repository", {**good, "docs/C.md": "[x](../../other.md)"}, {}, 1, 0),
        ("a target that is not published", {**good, "notes/N.md": "# N", "docs/C.md": "[x](../notes/N.md)"}, {}, 1, 0),
        ("a wrong full address", {**good, "docs/C.md": "[x](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/Z.md)"}, {}, 1, 0),
        ("a page that is not published is not read", {**good, "notes/N.md": "[x](none.md)"}, {}, 0, 0),
        ("a public copy, without the export script", {**good, "notes/N.md": "# N", "docs/C.md": "[x](../notes/N.md)"}, {"export": ()}, 0, 0),
        ("a dead link in a public copy", {**good, "docs/C.md": "[x](../notes/N.md)"}, {"export": ()}, 1, 0),
        ("a link into the build in a public copy", {**good, "build/N.md": "# N", "docs/C.md": "[x](../build/N.md)"}, {"export": ()}, 1, 0),
        ("a gallery that is not in the copy", {**good, "docs/C.md": "![x](gallery/a.webp)"}, {}, 0, 1),
        ("a gap in a gallery that is there", {**good, "docs/C.md": "![x](gallery/a.webp)"}, {"extra": ("docs/gallery",)}, 1, 0),
        ("a program that is not there", {**good, "docs/C.md": "made by `tools/export_public_repo.py` and `tools/gone.py`"}, {}, 1, 0),
        ("a program of the history", {**good, "docs/releases/0.1.0.md": "`tools/gone.py`", "docs/C.md": "`other/tools/gone.py`"}, {}, 0, 0),
        ("a sum that only the export writes", {**good, "docs/C.md": "[x](../LIBRARY-SHA256SUMS.txt)"}, {}, 0, 0),
    ]
    wrong = []
    for what, pages, more, faults, notes in cases:
        r = run(pages, **more)
        if (len(r.faults), len(r.notes)) != (faults, notes):
            wrong.append(f"self test, {what}: {r.faults} {r.notes}")
    if build_of("# A\n| a | b |\n[x](docs/README.de.md)\n") != build_of("# B\n| c | d |\n[y](../docs/README.es.md)\n"):
        wrong.append("self test: the same page in two languages is not seen as the same")
    if build_of("# A\n| a | b |\n") == build_of("# A\n| a |\n"):
        wrong.append("self test: a missing cell is not seen")
    english = ("# A\n**Why?** Because it is free, and because 958 people are in it. Nobody has to pay for the work of others.\n\n## Contents\n- **one** of `a <time>`, 1,234 rows\n- two\n\n"
               "| a | the text |\n\n```\ncopy a b\n```\n")
    german = ("# A\n**Warum?** Weil es frei ist und weil 958 Leute darin sind. Niemand muss für die Arbeit anderer bezahlen.\n\n" + ONLY_TRANSLATED["de"] + ".\n\n## Inhalt\n"
              "- **eins** von `a <Zeit>`, 1.234 Zeilen\n- zwei\n\n| a | der Text |\n\n```\ncopy a b\n```\n")
    planted = [
        ("the same page in German", "", "", 0),
        ("another number", "958", "985", 1),
        ("a number that is missing in a point", ", 1.234 Zeilen", "", 1),
        ("a point that is missing", "- zwei\n", "", 1),
        ("a paragraph without its text", " Weil es frei ist und weil 958 Leute darin sind. Niemand muss für die Arbeit anderer bezahlen.", "", 2),
        ("a sentence that is missing", " ist und weil 958 Leute darin sind. Niemand muss für die Arbeit anderer bezahlen", " 958", 1),
        ("an English paragraph", "**Warum?** Weil es frei ist und weil 958 Leute darin sind. Niemand muss für die Arbeit anderer bezahlen.", "**Why?** Because it is free, and because 958 people are in it. Nobody has to pay for it.", 1),
        ("one more paragraph", "- zwei\n", "- zwei\n\nNoch etwas.\n", 1),
        ("another command", "copy a b", "copy a c", 1),
        ("other code", "`a <Zeit>`", "`b <Zeit>`", 1),
        ("the paragraph of the translations is missing", ONLY_TRANSLATED["de"] + ".\n\n", "", 1),
    ]
    for what, old, new, faults in planted:
        got = compare_texts(english, german.replace(old, new, 1) if old else german, "de")
        if len(got) != faults or old and old not in german:
            wrong.append(f"self test, {what}: {got}")
    old = [("VINCØ is under the MIT licence.", 1), ("VINCØ steht unter der MIT-Lizenz.", 1), ("Versions 0.3.4 to 0.10.0 stay under the MIT licence they came with.", 0),
           ("New: 150 of 281 [Lab]", 1), ("a small bar with 48 functions", 1)]
    for text, faults in old:
        if sum(bool(re.search(p, text)) for p, _ in OLD_WORDS) != faults:
            wrong.append(f"self test, old words: {text!r}")
    advice = [  # what the pages said until 2026-12-24, and what they may say
        ("> **[0.9.0](x) is the last version that was\n> tested for long.** If you just want to play, stay on it.", True), ("please replace it with this version or go back to **0.9.0**.", True),
        ("a normal release with a pre-release\nnotice", True), ("why 0.9.0 stays available for everybody who wants the last long-tested version", True), ("**Please read it as a pre-release**", True), ("Use 0.9.0 if you like", True),
        ('<img alt="Tested for long: 0.9.0">', True), ("| the last version that was tested for long | [**0.9.0**](x) |", True), ("(0.9.0 stays the stable release)", True), (f"[old]({OURS}releases/tag/v0.9.0)", True),
        ("ist die letzte lange getestete Version. Wenn du einfach nur spielen willst, bleib dabei.", True), ("oder geh zurück zu 0.9.0", True), ("Bitte behandle sie wie eine Vorabversion.", True), ('alt="Lange getestet: 0.9.0"', True),
        ("es la última versión probada durante mucho tiempo. Si solo quieres jugar, quédate con ella.", True), ("sustitúyela por esta o vuelve a la 0.9.0", True), ("Considérala una versión preliminar", True), ('alt="Probada durante más tiempo: 0.9.0"', True),
        ("It is new since 0.9.0. Every version before it is outdated. (0.9.0 was the stable release then)", False), ("That does not mean it has been tested for long", False), ("Going back: `-Rollback`. Please do not use 0.10.0 any longer", False),
        ("If you go back to an older version, it finds its settings. In VINCØ since 0.9.0", False), ("Beta channel (pre-releases), test builds marked as pre-release", False), ("Lange getestet ist sie damit noch nicht", False),
        ("quédate quieto unos tres segundos", False), (f"[new]({OURS}releases/tag/v1.0.0)", False)]
    for text, faults in advice:
        got = version_faults("p", text)
        if bool(got) != faults:
            wrong.append(f"self test, advice {text!r}: {got}")
    top = "# A\n> **This is VINCØ 1.0 Preview\n> Alpha.** Those before are **outdated and superseded.**\n\n## B\n"
    tops = [(top, 0), (top.replace("Alpha", "Beta"), 1), ("# A\n\n## B\n" + top, 2)]
    for text, faults in tops:
        got = top_faults("p", text, "en", "1.0 Preview Alpha")
        if len(got) != faults:
            wrong.append(f"self test, the top of a page {text!r}: {got}")
    return wrong, len(cases) + len(planted) + len(old) + len(advice) + len(tops) + 2


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("root", nargs="?", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    ap.add_argument("--strict", action="store_true", help="a gallery that is not there is a fault (complete source, before a release)")
    args = ap.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    root = args.root.resolve()
    report = Report()
    report.faults, cases = self_test()
    public = public_paths(root)
    pages = published_pages(root, public)
    links = check_links(root, pages, public, report, args.strict)
    check_programs(root, pages, report)
    check_main_pages(root, report, args.strict)
    check_words(root, report)
    check_versions(root, pages, report)
    if not args.strict:
        report.let_wait(WAITING)
    for n in report.notes:
        print("note: " + n)
    for f in report.faults:
        print("FAIL: " + f)
    print(f"page_links_test: {len(pages)} pages, {links} links, {cases} cases of the self test, {len(report.faults)} faults")
    return 1 if report.faults else 0


if __name__ == "__main__":
    sys.exit(main())
