// Lua scripts made for other loaders (menu/lua/foreign_*.cpp): Luau becomes Lua, the layers for VISE and ViceHook, what is refused and why.
// All scripts in here are ours, written for this test.
// old names on purpose, whole file: it names the loaders those mods were made for
#include <windows.h>

#include <chrono>
#include <memory>

#include "../menu/foreign_files.h"
#include "../menu/foreign_online.h"
#include "../menu/lua/foreign_luau.h"
#include "../menu/lua/inside.h"
#include "../menu/luanatives.h"
#include "support/check.h"
#include "support/fake_game.h"
#include "support/temp_folder.h"

using lh::foreign::callsOf;
using lh::foreign::luauToLua;
namespace {

struct Stage : vtest::ScriptedGame {
    struct Box { float x, y, w, h; uint32_t rgba; };
    struct Word { std::string text; float x, y, size; };
    std::vector<Box> boxes;
    std::vector<Word> words;
    std::vector<int> shapes;
    std::set<int> held;
    void drawRect(float x, float y, float w, float h, uint32_t rgba) override { boxes.push_back({x, y, w, h, rgba}); }
    void drawText(const std::string& t, float x, float y, float size, uint32_t, int) override { words.push_back({t, x, y, size}); }
    void drawPoly(const float*, int count, uint32_t) override { shapes.push_back(count); }
    bool windowSize(float* w, float* h) override { return *w = 1920, *h = 1080, true; }
    bool keyHeld(int code) override { return held.count(code) != 0; }
};

struct Rig {
    vtest::TempFolder folder{"vinco-foreign-lua"};
    Stage game;
    std::unique_ptr<lh::Host> host = std::make_unique<lh::Host>(game);
    int load() { return host->loadAll(folder.path().wstring()); }
    void tick(uint64_t ms = 10) { game.clock += ms, game.boxes.clear(), game.words.clear(), game.shapes.clear(), host->frame(); }
    lh::Mod* find(const std::string& name) {
        for (auto& m : host->mods()) if (m->folder == name) return m.get();
        return nullptr;
    }
    bool on(const std::string& name) { return find(name) && find(name)->on; }
    std::string error(const std::string& name) { return find(name) ? find(name)->error : "no such mod"; }
    size_t at(const std::string& name) {
        for (size_t i = 0; i < host->mods().size(); ++i) if (host->mods()[i]->folder == name) return i;
        return SIZE_MAX;
    }
    std::string last() const { return game.lines.empty() ? "" : game.lines.back(); }
};

// Runs a piece of Luau as a mod of its own and gives what it logged.
std::string says(const std::string& luau) {
    Rig r;
    r.folder.put("x.luau", luau);
    r.load();
    if (!r.on("x.luau")) return "off: " + r.error("x.luau");
    std::string out;
    for (const std::string& l : r.game.lines)
        if (const size_t at = l.find("x.luau: "); at != std::string::npos && l.find("no permissions line") == std::string::npos) out += (out.empty() ? "" : "|") + l.substr(at + 8);
    return out;
}
void luau() {
    const auto is = [](const char* what, const std::string& code, const std::string& wanted) {
        const std::string got = says(code);
        check(what, got == wanted, got);
    };
    is("types are dropped", "--!strict\ntype Row = { name: string, n: number? }\nexport type Many<T> = { [string]: T } | nil\nlocal function f(a: number, b: Row?, ...: any): (number, string)\n"
       " return a, (b :: any).name end\nlocal x: number, s = f(2, { name = \"r\", n = 1 })\nvise.log(`{x} {s}`)", "2 r");
    is("types of functions", "local cb: (a: number, string) -> (boolean, ...any) = function(a, b) return a > 1, b end\nlocal t: { (number) -> () } = {}\nlocal function g<T>(v: T): T return v end\n"
       "vise.log(tostring(cb(2, \"x\")) .. #t .. g(3))", "true03");
    is("+= and its kin, what is in front is looked up once", "local n = 0\nlocal t = { v = 1, s = \"a\" }\nlocal function own() n += 1 return t end\nt.v += 2 * 3\nt.v -= 1\nown().v *= 2\nown()[\"s\"] ..= \"b\"\n"
       "local d = 9\nd //= 2\nd ^= 2\nvise.log(t.v .. t.s .. n .. (d // 1 | 0))", "12ab216");
    is("... with the numbers they give", "local n = 0\nlocal t = { v = 1, s = \"a\" }\nlocal function own() n += 1 return t end\nt.v += 2 * 3\nt.v -= 1\nown().v *= 2\nown()[\"s\"] ..= \"b\"\nvise.log(t.v .. t.s .. n)", "12ab2");
    is("continue, also in front of a return and inside another loop", "local s = \"\"\nfor i = 1, 6 do\n if i % 2 == 0 then continue end\n local k = i\n for j = 1, 3 do if j == 2 then continue end s = s .. j end\n if k == 5 then break end\nend\n"
       "local i = 0\nwhile true do i += 1 if i < 4 then continue end break end\nrepeat i += 1 if i == 6 then continue end until i > 7\n"
       "local function f() for _, v in { 1, 2 } do if v == 1 then continue end return v end end\nvise.log(s .. \" \" .. i .. f())", "131313 82");
    is("a choice as a value", "local function k(n) return if n > 2 then \"big\" elseif n == 2 then \"two\" else \"small\" end\nvise.log(k(3) .. k(2) .. k(1) .. (if true then 1 else 2))", "bigtwosmall1");
    is("texts with values in them", "local t = { a = { \"}\" } }\nvise.log(`<{t.a[1]}> \\{no\\} \"{1 + 1}\" {if true then `in{\"n\"}er` else \"\"}`)", "<}> {no} \"2\" inner");
    is("numbers with _ and 0b, a name like goto", "local goto = 1_000\nvise.log(goto + 0b101 + 0xF)", "1020");
    is("a table is walked through without pairs", "local s = 0\nfor k, v in { 5, 6, x = 7 } do s += v end\nfor _, v in ipairs({ 1 }) do s += v end\nfor w in string.gmatch(\"a b\", \"%a\") do s += 1 end\nvise.log(s)", "21");
    is("what Luau brings along", "local t = string.split(\"a,b,c\", \",\")\nvise.log(#t .. t[3] .. math.clamp(9, 1, 5) .. math.round(2.5) .. table.find(t, \"b\") .. bit32.bxor(5, 1) .. bit32.lshift(1, 31))", "3c53242147483648");
    is("a word that only looks like Luau's", "local type_, continue = type, 5\ncontinue = 6\nlocal export = { type = 1 }\nvise.log(type(continue) .. export.type)", "number1");
    is("Lua as it is goes through as well", "local t = {}\nt.a, t.b = 1, 2\ngoto_ = 1\ndo local a <const> = 1 end", "off: VINCO cannot read this script: line 4: \"<\" is not expected here");
    is("continue in a repeat: the condition sees what was made before it", "local n, s = 0, \"\"\nrepeat\n n += 1\n local done = n >= 3\n if n == 1 then continue end\n s = s .. n\nuntil done or n > 9\nvise.log(n .. s)", "323");
    is("... and what it jumps over is refused, not read as something else", "local n = 0\nrepeat\n n += 1\n if n == 1 then continue end\n local done = n >= 3\nuntil done or n > 9\nvise.log(n)",
       "off: VINCO cannot read this script: line 6: the condition reads \"done\", and a continue jumps over the line that makes it");
    is("... a name of that kind elsewhere in the condition is none", "local n, t = 0, { done = 3 }\nrepeat\n n += 1\n if n == 1 then continue end\n local done = 1\nuntil n >= t.done\nvise.log(n)", "3");
    is("a choice as a value is one value", "local function two() return 1, 2 end\nlocal function none() end\nvise.log(select(\"#\", if true then two() else 0) .. #{ if false then 0 else two() } .. select(\"#\", if true then none() else 0))", "111");
    is("+= calls what stands in front of it once, also without brackets", "local n, t = 0, { v = 1, w = { x = 1 } }\nlocal function own(_) n += 1 return t end\nown{}.v += 1\nown\"a\".v += 1\nown[[b]].w.x += 1\nt[own{} and \"v\"] += 1\n"
       "vise.log(t.v .. t.w.x .. n)", "424");
    is("... and a table that makes its fields is asked once", "local n, w = 0, { x = 1 }\nlocal t = setmetatable({}, { __index = function() n += 1 return w end })\nt.w.x += 1\nt.w[\"x\"] += 1\nvise.log(w.x .. n)", "32");
    is("letters by their number, in both kinds of text", "vise.log(\"\\u{48}i\" .. `\\u{48}i {1}\\u{41}`)", "HiHi 1A");
    is("a whole number is written without .0", "local x, p = 10 / 2, { x = 1.0 }\nvise.log(x .. \" \" .. p.x + 1 .. `, {x} ` .. tostring(x) .. \" \" .. 1 / 4 .. -x ^ 2)\nlocal s = \"a\"\ns ..= x\np.x ..= x\nvise.log(s .. p.x)\n"
       "vise.log(x)\nvise.log(tostring(x == 5 and \"1\" .. x == \"15\"))", "5 2, 5 5 0.25-25|a515|5|true");
    std::string out, why;
    check("lines stay where they were", luauToLua("local a: {\n  b: number,\n} = 1\n--[[\n]] type X = {\n a: number }\nerror(a)", &out, &why) && std::count(out.begin(), out.end(), '\n') == 6, out);
    check("a fault names its line", !luauToLua("local a = 1\nlocal b = = 2", &out, &why) && why == "line 2: \"=\" is not expected here", why);
    std::string deep = "local a = ";
    for (int i = 0; i < 100000; ++i) deep += '(';
    check("a script that goes too deep is refused, not followed", !luauToLua(deep, &out, &why) && why == "line 1: it goes too deep", why);
    // A target in brackets is written twice in our words; one inside of another doubled each time (44 of them: 2^44 copies, the menu ended).
    std::string twice = "(a)";
    for (int i = 0; i < 44; ++i) twice = "(function() " + twice + " += 1 end)";
    const auto began = std::chrono::steady_clock::now();
    const bool refused = !luauToLua("local a = 1\n" + twice + " += 1", &out, &why);
    check("a target that doubles with every level is refused, with a reason and at once", refused && why.find("too long") != std::string::npos && std::chrono::steady_clock::now() - began < std::chrono::seconds(2), why);
    check("three levels of it are nothing", luauToLua("local a = 1\n(function() (function() (a) += 1 end) += 1 end) += 1", &out, &why) || why.find("too long") == std::string::npos, why);
    std::string texts = "local a = ";
    for (int i = 0; i < 3000; ++i) texts += "`{";
    luauToLua(texts, &out, &why);
    for (const char* bad : {"`{", "`a", "\"a", "--[[", "[[", "local a: {", "local a: (", "f(", "x.y +=", "function", "if a then else elseif", "for a in", "return return", "\\", "local \xC3\xA9 = 1"})
        check(std::string("cut off or wrong: refused with a reason: ") + bad, (!luauToLua(bad, &out, &why) && !why.empty()) || std::string(bad) == "--[[", out);
    // Pieces of a script in any order: it comes back, whatever it says.
    const std::string whole = "type A = {b: (number) -> string}\nlocal function f<T>(a: T, ...): {T} for i = 1, 2 do if i then continue end x[i] += `a{i}b` end return if a then b else c end";
    int good = 0;
    for (size_t i = 0; i < whole.size(); ++i)
        for (size_t k = i; k < whole.size(); k += 3) good += luauToLua(whole.substr(0, i) + whole.substr(k), &out, &why);
    check("a script with any piece cut out of it: read to the end", good > 0);
    check("names that are called, without those that are looked for first",
          callsOf("vise.log('x') if vise.ui then vise.ui.text('a') end pcall(vise.audio.play, 'x') -- vise.no()\nx.vise.none() vise.native.call('a') vise.log()", "vise") ==
              std::vector<std::string>{"vise.log", "vise.native.call"});
}

// 1 MB of the worst, and 4 for the look at a file: these once took time by the square of the length, on the game's script thread and before the player was asked.
void large() {
    const auto quick = [](const char* what, const auto& work) {
        const auto began = std::chrono::steady_clock::now();
        const bool good = work();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count();
        check(what, good && ms < 2000, std::string(good ? "" : "a wrong answer, ") + std::to_string(ms) + " ms");
    };
    // The rule itself, by hand: every name that is called, once and in order, without those that are looked at or stand below one that is.
    size_t wrong = 0, dice = 7;
    for (int round = 0; round < 400; ++round) {
        std::string code;
        std::vector<std::string> called, looked, want;
        for (int i = 0; i < 12; ++i) {
            const auto roll = [&dice](size_t most) { return (dice = (dice * 1103515245 + 12345) & 0x7FFFFFFF) / 65536 % most; };
            static const char* const steps[] = {".a", ".ab", ".b", ".abc"};
            std::string name = "vise";
            for (size_t n = 1 + roll(3); n; --n) name += steps[roll(4)];
            const bool call = roll(4) != 0;
            code += call ? name + (roll(2) ? "()\n" : "{}\n") : "x = " + name + "\n", (call ? called : looked).push_back(name);
        }
        for (const std::string& name : called) {
            const bool seen = std::any_of(looked.begin(), looked.end(), [&](const std::string& l) { return name == l || !name.compare(0, l.size() + 1, l + "."); });
            if (!seen && std::find(want.begin(), want.end(), name) == want.end()) want.push_back(name);
        }
        wrong += callsOf(code, "vise") != want;
    }
    check("the names a script calls, 400 scripts by chance", !wrong, std::to_string(wrong) + " wrong");
    constexpr size_t kMost = 1u << 20;
    std::string names = "if vise.a77.b then end\n", line = "-- ", chain = "vise";
    size_t count = 0;
    while (names.size() < kMost - 40) names += "vise.a" + std::to_string(count++) + ".b()\n";
    while (line.size() < 4 * kMost - 40) line += "vise. ";
    while (chain.size() < kMost / 2 - 40) chain += ".a";
    quick("a large script: the names it calls", [&] {
        const auto calls = callsOf(names, "vise");
        return calls.size() == count - 1 && calls.front() == "vise.a0.b" && calls[77] == "vise.a78.b";
    });
    quick("... one very long name, only looked at a step above", [&] { return callsOf(chain + "() x = " + chain.substr(0, chain.size() - 2), "vise").empty(); });
    quick("... one comment that names vise again and again", [&] { return vhforeign::lookAtScript(line, "x.lua").maker == vhforeign::Maker::luaScript; });
    quick("... and the word behind it", [&] { return vhforeign::lookAtScript(line + "\nvise.log()", "x.lua").maker == vhforeign::Maker::viseScript; });
}

constexpr uint64_t kMe = 0x6471F11FF69D8A77ull;  // PLAYER::PLAYER_PED_ID

void vise() {
    Rig r;
    r.game.answers[kMe] = {0x1234, 0x35};
    const uint64_t coords = lh::nativeNamed("ENTITY::GET_ENTITY_COORDS")->id;
    float at[4] = {1.5f, 2.5f, 3.5f, 0};
    std::vector<uint64_t> cells(2);
    memcpy(cells.data(), at, 16);
    r.game.answers[coords] = cells;
    r.folder.put("tour.luau",
                 "--!strict\nlocal n = 0\nlocal ok, why = pcall(vise.native.call, \"PLAYER::PLAYER_PED_ID\", \"->h\")\nvise.log(tostring(ok))\n"
                 "vise.on_tick(function(dt: number)\n  while true do\n    n += 1\n    vise.log(`round {n}`)\n    WAIT(100)\n  end\nend)\n"
                 "vise.on_tick(function()\n  if vise.input.just_pressed(\"F6\") then\n    local me = vise.native.call(\"PLAYER::PLAYER_PED_ID\", \"->h\")\n"
                 "    local x, y, z = vise.native.call(\"ENTITY::GET_ENTITY_COORDS\", \"h,b->v3\", me, true)\n"
                 "    vise.log(string.format(\"at %.1f %.1f %.1f %s\", x, y, z, tostring(vise.native.handle_valid(me))))\n"
                 "    vise.storage.set(\"x\", x)\n    vise.events.emit(\"tour:here\", { x = x })\n  end\nend)\n"
                 "vise.events.on(\"tour:here\", function(p) vise.log(\"heard \" .. p.x) end)\n"
                 "vise.timer.after(50, function() vise.log(\"after\") end)\n"
                 "vise.ui.on_hud(function()\n  local w, h = vise.ui.viewport_size()\n  vise.ui.draw_rect(w / 2, 0, 192, 108, 1, 0, 0, 0.5)\n  vise.ui.draw_text(0, h / 2, \"hello\", 1, 1, 1, 1)\n"
                 "  vise.ui.draw_line(0, 0, 100, 100, 1, 1, 1, 1, 2)\nend)\nvise.on_unload(function(why) vise.log(\"bye \" .. why) end)\n");
    r.load();
    check("a script for VISE runs", r.on("tour.luau"), r.error("tour.luau"));
    check("... natives are refused while it starts, as there", r.game.wasLogged("tour.luau: false"));
    r.tick();
    check("its tick function begins at once", r.game.wasLogged("round 1") && !r.game.wasLogged("round 2"));
    r.tick(50), r.tick(30);
    check("WAIT holds it as long as it said", !r.game.wasLogged("round 2") && r.game.wasLogged("after"));
    r.tick(30);
    check("... and it goes on where it was", r.game.wasLogged("round 2"));
    check("its picture is drawn in parts of the window", r.game.boxes.size() == 1 && std::fabs(r.game.boxes[0].x - 0.5f) < 1e-4f && std::fabs(r.game.boxes[0].w - 0.1f) < 1e-4f && r.game.boxes[0].rgba == 0xFF000080u);
    check("... its text and its line", r.game.words.size() == 1 && r.game.words[0].text == "hello" && r.game.shapes == std::vector<int>{4});
    r.game.held.insert(0x75), r.tick(), r.tick();
    check("a key counts once for a press", r.game.countIn(r.game.lines, "at 1.5 2.5 3.5 true") == 1);
    check("... an event comes back to it", r.game.wasLogged("heard 1.5"));
    r.host->setOn(r.at("tour.luau"), false);
    check("switched off: its end is told", r.game.wasLogged("bye removed") && !r.on("tour.luau"));
    check("what it keeps lies apart from the player's files", r.folder.read(".foreign/tour.luau/store.json").find("1.5") != std::string::npos);
    r.host->setOn(r.at("tour.luau"), true);
    check("switched on again: it runs", r.on("tour.luau"));

    // What is wrong with one ends that one.
    Rig b;
    b.folder.put("good.lua", "vise.on_tick(function() vise.log(\"good goes on\") end)");
    b.folder.put("bad.luau", "vise.on_tick(function()\n\n local t: any = nil\n vise.log(t.x)\nend)");
    b.folder.put("menu.luau", "vise.ui.on_menu(function() if vise.ui.button(\"x\") then end end)\nvise.gameui.notice(\"a\")");
    b.folder.put("asks.luau", "if vise.gameui then vise.gameui.notice(\"a\") end\nvise.log(\"asked first\")");
    b.folder.put("broken.luau", "local a = {\n");
    b.folder.put("loop.luau", "vise.on_tick(function() while true do end end)");
    b.folder.put("online.luau", "vise.on_tick(function() vise.native.call(\"NETWORK::NETWORK_REQUEST_CONTROL_OF_NETWORK_ID\", \"h->\", nil) end)");
    b.folder.put("cells.luau", "vise.on_tick(function() vise.native.call(\"ENTITY::GET_ENTITY_COORDS\", \"h->v3\", nil) end)");
    b.folder.put("other.lua", "print(1)"), b.folder.put("bytes.lua", std::string("\x1bLua\0vise.log()", 15));
    b.folder.put("uses.luau", "local lib = require(\"tools.words\")\nlocal again = require(\"tools.words\")\nvise.log(lib.word(\"m\") .. tostring(lib == again))");
    b.folder.put("lib/tools/words.luau", "local n: number = 1\nn += 1\nreturn { word = function(s: string): string return `{s}{n}` end }");
    b.folder.put("out.luau", "require(\"../secret\")"), b.folder.put("circle.luau", "require(\"a\")"), b.folder.put("lib/a.luau", "require(\"a\")");
    b.load(), b.tick(), b.tick();
    check("an error ends its script, with the line in its own file", !b.on("bad.luau") && b.error("bad.luau").find("main.lua:4:") != std::string::npos, b.error("bad.luau"));
    check("... and no other one", b.on("good.lua") && b.game.countIn(b.game.lines, "good goes on") == 2);
    check("what is missing is named, and nothing of it runs", b.error("menu.luau") == "it was made for VISE and needs what VINCO does not have: vise.ui.on_menu, vise.ui.button, vise.gameui.notice", b.error("menu.luau"));
    check("a script that looks first runs without it", b.on("asks.luau") && b.game.wasLogged("asked first"), b.error("asks.luau"));
    check("one that is cut off says where", b.error("broken.luau").find("VINCO cannot read this script: line ") == 0, b.error("broken.luau"));
    check("one that never ends is stopped", !b.on("loop.luau") && b.error("loop.luau").find("too much work") != std::string::npos);
    check("the online world stays closed", !b.on("online.luau") && b.error("online.luau").find("online world") != std::string::npos && b.game.asked.empty(), b.error("online.luau"));
    check("a call with the wrong number of cells does not reach the game", !b.on("cells.luau") && b.error("cells.luau").find("takes 3 cells") != std::string::npos, b.error("cells.luau"));
    check("a file for another loader is not touched, nor a translated one", !b.find("other.lua") && !b.find("bytes.lua"));
    check("a module out of scripts\\lib, loaded once", b.on("uses.luau") && b.game.wasLogged("m2true"), b.error("uses.luau"));
    check("no module from outside of it", b.error("out.luau").find("letters, digits") != std::string::npos, b.error("out.luau"));
    check("a module that asks for itself", b.error("circle.luau").find("in a circle") != std::string::npos, b.error("circle.luau"));

    // What a script says of the kinds of a native has to be what the list says.
    Rig k;
    static const char kText[] = "from the game";
    const auto native = [](const char* name) { return lh::nativeNamed(name)->id; };
    k.game.answers[kMe] = {0x1234, 0x35};
    k.game.answers[native("MISC::VI_TEXT_LABEL_TO_STRING")] = k.game.answers[native("AUDIO::GET_RADIO_STATION_NAME")] = {reinterpret_cast<uint64_t>(kText)};
    k.folder.put("kinds.luau", "local call = vise.native.call\nlocal function try(...) local r = table.pack(pcall(call, ...)) vise.log(tostring(r[1]) .. \" \" .. (r[1] and type(r[2]) == \"string\" and r[2] or r[1] and \"-\" or tostring(r[2]))) end\n"
                 "vise.on_tick(function()\n local me = call(\"PLAYER::PLAYER_PED_ID\", \"->h\")\n try(\"ENTITY::GET_ENTITY_COORDS\", \"h,b->v3\", me, true)\n try(\"ENTITY::GET_ENTITY_COORDS\", \"h,b->v3\", (\"\\0\"):rep(16), true)\n"
                 " vise.log(\"--\")\n try(\"ENTITY::GET_ENTITY_COORDS\", \"h,b->v3\", \"0123456789abcdef\", true)\n try(\"ENTITY::GET_ENTITY_COORDS\", \"i64,i64,b->v3\", 1, 2, true)\n try(\"ENTITY::GET_ENTITY_COORDS\", \"v3,b->v3\", 1, 2, 3, true)\n"
                 " try(\"ENTITY::GET_ENTITY_COORDS\", \"h,str->v3\", me, \"x\")\n try(\"PLAYER::PLAYER_PED_ID\", \"->str\")\n try(\"AUDIO::GET_RADIO_STATION_NAME\", \"i32->str\", 1)\n try(\"AUDIO::GET_RADIO_STATION_NAME\", \"i32->h\", 1)\n vise.log(\"--\")\n"
                 " try(\"AUDIO::GET_RADIO_STATION_NAME\", \"u64->i64\", \"0x1122334455667788\")\n try(\"DEBUG::PRINTSTRING\", \"str->\", \"x\")\n try(\"MISC::VI_TEXT_LABEL_TO_STRING\", \"i64,i64->str\", 1, 2)\n vise.log(\"--\")\n WAIT(60000)\nend)");
    k.load(), k.tick();
    std::vector<std::string> said;
    for (const std::string& l : k.game.lines) if (const size_t from = l.find("kinds.luau: "); from != std::string::npos) said.push_back(l.substr(from + 12));
    const auto part = [&](int number) {
        std::string all;
        int at = 0;
        for (const std::string& l : said) if (l == "--") ++at; else if (at == number && l.find("no permissions line") == std::string::npos) all += l + "|";
        return all;
    };
    check("kinds as in the list: called", part(0) == "true -|true -|", part(0) + k.error("kinds.luau"));
    check("bytes that no native gave are nobody", part(1).find("argument 1 is no handle the game gave") != std::string::npos, part(1));
    check("... nor are two numbers, nor a place", part(1).find("\"i64\", but it takes an entity there") != std::string::npos && part(1).find("\"v3\", but it takes an entity there") != std::string::npos, part(1));
    check("... a text is no truth", part(1).find("\"str\", but it takes a bool there") != std::string::npos, part(1));
    check("... a text or a person only where the game may give one", vtest::ScriptedGame::countIn(said, "gives no text") == 2 && vtest::ScriptedGame::countIn(said, "gives no entity") == 1, part(1));
    check("... and none of these reached the game", part(1).find("true") == std::string::npos && k.game.timesAsked(native("ENTITY::GET_ENTITY_COORDS")) == 2, part(1));
    std::vector<uint64_t> radio;
    for (const auto& one : k.game.asked) if (one.first == native("AUDIO::GET_RADIO_STATION_NAME")) radio = one.second;
    check("64 bits for a whole number: the low half counts, as with vh.native", radio == std::vector<uint64_t>{0x55667788}, part(2));
    check("where the list knows no kind, a text goes in and one comes out", part(2) == "true -|true -|true from the game|", part(2));

    // The player is asked as for any mod from outside.
    Rig q;
    q.folder.put("one.luau", "vise.on_tick(function() vise.native.call(\"PLAYER::PLAYER_PED_ID\", \"->h\") end)");
    q.host->askForOutside({});
    q.load();
    const lh::Mod* const m = q.find("one.luau");
    check("a script from outside waits for the player's answer", m && m->waits == lh::Mod::FOR_ANSWER && vhmods::holds(m->wants, "natives"));
    q.host->decide(q.at("one.luau"), {});
    q.tick();
    check("... and runs with it", q.on("one.luau") && q.game.timesAsked(kMe) == 1, q.error("one.luau"));
    q.folder.put("one.luau", "vise.on_tick(function() vise.native.call(\"PLAYER::PLAYER_PED_ID\", \"->h\") end) vise.log(\"new\")");
    check("a changed file is noticed", q.host->changed() == std::vector<size_t>{q.at("one.luau")});
}

// Code that main.lua only brings in: it counts for the question what a mod may do, and for the live reload.
void modules() {
    Rig r;
    const auto put = [&](const std::string& mod, const char* main) { r.folder.put(mod + "/manifest.ini", "min_vicehook = 0.18.0\n"), r.folder.put(mod + "/main.lua", main); };
    put("shared", "require(\"tools.me\")"), put("inside", "require(\"me\")"), put("alone", "vh.log(\"alone\")");
    const std::string native = "local n: number = 0\nfor _, v in { 1, 2 } do n += v / 1 end\nvh.log(\"n \" .. n .. `{n}` .. tostring(vh.native(\"PLAYER::PLAYER_PED_ID\") ~= nil))\nreturn {}";
    r.folder.put("lib/tools/me.luau", native), r.folder.put("inside/me.luau", native);
    r.folder.put("one.luau", "local m = require(\"tools.me\")"), r.folder.put("two.luau", "vise.log(\"two\")");
    r.game.answers[kMe] = {0x1234, 0x35};
    r.host->askForOutside({});
    r.load();
    const auto wants = [&](const char* name) { return r.find(name) && vhmods::holds(r.find(name)->wants, "natives"); };
    check("a native in scripts\\lib: the player is asked", wants("shared") && r.find("shared")->waits == lh::Mod::FOR_ANSWER);
    check("a native in a module in Luau: the player is asked", wants("inside") && r.find("inside")->waits == lh::Mod::FOR_ANSWER);
    check("a single file that brings in a native out of scripts\\lib: the player is asked", wants("one.luau") && r.find("one.luau")->waits == lh::Mod::FOR_ANSWER);
    check("a mod that brings in nothing is not asked for it", !wants("alone") && r.on("alone"), r.error("alone"));
    check("a single file that brings in nothing is not asked for it", !wants("two.luau"), r.error("two.luau"));
    for (const char* name : {"shared", "inside"}) r.host->decide(r.at(name), {});
    r.tick();
    check("with a yes both run, and what only Luau has is there for them", r.on("shared") && r.on("inside") && r.game.countIn(r.game.lines, "n 33true") == 2, r.error("shared") + " " + r.error("inside") + " " + r.last());
    const std::wstring single = r.folder.path().wstring() + L"\\.foreign\\";
    check("a single file: itself and what it brings in", lh::codeFiles(single + L"one.luau") == std::vector<std::wstring>{L"..\\..\\lib\\tools\\me.luau", L"main.lua"} && lh::codeFiles(single + L"two.luau") == std::vector<std::wstring>{L"main.lua"});

    const auto news = [&] {
        std::string all;
        for (const size_t i : r.host->changed()) all += r.host->mods()[i]->folder + " ";
        return all;
    };
    check("nothing changed", news().empty());
    r.folder.put("inside/me.luau", native + " -- new");
    check("a module in Luau changed: its mod is loaded again", news() == "inside ");
    r.folder.put("lib/tools/me.luau", native + " -- new");
    const std::string who = news();
    check("one in scripts\\lib changed: all that bring something in, and no other", who.find("shared ") != std::string::npos && who.find("one.luau ") != std::string::npos && who.find("alone") == std::string::npos && who.find("two") == std::string::npos, who);
    r.folder.put("alone/main.lua", "require(\"tools.me\")");
    check("a mod that begins to bring something in", news() == "alone ");
    r.folder.put("lib/more.lua", "return 1");
    check("... hears of it from then on", news().find("alone ") != std::string::npos);
}

void vicehook() {
    Rig r;
    r.game.answers[kMe] = {0x1234, 0x35};
    r.folder.put("hud/manifest.ini", "name = Hud\nmin_vicehook = 0.18.0\npermissions = natives\n");
    r.folder.put("hud/main.lua",
                 "local part = require(\"parts.one\")\nlocal laps = (vh.kept(\"laps\") or 0) + 1\nvh.keep(\"laps\", laps)\nvh.log(\"laps \" .. laps .. part)\n"
                 "vh.on_key(function(key, down) vh.log(key .. tostring(down)) end)\nvh.on_unload(function() vh.log(\"gone\") end)\n"
                 "vh.log(string.format(\"0x%X\", vh.native_id(\"PLAYER::PLAYER_PED_ID\")) .. tostring(vh.native(0x6471F11FF69D8A77) ~= nil))\n"
                 "vh.on_frame(function()\n vh.draw.rect(0.1, 0.1, 0.2, 0.2, 0xFFFFFFFF)\n vh.draw.outline(0, 0, 1, 1, 0.01, 0xFF)\n vh.draw.line(0, 0, 1, 1, 0, 0xFF)\n vh.draw.poly({0, 0, 1, 0, 1, 1}, 0xFF)\n"
                 " vh.draw.text(\"t\", 0, 0, 0.02, 0xFF)\n if vh.key_pressed(\"G\") then local w, h = vh.screen() vh.log(\"pressed \" .. w .. \"x\" .. h) end\nend)\n");
    r.folder.put("hud/parts/one.lua", "return \"p\" .. ...");
    r.folder.put("sound/manifest.ini", "min_vicehook = 0.16.0\n"), r.folder.put("sound/main.lua", "vh.audio.play(\"a.wav\")");
    r.folder.put("newer/manifest.ini", "min_vicehook = 0.26.0\n"), r.folder.put("newer/main.lua", "vh.log(\"x\")");
    r.folder.put("ours/manifest.ini", "min_vinco = 1.0.0\n"), r.folder.put("ours/main.lua", "vh.log(tostring(vh.draw) .. tostring(require))");
    r.folder.put("one.lua", "vh.log(\"one file\")\nvh.store.set(\"laps\", 3)");
    r.folder.put("online/main.lua", "vh.on_unload(function() end)\nvh.on_frame(function() vh.native(\"NETWORK::NETWORK_REQUEST_CONTROL_OF_NETWORK_ID\", nil) end)");
    r.load(), r.tick();
    check("a mod for ViceHook 0.18 runs when we have what it uses", r.on("hud") && r.game.wasLogged("laps 1pparts.one"), r.error("hud"));
    check("... natives by their number", r.game.wasLogged("0x6471F11FF69D8A77true"));
    check("... its picture", r.game.boxes.size() == 5 && r.game.shapes == std::vector<int>({4, 3}) && r.game.words.size() == 1);
    r.game.held.insert('G'), r.tick(), r.tick(), r.game.held.clear(), r.tick();
    check("... its keys", r.game.countIn(r.game.lines, "pressed 1920x1080") == 1 && r.game.wasLogged("Gtrue") && r.game.wasLogged("Gfalse"));
    r.host->setOn(r.at("hud"), false), r.host->setOn(r.at("hud"), true);
    check("... a value kept over a new start", r.game.wasLogged("gone") && r.game.wasLogged("laps 2"));
    check("a mod that needs more says what", r.error("sound") == "it was made for ViceHook 0.16.0 and needs what VINCO does not have: vh.audio.play", r.error("sound"));
    check("a ViceHook we know nothing about: by its number, as before", r.error("newer") == "was made for ViceHook 0.26.0, VINCO offers its functions up to 0.12.0", r.error("newer"));
    check("a mod written for us gets no layer", r.game.wasLogged("ours: nilnil"));
    check("a single file that uses vh runs", r.on("one.lua") && r.game.wasLogged("one file"), r.error("one.lua"));
    r.tick(1100), r.tick(1100);
    const std::filesystem::path store = r.folder.path() / ".foreign" / "one.lua" / "store.json";  // the folder was made for scripts of VISE only
    check("... and has a place for what it keeps", std::filesystem::exists(store), store.u8string());
    check("the online world stays closed for it, too", !r.on("online") && r.error("online").find("online world") != std::string::npos, r.error("online"));

    using vhforeign::keptFromOnline;
    check("which natives are kept from it", keptFromOnline("NETWORK::NETWORK_REQUEST_CONTROL_OF_NETWORK_ID") && keptFromOnline("NETWORK::_0x0434E92F06C192B2") && keptFromOnline("NETWORK::SET_NETWORK_ID_EXISTS_ON_ALL_MACHINES") &&
          !keptFromOnline("NETWORK::NETWORK_IS_PLAYER_ACTIVE") && !keptFromOnline("NETWORK::GET_NETWORK_TIME") && !keptFromOnline("NETWORK::NETWORK_RESURRECT_LOCAL_PLAYER") && !keptFromOnline("PLAYER::PLAYER_PED_ID"));
}

}  // namespace

int main() {
    luau(), large(), vise(), modules(), vicehook();
    return vtest::finish("foreignscripttest");
}
