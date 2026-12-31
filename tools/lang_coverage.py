"""What a player can read in the menu, its mods and the phone apps, and what of it lang/de.txt and lang/es.txt lack.

    python -I tools/lang_coverage.py                    numbers per kind of text and language
    python -I tools/lang_coverage.py --missing de       the texts without a translation, as "kind<TAB>file:line<TAB>text"
    python -I tools/lang_coverage.py --missing de --kind label,value --files menu
    python -I tools/lang_coverage.py --json out.json    everything, for other tools

The texts are read from the sources: every string literal of menu/*.cpp|.inc|.h, of the Lua host (menu/lua) and of the Lua mods, with the call it stands
in ("notify(", "onOff(", "title = "), sentences put together with + or .. as one text. A number in between becomes #, as
in the tables; another value becomes a gap ({}), and such a text only counts as translated when the lookup finds a way
around the gap ("Label: value", "A > B"; the same rules as menu/lang.h, ported below).
Left out: logs, keys, file names and the data files of names (SKIP_FILES, NAMES). Counted apart: "name" (vehicles, weapons, clothing and
places as the game writes them), "internal" (natives, ids, errors of the Lua API, notes for the log), "test" (reports of the release test)
and "history" (the change log, and headings of the credits that only name people); these stay English on purpose. "credits" is the rest of the
credits, thanks and legal pages.
The release test (TEST_FILES): what stands in a row of a page (its label, description, question before it runs) is a visible text like any
other. What the test itself says and writes (steps, results, names of its parts, ids, reasons) is a report, and "test".
The Lua host (menu/lua): "host" is what it says to the player, a message or the reason why a mod is off (HOST_REASONS). The rest of it is
"internal": errors for the authors of mods, the table of functions, the log. A piece of it is written in Lua and stands in a raw string: that is read as
Lua, and its rows, help texts and messages are "host" as well (LUA_TEST: the tools of the mods' tests are not).
A number of the mods' own helpers (FORMS) and a text made with snprintf count too, when the buffer is given to notify().
"""
import argparse
import collections
import itertools
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
GAP = "{}"


# ------------------------------------------------------------------------------------------------ the lookup of menu/lang.h
def read_table(path):
    """[(line number, key, value)] of a language file, as loadFile reads it."""
    out = []
    for n, line in enumerate(pathlib.Path(path).read_text(encoding="utf-8-sig").split("\n"), 1):
        line = line.rstrip("\r")
        text = line.startswith("\\#")
        if text:
            line = line[1:]
        at = line.find(" => ")
        if not line or (line[0] == "#" and not text) or at <= 0:
            continue
        out.append((n, line[:at].replace("\\n", "\n"), line[at + 4:].replace("\\n", "\n")))
    return out


NUMBER = re.compile(r"[0-9](?:[0-9]|[.,](?=[0-9]))*")
SEPARATORS = (" > ", "  \u203a  ", " \u203a ", "  \u00b7  ", " \u00b7 ", ": ", " - ", " \u2014 ")
TAILS = ("  [Lab]", "  \u203a", " \u203a", " \u2026", "\u2026", "...", ":", ".")


def letters(s):
    return any(c.isascii() and c.isalpha() or ord(c) >= 0x80 for c in s)


def small(s):
    return any("a" <= c <= "z" for c in s)


UNITS = ("km", "mi", "yd", "ft", "mph", "kph")


def small_words(s):
    if s in UNITS:  # its number stands in the gap before it: "avg {} {}"
        return 0
    s = re.sub(r"(?<=[0-9#] )(?:km|mi|yd|ft|mph|kph)(?![^ ,])", "", s)
    return len(re.findall(r"(?:^| )[a-z](?=.)(?![^ ,]*,)", s, re.S))


def lua_fault(s):  # luaFault in menu/lang_gaps.h: "main.lua:226: attempt to compare number with nil"
    return bool(re.match(r"(?:(?!: |\. |\.lua:).)*\.lua:[0-9]", s, re.S))


def sentence(s):
    return small_words(s) >= 4 and not lua_fault(s)


def cuts_of(key, s, good):
    """What stands in the gaps of KEY when S is cut so that GOOD(pieces) says None: fitGap in menu/lang_gaps.h, the ways in the same order.
    GOOD gives the number of the first piece that cannot stay; only another end of that one or of one before it can help."""
    parts, tried = key.split(GAP), 0

    def after(part, at):  # where S goes on behind this piece of the key, None when it does not fit
        m = re.compile(re.escape(part).replace(r"\#", "(?:#|[0-9](?:[0-9]|[.,](?=[0-9]))*+)")).match(s, at)
        return m.end() if m else None

    def cuts(at, end, part, last):
        if end == at:
            return True
        if part[:1] == "#":
            return not s[end - 1].isdigit() and s[end:end + 1] and s[end] in "#0123456789"
        return bool(part) or last or not (s[end - 1].isalnum() and s[end:end + 1].isalnum())

    def go(n, at, got):  # (the pieces or None, the number of the piece that has to change)
        nonlocal tried
        last = n == len(parts) - 1
        ends = [len(s)] if last and not parts[n] else [*range(at + 1, min(len(s), at + 1600) + 1), at]
        for end in ends:
            if not cuts(at, end, parts[n], last):
                continue
            to = after(parts[n], end)
            if to is None:
                continue
            if last:
                if to != len(s):
                    continue
                tried += 1
                bad = good([*got, s[at:end]])
                if bad is None:
                    return [*got, s[at:end]], None
            else:
                found, bad = go(n + 1, to, [*got, s[at:end]])
                if found:
                    return found, None
            if tried > 64 or (bad is not None and bad < n - 1):
                return None, bad
        return None, None

    start = after(parts[0], 0)
    return None if start is None else go(1, start, [])[0]


def heads(s):  # headInside in menu/lang_gaps.h
    return ": " in s or " - " in s


class Table:
    def __init__(self, code, root=ROOT):
        self.of = {k: v for _, k, v in read_table(root / "lang" / f"{code}.txt")}
        self.caps = {k.upper(): v.upper() for k, v in self.of.items()}
        self.done = {}
        self.gaps = []  # lang_gaps.h: {} takes anything, at last nothing at all, # a number
        for k, v in self.of.items():
            solid = len(re.findall(r"[A-Za-z\u0080-\uffff]", k))
            if GAP in k and (solid >= 3 or k[0] == "["):
                rest = re.escape(k[:-2] if k.endswith(GAP) else k).replace(r"\{\}", "(.{1,1600}?|)").replace(r"\#", "(?:#|[0-9](?:[0-9]|[.,](?=[0-9]))*+)")
                self.gaps.append((-solid, -len(k), k, re.compile(rest + ("(.*)" if k.endswith(GAP) else ""), re.S), v))
        self.gaps.sort(key=lambda g: g[:3])

    def direct(self, s):
        if GAP in s:  # something else stands there when it is shown: that is a line with gaps, never one found as it is written
            return None
        for form in (s, NUMBER.sub("#", s)):
            if form in self.of:
                return self.of[form]
            if not small(form) and form in self.caps:
                return self.caps[form]
        return None

    def joined(self, s, most=4):
        hit = self.direct(s)
        if hit is not None or most <= 0:
            return hit
        for m in re.finditer(r"(?<=[.!?)]) +|\n+", s):
            if m.start() == 0 or m.end() == len(s):
                continue
            left = self.direct(s[:m.start()])
            right = self.joined(s[m.end():], most - 1) if left is not None else None
            if right is not None:
                return left + m[0] + right
        return None

    def find(self, s):
        """(translation or None, True when a part of it stayed English)"""
        got = self.look(s, 0, True)
        return got if got[0] is not None else self.look(s, 0, False)

    def look(self, s, depth, whole):
        """WHOLE: only an answer without a word of English in it, names apart; as in menu/lang.h."""
        if (s, depth, whole) not in self.done:
            self.done[s, depth, whole] = self.search(s, depth, whole)
        return self.done[s, depth, whole]

    def search(self, s, depth, whole):
        if not s or not letters(s):
            return None, False
        may_stay = (lambda piece: not small_words(piece)) if whole else (lambda piece: not sentence(piece))
        hit = self.joined(s)
        if hit is not None:
            return hit, False
        for sep in SEPARATORS:
            for m in re.finditer(re.escape(sep), s):
                left = self.direct(s[:m.start()]) if m.start() else None
                right = self.joined(s[m.end():]) if left is not None else None
                if right is not None:
                    return left + sep + right, False
        if ", " in s:  # "Broken leg, Bleeding, $40": every entry known by itself
            entries = [self.direct(piece) if letters(piece) else piece for piece in s.split(", ")]
            if None not in entries:
                return ", ".join(entries), False
        listed = None
        if depth == 0 and "  \u00b7  " in s:  # a list of any length: entry by entry
            pieces = [(piece, *self.look(piece, 1, whole)) for piece in s.split("  \u00b7  ")]
            made = "  \u00b7  ".join(got or piece for piece, got, _ in pieces), any(part or (got is None and wants(piece)) for piece, got, part in pieces)
            if all(got is not None for _, got, _ in pieces):
                return made
            if any(got is not None for _, got, _ in pieces) and not any(got is None and not may_stay(piece) for piece, got, _ in pieces):
                listed = made
        if len(s) > 2 and s[0] == '"' and s.find('"', 1) == len(s) - 1:  # what somebody says: "Good to see you"
            said, part = self.look(s[1:-1], depth + 1, whole)
            return (None, False) if said is None else (f'"{said}"', part)
        if depth >= (4 if whole else 3):
            return None, False
        cuts = sorted(((s.find(sep), sep) for sep in SEPARATORS if s.find(sep) > 0), key=lambda cut: cut[0])  # the first place first
        headed = False  # as in menu/lang.h: a line whose first gap would take in the head of another text ("Lua mod Taxi waits: ...") comes last
        for step in ("", "known head", "known gap", "name", "any"):
            if step and not headed:
                break
            if step in ("known head", "name"):
                for at, sep in cuts:
                    left, (l, lp), (r, rp) = s[:at], self.look(s[:at], depth + 1, whole), self.look(s[at + len(sep):], depth + 1, whole)
                    if r is not None and (l is not None or step == "name" and not small_words(left)):
                        return (l or left) + sep + r, lp or rp or (l is None and wants(left))
                continue
            for solid, _, k, form, value in self.gaps:
                if not form.fullmatch(s):
                    continue
                aside = [k[m.start() - 1:m.end() + 1] == "({})" for m in re.finditer(r"\{\}", k)]
                path = [k[m.start() - 1:m.start()] == "\\" for m in re.finditer(r"\{\}", k)]  # the name of a folder or a file is never looked up

                def good(pieces):
                    nonlocal headed
                    if k.startswith(GAP) and heads(pieces[0]) and step != "any" and (self.look(pieces[0], depth + 1, whole)[0] if step else self.direct(pieces[0])) is None:
                        headed = True
                        return 0
                    for n, piece in enumerate(pieces):
                        if not path[n] and self.look(piece, depth + 1, whole)[0] is None and (small_words(piece) >= 1 if whole or -solid < 12 else not aside[n] and sentence(piece)):
                            return n
                    return None

                pieces = cuts_of(k, s, good)
                if pieces is None:
                    continue
                found = [(g, *self.look(g, depth + 1, whole)) for n, g in enumerate(pieces) if not path[n]]
                return value, any(part or (got is None and wants(g)) for g, got, part in found)
        if listed:
            return listed
        if whole and ", " in s:  # "Clinic is late: $15 fee, you may drive again": every entry in its own way
            entries = [(piece, *self.look(piece, depth + 1, whole)) for piece in s.split(", ")]
            if any(got is not None for _, got, _ in entries) and all(got is not None or may_stay(piece) for piece, got, _ in entries):
                return ", ".join(piece if got is None else got for piece, got, _ in entries), any(part or (got is None and wants(piece)) for piece, got, part in entries)
        start, said, parts = 0, [], False
        for m in re.finditer(r'(?<=[.!?"]) (?=.)', s) if whole else ():  # "Money: open bills $42. Homes: 1, ...": every sentence in its own way
            piece = s[start:m.start()]
            dot = "." if piece.endswith(".") and self.look(piece[:-1], depth + 1, whole)[0] is not None else ""
            one, part = self.look(piece[:-1] if dot else piece, depth + 1, whole)
            if one is not None:
                start, parts = m.end(), parts or part
                said.append(one + dot)
        if start:
            one, part = self.look(s[start:], depth + 1, whole)
            if one is not None:
                return " ".join([*said, one]), parts or part
        for sep in SEPARATORS:
            at = s.rfind(sep)
            left = self.direct(s[:at]) if at > 0 and not letters(s[at + len(sep):]) else None
            if left is not None:
                return left + s[at:], False
        for at, sep in cuts:
            left, right = s[:at], s[at + len(sep):]
            (l, lp), (r, rp) = self.look(left, depth + 1, whole), self.look(right, depth + 1, whole)
            if l is None and r is None:
                continue
            if (l is None and not may_stay(left)) or (r is None and not may_stay(right)):
                continue
            part = lp or rp or (l is None and wants(left)) or (r is None and wants(right))
            return (l or left) + sep + (r or right), part
        for tail in TAILS:
            if len(s) > len(tail) and s.endswith(tail):
                head, part = self.look(s[:-len(tail)], depth + 1, whole)
                if head is not None:
                    return head + tail, part
        return None, False


