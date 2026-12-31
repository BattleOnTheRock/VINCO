"""The release page of the next version, while its number is not decided yet.

    python -I tools/next_release.py                      says what is there and what is wrong with it
    python -I tools/next_release.py --publish 1.1.0      at the release: writes docs/releases/1.1.0.md (.de, .es) out of the drafts and takes the drafts away

The drafts are docs/releases/next.md, next.de.md and next.es.md. Where the number belongs they say {version}, and links to
themselves lead to releases/next.md. What stands between the two draft marks is for readers of the draft and goes at the release.
WORKING_NAME is the one place with the name used until then. tests/release_page_test.py checks the drafts as long as they are there,
and after --publish the page of the version in CMakeLists.txt. That page then says what was published and stays as it is: start new
drafts with the first change of a mod after a release, or the test compares the published page with newer code.
"""
import argparse
import pathlib
import re
import sys

sys.dont_write_bytecode = True
ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKING_NAME = "1.1.0"  # not decided. Change it here, nowhere else

HERE = "{version}"
DRAFTS = {"en": "docs/releases/next.md", "de": "docs/releases/next.de.md", "es": "docs/releases/next.es.md"}
NOTE = re.compile(r"<!-- draft:start -->\n.*?<!-- draft:end -->\n\n?", re.S)


def there(root=ROOT):
    """{language: name of the draft}. All three or none: a page that is missing in one language is an error."""
    found = {lang: name for lang, name in DRAFTS.items() if (root / name).exists()}
    if found and len(found) != len(DRAFTS):
        sys.exit("next_release: only " + ", ".join(found.values()) + " is there, not " + ", ".join(n for l, n in DRAFTS.items() if l not in found))
    return found


def filled(text, name=WORKING_NAME):
    """The draft as a reader sees it, with the name in its places."""
    return text.replace(HERE, name)


def published(text, name):
    """The page for docs/releases/<name>.md: with the name, links to itself, and without the note for readers of the draft."""
    return re.sub(r"\breleases/next((?:\.de|\.es)?\.md)", lambda m: f"releases/{name}{m[1]}", filled(NOTE.sub("", text), name))


def faults(pages):
    """PAGES: name -> text of a draft."""
    out = []
    for page, text in pages.items():
        if HERE not in text.split("\n", 1)[0]:
            out.append(f"{page}: its title does not say {HERE}")
        if len(NOTE.findall(text)) != 1:
            out.append(f"{page}: needs the note that this is a draft, once, between <!-- draft:start --> and <!-- draft:end -->")
        out += [f"{page}:{n}: names {WORKING_NAME}, which is only the working name: write {HERE}" for n, line in enumerate(text.splitlines(), 1) if re.search(rf"(?<![\d.]){re.escape(WORKING_NAME)}(?![\d.]*\d)", line)
                and not re.search(r"Better Life\*? " + re.escape(WORKING_NAME), line)]
        out += [f"{page}: {m[0]!r} is no place for the name" for m in re.finditer(r"\{(?!version\})[a-z_]*version[a-z_]*\}", text)]
    return out


def main():
    ask = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ask.add_argument("--publish", metavar="X.Y.Z")
    name = ask.parse_args().publish
    drafts = there()
    if not drafts:
        print("next_release: no drafts, nothing to do")
        return 1 if name else 0
    texts = {page: (ROOT / page).read_text(encoding="utf-8") for page in drafts.values()}
    wrong = faults(texts)
    for fault in wrong:
        print("FAIL: " + fault)
    if wrong:
        return 1
    if not name:
        print(f"next_release: {', '.join(texts)}, working name {WORKING_NAME}")
        return 0
    if not re.fullmatch(r"\d+\.\d+\.\d+", name):
        sys.exit("next_release: --publish wants a number like 1.1.0")
    pages = {page.replace("/next", "/" + name): published(text, name) for page, text in texts.items()}
    for page in pages:
        if (ROOT / page).exists():
            sys.exit(f"next_release: {page} is there already, nothing was written")
    for page, text in pages.items():
        (ROOT / page).write_text(text, encoding="utf-8", newline="\n")
        print("written: " + page)
    for page in texts:
        (ROOT / page).unlink()
    print("the drafts are gone. Next: links to releases/next.md in README, ROADMAP and docs, then tests/page_links_test.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
