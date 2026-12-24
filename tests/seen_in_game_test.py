"""The pages say the same about what was seen in the game: that of tests/seen_in_game.tsv.

    python -I tests/seen_in_game_test.py

A page that names a thing of the list must not say the opposite of its state, and the pages named with it have to say it.
A sentence counts together with the heading of its list point ("Fixed later (not seen again yet): a, b, c") and with the first
cell of its table row.
"""
import pathlib
import re
import sys

sys.dont_write_bytecode = True
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
ROOT = pathlib.Path(__file__).resolve().parents[1]
MAIN = ["README.md", "docs/README.de.md", "docs/README.es.md"]
RELEASE = ["docs/releases/1.0.0.md", "docs/releases/1.0.0.de.md", "docs/releases/1.0.0.es.md"]
PAGES = {"K": ["docs/KNOWN-ISSUES.md"], "M": ["docs/MODS.md"], "W": ["docs/WIDGETS.md"], "C": ["CHANGELOG.md"], "H": ["ROADMAP.md"], "R": MAIN, "V": RELEASE}
PART = r"(?:[^.;|]|\.(?=\d))"  # inside one sentence; the dots of 26.12.2026 do not end it
NOT_YET = re.compile(
    r"\b(?:not|never)(?: yet)?(?: been)?(?: \w+ly)? (?:seen|watched|looked at|tried|tested|checked|confirmed|proven|shown|compared|measured)\b(?! outside)|"
    r"\b(?:in|came in) no test\b|\bunproven\b|(?:does|do|did) not work|(?:has|have) yet to be|\bin keine[mr] (?:Test|Lauf|Prüfung)|\bnoch nie\b|nicht (?:verglichen|gemessen|beobachtet)|funktionier\w+ (?:noch )?nicht|"
    r"\ben ninguna (?:prueba|pasada)|\bno funciona|nunca se ha|no se (?:vio|vieron|probó|probaron|comprobó|midió)|\bno (?:está|están|fue|fueron) (?:\w+ )?(?:probad|vist|comprobad|confirmad)|nobody knows|niemand weiß|sin (?:ver|demostrar|medir)\b|nobody (?:has|with)|untested|unconfirmed|only a real crash|still to come|did not show|"
    r"noch nicht|noch niemand|nicht (?:im Spiel )?(?:getestet|geprüft|gesehen|bestätigt|probiert)|ungetestet|ungeprüft|unbestätigt|steht (?:damit )?noch aus|"
    r"sin (?:probar|confirmar|comprobar)|aún no|todavía no|nadie|no se ha(?:n)? (?:visto|probado|comprobado)|[Ff]alta una|"
    r"\bnicht zu sehen\b|\btampoco (?:se )?(?:han? )?(?:vio|vieron|visto|probó|probado|comprobó|comprobado)\b", re.I)
# What failed, in plain words. The day beside it is the day it failed, not the day somebody saw it working. "Could not be read"
# is not among them: that is how a mended thing is called
FAILED = re.compile(
    r"\bstill (?:cannot|could not|do(?:es)? not|did not|dies|fails|gives up|(?:is |are )?(?:drawn |shown )?(?:wrong|empty))\b|\bcannot (?:be )?read\b|"
    r"\b(?:do(?:es)?|did) not (?:close|come|appear|show|start|go on)\b|\bshow(?:s|ed)?\b" + PART + r"{0,60} wrong\b(?! way)|\bwrote none\b|\bhas hardly run\b|"
    r"\bweiterhin (?:nicht|kein\w*|falsch|leer|sofort)\b|(?<!ließ sich )(?<!ließen sich )\bnicht (?:lesen|gelesen werden)\b|\b(?:kam|kommt|erschien|schloss|schließt)\b" + PART + r"{0,40} nicht\b|"
    r"\bschrieb\b" + PART + r"{0,40} keinen\b|\bkeiner geschrieben\b|\bkaum im Spiel lief\b|"
    r"\bsiguen? (?:sin|vací[oa]s?|fallando|\w+ndo(?:se)? (?:mal|enseguida))\b|\bno (?:se )?pueden? leer|\bno (?:llegó|vino|apareció|cierra|cerró|escribió)\b|\bapenas se han? ejecutado\b", re.I)
