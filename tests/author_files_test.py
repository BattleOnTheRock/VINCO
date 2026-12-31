"""What authors of mods read, held against the real Lua host: examples/vinco-api.lua, docs/lua-api.md, docs/MODS.md, modtest.

    python -I tests/author_files_test.py <modtest.exe> <work folder>

  editor file   a mod calls the functions in modtest, each as the page allows it. What it gives has to fit the types of the editor file,
                and so has what comes back, value by value; no function is left out. Calls the host refuses must not fit
  the page      the lengths it names are those of the code; the number of a key stands in quotes
                no first key of a mod is one the menu refuses, and a mistake that ends a mod is on the page
  languages     tools/lang_coverage.py sees what the Lua host (menu/lua) says to the player; tests/lang_test.py asks for its translations
  modtest       a mod name nobody has is a FAIL, and so is a folder without a mod; nothing of an earlier run counts, and a folder that is not
                its own is left alone
"""
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import lang_coverage as cov  # noqa: E402

# good(name, ...): the host takes it and the types have to. bad(name, ...): the host refuses it (or knows nothing of it) and so must the types.
CALLS = r"""
local page, other = vh.page("P"), vh.page("Q")
local function kind(v)
  local t = math.type(v) or type(v)
  if t == "userdata" then return tostring(v):find("^vh%.page") and "vinco.Page" or "vinco.Entity" end
  if t == "string" then return "string=" .. v:gsub("[%c|]", " ") end
  if t ~= "table" then return t end
  if v[1] ~= nil then return "list:" .. kind(v[1]) end
  return v.x and v.y and v.z and "vinco.Vector" or "table"
end
local function kinds(...)
  local out = {}
  for i = 1, select("#", ...) do out[i] = kind((select(i, ...))) end
  return table.concat(out, "|")
end
local function look(name)
  if name:find("^page:") then return function(...) return page[name:sub(6)](page, ...) end end
  local at = vh
  for part in name:gmatch("[^.]+") do at = at[part] end
  return at
end
local function good(name, ...)
  local got = table.pack(look(name)(...))
  vh.log("@@", "good", name, kinds(...), kinds(table.unpack(got, 1, got.n)))
  return table.unpack(got, 1, got.n)
end
local function bad(name, ...)
  local ok, why = pcall(look(name), ...)
  vh.log("@@", "bad", name, kinds(...), tostring(ok and why ~= nil))
end
local function f() end
local ped, at = vh.native("PLAYER::PLAYER_PED_ID"), {x = 1, y = 2, z = 3}

good("version") good("has", "store.get") good("log", 1, "a") good("notify", 5) good("notify", "a") good("translate", "a") good("on_stop", f) good("on_talk", f) good("on_talk", nil)
good("on_frame", f) good("cancel", good("after", 0, f)) good("every", 5, f) good("cancel_all") good("ticks") good("clock") good("paused") good("off", good("on", "*", f)) good("emit", "a", {1})
good("native", "PLAYER::PLAYER_PED_ID") good("joaat", "a")
local car = good("spawn_vehicle", 5, at, 1.5)
local someone, thing = good("spawn_ped", 5, at), good("spawn_object", 5, at)
good("model_key", car) good("model_key", nil) good("model_name", 5) good("model_name", nil) good("find_model", "a")
good("add_part", car, good("vehicle_parts", car)[1]) good("remove_part", car, (vh.vehicle_parts(car))[2]) good("session")
good("give_weapon", ped, "weapon_pistol") good("give_weapon", ped, 123) good("hands_up", ped, -1, someone) good("hands_up", ped) good("go_limp", ped, 500) good("go_limp", ped, 500, 900, "script") good("anim_play", ped, "a", "b") good("anim_play", ped, "a", "b", 500, 0, 4)
good("page", "R") good("page:action", "a", f) good("page:help", "a") good("page:toggle", "a", nil, f) good("page:choice", "a", {"x", "y"}, 2, f) good("page:slider", "a", 0, 1, 0.5, 0.5, f, "m")
good("page:set", good("page:toggle", "b", true), false) good("page:set", good("page:slider", "b", 0, 9, 1), 4)
good("page:section", "a") good("page:info", "a") good("page:status", "a", f) good("page:link", "a", other)
good("page:key", "a", "a", "F7", f) good("page:key", "b", "b", nil, f) good("page:key", "c", "c", "0x5B", f)
good("page:settings", {{id = "s", label = "S"}}, f) good("page:clear") good("page:title", "a") good("page:open") good("back") good("open_page", "") good("open_wardrobe") good("ask_text", "a", nil, f)
good("row", "a", "b", true) good("row", "a", "b") good("row", "a", "b", 2) good("row_state", "a", "b") good("widget_look", "all", {size = 100}) good("widget_look", "all")
good("shown", "speed") good("shown", "belt", true)
good("hotkey", "F8", f) good("hotkey", "F8", nil) good("hotkey", "0x5B", f) good("key_code", "0x5B") good("key_code", "a key") good("key_down", "A") good("key_down", 0x5B)
good("write_file", "a.txt", "a") good("read_file", "a.txt") good("read_file", "b.txt") good("json.encode", {1}) good("json.decode", "[1]") good("json.decode", "{")
good("store.set", "a", 1) good("store.get", "a") good("store.get", "b", "c") good("store.get", 5) good("store.keys") good("store.delete", "a") good("store.clear") good("save_state")
good("note", "a") good("note", {text = "a"}) good("task_line", "a", {left = "a"}) good("task_line", 5) good("note_close", good("prompt", {text = "a", at = at, on_use = f})) good("note_close", nil)
good("talk", {text = "a"}) good("call", {text = "a"}) good("decide", {title = "a"}) good("note_keys") good("guide", {"a"}, "b")
good("hud.hint", "a", "b", 1.5) good("hud.tip", "a") good("hud.toast", "a", 2) good("hud.clear", 1) good("meter", "a", "b", 0.5, "food") good("meter", "a") good("dim", 0.5, 100, "a")
good("phone_app", {id = "a", view = f}) good("phone_badge", "a", 1) good("phone_open", "a", "") good("phone_remove", "a") good("phone_call", {name = "a", options = {"b"}})
good("game_screens") good("screen", {id = "a", view = f}) good("screen_open", "a", "") good("screen_open", "b") good("screen_refresh", "a") good("screen_close", "a")
good("throw", car, 1, 2, 3) good("delete", car) good("release", thing) good("take_back", thing) good("adopt", ped) good("aimed_entity", 100) good("nearby_people", 60.5, 10) good("nearby_vehicles")
good("ask_object", 5, at) good("asked_object", 1) good("ray", at, at) good("ray", at, at, {ignore = car, what = "world+things"}) good("model_size", 123) good("water_at", at) good("hold_camera", {x = 1, y = 2, z = 3, reach = 15, turn = false}, 400) good("hold_camera", nil)
good("play_camera", {points = {{x = 1, y = 2, z = 3}, {x = 2, y = 2, z = 3, ms = 1500, world = 0.5}}, quiet = true, bars = 2.39}, 400) good("play_camera", true) good("play_camera", nil) good("camera_path", {points = {{x = 1, y = 2, z = 3}, {x = 2, y = 2, z = 3}}}, 80)
good("road_near", at) good("street", at) good("gps_route", 100, 8) good("doors_near", 1, 2, 3) good("door_lock", 5, nil) good("places_near", 1, 2, 3) good("place_open", 5, true)
good("hazard_lights", car) good("hazard_lights", car, false) good("horn", car) good("horn", car, "twice") bad("horn", car, "loud")
good("car_mine", car, "a") good("car_picture", "a") good("face_picture", "lucia") good("face_picture", "jason", "take") bad("face_picture") bad("face_picture", {}) bad("car_mine", car, {}) bad("car_picture")
good("paint_colour", 5) bad("paint_colour", "red")
good("weapon", ped) good("hit_bone", ped) good("wears", ped) good("outfit", ped) good("wear_uniform", "police") good("wear_own") good("story_person", ped) good("say", ped, "greet") good("say", ped, 123, 1) good("speaking", ped) good("last_line", ped)
good("hush", ped) good("lines") good("cash") good("bank") good("cash_add", 5) good("cash_take", 5) good("bank_add", 5) good("bank_take", 5, "Rent") good("ledger") good("ledger", {since = 1, to = 2.5, from = "a", pot = "cash", who = "jason", max = 0}) good("ledger_note", "tied", 5, "Bail") good("give_item", 123, 1) good("take_item", 123)
good("goods", "food") good("carried") good("weather") good("weather_name", 123) good("mission") good("units") good("scene") good("speedometer_cruise")
local mark = good("marker_add", at, "objective")
good("marker_add_for", ped) good("marker_move", mark, at) good("marker_name", mark, "a") good("marker_name", mark, 123) good("marker_sprite", mark, "a") good("marker_sprite", mark, 123)
good("marker_colour", mark, "red") good("marker_colour", mark, 123) good("marker_colour", mark, nil) good("marker_scale", mark, 1.5) good("marker_remove", mark)
good("world_to_screen", 1, 2, 3) good("draw_over", 1, 2, 3) good("draw_over") good("draw_as", "warning") good("draw_rect", 0, 0, 0.5, 0.5, 0xFF) good("draw_text", 5, 0, 0, 0.1, 0xFF, 1) good("draw_icon", "pin", 0, 0, 0.1, 0xFF, 0) good("draw_mark", 0, 0, 0.1, 5, 0xFF)
good("draw_arrow", 0, 0, 0.1, 5) good("draw_arrow3d", 1, 2, 3, 4, {size = 1}) good("hold_lights", {{x = 1, y = 2, z = 3, r = 255}}, 400) good("map_places", "a", {{name = "A", x = 1, y = 2}}) good("map_places", "a", nil)
good("api") good("allowed", "cash") good("page:toggle", "np", true) good("page:no_profile") good("settings", {title = "S", {id = "s1", label = "S1", default = true}}) good("bundle", {title = "B", {id = "one", name = "One"}})

bad("weather_name", "RAIN") bad("give_item", "weapon_pistol", 1) bad("take_item", "weapon_pistol") bad("hotkey", 0x5B, f) bad("key_code", 0x5B) bad("page:key", "d", "d", 0x5B, f) bad("cancel", "a") bad("off", "a") bad("hud.clear", "a")
bad("marker_remove", "a") bad("marker_colour", mark, {}) bad("marker_name", mark, nil) bad("after", 1.5, f) bad("after", "a", f) bad("cash_add", 1.5) bad("ledger", 5) bad("ledger_note", "cash", 5) bad("ledger_note", "tied", 0.5) bad("say", ped, {}) bad("page:set", "a", 1)
bad("add_part", car, {}) bad("nearby_people", 60, 2.5) bad("aimed_entity", 0.5) bad("phone_badge", "a", 0.5) bad("screen", "a") bad("screen_open", {}) bad("model_key", 5) bad("notify", {}) bad("row", "a", "b", "on") bad("door_lock", "a", true)
"""
NOT_CALLED = {"vh.wait", "vh.game_time"}  # only in a timer; an error without the game
faults = []