# ------------------------------------------------------------------------------------------------ reading the sources
class Str(str):
    pass


ESC = {"n": "\n", "t": "\t", "r": "\r", "0": "\0", "a": "\a", "b": "\b", "f": "\f", "v": "\v"}


def unescape(s, lua=False):
    out, i = bytearray(), 0
    while i < len(s):
        c = s[i]
        if c != "\\" or i + 1 >= len(s):
            out += c.encode("utf-8", "replace")
            i += 1
            continue
        c = s[i + 1]
        if c == "x":
            m = re.compile(r"[0-9A-Fa-f]{1,2}").match(s, i + 2)
            out.append(int(m[0], 16) if m else 63)
            i = m.end() if m else i + 2
        elif c.isdigit():
            m = re.compile(r"[0-9]{1,3}" if lua else r"[0-7]{1,3}").match(s, i + 1)
            out.append(int(m[0], 10 if lua else 8) & 255) if m else None
            i = m.end() if m else i + 2
        elif c == "u":
            m = re.compile(r"u\{([0-9A-Fa-f]+)\}|u([0-9A-Fa-f]{4})").match(s, i + 1)
            out += chr(int(m[1] or m[2], 16)).encode("utf-8", "replace") if m else b"?"
            i = m.end() if m else i + 2
        elif c == "z" and lua:
            i += 2
            while i < len(s) and s[i].isspace():
                i += 1
        else:
            out += ESC.get(c, c).encode("utf-8")
            i += 2
    return out.decode("utf-8", "replace")


CPP = re.compile(r'''(?P<skip>\s+|//[^\n]*|/\*.*?\*/)|(?P<raw>R"(?P<d>[^(\s]*)\((?P<rs>.*?)\)(?P=d)")|(?P<str>(?:u8|L|u|U)?"(?:[^"\\\n]|\\.)*")|(?P<chr>L?'(?:[^'\\\n]|\\.)+')|(?P<id>[A-Za-z_]\w*(?:::~?\w+)*)|(?P<num>\.?[0-9](?:[\w.']|[eE][+-])*)|(?P<op>->|<<=?|>>=?|<=|>=|==|!=|&&|\|\||\+=|-=|\+\+|--|::|.)''', re.S)
LUA = re.compile(r'''(?P<skip>\s+|--\[(?P<e>=*)\[.*?\](?P=e)\]|--[^\n]*)|(?P<raw>\[(?P<d>=*)\[(?P<rs>.*?)\](?P=d)\])|(?P<str>"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')|(?P<id>[A-Za-z_][\w]*(?:[.:][A-Za-z_]\w*)*)|(?P<num>0[xX][0-9A-Fa-f]+|\.?[0-9](?:\.(?!\.)|[\w])*)|(?P<op>\.\.\.|\.\.|==|~=|<=|>=|<<|>>|//|::|.)''', re.S)


def tokens(text, lua):
    out, line, at = [], 1, 0
    if not lua:  # directives, with the lines they go on over
        text = re.sub(r"(?m)^[ \t]*#(?:[^\n\\]|\\(?:\r?\n|.))*", lambda m: re.sub(r"[^\n]", " ", m[0]), text)
    for m in (LUA if lua else CPP).finditer(text):
        line += text.count("\n", at, m.start())
        at = m.start()
        kind = m.lastgroup
        if m["skip"] is not None:
            continue
        if m["raw"] is not None:
            out.append(("str", m["rs"], line))
        elif m["str"] is not None:
            s = m["str"]
            wide = s[0] == "L"
            s = unescape(s[s.index('"') + 1:-1] if not lua else s[1:-1], lua)
            if not lua and out and out[-1][0] == ("wide" if wide else "str"):
                out[-1] = (out[-1][0], out[-1][1] + s, out[-1][2])
            else:
                out.append(("wide" if wide else "str", s, line))
        elif m["id"] is not None:
            out.append(("id", m["id"], line))
        elif m["num"] is not None:
            out.append(("num", m["num"], line))
        else:
            out.append(("op", m[0], line))
    return out


OPEN, CLOSE = {"(": ")", "[": "]", "{": "}"}, {")", "]", "}"}


def tree(toks):
    """Tokens with the brackets as nodes: ("group", "(", line, [children])."""
    root = []
    stack = [(None, root)]
    for t in toks:
        if t[0] == "op" and t[1] in OPEN:
            node = ("group", t[1], t[2], [])
            stack[-1][1].append(node)
            stack.append((OPEN[t[1]], node[3]))
        elif t[0] == "op" and t[1] in CLOSE:
            while len(stack) > 1:
                want, _ = stack.pop()
                if want == t[1]:
                    break
        else:
            stack[-1][1].append(t)
    return root


NUMBERS = re.compile(r"(?i)(to_string|size|round|floor|ceil|percent|abs|laps?|#)$")
FORMS = {"money": "$#", "clockText": "#:#", "hhmm": "#:#", "timeText": "#:#", "pct": "# %"}  # functions of the Lua mods that write a number, and how it looks
COUNTED = {"days": ["# day", "# days"], "H.time": ["# s", "# min"]}  # the same with a word that has two forms
WORDS_OF = {"street-life/main.lua": {"title": ["Loved", "Respected", "Unknown", "Disliked", "Feared"]}}  # and what a function of one file says, out of a table
MANY = 200  # so many texts one expression can give
LITERAL_CALLS = {"std::string", "string", "std::string_view", "tr", "vhlang::tr", "say", "std::u8string", "L", "T", "t"}