ENDED = r"(?:broke off|crashed|ended early|brach\b|abgebrochen|abgestürzt|abstürzte|stürzte|se interrumpió|se cerró)"
BROKE_OFF = re.compile(r"(?:complete run|vollständige[nrs]? Lauf|(?:pasada|prueba) completa)\b(?:[^.|]|\.(?=\d)){0,120}?\b" + ENDED, re.I)
EXCEPT = re.compile(r"\bexcept\b|\baußer\b|\bsalvo\b", re.I)
MARK = re.compile(r"\[confirmed\]|\[bestätigt\]|\[confirmado\]", re.I)
RUN = r"(?:(?!" + ENDED + r")" + PART + r"){0,60}"  # "broke off after 900 checks had passed" is not a run that passed
SEEN = re.compile(MARK.pattern + r"|\bconfirmed (?:in(?: the)? game|on|since)|(?:is|are|was|were) confirmed|tested in the game|"
                  r"\bseen (?:working|in the game|again)|(?:was|were) seen\b(?! again yet)|work(?:s|ed) in the game|works since|run\b" + RUN + r" (?:was made|is done|passed)|"
                  r"im Spiel (?:gesehen|getestet|bestätigt|geprüft|wieder richtig)|lief am selben Tag|im Spiel funktioniert|funktionierte? im Spiel|Lauf\b" + RUN + r" (?:gemacht|bestanden)|(?:wurde|ist|sind) bestätigt|"
                  r"visto (?:funcionar|en el juego)|(?:probó|probado|probaron|confirmado) en el juego|funcion(?:a|ó) en el juego|[Vv]olvió a funcionar|(?:pasada|prueba)\b" + RUN + r" (?:se hizo|superada)|(?:está|fue|fueron) confirmad", re.I)
# The same in plain words. They count only where the sentence does not ask or wait (DOUBT)
STATE = r"(?:confirmed|seen|tested|proven|bestätigt|gesehen|getestet|bewiesen|confirmad[oa]|vist[oa]|probad[oa])\b"
DATE = re.compile(r"\b20\d\d-\d\d-\d\d|\b\d\d?[./-]\d\d?[./-]20\d\d")  # alone it counts, too: "the fire engine (2026-12-24)"
PLAIN = re.compile(
    r"\b(?:is|are|was|were|has been|have been)(?: \w+ly| now| also)? (?:tested|tried|checked|watched|proven|measured|compared)\b(?! outside)|(?:was|were) written after a real crash|\bwe (?:watched|saw|tested|tried)\b|"
    r"\bwork(?:s|ed)\b(?! outside)|\bdone\b|\bpassed\b|\bOK\b|"
    r"\b(?:confirmed|seen|proven|bestätigt|gesehen|bewiesen|confirmad[oa]s?|(?<!la )(?<!una )vist[oa]s?)\b" + PART + r"{0,40}(?:" + DATE.pattern + r")|(?:" + DATE.pattern + r")" + PART + r"{0,40} (?:gesehen|bestätigt|zu sehen)\b|"
    r"\b(?:wurden?|war|ist|sind|hat|haben)\b" + PART + r"{0,40}\b(?:getestet|gesehen|geprüft|probiert|ausprobiert|bestätigt|beobachtet|gemessen|verglichen|bewiesen|festgehalten)\b(?! außerhalb)|\bfunktionier(?:t|en|te|ten)\b|"
    r"\bse (?:vio|vieron|probó|probaron|comprobó|comprobaron|midió|confirmó|comparó|compararon|(?:ha|han) (?:visto|probado|comprobado|confirmado|hecho))\b(?! fuera)|"
    r"\b(?:fue|fueron|está|están) (?:vist|probad|comprobad|medid|comparad|demostrad)[oa]s?\b(?! fuera)|\bfunciona(?:n|ba|ron)?\b(?! fuera)|"
    # the state alone, in a cell of a table or behind a colon
    r"[|:][\s*_✅]*(?:" + STATE + r"|(?:works|OK|yes|ja|sí)\b)(?! outside| by hand| yourself| außerhalb| fuera)", re.I)