def check(what, wrong):
    print(f"{'FAIL' if wrong else 'pass'}  {what}" + "".join(f"\n      {one}" for one in wrong))
    faults.extend(wrong)


def split(text, at):
    parts, depth, begin = [], 0, 0
    for i, c in enumerate(text):
        depth += (c in "{(<") - (c in "})>")
        if c == at and not depth:
            parts.append(text[begin:i])
            begin = i + 1
    return [*parts, text[begin:]]


def fits(value, kind):
    """Whether a value of Lua, as kind() of the mod calls it, is of a type of the language server."""
    if kind.endswith("?"):
        return value == "nil" or fits(value, kind[:-1])
    if len(split(kind, "|")) > 1:
        return any(fits(value, one) for one in split(kind, "|"))
    word = value.split("=")[0].split(":")[0]
    if kind.startswith('"'):
        return value == "string=" + kind.strip('"')
    if kind.endswith("[]"):
        return value == "table" or word == "list" and fits(value[5:], kind[:-2])
    if kind in ("vinco.Settings", "vinco.Bundle", "vinco.LedgerQuestion", "vinco.Sums"):  # keys, or keys and a list in one
        return word in ("table", "list")
    if kind.startswith(("table", "{")):
        return word in ("table", "list") or value == "vinco.Vector" and kind.startswith("{x: number, y: number, z: number")  # kind() calls every table with x, y, z so
    return kind == "any" or {"integer": "integer number", "float": "number", "boolean": "boolean true", "table": "vinco.Setting vinco.Place vinco.Ride vinco.RayOptions", "vinco.Vector": "vinco.Vector vinco.Light vinco.Camera"}.get(word, word).split().count(kind) > 0 or word == "function" and kind.startswith("fun(")


