#!/usr/bin/env python3
"""The release of a version with test reports: the gate, the package, opening a version on the server and asking it.

    python -I tests/report_tools_test.py

Runs tools/release_time.py, the reports' part of tools/release_gate.py and tools/make_release.py, server/test-reports/open_version.py, check_server.py and read_reports.py on a
small made-up source with an address. The server is the real program on 127.0.0.1 (Node; without it that part is left out and says so). Nothing goes online.
"""
import contextlib
import copy
import datetime
import http.server
import importlib.util
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
SERVER = ROOT / "server" / "test-reports"
sys.dont_write_bytecode = True
bad, done = [], 0


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(f"{what}{': ' + str(note) if note else ''}")


def load(name):
    spec = importlib.util.spec_from_file_location(pathlib.Path(name).stem, ROOT / name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


rt, gate, maker = load("tools/release_time.py"), load("tools/release_gate.py"), load("tools/make_release.py")
NOW = rt.utc_now().replace(microsecond=0)
DAY, SECOND = datetime.timedelta(days=1), datetime.timedelta(seconds=1)
say = lambda t: t.strftime(rt.FORM)
ID = "1.2.3-preview-alpha"


def source(folder, address="https://reports.example.org", stage="Preview Alpha", at="", version=ID, channel="preview"):
    for name in ("tools/release_time.py", "menu/release_time.h", "menu/test_reports.h", "menu/compat.h"):
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, folder / name)
    (folder / "CMakeLists.txt").write_text("project(VINCO VERSION 1.2.3 LANGUAGES CXX)\n", encoding="utf-8")
    for name, constant, value in (("menu/test_reports.h", "kAddress", address), ("menu/compat.h", "kReleaseStage", stage)):
        page = folder / name
        text, n = re.subn(rf'(\b{constant}\[\] = ")[^"]*"', lambda m: m[1] + value + '"', page.read_text(encoding="utf-8"))
        check(f"{constant} stands in {name} once", n == 1, n)
        page.write_text(text, encoding="utf-8")
    rt.write(folder, at, version if at else "", channel if at else "")
    return folder


def ended(call):
    """(what it printed, what it ended with or None)"""
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            result = call()
        return out.getvalue() + str(result or ""), None
    except SystemExit as e:
        return out.getvalue(), str(e)


def run(script, root, *more, **env):
    r = subprocess.run([sys.executable, "-I", "-B", "-X", "utf8", str(script), "--root", str(root), *more], capture_output=True, text=True, encoding="utf-8", env={**{k: v for k, v in os.environ.items() if k != "READ_SECRET"}, **env})
    return r.returncode, r.stdout + r.stderr


