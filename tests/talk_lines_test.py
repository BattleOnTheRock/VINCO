#!/usr/bin/env python3
"""What people say (Better Life > Conversations, talk_*.txt): nothing is cut off, nothing stays English (2026-12-22).

    python -I tests/talk_lines_test.py [source folder]

The mod itself says which line it cannot read (its test.lua plays them all). Here is looked at what it cannot know: that every text and
answer is in lang/de.txt and lang/es.txt with the same {names} in it, that none is longer than its box, that a line names a voice line
there is (menu/speech.h), and that the right click still goes to the mods before the menu's own list comes up. Widths are the font's own
(menu/font_widths.h) and the sizes those of the panel in menu/notes_core.h.
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
PART = ROOT / "mods-builtin/scripts/better-life/parts/conversations"
LINE, ANSWER = 150, 70  # bytes: three rows of a panel; vh.talk cuts an answer at 70
sys.stdout.reconfigure(encoding="utf-8")
problems = []


def table(code):
    out = {}
    for line in (ROOT / "lang" / f"{code}.txt").read_text(encoding="utf-8-sig").splitlines():
        key, arrow, value = line.partition(" => ")
        if arrow and not line.startswith("#"):
            out.setdefault(key, value)
    return out


tables = {"de": table("de"), "es": table("es")}
speech = (ROOT / "menu/speech.h").read_text(encoding="utf-8")
voice = set(re.findall(r'\{"([a-z_0-9]+)", *"', speech[speech.index("kLines[] = {"):speech.index("};", speech.index("kLines[] = {"))]))
fonts = (ROOT / "menu/font_widths.h").read_text(encoding="utf-8")
WIDE = {}
for first, name in ((0x20, "kAdvAscii"), (0xA0, "kAdvLatin")):
    numbers = re.search(name + r"\[\d+\] = \{(.*?)\}", fonts, re.S).group(1)
    WIDE.update({chr(first + i): int(n) / 200 for i, n in enumerate(re.findall(r"\d+", numbers))})


def width(text, size):  # in pixels of a 1920 screen
    return sum(WIDE.get(c, 0.6) for c in text) * size


files = sorted(PART.glob("talk_*.txt"))
lists = set()  # the moments without a line: an answer that leads there gets a sign at its right end
for block in re.split(r"^@", "\n".join(f.read_text(encoding="utf-8") for f in files), flags=re.M)[1:]:
    head, *rest = [r.strip() for r in block.split("\n")]
    if head.split()[0] != "menu" and not any(r and r[0] not in "#>" for r in rest):
        lists.add(head.split()[0])
lines = answers = 0
moments, leads = set(), []
for f in files:
    for no, raw in enumerate(f.read_text(encoding="utf-8").split("\n"), 1):
        s = raw.strip()
        at = f"{f.name}:{no}"
        if not s or s[0] == "#":
            continue
        if s[0] == "@":
            moments.add(s[1:].split()[0])
            continue
        answer = s[0] == ">"
        if answer:
            text, _, does = re.sub(r"^>~?\s*(?:\[[^\]]*\]\s*)?", "", s).partition("|")
            answers += 1
        else:
            _, _, rest = s.partition("|")
            text, _, does = rest.partition("|")
            lines += 1
        text = text.strip()
        if not text:
            problems.append(f"{at}: no text")
            continue
        for shown, code in [(text, "en")] + [(t.get(text), c) for c, t in tables.items()]:
            if shown is None:
                problems.append(f"{at}: not in lang/{code}.txt: {text}")
                continue
            if answer:  # the row: 400 px, the key's cap, the price or the sign; the font may shrink to 86 %
                right = (re.search(r"\bright=(\S+)", does) or ["", ""])[1] or ("\u203a" if set(re.findall(r"-> (\w+)", does)) & lists else "")
                room = 336 - (width(right, 18) + 14 if right else 0)
                if width(shown, 19.5 * 0.86) > room:
                    problems.append(f"{at}: {code}: does not fit its row ({width(shown, 19.5 * 0.86):.0f} of {room:.0f} px): {shown}")
            if len(shown.encode()) > (ANSWER if answer else LINE):
                problems.append(f"{at}: {code}: {len(shown.encode())} bytes, {ANSWER if answer else LINE} fit: {shown}")
            if sorted(re.findall(r"\{\w+\}", shown)) != sorted(re.findall(r"\{\w+\}", text)):
                problems.append(f"{at}: {code}: other {{names}} than the English text: {shown}")
            if "|" in shown or "#" in shown:
                problems.append(f"{at}: {code}: | and # cannot be shown here: {shown}")
        for word in re.findall(r"\bsay=(\w+)", does):
            if word not in voice:
                problems.append(f"{at}: no voice line is called {word}")
        for to in re.findall(r"(?:->|/)\s*([a-z_0-9]+)\s*(?=/|$)", does):
            leads.append((at, to))
for at, to in leads:
    if to not in moments and to not in ("end", "back"):
        problems.append(f"{at}: leads to @{to}, which is nowhere")
if lines < 600 or answers < 200 or len(files) < 5:
    problems.append(f"only {lines} lines and {answers} answers in {len(files)} files: are they all there?")
for moment in ("hello", "menu", "bye", "enough", "left", "interrupted", "called", "gun", "bystander", "walking", "first"):
    if moment not in moments:
        problems.append(f"the mod asks for @{moment}, and no file has it")

# the head of the panel: who it is on the left, what they feel on the right with its five marks
people = (PART / "people.lua").read_text(encoding="utf-8")
labels = re.findall(r'= "([^"]+)"', re.search(r"M\.LABEL = \{(.*?)\}", people, re.S).group(1)) + ["Passer-by"]
names = [n for w in ("MEN", "WOMEN") for n in re.findall(r'"(\w+)"', re.search(rf"local {w} = \{{(.*?)\}}", people, re.S).group(1))]
if len(labels) < 20 or len(names) < 60:
    problems.append(f"people.lua: only {len(labels)} kinds and {len(names)} names were read")
for code, t in [("en", {})] + list(tables.items()):
    side = max(width(t.get(f, f), 16.5) for f in ("Hates you", "Annoyed", "Neutral", "Friendly", "Likes you", "Frightened"))
    for kind in {t.get(k, k) for k in labels}:
        for shown in [kind] + [both if len(both) <= 20 else n for n in names for both in (f"{n}, {kind}",)]:
            if width(shown, 21 * 0.86) > 420 - 40 - 80 - 12 - side:
                problems.append(f"people.lua: {code}: does not fit the head of the panel: {shown}")

# who is asked first, and what the other parts say to each other
GLUE = {
    "menu/talk_menu.inc": ["if (!talkToMods(g_tk.pressed)) talkOpen(g_tk.pressed);"],
    "menu/platform_pages.inc": ["bool talkToMods(const Ped& p) { return g_lua.talkTo(p); }"],
    "menu/lua/api_basics.cpp": ['{"on_talk", vhOnTalk,', '{"translate", vhTranslate,'],
    "menu/lua/host.cpp": ["bool Host::talkTo(Entity who) {"],
    "menu/lua/testing.cpp": ['{"talk", testTalk}'],
    "menu/release_test.inc": ["if (all || g_doTalk) addChat(), addReturn();", "    chatEnd();", '#include "talk_probe.inc"', 'onOff("Talking to people", &g_doTalk)'],
    "menu/release_auto.inc": ['vhrt::g_doTalk = has("talk")'],
    "mods-builtin/scripts/better-life/main.lua": ["real.on_talk", "if run.talker then talkers() end"],
    "mods-builtin/scripts/better-life/parts/people-talk/main.lua": ['vh.emit("talk_say"', "who = tostring(p)})"],
    "mods-builtin/scripts/better-life/parts/friends/main.lua": ['vh.on("friend_add"', 'vh.emit("friend_added"'],
    "mods-builtin/scripts/better-life/parts/conversations/talk.lua": ["vh.story_person(p)", "0xA98783F1", 'vh.emit("police_called", {})'],
    "docs/lua-api.md": ["`vh.on_talk(fn)`", "`vh.translate(text) -> string`", "`talk_lines`", "`talk_say`"],
}
for path, wanted in GLUE.items():
    text = (ROOT / path).read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")
    problems += [f"{path}: missing: {w}" for w in wanted if w not in text]
talk = (PART / "talk.lua").read_text(encoding="utf-8")
probe = (ROOT / "menu/talk_probe.inc").read_text(encoding="utf-8")
for name, number in re.findall(r"(\w+) = 0x([0-9A-F]{8})", re.search(r"local POSE = \{(.*?)\}", talk, re.S).group(1)):
    if f"0x{number}u" not in probe:
        problems.append(f"menu/talk_probe.inc does not look at the posture {name}")

if problems:
    print("\n".join(problems))
    print(f"talk_lines_test: FAIL ({len(problems)} lines)")
    sys.exit(1)
print(f"talk_lines_test: PASS ({lines} lines and {answers} answers in {len(moments)} moments, 3 languages)")