def functions(text):
    """name -> ([type of each argument], [type of each answer]); the last type of "..." counts for all behind it"""
    out, given, back = {}, [], []
    for line in text.splitlines():
        if m := re.match(r"---@param (\S+?)(\??) (fun\(.*?\)|\{.*?\}\S*|\S+)$", line):
            given.append((m[1], m[3] + ("|nil" if m[2] else "")))
        elif m := re.match(r'---@return (\{.*?\}\S*|table<.*?>|\S+)(?: #|$)', line):
            back.append(m[1])
        elif m := re.match(r"function ([\w.:]+)\((.*)\) end$", line):
            if [n for n, _ in given] != [n for n in m[2].split(", ") if n]:
                faults.append(f"{m[1]}: the names of its arguments are not those of its @param lines")
            out[m[1]], given, back = (given, back), [], []
    return out


def accepts(given, values):
    kinds = [k for _, k in given]
    if given and given[-1][0] == "...":
        kinds += [kinds[-1]] * len(values)
    return len(values) <= len(kinds) and all(fits(v, k) for v, k in zip([*values, *["nil"] * (len(kinds) - len(values))], kinds) if k != "any")


def run(modtest, folder, work, *more):
    done = subprocess.run([str(modtest), str(folder), str(work), *more], capture_output=True, encoding="utf-8", errors="replace", timeout=120)
    return done.returncode, done.stdout


