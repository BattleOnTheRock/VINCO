#!/usr/bin/env python3
"""What every built-in mod does and how it is used, in German and Spanish: writes docs/MOD-GUIDE.de.md and docs/MOD-GUIDE.es.md.

    python -I tools/build_mod_guide.py            writes the two pages
    python -I tools/build_mod_guide.py --check    writes nothing, says what is out of date or not translated (exit 1);
                                                  tests/mod_guide_test.py and tools/check_all.py run it

Nothing on these pages is written by hand. The sentences are those of the menu: guide.txt of each mod, the names of the manifests and of PARTS in
better-life/main.lua, the names of the key rows, all through lang/de.txt and lang/es.txt with the lookup of tools/lang_coverage.py. So a page says what the
menu says in the same language. A sentence without a translation is a fault: translate it, then run this again.
There is no English one: docs/MODS.md has the same mods with more about each, written by hand.
"""
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "mods-builtin" / "scripts"
LANGUAGES = {"de": "Deutsch", "es": "Español"}

# The keys as they stand on a keyboard of the language; a letter is itself
KEYS = {
    "de": {"ADD": "Num +", "SUBTRACT": "Num -", "MULTIPLY": "Num *", "DIVIDE": "Num /", "DECIMAL": "Num ,", "DELETE": "Entf", "INSERT": "Einfg", "HOME": "Pos1", "END": "Ende",
           "PAGEUP": "Bild auf", "PAGEDOWN": "Bild ab", "SPACE": "Leertaste", "RETURN": "Enter", "TAB": "Tab"},
    "es": {"ADD": "Num +", "SUBTRACT": "Num -", "MULTIPLY": "Num *", "DIVIDE": "Num /", "DECIMAL": "Num .", "DELETE": "Supr", "INSERT": "Insert", "HOME": "Inicio", "END": "Fin",
           "PAGEUP": "Re Pág", "PAGEDOWN": "Av Pág", "SPACE": "Espacio", "RETURN": "Intro", "TAB": "Tab"},
}
WORDS = {
    "de": {
        "title": "Die Mods und wie man sie benutzt",
        "way": "[← VINCØ](README.de.md) · [English](MODS.md) · **Deutsch** · [Español](MOD-GUIDE.es.md)",
        "intro": "Was jede eingebaute Mod tut und wie du sie benutzt, mit denselben Sätzen wie im Menü: **{singles} einzelne Lua-Mods** und das Paket **Better Life mit {parts} Teilen**.",
        "state": "> [!IMPORTANT]\n> **Alle sind im Test.** Vieles ist eine erste Ausbaustufe, und manche Funktion ist noch nicht angebunden. Wie weit jede Mod ist, was noch fehlt und woher Ideen und Daten "
                 "kommen, steht auf der englischen Seite [MODS.md](MODS.md); unter jeder Mod führt ein Link dorthin. Sichere deine Spielstände.",
        "on_head": "Eine Mod einschalten",
        "on": ["Öffne das Menü mit **F4** oder **B** und geh zu *MODS › Bibliothek*.",
               "Klick eine Mod an und schalte sie ein. *Better Life* öffnet sich als Bereiche mit seinen Teilen; jedes Teil hat einen eigenen Schalter.",
               "*Einstellungen öffnen* zeigt ihre Seite: die Zeilen, die Tasten und die Anleitung. Im Spiel führt dich dieselbe Anleitung Schritt für Schritt auf einer Karte.",
               "Jede Taste unten ist nur die Vorgabe; ändere sie auf der Seite der Mod. *Frei* heißt: Such dir dort eine aus."],
        "after": "Jede Mod ist aus, bis du sie einschaltest. Mods, die Leute oder Fahrzeuge in die Welt setzen, brauchen das experimentelle Spawnen in *OPTIONEN › Labs*. Für Fragen auf dem Bildschirm "
                 "gibt es drei gemeinsame Tasten: <kbd>J</kbd> ja, <kbd>N</kbd> nein, <kbd>E</kbd> benutzen.",
        "overview": "Übersicht", "singles": "Einzelne Mods", "bundle": "Better Life", "keys": "Tasten", "free": "(frei)",
        "spawn": "**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen", "default": "**Von Anfang an an**, sobald *Better Life* läuft", "more": "Stand und Einzelheiten (auf Englisch)", "yourkey": "die Taste *{}*",
    },
    "es": {
        "title": "Los mods y cómo se usan",
        "way": "[← VINCØ](README.es.md) · [English](MODS.md) · [Deutsch](MOD-GUIDE.de.md) · **Español**",
        "intro": "Qué hace cada mod incluido y cómo se usa, con las mismas frases que el menú: **{singles} mods de Lua sueltos** y el paquete **Better Life con {parts} partes**.",
        "state": "> [!IMPORTANT]\n> **Todos están en pruebas.** Mucho es una primera fase, y alguna función aún no está conectada. Cómo va cada mod, qué falta y de dónde vienen las ideas y los datos está en la "
                 "página en inglés [MODS.md](MODS.md); debajo de cada mod hay un enlace. Haz una copia de tus partidas.",
        "on_head": "Encender un mod",
        "on": ["Abre el menú con **F4** o **B** y ve a *MODS › Biblioteca*.",
               "Haz clic en un mod y enciéndelo. *Better Life* se abre por zonas con sus partes; cada parte tiene su propio interruptor.",
               "*Abrir ajustes* muestra su página: las filas, las teclas y la guía. En el juego, la misma guía te lleva paso a paso en una tarjeta.",
               "Cada tecla de abajo es solo la de fábrica; cámbiala en la página del mod. *Libre* significa: elige una allí."],
        "after": "Cada mod está apagado hasta que lo enciendas. Los mods que ponen personas o vehículos en el mundo necesitan la generación experimental de *AJUSTES › Labs*. Para las preguntas en pantalla "
                 "hay tres teclas comunes: <kbd>J</kbd> sí, <kbd>N</kbd> no, <kbd>E</kbd> usar.",
        "overview": "Resumen", "singles": "Mods sueltos", "bundle": "Better Life", "keys": "Teclas", "free": "(libre)",
        "spawn": "**Necesita:** *AJUSTES › Labs*, generación experimental", "default": "**Encendida desde el principio** en cuanto *Better Life* funciona", "more": "Estado y detalles (en inglés)", "yourkey": "la tecla *{}*",
    },
}


