# Lists the English texts the language tables (lang/*.txt) should have, and says what a table lacks.
#   python tools/lang_keys.py launch          the launch screen's and assistant's texts
#   python tools/lang_keys.py menu            the menu's labels: tabs, pages, sections, rows, choices, buttons
#   python tools/lang_keys.py check           coverage of lang/de.txt and lang/es.txt (exit 1 if a launch text is missing)
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LIT = r'"((?:[^"\\]|\\.)*)"'


def unescape(s):
    out = bytearray()
    i = 0
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s):
            c = s[i + 1]
            if c == "x":
                out.append(int(s[i + 2:i + 4], 16))
                i += 4
                continue
            out += {"n": b"\n", "t": b"\t", '"': b'"', "\\": b"\\"}.get(c, c.encode())
            i += 2
            continue
        out += s[i].encode("utf-8")
        i += 1
    return out.decode("utf-8", "replace")


def joined(text):
    # adjacent literals ("a" "b") become one
    return re.sub(r'"\s*\n?\s*"', "", text)


def launch_keys():
    keys = []
    ui = joined((ROOT / "menu/launch_ui.h").read_text(encoding="utf-8")) + joined((ROOT / "menu/launch_keys_page.h").read_text(encoding="utf-8"))
    for m in re.finditer(r"\bT\(s,\s*(?:[a-z == 1?]*\?\s*)?" + LIT + r"(?:\s*:\s*" + LIT + r")?", ui):
        keys += [g for g in m.groups() if g]
    block = ui[ui.index("kModTexts[] = {"):ui.index("inline const ModText* modText")]
    for m in re.finditer(LIT, block):
        if " " in m.group(1) or m.group(1)[:1].isupper():
            keys.append(m.group(1))
    block = ui[ui.index("kProfiles[] = {"):ui.index("inline bool inProfile")]
    for m in re.finditer(LIT, block):
        if not m.group(1).startswith(" "):
            keys.append(m.group(1))
    out = []
    for k in keys:
        k = unescape(k)
        if k not in out:
            out.append(k)
    return out


def menu_keys():
    keys = []
    files = sorted((ROOT / "menu").glob("*.inc")) + sorted((ROOT / "menu").glob("*.h")) + [ROOT / "menu/menu.cpp"]
    calls = r"\b(?:headline|onOff|oneOf|buttonFor|outOfReach|risky|slider|number|stepper|header|danger|confirmAction|lab|info|keyRow|tile|tab|opensPage|switchAbout)\(\s*(?:kOf\w+,\s*)?" + LIT
    for f in files:
        if "launch_" in f.name or f.name == "lang.h":
            continue
        text = joined(f.read_text(encoding="utf-8", errors="replace"))
        for m in re.finditer(calls, text):
            keys.append(m.group(1))
        for m in re.finditer(r"\{((?:\s*" + LIT + r"\s*,?)+)\}", text):  # option lists
            for o in re.finditer(LIT, m.group(1)):
                keys.append(o.group(1))
        for m in re.finditer(r"g_book\.sheets\[[A-Z_0-9]+\]\s*=\s*\{\s*" + LIT, text):
            keys.append(m.group(1))
    out, seen = [], set()
    for k in keys:
        k = unescape(k)
        if k in seen or not re.search(r"[A-Za-z]{2}", k) or len(k) > 90:
            continue
        seen.add(k)
        out.append(k)
    return out


def table(code):
    d = {}
    p = ROOT / "lang" / (code + ".txt")
    if p.exists():
        for line in p.read_text(encoding="utf-8-sig").splitlines():
            if line.startswith("#") or " => " not in line:
                continue
            if line.startswith("\\#"):
                line = line[1:]
            k, v = line.split(" => ", 1)
            d[k.replace("\\n", "\n")] = v
    return d


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else "check"
    if what == "launch":
        print("\n".join(launch_keys()))
    elif what == "menu":
        print("\n".join(k.replace("\n", "\\n") for k in menu_keys()))
    else:
        bad = False
        for code in ("de", "es"):
            t = table(code)
            la, me = launch_keys(), menu_keys()
            miss = [k for k in la if k not in t]
            have = sum(1 for k in me if k in t)
            print(f"{code}: {len(t)} texts; launch screen {len(la) - len(miss)} of {len(la)}; menu labels {have} of {len(me)}")
            for k in miss:
                print("  missing launch text:", k)
            bad = bad or bool(miss)
        sys.exit(1 if bad else 0)


main()