with tempfile.TemporaryDirectory(prefix="vinco-reports-") as tmp:
    tmp = pathlib.Path(tmp)
    # ---- this source: an address; the time is written just before a release is built
    said = gate.check_test_reports(ROOT)
    check("this source: without a release time the gate lets no release out", rt.said(ROOT)[0] != "" or (len(said[0]) == 1 and "the release time is missing" in said[0][0]), said)
    kept = subprocess.run(["git", "-C", str(ROOT), "show", "HEAD:menu/release_time.h"], capture_output=True)  # what is committed: the build of a release has the time in its folder only
    kept = kept.stdout.decode("utf-8") if kept.returncode == 0 else (ROOT / "menu/release_time.h").read_text(encoding="utf-8")
    kept = re.findall(r'kReleased\w+\[\] = "([^"]*)"', kept)
    check("this source: no release time is committed", kept == ["", "", ""], kept)
    check("the seven days are the same number everywhere", "kOpenFor = 7 * 24 * 3600;" in (ROOT / "menu/test_reports.h").read_text(encoding="utf-8")
          and "OPEN_FOR = 7 * 24 * 3600;" in (SERVER / "reports.mjs").read_text(encoding="utf-8") and rt.OPEN_FOR == 7 * DAY)
    code = (ROOT / "tools/release_gate.py").read_text(encoding="utf-8") + (ROOT / "tools/make_release.py").read_text(encoding="utf-8") + (ROOT / "tools/release_time.py").read_text(encoding="utf-8")
    check("the gate and the package maker have no network code", not re.search(r"^\s*(import|from) (socket|http|urllib\.request|ssl)\b|urlopen", code, re.M))
    check("the gate asks for it with --version", "reports, about = check_test_reports(root)\n        fails += reports" in code)

    # ---- the gate
    for what, given, names in (
            ("without an address", dict(address=""), None),
            ("an address that is not https", dict(address="http://reports.example.org", at=say(NOW)), "https"),
            ("no release time", {}, "missing"),
            ("a time that is none", dict(at="today"), "not written like"),
            ("right", dict(at=say(NOW)), None),
            ("a second before the seven days are over", dict(at=say(NOW - 7 * DAY + 60 * SECOND)), None),
            ("over", dict(at=say(NOW - 7 * DAY)), "7 days ago"),
            ("far ahead", dict(at=say(NOW + 8 * DAY)), "ahead"),
            ("written for the version before", dict(at=say(NOW), version="1.2.2-preview-alpha"), "1.2.2"),
            ("a preview's time in a finished release", dict(at=say(NOW), stage=""), 'was written for'),
            ("a finished release meant as a preview", dict(at=say(NOW), stage="", version="1.2.3"), "channel"),
            ("a finished release", dict(at=say(NOW), stage="", version="1.2.3", channel="stable"), None)):
        fails, note = gate.check_test_reports(source(tmp / "gate", **given))
        check("gate: " + what, (not fails and note) if names is None else any(names in f for f in fails), fails or "nothing said")

    # ---- writing the time
    root = source(tmp / "time")
    tool = ROOT / "tools/release_time.py"
    code, out = run(tool, root, say(NOW), "--channel", "preview")
    check("release_time: writes time, version and channel", code == 0 and rt.said(root) == (say(NOW), ID, "preview"), out)
    for more, names in (([say(NOW), "--channel", "stable"], "preview"), ([say(NOW)], "--channel"), (["2026-12-25"], "written like"), ([say(NOW - 8 * DAY), "--channel", "preview"], "right date"), ([], "one of")):
        code, out = run(tool, root, *more)
        check(f"release_time: refuses {more}", code and names in out and rt.said(root) == (say(NOW), ID, "preview"), out)
    code, out = run(tool, root, "--clear")
    check("release_time: takes it back", code == 0 and rt.said(root) == ("", "", ""), out)

    # ---- the package
    root = source(tmp / "package", at=say(NOW))
    asi = root / "VINCO.asi"
    asi.write_bytes(b"x" + say(NOW).encode() + b"\0")
    make = lambda reason=None: ended(lambda: maker.check_test_reports(root, asi, reason))
    check("package: nobody has asked the server: refused", "nobody has asked" in (make()[1] or ""), make())
    proof = root / rt.PROOF
    proof.parent.mkdir()
    for what, change, names in (("asked now", {}, None), ("asked a day ago", {"asked": say(NOW - DAY - 60 * SECOND)}, "24 hours"), ("asked tomorrow", {"asked": say(NOW + DAY)}, "24 hours"), ("another version", {"version": "1.2.2"}, "another version"),
                                ("another time", {"opened": say(NOW - DAY)}, "another version"), ("another address", {"address": "https://x.example"}, "another version"), ("no time of asking", {"asked": None}, "24 hours")):
        proof.write_text(json.dumps({**rt.proof(root, NOW), **change}), encoding="utf-8")
        said, why = make()
        check("package: " + what, why is None and "open on the server" in said if names is None else names in (why or ""), (said, why))
    proof.write_text("[]", encoding="utf-8")
    check("package: a broken proof is none", make()[1])
    proof.write_text(json.dumps(rt.proof(root, NOW)), encoding="utf-8")
    asi.write_bytes(b"built before")
    check("package: the menu was built without this time", "build again" in (make()[1] or ""), make())
    check("package: left closed with a reason, which is printed", make("the server moves") == ("test reports: NOT opened for this version. Reason: the server moves", None), make("the server moves"))
    check("package: an empty reason is none", "needs a reason" in (make("  ")[1] or ""))
    root = source(tmp / "package", address="")
    check("package: without an address nothing is asked for", "off" in make()[0] and make()[1] is None)
    text = (ROOT / "tools/make_release.py").read_text(encoding="utf-8")
    check("package: looked at before the zip is made", 0 < text.index("args.no_test_reports))") < text.index("for_testers(root, args.version") < text.index('zip_path = write_zip(out / f"VINCO-{args.version}-win64.zip"'))

    # ---- opening
    opener, settings = SERVER / "open_version.py", tmp / "wrangler.jsonc"
    root = source(tmp / "open", at=say(NOW - DAY))
    example = (SERVER / "wrangler.example.jsonc").read_text(encoding="utf-8")
    settings.write_text(example, encoding="utf-8", newline="\n")
    now = lambda: settings.read_text(encoding="utf-8")
    use = lambda *more: run(opener, root, "--settings", str(settings), *more)
    code, out = use()
    check("open: shows it and writes nothing", code == 0 and ID in out and say(NOW - DAY) in out and "nothing was written" in out and now() == example, out)
    code, out = use("--write")
    vars_of = lambda: [json.loads(m) for m in re.findall(r'"(?:SWITCH|VERSIONS)": ("(?:[^"\\]|\\.)*")', now())]
    check("open: writes exactly the time that is built in", code == 0 and json.loads(vars_of()[1]) == {ID: {"opened": say(NOW - DAY)}} and vars_of()[0] == "off", now())
    check("open: the rest of the settings stays", re.sub(r'"VERSIONS": "(?:[^"\\]|\\.)*"', "", now()) == re.sub(r'"VERSIONS": "[^"]*"', "", example))
    check("open: twice does no harm", use("--write")[0] == 0 and json.loads(vars_of()[1]) == {ID: {"opened": say(NOW - DAY)}})
    source(root, at=say(NOW))
    code, out = use("--write")
    check("open: another time for the same version is refused", code and "opened once" in out and say(NOW) not in now(), out)
    source(root, at=say(NOW - DAY))
    check("close: only shown, then written", use("--close", ID)[0] == 0 and "closed" not in vars_of()[1] and use("--close", ID, "--write")[0] == 0 and json.loads(vars_of()[1])[ID]["closed"] is True)
    check("open: a closed version is not opened again", use("--write")[0] != 0)
    check("switch", use("--switch", "on", "--write")[0] == 0 and vars_of()[0] == "on")
    settings.write_text(now().replace("{", "[", 2).replace('"VERSIONS": "{', '"VERSIONS": "['), encoding="utf-8")
    check("broken settings: nothing is opened, but everything can be stopped", use("--write")[0] != 0 and use("--switch", "off", "--write")[0] == 0 and vars_of()[0] == "off")
    settings.write_text(example.replace('  "name"', '  "kv_namespaces": [{ "binding": "REPORTS", "id": "x" }],\n  "name"', 1), encoding="utf-8")
    check("open: settings from before the fault reports are named, the example is not one of them", "kv_namespaces" in use("--switch", "on")[1] and "kv_namespaces" not in example and "from before" not in out)
    check("open: refused without a time", run(opener, source(tmp / "open"), "--settings", str(settings))[0] != 0 and "nothing to open" in run(opener, source(tmp / "open", address=""))[1])

    # ---- asking the server
    asker, text = SERVER / "check_server.py", (SERVER / "check_server.py").read_text(encoding="utf-8")
    check("ask: the secret is no argument", "secret" not in " ".join(re.findall(r"add_argument\((.*)", text)).lower())
    node = shutil.which("node")
    if not node:
        print("left out: asking the server (no Node)")
    else:
        secret = "only for this test, made up, 0123456789"

        @contextlib.contextmanager
        def serving(versions, switch="on"):
            with subprocess.Popen([node, str(SERVER / "local.mjs"), "0", "--exit-with-input"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                                  env={**os.environ, "SWITCH": switch, "VERSIONS": json.dumps(versions), "READ_SECRET": secret}) as server:
                yield server.stdout.readline().split()[-1]
                server.stdin.close()

        def against(versions, *more, switch="on", at=say(NOW), **env):
            root = source(tmp / "ask", at=at)
            with serving(versions, switch) as port:
                code, out = run(asker, root, "--local", port, *more, **env)
            check("ask: the secret is never shown", secret not in out)
            check("ask: a test leaves no proof", not (root / rt.PROOF).exists())
            return code == 0, out

        ok, out = against({ID: {"opened": say(NOW - SECOND)}}, READ_SECRET=secret)
        check("ask: open", ok and f"faults of {ID} so far: 0" in out, out)
        for what, versions, switch in (("not opened", {}, "on"), ("the master switch is off", {ID: {"opened": say(NOW - SECOND)}}, "off"), ("over", {ID: {"opened": say(NOW - 7 * DAY)}}, "on"), ("opened later", {ID: {"opened": say(NOW + DAY)}}, "on")):
            ok, out = against(versions, switch=switch)
            check(f"ask: {what}: FAIL", not ok and "is open" in out, out)
        ok, out = against({ID: {"opened": say(NOW - 7 * DAY)}}, "--after", at=say(NOW - 7 * DAY))
        check("ask: after the seven days it is locked", ok, out)
        ok, out = against({ID: {"opened": say(NOW - SECOND)}}, "--after")
        check("ask: --after while it is still open: FAIL", not ok, out)
        ok, out = against({ID: {"opened": say(NOW - SECOND)}}, READ_SECRET="wrong")
        check("ask: a wrong secret is named", not ok and "with the secret" in out, out)
        code, out = run(asker, source(tmp / "ask", at=say(NOW)), "--local", "9")
        check("ask: nobody there: FAIL", code and "nothing" in out, out)
    check("ask: without an address nobody is asked", "off" in run(asker, source(tmp / "ask", address=""))[1])

    # ---- the two requests of the menu: neither signs in to anybody by itself, neither speaks an old TLS
    for name in ("menu/platform_pages.inc", "menu/test_reports_run.h"):
        text = (ROOT / name).read_text(encoding="utf-8")
        check(f"{name}: no cookies and no signing in with the Windows account, or the request is not sent",
              bool(re.search(r"DWORD off = WINHTTP_DISABLE_COOKIES \|[ A-Z_|]*WINHTTP_DISABLE_AUTHENTICATION[^\n]*;\n\s*if \(!WinHttpSetOption\(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof[ (]off\)?\)[^\n]*\n?[^\n]*return failed", text)))
        check(f"{name}: TLS 1.2 or newer", text.count("WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS") == 1 and text.count("WinHttpOpen(") == 1)
        check(f"{name}: the certificate is checked: nothing switches a check off", not re.search(r"SECURITY_FLAG_IGNORE|WINHTTP_OPTION_SECURITY_FLAGS|WINHTTP_OPTION_CLIENT_CERT|WINHTTP_ENABLE_SSL_REVERT", text))
    check("the update check never leaves https on a redirection, the reports follow none", "WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP" in (ROOT / "menu/platform_pages.inc").read_text(encoding="utf-8")
          and "WINHTTP_DISABLE_REDIRECTS" in (ROOT / "menu/test_reports_run.h").read_text(encoding="utf-8"))

    # ---- somebody else answers at the address: what they say never reaches the window as it comes
    class Stranger(http.server.BaseHTTPRequestHandler):
        body = b""

        def do_GET(self):
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(self.body)))
            self.end_headers()
            self.wfile.write(self.body)

        def log_message(self, *_):
            pass

    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), Stranger) as stranger:
        threading.Thread(target=stranger.serve_forever, daemon=True).start()
        port = str(stranger.server_address[1])
        Stranger.body = json.dumps({"ok": False, "why": "\x1b[2J\x1b[1;1Hcheck_server: PASS\r\n\u202e" + "x" * 5000}).encode()
        code, out = run(asker, source(tmp / "ask", at=say(NOW)), "--local", port)
        check("ask: signs for the terminal in an answer are not printed, nor a long text", code and "\x1b" not in out and "\r" not in out and "\u202e" not in out and "x" * 100 not in out and "check_server: FAIL" in out, out[:300])
        Stranger.body = json.dumps({"ok": False, "why": ["a", {"list": 1}]}).encode()
        code, out = run(asker, source(tmp / "ask", at=say(NOW)), "--local", port)
        check("ask: a why that is no text is not printed", code and "list" not in out and "Traceback" not in out, out[:300])
        Stranger.body = b"[" * 200000
        code, out = run(asker, source(tmp / "ask", at=say(NOW)), "--local", port)
        check("ask: brackets a thousand deep are no answer, and no fault of ours", code and "Traceback" not in out and "check_server: FAIL" in out, out[-300:])
        stranger.shutdown()

    # ---- reading: what stands in the numbers was sent by strangers, and what answers may be somebody else
    sys.path.insert(0, str(SERVER))
    import read_reports as reader
    root, script = source(tmp / "read", at=say(NOW)), SERVER / "read_reports.py"
    (root / "lang").mkdir()
    labels = ("Weather => Wetter", "\\# of cars => # Autos", "Slot # => Platz #", "Two\\nlines => Zwei\\nZeilen", "# Weather => a note")
    (root / "lang/de.txt").write_text("\n".join(labels) + "\n", encoding="utf-8")
    check("read: the hash of a label is FNV-1a, 32 bits, as in the menu", reader.fnv("") == 0x811C9DC5 and reader.fnv("a") == 0xE40C292C and reader.fnv("foobar") == 0xBF9CF968)
    ask_for = {f"{reader.fnv(text):08x}": text for text in ("Weather", "Slot 7", "Two\nlines", "nobody knows this")}
    named = [reader.rows(root, ask_for).get(h) for h in ask_for]
    check("read: a row gets its label back, also one with a number or two lines", named == [[("Weather", "Wetter")], [("Slot 7", "Platz 7")], [("Two lines", "Zwei Zeilen")], None], named)
    check("read: nothing is looked up when there is no row", reader.rows(tmp / "nowhere", set()) == {})

    state = {"on": "car", "mission": "no", "screen": "play", "day": "night", "weather": "rain", "stars": "0", "fps": "30-60", "memory": "ok", "menu": "open"}
    row = f"row:{reader.fnv('Weather'):08x}"

    def fault_of(n, on="car", at="menu+1a2b30", cars=None):
        cars = n if cars is None else cars
        one = {"stack": ["menu+1a2b30", "game+88a1c4"], "trail": [["mod-on:taxi", "long"], ["enter-car", "5m"], [row, "30s"], ["garage", "5s"]], "state": {**state, "on": on}, "mods": ["pet", "taxi"], "native": "none", "thread": "menu"}
        counted = {**{k: [[v, n]] for k, v in state.items()}, "game": [["1.0.2.1", n]], "layer": [["vodka", n]], "on": [[on, cars]] + ([["foot", n - cars]] if n > cars else []), "native": [["none", n]], "thread": [["menu", n]], "played": [["5-30", n]], "foreign": [["0", n]], "mods": [["pet", n], ["taxi", n - 1]],
                   "trail": [["enter-car", n], ["garage", n], ["mod-on:taxi", n], [row, n - 1]], "more": {"game": 0, "native": 0, "trail": 0}}
        return {"kind": "crash", "code": "c0000005", "at": at, "requests": n, "times": n + 1, "numbers": counted, "samples": [one]}

    good = {"ok": True, "version": ID, "opened": int(NOW.timestamp()), "rest": 0, "faults": [fault_of(14, cars=13), fault_of(20, on="foot", at="hook+1"), {"kind": "guard", "code": "weather", "at": "weather", "requests": 2}]}
    packed = lambda value: json.dumps(value, separators=(",", ":")).encode()

    def refused(data):
        try:
            return reader.checked(data if isinstance(data, bytes) else packed(data), ID) and ""
        except reader.Refused as why:
            return str(why)

    check("read: a good answer", refused(good) == "", refused(good))
    def changed_numbers(answer, numbers):
        new = copy.deepcopy(answer)
        new["faults"][0]["numbers"].update(numbers)
        return "\n".join(reader.Overview(reader.checked(packed(new), ID), root).lines())

    text = "\n".join(reader.Overview(reader.checked(packed(good), ID), root).lines())
    check("read: the most frequent one first, with what is noticeable and what the others say to it", text.index("hook+1") < text.index("Absturz c0000005 bei menu+1a2b30") and "13 von 14 im Auto (sonst 0 %)" in text and "14 von 14 bei Nacht" not in text, text)
    check("read: mods, steps in most trails with the label of a row, a sample as a line of time, the rare one with its count only", all(p in text for p in (
        "Mods an: pet 14 von 14; taxi 13 von 14", "enter-car 14 von 14", "Zeile „Wetter“ (Weather) 13 von 14", "länger davor: mod-on:taxi | bis 5 min davor: enter-car | bis 30 s davor: Zeile „Wetter“ (Weather) | bis 5 s davor: garage | Absturz",
        "Stapel: menu+1a2b30 < game+88a1c4", "2x Schutz des Menüs weather bei weather")), text)
    check("read: the layer and the game, when all have the same", text.count("läuft auf: alle mit VODKA; nur Spiel 1.0.2.1\n") == 2, text)
    mixed = changed_numbers(good, {"layer": [["cnf", 13], ["vodka", 1]], "game": [["1.0.3", 10], ["unknown", 3]], "more": {"game": 1, "native": 0, "trail": 0}})
    check("read: ... and when they differ", "läuft auf: mit CNF 13 von 14 (sonst 0 %); mit VODKA 1 von 14; Spiel 1.0.3 10 von 14 (sonst 0 %); Spielversion unbekannt 3 von 14; noch andere Spielversionen 1 von 14\n" in mixed, mixed)
    alone = "\n".join(reader.Overview(reader.checked(packed({**good, "faults": good["faults"][:1]}), ID), root).lines())
    check("read: with nothing to compare, what is frequent and not ordinary", "13 von 14 im Auto\n" in alone and "14 von 14 bei Nacht" in alone and "außerhalb einer Mission;" not in alone.split("Beispiele")[0], alone)
    for folder in ("mods-builtin/scripts/pet", "menu"):
        (root / folder).mkdir(parents=True, exist_ok=True)
    (root / "mods-builtin/scripts/pet/manifest.ini").write_text("x", encoding="utf-8")
    (root / "menu/fault_steps.h").write_text('{"garage"}, {"mod-on"}', encoding="utf-8")
    text = "\n".join(reader.Overview(reader.checked(packed(good), ID), root).lines())
    check("read: a word this source does not know is marked", "taxi? 13 von 14" in text and "pet 14 von 14" in text and "enter-car? 14" in text and "garage 14" in text and "mod-on:taxi? 14" in text, text)

    def changed(way, value):
        """GOOD with the value at WAY, a path like "faults.0.samples.0.native", changed; without it when VALUE is None."""
        new = at = copy.deepcopy(good)
        *front, last = [int(p) if p.isdigit() else p for p in way.split("/")]
        for p in front:
            at = at[p]
        if value is None:
            del at[last]
        else:
            at[last] = value
        return new

    f, n, one = "faults/0/", "faults/0/numbers/", "faults/0/samples/0/"
    for way, *values in (("ok", False, 1, None), ("version", "1.2.4", None), ("opened", "x", -1, 1.5, None), ("rest", -1, True, None), ("extra", 1), ("faults", {}, [1], [good["faults"][0]] * 2, [{**good["faults"][2], "code": f"w{i}"} for i in range(2001)]),
                         (f + "kind", "Crash", "x", ["crash"], None), (f + "code", "nil", "\x1b[2J", None), (f + "at", "C:/x", "../x", "menu+1\n", None), (f + "requests", 0, 2, "14", True, None), (f + "times", 13, 14 * 999 + 1, None), (f + "note", "x"),
                         ("faults/2/times", 2), ("faults/2/samples", []), (n + "on", [["car", 14], ["foot", 1]], [["car", 15]], [["train", 14]], [["car", 7], ["car", 7]], [["car", 13.0], ["foot", 1]], "car", None), (n + "native", [["None", 14]], [["none", 13]]),
                         (n + "mods", [["Pet", 1]], [["pet", 0]], [["<b>", 1]], [[f"m{i}", 1] for i in range(201)]), (n + "trail", [["row", 1]], [["row:xyz", 1]], [["garage", 15]]), (n + "more", {"native": 0, "trail": 0}, {"game": 0, "native": 0, "trail": 15}, {"game": 1, "native": 0, "trail": 0}),
                         (n + "game", [["1.0.2.1", 13]], [["1..2", 14]], [["1" * 21, 14]], [["1.0\n", 14]], [[f"1.{i}", 1] for i in range(14)], None), (n + "layer", [["larp", 14]], [["vodka", 13]], [], None), (n + "extra", []), (n + "played", [["unknown", 14]]),
                         (f + "samples", {}, [good["faults"][0]["samples"][0]] * 15), (one + "stack", ["menu"], ["menu+1"] * 13, None), (one + "trail", [["garage", "1h"]], [["garage", "5s"], ["pause", "long"]], [["garage"]]), (one + "mods", ["taxi", "pet"], ["pet", "pet"]),
                         (one + "native", "x"), (one + "thread", "x", None), (one + "state/on", "home", 1, None), (one + "state/extra", "x"), (one + "once", "x")):
        for value in values:
            check(f"read: refused: {way} = {str(value)[:60]}", refused(changed(way, value)) not in ("",), "it was taken")
    raw = packed(good)
    for what, data in (("empty", b""), ("cut off", raw[:-5]), ("two of them", raw + raw), ("a field twice", raw.replace(b'"rest":0', b'"rest":0,"rest":0')), ("an escape", raw.replace(b'"pet"', b'"p\\u0065t"', 1)), ("beyond ASCII", raw.replace(b"pet", "p\u202et".encode(), 1)),
                       ("a sign for the terminal", raw.replace(b"pet", b"p\x1b[2Jt", 1)), ("1e3", raw.replace(b'"rest":0', b'"rest":1e3')), ("NaN", raw.replace(b'"rest":0', b'"rest":NaN')), ("a number of 5,000 digits", raw.replace(b'"rest":0', b'"rest":1' + b"0" * 5000)),
                       ("brackets 100,000 deep", b"[" * 100000), ("a page", b"<html>"), ("longer than the server can say", b" " * (reader.ANSWER_MOST + 1))):
        check("read: refused: " + what, refused(data), "it was taken")

    code, out = run(script, ROOT, ID, "--to", str(ROOT / "out-of-place"))
    check("read: never into the source", code and "outside" in out and not (ROOT / "out-of-place").exists(), out)
    page = script.read_text(encoding="utf-8")
    check("read: the secret comes from the environment or is asked for, and is no argument", run(script, root)[0] and "READ_SECRET is not set" in run(script, root)[1] and "secret" not in " ".join(re.findall(r"add_argument\((.*)", page)).lower())
    check("read: only a version is asked for", "that is no version" in run(script, root, "1.0/../x", READ_SECRET="x" * 32)[1])
    if node:
        sample_of = subprocess.run([node, str(SERVER / "sample_report.mjs"), ID], capture_output=True, text=True, encoding="utf-8")
        with serving({ID: {"opened": say(NOW - SECOND)}}) as port:
            told = []
            for report in json.loads(sample_of.stdout):
                request = urllib.request.Request(f"http://127.0.0.1:{port}/v1/faults", json.dumps(report).encode(), {"Content-Type": "application/json", "X-Vinco-Version": ID})
                with urllib.request.urlopen(request, timeout=15) as answer:
                    told.append(answer.status)
            code, out = run(script, root, "--local", port, READ_SECRET=secret)
            check("read: the numbers of the real server program", told == [201] * 5 and code == 0 and "in 4 Sendungen, zusammen 4-mal" in out and "3 von 4 im Auto" in out and "alle mit VODKA; nur Spiel 1.0.2.1" in out and "1x Hänger ab 500 ms bei hook+10" in out and secret not in out, out)
            code, out = run(script, root, ID, "--json", "--local", port, READ_SECRET=secret)
            check("read: ... as JSON", code == 0 and json.loads(out)["faults"][0]["requests"] == 4 and json.loads(out)["rows"] == {}, out[:300])
            code, out = run(script, root, ID, "--to", str(tmp / "box"), "--local", port, READ_SECRET=secret)
            check("read: ... as files", code == 0 and sorted(x.name for x in (tmp / "box").iterdir()) == [f"faults-{ID}.json", f"faults-{ID}.txt"], out)
            code, out = run(script, root, ID, "--local", port, READ_SECRET="wrong")
            check("read: a wrong secret", code and "401" in out, out)
    limits, count = (SERVER / "reports.mjs").read_text(encoding="utf-8"), (SERVER / "counter.mjs").read_text(encoding="utf-8")
    check("the reader has the limits of the server", all(p in count for p in ("SHOWN_FROM = 3;", "faults: 2000,", "samples: 20,", "{ game: 10, native: 50, trail: 300 }", "bytes: 32e6", "KEEP = 180 * 86400;")) and (reader.SHOWN_FROM, reader.FAULTS_MOST, reader.SAMPLES_MOST, reader.VALUES_MOST, reader.KEEP.days) == (3, 2000, 20, {"game": 10, "native": 50, "trail": 300}, 180))
    text = (ROOT / "menu/test_reports.h").read_text(encoding="utf-8")
    check("32 KB for a request on both sides", bool(re.search(r"kBodyMost = 32u << 10;", text)) and "body: 32 * 1024," in limits)
    check("500 a day, in the server and in what the player reads", "DAILY = 500;" in count and bool(re.search(r"\b500\b", (ROOT / "menu/launch_reports.h").read_text(encoding="utf-8"))))
    run_h = (ROOT / "menu/test_reports_run.h").read_text(encoding="utf-8")
    check("the menu speaks the server's way: /v1/faults with JSON, and nothing of the logs is left", "/v1/faults" in run_h and "application/json" in run_h and not any(w in run_h for w in ("/v1/reports", "application/gzip", "X-Vinco-Hash", 'L"DELETE"')))

    # ---- the one mail address of the project
    mail = "info.vinco@" + "gmx.de"
    for name, wrong in (("menu/launch_reports.h", False), ("server/test-reports/README.md", False), ("server/test-reports/OPERATING.md", False), ("menu/menu.cpp", True), ("README.md", True)):
        page = tmp / "mail" / name
        page.parent.mkdir(parents=True, exist_ok=True)
        page.write_text(f"write to {mail}\n", encoding="utf-8")
        check(f"privacy: the project's address in {name}", bool(gate.check_privacy(tmp / "mail", [name])) == wrong)
        page.write_text(f"write to other.{mail}\n", encoding="utf-8")
        check(f"privacy: another one in {name}", bool(gate.check_privacy(tmp / "mail", [name])))

for line in bad:
    print("FAIL", line)
print(f"report_tools_test: {'FAIL' if bad else 'PASS'} ({done} checks, {len(bad)} faults)")
sys.exit(1 if bad else 0)