def editor_file(modtest, work):
    mod = work / "mods" / "answers"
    mod.mkdir(parents=True)
    (mod / "main.lua").write_text(CALLS, encoding="utf-8")
    (mod / "parts" / "one").mkdir(parents=True)  # for vh.bundle
    (mod / "parts" / "one" / "main.lua").write_text("local a = 1\n", encoding="utf-8")
    (mod / "parts" / "one" / "test.lua").write_text("T.noSweep = true\n", encoding="utf-8")
    (mod / "manifest.ini").write_text("permissions = natives, spawn, cash, files, menu\n", encoding="utf-8")
    (mod / "test.lua").write_text('T.noSweep = true\nT.case("a", function() T.pass("a", "") end)\n', encoding="utf-8")
    said = run(modtest, work / "mods", work / "run", "answers", "-v")[1]
    calls = [line.split("@@\t", 1)[1].split("\t") for line in said.splitlines() if "@@\t" in line]
    check("the mod with the calls runs to its end", [line for line in said.splitlines() if "turned off" in line or "does not start" in line] or [] if calls else [said[-600:]])
    known, wrong, called = functions((ROOT / "examples/vinco-api.lua").read_text(encoding="utf-8")), [], set()
    for what, name, given, back in calls:
        full = name if name.startswith("page:") else "vh." + name
        arguments, answers = known[full]
        values, got = ([v for v in split_values(text)] for text in (given, back))
        called.add(full)
        if what == "bad":
            if back != "false":
                wrong.append(f"{full}({given}): the host takes it, so it is no example of a mistake")
            elif accepts(arguments, values):
                wrong.append(f"{full}({given}) ends the mod, and the types allow it: {arguments}")
            continue
        if not accepts(arguments, values):
            wrong.append(f"{full}({given}) is right, and the types do not allow it: {arguments}")
        if len(got) > len(answers):
            wrong.append(f"{full}({given}) gives {len(got)} values, the file names {len(answers)}: {back}")
        wrong += [f"{full}({given}): value {i} is {v}, the file says {k}" for i, (v, k) in enumerate(zip(got, answers), 1) if not fits(v, k)]
    check(f"the types of the editor file fit {len(calls)} calls in the host", wrong)
    check("every function was called", [f"{n}: add a call to tests/author_files_test.py" for n in sorted(known.keys() - called - NOT_CALLED)])