DOUBT = re.compile(r"\b(?:whether|if|(?<!at )once|until|(?<!versions )before|when|unless|ob|wenn|sobald|bis|bevor|falls|si|cuando|hasta|antes)\b|\?", re.I)
# "It has not been seen since." takes back what the sentence before it says; a sentence about something else does not
BACK = re.compile(r"\W*(?:it|they|that|this|since|but|not|never|nobody|still|das|es|sie|seit|seitdem|aber|noch|nicht|niemand|eso|esto|pero|aún|todavía|nadie|desde|no|sin)\b", re.I)


def broke_off(text, behind):
    """A complete run that did not come to its end, also in two parts: "was tried on 2026-12-26; it broke off after 40 minutes"."""
    return bool(BROKE_OFF.search(" ".join([text, *behind[:1]]) if text.endswith(";") else text))


def called_seen(text, broke=False):
    if SEEN.search(text):
        return True
    if broke or DOUBT.search(text):
        return False
    # a bare date counts, unless its own part of the sentence says what failed: "came on 2026-12-24, the bus did not come" claims something
    return bool(PLAIN.search(text) or any(DATE.search(part) and not FAILED.search(part) for part in re.split(r"[.,;|]\s", text)))


def taken_back(text, behind):
    """BEHIND: the sentences behind it. The mark stands at the thing itself, nothing takes it back."""
    return not MARK.search(text) and any(BACK.match(part) and NOT_YET.search(part) for part in behind[:1])


def statements(text):
    out = []
    for line in text.splitlines():
        if line.strip() and not line.startswith("#"):
            cells = line.split("\t")
            if len(cells) != 4 or cells[0] not in ("seen", "open"):
                raise SystemExit("seen_in_game.tsv: this line has not four cells with a state in front: " + line)
            out.append((cells[0], cells[1], re.compile(cells[2], re.M), cells[3].split()))
    return out


def points(text):
    """[(line, its sentences, what is said of all of them)]: paragraphs, list points and table rows."""
    out, block, first = [], [], 0

    def close():
        if block:
            whole = " ".join(part.strip() for part in block)
            head = re.match(r"(?:[-*>|\s]|\d+\. )*(\*\*[^*]+(?=:\*\*)|\*\*[^*]+\*\*[^:.;(]*(?:\([^)]*\))?[^:.;]*|[^:.;(]*\([^)]*\)):", whole)
            parts = re.split(r"(?<=[.;?!])\*{0,2}\s+(?=\S)|(?<=:)\s+(?=\S)", whole) if not whole.startswith("|") else [whole]
            out.append((first, parts, head.group(1) if head else ""))
        block.clear()

    for n, line in enumerate(text.splitlines(), 1):
        if not line.strip() or re.match(r"\s*(?:[-*] |\d+\. |\||#)", line):
            close()
        if line.strip():
            first = n if not block else first
            block.append(line)
    close()
    return out


def about(text, words):
    """[(line, the sentence, what is said of all of them, the sentences behind it)] for every sentence with these words."""
    found = []
    for line, parts, head in points(text):
        for i, part in enumerate(parts):
            if words.search(part):
                beside = parts[i + 1:i + 4]
                if part.endswith(":") and beside:  # "One phone at a time: not seen yet." is one sentence
                    part += " " + beside.pop(0)
                found.append((line, part, head, beside))
    return found


def check(page, text, listed):
    """(faults, {what: said here}) of one page."""
    faults, said = [], set()
    for state, what, words, _ in listed:
        for line, part, head, beside in about(text, words):
            here = part + " " + head
            broke = broke_off(part, beside)
            fails = broke or FAILED.search(here)
            if state == "seen":
                since = " ".join([here, *beside[:1]])  # "did not come at first; seen working since"
                if NOT_YET.search(part) or NOT_YET.search(head) and not SEEN.search(part) or fails and not called_seen(since, broke):
                    faults.append(f"{page}:{line}: \"{what}\" was seen in the game, the page says it was not: {part[:160]}")
                said.add(what)
            else:
                if called_seen(here, broke) and not NOT_YET.search(here) and not taken_back(here, beside) and not EXCEPT.search(here):
                    faults.append(f"{page}:{line}: \"{what}\" was not seen in the game yet, the page says it was: {part[:160]}")
                if fails or NOT_YET.search(here) or NOT_YET.search(" ".join(beside)) or EXCEPT.search(here):
                    said.add(what)
    return faults, said


