"""The wardrobe studio (menu/wardrobe_studio.inc): what the page renderer cannot see. Run: python -I tests/wardrobe_studio_test.py"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
src = (ROOT / "menu/wardrobe_studio.inc").read_text(encoding="utf-8")
menu = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
natives = (ROOT / "sdk/vinco/natives.h").read_text(encoding="utf-8", errors="replace")
code = re.sub(r"(?m)//.*$", "", src)
failed = []


def check(name, ok, why=""):
    if not ok:
        failed.append(f"{name}: {why}")


# Every clothing category of the catalogue has its place by name, not by the catch-all.
body = src[src.index("int placeOfCategory("):]
body = body[:body.index("\n}")]
named = set(re.findall(r'"([^"]+)"', src[:src.index("int placeOfCategory(")] + body))
words = (ROOT / "menu/clothes_words.h").read_text(encoding="utf-8")  # the titles of the categories
tops = re.search(r"kTopTitles\[\] = \{([^}]*)\}", words)
cats = {t for t in re.findall(r'\{0x[0-9A-F]{8}, "([^"]+)"\}', words)} | set(re.findall(r'"([^"]+)"', tops[1] if tops else ""))
check("categories", len(cats) >= 30 and cats <= named, f"without a place: {sorted(cats - named)}")

# The search field gets its keys from onKey; without that typing did nothing (2026-12-22).
hook = "bool wardrobe(const Press& p) { return wstudio::searchKey(code(p), p.scan); }"  # who is asked first: menu/keys_core.h with its test
check("search hook", menu.count(hook) == 1, "the key takers in menu.cpp do not pass keys on")
# The names of the clothes come in the player's language: "ärmel" and "armel" have to find "Ärmelhemd" here and in the libraries
# (textcore::searchable, tests/textcoretest.cpp), and every field has to take the letter at all (vhmenukeys::typedLetter, tests/menukeytest.cpp).
check("search beyond a to z", "std::string lowerCopy(const std::string& value) { return textcore::lowerLetters(value); }" in menu
      and "return textcore::searchable(value).find(lowerCopy(query)) != std::string::npos;" in menu and "const std::string hay = textcore::searchable(" in code, "names are compared from a to z only")
fields = 0
for file in [ROOT / "menu/menu.cpp", *sorted((ROOT / "menu").glob("*.inc"))]:
    text = file.read_text(encoding="utf-8")
    for field in re.finditer(r"^bool (?:\w*[sS]earchKey)\((DWORD vk[^)]*)\) \{\n(.*?)^\}", text, re.M | re.S):
        fields += 1
        check("search beyond a to z", "typedUtf8(vk, scanCode)" in field[2] and "pop_back" not in field[2], f"{file.name}: a field that takes a to z only, or half a letter off: {field[0][:60]}")
check("search beyond a to z", fields == 6, f"{fields} search fields found, six are known: header, libraries, wardrobe, vehicle parts, inspector, mods")

# The embedding interface as the character editor connects it (plain function pointers: no default arguments).
for sig in ("void drawEmbedded(float x, float y, float w, float h) {", "void inputEmbedded() {", "Rect embeddedHole(float x, float y, float w, float h) {",
            "void aimCamera(int cam) {", "void backToOwn() {", "bool shown() {", "void open() {", "void close() {"):
    check("interface", sig in src, f"missing: {sig}")

# A new clothes list while the studio is open: the chosen piece is found again by its number (menu/grid_pick.h, tests/gridpicktest.cpp),
# never by its place; a card or a dot of the picture before it is another piece by now, so a click on it does nothing.
build = code[code.index("void build() {"):code.index("void ensureBuilt() {")]
check("new list", "gridpick::pieceAt(g_itemHash, g_sel)" in build and "gridpick::again(" in build and "g_itemHash.push_back(x.hash)" in build
      and build.index("gridpick::pieceAt(") < build.index("g_itemHash.clear()"), "the chosen piece is not kept by its number")
click = code[code.index("void click(int arg) {"):code.index("void holdBackKey() {")]
check("new list, click", 0 < click.find("ensureBuilt();") < click.find("g_drawnMade != g_builtMade) return;") < click.find("tryOn("), "a click meets the old places")
check("include", "#include" not in code[code.index("namespace wstudio"):], "an include inside the namespace")
for bad in ("0x29A34B68232D56CB", "VirtualQuery", "SET_AMMO_IN_CLIP"):
    check("forbidden", bad not in code, bad)
for name in sorted(set(re.findall(r"\b[A-Z]{2,}::([A-Z][A-Z0-9_]{3,})\(", code))):
    check("native", re.search(rf"\b{name}\(", natives) is not None, f"{name} is not in sdk/vinco/natives.h")

# Every sentence of the studio is in both language files.
for lang in ("de", "es"):
    have = {l.split(" => ")[0].lstrip("\\") for l in (ROOT / f"lang/{lang}.txt").read_text(encoding="utf-8").splitlines() if " => " in l}
    says = [s for s in re.findall(r'"([A-Z][^"\\]*[a-z][^"\\]*[.!])"', code) if " " in s]
    missing = [s for s in says if s not in have and re.sub(r"\d[\d.]*\d|\d", "#", s) not in have]
    check(f"lang {lang}", len(says) > 20 and not missing, f"{missing}")

if failed:
    print("FAIL")
    for f in failed:
        print("  " + f)
    sys.exit(1)
print(f"PASS wardrobe_studio_test ({len(cats)} categories)")