def split_values(text):
    return text.split("|") if text else []


def the_page():
    page = (ROOT / "docs/lua-api.md").read_text(encoding="utf-8")
    bare = re.findall(r'.{30}(?<!")\b0x5B\b(?!` without the quotes).{10}', page)
    check('the number of a key is a text: "0x5B"', bare or ([] if '"0x5B"' in page else ["it is not on the page"]))
    # Lengths: a row of the page's table for each function of the code that cuts or refuses a text.
    code = (ROOT / "menu/lua/api_panels.cpp").read_text(encoding="utf-8")
    table = {m[1]: m[2] for m in re.finditer(r"^\| ([^|]+?) \| ((?:`\w+` \d+(?: bytes)?(?:, |))+)\s*\|$", page, re.M)}
    wrong = []
    for row, start in {"note": "int vhNote(", "line of a job": "int vhTaskLine(", "prompt": "int vhPrompt(", "question": "int askPanel(", "option": "void optionsField("}.items():
        body = code[code.index(start):]
        body = body[:body.index("\n}\n")]
        wanted = {}
        for key, most in re.findall(r'textField\(L, \w+, (decide \? "\w+" : "\w+"|"\w+"), (\d+)', body):
            for name in re.findall(r'"(\w+)"', key):
                wanted[name] = int(most)
        told = {k: int(v) for k, v in re.findall(r"`(\w+)` (\d+)", table.get(row, ""))}
        if not wanted or told != wanted:
            wrong.append(f"{row}: the page says {told}, the code {wanted}")
    meter = code[code.index("int vhMeter("):]
    most = set(re.findall(r"\.size\(\) > (\d+)", meter[:meter.index("\n}\n")]))
    on_page = re.search(r"^\| `vh\.meter\(.*$", page, re.M)[0]
    if len(most) != 1 or f"1 to {most.copy().pop()} bytes" not in on_page:
        wrong.append(f"vh.meter: the page does not name the {most} bytes of id and label")
    if (most_seconds := re.search(r'"seconds", 0\.f\), 0\.f, (\d+)\.f\)', code[code.index("int askPanel("):])[1]) != "120" or f"at most {most_seconds} seconds" not in page:
        wrong.append("the longest time of a question is not on the page")
    check("the lengths on the page are those of the code", wrong)
    mods = (ROOT / "docs/MODS.md").read_text(encoding="utf-8")
    own = mods[mods.index("\n## Writing your own"):].split("\n## ")[1]
    listed = (ROOT / "examples/README.md").read_text(encoding="utf-8")
    check("docs/MODS.md points to the list of the examples, and every one is in it", (["docs/MODS.md does not name examples/README.md"] if "examples/README.md" not in own else []) +
          [f"{d.parents[1].name} is not in examples/README.md" for d in sorted((ROOT / "examples").glob("*/mod/main.lua")) if f"]({d.parents[1].name}/README.md)" not in listed])


def names(modtest, work):
    wrong = []
    for what, folder, more, has in (("a name nobody has", ROOT / "examples", ["parkign"], ["parkign", "parking"]), ("no mod at all", work / "nothing", [], ["no mod"])):
        folder.mkdir(exist_ok=True)
        code, said = run(modtest, folder, work / "names", *more)
        shutil.rmtree(work / "names", ignore_errors=True)
        last = (said.splitlines() or [""])[-1]
        if code != 1 or not last.startswith("modtest: FAIL") or not all(w in last for w in has):
            wrong.append(f"{what}: exit code {code}, {last!r}")
    check("modtest: a mistyped name and an empty folder fail", wrong)