def run(listed, read):
    faults, looked = [], 0
    for key, names in PAGES.items():
        for name in names:
            bad, said = check(name, read(name), listed)
            faults += bad
            looked += 1
            faults += [f"{name}: says nothing about \"{what}\" ({state})" for state, what, _, pages in listed if key in pages and what not in said]
    return faults, looked


def self_test():
    listed = statements("# a comment\nseen\tone phone\tone phone|ein Handy\tK\nopen\tthe red light\tred light|Ampel\tK\n")
    cases = [  # text, faults, what counts as said
        ("Corrected: one phone, seen in the game.", 0, {"one phone"}),
        ("One thing. That one phone is on the screen has not been seen in the game yet.", 1, {"one phone"}),
        ("- **Phone** (not seen in the game yet): there is one phone now.", 1, {"one phone"}),
        ("- **Phone** (not seen in the game yet): there is one phone now (seen working since).", 0, {"one phone"}),
        ("Es ist nur ein Handy zu sehen, das hat noch niemand gesehen.", 1, {"one phone"}),
        ("**Not seen in the game again yet:** a cab at a red light.", 0, {"the red light"}),
        ("- The red light was seen working.", 1, set()),
        ("- The red light. Not seen in the game again yet.", 0, {"the red light"}),
        ("| red light | works since 2026-12-22 |", 1, set()),
        ("| red light | nobody has seen it yet |", 0, {"the red light"}),
        ("Das Taxi an der Ampel wurde im Spiel gesehen.", 1, set()),
        ("All of it was seen working again, except the red light.", 0, {"the red light"}),
        ("Something else, not seen in the game yet.", 0, set()),
        ("Not seen yet: a thing.\n\nThere is one phone.", 0, {"one phone"}),
    ]
    wrong = []
    for text, faults, said in cases:
        got = check("page", text, listed)
        if (len(got[0]), got[1]) != (faults, said):
            wrong.append(f"self test: {text!r}: {got}, wanted {faults} faults and {said}")
    # Contradictions in other words, through the real list, whatever its states are today: (state it would have, sentence)
    real = statements((ROOT / "tests" / "seen_in_game.tsv").read_text(encoding="utf-8"))
    against = [
        ("open", "- **The fire engine** of *City services* `[confirmed]`."),
        ("open", "- **The fire engine** `[confirmed]`. Its ladder has not been seen in the game yet."),
        ("open", "The fire engine is confirmed in the game since 2026-12-22."),
        ("open", "The fire engine works in the game."),
        ("open", "**Confirmed in the game:** the fire engine."),
        ("open", "Das Löschfahrzeug hat im Spiel funktioniert."),
        ("open", "El camión de bomberos `[confirmado]` llega hasta ti."),
        ("open", "The crash report was seen working under VODKA."),
        ("open", "A cab that is brought back near you was seen working."),
        ("open", "The game pad was tested in the game by two people."),
        ("open", "El mando se probó en el juego y funciona."),
        ("open", "A complete run with the new program was made on 2026-12-24."),
        ("open", "Ein vollständiger Lauf wurde gemacht und bestanden."),
        ("open", "Una prueba completa se hizo el 24/12/2026."),
        ("seen", "One phone at a time: has not been watched in the game yet."),
        ("seen", "Two phones at once can still happen, nobody has tried it."),
        ("seen", "The motel door was not looked at in the game so far."),
        ("seen", "Der Taxi-Aufbau: Das Taxi verlor seinen Aufbau, das ist im Spiel ungeprüft."),
        ("seen", "Nunca dos móviles a la vez: no se ha comprobado."),
        ("open", "| Fire engine | confirmed |"),
        ("open", "| **Fire engine** | ✅ works |"),
        ("open", "Fire engine: confirmed."),
        ("open", "The fire engine: tested on 2026-12-24."),
        ("open", "The fire engine was watched in the game on 2026-12-23."),
        ("open", "The fire engine works in the game. The bus has not been seen yet."),
        ("open", "The crash report works under VODKA."),
        ("open", "The new crash report was written after a real crash on 2026-12-24."),
        ("open", "The swaying view showed in the run of 2026-12-24."),
        ("open", "Collector: its counts with the bag were compared and agree."),
        ("open", "Ein Gamepad wurde getestet und funktioniert."),
        ("open", "Löschfahrzeug: bestätigt."),
        ("open", "Das Löschfahrzeug kam am 24.12.2026 und löschte."),
        ("open", "El camión de bomberos se vio en el juego."),
        ("open", "El mando está probado."),
        ("open", "Ya se ha hecho una pasada completa."),
        ("seen", "The ambulance came in no test so far."),
        ("seen", "One phone at a time: unproven."),
        ("open", "The fire engine (2026-12-26)."),
        ("open", "The fire engine: confirmed 2026-12-26."),
        ("open", "**Confirmed 2026-12-26:** the fire engine."),
        ("open", "| Löschfahrzeug | bestätigt am 26.12.2026 |"),
        ("open", "El camión de bomberos, confirmado el 26-12-2026."),
        ("open", "The fire engine was seen on 2026-12-26, its hose cannot be read."),
        ("open", "The fire engine came on 2026-12-26, the bus did not come."),
        ("open", "Das Löschfahrzeug kam am 26.12.2026, der Bus kam nicht."),
        ("open", "A complete run was made on 2026-12-26, the one before broke off."),
        ("open", "The crash report was written on 2026-12-26 after the game crashed."),
    ]
    agree = [
        ("open", "The game pad was not tested in the game by anybody."),
        ("open", "The fire engine comes to fires near you."),
        ("open", "Ein vollständiger Lauf steht noch aus."),
        ("seen", "Two phones were on the screen; now there is only one. Seen working since."),
        ("seen", "One phone at a time: seen working on 2026-12-22."),
        ("open", "The fire engine was seen working. Since its last change nobody has seen it."),
        ("open", "Tested outside the game: the fire engine."),
        ("open", "Tell us whether the game pad works."),
        ("open", "Only a real crash shows whether the crash report works."),
        ("open", "A complete run of the release test takes about two hours."),
        ("open", "Ein Gamepad lässt sich einschalten, es ist nicht getestet."),
        ("open", "El mando no está probado."),
        # sentences for the time after a run in the game that stand in one state only, and other words for "it failed on that day"
        ("open", "Its 5,120 checks passed on 2026-12-26 with this version; nobody has compared its counts with the bag by hand yet."),
        ("open", "Seine 5.120 Prüfungen bestand er am 26.12.2026 mit dieser Fassung; von Hand mit der Tasche verglichen hat das noch niemand."),
        ("open", "Sus 5120 comprobaciones se superaron el 26/12/2026 con esta versión; nadie ha comparado aún sus cuentas con la bolsa a mano."),
        ("open", "*Collector* cannot read the list (2026-12-26), so nobody has compared its counts with the bag by hand yet."),
        ("open", "*Collector* kann die Liste nicht lesen (26.12.2026), deshalb hat sie noch niemand von Hand mit der Tasche verglichen."),
        ("open", "*Collector* no puede leer la lista (26/12/2026), así que nadie ha comparado aún sus cuentas con la bolsa a mano."),
        ("open", "| *Collector* (Lua mod) | cannot read the list (2026-12-26); its counts with the bag say nothing until then |"),
        ("open", "| *Sammler* (Collector, Lua-Mod) | kann die Liste nicht lesen (26.12.2026); mit der Tasche verglichen werden kann erst danach |"),
        ("open", "| *Coleccionista* (Collector, mod de Lua) | no puede leer la lista (26/12/2026); hasta entonces sus cuentas con la bolsa no dicen nada |"),
        ("open", "7. **What has hardly run in the game**: *Backroom* (tried on 2026-12-26: nothing moved), *City services* with the fire engine, *People answer*."),
        ("open", "7. **Was kaum im Spiel lief**: *Backroom* (versucht am 26.12.2026: nichts bewegte sich), *City services* mit Löschfahrzeug, *People answer*."),
        ("open", "7. **Lo que apenas se ha ejecutado en el juego**: *Backroom* (intentado el 26/12/2026: nada se movió), *City services* con el camión de bomberos, *People answer*."),
        ("open", "7. **What has hardly run in the game**: *Backroom*, *City services* with the fire engine (not seen on 2026-12-26 either), *People answer*."),
        ("open", "7. **Was kaum im Spiel lief**: *Backroom*, *City services* mit Löschfahrzeug (auch am 26.12.2026 nicht zu sehen), *People answer*."),
        ("open", "7. **Lo que apenas se ha ejecutado en el juego**: *Backroom*, *City services* con el camión de bomberos (tampoco se vio el 26/12/2026), *People answer*."),
        ("seen", "*Game run* = automatic checks in the complete run in the game on 2026-12-26, passed / failed, with the finished program."),
        ("seen", "*Lauf im Spiel* = automatische Prüfungen im vollständigen Lauf im Spiel am 26.12.2026, bestanden / durchgefallen, mit dem fertigen Programm."),
        ("seen", "*En el juego* = comprobaciones automáticas de la prueba completa en el juego del 26/12/2026, superadas / fallidas, con el programa terminado."),
        ("seen", "- **State:** Passes its automatic code test. Complete run in the game on 2026-12-26, with the finished 1.0.0: 5,120 checks passed, 12 failed."),
        ("open", "- **Mended** (5,120 of them were seen working in the run of 2026-12-26; the others nobody has checked one by one yet): the crash report under VODKA; a message when the menu stops."),
        ("seen", "| Crash report | the versions before never got to write one under VODKA. 1.0.0 does it another way: it wrote one after a real crash on 2026-12-26 |"),
        ("seen", "| *New:* the automatic test in the game ends without open faults | **not met** | three long runs on 2026-12-22 with the test builds. A complete run with the new program on 2026-12-26: 5,120 checks passed, 12 failed, 60 need a person to look, 25 were skipped |"),
        ("open", "| *New:* the automatic test in the game ends without open faults | **not met** | three long runs on 2026-12-22 with the test builds. A complete run with the new program on 2026-12-26 broke off after 40 minutes; a complete run is still to come |"),
        ("seen", "**Seen working since:** the cab with its body and roof sign, what somebody wears and the car's own list of parts (2026-12-26)."),
        ("seen", "**Seen working since:** the cab with its body and roof sign, a cab of *Rides* that gave up at a long red light, and one that is brought back near you (2026-12-26)."),
        ("seen", "**Seen working since:** the cab with its body and roof sign, the road in the drawn rear view (2026-12-26)."),
        ("seen", "**Seen working since:** the cab with its body and roof sign, the swaying view of *Body feedback* (2026-12-26)."),
        ("open", "**Still cannot be read (2026-12-26):** what somebody wears could not be read (it counts for the wardrobe); the car's own list of parts was empty."),
        ("open", "**Kann weiterhin nicht gelesen werden (26.12.2026):** Kleidung anderer Leute ließ sich nicht lesen."),
        ("open", "| Crash report | wrote none on 2026-12-26 |"),
        ("open", "A complete run was tried on 2026-12-26; it broke off after 40 minutes. A complete run is still to come."),
        ("open", "A complete run on 2026-12-26 broke off after 3,120 checks had passed."),
        ("seen", "What somebody wears could not be read at first; seen working on 2026-12-26."),
    ]
    # What the pages say after a run in the game, (it worked, it did not ...): each agrees with its own state and contradicts the other
    after_a_run = [
        ("A complete run of the finished program on 2026-12-26: 5,120 checks passed, 12 failed, 60 need a person to look at the picture, 25 skipped.",
         "A complete run on 2026-12-26 broke off after 40 minutes, at *Weather*. A complete run is still to come."),
        ("Ein vollständiger Lauf des fertigen Programms am 26.12.2026: 5.120 Prüfungen bestanden, 12 nicht, bei 60 muss jemand das Bild ansehen, 25 übersprungen.",
         "Ein vollständiger Lauf am 26.12.2026 brach nach 40 Minuten ab, bei *Weather*. Ein vollständiger Lauf steht noch aus."),
        ("Una prueba completa del programa terminado el 26/12/2026: 5120 comprobaciones superadas, 12 fallidas, 60 cuya imagen debe revisar una persona, 25 omitidas.",
         "Una prueba completa el 26/12/2026 se interrumpió a los 40 minutos, en *Weather*. Falta una prueba completa."),
        ("| 4: complete run of the finished program on 2026-12-26 | 5,120 | 12 | 60 | 25 |",
         "A complete run on 2026-12-26 ended after 40 minutes, at *Weather*, because the game crashed. A complete run is still to come."),
        ("| 4: vollständiger Lauf des fertigen Programms am 26.12.2026 | 5.120 | 12 | 60 | 25 |",
         "Ein vollständiger Lauf am 26.12.2026 endete nach 40 Minuten, bei *Weather*, weil das Spiel abstürzte. Ein vollständiger Lauf steht noch aus."),
        ("| 4: prueba completa del programa terminado el 26/12/2026 | 5120 | 12 | 60 | 25 |",
         "Una prueba completa el 26/12/2026 terminó a los 40 minutos, en *Weather*, porque el juego se cerró. Falta una prueba completa."),
        ("What somebody wears, which could not be read in the first run, was seen working on 2026-12-26.",
         "What somebody wears still cannot be read (2026-12-26), and the car's own list of parts is still empty.",
         "| What somebody wears, and the car's own list of parts | still cannot be read (2026-12-26). It counts for the wardrobe, warmth, uniforms and saved looks |"),
        ("Dass die getragene Kleidung gelesen wird, war am 26.12.2026 im Spiel zu sehen.",
         "Die getragene Kleidung lässt sich weiterhin nicht lesen (26.12.2026), und die eigene Teileliste des Autos ist weiterhin leer.",
         "| Die getragene Kleidung und die eigene Teileliste des Autos | lassen sich weiterhin nicht lesen (26.12.2026) |"),
        ("La ropa que alguien lleva ya se lee: se vio en el juego el 26/12/2026.",
         "La ropa que alguien lleva sigue sin poder leerse (26/12/2026), y la lista de piezas propia del coche sigue vacía.",
         "| La ropa que alguien lleva y la lista de piezas propia del coche | siguen sin poder leerse (26/12/2026) |"),
        ("Its counts with the bag were compared by hand on 2026-12-26 and agree.",
         "Its counts with the bag are still wrong (2026-12-26): nothing moved."),
        ("Von Hand mit der Tasche verglichen am 26.12.2026, und es stimmt.",
         "Von Hand mit der Tasche verglichen, ist das Ergebnis weiterhin falsch (26.12.2026): nichts bewegte sich."),
        ("Se compararon a mano sus cuentas con la bolsa el 26/12/2026, y coinciden.",
         "A mano, sus cuentas con la bolsa siguen saliendo mal (26/12/2026): nada se movió."),
        ("That a call closes ours was seen on 2026-12-26.",
         "A call does not close ours yet (2026-12-26)."),
        ("Dass ein Anruf unseres schließt, war am 26.12.2026 im Spiel zu sehen.",
         "Ein Anruf schließt unseres noch nicht (26.12.2026)."),
        ("Que una llamada cierra el nuestro se vio en el juego el 26/12/2026.",
         "Una llamada aún no cierra el nuestro (26/12/2026)."),
        ("*Rides*: a cab that is brought back near you was seen working on 2026-12-26.",
         "*Rides*: a cab that is brought back near you still does not reach you (2026-12-26): nothing moved."),
        ("*Rides*: Das zurückgeholte Taxi war am 26.12.2026 im Spiel zu sehen.",
         "*Rides*: Das zurückgeholte Taxi kommt weiterhin nicht bei dir an (26.12.2026): nichts bewegte sich."),
        ("*Rides*: el taxi que se trae de vuelta se vio funcionar en el juego el 26/12/2026.",
         "*Rides*: el taxi que se trae de vuelta sigue sin llegar hasta ti (26/12/2026): nada se movió."),
        ("*Car care*: a badly worn engine no longer dies at once, seen on 2026-12-26.",
         "| *Car care* | a badly worn engine still dies at once (2026-12-26) |"),
        ("*Drawn view*: the road in the drawn rear view was seen under the lanes on 2026-12-26.",
         "*Drawn view*: the road in the drawn rear view is still wrong (2026-12-26): nothing moved.",
         "| *Drawn view* | the picture of 2026-12-26 shows the road in the drawn rear view wrong: nothing moved |"),
        ("*Drawn view*: Die Straße in der gezeichneten Ansicht war am 26.12.2026 im Spiel zu sehen, unter den Spuren.",
         "*Drawn view*: Die Straße in der gezeichneten Ansicht ist weiterhin falsch (26.12.2026): nichts bewegte sich.",
         "| *Drawn view* | Die Straße in der gezeichneten Ansicht war am 26.12.2026 weiterhin falsch: nichts bewegte sich |"),
        ("*Drawn view*: la carretera de la vista dibujada se vio en el juego el 26/12/2026, bajo los carriles.",
         "*Drawn view*: la carretera de la vista dibujada sigue saliendo mal (26/12/2026): nada se movió.",
         "| *Drawn view* | la carretera de la vista dibujada sigue saliendo mal (26/12/2026): nada se movió |"),
        ("The swaying view was seen on 2026-12-26.",
         "The swaying view did not show on 2026-12-26 either."),
        ("Der schwankende Blick war am 26.12.2026 im Spiel zu sehen.",
         "Der schwankende Blick war auch am 26.12.2026 nicht zu sehen."),
        ("La vista que se balancea se vio en el juego el 26/12/2026.",
         "La vista que se balancea tampoco se vio el 26/12/2026."),
        ("The fire engine was seen on 2026-12-26: it came to a fire and put it out.",
         "The fire engine did not come on 2026-12-26 either.",
         "The fire engine is not confirmed yet (2026-12-26)."),
        ("Das Löschfahrzeug war am 26.12.2026 im Spiel zu sehen: Es kam zu einem Brand und löschte ihn.",
         "Das Löschfahrzeug kam auch am 26.12.2026 nicht.",
         "Das Löschfahrzeug ist noch nicht bestätigt (26.12.2026)."),
        ("El camión de bomberos se vio en el juego el 26/12/2026: llegó a un fuego y lo apagó.",
         "El camión de bomberos tampoco se vio el 26/12/2026.",
         "El camión de bomberos aún no está confirmado (26/12/2026)."),
        ("The new crash report wrote one after a real crash on 2026-12-26.",
         "| Crash report | wrote none on 2026-12-26, although the game crashed |"),
        ("Der neue Absturzbericht schrieb am 26.12.2026 nach einem echten Absturz einen.",
         "| Absturzbericht | schrieb am 26.12.2026 keinen, obwohl das Spiel abstürzte |"),
        ("El nuevo informe de cierre escribió uno el 26/12/2026, tras un cierre real.",
         "| Informe de cierre | no escribió ninguno el 26/12/2026, aunque el juego se cerró |"),
    ]
    for worked, *failed in after_a_run:
        agree += [("seen", worked), *(("open", text) for text in failed)]
        against += [("open", worked), *(("seen", text) for text in failed)]
    for group, want in ((against, True), (agree, False)):
        for state, text in group:
            found, _ = check("page", text, [(state, *rest) for _, *rest in real])
            if bool(found) != want:
                wrong.append(f"self test: {'nobody notices' if want else 'called a contradiction'}, were it {state!r}: {text}")
    missing, _ = run(listed, lambda name: "")
    if len(missing) != 2:
        wrong.append(f"self test: empty pages give {missing}")
    return wrong, len(cases) + len(against) + len(agree) + 1


def main():
    faults, cases = self_test()
    listed = statements((ROOT / "tests" / "seen_in_game.tsv").read_text(encoding="utf-8"))
    bad, pages = run(listed, lambda name: (ROOT / name).read_text(encoding="utf-8"))
    faults += bad
    for line in faults:
        print("FAIL: " + line)
    print(f"seen_in_game_test: {'FAIL' if faults else 'PASS'} ({len(listed)} statements, {pages} pages, {cases} cases of the self test, {len(faults)} faults)")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