class Reader:
    """Every text in a tree of tokens: (line, context, [texts])."""

    def __init__(self, lua, fixed=None, pieces=None, file=""):
        self.lua = lua
        self.counted = {**COUNTED, **WORDS_OF.get(file, {})}
        self.pieces = pieces or []  # what the names of a Lua mod can hold: [(first line, last line, {"extra": [" - you lose health", ""]})], see pieces_of
        self.fixed = fixed or {}  # the texts that have a name: const char* const how = "..."
        self.plus = ".." if lua else "+"
        self.found = []
        self.own = None  # the name whose own value is read: in words = words .. " more" the name stands for what it held before

    def is_split(self, t):
        if t[0] == "op":
            if self.lua:
                return t[1] in (",", ";", "=", "==", "~=", "<", ">", "<=", ">=")
            return t[1] in (",", ";", "?", ":", "=", "==", "!=", "<", ">", "<=", ">=", "<<", "&&", "||", "+=", "!")
        return t[0] == "id" and (t[1] in ("and", "or", "return", "not", "then", "else", "elseif", "do", "end", "if", "local", "in", "function", "while") if self.lua
                                 else t[1] in ("return", "case", "else", "if", "const", "auto"))

    def segments(self, nodes):
        """[(the splitter before it, nodes, argument number, the splitter after it)]"""
        out, now, before, arg = [], [], "", 0
        for t in nodes:
            if self.is_split(t):
                out.append((before, now, arg, t[1]))
                if t[1] in (",", ";"):
                    arg += 1
                now, before = [], t[1]
            else:
                now.append(t)
        out.append((before, now, arg, ""))
        return out

    def parts(self, seg):
        out = [[]]
        for t in seg:
            if t[0] == "op" and t[1] == self.plus:
                out.append([])
            else:
                out[-1].append(t)
        return out

    def values(self, nodes):
        """What a bracket's content can be as text: its alternatives (a ? b : c, a and b or c)."""
        segs = [s for s in self.segments(nodes)]
        if len(segs) == 1:
            return self.text_of(segs[0][1])
        alt = []
        ends = ("or", "", ",", ";") if self.lua else (":", "", ",", ";")  # what comes before something else is a question: b in a ? "x" : b ? "y" : ""
        for before, seg, _, after in segs:
            if (before in ("?", ":") if not self.lua else before in ("and", "or")) and seg and after in ends:
                got = [""] if len(seg) == 1 and seg[0][:2] == ("str", "") else self.text_of(seg)  # "" is a text too: then the piece is not there
                alt += got if got else [GAP]
        return alt

    def text_of(self, seg):
        """The texts an expression a + b + c can give, or [] when it holds no literal."""
        out, literal = [""], False
        parts = [p for p in self.parts(seg)]
        for p in parts:
            if not p:
                continue
            got = self.part(p)
            if any(re.search(r"[^\s#{}]", g) for g in got):
                literal = True
            out = [a + b for a in out for b in got][:MANY]
        return out if literal else ([] if len(parts) == 1 else out if any(o.strip() and o != GAP for o in out) else [])

    def part(self, p):
        if len(p) == 1:
            t = p[0]
            if t[0] == "str":
                return [t[1]]
            if t[0] == "num":
                return ["#"]
            if t[0] == "group" and t[1] == "(":
                return self.values(t[3]) or [self.gap(t[3])]
            if t[0] == "id" and t[1] in self.fixed:
                return [self.fixed[t[1]]]
            if t[0] == "id" and self.held(t):
                return self.held(t)
            if t[0] == "id":
                return ["#" if NUMBERS.search(t[1].split(".")[-1].split("::")[-1]) else GAP]
        if len(p) == 2 and p[0][0] == "id" and p[1][0] == "group" and p[1][1] in "({":
            name = p[0][1]
            if name in LITERAL_CALLS or name.split("::")[-1] in ("tr", "say", "upper"):
                got = self.values(p[1][3])
                return ([g.upper() for g in got] if name.endswith("upper") else got) or [GAP]
            if self.lua and name in FORMS:
                return [FORMS[name]]
            if self.lua and name in self.counted:
                return self.counted[name]
            if is_format(name, p[1][3]):
                return self.format_text(p[1][3])[0]
            if self.lua and name == "table.concat" and p[1][3][:1] and p[1][3][0][0] == "id" and self.held(("id", LIST + p[1][3][0][1], p[0][2])):
                return self.held(("id", LIST + p[1][3][0][1], p[0][2]))  # one entry stands for all: the lookup takes a list entry by entry
            if self.held(p[0]):
                return self.held(p[0])
            return ["#" if NUMBERS.search(name.split("::")[-1].split(".")[-1]) else GAP]
        if self.lua and len(p) == 2 and p[0][0] == p[1][0] == "group" and p[0][1] == "(" and p[1][1] == "[" and len(p[0][3]) == 1 and p[0][3][0][1] == "{":
            fields = [self.alternatives(seg) for before, seg, _, after in self.segments(p[0][3][0][3]) if seg and before in ("", ",", "=") and after != "="]
            return [text for field in fields for text in field] or [GAP]  # ({stay = " stays", ...})[mode]
        if self.lua and len(p) == 3 and p[0][0] == "group" and p[1][1] == ":":
            return self.values(p[0][3]) or [GAP]
        if self.lua and p[0][0] == "group" and p[0][3] and p[0][3][0][0] == "str" and any(t[0] == "id" and t[1] == "format" for t in p):
            return [formatted(p[0][3][0][1])]
        if self.lua and p[0][1] == "#":
            return ["#"]
        if any(t[0] == "op" and t[1] in ("*", "/", "-", "%", "//") for t in p):
            return ["#"]
        last = p[-2][1] if p[-1][0] == "group" and len(p) > 1 else p[-1][1]
        return ["#" if isinstance(last, str) and NUMBERS.search(last.split("::")[-1]) else GAP]

    def gap(self, nodes):
        return "#" if any(t[0] == "op" and t[1] in ("*", "/", "-") or t[0] == "num" for t in nodes) else GAP

    def walk(self, nodes, path, named=""):
        caller = ""
        inside = path
        for before, seg, arg, after in self.segments(nodes):
            strs = [t for t in seg if t[0] == "str"]
            key = named
            if self.lua and before == "=" and prev and prev[-1][0] == "id":
                key = prev[-1][1]
            elif not self.lua and before in ("=", "+=") and prev:
                ids = [t[1] for t in prev if t[0] == "id"]
                key = ids[-1] if ids else ""
            elif before in ("?", ":", "and", "or", ",") or self.lua and before in COMPARES:  # kind = marks == 5 and "receipt" or "info"
                key = keep if before != "," or not self.lua else named
            keep = key
            ends = len(value_after(seg, 0)) if self.lua else len(seg)  # mode = "follow" vh.notify(...): what comes behind the value is another statement
            self.own = prev[-1][1] if self.lua and before == "=" and prev and prev[-1][0] == "id" else None
            got = self.text_of(seg[:ends] if before == "=" else seg) if (strs or any(t[0] == "group" for t in seg)) else []
            whole = [t for t in seg if t[0] == "op" and t[1] == self.plus]
            if got and (strs or whole) and after != "=":
                line = next((t[2] for t in seg if t[0] in ("str",)), seg[0][2])
                op = before if before in ("==", "!=", "~=") else after if after in ("==", "!=", "~=") else ""
                self.found.append((line, inside, arg, key, op, got))
            if got and after == "=" and strs and not self.lua:
                pass
            for i, t in enumerate(seg):
                if t[0] != "group":
                    continue
                if i >= ends:
                    key = ""
                name = seg[i - 1][1] if i and seg[i - 1][0] == "id" else ""
                if not name and i and seg[i - 1][0] == "group" and i > 1 and seg[i - 2][0] == "id":
                    name = seg[i - 2][1]
                if t[1] == "{" and i > 1 and seg[i - 2][0] == "id" and seg[i - 2][1].endswith("CatalogButton"):  # vhui::CatalogButton add{"ADD", ...}
                    name = seg[i - 2][1]
                if name == "push_back" and i > 2 and seg[i - 3][:2] == ("id", "buttons"):  # iv.buttons.push_back({"SHOW", ...})
                    name = "buttons.push_back"
                if t[1] == "(" and not name and whole and got:
                    # the bracket's alternatives are in the sentence already; calls inside it still count
                    self.inner(t[3], inside + [("", arg)], key, got)
                    continue
                if whole and got and name.split("::")[-1] in ("string", "tr", "to_string"):
                    continue
                rest = None if self.lua and t[1] == "[" else self.format_call(name, t[3], got if whole else [], (t[2], inside, arg, key, ""))
                index = self.lua and t[1] == "["  # before[tab .. "|" .. row]: what a table is asked with is no text
                self.walk(t[3] if rest is None else rest, inside + [("[" if index else name or ("{" if t[1] == "{" else t[1]), arg)], key)
            prev = seg

    def format_call(self, name, nodes, got, place=None):
        """string.format("%s: %d", ...): its texts belong to the place where the call stands. What is left to walk through; None: no such call."""
        if not is_format(name, nodes):
            return None
        texts, rest = self.format_text(nodes)
        if place and not all(any(text in g for g in got) for text in texts):
            self.found.append((*place, texts))
        return rest

    def format_text(self, nodes):
        """string.format("%s for %d days%s", money(sum), days, late and " (late)" or ""): "$# for # days (late)" and "$# for # days", and the nodes behind the
        text whose texts are not in it."""
        end = next((i for i, t in enumerate(nodes) if t[0] == "op" and t[1] == ","), len(nodes))
        values = []
        for t in nodes[end:]:
            if t[0] == "op" and t[1] == ",":
                values.append([t])
            else:
                values[-1].append(t)
        texts = [""]
        form = (self.text_of(nodes[:end]) or [nodes[0][1]])[0]
        places = len(re.findall(r"%[-+ #0-9.]*[a-zA-Z]", form.replace("%%", "")))  # "Taxi: " .. line .. " %s": what LINE has of its own comes first
        early = max(0, len(values) - places)
        rest = [t for value in values[:early] for t in value]
        shown = iter(values[early:])
        for piece in re.split(r"(%(?:%|[-+ #0-9.]*[a-zA-Z]))", form):
            put = [formatted(piece)]
            if re.fullmatch(r"%[-+ #0-9.]*[a-zA-Z]", piece):
                value = next(shown, [])
                known = self.alternatives(value[1:]) if piece == "%s" else []
                if len(value) == 3 and value[1][0] == "id" and value[1][1] in FORMS and value[2][0] == "group" and piece == "%s":
                    put = [FORMS[value[1][1]]]
                    rest += value
                elif any(re.search(r"[A-Za-z]{2}", text.replace(GAP, "")) for text in known):
                    put = known
                    rest += [t for t in value if t[0] == "group" and not self.text_of([t])]
                else:
                    rest += value
            texts = [a + b for a in texts for b in put][:MANY]
        for value in shown:
            rest += value
        return texts, rest

    def alternatives(self, nodes):
        """All a value can be: the texts of a and "b" or "", with "" for the empty one and a gap for what is no text."""
        if len(nodes) == 1 and nodes[0][0] == "str":
            return [nodes[0][1]]
        segs = self.segments(nodes)
        if len(segs) == 1:
            return (self.text_of(nodes) or (self.part(nodes) if len(self.parts(nodes)) == 1 else [GAP])) if nodes else [GAP]
        out = []
        for before, seg, _, after in segs:
            if seg and before in ("and", "or", "") and after in ("or", ""):
                out += self.alternatives(seg)
        return list(dict.fromkeys(out)) or [GAP]

    def held(self, t):
        """What the name of this token can hold where it stands: the innermost function that knows it decides."""
        plain = PLAIN + t[1] if t[1] == self.own else ""  # else " more" is said once more with every round of pieces_of, and again where the line itself is read
        around = [(last - first, names.get(plain) or names[t[1]]) for first, last, names in self.pieces if first <= t[2] <= last and t[1] in names]
        return min(around, key=lambda one: one[0])[1] if around else None

    def inner(self, nodes, path, key, got):
        for i, t in enumerate(nodes):
            if t[0] == "group":
                name = nodes[i - 1][1] if i and nodes[i - 1][0] == "id" else ""
                if name in LITERAL_CALLS:  # std::string("a piece"): in the sentence already, when part() could follow it
                    pieces = self.values(t[3])
                    if pieces and all(any(piece in g for g in got) for piece in pieces):
                        continue
                if name:
                    self.walk(self.format_call(name, t[3], got) or t[3], path + [(name, 0)], key)
                else:
                    self.inner(t[3], path, key, got)


