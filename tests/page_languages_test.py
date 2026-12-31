"""The pages for players exist in English, German and Spanish, and the three say the same.

Usage: python -I tests/page_languages_test.py [folder of the source]

Looked at is every page X.md below docs/ that has an X.de.md or X.es.md, and those of THREE in tests/page_links_test.py, which have to have both.
Checked in all of them: headings, tables and folded blocks. In those of THREE also: the line at the top that leads to the other two languages
and back to the main page of the same language, commands, code, numbers and links, that a link to a page of ours goes to the page of the same
language where there is one, and that no paragraph is missing or still in English.
Whether the links and headings are there is checked by tests/page_links_test.py; what the words mean, a person has to read.
"""
import importlib.util
import pathlib
import re
import sys
import urllib.parse

sys.dont_write_bytecode = True
HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("page_links_test", HERE / "page_links_test.py")
links = importlib.util.module_from_spec(spec)
spec.loader.exec_module(links)

LANGUAGES = {"en": "English", "de": "Deutsch", "es": "Español"}
OTHER_TEST = {"docs/README"}                      # the main page: tests/page_links_test.py
MADE = {"docs/MOD-GUIDE": "tools/build_mod_guide.py"}  # German and Spanish only, written by a program that has a check run
ENDING = {"en": ".md", "de": ".de.md", "es": ".es.md"}


def language_line(name, lang):
    """[← VINCØ](README.de.md) · [English](X.md) · **Deutsch** · [Español](X.es.md)"""
    home = {"en": "../README.md", "de": "README.de.md", "es": "README.es.md"}[lang]
    ways = [f"**{word}**" if code == lang else f"[{word}]({name}{ENDING[code]})" for code, word in LANGUAGES.items()]
    return " · ".join([f"[← VINCØ]({home})"] + ways)


def faults_of(name, texts, there):
    """name: docs/INSTALL; texts: {language: text}; there: the paths of all pages below docs/."""
    build = {lang: links.build_of(re.sub(r"(?m)^(</?details).*", r"\1", text)) for lang, text in texts.items()}
    out = [f"{name}{ENDING[lang]}: the build differs from {name}.md, {links.first_difference(build['en'][0], build[lang][0])}"
           for lang in ("de", "es") if build["en"][0] != build[lang][0]]
    if name not in links.THREE:
        return out
    short = name.rsplit("/", 1)[-1]
    for lang, text in texts.items():
        page = name + ENDING[lang]
        if language_line(short, lang) not in text.split("\n## ")[0].splitlines():
            out.append(f"{page}: the line with the languages is missing at the top: {language_line(short, lang)}")
        for target in links.targets(text):
            path = urllib.parse.unquote(target).partition("#")[0]
            if lang == "en" or not path.endswith(".md") or re.match(r"[a-z]+:", path) or path.endswith((".de.md", ".es.md")):
                continue
            own = "docs/" + path.removesuffix(".md") + ENDING[lang]
            if "/" not in path and own in there and path != short + ".md":
                out.append(f"{page}: links to {path}, there is {own}")
    for lang in ("de", "es"):
        a, b = sorted(build["en"][1]), sorted(build[lang][1])
        if a != b:
            out.append(f"{name}{ENDING[lang]}: the links differ from {name}.md, {links.first_difference(a, b)}")
        out += [f"{name}{ENDING[lang]}: {line}" for line in links.compare_texts(texts["en"], texts[lang], lang, name + ".md")]
    return out


def self_test():
    top = {lang: language_line("INSTALL", lang) for lang in LANGUAGES}
    good = {"en": f"# Install\n\n{top['en']}\n\nWhat you need for this, and how it is done with `a.dll`, 1,234.5 times.\n\n## Steps\n\n- [more](USING.md#keys)\n\n```\nrun it\n```\n",
            "de": f"# Installieren\n\n{top['de']}\n\nWas du dafür brauchst und wie es mit `a.dll` gemacht wird, 1.234,5 Mal.\n\n## Schritte\n\n- [mehr](USING.de.md#tasten)\n\n```\nrun it\n```\n",
            "es": f"# Instalar\n\n{top['es']}\n\nQué necesitas para esto y cómo se hace con `a.dll`, 1.234,5 veces.\n\n## Pasos\n\n- [más](USING.es.md#teclas)\n\n```\nrun it\n```\n"}
    there = {f"docs/{n}{e}" for n in ("INSTALL", "USING") for e in ENDING.values()}
    planted = [("good pages", "de", "", ""), ("a heading of another level", "de", "## Schritte", "### Schritte"), ("a missing heading", "es", "## Pasos\n\n", ""), ("other code", "de", "`a.dll`", "`b.dll`"),
               ("another number", "es", "1.234,5", "1.235,5"), ("another command", "de", "run it", "run that"), ("the English page behind a link", "es", "USING.es.md#teclas", "USING.md#keys"),
               ("a missing link", "de", "[mehr](USING.de.md#tasten)", "mehr"), ("the line with the languages", "de", " · **Deutsch**", ""),
               ("a paragraph in English", "de", "Was du dafür brauchst und wie es mit `a.dll` gemacht wird, 1.234,5 Mal.", "What you need for this, and how it is done with `a.dll`, 1,234.5 times.")]
    wrong = []
    for what, lang, old, new in planted:
        text = good[lang].replace(old, new, 1) if old else good[lang]
        got = faults_of("docs/INSTALL", {**good, lang: text}, there)
        if bool(got) != bool(old) or old and text == good[lang]:
            wrong.append(f"self test, {what}: {got}")
    return wrong


def main():
    root = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else HERE.parent
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    faults = self_test()
    there = {p.relative_to(root).as_posix() for p in (root / "docs").rglob("*.md")}
    names = sorted({re.sub(r"\.(?:de|es)\.md$", "", p) for p in there if re.search(r"\.(?:de|es)\.md$", p)} | set(links.THREE))
    looked = 0
    for name in names:
        if name in OTHER_TEST:
            continue
        wanted = {lang: root / (name + end) for lang, end in ENDING.items() if name not in MADE or lang != "en"}
        missing = [p.name for p in wanted.values() if not p.is_file()]
        if missing:
            faults.append(f"{name}: not in every language, missing: {', '.join(missing)}")
            continue
        looked += 1
        texts = {lang: p.read_text(encoding="utf-8") for lang, p in wanted.items()}
        if name in MADE:
            if links.build_of(texts["de"])[0] != links.build_of(texts["es"])[0]:
                faults.append(f"{name}: German and Spanish have another build: run {MADE[name]}")
        else:
            faults += faults_of(name, texts, there)
    for f in faults:
        print("FAIL: " + f)
    print(f"page_languages_test: {looked} pages in all languages, {len(faults)} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