def first_keys():
    """The first key of a row of a mod is one the player could choose again: menu/keys_core.h (keptFrom) refuses F4, INSERT and F5 to F10."""
    refused = {"F4", "INSERT", *(f"F{n}" for n in range(5, 11))}
    code = (ROOT / "menu/keys_core.h").read_text(encoding="utf-8")
    wrong = [] if all(w in code for w in ("code == VK_F4", "code == VK_INSERT", "code >= VK_F5 && code <= VK_F10")) else ["menu/keys_core.h refuses other keys now: change this test and the page"]
    call = re.compile(r"""(?::key\([^,\n]+,[^,\n]+|vh\.hotkey\()\s*,?\s*["'](\w+)["']""")
    files = [ROOT / "docs/lua-api.md", ROOT / "docs/MODS.md", *(ROOT / "examples").rglob("*.lua"), *(ROOT / "mods-builtin/scripts").rglob("main.lua")]
    seen = [(f, m[1]) for f in files for m in call.finditer(f.read_text(encoding="utf-8"))]
    wrong += [f"{f.relative_to(ROOT).as_posix()}: {key}" for f, key in seen if key.upper() in refused]
    if not {"docs/lua-api.md", "examples/hello/mod/main.lua"} <= {f.relative_to(ROOT).as_posix() for f, _ in seen}:
        wrong.append("the first keys of the page and of examples/hello are not found any more")
    page = (ROOT / "docs/lua-api.md").read_text(encoding="utf-8")
    if not re.search(r"`F5` to `F10` belong to the game layer.*`F4`.*`INSERT`", page):
        wrong.append("docs/lua-api.md does not name the keys a mod leaves alone")
    check("no first key is one the menu refuses", wrong)


def mistakes(modtest, work):
    """Calls that end a mod, each with the words of the page that say so."""
    ends = {'vh.write_file("my list.txt", "x")': "A blank", 'vh.read_file("data/größe.txt")': "an umlaut", 'vh.read_file("a..b")': "two dots in a row", 'vh.read_file(".a")': "a dot at either end",
            'vh.read_file("nul.txt")': "such as `con` or `nul`", 'vh.write_file("data/x.txt", "x")': "never into a folder in it", 'vh.read_file("a/b/c/d/e.txt")': "up to three folders deep",
            'vh.read_file(("a"):rep(65))': "up to 64 characters long", 'vh.write_file("x.txt", ("x"):rep((4 << 20) + 1))': "at most 4 MiB",
            'vh.open_page("Settings")': "A title none of your pages has is an error"}
    fine = ['vh.write_file(("a"):rep(64), "x")', 'vh.read_file("a/b/c/d.txt")', 'vh.write_file("My-list_1.txt", "x")', 'vh.open_page("P")']
    mod = work / "mistakes" / "calls"
    mod.mkdir(parents=True)
    lines = "\n".join(f'vh.log("@@", {n}, (pcall(function() {call} end)))' for n, call in enumerate([*ends, *fine], 1))
    (mod / "main.lua").write_text(f'vh.page("P")\n{lines}\n', encoding="utf-8")
    (mod / "test.lua").write_text('T.case("a", function() T.pass("a", "") end)\n', encoding="utf-8")
    said = dict(re.findall(r"@@\t(\d+)\t(\w+)", run(modtest, work / "mistakes", work / "run", "-v")[1]))
    page = (ROOT / "docs/lua-api.md").read_text(encoding="utf-8")
    wrong = []
    for n, call in enumerate([*ends, *fine], 1):
        if said.get(str(n)) != ("true" if call in fine else "false"):
            wrong.append(f"{call}: ran through is {said.get(str(n))}")
        elif call in ends and ends[call] not in page:
            wrong.append(f"{call} ends the mod, and the page does not say {ends[call]!r}")
    check("mistakes with files and pages are on the page", wrong)