COMPARES = ("==", "~=", "<", ">", "<=", ">=", "not")
LIST = "list:"  # before the name of a table: the texts in it
PLAIN = "plain:"  # before a name: what it holds without the texts that "name = name .. more" has made of it
STOPS = {"end", "local", "if", "for", "while", "repeat", "return", "then", "do", "else", "elseif", "break", "until", "goto"}
HELD = 24  # more texts than that and a name is a name again


def value_after(nodes, i, skip=0):
    """The nodes of the expression that begins at I: up to a comma, a word that begins a statement, or two operands side by side. SKIP: as many values further on."""
    while skip and i < len(nodes):
        i += 1
        skip -= nodes[i - 1][:2] == ("op", ",")
    out = []
    for t in nodes[i:]:
        name = t[0] == "id" and t[1] not in ("and", "or", "not")
        if t[0] == "op" and t[1] in (",", ";", "=") or name and (t[1] in STOPS or out and (out[-1][0] in ("str", "num", "group") or out[-1][0] == "id" and out[-1][1] not in ("and", "or", "not"))):
            break
        out.append(t)
    return out


def pieces_of(src):
    """What the names of a Lua file can hold, as [(first line, last line, {name: [texts]})]: a variable, a parameter (what the calls in this file give to it), and a
    function that returns a text. "Courier: parcel given back" .. endTour() is looked up as the player reads it then, not piece by piece."""
    lines, functions = src.split("\n"), []  # (first line, last line, name, parameters)
    for n, line in enumerate(lines, 1):
        m = re.match(r"([ \t]*)(?:local )?function ([\w.:]+)\(([^)]*)\)", line) or re.match(r"([ \t]*)[^-\s].*?()\bfunction\(([^)]*)\)[ \t]*(?:--.*)?$", line)
        if m:
            ends = re.compile(re.escape(m[1]) + r"end\b")
            last = n if m[2] and re.search(r"\bend[ \t]*(?:--.*)?$", line) else next((k for k in range(n + 1, len(lines) + 1) if ends.match(lines[k - 1])), n)
            functions.append((n, last, m[2], [one.strip() for one in m[3].split(",")]))
    named = collections.defaultdict(list)
    for f in functions:
        named[f[2]].append(f)
    named = {name: of[0] for name, of in named.items() if name and len(of) == 1}
    whole = (0, len(lines) + 1)
    assigned = []  # ((first, last), name, nodes of the value)

    def scope(line):
        return min((f[:2] for f in functions if f[0] <= line <= f[1]), key=lambda f: f[1] - f[0], default=whole)

    def listed(t):
        """Where a list is known: as long as the function runs that makes it, or everywhere."""
        around = sorted((f[:2] for f in functions if f[0] <= t[2] <= f[1]), key=lambda f: f[1] - f[0])
        return next((f for f in around if re.search(r"\blocal [\w, ]*\b" + re.escape(t[1]) + r"\b", "\n".join(lines[f[0] - 1:f[1]]))), whole)

    def look(nodes, inside):
        for i, t in enumerate(nodes):
            before = nodes[i - 1] if i else ("", inside)
            if t[0] == "group":
                f = named.get(before[1]) if before[0] == "id" else None
                if f and t[1] == "(" and not (i > 1 and nodes[i - 2][:2] == ("id", "function")):
                    args = [[]]
                    for one in t[3]:
                        if one[:2] == ("op", ","):
                            args.append([])
                        else:
                            args[-1].append(one)
                    assigned.extend((f[:2], p, arg) for p, arg in zip(f[3], args) if p and arg)
                if before[:2] == ("id", "table.insert") and t[3][:1] and t[3][0][0] == "id":  # table.insert(t, "..."), table.insert(t, 1, "...")
                    assigned.append((listed(t[3][0]), LIST + t[3][0][1], value_after(t[3], max(k for k, one in enumerate(t[3]) if one[:2] == ("op", ",")) + 1 if len(t[3]) > 1 else 1)))
                if t[1] == "[" and t[3][:2] == [("op", "#", t[2]), ("id", before[1], t[2])]:  # t[#t + 1] = "...", also as sum, t[#t + 1] = sum + 1, "..."
                    at = next((k for k in range(i + 1, min(i + 8, len(nodes))) if nodes[k][:2] == ("op", "=")), 0)
                    first = i - 1
                    while first > 1 and nodes[first - 1][:2] == ("op", ",") and nodes[first - 2][0] == "id":
                        first -= 2
                    if at:
                        assigned.append((listed(before), LIST + before[1], value_after(nodes, at + 1, (i - 1 - first) // 2)))
                look(t[3], t[1])
            elif t[0] == "id" and nodes[i + 1:i + 2] and nodes[i + 1][:2] == ("op", "=") and before[:2] != ("op", ",") and not (inside == "{" and before[1] in ("{", ";")):
                assigned.append((scope(t[2]), t[1], value_after(nodes, i + 2)))
            elif t[:2] == ("id", "return"):
                f = min((f for f in functions if f[0] <= t[2] <= f[1]), key=lambda f: f[1] - f[0], default=None)
                if f and f[2] and named.get(f[2]) == f:
                    assigned.append((whole, f[2], value_after(nodes, i + 1)))
    look(tree(tokens(src, True)), "")

    out = []
    for _ in range(3):  # a piece may hold a piece
        reader, found = Reader(True, None, out), collections.defaultdict(lambda: collections.defaultdict(list))
        first_hand = collections.defaultdict(lambda: collections.defaultdict(list))
        for where, name, nodes in assigned:
            empty = not nodes or any(t[0] == "id" and t[1] in ("function", "nil", "false") for t in nodes[:1])
            reader.own = name if not empty and nodes[0][:2] == ("id", name) else None  # words = words .. " more"
            texts = [] if empty else reader.alternatives(nodes)
            found[where][name] += texts
            if not reader.own:
                first_hand[where][name] += texts
        out = []
        for (first, last), names in found.items():
            texts = {name: list(dict.fromkeys(of)) for name, of in names.items()}
            texts = {name: of for name, of in texts.items() if len(of) <= HELD and any(re.search(r"[A-Za-z]{2}", one.replace(GAP, "")) for one in of)}
            texts.update({PLAIN + name: list(dict.fromkeys(first_hand[(first, last)][name])) for name in list(texts)})
            if texts:
                out.append((first, last, texts))
    return out


def is_format(name, nodes):
    return name == "string.format" and bool(nodes) and nodes[0][0] == "str"


def formatted(f):
    f = f.replace("%%", "\0")  # first: "%% in" holds no number
    f = re.sub(r"%[-+ #0-9.*]*(?:hh|h|ll|l|z|I64)?[diufeEgG]", "#", f)
    f = re.sub(r"%[-+ #0-9.*]*(?:hh|h|ll|l|z|I64)?[xX]", GAP, f)  # 1A2B: letters in between
    f = re.sub(r"%[-+ #0-9.*]*[sSc]", GAP, f)
    return f.replace("\0", "%")


# ------------------------------------------------------------------------------------------------ which of them a player sees
SKIP_FILES = {
    "layers.h",  # names of game layers
    # data: names of models, weapons, places, streets, natives
    "landmarks.h", "mission_starts.h", "travel_goals.h", "region_data.h", "clothes_words.h", "weaponlist.h", "MD.weapons.h", "street_names.h", "street_data.h",
    "interior_sets_data.h", "used_natives.inc", "luanatives.h", "speedo_atlas.h", "map_labels.h", "wallet_inventory.h", "key_names.h", "marker_colours.h", "compat.h",
    "screens_scene.h",  # the words a mod names its shapes with: box, ring, wheel
    "bag_signs.h",  # and its symbols: pistol, water, parcel
    "bag_food.h",  # the same for food and drinks
    # what only writes the log or a file
    "hud_scene.h", "hud_scene.inc", "signal_recorder.h", "catalog_logger.cpp", "catalog_logger.h", "candidate_store.h", "candidate_store.cpp",
    "release_test.h", "release_shot.h", "keep_round.h", "game_lists.h", "phone_check.h", "launch_files.h", "lang.h",
}
LOG_CALLS = re.compile(r"(?i)(^|::)(log\w*|\w*(?<!dia)log|logLine|say_?log|trace\w*|printf|fprintf|OutputDebugString\w*|GetProcAddress|GetModuleHandle\w*|LoadLibrary\w*|find|count|at|contains|"
                       r"starts?_?[wW]ith|ends?_?[wW]ith|compare|rfind|find_first_of|hash|joaat|atStringHash|key|menuFile|besideMenu|memcmp|strcmp|_stricmp|strstr|sigScan|pattern|mark|probe|"
                       r"record|measure|fopen|_wfopen|ofstream|ifstream|assert|static_assert|require|error|gsub|gmatch|match|load|loadfile|dofile|emit|vh.emit|vh.on|vh.has|vh.log|print|"
                       r"native|vh.native|vh.call_native|io.open|string.find|string.match|string.gsub|string.gmatch|runRow|rowNamed|findRow|clickRow|has|getenv|store.get|store.set|readIni|number|S\.leave|S\.deed)$")  # S.leave(who, why), S.deed(what, ...): stage.lua
LABELS = {"headline", "onOff", "buttonFor", "oneOf", "outOfReach", "opensPage", "captioned", "slider", "stepper", "header", "info", "keyRow", "tile", "tab", "danger", "confirmAction", "lab", "risky", "numberRow"}
WRAPPERS = {"fmt", "lab", "risky", "std::string", "std::move", "{", "", "(", "upper", "vhui::upper", "vhlang::tr", "tr"}
SHOWN = re.compile(r"(^|::)(kicker|kv|btn|head|slider|fineSlider|gunWord|piece|caption|startTextEdit|T|TC|text|wrapText|clip|button|chip|badge|hint|fit|title|say|caps|lines?|wide|width|put|pill|note|draw\w*|label\w*|card|row|stat\w*|heading|page\w*|field|setting|keycap\w*)$")
BUTTON = re.compile(r"^buttons\.push_back$|(?:^|::)CatalogButton$")  # the buttons of a library's inspector, all in capitals
NOTES = re.compile(r"(^|::|\.)(notify|toast|note|alarm|ask|decide|talk|call|prompt|flash|tell|message|receipt|warn|status|result|answer|reply|showHint|help|hint|say|state|reject)$")


def human(s, strict):
    if s.startswith(("# VIN", "; VIN", "VINCO:", "phone: ", "perf: ", "[places]", "Lua {}: ")) or re.search(r"RVA|\{\} = \{\}|[a-z]=[#{]", s) or s.endswith("=ON"):
        return False  # files and logs
    bare = s.replace(GAP, "").replace("#", "")
    if not re.search(r"[A-Za-z]{2}", bare) or len(s) > 1500 or "\0" in s:
        return False
    if re.search(r"\\\\|https?://|\.(?:tsv|ini|txt|json|lua|dll|asi|png|log|exe|h|inc|cpp)$|^[\w./]+/$|^[A-Z0-9_]{4,}_$|^0x|%[0-9.]*(?:zu|ll|s|d|u|f|X)\b", s):
        return False
    if re.search(r"\w\|\w", s) or re.fullmatch(r"[a-z0-9_]+(?: [a-z0-9_]+){4,}", s) and len(re.findall(r"\w_\w|[a-z][0-9]", s)) > 1:  # "sedan|coupe", "bus2 bus2_dmg coach ...": lists for the code
        return False
    if re.fullmatch(r"[a-z0-9_]+(?:[._:/][a-z0-9_#{}*]+)+[._:]?", s) or re.fullmatch(r"\s*[A-Z][A-Z0-9]*_[A-Z0-9_]*\s*", s):
        return False
    if strict:  # not where labels stand: only what reads like words
        return bool(re.search(r"[a-z]{2,} [\w(\"'{#]|[\w)\"'}#],? [a-z]{2,}", bare if " " in bare.strip() else s)) and not re.search(r"[=;|<>{}]{2}|\w=\w|^[a-z_]+ [a-z_]+=", bare)
    return True


def wants(s):
    """Whether a piece of a text needs a translation at all: not a name, not letters like VB or DBC."""
    if not human(s, False) or re.fullmatch(r"[A-Z]{2,3}", s) or s.strip(" .:!?()+-") in NAMES:
        return False
    return any(word not in NAMES for word in re.findall(r"[^\W\d_]+", s.replace(GAP, " ")))


NAMES = set("""VINC\u00d8 VICE Jason Lucia Leonida Hamlet Discord GitHub YouTube Reddit OK GTA NPC NPCs HUD FOV RPG SMG kph mph km mi ft yd min HP PS HK MODS WORLD VINCOHook VODKA NUM NUM. Enter Esc Shift Ctrl Space F4 F5 F6 F7 F8 F9 F10
    LMB RMB LS RS LB RB LT RT L1 R1 L2 R2 NW NE SW SE Lua VINCO Kerosene CNF Slate Neon Studio""".split())


# People, gangs and a district, as the game or the Backroom writes them.
PEOPLE = {"Mandy", "Brian Bradley", "Phil Cassidy", "Big Mike", "Debora", "Jess", "Bailey", "Polilla Negra", "Final Chapter", "Little Cuba",
          "Grey Heron", "Mother Tide", "Nine Lanterns", "Quiet Otto", "Paper Moth", "The Ferryman", "Blue Kettle"}
UNFIT = {"dead or gone", "under arrest", "no human", "not on foot", "belongs to the game's story", "fighting you"}  # why nobody can talk to somebody (talk.lua, for the log)
PATROL = {"waiting", "coming", "near", "here", "taken", "refused", "a mod", "the test"}  # the states of the event suspect_state, and who asked (log)
BAG = {"all", "in", "out", "add", "use", "drop", "pick", "take", "guns", "loot", "food", "tools", "clothes", "keys", "papers"}  # the inventory: how something came or went, and the ids of its sections
NAME_FILES = {"service_vehicles.inc", "uniforms.inc", "weapon_info.inc", "guard_combat.h", "weapon_studio.inc", "wardrobe_studio.inc"}
PLACES = re.compile(r"\b(?:Apts|Apartments|Motel|Hotel|Beach|Island|Bay|County|Vol(?:ume)?|Zone|Vicedale|Freeway|Gellhorn|Vice City|Airport|Casino|Park|Keys?|Mall|Marina)\b|^(?:City|Ninebanded|Research) |^City Supply$")
ID_FILES = {"launch_ui.h", "designs.h", "widget_looks.h", "place_icons.h", "phone_core.h", "speech.h", "game_state.inc", "mod_index.h", "update_check.h", "platform_pages.inc", "inspect_studio.inc", "catalogue_view.inc",
            "launch_screen.inc", "esc_logic.h", "widget_layout.h", "more_widgets.inc", "more_widgets_core.h", "game_bridge.inc", "menu.cpp"}
INTERNAL_FILES = {"files_check.h", "files_check_view.h", "mod_split.h", "scene.inc", "scene_core.h", "foreign_served.h", "foreign_book.h", "interface_now.h", "set_down.inc", "save_core.h", "test_reports.h", "test_reports_run.h", "fault_guard.h", "air_core.h", "fault_steps.h", "fault_notes.h", "fault_report.h", "faults.inc", "account_book.h", "game_parts.h", "bag_core.h", "screens_core.h", "screens_sample.h", "widget_file.h", "worn_place.h", "keys_core.h", "discovery_core.h", "nearby_entity_buffer.h", "thumb_atlas.h", "phone.inc", "phone_look.inc", "prison_probe.inc", "real_mirror.inc", "items_weather_map.inc", "game_state.inc",
                  "launch_screen.inc", "mod_library.inc", "dialogue.lua", "crew.lua", "uniforms.inc", "run.inc", "hud_widgets.inc", "redesign_view.inc", "other_people.inc", "inspect_studio.inc", "character_studio.inc"}
NATIVE = re.compile(r"^(?!VINCO_)(?:indicator[^:]*: )?_?[A-Z]+(?:::|_)[_A-Za-z0-9]{4,}|^[a-z ]+::")


def finer(kind, file, text):
    """What a player does not read, or reads as the game writes it, is counted apart: "name" (vehicles, weapons, clothing, places) and "internal" (ids, natives, errors of the
    Lua API, notes for the log). None: no text at all."""
    base = file.rsplit("/", 1)[-1]
    if base == "row_list.h":
        return None  # made by tools/make_row_list.py from the rows of the menu, which are counted where they stand
    if text.strip() in PEOPLE:
        return "name"
    if kind == "mod notification" and GAP in text and not re.search(r"[a-z]|[A-Z]{3}", text.replace(GAP, " ")):
        return None  # "{}   CP #/#": no word in it, and no line could be written for it
    if kind in ("drawn", "other", "mod text", "mod notification", "mod label") and NATIVE.search(text.strip()):
        return "internal"
    if kind in ("drawn", "other") and base in NAME_FILES and not sentence(text) and (kind == "drawn" or base == "wardrobe_studio.inc"):
        return "name"
    if kind == "drawn" and base in ID_FILES and re.fullmatch(r"[ a-z0-9_/-]+", text) and not re.search(r"[a-z] [a-z]+ [a-z]", re.sub("[-/]", "", text.strip())):
        return None
    if kind in ("drawn", "mod text") and PLACES.search(text) and not sentence(text) and len(text) < 48 and text.strip()[:1].isupper() and GAP not in text:
        return "name"
    if kind in ("other", "drawn", "notification", "mod text") and base in INTERNAL_FILES:
        return "internal?"
    if base == "launch_reports.h" and re.match(r"\s*[\"\[\]]|[\w.]+@", text):
        return "internal"  # the example of a report: the same codes in every language; and the mail address
    if base == "patrol.lua" and text.strip() in PATROL or base == "talk.lua" and text.strip() in UNFIT:
        return None
    if "/parts/inventory/" in file and text in BAG:
        return None
    if file.endswith(".lua") and re.fullmatch(r"# (?:km|mi|yd|ft|m|s|h|min)(?:, # (?:km|mi|yd|ft|m|s|h|min))*", text):
        return None  # "400 m, 12 s": the same in every language
    if file.endswith("mod_grants.h") and re.fullmatch(r"[a-z]+(?:-[a-z]+)*", text):
        return "internal?"  # the folders of our own mods
    if "scripts/probe/" in file and kind == "mod text":
        return "internal?"
    return kind


TEST_FILES = re.compile(r"^(?:release_\w+|\w+_probe|prison_tour|ride_watch)\.(?:inc|h)$")
ROWS = {"explain", "confirmed", "lab", "risky"}
# Tables no player reads, and the column of each that one does: old and new labels of rows (the new ones are counted where the row
# is made), the names of keys in files with their short names for the screen, the digits of a hex number, pieces of the game's names for weather,
# the names of code stretches for their test.
TABLES = {"kRenamed": None, "kNamedKeys": 2, "kHex": None, "kSkyWords": None, "kWalletCode": None}


# Records with keys beside their texts: file and table, and which of their fields somebody reads.
RECORDS = {("widget_layout.h", "kSets"): {1, 2}, ("widget_layout.h", "kParts"): {1, 2}, ("interface.inc", "kModParts"): {1}, ("launch_ui.h", "kProfiles"): {0, 1},
           ("keyboard_shape.h", "boardNames"): set()}  # keyboards by the name each country gives its own


def kind_cpp(path, arg, key, op, name):
    calls = [c for c, _ in path]
    names = [c.split("::")[-1] for c in calls]
    if arg not in RECORDS.get((name, key), {arg}) or arg == 0 and re.match(r"kScene[A-Z]", key or "") and "add" in names:
        return None
    if key in TABLES and arg != TABLES[key]:
        return None
    if op or any(LOG_CALLS.search(c) for c in calls[-3:] if c not in ("{", "")):
        return None
    near = next((i for i in range(len(calls) - 1, -1, -1) if calls[i] not in WRAPPERS and calls[i] != "["), -1)
    call = names[near] if near >= 0 else ""
    first = path[near + 1][1] if near + 1 < len(path) else arg
    base = "test" if TEST_FILES.match(name) or key == "kRules" and name == "tester_tools.inc" else None
    if base and key == "kRows":  # {label, description} of the rows that are made in a loop
        return "description" if arg else "label"
    if key == "kDayTimes":  # {caption, hour, help}, a row each
        return "description" if arg else "label"
    kind = None
    if call == "explain":  # onOff("Fast run", ...).explain("What it does.")
        kind = "description"
    elif call == "switchAbout":  # the record of kept switches: what it is about, caption, bool, help
        kind = "label" if first == 1 else "description"
    elif call in LABELS or call == "MenuRow":
        if first == 0:
            kind = "label"
        elif "{" in calls[near + 1:]:
            kind = "value"
        else:
            kind = "description"
    if base and kind and (call in LABELS or call in ROWS):
        base = None  # a row of a page, not a report
    if not kind and NOTES.search(call):
        kind = "notification"
    if not kind and any(BUTTON.search(c) for c in calls[-2:]):
        kind = "drawn"
    if not kind and SHOWN.search(call):
        kind = "drawn"
    if not kind and re.search(r"(?i)(desc|hint|help|about|note|status|why|how|text|label|title|name|line|caption|tip|risk|detail|question|msg|sub|reason|message|l1|l2|verb|kind|show|view|who|big|said|todo)s?$", key or ""):
        kind = "drawn"
    if not kind and re.match(r"k[A-Z]", key or ""):
        kind = "value" if re.search(r"Names$", key) else "drawn"
    if not kind:
        kind = "other"
    return base or kind


# The Lua host: the functions whose texts reach the player as the reason why a mod is off, why a key was refused, or what a permission allows,
# and the calls that only write the log or tell the author of a mod what is wrong in it.
HOST_REASONS = {"permissions", "tooOld", "look", "start", "bindKey", "protect", "textOnTop", "off", "turnOff",
                "refused", "lua_pushliteral"}  # these two: false or nil and why, which a mod puts into its own message
HOST_QUIET = {"say", "remember", "log", "push_back", "refuse", "assert", "static_assert"}


def kind_host(path, key, op, name):
    names = {c.split("::")[-1] for c, _ in path}
    if op:
        return None
    if name == LUA_TEST:  # the tools of the mods' tests
        return "internal"
    if "notify" in names:
        return "host"
    return "host" if (names & HOST_REASONS or key == "error" or key == "why" and name == "menu_rows.inc") and not names & HOST_QUIET and not any(n.endswith("Arg") for n in names) and key not in ("minVersion", "text") else "internal"


LUA_TEST = "testing.cpp"


def lua_in_host(src):
    """[(line, path, argument, key, op, texts)] of the Lua code that stands in raw strings of a C++ file."""
    out = []
    for m in CPP.finditer(src):
        if m["raw"] is None or not re.search(r"(?m)^\s*local .*\n", m["rs"]):
            continue
        r = Reader(True)
        r.walk(tree(tokens(m["rs"], True)), [])
        first = src.count("\n", 0, m.start("rs"))
        out += [(line + first, *rest) for line, *rest in r.found]
    return out


def kind_host_lua(path, arg, key, op, name):
    kind = kind_lua(path, arg, key, op, name)
    beside = path and re.search(r":(help|title)$", path[-1][0])  # self:help(...): a sentence of a page, where the mods' own count as "mod text"
    return "host" if name != LUA_TEST and (kind in ("mod label", "mod notification") or kind and beside) else "internal"


LUA_SHORT = {"text", "sub", "right", "left", "mid", "why", "confirm", "yes", "no"}
PERSONS = {"NAMES", "MEN", "WOMEN"}
CONSTANT, OPTION = re.compile(r"[A-Z][A-Z_0-9]+$"), re.compile(r"[A-Z][a-z]+(?:[ '-][\w'%.-]+)*")
SAID = re.compile(r"(?:^|[.:])(?:notify|note|notice|say|tell|dim|task_line)$")
LUA_LABELS = {"label", "name", "title", "section", "tab", "group", "category"}
LUA_TEXTS = {"help", "about", "desc", "description", "summary", "hint", "text", "sub", "why", "confirm", "right", "left", "mid", "how", "guide", "note", "yes", "no", "cancel", "subject", "sender", "say", "answer",
             "value", "values", "options", "status", "tip", "steps", "line", "lines", "what", "reason", "message", "words"}


LOG_REASONS = {("bleeding-out", "finish"), ("bleeding-out", "die"), ("bleeding-out", "refused"), ("body-feel", "applyBlood"), ("body-feel", "clearBlood"), ("body-feel", "reset"), ("needs", "catchCold"), ("police-supremacy", "endCase"),
               ("prison", "close"), ("prison", "answer"), ("injuries", "healAll"),  # functions of these mods whose text is only the reason in the log
               ("bounty", "P.stop"), ("bounty", "standing.lose"), ("bounty", "collect"), ("cases", "P.stop"), ("cases", "E.stop"), ("cases", "engine.stop"),
               ("cases", "putAside"), ("collector", "person.close"),
               ("conversations", "over"), ("conversations", "quit"), ("hospital", "crews.over"), ("hospital", "arrive"), ("licence", "H.loseCard"), ("needs", "X.bad"),
               ("police-duty", "U.over"), ("police-duty", "U.stopOver"), ("police-duty", "U.pointOver"), ("police-duty", "M.over"), ("police-duty", "M.away"), ("police-duty", "M.clear"), ("police-duty", "H.order.over"), ("police-duty", "let"), ("traffic-stop", "over"), ("police-supremacy", "C.over"), ("police-supremacy", "E.over"), ("police-supremacy", "G.over"), ("traffic-stop", "wrong"),
               ("police-supremacy", "B.strike"), ("police-supremacy", "B.giveUp"),
               ("prison", "D.raise"), ("prison", "bullyOver"), ("storm", "endJob"), ("storm", "repaired"), ("traffic-stop", "aside"),
               ("court", "o.tell"), ("police-supremacy", "o.tell"), ("hospital", "tell"), ("traffic-stop", "tell"), ("traffic-stop", "go"),  # or the name of a state or an event
               ("licence", "set"),  # or a list of the game's names for vehicles
               ("body-feel", "once"), ("car-care", "once"), ("needs", "gameSaid"), ("police-supremacy", "note"), ("police-supremacy", "line")}  # or a line of the log
# The same for one argument (counted from 0) of a function that also gets a text the player reads: what a hint is about, the page a row opens and its
# colour, the kind of a note, the reason in the log.
ID_ARGS = {("backroom", "hint", 1), ("bounty", "H.book", 2), ("home", "ask", 0), ("home", "row", 2), ("home", "row", 3), ("licence", "say", 1), ("licence", "say", 2),
           ("market", "note", 1), ("market", "H.note", 2), ("needs", "say", 0), ("police-supremacy", "E.free", 0), ("prison", "leave", 0), ("traffic-stop", "answered", 2)}
# And for what a name in a mod holds: a state, or a line for the log. A word with a number is a column: {"wanted night", "At least they ..."} in partner.
ID_KEYS = {("city-rhythm", "line"), ("court/main.lua", "witness"), ("firefights", "line"), ("hospital", "stuck"), ("hospital", "way"), ("hospital", "who"), ("needs", "word"), ("police-duty/duty.lua", "right"), ("police-duty/steps.lua", "r"), ("prison", "favour"),
           ("threat-arrows", "why"), ("partner", "LINES", 0)}
# Single texts of a file that no player reads, by how they begin.
LOG_TEXTS = {"recorder/main.lua": ("VINCO take 1", "steady ", "title 3 | ", "clip ", "join"), "recorder/follow.lua": ("VINCO aim 1",),  # lines of the files its program reads
             "recorder/deck.lua": ("shape", "height", "folder", "centre"),  # names of settings, and where a word stands
             "better-life/main.lua": ("fill service left right hazard", "talk window", "on faster slower resume", "answer know", "home sleep", "press bandage", "meal drink", "horn words kindly cheeky", "probe_yes probe_no", "yes now", "new race rec"),  # the ids of old keys
             "partner/main.lua": ("at the wheel", "nobody with you", "a mission", "busy"), "taxi/lost.lua": ("bring",), "friends/sofa.lua": ("a home of your own", "no host, or an older save", "a week", "nobody slept there", "you moved out"), "night-out/main.lua": ("an older save", "you drive it again", "somebody moved it"),
             "bounty/pursuit.lua": ("no road", "in view"), "bounty/standing.lua": ("driving",), "cases/pursuit.lua": ("no road", "in view"), "storm/main.lua": ("you are busy", "too many people around", "nobody is near", "warning"),  # why nobody came
             "cases/main.lua": ("the wallet is empty",), "rides/main.lua": ("{} on the roof", "{} not on"), "traffic-stop/unit.lua": ("on your half", "one direction for both"), # reasons in the log
             "police-supremacy/gunpoint.lua": ("it is over", "something else goes first", "no scene", "you move", "you do something else", "no officer near any more", "no stars any more"), "police-duty/sober.lua": ("it does not play", "they are gone", "not loaded", "cut off"), "traffic-stop/sober.lua": ("it does not play", "they are gone", "not loaded", "cut off"),
             "firefights/nerves.lua": ("guard", "passer-by", "gave up"), "police-duty/main.lua": ("hands up",), "news/main.lua": ("left wounded", "car theft"),  # kinds, states and deeds
             "hospital/hall.lua": ("no room is known", "it did not work a moment ago", "trouble a moment ago", "nobody holds", "somebody is on the way", "the room was not loaded"),  # why it went on outside
             "hospital/inside.lua": ("no floor", "too slow"), "planner/way.lua": ("consuelo", "vane"),  # and who is meant
             "police-supremacy/measure.lua": ("score #, incident #",),  # places tried, and what the game keeps
             "cases/story.lua": ("go bar", "talk rosa", "follow nico", "search bar", "photo nico", "wait home", "fight 2 nico"),  # the language stories are written in: said as "this step is written: go bar"
             "cases/inquiry.lua": ("examine bar", "read 2 lines", "watch bar for", "knock home", "question nico", "look floor", "line 02:05", "door old_woman", "on receipt", ", \"if not photo\"", " and \"if not photo\"", "photo + receipt", "says + receipt", "place {}: at 0 0 0"),  # the same
             "city-traffic/after.lua": ("closed after four days", "paid without being asked"), "street-life/back.lua": ("another one is played",),  # why a matter ends, for the log
             "friends/talks.lua": ("quiet reliable", "proud wild", "cheerful quiet", "reliable proud", "wild cheerful", "quiet proud", "cheerful wild", "the register"),  # the natures an answer suits, and a reason in the log
             "outdoors/fireside.lua": ("drink", "stretch"), "two-lives/main.lua": ("an older menu",),  # postures; a reason in the log
             "city-services/wheels.lua": ("frozen ", "driveable ", "it rolls, ", "still stands, "), "hospital/wheels.lua": ("frozen ", "driveable ", "it rolls, ", "still stands, "), "traffic-stop/wheels.lua": ("frozen ", "driveable ", "it rolls, ", "still stands, "),  # how a car stands, for the log
             "weather/main.lua": ("tropical storm",),  # looked for in the name of the weather
             "street-race/modes.lua": ("# Tracks of the mod ",)}  # the head of the file with the tracks
MEASURED = ("probe/measure.lua", "probe/run.lua")  # what the measurements write into the log; only their rows and messages are read
# What a function puts before every text it is given, where the file does not say it in one line (see behind()).
HEADS = {("photo-mode", "say", 0): "Photo: ", ("cases", "H.tell", 0): "Cases: ", ("bounty", "M.drop", 0): "Bounty: ", ("bounty", "hunt.drop", 0): "Bounty: ", ("traffic-stop", "drop", 2): "Police: ", ("traffic-stop", "flee", 1): "Police: ",
         ("police-duty", "runs", 3): "Police duty: ", ("police-duty", "H.up", 3): "Police duty: ", ("police-supremacy", "change", 2): "Police: "}
# Tables with names of people, firms and cars, which stay: the file and the names of the tables or fields.
NAME_TABLES = {"bounty/hunt.lua": {"PEOPLE"}, "city-traffic/after.lua": {"HER", "HIS"}, "home/hammer.lua": {"NAMES"}, "home/keep.lua": {"K.FIRMS", "POST"}, "home/looks.lua": {"AGENTS"}, "home/people.lua": {"FIRST", "LAST"}, "home/sales.lua": {"NAMES"},
               "home/talks.lua": {"NAMES"}, "hospital/main.lua": {"NAMES", "SURNAMES"}, "licence/wallet.lua": {"NAMES"}, "pet/life.lua": {"name"}, "photo-mode/studio.lua": {"FACES", "client"},
               "police-duty/asks.lua": {"FRIENDS"}, "police-duty/duty.lua": {"OTHERS"}, "prison/day.lua": {"names"}, "street-life/back.lua": {"HER", "HIS"}}
NAME_FORM = re.compile(r"[A-Z][\w'.]+(?: [A-Z][\w'.]+){0,2}")


def behind(src):
    """The functions of a Lua file that say a text with a head before it, as {name: head}: local function say(text) vh.notify("Work: " .. text) end."""
    return {m[1]: m[3] for m in re.finditer(r'(?m)^[ \t]*local function (\w+)\((\w+)\) (?:if [\w.]+ then )?vh\.notify\("([^"]+)" \.\. \2\)', src)}


def kind_lua(path, arg, key, op, name):
    calls = [c for c, _ in path]
    mod = name.split("/")[0]
    near = next((c for c in reversed(calls) if c not in ("", "(", "tostring")), "")  # healAll("treated at " .. tostring(v.place or "a hospital"))
    own = key.rsplit(".", 1)[-1]  # d.favour = "carry"
    if (mod, near) in LOG_REASONS or {(mod, own), (name, own), (mod, own, arg)} & ID_KEYS or calls and ((mod, calls[-1], arg) in ID_ARGS or calls[-1] == "vh.store.set" and not arg):
        return None
    if name in MEASURED and not (near == "row" and arg in (0, 1, 2) or near == "vh.notify"):
        return None
    if calls and (calls[-1].endswith("task_line") and not arg):  # task_line("fire", ...): the line's id
        return None
    if calls and calls[-1].endswith(":key") and arg == 1 and not op:  # page:key("use", "Use the gun", "F6", fn): a row of the page
        return "mod label"
    around = [c for c in calls if c not in ("{", "", "(", "[", "and", "or")][-2:]
    if len(around) == 2 and (around[0] in ("vh.on", "on") or SAID.search(around[1])):  # vh.on("wanted", function() vh.notify("...") end), page:key(..., the same): what
        around = around[1:]  # the function says is no name of an event and no key
    if op or any(LOG_CALLS.search(c) or LOG_CALLS.search(c.split(".")[-1].split(":")[-1]) and c.split(".")[-1].split(":")[-1] not in ("call", "note", "say") for c in around):
        return None
    if calls and calls[-1] == "[":
        return None
    call = next((c for c in reversed(calls) if c not in ("{", "", "(", "[")), "")
    last = re.split(r"[.:]", call)[-1]
    if (key if calls else own) in ("id", "kind", "icon", "tone", "open", "type", "key", "event", "style", "anim", "model", "sound", "dict", "clip", "scenario", "colour", "sprite", "mode", "path", "act", "state"):  # not in near.id = vh.prompt{text = ...}
        return None
    if last in ("menu_toggle", "menu_action", "menu_choice", "menu_number", "menu_section", "toggle", "action", "choice", "number", "row", "section", "button", "tab", "page", "menu_row", "menu_link", "menu_info", "info", "slider"):
        at = max(i for i, c in enumerate(calls) if c == call)
        first = (path[at + 1][1] if at + 1 < len(path) else arg) == 0  # page:toggle(({food = "Hunger", rest = "Tiredness"})[k], ...)
        return "mod label" if first or not key or key in LUA_LABELS or key in ("label", "text") else "mod text"
    if last == "status" and call:  # page:status("Goal", function() return "none" end)
        at = max(i for i, c in enumerate(calls) if c == call)
        return "mod value" if (path[at + 1][1] if at + 1 < len(path) else arg) else "mod label"
    if key in LUA_LABELS:
        return "mod label"
    if NOTES.search(call) or last in ("notify", "note", "talk", "call", "decide", "prompt", "task_line", "hud_text", "draw_text", "notice", "subtitle", "dim", "hud", "book"):
        return "mod notification"
    return "mod text"


# The mods that come with the menu, and the one that comes with the recorder: until 2026-12-31 nobody counted that, and half of it was English.
MODS = ("mods-builtin/scripts", "tools/recorder/mod")


def mod_files(name):
    return [f for folder in MODS for f in sorted((ROOT / folder).rglob(name))]


def sources():
    menu = ROOT / "menu"
    for f in sorted([*menu.glob("*.inc"), *menu.glob("*.h"), *menu.glob("*.cpp")]):
        if f.name not in SKIP_FILES:
            yield f, False
    for f in sorted([*menu.glob("lua/*.cpp"), *menu.glob("lua/*.inc"), *menu.glob("lua/*.h")]):
        yield f, False
    for f in mod_files("*.lua"):
        if not f.name.endswith("test.lua") and f.name != "keep.lua" and ".before" not in str(f):
            yield f, True


def manifest_texts():
    """name, description and guide of each mod's manifest (they are shown in the mod library)."""
    for f in mod_files("guide.txt"):
        for n, line in enumerate(f.read_text(encoding="utf-8-sig", errors="replace").splitlines(), 1):
            m = re.fullmatch(r"\s*(title|side|auto|do [\w ]+)\s*:\s*(.+?)\s*|\s*([^#\s].*?)\s*", line)  # as guide_card.inc reads it
            if m and (m[3] or m[1] not in ("side", "auto")):
                yield f, n, "mod label" if m[1] == "title" else "mod guide", m[3] or m[2]
    for f in mod_files("manifest*"):
        for n, line in enumerate(f.read_text(encoding="utf-8-sig", errors="replace").splitlines(), 1):
            m = re.match(r"\s*(name|description|summary|about|guide|help|how)\w*\s*[=:]\s*(.+)", line)
            if m:
                yield f, n, "mod label" if m[1] == "name" else "mod text", m[2].strip().strip('"')


def ranges(f):
    """The lines of menu.cpp with the credits and the legal page ("credits") and with the change log ("history")."""
    out, start = [], None
    for n, line in enumerate(f.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        if start is None and (m := re.match(r"(?:void|std::\S+) \w*(Credits|Legal|Thanks|Changelog)\w*\([^;]*$", line)):
            start, kind = n, "history" if m[1] == "Changelog" else "credits"
        elif start is not None and line.startswith("}"):
            out.append((start, n, kind))
            start = None
    return out


def credited(path, arg, text):
    """A text of the credits pages: "history" when it only names who made what ("MinHook - Tsuda Kageyu; Lua - ..."), else "credits"."""
    heading = path and path[-1][0].split("::")[-1] == "note" and arg == 0
    return "history" if heading and (re.search(r" - (?!mod |no )|; ", text) or text.count(", ") > 2) else "credits"


NAMED = re.compile(r'(?:const char\* const|const std::string|const char\*) (\w+) = ((?:"(?:[^"\\]|\\.)*"\s*)+);')


def named(src):
    """The long texts that have a name of their own in a C++ file, used only once under that name."""
    out = collections.defaultdict(set)
    for m in NAMED.finditer(src):
        out[m[1]].add("".join(unescape(p) for p in re.findall(r'"((?:[^"\\]|\\.)*)"', m[2])))
    return {k: v.pop() for k, v in out.items() if len(v) == 1 and sentence(next(iter(v)))}


def told(src):
    """The lines of the snprintf calls whose buffer the lines after them give to notify() or return."""
    out = set()
    for m in re.finditer(r"\bsnprintf\((\w+), sizeof\(\1\),", src):
        rest = re.split(r"\n}|\+= " + m[1] + r";|logLine\(" + m[1] + r"\)", src[m.end():m.end() + 1500])[0]
        if re.search(r"\bnotify\((?:std::string\()?" + m[1] + r"\b|\breturn " + m[1] + ";", rest):
            first = src.count("\n", 0, m.start()) + 1
            out |= set(range(first, first + 3))
    return out


Text = collections.namedtuple("Text", "kind file line text")


def collect():
    out, seen = [], set()
    order = {"label": 0, "value": 1, "description": 2, "host": 2.5, "notification": 3, "drawn": 4, "mod label": 5, "mod value": 5.5, "mod notification": 6, "mod guide": 6.5, "mod text": 7, "test": 8, "other": 9, "credits": 10, "history": 10.5, "name": 11, "internal": 12}
    for f, lua in sources():
        src = f.read_text(encoding="utf-8-sig", errors="replace")
        r = Reader(lua, None if lua else named(src), pieces_of(src) if lua else None, f"{f.parent.name}/{f.name}")
        r.walk(tree(tokens(src, lua)), [])
        notified = set() if lua else told(src)
        name = f.relative_to(ROOT).as_posix()
        if f.name == "redesign_layout.inc":  # the tabs: RD_TAB(page, group, tab, about), RD_ROW(page, row, shown, button) ...
            for line, path, arg, key, op, texts in r.found:
                call = path[-1][0] if path else ""
                if call.startswith("RD_") and call != "RD_DROP" and not (arg == 1 and call in ("RD_ROW", "RD_LIVE")) and not (arg == 2 and call == "RD_PART"):
                    out += [Text("description" if (call, arg) == ("RD_TAB", 3) else "label", name, line, t) for t in texts if human(t, False)]
            continue
        whole = {t for *_, texts in r.found for t in texts} if lua else set()
        pages = ranges(f) if f.name == "menu.cpp" else []
        host = f.parent == ROOT / "menu/lua"
        inside = lua_in_host(src) if host else []
        folder = f"{f.parent.name}/{f.name}"
        before = behind(src) if lua else {}
        before = {**{(call, 0): head for call, head in before.items()}, **{(call, n): head for (mod, call, n), head in HEADS.items() if lua and mod == f.parent.name}}
        for n, (line, path, arg, key, op, texts) in enumerate(r.found + inside):
            in_lua = n >= len(r.found)
            kind = kind_host_lua(path, arg, key, op, f.name) if in_lua else kind_host(path, key, op, f.name) if host else (kind_lua if lua else kind_cpp)(path, arg, key, op, folder if lua else f.name)
            if path and path[-1][0].split("::")[-1] in ("snprintf", "fmt"):
                texts = [formatted(t) for t in texts]
                if kind == "other" and arg == 2 and line in notified:
                    kind = "notification"
            if not kind:
                continue
            page = next((what for a, b, what in pages if a <= line < b), "")
            kind = page or kind
            strict = not (in_lua and kind == "host" or path and path[-1][0].endswith("notify")) if host else kind in ("other", "mod text", "test") or lua and kind == "drawn"
            # One word is a text, too, where a player reads it: sub = "late", local LEVELS = {"Easy", "Hard"}. Not what a function is asked with: text = pct("food").
            words = lua and kind == "mod text" and (not path or path[-1][0] in WRAPPERS or path[-1][0].startswith("vh."))
            option = words and (CONSTANT.match(key or "") and key not in PERSONS or key == "options")
            head = before.get((path[-1][0], arg), "") if lua and path else ""  # say("not now") is looked up as "Work: not now"
            for t in (one.replace("{kph}", "kph") for one in texts):  # the mod itself puts the unit there
                if lua and t.startswith(LOG_TEXTS.get(folder, ())) and folder in LOG_TEXTS:
                    continue
                if lua and NAME_FORM.fullmatch(t) and (key in NAME_TABLES.get(folder, ()) or path and path[-1][0] in NAME_TABLES.get(folder, ())) and not known(t):
                    out.append(Text("name", name, line, t))
                    continue
                if lua and any((t != t.strip() or t[:2] == ", ") and t in other and t != other or other == f"{GAP} {t}" or t.startswith(GAP) and other.endswith(f": {t}") for other in whole):
                    continue  # a piece of a sentence that is looked up whole
                read = any(c.split("::")[-1] in ("lab", "explain", "switchAbout", "confirmed", "risky", "RD_TAB") for c, _ in path) and sentence(t)  # a description may name natives and files
                if option and OPTION.fullmatch(t) and human(t, False) and not human(t, strict):
                    out.append(Text("mod value", name, line, t))
                elif read or human(t, strict) or words and key in LUA_SHORT and human(t, False):
                    out.append(Text(credited(path, arg, t) if page == "credits" else kind, name, line, head + t))
    for f, n, kind, t in manifest_texts():
        out.append(Text(kind, f.relative_to(ROOT).as_posix(), n, t))
    out.sort(key=lambda t: order[t.kind])
    res = []
    for t in out:
        k = t.text.strip()
        if k in seen or k.strip(" .:!?()+-") in NAMES or not any(word not in NAMES for word in re.findall(r"[^\W\d_]+", k.replace(GAP, " "))):  # "{}, # km"
            continue
        seen.add(k)
        kind = finer(t.kind, t.file, t.text)
        if kind == "internal?":  # such files hold both: what a table has is meant for the player
            kind = t.kind if known(k) else "internal"
        if kind:
            res.append(t._replace(kind=kind))
    res.sort(key=lambda t: order[t.kind])
    return res


def known(text, _table=[]):
    if not _table:
        _table.append(Table("de"))
    return state(_table[0], text) != "no"


def state(table, text):
    """"yes", "part" (a piece of it stays English) or "no". A gap may be a number, which the source does not always tell. A version is one number for the lookup:
    2.0.0 becomes a single #, so a line with #.#.# is never found."""
    best = "no"
    holes = min(text.count(GAP), 3)
    for t in dict.fromkeys((text, text.strip("\n"))):  # not the blanks: the lookup does not take them away either
        for pick in itertools.product((GAP, "#"), repeat=holes):
            form, at = "", 0
            for i, piece in enumerate(t.split(GAP)):
                form += ((pick[i - 1] if i <= holes else GAP) if i else "") + piece
            got, part = table.find(form)
            if got is not None and not part:
                return "yes"
            best = "part" if got is not None else best
    return best


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--missing", metavar="LANG")
    p.add_argument("--kind", default="")
    p.add_argument("--files", default="")
    p.add_argument("--json")
    a = p.parse_args()
    languages = ("de", "es")
    if a.missing and a.missing not in languages:
        p.error(f"--missing {a.missing}: there is no table of that language, only {', '.join(languages)}")
    sys.stdout.reconfigure(encoding="utf-8")
    texts = [t for t in collect() if (not a.kind or t.kind in a.kind.split(",")) and a.files in t.file]
    tables = {c: Table(c) for c in languages}
    if a.json:
        rows = [dict(t._asdict(), **{c: state(tables[c], t.text) for c in tables}) for t in texts]
        pathlib.Path(a.json).write_text(json.dumps(rows, ensure_ascii=False, indent=0), encoding="utf-8")
        return
    if a.missing:
        for t in texts:
            s = state(tables[a.missing], t.text)
            if s != "yes":
                print(f"{t.kind}\t{s}\t{t.file}:{t.line}\t" + t.text.replace("\n", "\\n"))
        return
    print(f"{'kind':<18}{'texts':>7}{'gaps':>7}" + "".join(f"{c + ' yes':>9}{'part':>6}{'no':>6}" for c in tables) + "   (gaps: texts with a value that is not a number inside)")
    total = collections.Counter()
    kinds = list(dict.fromkeys(t.kind for t in texts))  # in the order of collect()
    for k in kinds + ["all"]:
        of = [t for t in texts if k in (t.kind, "all")]
        line = f"{k:<18}{len(of):>7}{sum(GAP in t.text for t in of):>7}"
        for c in tables:
            n = collections.Counter(state(tables[c], t.text) for t in of)
            line += f"{n['yes']:>9}{n['part']:>6}{n['no']:>6}"
        print(line)


if __name__ == "__main__":
    main()