def load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


sys.dont_write_bytecode = True
cover, mod_map, pages = load("lang_coverage", ROOT / "tools/lang_coverage.py"), load("mod_map", ROOT / "tools/mod_map.py"), load("page_links_test", ROOT / "tests/page_links_test.py")


class Speaker(cover.Table):
    """The lookup of the menu, with the numbers put back in their places."""

    def __init__(self, code):
        super().__init__(code, ROOT)
        self.missing = []

    def direct(self, s):
        if s in self.of: return self.of[s]
        value, numbers = super().direct(s), iter(cover.NUMBER.findall(s))
        return None if value is None else re.sub("#", lambda _: next(numbers, "#"), value)

    def say(self, text: str, where: str) -> str:
        value, partly = self.find(text)
        if value is None or partly:
            self.missing.append(f"{where}: not in lang/{self.code}.txt: {text[:120]!r}")
        return value or text


def keys_of(folder: Path) -> dict[str, tuple[str, str | None]]:
    """{id: (name of the row, the key it has at first or None)}, out of page:key("id", "Name", "KEY" ...)."""
    out = {}
    for f in sorted(folder.glob("*.lua")):
        if f.name == "test.lua": continue
        text = f.read_text(encoding="utf-8-sig")
        for m in re.finditer(r'\w+:key\("([\w-]+)",\s*"([^"]+)",\s*([^,\n]+)', text):
            first = m[3].strip()
            if first.isidentifier() and first != "nil":      # local photoKey = ({...})[old.key] or "HOME"
                made = re.search(rf'local {first} = .*or "(\w+)"', text)
                first = f'"{made[1]}"' if made else first
            key = re.search(r'"(\w+)"\s*$', first)
            if key and re.fullmatch(r"F(1[3-9]|2\d)", key[1]): key = None     # no keyboard has it: it stands for none
            out.setdefault(m[1], (m[2], key[1] if key else None))
    return out


def steps_of(folder: Path) -> list[str]:
    path, out = folder / "guide.txt", []
    for line in path.read_text(encoding="utf-8-sig").splitlines() if path.exists() else []:
        m = re.fullmatch(r"\s*(title|side|auto|do [\w ]+)\s*:\s*(.+?)\s*|\s*([^#\s].*?)\s*", line)     # as menu/guide_card.inc reads it
        if m and m[1] not in ("title", "side", "auto"): out.append(m[3] or m[2])
    return out


def anchor(name: str) -> str:
    return next(iter(pages.anchors(f"# {name}\n")))


def shown(text: str) -> str:
    """A sentence of the menu as Markdown: its ways to a page with the sign of the pages, nothing that would be HTML."""
    text = text.replace("&", "&amp;").replace("<", "&lt;") if re.search(r"<|&\w+;", text) else text
    return re.sub(r"\*[^*]+\*", lambda m: m[0].replace(" > ", " › "), text)