def work_folder(modtest, work):
    """The same work folder again and again, as the examples of docs/mod-tests.md do it."""
    mine, place = work / "mine", work / "again"
    (mine / "parking").mkdir(parents=True)
    (mine / "parking" / "main.lua").write_text("local a = 1\n", encoding="utf-8")
    (mine / ".git").mkdir()
    wrong = []

    def expect(what, code, words, *call):
        got, said = run(modtest, *call)
        if got != code or not all(w in said for w in words):
            wrong.append(f"{what}: exit code {got}, {said[-300:]!r}")

    expect("all examples", 0, ["PASS"], ROOT / "examples", place)
    expect("a mod of the run before", 1, ['no mod or part is called "hello". There are: parking'], mine, place, "hello")
    expect("a mod without a test, after one of the same name with a test", 1, ["parking: no test.lua"], mine, place)
    (work / "nothing here").mkdir()
    expect("a folder without a mod", 1, ["no mod in"], work / "nothing here", place)
    other = work / "somebody" / "scripts" / "their-mod"
    other.mkdir(parents=True)
    (other / "store.json").write_text('{"money": 5}', encoding="utf-8")
    expect("scripts of somebody else", 2, ["did not make"], mine, work / "somebody")
    if [f.name for f in (work / "somebody").rglob("*")] != ["scripts", "their-mod", "store.json"] or "5" not in (other / "store.json").read_text(encoding="utf-8"):
        wrong.append("the folder of somebody else was changed")
    expect("the work folder among the mods", 2, ["lies in the folder of the mods"], mine, mine / "work")
    expect("the mods in the work folder", 2, ["lies in the folder of the mods"], place / "scripts", place)
    with open(place / "modtest.txt", "r+b"):  # as another modtest has it
        expect("a work folder in use", 2, ["in use"], mine, place)
    check("modtest: a work folder used again, by somebody else, or at the same time", wrong)


def host_texts():
    # What is only for the log or for the author of a mod is not counted.
    snippet = """namespace lh { void waits(Host::Inside& in) { in.game.notify("Lua mod " + name + " has a new text"); say(in, mod, " stays off: it is for the log"); refuse(L, "the words are for the author"); }
        std::string tooOld() { return "it needs a newer game"; }
        int vhSing(lua_State* L) { log(L, "sings"); return refused(L, "nobody to sing"); } }"""
    reader = cov.Reader(False)
    reader.walk(cov.tree(cov.tokens(snippet, False)), [])
    counted = {t for _, path, _, key, op, found in reader.found if cov.kind_host(path, key, op, "host.cpp") == "host" for t in found}
    check("lang_coverage: what the host says to the player, and only that", [] if counted == {"Lua mod {} has a new text", "it needs a newer game", "nobody to sing"} else [str(sorted(counted))])
    # A piece of Lua in a raw string of the host: its rows, help and messages, not its errors and keys.
    snippet = """const char kPiece[] = R"(
local P, fault = ...
function P:more(d)
  if not d.id then fault(self, 'the id is a text', d) end
  self:action('Do it again', function() store('cfg.' .. d.id, 1) vh.notify(vh.mod.name .. ': done once more') end)
  self:help('Does all of it once more.')
end
)";"""
    counted = {(line, t) for line, path, arg, key, op, found in cov.lua_in_host(snippet) if cov.kind_host_lua(path, arg, key, op, "api_pages.cpp") == "host" for t in found}
    check("lang_coverage: Lua in a raw string of the host", [] if counted == {(5, "Do it again"), (5, "{}: done once more"), (6, "Does all of it once more.")} else [str(sorted(counted))])
    wanted = {"Lua mod {} turned off: {}", "Lua mod {} waits: {}", "Lua mod {} runs now", "{} is in use by another program", "main.lua is not there", "stopped: too much work in one go (a loop that never ends?)", "the page changed",
              "the mod {} uses it", "needs VINCO {} or newer (this is {})", "too many lines at once", "the row is not available", "calls any game function (vh.native)",
              "Back to the defaults", "{}: settings back to the defaults", "Puts the settings of this page back. Your keys, records and money stay."}  # these three: Lua in a raw string
    found = {t.text for t in cov.collect() if t.kind == "host"}
    check("lang_coverage reads menu/lua", [f"not found any more, HOST_REASONS in tools/lang_coverage.py: {t}" for t in sorted(wanted - found)])


def main():
    modtest, work = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve() / "author-files"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    sys.stdout.reconfigure(encoding="utf-8")
    editor_file(modtest, work)
    the_page()
    host_texts()
    names(modtest, work)
    work_folder(modtest, work)
    first_keys()
    mistakes(modtest, work)
    steps = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tests/first_mod_steps.py"), str(modtest), str(work)], capture_output=True, encoding="utf-8", errors="replace")
    check("docs/first-mod.md: who follows the steps has a mod that runs", steps.stdout.splitlines()[-12:] or [steps.stderr[-600:]] if steps.returncode else [])
    print(f"author_files_test: {f'FAIL ({len(faults)})' if faults else 'PASS'}")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