def page(code: str) -> tuple[str, list[str]]:
    words, tell = WORDS[code], Speaker(code)
    tell.code = code
    english = pages.anchors((ROOT / "docs/MODS.md").read_text(encoding="utf-8"))
    mine, alone = mod_map.parts(), mod_map.singles()

    def key_name(key: str | None) -> str:
        if not key: return words["free"]
        key = re.sub(r"^NUMPAD(\d)$", r"Num \1", key)
        return f"<kbd>{KEYS[code].get(key, key)}</kbd>"

    def block(mod: dict, level: str) -> list[str]:
        where, keys, single = mod["folder"].relative_to(SCRIPTS).as_posix(), keys_of(mod["folder"]), mod["area"] == "Single mods"

        def sentence(text: str) -> str:
            def key_in(m):
                if m[1] not in keys:
                    tell.missing.append(f"{where}/guide.txt: {{{m[1]}}} is no key row of the mod")
                    return m[0]
                name, first = keys[m[1]]
                return key_name(first) if first else words["yourkey"].format(tell.say(name, where))
            return re.sub(r"\{(\w+)\}", key_in, shown(tell.say(text, f"{where}/guide.txt")))

        name, steps = tell.say(mod["name"], where), steps_of(mod["folder"])
        lead = sentence(steps.pop(0)) if single and steps else shown(tell.say(mod["about"], "better-life/main.lua"))
        out = [f"{level} {name}", "", lead, ""]
        if mod["on"]: out += [f"{words['default']}.", ""]
        if "spawn" in mod_map.fields(mod["folder"] / "manifest.ini").get("permissions", ""): out += [f"{words['spawn']}.", ""]
        out += [f"{n}. {sentence(s)}" for n, s in enumerate(steps, 1)] + [""] * bool(steps)
        if keys: out += [f"**{words['keys']}:** " + " · ".join(f"{tell.say(n, where)} {key_name(k)}" for n, k in keys.values()), ""]
        goal = anchor(mod["name"])
        if goal not in english: tell.missing.append(f"docs/MODS.md has no block {mod['name']!r}")
        return out + [f"[{words['more']}](MODS.md#{goal})", ""]

    areas = {}
    for mod in mine: areas.setdefault(mod["area"], []).append(mod)

    def links(mods: list[dict]) -> str:
        names = [tell.say(m["name"], m["id"]) for m in mods]
        return " · ".join(f"[{n}](#{anchor(n)})" for n in names)

    everyone = [tell.say(m["name"], m["id"]) for m in [*alone, *mine]] + [words["singles"], words["bundle"], words["overview"], words["on_head"]] + [tell.say(a, "better-life/main.lua") for a in areas]
    for twice in sorted({n for n in everyone if [anchor(e) for e in everyone].count(anchor(n)) > 1}):
        tell.missing.append(f"docs/MOD-GUIDE.{code}.md: two headings {twice!r}, their links would lead to the first one")

    out = [f"# {words['title']}", "", words["way"], "",
           "<!-- Written by tools/build_mod_guide.py out of guide.txt, the manifests and lang/. Do not edit: change those and run it again. -->", "",
           words["intro"].format(singles=len(alone), parts=len(mine)), "", words["state"], "",
           f"## {words['on_head']}", "", *[f"{n}. {s}" for n, s in enumerate(words["on"], 1)], "", words["after"], "",
           f"## {words['overview']}", "", f"**{words['singles']}:** {links(alone)}", ""]
    for area, mods in areas.items(): out += [f"**{words['bundle']}: {tell.say(area, 'better-life/main.lua')}:** {links(mods)}", ""]
    out += [f"## {words['singles']}", ""]
    for mod in alone: out += block(mod, "###")
    bundle = steps_of(SCRIPTS / "better-life")
    out += [f"## {words['bundle']}", "", *[line for s in bundle[:1] for line in (shown(tell.say(s, "better-life/guide.txt")), "")],
            *[f"{n}. {shown(tell.say(s, 'better-life/guide.txt'))}" for n, s in enumerate(bundle[1:], 1)], ""]
    for area, mods in areas.items():
        out += [f"### {tell.say(area, 'better-life/main.lua')}", ""]
        for mod in mods: out += block(mod, "####")
    return "\n".join(out).rstrip("\n") + "\n", tell.missing


def main() -> int:
    if hasattr(sys.stdout, "reconfigure"): sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    wrong, lines = [], 0
    for code in LANGUAGES:
        text, missing = page(code)
        wrong += missing
        lines += text.count("\n")
        path = ROOT / "docs" / f"MOD-GUIDE.{code}.md"
        old = path.read_text(encoding="utf-8") if path.exists() else ""
        if old == text: continue
        if "--check" in sys.argv: wrong.append(f"docs/{path.name} is out of date: python -I tools/build_mod_guide.py")
        else:
            path.write_bytes(text.encode("utf-8"))
            print(f"docs/{path.name} written")
    for line in dict.fromkeys(wrong): print(line)
    print(f"build_mod_guide: {'FAIL' if wrong else 'PASS'} ({lines} lines, {len(set(wrong))} wrong)")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
