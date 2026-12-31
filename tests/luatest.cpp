// The Lua host with a stand-in game: what a mod may do, how it is stopped, and that the built-in mods run (SPEC lua-host 8.2).
// luabasetest looks at the gate and at the life of a mod more closely; the functions as a mod sees them are held by tests/lua-contract.
//   luatest [source folder]          LUATEST_SEED=<number>: another random game
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <random>
#include <set>

#include "../menu/lua/inside.h"
#include "../menu/luanatives.h"
#include "../menu/mod_meters.h"
#include "../menu/speech.h"
#include "support/check.h"
#include "support/fake_game.h"
#include "support/name_hash.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using vtest::TempFolder;

namespace {

fs::path source;  // the folder with menu, mods-builtin, docs and tests

// A game that answers every native with a changing value of the right type ; people come and go, cars stop,
// the screen turns dark. The built-in mods run minutes of it with every key and row used at random; none may fail.
struct WildGame : ScriptedGame {
    std::mt19937 rng{[] { const char* s = getenv("LUATEST_SEED"); return s ? static_cast<unsigned>(atoi(s)) : 20261221u; }()};  // LUATEST_SEED: another game
    std::map<uint64_t, char> kinds;  // native id -> result letter
    int natives = 0, bad = 0, drawn = 0, deleted = 0, released = 0;
    std::string badWhat;
    WildGame() { for (const NativeRow& row : kNativeRows) kinds[row.id] = row.kinds[0]; }
    int pick(int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); }
    float real(float a, float b) { return a + (b - a) * static_cast<float>(rng() % 10000) / 10000.f; }
    Entity someone() { Entity e{}; e.a = 100 + static_cast<uint64_t>(pick(12)), e.b = 9; return e; }
    Vector3 somewhere() { Vector3 v{}; v.x = real(-90, 90), v.y = real(-90, 90), v.z = real(0, 12); return v; }
    lh::NativeAnswer callNative(uint64_t id, const uint64_t*, int) override {
        ++natives;
        lh::NativeAnswer answer;
        uint64_t* const ret = answer.cell;
        const auto f = [&](float v) { memcpy(ret, &v, 4); };
        switch (id) {
        case 0x6471F11FF69D8A77ull: ret[0] = 5, ret[1] = 6; return answer;      // PLAYER_PED_ID
        case 0x6DEF2C9A2589560Cull: ret[0] = 0xDD930DCDE6B96D35ull; return answer;    // GET_ENTITY_MODEL
        case 0x42E65B68B32C7387ull: ++deleted; return answer;                   // DELETE_ENTITY
        default: break;
        }
        switch (kinds.count(id) ? kinds[id] : 'v') {
        case 'E': if (pick(4)) { const Entity e = someone(); ret[0] = e.a, ret[1] = e.b; } break;
        case 'V': { const Vector3 v = somewhere(); memcpy(ret, &v, 16); } break;
        case 'f': f(pick(3) ? real(0, 60) : real(0, 2)); break;
        case 'i': ret[0] = static_cast<uint64_t>(pick(3) ? pick(24) : pick(300)); break;
        case 'h': ret[0] = pick(5) ? rng() : 0; break;
        case 'b': ret[0] = static_cast<uint64_t>(pick(2)); break;
        case 'a': ret[0] = static_cast<uint64_t>(pick(50)); break;
        default: break;
        }
        return answer;
    }
    Entity create(uint64_t model, lh::ModelKind, Vector3 at, float) override {
        if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z)) ++bad, badWhat = "spawn at a broken place";
        if (!model) ++bad, badWhat = "spawn without a model";
        const Entity one = someone();
        return pick(5) ? one : Entity{};
    }
    lh::Model modelOf(uint64_t key) override {
        const char* const name = pick(2) ? "Bus" : "Banshee";
        return pick(4) ? lh::Model{key, name, lh::VEHICLE} : lh::Model{};
    }
    lh::Model modelNamed(const std::string& name) override { return {vtest::nameHash(name), name, lh::PED}; }
    lh::FittedParts partsOn(Entity) override { return {{0x5D1E6A93u, 0xC247B80Fu}, true}; }
    bool release(Entity) override { return ++released, true; }
    bool setPart(Entity, uint32_t, bool) override { return true; }
    int64_t cash() override { return pick(3000); }
    bool cashAdd(int64_t a, std::string* why) override {
        if (a < 1 || a > 5000) ++bad, badWhat = "pays " + std::to_string(a);
        return *why = "Wallet", pick(4) != 0;
    }
    bool keyHeld(int) override { return pick(6) == 0; }
    // The panels: every question gets some answer a while later, or its time runs out; prompts are used now and then
    struct Open { int id; vhnote::Ask a; };
    std::vector<Open> questions;
    std::map<int, vhnote::Prompt> offers;
    int panelIds = 0, questionsAsked = 0, used = 0, shown = 0;
    bool note(const vhnote::Note& n) override { return ++shown, (n.text.empty() ? (++bad, badWhat = "an empty note") : badWhat), true; }
    void taskLine(const vhnote::TaskLine& t) override {
        ++shown;
        if (t.left.empty() && t.mid.empty() && t.right.empty()) ++bad, badWhat = "an empty line at the top";
    }
    int ask(vhnote::Ask a, Entity) override { return ++questionsAsked, questions.push_back({++panelIds, std::move(a)}), panelIds; }
    int prompt(vhnote::Prompt p, const Vector3*, Entity, float) override { return offers[++panelIds] = std::move(p), panelIds; }
    void panelClose(int id) override {
        offers.erase(id);
        questions.erase(std::remove_if(questions.begin(), questions.end(), [&](const Open& o) { return o.id == id; }), questions.end());
    }
    void act() {
        if (!questions.empty() && pick(30) == 0) {
            const Open o = std::move(questions.front());
            questions.erase(questions.begin());
            std::vector<std::string> ids;
            for (const auto& x : o.a.options) if (x.why.empty()) ids.push_back(x.id);
            if (o.a.kind == vhnote::CALL || (o.a.kind == vhnote::DECIDE && ids.empty())) ids = {"yes", "no"};
            if (ids.empty() || pick(4) == 0) o.a.answer("", pick(2) ? "timeout" : "closed");
            else o.a.answer(ids[static_cast<size_t>(pick(static_cast<int>(ids.size())))], "");
        }
        if (!offers.empty() && pick(60) == 0) {
            const auto use = offers.begin()->second.use;
            ++used, use();
        }
    }
    std::vector<Entity> crowd(int most) { std::vector<Entity> v; for (int i = pick(std::min(most, 12) + 1); i > 0; --i) v.push_back(someone()); return v; }
    bool nearbyPeople(float, int most, std::vector<Entity>* out) override { return *out = crowd(most), true; }
    bool nearbyVehicles(float, int most, std::vector<Entity>* out) override { return *out = crowd(most), true; }
    bool aimTarget(uint32_t, Entity* out) override { return *out = someone(), pick(3) != 0; }
    bool goods(const std::string& group, std::vector<Good>* out, std::string* why) override {  // now and then it is being read again
        out->clear();
        if (pick(8) == 0) return *why = pick(2) ? "reading" : "the list is broken", false;
        for (uint32_t i = 0; i < 40; ++i) out->push_back({static_cast<uint32_t>(group[0]) * 1000 + i, group + " " + std::to_string(i), i % 3 ? "kind " + std::to_string(i / 9) : ""});
        return true;
    }
    std::string weatherName(uint32_t) override { return pick(3) ? "Fog" : ""; }
    bool weather(Weather* w) override { return *w = {pick(4) ? 5u : 0u, pick(2) ? 6u : 0u, 0.25f}, pick(4) != 0; }
    bool throwEntity(Entity, Vector3) override { return true; }
    bool worldToScreen(Vector3, float* sx, float* sy) override { return *sx = real(0, 1), *sy = real(0, 1), pick(5) != 0; }
    void drawRect(float x, float y, float w, float h, uint32_t) override {
        ++drawn;
        if (!(w > 0 && h > 0 && w < 3 && h < 3 && std::isfinite(x) && std::isfinite(y))) ++bad, badWhat = "draws a broken rectangle";
    }
};

// ---- helpers of the first part ------------------------------------------------------------------------------------------------

lh::Mod* modIn(lh::Host& host, const std::string& folder) {
    for (auto& one : host.mods())
        if (one->folder == folder) return one.get();
    return nullptr;
}
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
bool is(const std::string& what, const std::string& got, const std::string& wanted) { return check(what, got == wanted, "\"" + got + "\", not \"" + wanted + "\""); }

// Folders with mods, a game and the host over both.
struct Rig {
    TempFolder folder{"vinco-luatest"};
    ScriptedGame game;
    std::unique_ptr<lh::Host> host = std::make_unique<lh::Host>(game);
    void mod(const std::string& name, const std::string& code, const std::string& manifest = "permissions = natives, spawn, cash, files, menu\n") {
        folder.put(name + "/main.lua", code);
        if (!manifest.empty()) folder.put(name + "/manifest.ini", manifest);
    }
    int load() { return host->loadAll(folder.path().wstring()); }
    size_t at(const std::string& name) const {
        size_t i = 0;
        while (i < host->mods().size() && host->mods()[i]->folder != name) ++i;
        return i;
    }
    bool on(const std::string& name) const { const lh::Mod* m = modIn(*host, name); return m && m->on; }
    std::string error(const std::string& name) const { const lh::Mod* m = modIn(*host, name); return m ? m->error : "no such mod"; }
    std::string said(const std::string& name) const {  // its vh.log lines, one after the other
        const std::string head = "Lua " + name + ": ";
        std::string all;
        for (const std::string& line : game.lines)
            if (!line.compare(0, head.size(), head)) all += (all.empty() ? "" : " ") + line.substr(head.size());
        return all;
    }
    int count(const std::string& text) const { return ScriptedGame::countIn(game.lines, text); }
    void tick(int times = 1, uint64_t ms = 50) { while (times--) game.clock += ms, host->frame(); }
    void tell(const std::string& event, const std::string& json = "null") { host->event(event, json), host->frame(); }
    // uses the row with this label, on whatever page it is
    bool press(const std::string& mod, const std::string& label) {
        const size_t m = at(mod);
        if (m >= host->mods().size()) return false;
        for (size_t p = 0; p < host->mods()[m]->pages.size(); ++p) {
            const auto& items = host->mods()[m]->pages[p].rows;
            for (size_t i = 0; i < items.size(); ++i)
                if (items[i].label == label) return host->select(host->generation(), m, p, i), true;
        }
        return false;
    }
};

// ---- finding, version, manifest -----------------------------------------------------------------------------------------------

void lifeOfAMod() {
    Rig r;
    r.mod("night-ferry", "local quay = vh.page('Night ferry')\nquay:info('Leaves at ten')\nvh.on_frame(function() vh.log('sails') end)",
          "name = Night Ferry\nversion = 2.7.1\nauthor = Marlene\nsummary = A ship after dark\npermissions = none\n");
    r.mod("tin-roof", "vh.log(vh.mod.name, vh.mod.folder)", "");
    r.mod("from-the-future", "vh.log('should not be here')", "name = From the future\nmin_vinco = 4.2.0\n");
    r.mod("waits-for-you", "vh.log('should not be here')", "name = Waits for you\ndefault = off\n");
    r.mod("slip", "vh.page('Slip')\nvh.log('should not be here')\nif vh.version() the\nend\n", "name = Slip of the pen\n");
    r.mod("stumbles", "vh.page('Stumbles')\nlocal function unpack_crate(crate)\n  return crate.lid.open\nend\nlocal function begin()\n  local lid = unpack_crate({})\n  vh.log('should not be here')\nend\nbegin()",
          "name = Stumbles early\n");
    // counts down in every frame and has nothing to count with in the eighth
    r.mod("weary", "local left = {'g', 'f', 'e', 'd', 'c', 'b', 'a'}\nvh.page('Weary'):action('Rest', function() vh.log('should not be here') end)\nvh.on_frame(function()\n  local one = table.remove(left)\n  vh.log('step ' .. one)\nend)\n"
                   "vh.on_stop(function() vh.log('said goodbye') end)", "name = Weary walker\nversion = 0.3.9\n");
    r.mod("zeppelin", "vh.on_frame(function() vh.log('floats') end)");

    const int running = r.load();
    check("life: as many run as have nothing against it", running == 4, std::to_string(running));
    const lh::Mod* const ferry = modIn(*r.host, "night-ferry");
    check("life: name, version and author come from the manifest", ferry && ferry->on && ferry->name == "Night Ferry" && ferry->version == "2.7.1" && ferry->author == "Marlene");
    const lh::Mod* const bare = modIn(*r.host, "tin-roof");
    check("life: without one the folder gives the name", bare && bare->on && bare->name == "tin-roof" && has(r.said("tin-roof"), "tin-roof\ttin-roof"), r.said("tin-roof"));
    check("life: the menu hears that there are new pages, once", r.host->takeWishes().rebuild && !r.host->takeWishes().rebuild);
    check("life: one for a later version is off and says for which", !r.on("from-the-future") && has(r.error("from-the-future"), "needs VINCO 4.2.0 or newer"), r.error("from-the-future"));
    const lh::Mod* const waits = modIn(*r.host, "waits-for-you");
    check("life: one that is off by its manifest stands in the list, and nothing is wrong with it", waits && !waits->on && waits->switchedOff && waits->error.empty() && waits->name == "Waits for you");

    check("life: a slip in the text turns it off, with file and line", !r.on("slip") && has(r.error("slip"), "main.lua:3:"), r.error("slip"));
    check("life: so does an error at the start", !r.on("stumbles") && has(r.error("stumbles"), "main.lua:3:") && has(r.error("stumbles"), "lid"), r.error("stumbles"));
    for (const char* folder : {"slip", "stumbles"}) {
        const lh::Mod* const broken = modIn(*r.host, folder);
        check(std::string("life: its page is gone: ") + folder, broken && broken->pages.empty());
    }
    check("life: the player is told of each, by name", r.game.wasTold("Slip of the pen") && r.game.wasTold("Stumbles early") && !r.game.wasTold("Night Ferry"));
    check("life: the log has file, line and the way there", r.game.wasLogged("main.lua:3:") && r.game.wasLogged("main.lua:6:") && r.game.wasLogged("main.lua:9:"));

    const auto steps = [&] { return r.count("Lua weary: step "); };
    r.game.told.clear();
    r.tick(7);
    check("life: seven frames later all four still run", r.on("night-ferry") && r.on("tin-roof") && r.on("weary") && r.on("zeppelin") && r.error("weary").empty() && r.game.told.empty(), r.error("weary"));
    const int before = steps();
    r.host->takeWishes();
    const int sailed = r.count("Lua night-ferry: sails"), floated = r.count("Lua zeppelin: floats");
    r.tick();
    check("life: the error in the eighth turns that mod off", before == 7 && !r.on("weary") && has(r.error("weary"), "main.lua:5:"), r.error("weary"));
    check("life: with a word to the player", r.game.told.size() == 1 && has(r.game.told[0], "Weary walker"), r.game.told.empty() ? "nothing" : r.game.told[0]);
    check("life: it may still say goodbye, once", r.count("Lua weary: said goodbye") == 1, r.said("weary"));
    check("life: the menu builds its pages again without it", r.host->takeWishes().rebuild && modIn(*r.host, "weary")->pages.empty());
    r.tick(3);
    check("life: the ones before and behind it miss no frame", r.count("Lua night-ferry: sails") == sailed + 4 && r.count("Lua zeppelin: floats") == floated + 4);
    check("life: it does nothing any more, and is not told of again", steps() == before && r.game.told.size() == 1);
    check("life: nothing ran that should not", !r.game.wasLogged("should not be here"));
    r.mod("weary", "vh.log('rested')", "name = Weary walker\nversion = 0.4.0\n");
    check("life: mended and switched on it runs again", r.host->setOn(r.at("weary"), true) && r.on("weary") && r.error("weary").empty() && modIn(*r.host, "weary")->version == "0.4.0" && has(r.said("weary"), "rested"), r.error("weary"));
}

void versions() {
    Rig r;
    r.game.level = 0x000C00;
    // Old names on purpose: mods made for 0.x ask with the old key of the manifest.
    const struct { const char *name, *manifest, *error; } cases[] = {
        {"a", "min_vinco = 1.0.0\n", ""},
        {"b", "min_vinco = 1.0.1\n", "needs VINCO 1.0.1 or newer (this is 1.0.0)"},
        {"c", "min_vicehook = 0.12.0\n", ""},
        {"d", "min_vicehook = 0.26.0\n", "was made for ViceHook 0.26.0, VINCO offers its functions up to 0.12.0"},
        {"e", "name = asks for nothing\n", ""},
        {"f", "min_vinco = 1.0.0\nmin_vicehook = 9.9.9\n", ""},
        {"g", "min_vinco = 1.0\n", "1.0"},
        {"h", "min_vicehook = new\n", "new"},
        {"i", "min_vinco = 1.0.256\n", "1.0.256"},
    };
    for (const auto& c : cases) r.mod(c.name, "vh.log(vh.version())", c.manifest);
    r.load();
    for (const auto& c : cases)
        check(std::string("version: ") + lh::cutText(c.manifest, strcspn(c.manifest, "\n")), r.on(c.name) == !*c.error && has(r.error(c.name), c.error) && r.error(c.name).empty() == !*c.error, r.error(c.name));
    is("version: what a mod is told", r.said("a"), "0.12.0");
}

void errors() {
    Rig r;
    r.mod("a", "error({code = 5})");
    r.mod("b", "error(setmetatable({}, {__tostring = function() return 'a text of its own' end}))");
    r.mod("c", "error()");
    r.mod("d", "vh.on('go', function() error('on\\npurpose') end)");
    r.mod("e", "vh.after(10, function() vh.wait(10) error('after a wait') end)");
    r.mod("z", "vh.on_frame(function() vh.log('ok') end)");
    check("errors: all but the first three start", r.load() == 3);
    check("errors: a table says that it has no text", has(r.error("a"), "an error without a text"), r.error("a"));
    check("errors: one with a text of its own gives it", has(r.error("b"), "a text of its own"), r.error("b"));
    check("errors: nil", has(r.error("c"), "an error without a text"), r.error("c"));
    r.tell("go");
    check("errors: only the first line is shown", !r.on("d") && has(r.error("d"), "on") && !has(r.error("d"), "purpose") && r.game.wasTold("on") && !r.game.wasTold("purpose") && r.game.wasLogged("purpose"), r.error("d"));
    r.tick(3);
    check("errors: after a wait, too", !r.on("e") && has(r.error("e"), "after a wait"), r.error("e"));
    check("errors: the last one goes on", r.on("z") && r.count("Lua z: ok") == 4, r.said("z"));
}

// ---- sandbox, limits ------------------------------------------------------------------------------------------------------------

void sandbox() {
    Rig r;
    const fs::path marker = r.folder.path() / "outside.txt";
    r.folder.put("box/sub/deep.txt", "deep");
    r.folder.put("other/secret.txt", "secret");
    std::string code = "local marker = [[" + marker.generic_string() + "]]\n";
    code += R"(
local names = {}
for name in pairs(getmetatable(_ENV) and getmetatable(_ENV).__index or _G) do names[#names + 1] = name end
for name in pairs(_G) do names[#names + 1] = name end
table.sort(names)
local once = {}
for i, name in ipairs(names) do if name ~= names[i - 1] then once[#once + 1] = name end end
vh.log("names " .. table.concat(once, " "))
local of_os = {} for name in pairs(os) do of_os[#of_os + 1] = name end table.sort(of_os)
vh.log("os " .. table.concat(of_os, " "))
local function refused(what, fn, ...) local ok, why = pcall(fn, ...) vh.log((ok and "ALLOWED " or "refused ") .. what .. (ok and "" or type(why) == "string" and "" or " without a text")) end
refused("program", function() os.execute('cmd /c echo x > "' .. marker .. '"') end)
refused("pipe", function() io.popen('cmd /c echo x > "' .. marker .. '"') end)
refused("open", function() io.open(marker, "w"):write("x") end)
refused("remove", function() os.remove("main.lua") end)
refused("require", function() require("other") end)
refused("dll", function() package.loadlib("kernel32.dll", "Beep") end)
refused("debug", function() debug.getregistry() end)
refused("dofile", function() dofile("main.lua") end)
refused("loadfile", function() loadfile("main.lua")() end)
refused("compiled", function() assert(load(string.dump(function() return 1 end))) end)
refused("compiled in pieces", function() local d, done = string.dump(function() return 1 end) assert(load(function() if not done then done = true return d end end)) end)
for _, path in ipairs({"../other/secret.txt", "..", "sub/../../other/secret.txt", "/sub/deep.txt", "sub//deep.txt", "C:/Windows/win.ini", "C:\\Windows\\win.ini", "sub\\deep.txt", "CON", "sub/nul.txt", "a/b/c/d/e.txt", ""}) do
  refused("read " .. path, vh.read_file, path)
end
for _, path in ipairs({"../x.txt", "sub/x.txt", marker, "CON", "com1.txt", "x.", ".x"}) do refused("write " .. path, vh.write_file, path, "x") end
-- never a file that Windows runs or loads, or acts on when the folder is only shown, and never the mod's own manifest (menu/mod_grants.h, kNeverWritten)
for _, path in ipairs({"run.cmd", "tool.EXE", "notes.txt.bat", "plugin.asi", "x.dll", "go.ps1", "link.lnk", "page.url", "share.scf", "Desktop.ini", "manifest.ini"}) do refused("write " .. path, vh.write_file, path, "x") end
local plain = {}
for _, path in ipairs({"run.cmd.txt", "data.lua", "list.json", "my.ini", "exe", "dll.csv"}) do plain[#plain + 1] = tostring(pcall(vh.write_file, path, "x")) end
vh.log("plain files " .. table.concat(plain, " "))
refused("native nobody knows", vh.native, "PLAYER::NOBODY_AT_ALL")
refused("too few", vh.native, "ENTITY::GET_ENTITY_COORDS")
refused("too many", vh.native, "PLAYER::PLAYER_PED_ID", 1)
vh.write_file("own.txt", "mine")
vh.log("load " .. load("return 1 + 1")() .. ", file " .. tostring(vh.read_file("own.txt")) .. " " .. tostring(vh.read_file("sub/deep.txt")) .. " " .. tostring(vh.read_file("missing.txt")))
print("printed", 1, nil)
)";
    r.mod("box", code);
    r.load();
    check("sandbox: the mod runs to its end", r.on("box"), r.error("box"));
    is("sandbox: the global names, no others", [&] { for (const auto& l : r.game.lines) if (has(l, "names ")) return l.substr(l.find("names ") + 6); return std::string(); }(),
       "_G _VERSION assert collectgarbage coroutine error getmetatable ipairs load math next os pairs pcall print rawequal rawget rawlen rawset select setmetatable string table tonumber tostring type utf8 vh vinco warn xpcall");
    check("sandbox: of os only the time", r.game.wasLogged("os clock date difftime time"));
    check("sandbox: everything else is refused, with a text", !r.game.wasLogged("ALLOWED") && !r.game.wasLogged("without a text") && r.count("refused ") == 44,
          std::to_string(r.count("refused ")) + " refused; " + [&] { std::string all; for (const auto& l : r.game.lines) if (has(l, "ALLOWED")) all += l + "; "; return all; }());
    check("sandbox: a text may be loaded, a file of its own written and read", r.game.wasLogged("load 2, file mine deep nil"), r.said("box").substr(r.said("box").size() > 200 ? r.said("box").size() - 200 : 0));
    check("sandbox: print goes to the log", r.game.wasLogged("Lua box: printed\t1\tnil"));
    check("sandbox: text and data of any other name are written as before", r.game.wasLogged("plain files true true true true true true") && fs::exists(r.folder.path() / "box" / "data.lua"));
    check("sandbox: no program, script, library or shortcut lies in the mod's folder", [&] {
        for (const char* name : {"run.cmd", "tool.EXE", "notes.txt.bat", "plugin.asi", "x.dll", "go.ps1", "link.lnk", "page.url", "share.scf", "Desktop.ini"}) if (fs::exists(r.folder.path() / "box" / name)) return false;
        return true; }());
    check("sandbox: nothing was written outside, no program ran", !fs::exists(marker) && !fs::exists(r.folder.path() / "x.txt") && !fs::exists(r.folder.path() / "box" / "sub" / "x.txt"));
}

void limits() {
    Rig r;
    r.game.useRow = [&](const std::string& tab, const std::string&, int, int, int*) { return tab == "Mine" && r.press("d-comes-back", "Again"); };
    r.mod("a-loop", "while true do end");
    r.mod("b-memory", "local all = {} while true do all[#all + 1] = ('x'):rep(100000) .. #all end");
    r.mod("c-timers", "vh.after(10, function() while true do pcall(function() while true do end end) end end)");
    r.mod("d-comes-back", "local n = 0\nvh.page('Mine'):action('Again', function() n = n + 1 end)\nvh.on('go', function() while true do vh.row('Mine', 'Again') end end)");
    r.mod("e-memory-timer", "vh.after(10, function() local all = {} while true do all[#all + 1] = {} end end)");
    r.mod("z-good", "vh.on_frame(function() vh.log('here') end)");
    r.load();
    check("limits: an endless loop is stopped, with a reason", !r.on("a-loop") && has(r.error("a-loop"), "too much work in one go"), r.error("a-loop"));
    check("limits: a mod that eats memory, too", !r.on("b-memory") && has(r.error("b-memory"), "not enough memory"), r.error("b-memory"));
    r.tick(2);
    check("limits: the loop in a timer's function, caught again and again", !r.on("c-timers") && has(r.error("c-timers"), "too much work in one go"), r.error("c-timers"));
    check("limits: the memory in a timer's function ends the mod, not the program", !r.on("e-memory-timer") && has(r.error("e-memory-timer"), "not enough memory"), r.error("e-memory-timer"));
    r.tell("go");
    check("limits: a loop around a row that calls back into the mod", !r.on("d-comes-back") && has(r.error("d-comes-back"), "too much work in one go"), r.error("d-comes-back"));
    check("limits: another mod does not notice", r.on("z-good") && r.count("Lua z-good: here") == 3);
}

// ---- rows of a page, wishes, natives and files in one mod -------------------------------------------------------------------------

// A page with one row of each kind, as the menu uses it: it changes the value a row shows, then calls select.
struct PageOf {
    Rig& r;
    size_t mod, page;
    lh::Item& row(const std::string& label) const {
        static lh::Item none;
        for (lh::Item& it : r.host->mods()[mod]->pages[page].rows)
            if (it.label == label) return it;
        check("rows: there is a row " + label, false);
        return none = lh::Item();
    }
    size_t number(const std::string& label) const { return static_cast<size_t>(&row(label) - r.host->mods()[mod]->pages[page].rows.data()); }
    void use(const std::string& label) const { r.host->select(r.host->generation(), mod, page, number(label)); }
    void move(const std::string& label, int to) const { *row(label).value = to, use(label); }
};

void kindsOfRows() {
    Rig r;
    r.mod("tackle-box", R"(
local maps = vh.page("Sea charts")
local box = vh.page("Tackle box")
box:section("Before you cast")
box:info("Bait lasts for a day")
box:action("Cast the line", function(...) vh.log("cast " .. select("#", ...)) end)
box:help("Best at the old pier")
Lamp = box:toggle("Lamp on the float", true, function(on) vh.log("lamp " .. tostring(on)) end)
Bait = box:choice("Bait", {"worm", "shrimp", "bread crust", "spoon"}, 3, function(n) vh.log("bait " .. n) end)
Depth = box:slider("Depth", 4, 19, 2.5, 11.5, function(m) vh.log("depth " .. m) end, "m")
box:slider("Entry fee", 60, 95, 7, 200, nil, "$")
box:choice("Boat", {"dinghy", "cutter"}, 9)
box:link("To the charts", maps)
local bites = 0
box:status("Bites today", function() bites = bites + 1 return bites .. " of 12" end)
box:key("reel", "Reel it in", "NUMPAD3", function() vh.log("reeled") end)
vh.on("storm", function() box:set(Lamp, false) box:set(Bait, 99) box:set(Depth, -40) end)
)");
    r.load();
    if (!check("rows: the mod starts", r.on("tackle-box"), r.error("tackle-box"))) return;
    const PageOf box{r, r.at("tackle-box"), 1};
    const auto last = [&] { const auto& l = r.game.lines; return l.empty() ? std::string() : l.back(); };

    using lh::Item;
    check("rows: a heading and a line to read", box.row("Before you cast").kind == Item::SECTION && box.row("Bait lasts for a day").kind == Item::INFO);
    check("rows: a switch, a choice and a slider start where the mod says", *box.row("Lamp on the float").on && *box.row("Bait").value == 2 && *box.row("Depth").value == 3);
    check("rows: a start beyond the end is the end", *box.row("Boat").value == 1 && box.row("Entry fee").options.back() == "$95" && *box.row("Entry fee").value == 5);
    const std::vector<std::string> depths = {"4.0 m", "6.5 m", "9.0 m", "11.5 m", "14.0 m", "16.5 m", "19.0 m"};
    check("rows: a slider shows its numbers with their unit, one for each step", box.row("Depth").options == depths, box.row("Depth").options.empty() ? "none" : box.row("Depth").options[0]);
    check("rows: the text beside a row is the one of the row before it", box.row("Cast the line").help == "Best at the old pier" && box.row("Lamp on the float").help.empty());
    check("rows: a link knows its page, a key its code", box.row("To the charts").kind == Item::LINK && box.row("To the charts").page == 0 && box.row("Reel it in").vk == VK_NUMPAD3);

    box.use("Cast the line");
    check("rows: a button calls its function, with nothing", last() == "Lua tackle-box: cast 0", last());
    *box.row("Lamp on the float").on = false, box.use("Lamp on the float");
    check("rows: a switch hands over its new state", last() == "Lua tackle-box: lamp false", last());
    box.move("Bait", 3);
    check("rows: a choice its number, from one", last() == "Lua tackle-box: bait 4", last());
    box.move("Depth", 5);
    check("rows: a slider its number, not its place", last() == "Lua tackle-box: depth 16.5", last());
    const size_t lines = r.game.lines.size();
    for (const char* quiet : {"Before you cast", "Bait lasts for a day", "Entry fee", "Boat", "To the charts", "Bites today", "Reel it in"}) box.use(quiet);
    check("rows: a row without a function, a line to read and a key's own row say nothing", r.game.lines.size() == lines && r.on("tackle-box"));
    r.host->select(r.host->generation(), box.mod, 1, 400), r.host->select(r.host->generation(), box.mod, 40, 0), r.host->select(r.host->generation(), 40, 0, 0);
    check("rows: nor does one that is not there", r.game.lines.size() == lines);

    *box.row("Lamp on the float").on = true;
    r.tell("storm");
    check("rows: page:set stays within the row, and calls nothing", !*box.row("Lamp on the float").on && *box.row("Bait").value == 3 && *box.row("Depth").value == 0 && r.game.lines.size() == lines);

    check("rows: a status shows a dash before it is asked", *box.row("Bites today").text == "-");
    r.host->refresh(r.host->generation(), box.mod, 0);
    check("rows: ... and the page beside it does not ask it", *box.row("Bites today").text == "-");
    r.host->refresh(r.host->generation(), box.mod, 1), r.host->refresh(r.host->generation(), box.mod, 1);
    check("rows: a status is asked each time its page is looked at", *box.row("Bites today").text == "2 of 12", *box.row("Bites today").text);
}

void keysOfRows() {
    Rig r;
    r.mod("kite", R"(
local page = vh.page("Kite")
page:key("up", "Let it rise", "K", function() vh.log("rises") end)
page:key("loop", "Fly a loop", nil, function() vh.log("loop") end)
page:info("Mind the wires")
vh.hotkey("NUMPAD7", function() vh.log("tail") end)
)", "name = Paper kite\n");
    r.mod("tram", "vh.page('Tram'):key('bell', 'Ring the bell', 'U', function() vh.log('ding') end)", "name = Old tram\n");
    r.load();
    const size_t kite = r.at("kite");
    const auto bind = [&](size_t row, int key) { return r.host->bindKey(r.host->generation(), kite, 0, row, key); };
    const auto rose = [&] { return r.count("Lua kite: rises"); };

    check("keys: one press, one call", r.host->hotkey('K') && rose() == 1 && r.host->hotkey('K') && rose() == 2);
    check("keys: one that no row shows works as well", r.host->hotkey(VK_NUMPAD7) && r.count("Lua kite: tail") == 1);
    check("keys: of another mod", r.host->hotkey('U') && r.count("Lua tram: ding") == 1 && rose() == 2);
    check("keys: one nobody has", !r.host->hotkey('Q') && !r.host->bound('Q') && r.host->bound('K'));

    check("keys: a page that has changed since refuses", has(r.host->bindKey(r.host->generation() + 1, kite, 0, 0, 'J'), "the page changed"));
    check("keys: so does a row that is no key", has(bind(2, 'J'), "not a key row"));
    check("keys: and a key another mod has, with its name", has(bind(0, 'U'), "Old tram"), bind(0, 'U'));
    check("keys: after that all is as it was", r.host->hotkey('K') && rose() == 3 && !r.host->bound('J'));

    is("keys: another key", bind(0, 'J'), "");
    check("keys: the new one works, the old one is free", r.host->hotkey('J') && rose() == 4 && !r.host->hotkey('K') && modIn(*r.host, "kite")->pages[0].rows[0].vk == 'J');
    is("keys: the same one again is no fault", bind(0, 'J'), "");
    check("keys: ... and it still calls once", r.host->hotkey('J') && rose() == 5);
    is("keys: the free one for another row", bind(1, 'K'), "");
    check("keys: ... which has none from the start", r.host->hotkey('K') && r.count("Lua kite: loop") == 1);
    is("keys: none at all", bind(1, 0), "");
    check("keys: ... and nothing calls it", !r.host->hotkey('K') && r.count("Lua kite: loop") == 1);
    r.load();
    check("keys: what was chosen is kept", r.host->bound('J') && !r.host->bound('K') && modIn(*r.host, "kite")->pages[0].rows[0].vk == 'J');
    r.host->setOn(r.at("kite"), false);
    check("keys: they end with the mod", !r.host->bound('J') && !r.host->hotkey(VK_NUMPAD7) && r.host->bound('U'));
}

void rowsAndErrors() {
    Rig r;
    r.mod("greenhouse", R"(
local page = vh.page("Greenhouse")
local shelf = 1
local function build()
  page:clear()
  page:action("Next shelf", function() shelf = shelf + 1 build_again() end)
  for i = 1, shelf do page:info("Shelf " .. i) end
  page:key("water", "Water them", "F11", function() vh.log("watered on " .. shelf) end)
end
function build_again() build() end
build()
)");
    r.mod("clockwork", R"(
local page = vh.page("Clockwork")
page:status("Spring", function() return "wound" end)
page:status("Cog", function() return nil + 1 end)
page:key("wind", "Wind it", "F12", function() vh.log("wound") end)
)", "name = Clockwork bird\n");
    r.mod("treadmill", "vh.page('Treadmill'):status('Distance', function()\n  while true do end\nend)", "name = Treadmill\n");
    r.mod("pantry", "local page = vh.page('Pantry')\npage:toggle('Light', false, function(on)\n  vh.log('light')\n  local jar = on and shelf.top or nil\nend)", "name = Pantry\n");
    r.mod("weathercock", "vh.page('Weathercock'):action('Turn', function() vh.log('creaks') end)");
    check("rows: five mods", r.load() == 5);

    r.host->takeWishes();
    const size_t house = r.at("greenhouse");
    const auto rows = [&] { return r.host->mods()[house]->pages[0].rows.size(); };
    const size_t few = rows();
    r.press("greenhouse", "Next shelf"), r.press("greenhouse", "Next shelf");
    check("rows: one may build its own page again while it runs", r.on("greenhouse") && rows() == few + 2 && r.host->mods()[house]->pages.size() == 1 && r.host->takeWishes().rebuild, r.error("greenhouse"));
    check("rows: ... its key is there once, with the new function", r.host->hotkey(VK_F11) && r.count("Lua greenhouse: watered on 3") == 1 && r.host->mods()[house]->keys.size() == 1, r.said("greenhouse"));

    const auto look = [&](const char* folder) { r.host->refresh(r.host->generation(), r.at(folder), 0); };
    look("clockwork");
    check("rows: a status whose text fails turns off its mod, with its line", !r.on("clockwork") && has(r.error("clockwork"), "main.lua:4:"), r.error("clockwork"));
    check("rows: a mod that is off has no rows and no keys", modIn(*r.host, "clockwork")->pages.empty() && !r.host->bound(VK_F12) && !r.host->hotkey(VK_F12));
    look("treadmill");
    check("rows: a status that never ends is stopped", !r.on("treadmill") && has(r.error("treadmill"), "too much work in one go"), r.error("treadmill"));
    const PageOf pantry{r, r.at("pantry"), 0};
    pantry.use("Light");
    check("rows: a switch that works", r.on("pantry") && r.count("Lua pantry: light") == 1);
    *pantry.row("Light").on = true, pantry.use("Light");
    check("rows: and one that fails: the line of the row, a word to the player", !r.on("pantry") && has(r.error("pantry"), "main.lua:4:") && r.game.wasTold("Pantry"), r.error("pantry"));
    r.press("weathercock", "Turn");
    check("rows: the other mods do not notice", r.on("weathercock") && r.on("greenhouse") && r.count("Lua weathercock: creaks") == 1);
}

void wishes() {
    Rig r;
    r.mod("post-office", R"(
local counter = vh.page("Counter")
local parcels = vh.page("Parcels")
counter:action("Show the parcels", function() parcels:open() end)
counter:action("Leave", function() vh.back() end)
counter:action("Write a card", function() vh.ask_text("Dear ...", "Aunt Rosa", function(text) vh.log("card to " .. text) end) end)
counter:action("Write two", function()
  vh.ask_text("First line", "", function(text) vh.log("first " .. text) end)
  vh.ask_text("Second line", "yours truly", function(text) vh.log("second " .. text) end)
end)
)");
    r.load();
    const int office = static_cast<int>(r.at("post-office"));
    r.host->takeWishes();
    lh::Host::Wishes w = r.host->takeWishes();
    check("wishes: none before somebody asks", !w.rebuild && !w.back && w.openMod == -1 && w.openPage == -1 && !w.ask);
    r.press("post-office", "Show the parcels");
    w = r.host->takeWishes();
    check("wishes: a page is opened", w.openMod == office && w.openPage == 1 && !w.back && !w.ask);
    check("wishes: ... once", r.host->takeWishes().openPage == -1);
    r.press("post-office", "Leave");
    check("wishes: back, once", r.host->takeWishes().back && !r.host->takeWishes().back);

    r.press("post-office", "Write a card");
    w = r.host->takeWishes();
    check("wishes: a question with its title and what stands there already", w.ask && w.askTitle == "Dear ..." && w.askStart == "Aunt Rosa");
    r.host->answer("Uncle Theo"), r.host->answer("nobody else");
    check("wishes: what was typed arrives, once", r.count("Lua post-office: card to ") == 1 && r.game.wasLogged("card to Uncle Theo"), r.said("post-office"));
    r.press("post-office", "Write a card"), r.host->cancelAsk(), r.host->answer("too late");
    check("wishes: given up, and nothing arrives", r.count("Lua post-office: card to ") == 1);
    r.host->takeWishes();
    r.press("post-office", "Write two");
    w = r.host->takeWishes();
    check("wishes: a second question takes the place of the first", w.ask && w.askTitle == "Second line" && w.askStart == "yours truly");
    r.host->answer("Best wishes");
    check("wishes: ... and it alone is answered", r.game.wasLogged("second Best wishes") && !r.game.wasLogged("first Best"));
    r.press("post-office", "Write a card"), r.host->setOn(r.at("post-office"), false), r.host->answer("anybody there");
    check("wishes: nobody answers for a mod that is off", !r.game.wasLogged("anybody there"));
}

void rows() {
    kindsOfRows();
    keysOfRows();
    rowsAndErrors();
    wishes();
}

void spawning() {
    Rig r;
    constexpr uint64_t kSweeper = 0xE17A40D96C2B853Full, kPostman = 0x43F9B6817D0EC25Aull, kBench = 0x6B02C8FE94D1A735ull;  // the first one is negative in Lua
    constexpr uint32_t kBroom = 0x7E94C1A6, kBeacon = 0x1FB3D02C, kHorn = 0xD5608B47, kRivet = 0x86A2F31E;
    r.game.models = {{kSweeper, "Street sweeper", lh::VEHICLE}, {kPostman, "Postman", lh::PED}, {kBench, "Park bench", lh::OBJECT}};
    r.game.factoryParts = {kBroom, kRivet};
    r.game.looseParts = {kBroom, kBeacon, kHorn};
    r.game.partsMost = 3;
    r.game.answers[0x6DEF2C9A2589560Cull] = {kSweeper};  // GET_ENTITY_MODEL
    r.mod("depot", R"(
local BROOM, BEACON, HORN, RIVET = 0x7E94C1A6, 0x1FB3D02C, 0xD5608B47, 0x86A2F31E
local function row(what, ...)
  local all = table.pack(...)
  for i = 1, all.n do all[i] = tostring(all[i]) end
  vh.log(what .. ": " .. table.concat(all, ", "))
end
local function parts(what, car)
  local list, whole = vh.vehicle_parts(car)
  for i, part in ipairs(list) do list[i] = string.format("%08X", part) end
  row(what, table.concat(list, " "), whole)
end
local sweeper, kind = vh.find_model("Street sweeper")
row("by name", kind, vh.model_name(sweeper))
row("no such name", vh.find_model("Street sweepers"))
row("no such key", vh.model_name(sweeper + 1))
row("nobody's", vh.model_name(vh.model_key(nil)))
local yard = {x = -412.5, y = 1630.25, z = 27}
Car = vh.spawn_vehicle(sweeper, yard, 2.25)
Man = vh.spawn_ped(vh.find_model("Postman"), {x = -410, y = 1631, z = 27})
Seat = vh.spawn_object(vh.find_model("Park bench"), {x = -405, y = 1628, z = 27}, 0.75)
row("by key", vh.model_name(vh.model_key(Car)))
row("of the wrong kind", vh.spawn_ped(sweeper, yard))
row("of no model", vh.spawn_vehicle(sweeper + 1, yard))
parts("new", Car)
row("on", vh.add_part(Car, BEACON), vh.add_part(Car, BEACON), vh.add_part(Car, HORN))
parts("full", Car)
row("off", vh.remove_part(Car, BROOM), vh.remove_part(Car, BROOM), vh.remove_part(Car, RIVET))
parts("then", Car)
parts("a person's", Man)
row("nobody's parts", vh.add_part(nil, HORN), vh.remove_part(nil, HORN))
row("weapons", vh.give_weapon(Man, "weapon_bat"), vh.give_weapon(Man, 0x6A81D4F3), vh.give_weapon(Seat, "weapon_bat"), vh.give_weapon(nil, "weapon_bat"))
row("let go", vh.release(Man), vh.release(Man), vh.release(nil))
row("one run", vh.session() == vh.session())
for _, wrong in ipairs({
  {"spawn_vehicle", "Street sweeper", yard}, {"spawn_vehicle", sweeper, 27}, {"spawn_ped", sweeper, {x = 1, y = 2}}, {"spawn_object", sweeper, yard, "north"},
  {"find_model", {}}, {"model_name", "Postman"}, {"vehicle_parts", 12}, {"add_part", Car, "horn"}, {"remove_part", "car", HORN}, {"give_weapon", Man, true},
}) do row("wrong", pcall(vh[wrong[1]], table.unpack(wrong, 2))) end
)");
    r.mod("no-key-to-it", "vh.log(pcall(vh.spawn_ped, 1, {x = 0, y = 0, z = 0}))\nvh.log(vh.find_model('Postman'))", "permissions = none\n");
    r.load();
    if (!check("spawning: the mod runs to its end", r.on("depot"), r.error("depot"))) return;
    const auto line = [&](const char* what) {  // what the mod wrote behind this word
        const std::string head = std::string("Lua depot: ") + what + ": ";
        for (const std::string& one : r.game.lines)
            if (!one.compare(0, head.size(), head)) return one.substr(head.size());
        return std::string("(no such line)");
    };
    is("spawning: a model by its name", line("by name"), "vehicle, Street sweeper, vehicle");
    is("spawning: ... by the key of something", line("by key"), "Street sweeper, vehicle");
    check("spawning: ... one that is not there gives nil", line("no such name") == "nil" && line("no such key") == "nil" && line("nobody's") == "nil", line("no such name") + "; " + line("no such key") + "; " + line("nobody's"));

    const auto& made = r.game.made;
    if (check("spawning: the game was asked for each, once, and for nothing else", made.size() == 3, std::to_string(made.size()))) {
        const auto is3 = [](const Vector3& v, float x, float y, float z) { return v.x == x && v.y == y && v.z == z; };
        check("spawning: a vehicle with its place and heading", made[0].model.key == kSweeper && is3(made[0].at, -412.5f, 1630.25f, 27.f) && made[0].heading == 2.25f);
        check("spawning: a person, without a heading it looks north", made[1].model.key == kPostman && is3(made[1].at, -410.f, 1631.f, 27.f) && made[1].heading == 0.f);
        check("spawning: a thing", made[2].model.key == kBench && made[2].heading == 0.75f);
        const lh::Mod* const depot = modIn(*r.host, "depot");
        check("spawning: the mod keeps what it made, without what it let go", depot->spawned == std::vector<Entity>{made[0].thing, made[2].thing}, std::to_string(depot->spawned.size()));
        check("spawning: the car has what was put on it at the end", made[0].parts == std::vector<uint32_t>{kRivet, kBeacon});
        check("spawning: the weapons, by name and by hash", r.game.armed.size() == 2 && r.game.armed[0].who == made[1].thing && r.game.armed[0].weapon == vtest::nameHash("weapon_bat") && r.game.armed[1].weapon == 0x6A81D4F3u);
        check("spawning: let go, once", r.game.letGo == std::vector<Entity>{made[1].thing});
    }
    check("spawning: what the game does not make is nil", line("of the wrong kind") == "nil" && line("of no model") == "nil");
    is("spawning: the parts of a new one", line("new"), "7E94C1A6 86A2F31E, true");
    is("spawning: put on: once, and not more than fit", line("on"), "true, false, false");
    is("spawning: ... and there it is", line("full"), "7E94C1A6 86A2F31E 1FB3D02C, true");
    is("spawning: taken off: once, and not what sits fast", line("off"), "true, false, false");
    is("spawning: ... and it is gone", line("then"), "86A2F31E 1FB3D02C, true");
    is("spawning: a person has no parts", line("a person's"), ", false");
    is("spawning: nor has nobody", line("nobody's parts"), "false, false");
    is("spawning: a weapon: by name, by hash, not for a bench, not for nobody", line("weapons"), "true, true, false, false");
    is("spawning: let go only once, and not nobody; a no says why", line("let go"), "true, false, false, not yours");
    is("spawning: the run of the game is one number", line("one run"), "true");

    std::vector<std::string> refused;
    for (const std::string& one : r.game.lines)
        if (one.rfind("Lua depot: wrong: ", 0) == 0) refused.push_back(one.substr(18));
    const char* const wanted[] = {"vh.spawn_vehicle, argument 1", "vh.spawn_vehicle, argument 2", "vh.spawn_ped, argument 2", "vh.spawn_object, argument 3", "vh.find_model, argument 1",
                                  "vh.model_name, argument 1", "vh.vehicle_parts, argument 1", "vh.add_part, argument 2", "vh.remove_part, argument 1", "vh.give_weapon, argument 2"};
    check("spawning: ten wrong calls, ten errors", refused.size() == std::size(wanted), std::to_string(refused.size()));
    for (size_t i = 0; i < refused.size() && i < std::size(wanted); ++i)
        check(std::string("spawning: refused with its name: ") + wanted[i], refused[i].rfind("false, ", 0) == 0 && has(refused[i], wanted[i]), refused[i]);
    check("spawning: without the permission a mod makes nobody, but may look up a name", has(r.said("no-key-to-it"), "false\t") && has(r.said("no-key-to-it"), "spawn") && has(r.said("no-key-to-it"), "ped"), r.said("no-key-to-it"));
}

void reload() {
    Rig r;
    r.mod("a", R"(
vh.write_file("note.txt", "from the old one")
vh.page("Old"):action("Press", function() vh.log("old row") end)
vh.hotkey("F7", function() vh.log("old key") end)
Kept = setmetatable({}, {__gc = function() vh.native("PLAYER::PLAYER_PED_ID") vh.notify("from the grave") end})
)");
    r.mod("b", "this is not Lua");
    check("reload: one runs, one is broken", r.load() == 1 && !r.on("b"));
    const uint32_t old = r.host->generation();
    r.mod("a", "vh.log('new', vh.read_file('note.txt'))\nvh.page('New'):action('Press', function() vh.log('new row') end)");
    r.mod("b", "vh.log('mended')");
    r.game.asked.clear(), r.game.told.clear();
    check("reload: both run", r.load() == 2 && r.host->generation() > old, r.error("a") + r.error("b"));
    check("reload: closing does not ask the game, whatever a finaliser wants", r.game.asked.empty() && r.game.told.empty());
    r.host->select(old, 0, 0, 0);
    check("reload: old rows and keys do nothing, though a new row stands in the same place", !r.host->hotkey(VK_F7) && !r.game.wasLogged("old row") && !r.game.wasLogged("new row") && !r.game.wasLogged("old key"));
    check("reload: the new text finds the file of the old one", r.said("a") == "new\tfrom the old one" && r.said("b") == "mended", r.said("a"));

    // one mod loaded again is a new generation as well: a click on its old page, or on that of another mod, was meant for something else
    const uint32_t before = r.host->generation();
    r.mod("a", "vh.page('Newer'):action('Press', function() vh.log('newer row') end)\nvh.page('Newer'):key('k', 'Its key', 'F8', print)");
    r.host->setOn(r.at("a"), true);
    r.host->select(before, 0, 0, 0);
    check("reload: one mod, and a click of the page before hits nobody", r.on("a") && r.host->generation() > before && !r.game.wasLogged("newer row") && has(r.host->bindKey(before, 0, 1, 0, VK_F9), "the page changed"),
          r.error("a") + " " + std::to_string(before) + ", now " + std::to_string(r.host->generation()));
    r.host->select(r.host->generation(), 0, 0, 0);
    check("reload: a click of the new page does", r.game.wasLogged("newer row"));

    // live reload: any .lua file of the folder counts
    r.folder.put("a/parts/one.lua", "return 1");
    r.host->setOn(r.at("a"), true);
    check("live reload: nothing is new", r.host->changed().empty());
    const uint64_t stamp = lh::fileStamp((r.folder.path() / "a").wstring());
    r.folder.put("a/parts/one.lua", "return 1, 2");
    check("live reload: another .lua file of the folder changes the stamp", lh::fileStamp((r.folder.path() / "a").wstring()) != stamp);
    const auto news = r.host->changed();
    check("live reload: and the menu hears of it", news.size() == 1 && news[0] == r.at("a"));
}

// ---- switching, files -------------------------------------------------------------------------------------------------------------

void switching() {
    Rig r;
    r.game.useRow = [&](const std::string&, const std::string& row, int, int value, int* state) {  // the library of the menu: a row for each mod
        const size_t m = r.at(row);
        if (m >= r.host->mods().size()) return false;
        r.host->setOn(m, value != 0);
        return *state = value != 0, true;
    };
    r.mod("a-self", R"(
vh.meter("m", "Bar", 0.5)
vh.on_stop(function() vh.log("stop") vh.store.set("last", "word") end)
vh.on("off", function() vh.log("before") vh.row("Library", "a-self", false) vh.log("after") vh.wait_is_no_function() end)
)");
    r.mod("b-other", "vh.on_stop(function() vh.log('stop') end)\nvh.on('others', function() vh.row('Library', 'c-victim', false) vh.log('goes on') end)");
    r.mod("c-victim", "vh.on_stop(function() vh.log('stop') end)\nvh.on_frame(function() vh.log('frame') end)");
    r.mod("d-off", "vh.log('runs')", "default = off\n");
    r.host->setChoices({{"d-off", true}});
    check("switching: the player's choice wins over the manifest", r.load() == 4 && r.on("d-off") && r.said("d-off") == "runs");
    r.tell("off");
    check("switching: a mod switches itself off through a row; it ends when its call is over", !r.on("a-self") && has(r.said("a-self"), "before after") && !modIn(*r.host, "a-self")->state, r.said("a-self") + " / " + r.error("a-self"));
    check("switching: its vh.on_stop ran once, its store is on the disk, its bar is gone", ScriptedGame::countIn(r.game.lines, "Lua a-self: stop") == 1 && has(r.folder.read("a-self/store.json"), "word") && vhmeter::all().empty());
    r.game.lines.clear(), r.tell("others");
    check("switching: another one, too; the first goes on", !r.on("c-victim") && r.on("b-other") && r.said("b-other") == "goes on" && has(r.said("c-victim"), "stop"), r.said("b-other") + " / " + r.said("c-victim"));
    check("switching: the choices are kept", !r.host->choices().at("a-self") && !r.host->choices().at("c-victim"));
    r.host->setOn(r.at("b-other"), true);
    check("switching: reloaded, it said goodbye once", r.on("b-other") && r.count("Lua b-other: stop") == 1);
    check("switching: off is false, a number nobody has as well", !r.host->setOn(r.at("b-other"), false) && !r.host->setOn(99, true));
}

struct Held {  // a file as a virus scanner holds it
    HANDLE file;
    explicit Held(const fs::path& p) : file(CreateFileW(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr)) {}
    ~Held() { CloseHandle(file); }
    Held(const Held&) = delete;
};

void files() {
    Rig r;
    r.mod("a-store", "vh.log(vh.store.get('money'))");
    r.folder.put("a-store/store.json", "{\"money\":5}");
    r.mod("b-manifest", "vh.log('runs')", "permissions = none\n");
    r.mod("c-main", "vh.log('runs')");
    r.mod("d-good", "vh.log('runs')");
    r.mod("e-broken", "vh.log(vh.store.get('x')) vh.store.set('new', 1)");
    r.folder.put("e-broken/store.json", "{\"x\":1");
    r.mod("f-list", "vh.log(vh.store.get('x')) vh.store.set('new', 1)");
    r.folder.put("f-list/store.json", "[1]");
    r.mod("g-big", "vh.log(vh.store.get('x')) vh.store.set('new', 1)");
    r.folder.put("g-big/store.json", "{\"x\":\"" + std::string((4u << 20) + 1, 'x') + "\"}");
    {
        const Held store(r.folder.path() / "a-store/store.json"), manifest(r.folder.path() / "b-manifest/manifest.ini"), text(r.folder.path() / "c-main/main.lua");
        r.load();
        check("files: a held store, manifest or main.lua: the mod waits, the others run", !r.on("a-store") && !r.on("b-manifest") && !r.on("c-main") && r.on("d-good") && r.on("e-broken"));
        r.folder.put("c-main/more.lua", "return 1");
        check("files: a mod that waits for a file is left out by the live reload", r.host->changed().empty());
        check("files: the text names the file", has(r.error("a-store"), "store.json") && has(r.error("b-manifest"), "manifest.ini") && has(r.error("c-main"), "main.lua"), r.error("a-store"));
    }
    for (int i = 0; i < 40 && !(r.on("a-store") && r.on("b-manifest") && r.on("c-main")); ++i) Sleep(100), r.host->frame(true);
    check("files: free again, they start by themselves, with everything in them", r.said("a-store") == "5" && r.said("b-manifest") == "runs" && modIn(*r.host, "b-manifest")->permsDeclared && r.said("c-main") == "runs", r.said("a-store"));
    for (const char* name : {"e-broken", "f-list", "g-big"})
        check(std::string("files: a store that is none is put aside, a new one begins: ") + name,
              r.count(std::string("Lua ") + name + ": nil") == 1 && fs::exists(r.folder.path() / name / "store.json.bad") && r.folder.read(std::string(name) + "/store.json") == "{\"new\":1}", r.said(name) + " / " + r.folder.read(std::string(name) + "/store.json").substr(0, 60));
}

// Names with letters beyond ASCII, and files as large as they may be, or larger.
void oddFolders() {
    Rig r;
    const fs::path odd = L"b-\u00DCbung";
    r.folder.put(odd / L"main.lua", "vh.store.set('kept', 'yes') vh.write_file('note.txt', 'mine') vh.log('runs', vh.read_file('note.txt'))");
    r.folder.put(odd / L"manifest.ini", "name = \xC3\x9C" "bung\npermissions = files\n");
    r.mod("a-notes", "vh.log('runs')", "# " + std::string((4u << 20) - 40, 'x') + "\nname = Long\npermissions = none\n");
    r.mod("c-more", "vh.log('never')", "permissions = none\n# " + std::string(4u << 20, 'x'));
    r.mod("d-text", "vh.log('never') --" + std::string(4u << 20, 'x'));
    r.load();
    const lh::Mod* const one = modIn(*r.host, "b-\xC3\x9C" "bung");
    check("odd: a folder with an umlaut runs, its files are in it", one && one->on && one->name == "\xC3\x9C" "bung" && r.said("b-\xC3\x9C" "bung") == "runs\tmine" && fs::exists(r.folder.path() / odd / L"note.txt") && fs::exists(r.folder.path() / odd / L"store.json"),
          one ? one->error : "it is not listed");
    check("odd: a manifest of nearly 4 MB is read to its end", r.on("a-notes") && modIn(*r.host, "a-notes")->name == "Long" && modIn(*r.host, "a-notes")->permsDeclared, r.error("a-notes"));
    check("odd: a manifest or main.lua over 4 MB: off, with the name of the file", !r.on("c-more") && has(r.error("c-more"), "manifest.ini") && !r.on("d-text") && has(r.error("d-text"), "main.lua") && !r.game.wasLogged("never"),
          r.error("c-more") + " / " + r.error("d-text"));
}

// ---- natives ------------------------------------------------------------------------------------------------------------------------

const NativeRow& nativeOf(const std::string& kinds) {  // the first of the list with this signature
    for (const NativeRow& row : kNativeRows)
        if (kinds == row.kinds) return row;
    static const NativeRow none{"", 0, ""};
    check("cells: there is a native " + kinds, false);
    return none;
}

void cells() {
    // what goes in: the value as it stands in Lua, and the cells the game gets
    const struct { char letter; const char* value; std::vector<uint64_t> cells; } in[] = {
        {'E', "me", {5, 6}}, {'E', "nil", {0, 0}},
        {'V', "{x = 1, y = 2, z = 3}", {0x400000003F800000ull, 0x40400000ull}}, {'V', "{x = -1.5, y = 0, z = -2, w = 9}", {0xBFC00000ull, 0xC0000000ull}},
        {'f', "1.5", {0x3FC00000ull}}, {'f', "2", {0x40000000ull}}, {'f', "-1", {0xBF800000ull}},
        {'i', "7", {7}}, {'i', "-1", {0xFFFFFFFFull}}, {'i', "0xFFFFFFFF", {0xFFFFFFFFull}}, {'i', "0x100000005", {5}}, {'i', "3.0", {3}},
        {'h', "0x9C023ECA", {0x9C023ECAull}}, {'h', "-2", {0xFFFFFFFEull}},
        {'b', "true", {1}}, {'b', "false", {0}}, {'b', "5", {1}}, {'b', "0", {0}},
        {'a', "0x123456789ABCDEF0", {0x123456789ABCDEF0ull}}, {'a', "-1", {~0ull}}, {'a', "true", {1}}, {'a', "false", {0}},
    };
    const struct { char letter; const char* value; } refused[] = {{'E', "5"}, {'E', "{}"}, {'V', "5"}, {'V', "nil"}, {'V', "{x = 1, y = 2}"}, {'V', "me"}, {'f', "'x'"}, {'f', "true"}, {'i', "1.5"}, {'i', "nil"}, {'h', "{}"}, {'b', "nil"}, {'b', "{}"}, {'a', "nil"}, {'a', "1.5"}};
    const struct { char letter; std::vector<uint64_t> cells; const char* text; } out[] = {
        {'v', {1, 2}, "0"},
        {'E', {5, 6}, "1 userdata"}, {'E', {0, 0}, "1 nil"}, {'E', {0, 6}, "1 userdata"},
        {'V', {0x400000003F800000ull, 0xFFFFFFFF40400000ull}, "1 1.0 2.0 3.0"},
        {'f', {0xFFFFFFFF3FC00000ull}, "1 1.5"},
        {'i', {0x12345678FFFFFFFFull}, "1 -1"}, {'i', {7}, "1 7"},
        {'h', {0x12345678FFFFFFFFull}, "1 4294967295"},
        {'b', {1}, "1 true"}, {'b', {0xFFFFFFFFFFFFFF00ull}, "1 false"}, {'b', {0x0000000000000100ull}, "1 false"}, {'b', {0x80}, "1 true"},
        {'a', {0x123456789ABCDEF0ull}, "1 1311768467463790320"}, {'a', {~0ull}, "1 -1"},
    };
    Rig r;
    r.game.answers[0x6471F11FF69D8A77ull] = {5, 6};
    std::string code = "local me = vh.native('PLAYER::PLAYER_PED_ID')\n";
    for (const auto& c : in) code += std::string("vh.native('") + nativeOf(std::string("v") + c.letter).name + "', " + c.value + ")\n";
    code += "vh.log('all in')\n";
    for (const auto& c : refused) code += std::string("vh.log('refused', pcall(vh.native, '") + nativeOf(std::string("v") + c.letter).name + "', " + c.value + "))\n";
    r.mod("in", code);
    r.load();
    check("cells: every good value is taken", r.on("in") && has(r.said("in"), "all in"), r.error("in"));
    if (check("cells: each call reached the game once", r.game.asked.size() == 1 + std::size(in), std::to_string(r.game.asked.size())))
        for (size_t i = 0; i < std::size(in); ++i)
            check(std::string("cells: ") + in[i].letter + " " + in[i].value, r.game.asked[i + 1].second == in[i].cells, r.game.asked[i + 1].second.empty() ? "none" : std::to_string(r.game.asked[i + 1].second[0]));
    check("cells: what fits not is refused with the name of the native and the number of the argument", r.count("refused\tfalse\t") == static_cast<int>(std::size(refused)) && r.count("argument 1") == static_cast<int>(std::size(refused)),
          std::to_string(r.count("refused\tfalse\t")) + ", " + std::to_string(r.count("argument 1")));

    for (const auto& c : out) {
        Rig back;
        const NativeRow& row = nativeOf(std::string(1, c.letter));
        back.game.answers[row.id] = c.cells;
        back.mod("m", std::string("local t = table.pack(vh.native('") + row.name + "'))\nlocal v = t[1]\nif type(v) == 'table' then v = v.x .. ' ' .. v.y .. ' ' .. v.z elseif type(v) == 'userdata' then v = 'userdata' end\nvh.log(t.n == 0 and '0' or t.n .. ' ' .. tostring(v))");
        back.load();
        is(std::string("cells: the answer ") + c.letter + " " + std::to_string(c.cells[0]), back.said("m"), c.text);
    }
}

void natives() {
    const auto id = [](const char* name) { const NativeRow* row = lh::nativeNamed(name); return check(std::string("natives: ") + name + " is in the list", row != nullptr) ? row->id : 0; };
    const uint64_t coords = id("ENTITY::GET_ENTITY_COORDS"), me = id("PLAYER::PLAYER_PED_ID"), model = id("ENTITY::GET_ENTITY_MODEL"), health = id("ENTITY::GET_ENTITY_HEALTH");
    Rig r;
    using lh::NativeEnd;
    r.game.ends = {{coords, NativeEnd::faulted}, {model, NativeEnd::cutOff}, {health, NativeEnd::missing}, {me, NativeEnd::faulted}};
    const std::string code = R"(
local function ask(name, ...) local t = table.pack(pcall(vh.native, name, ...)) local v = t[2] if type(v) == "table" then v = v.x .. " " .. v.y .. " " .. v.z end return tostring(t[1]) .. " " .. tostring(v) end
vh.on_frame(function()
  local first = vh.native("PLAYER::PLAYER_PED_ID")
  vh.log(tostring(first), ask("ENTITY::GET_ENTITY_COORDS", first, true), ask("ENTITY::GET_ENTITY_MODEL", first))
end)
vh.on("missing", function() vh.log("missing: " .. ask("ENTITY::GET_ENTITY_HEALTH", nil)) end)
vh.on("wrong", function() vh.log("wrong: " .. ask("PLAYER::PLAYER_PED_ID")) end)
)";
    r.mod("a", code), r.mod("b", code);
    r.load(), r.tick(5);
    is("natives: one that faults or is cut off answers zeros, the mod goes on", r.said("a").substr(0, r.said("a").find(" nil")), "nil\ttrue 0.0 0.0 0.0\ttrue 0");
    check("natives: each frame", r.on("a") && r.on("b") && r.count("Lua a: nil\ttrue 0.0") == 5, std::to_string(r.count("Lua a: nil\ttrue 0.0")));
    for (const char* mod : {"a", "b"}) {
        const std::string place = std::string(mod) + "/main.lua:";
        int faulted = 0, cut = 0;
        for (const std::string& line : r.game.lines) faulted += has(line, place) && has(line, "ENTITY::GET_ENTITY_COORDS"), cut += has(line, place) && has(line, "ENTITY::GET_ENTITY_MODEL");
        check(std::string("natives: one line for each native and mod, with the place: ") + mod, faulted == 1 && cut == 1, std::to_string(faulted) + " and " + std::to_string(cut));
        const lh::Mod& m = *modIn(*r.host, mod);
        check(std::string("natives: the script manager knows them: ") + mod, std::count(m.faulted.begin(), m.faulted.end(), coords) == 1 && ScriptedGame::countIn(m.logTail, "ENTITY::GET_ENTITY_COORDS") == 1, std::to_string(m.faulted.size()));
    }
    r.tell("missing");
    check("natives: one that is not in this game is an error with its name", has(r.said("a"), "missing: false") && has(r.said("a"), "ENTITY::GET_ENTITY_HEALTH is not in this game"), r.said("a").substr(r.said("a").find("missing:")));
    for (const NativeEnd end : {NativeEnd::tooMany, NativeEnd::wrongPlace}) {
        r.game.ends[me] = NativeEnd::done, r.game.lines.clear(), r.game.ends[me] = end;
        r.host->event("wrong", "null"), r.host->frame(true);
        check(end == NativeEnd::tooMany ? "natives: too many arguments" : "natives: the wrong thread", has(r.said("a"), "wrong: false"), r.said("a"));
    }

    // vh.road_near: the game writes the place and the direction, in radians, to addresses among the cells
    const uint64_t road = 0x34DBCCABDC3002B3ull;
    for (const float radians : {-1.08f, 7.0f, 0.48f}) {
        Rig way;
        way.game.answers[road] = {1};
        way.game.during = [&](uint64_t native, const uint64_t* given) {
            if (native != road) return;
            const float at[] = {10.f, 20.f, 30.f};
            std::vector<uint64_t> addresses;
            for (int i = 0; i < static_cast<int>(way.game.asked.back().second.size()); ++i)
                if (given[i] > 0x100000000ull && given[i] < 0x800000000000ull) addresses.push_back(given[i]);
            if (!check("road_near: two addresses among the cells", addresses.size() >= 2, std::to_string(addresses.size()))) return;
            memcpy(reinterpret_cast<void*>(addresses[addresses.size() - 2]), at, sizeof(at));
            memcpy(reinterpret_cast<void*>(addresses.back()), &radians, sizeof(radians));
        };
        way.mod("m", "local at, heading = vh.road_near({x = 1, y = 2, z = 3})\nif at then vh.log(at.x, at.y, at.z, string.format('%.1f', heading)) else vh.log('nothing') end");
        way.load();
        char wanted[64];
        const double degrees = std::fmod(radians * 57.29577951308232 + 720.0, 360.0);
        snprintf(wanted, sizeof(wanted), "10.0\t20.0\t30.0\t%.1f", degrees);
        is("road_near: " + std::to_string(radians) + " radians are degrees every time", way.said("m"), wanted);
    }
}

// ---- what belongs to other mods, events, texts ----------------------------------------------------------------------------------------

struct PanelsAndPhone : ScriptedGame {
    std::map<int, vhnote::Ask> asks;
    std::map<std::string, vhphone::App> apps;
    std::vector<int> closed;
    std::vector<std::string> opened;
    bool room = true;
    int numbers = 40;
    int ask(vhnote::Ask a, Entity) override { return asks[++numbers] = std::move(a), numbers; }
    void panelClose(int id) override { closed.push_back(id), asks.erase(id); }
    bool phoneApp(vhphone::App a) override {
        if (room) apps[a.key] = a;
        return room;
    }
    void phoneRemove(const std::string& key) override { apps.erase(key); }
    bool phoneOpen(const std::string& key, const std::string& path) override { return apps.count(key) && (opened.push_back(key + " " + path), true); }
};

void belongings() {
    TempFolder folder{"vinco-luatest"};
    folder.put("a/main.lua", R"(
Marker = vh.marker_add({x = 1, y = 2, z = 3}, "objective")
Question = vh.talk({text = "Well?", options = {"Yes"}, on_answer = function(id) vh.log("answered " .. tostring(id)) end})
vh.log(tostring(vh.phone_app({id = "app", name = "App", view = function() return {title = "A"} end})))
vh.emit("numbers", {marker = Marker, question = Question})
)");
    folder.put("b/main.lua", R"(
vh.on("numbers", function(_, of)
  vh.note_close(of.question)
  vh.log(tostring(vh.marker_move(of.marker, {x = 9, y = 9, z = 9})), tostring(vh.marker_remove(of.marker)), tostring(vh.phone_open("app")), tostring(vh.phone_open("nobody")))
  vh.log("own", tostring(vh.phone_app({id = "app", name = "App", view = print})), tostring(vh.phone_open("app", "x")))
end)
vh.on("full", function() vh.log("full", tostring(vh.phone_app({id = "more", name = "More", view = print}))) end)
)");
    PanelsAndPhone g;
    lh::Host h(g);
    h.loadAll(folder.path().wstring());
    h.frame();
    check("others: both run", h.mods()[0]->on && h.mods()[1]->on, h.mods()[0]->error + h.mods()[1]->error);
    check("others: a marker of another mod is not moved or removed, its app not opened", g.wasLogged("Lua b: false\tfalse\tfalse\tfalse") && g.onMap.size() == 1 && g.onMap.begin()->second.x == 1.f, g.lines.back());
    check("others: its question stays open", g.closed.empty() && g.asks.size() == 1);
    check("others: the same id in two mods are two apps; the own one opens", g.wasLogged("own\ttrue\ttrue") && g.apps.size() == 2 && g.opened == std::vector<std::string>{"b:app x"}, g.opened.empty() ? "none" : g.opened[0]);
    g.room = false, h.event("full", "null"), h.frame();
    check("others: no room on the phone is false, no error", g.wasLogged("full\tfalse") && h.mods()[1]->on);
    h.setOn(0, false);
    check("others: marker, question and app go with their mod only", g.onMap.empty() && g.asks.empty() && g.apps.size() == 1 && g.apps.count("b:app"));
}

void events() {
    Rig r;
    r.mod("m", "local n = 0\nvh.on('many', function() n = n + 1 end)\nvh.on('count', function() vh.log(n) n = 0 end)\nvh.on('odd', function(name, v) vh.log(name, type(v), v) end)");
    r.load(), r.host->frame();
    for (int i = 0; i < 1025; ++i) r.host->event("many", "null");
    r.host->frame(), r.tell("count");
    is("events: 1,024 of 1,025 are told", r.said("m"), "1024");
    check("events: one line in the log for the one that was not", r.count("not told") == 1 && r.count("1 event") == 1, r.said("m"));
    r.game.lines.clear(), r.tell("odd", "{no json"), r.tell("odd", "[1,2"), r.tell("odd", "\"text\"");
    is("events: a text that is no JSON comes as it is", r.said("m"), "odd\tstring\t{no json odd\tstring\t[1,2 odd\tstring\ttext");
}

// Single sentences of SPEC 2, each with the smallest mod that shows it.
void smallRules() {
    {
        Rig r;
        r.mod("m", "for i = 1, 50 do vh.log(i) end");
        r.load();
        const auto& tail = modIn(*r.host, "m")->logTail;
        check("rules: the menu keeps the last 20 lines of a mod", tail.size() == 20 && tail.front() == "31" && tail.back() == "50", std::to_string(tail.size()));
    }
    {   // twenty ticks in a row with too many events: a line each second, and in the end every lost one is counted
        Rig r;
        r.mod("m", "vh.on('many', function() end)");
        r.load(), r.host->frame();
        const uint64_t from = lh::nowNs();
        for (int tick = 0; tick < 20; ++tick) {
            for (int i = 0; i < 1100; ++i) r.host->event("many", "null");
            r.host->frame();
        }
        const uint64_t took = (lh::nowNs() - from) / 1000000;
        const int lines = r.count("were not told");
        check("rules: lost events, one line a second", lines >= 1 && lines <= 1 + static_cast<int>((took + 2) / 1000), std::to_string(lines) + " lines in " + std::to_string(took) + " ms");
        Sleep(1050), r.host->frame();
        int lost = 0;
        for (const std::string& line : r.game.lines)
            if (has(line, "were not told")) lost += atoi(line.c_str() + line.find_first_of("0123456789"));
        check("rules: lost events, none is forgotten", lost == 20 * (1100 - 1024), std::to_string(lost));
    }
    {
        TempFolder folder{"vinco-luatest"};
        folder.put("m/main.lua", "vh.talk{text = 'Well?', options = {'Yes'}, on_answer = function(id) vh.log('answer', id) end}");
        PanelsAndPhone g;
        lh::Host h(g);
        h.loadAll(folder.path().wstring());
        if (check("rules: a question is open", g.asks.size() == 1)) {
            g.asks.begin()->second.answer("1", "");
            h.frame(true), h.frame(true);
            check("rules: its answer waits while the clock stands", !g.wasLogged("Lua m: answer"));
            h.frame(), h.frame();
            check("rules: and is told once when it goes on", ScriptedGame::countIn(g.lines, "Lua m: answer\t1") == 1);
        }
    }
    {
        Rig r;
        for (const char* name : {"b", "a", "c"}) r.mod(name, "vh.hotkey('F7', function() vh.log('key') end)");
        r.load(), r.host->setOn(r.at("c"), false);
        r.game.lines.clear();
        check("rules: a key is told to every running mod that has it, in folder order", r.host->hotkey(VK_F7) && r.game.lines == std::vector<std::string>{"Lua a: key", "Lua b: key"}, std::to_string(r.game.lines.size()) + " lines");
    }
    {
        Rig r;
        for (const char* name : {"a", "b"}) r.mod(name, "vh.page('First') vh.page('Second'):open()");
        r.load(), r.host->setOn(r.at("a"), false);
        auto w = r.host->takeWishes();
        check("rules: the page a mod wants open is opened, whatever another one does", w.openMod == static_cast<int>(r.at("b")) && w.openPage == 1, std::to_string(w.openMod));
        r.host->setOn(r.at("b"), true), r.host->setOn(r.at("b"), false);
        w = r.host->takeWishes();
        check("rules: not the page of a mod that was switched off meanwhile", w.openMod == -1 && w.openPage == -1, std::to_string(w.openPage));
    }
    {
        Rig r;
        r.mod("m", "vh.on('go', function() vh.log('one') vh.on('go', function() vh.log('two') end) end)");
        r.load(), r.tell("go");
        is("rules: a listener does not hear the event during which it was added", r.said("m"), "one");
        r.host->event("go", "null");
        r.load(), r.host->frame();
        is("rules: a load forgets the events that waited", r.said("m"), "one");
    }
    {
        Rig r;
        r.game.useRow = [&](const std::string&, const std::string& row, int, int, int*) { return r.press("b", row); };
        r.mod("a", "vh.on('go', function() vh.row('Library', 'Listen') end)");
        r.mod("b", "vh.page('P'):action('Listen', function() vh.on('go', function() vh.log('heard') end) end)");
        r.load(), r.tell("go");
        is("rules: nor when a mod in front of it had it added", r.said("b"), "");
        r.tell("go");
        is("rules: but the next one", r.said("b"), "heard");
    }
    {
        Rig r;
        r.game.useRow = [&](const std::string&, const std::string& row, int, int value, int* state) { return r.host->setOn(r.at(row), value != 0), *state = value, true; };
        r.mod("m", "vh.on_frame(function() vh.row('Library', 'm', false) vh.log('first') end)\nvh.on_frame(function() vh.log('second') end)");
        r.load(), r.host->frame(), r.host->frame();
        is("rules: a mod that goes in a frame function is skipped for the rest", r.said("m"), "first");
    }
    {
        Rig r;
        r.mod("m", "vh.on_stop(function() local t = {} for i = 1, 20000 do t[i] = {i} end vh.log('tidy') end)\nvh.on('go', function() Full = {} while true do Full[#Full + 1] = {#Full} end end)");
        r.load(), r.tell("go");
        check("rules: a mod whose memory is full has 4 MB more for its vh.on_stop", !r.on("m") && has(r.error("m"), "not enough memory") && r.said("m") == "tidy", r.game.lines.back());
    }
    {
        Rig r;
        r.mod("m", "vh.on_frame(function() for _ = 1, 10 do vh.native('PLAYER::PLAYER_PED_ID') end end)");
        r.load(), r.host->frame();
        for (int i = 0; i < 9; ++i) r.host->frame(true);
        const std::string costs = r.host->costs();
        check("rules: the ticks of a pause do not count for the costs", has(costs, " 10 natives"), costs);
    }
}

bool wholeCharacters(const std::string& text) {
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        const size_t length = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 0;
        if (!length || i + length > text.size()) return false;
        for (size_t k = 1; k < length; ++k)
            if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) return false;
        i += length;
    }
    return true;
}

void texts() {
    TempFolder folder{"vinco-luatest"};
    // three bytes a character: a cut at a round number falls inside of one
    folder.put("m/main.lua", R"(
local long = ("\u{20AC}"):rep(700)
for shift = 0, 2 do
  local text = ("x"):rep(shift) .. long
  vh.dim(0.5, 100, text)
  vh.draw_text(text, 0.5, 0.5, 0.02, 0xFFFFFFFF)
  vh.talk({name = text, text = text, options = {{id = "a", text = text, right = text, why = text}}, on_answer = print})
  vh.phone_app({id = "p" .. shift, name = text, view = function() return {title = text, text, {text = text, sub = text, right = text}} end})
end
vh.on("none", function() vh.dim(0 / 0) end)
)");
    struct Reader : PanelsAndPhone {
        std::vector<std::string> captions;
        float last = 5.f;
        void dim(float alpha, uint32_t ms, const std::string& words) override { ScriptedGame::dim(alpha, ms, words), captions.push_back(words), last = alpha; }
    } g;
    lh::Host h(g);
    h.loadAll(folder.path().wstring());
    if (!check("texts: the mod runs", h.mods()[0]->on, h.mods()[0]->error)) return;
    const auto whole = [](const std::string& what, const std::vector<std::string>& all, size_t least) {
        bool good = all.size() >= least;
        std::string detail = std::to_string(all.size()) + " texts";
        for (const std::string& text : all)
            if (text.empty() || text.size() > 2000 || !wholeCharacters(text)) good = false, detail += ", one of " + std::to_string(text.size()) + " bytes";
        check("texts: cut between characters: " + what, good, detail);
    };
    whole("the line under a dark screen", g.captions, 3);
    whole("a drawn text", g.written, 3);
    std::vector<std::string> question, phone;
    for (const auto& one : g.asks) {
        question.push_back(one.second.name), question.push_back(one.second.text);
        for (const auto& option : one.second.options) question.push_back(option.text), question.push_back(option.right), question.push_back(option.why);
    }
    whole("a question and its options", question, 15);
    for (const auto& one : g.apps) {
        vhphone::Page page;
        phone.push_back(one.second.name);
        if (!check("texts: the phone page is there", h.phoneFill(one.first, "", page))) continue;
        phone.push_back(page.title);
        for (const auto& item : page.items) {
            phone.push_back(item.text);
            if (!item.sub.empty()) phone.push_back(item.sub), phone.push_back(item.right);
        }
    }
    whole("a page of the phone", phone, 18);
    {   // pictures of the libraries and the place for a face (docs/lua-api.md, "Apps on the phone")
        TempFolder other{"vinco-luatest-pictures"};
        other.put("p/main.lua", R"(
vh.phone_app({id = "p", view = function() return {title = "P",
  {text = "a", picture = 0x72373068D9E0599E}, {text = "b", picture = 0x2DC278D6}, {text = "c", picture = "stanier"}, {text = "d", picture = {}},
  {kind = "photo", text = "e", picture = "0x72373068D9E0599E", on = print}, {kind = "card", text = "f", face = true}, {text = "g", picture = 1.5}} end})
)");
        PanelsAndPhone p;
        lh::Host two(p);
        two.loadAll(other.path().wstring());
        vhphone::Page page;
        std::string said;
        if (check("pictures: the page is there", !p.apps.empty() && two.phoneFill(p.apps.begin()->first, "", page)))
            for (const auto& i : page.items) said += i.picture + (i.kind == vhphone::Item::PHOTO ? " large" : "") + (i.face ? " face" : "") + (i.pictured() ? "+|" : "-|");
        check("pictures: a key, a hash, a name, nothing for what is none, a large one, a face", said == "0x72373068D9E0599E+|0x2DC278D6+|stanier+|-|0x72373068D9E0599E large+| face-|-|", said);
    }
    h.event("none", "null"), h.frame();
    check("texts: vh.dim with a number that is none arrives as 0", h.mods()[0]->on && g.last == 0.f, std::to_string(g.last));
}

// ---- the table of functions -------------------------------------------------------------------------------------------------------------

std::vector<std::string> words(const std::string& line, char between) {
    std::vector<std::string> all{""};
    for (const char c : line) if (c == between) all.emplace_back(); else all.back() += c;
    return all;
}
std::string readText(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::string text(std::istreambuf_iterator<char>(in), {});
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

// What a page of the documentation and the table do not have in common (SPEC 7.2): names the page lacks, and names nobody has.
// It may speak of vh.mod, of the tables that functions lie in ("vh.store"), and of several at once ("vh.marker_*").
std::string pageFaults(const std::string& page, const std::set<std::string>& names) {
    const auto letter = [&page](size_t at) { return at < page.size() && (isalnum(static_cast<unsigned char>(page[at])) || page[at] == '_'); };
    const auto begins = [&names](const std::string& with) { const auto at = names.lower_bound(with); return at != names.end() && !at->compare(0, with.size(), with); };
    std::set<std::string> found, invented;
    for (const std::string& head : {std::string("vh."), std::string("page:")})
        for (size_t at = 0; (at = page.find(head, at)) != std::string::npos;) {
            const size_t from = at;
            at += head.size();
            if (from && (letter(from - 1) || strchr(".:/\\", page[from - 1]))) continue;  // the end of another word, or a path
            size_t end = at;
            while (letter(end) || (head == "vh." && end > at && page[end] == '.' && letter(end + 1))) ++end;
            if (end == at) continue;  // "vh.<name>"
            const std::string name = (head == "vh." ? "" : head) + page.substr(at, end - at);
            if (names.count(name)) found.insert(name);
            else if (!(end < page.size() && page[end] == '*' && begins(name)) && !begins(name + ".") && name != "mod" && name != "part" && name.compare(0, 4, "mod.")) invented.insert(name);
            at = end;
        }
    std::string text;
    const auto say = [](const std::string& name) { return " " + (name.compare(0, 5, "page:") ? "vh." + name : name); };
    for (const std::string& name : names) if (!found.count(name)) text += (text.empty() ? "missing:" : "") + say(name);
    if (!invented.empty()) text += std::string(text.empty() ? "" : "; ") + "nobody has:";
    for (const std::string& name : invented) text += say(name);
    return text;
}
void pageAndTable() {
    const std::set<std::string> names{"cash", "cash_add", "on", "on_frame", "store.get", "page:set", "page:settings"};
    const std::string good = "| `vh.on(name, fn)` | vh.on_frame, -vh.cash()\nvh.cash_add(5); `vh.store.get`. page:set{} and `page:settings(list)`";
    is("page: every name is there", pageFaults(good, names), "");
    is("page: vh.mod, a table, several at once, the end of a sentence, a path, a gap to fill in", pageFaults(good + " vh.mod.name..'x' vh.mod `vh.store` `vh.cash*` vh.on. sdk/vh.h vh.<name> the page: a list, my_vh.x", names), "");
    is("page: a name is not there because a longer one is", pageFaults("vh.on_frame vh.cash_add vh.store.get page:settings", names), "missing: vh.cash vh.on page:set");
    is("page: names nobody has", pageFaults(good + " vh.no_such vh.store.gets vh.onn vh.nothing* page:no", names), "nobody has: vh.no_such vh.nothing vh.onn page:no vh.store.gets");
    is("page: both", pageFaults("vh.a", {"b"}), "missing: vh.b; nobody has: vh.a");
}

void table() {
    // the contract: name, arguments, what it gives, permission, one function on each line
    std::map<std::string, std::string> wanted;
    for (const std::string& line : words(readText(source / "tests/lua-contract/api-contract.tsv"), '\n')) {
        const auto column = words(line, '\t');
        if (column.size() == 4 && column[0] != "name") wanted[column[0]] = column[3];
    }
    check("table: the contract is there", wanted.size() > 130, std::to_string(wanted.size()));
    std::string code = "local function look(name)\n  local a, b = vh, vinco\n  for part in name:gmatch('[^.]+') do a, b = a and a[part], b and b[part] end\n  return type(a) == 'function' and a == b\nend\nlocal page = vh.page('P')\n";
    std::string missing, extra, group, notOpen;
    std::set<std::string> there;
    for (const lh::ApiChapter& chapter : lh::apiChapters())
        for (size_t i = 0; i < chapter.count; ++i) {
            const lh::ApiEntry& e = chapter.first[i];
            const std::string name = e.name;
            if (!there.insert(name).second) extra += name + " twice ";
            const auto known = wanted.find(name);
            if (known == wanted.end()) extra += name + " ";
            else if (known->second != (e.group ? e.group : "")) group += name + " ";
            if (!name.compare(0, 5, "page:")) code += "if type(page." + name.substr(5) + ") ~= 'function' then vh.log('missing " + name + "') end\n";
            else code += "if not look('" + name + "') then vh.log('missing " + name + "') end\n";
            if (e.group) code += "do local ok, why = pcall(vh." + name + ") if ok or not why:find('vh." + name + "', 1, true) or not why:find('\"permissions = " + e.group + "\"', 1, true) or not why:find('manifest.ini', 1, true) or not vh.has('" + name + "') then vh.log('wrong " + name + "', why) end end\n";
        }
    for (const auto& one : wanted)
        if (!there.count(one.first)) missing += one.first + " ";
    check("table: every function of the contract is there, and no other", missing.empty() && extra.empty(), "missing: " + missing + "; not in the contract: " + extra);
    check("table: the same permissions", group.empty(), group);
    Rig r;
    r.mod("m", code + "vh.log('looked')", "permissions = none\n");
    r.load();
    is("table: under vh and vinco; what is refused names its group", r.said("m"), "looked");
    const std::string page = readText(source / "docs/lua-api.md");
    if (has(page, "// CUT ")) return void(puts("open  docs/lua-api.md is not written yet: its names are not compared"));
    is("table: docs/lua-api.md has every one, and no other", pageFaults(page, there), "");
}

// ---- the functions that came later and the built-in mods, block by block ------------------------------------------------------------------

// The place of the mod with this folder; one that is not there is a failure with its name, and the answer is behind the last one.
size_t numberIn(lh::Host& host, const std::string& folder) {
    const auto& all = host.mods();
    const auto it = std::find_if(all.begin(), all.end(), [&folder](const auto& one) { return one->folder == folder; });
    if (it == all.end()) check("the host knows a mod in the folder " + folder, false, std::to_string(all.size()) + " others");
    return static_cast<size_t>(it - all.begin());
}

// ---- timers, JSON, store, events, markers; switching mods on and off
void switchesAndTime(const TempFolder& mods) {
    const std::wstring scripts = (mods.path() / "scripts").wstring();
    ScriptedGame g;
    g.models = {{0x94C6E2B73F5A108Dull, "Night watchman", lh::PED}};
    g.bagTakes = 0x3ADCAB33;  // painkillers, as in the part Home
    lh::Host h(g);

    mods.put(L"scripts\\notebook\\main.lua",
        "local t = vh.json.decode(vh.json.encode({a = 1, b = {2, 3}, s = 'x\"y'}))\n"
        "vh.notify('json ' .. t.a .. t.b[2] .. t.s)\n"
        "local bad, why = vh.json.decode('{oops')\n"
        "vh.notify('bad json ' .. tostring(bad) .. ' ' .. tostring(why ~= nil))\n"
        "vh.notify('store had ' .. tostring(vh.store.get('n', 0)))\n"
        "vh.store.set('n', vh.store.get('n', 0) + 1)\n"
        "vh.notify('joaat ' .. string.format('%08x', vh.joaat('weapon_pistol')))\n"
        "vh.notify('has ' .. tostring(vh.has('store.keys')) .. tostring(vh.has('draw.rect')))\n"
        "vh.notify('icon ' .. tostring(vh.draw_icon('nothing', 0, 0, 1, 1)) .. tostring(vh.draw_icon('cross', 0.5, 0.25, 0.04, 0xFFFFFFFF, 0xE5484DFF)))\n"
        "local n = 0\n"
        "vh.every(100, function() n = n + 1 end)\n"
        "vh.after(50, function() vh.notify('after fired'); vh.wait(200); vh.notify('wait done') end)\n"
        "vh.on('wanted_changed', function(name, v) vh.notify(name .. ' ' .. v.level .. ' was ' .. v.was) end)\n"
        "vh.on('ping', function(_, v) vh.notify('ping ' .. v.x) end)\n"
        "vh.page('Notebook'):action('emit', function() vh.emit('ping', {x = 5}) end)\n"
        "vh.page('Tally'):action('count', function() vh.notify('count ' .. n) end)\n"
        "M = vh.marker_add({x = 1, y = 2, z = 3}, 'objective')\n"
        "vh.notify('marker ' .. tostring(M) .. ' ' .. tostring(vh.marker_remove(999)))\n"
        "vh.give_weapon(vh.spawn_ped(vh.find_model('Night watchman'), {x = 0, y = 0, z = 0}, 0), 'weapon_pistol')\n"
        "local ok, why = vh.cash_add(250)\n"
        "vh.notify('cash ' .. tostring(ok) .. ' ' .. why .. ' ' .. vh.cash())\n"
        "vh.notify('cash cap ' .. tostring(pcall(vh.cash_add, 6000)))\n"
        "vh.notify('take ' .. tostring(vh.cash_take(50)) .. ' ' .. tostring(vh.cash_take(9999)) .. ' ' .. vh.cash())\n"
        "vh.notify('bank ' .. tostring(vh.bank_take(400)) .. tostring(vh.bank_take(400)) .. tostring(vh.bank_add(50)) .. ' ' .. vh.bank() .. tostring(pcall(vh.bank_take, 0)))\n"
        "vh.notify('bag ' .. tostring(vh.give_item(0x3ADCAB33, 2)) .. tostring(vh.take_item(0x3ADCAB33)) .. tostring(vh.take_item(0x3ADCAB33, 5)))\n"
        "vh.dim(2, 100, 'Sleeping')\n"
        "vh.notify('keys ' .. tostring(vh.key_down('S')) .. tostring(vh.key_down('SPACE')))\n"
        "vh.notify('hud ' .. tostring(vh.hud.hint('Body', 'Title')) .. ' ' .. tostring(vh.hud.tip('Tip')) .. ' ' .. tostring(vh.hud.toast('Toast')))\n"
        "vh.notify('hud long ' .. tostring(pcall(vh.hud.tip, string.rep('x', 256))) .. ' ' .. tostring(pcall(vh.hud.hint, 'a', nil, 61)))\n"
        "vh.notify('guide ' .. tostring(vh.guide({'one', 'two'}, 'Notebook guide')) .. ' ' .. tostring(vh.guide()))\n");
    mods.put(L"scripts\\notebook\\guide.txt", "# a comment\r\ntitle: Notebook's own\r\nStep A\r\n\r\nStep B\r\n");
    mods.put(L"scripts\\notebook\\manifest.ini", "name = Notebook\nmin_vinco = 0.9.0\n");
    mods.put(L"scripts\\lantern\\main.lua", "vh.notify('lantern lit'); vh.marker_add({x = 0, y = 0, z = 0})\n");
    mods.put(L"scripts\\lantern\\manifest.ini", "name = Lantern\ndefault = off\n");
    g.told.clear();
    h.loadAll(scripts);
    const size_t notebook = numberIn(h, "notebook"), lantern = numberIn(h, "lantern");
    if (notebook >= h.mods().size() || lantern >= h.mods().size()) return;
    const lh::Mod* const writer = h.mods()[notebook].get();
    const lh::Mod* const lamp = h.mods()[lantern].get();
    check("api: the mod loads", writer->on, writer->error);
    check("api: json round trip", g.wasTold("json 13x\"y"));
    check("api: bad json gives nil and why", g.wasTold("bad json nil true"));
    check("api: store starts empty", g.wasTold("store had 0"));
    check("api: store.json written", fs::exists(mods.path() / "scripts/notebook/store.json"));
    char jo[16];
    const uint32_t hh = vtest::nameHash("weapon_pistol");
    snprintf(jo, sizeof(jo), "%08x", hh);
    check("api: joaat", g.wasTold(std::string("joaat ") + jo));
    check("api: vh.has", g.wasTold("has truefalse"));
    check("api: draw_icon hands name, place, size, colour and plate on, and says whether there is one", g.wasTold("icon falsetrue") && g.symbol == "cross 50 25 40 4294967295 3846721023", g.symbol);
    check("api: marker made, a foreign id not removed", g.wasTold("marker 101 false") && g.onMap.count(101));
    check("api: give_weapon reaches the game", g.armed.size() == 1 && g.armed[0].weapon == hh && g.armed[0].who == g.made[0].thing);
    check("api: cash_add pays in and cash reads it", g.wasTold("cash true Wallet: added 350"));
    check("api: cash_add refuses more than $5,000 a call", g.wasTold("cash cap false"));
    check("api: dim is clamped to 0..1 and keeps its caption", g.dimmed == 1.f && g.caption == "Sleeping");
    check("api: key_down asks the game by key name", g.wasTold("keys truefalse"));
    check("api: bank_take and bank_add move the account, bank reads it", g.wasTold("bank truefalsetrue 150false"));
    check("api: give_item and take_item", g.wasTold("bag truetruefalse") && g.bag == 1);
    check("api: cash_take pays from the wallet, never past what it holds", g.wasTold("take true false 300"));
    check("hud: hint, tip and toast reach the game (title, body, 8 s; kinds 4 and 11)",
          g.wasTold("hud 7 8 nil") && g.hints.size() >= 3 && g.hints[0] == "Title|Body|8" && g.hints[1] == "4|Tip" && g.hints[2] == "11|Toast");
    check("hud: over 255 bytes or over 60 s is an error", g.wasTold("hud long false false"));
    check("guide: a table of steps, and guide.txt without its comment, blank line and title line",
          g.wasTold("guide true true") && g.guides.size() == 2 && g.guides[0] == std::vector<std::string>{"Notebook guide", "one", "two"} &&
              g.guides[1] == std::vector<std::string>{"Notebook's own", "Step A", "Step B"});
    check("switch: a default-off mod does not run", !lamp->on && lamp->switchedOff && lamp->error.empty() && !g.wasTold("lantern lit"));
    g.told.clear();
    g.clock += 60;
    h.frame();
    check("timer: vh.after fires once due", g.wasTold("after fired") && !g.wasTold("wait done"));
    g.clock += 250;
    h.frame();
    check("timer: vh.wait resumes later", g.wasTold("wait done"));
    h.event("wanted_changed", "{\"level\":2,\"was\":0}");
    h.frame();
    check("event: game event with its value", g.wasTold("wanted_changed 2 was 0"));
    h.select(h.generation(), notebook, 0, 0);
    h.frame();
    check("event: vh.emit reaches vh.on next frame", g.wasTold("ping 5"));
    h.select(h.generation(), notebook, 1, 0);
    check("timer: vh.every ran when due", g.wasTold("count 1"), g.told.empty() ? "" : g.told.back());
    g.told.clear();
    const bool lit = h.setOn(lantern, true);
    check("switch: on at once", lit && h.mods()[lantern]->on && g.wasTold("lantern lit"));
    const size_t markersBefore = g.onMap.size();
    h.setOn(lantern, false);
    check("switch: off at once, its markers go", !h.mods()[lantern]->on && h.mods()[lantern]->switchedOff && g.onMap.size() == markersBefore - 1);
    check("switch: the choice is kept", h.choices().count("lantern") && !h.choices().at("lantern"));
    g.told.clear();
    h.loadAll(scripts);
    check("store: kept across a reload", g.wasTold("store had 1"));
    check("reload: markers of the old load are gone", g.onMap.count(101) == 0);
}

// ---- the built-in mods (mods-builtin/scripts) load and run a frame when switched on
void builtInMods(const TempFolder& mods) {
    // The mods run on a copy: their store.json must never land in the source.
    const std::wstring builtin = mods.path().wstring() + L"\\builtin";
    std::error_code copyErr;
    fs::copy(source / "mods-builtin/scripts", builtin, fs::copy_options::recursive, copyErr);
    for (auto& e : fs::recursive_directory_iterator(builtin, copyErr))
        if (e.path().filename() == L"store.json") fs::remove(e.path(), copyErr);
    check("built-in: copied to the temp folder", !copyErr && fs::exists(builtin + L"\\better-life\\parts\\route-arrows\\main.lua"));
    ScriptedGame bg;
    bg.clock = 5000;
    bg.level = 0x000C00;  // VincoLuaGame::version()
    lh::Host bh(bg);
    bh.loadAll(builtin);
    bool allOff = !bh.mods().empty();
    for (auto& m : bh.mods()) allOff = allOff && !m->on && m->switchedOff;
    check("built-in: every built-in mod is off by default", allOff, std::to_string(bh.mods().size()) + " mods");
    std::map<std::string, bool> on;
    for (auto& m : bh.mods()) on[m->folder] = true;
    bh.setChoices(on);
    int runs = bh.loadAll(builtin);
    bg.clock += 2000;
    bh.frame();
    bh.event("left_vehicle", "{}");
    bh.frame();
    std::string why;
    for (auto& m : bh.mods())
        if (!m->on) why += m->folder + ": " + m->error + "; ";
    check("built-in: each loads and runs frames when switched on", runs == static_cast<int>(bh.mods().size()) && why.empty(), why);
    check("built-in: partner and better-life are there", modIn(bh, "partner") && modIn(bh, "better-life"));
    check("built-in: partner has its page and 7 keys", modIn(bh, "partner") && !modIn(bh, "partner")->pages.empty() &&
                                                         modIn(bh, "partner")->keys.size() == 7);
    const char* const kAll[] = {"partner", "pet", "courier", "bounty", "police-duty", "taxi", "speed-records", "sandbox-guns", "photo-mode", "train-driver",
                                "crew", "come-back", "collector", "city-jobs", "city-careers", "chaos", "better-life",
                                "air-service", "arena", "big-jobs", "cases", "harbour", "doors", "my-boat", "city-hack", "film", "hit-reactions", "outbreak", "firefights",
                                "match-day", "riddles", "street-race", "probe"};
    std::string missing;
    for (const char* f : kAll)
        if (!modIn(bh, f) || modIn(bh, f)->pages.empty()) missing += std::string(f) + " ";
    check("built-in: all thirty-four are there, each with its page", missing.empty() && bh.mods().size() == 34, missing);
    // Better Life is only the bundle (2026-12-21): each part's folder, copied out, is a mod of its own with its own permissions.
    {
        const std::wstring singles = builtin + L"-parts";
        std::error_code ec;
        fs::remove_all(singles, ec);
        fs::copy(builtin + L"\\better-life\\parts", singles, fs::copy_options::recursive, ec);
        ScriptedGame sg;
        sg.clock = 5000;
        sg.level = 0x000C00;
        lh::Host sh(sg);
        sh.loadAll(singles);
        std::map<std::string, bool> all;
        for (auto& m : sh.mods()) all[m->folder] = true;
        sh.setChoices(all);
        sh.loadAll(singles);
        for (int i = 0; i < 40; i++) sg.clock += 250, sh.frame();
        const size_t parts = static_cast<size_t>(std::distance(fs::directory_iterator(singles), fs::directory_iterator()));
        std::string bad;
        for (auto& m : sh.mods())
            if (!m->on || m->pages.empty()) bad += m->folder + ": " + m->error + "; ";
        check("better life: every part runs as a single mod", !ec && sh.mods().size() == parts && bad.empty(), std::to_string(sh.mods().size()) + " " + bad);
        fs::remove_all(singles, ec);
    }
    std::map<int, std::string> taken;
    std::string clash;
    for (auto& m : bh.mods())
        for (auto& k : m->keys) {
            // the train driver's keys act only on a train and the photo filter's only in photo mode: they may share
            if (m->folder == "train-driver" || (taken.count(k.first) && taken[k.first] == "train-driver")) continue;
            if (taken.count(k.first)) clash += taken[k.first] + "/" + m->folder + " ";
            taken[k.first] = m->folder;
        }
    check("built-in: no two built-in mods share a hotkey", clash.empty(), clash);
    // Route arrows: nothing without a route; with one, an arrow and its glow per point ahead, pointing up the road.
    bg.answers[0x6471F11FF69D8A77ull] = {5, 6};  // PLAYER_PED_ID
    bg.answers[0xE5D157829F6B52FEull] = {7, 9};  // GET_VEHICLE_PED_IS_USING
    bg.answers[0x8F49AC9944BF22DDull] = {5, 6};  // GET_PED_IN_VEHICLE_SEAT: you are at the wheel
    // Better Life (2026-12-21): its parts are switched on its panel; Route arrows is one of them, off at first.
    lh::Mod* ra = modIn(bh, "better-life");
    size_t raMod = 0, raPage = 0;
    while (raMod < bh.mods().size() && bh.mods()[raMod].get() != ra) raMod++;
    auto part = [&](const char* name, bool want) {
        for (size_t i = 0; ra && i < ra->pages[0].rows.size(); i++) {
            lh::Item& it = ra->pages[0].rows[i];
            if (it.kind != lh::Item::TOGGLE || it.label != name) continue;
            *it.on = want;
            return bh.select(bh.generation(), raMod, 0, i), true;
        }
        return false;
    };
    check("better life: Route arrows, Needs, Hardcore and Cruise control are parts with a switch",
          part("Route arrows", true) && part("Needs", true) && part("Hardcore", true) && part("Cruise control", true));
    for (size_t i = 0; ra && i < ra->pages.size(); i++) if (ra->pages[i].heading == "Route arrows") raPage = i;
    check("better life: the part brings its page, its keys are there", raPage > 0 && ra->on && ra->keys.size() >= 4, ra ? ra->error : "none");
    bg.flatArrows = 0;
    bh.frame();
    const int without = bg.flatArrows + static_cast<int>(bg.worldArrows.size());
    for (int i = 0; i < 4; i++) {
        lh::RoutePoint r;
        r.y = 4.f + 8.f * i, r.z = 1.f, r.dist = r.y;  // the first one is under the car: not drawn
        r.laneX = 1.7f, r.laneY = r.y, r.id = 10 - i;
        if (i == 2) r.turn = 2;
        bg.route.push_back(r);
    }
    bg.clock += 200, bh.frame();  // whether the road is yours is looked at ten times a second, not in every frame
    bg.worldArrows.clear(), bh.frame();
    int turns = 0;
    for (auto& a : bg.worldArrows) turns += a.turn && a.size > 1.2f ? 1 : 0;
    check("route arrows: none without a route, a 3D arrow per point ahead, the turn bigger",
          without == 0 && bg.worldArrows.size() == 3 && turns == 1 && bg.worldArrows[0].style == 0 && bg.worldArrows[0].x == 1.7f && std::fabs(bg.worldArrows[0].heading) < 0.01f,
          std::to_string(without) + " / " + std::to_string(bg.worldArrows.size()) + " / " + std::to_string(turns));
    check("route arrows: bigger, flat on the road by default (2026-12-21)",
          !bg.worldArrows.empty() && std::fabs(bg.worldArrows[0].size - 1.2f) < 0.01f && std::fabs(bg.worldArrows[0].height - 0.25f) < 0.01f &&
              bg.worldArrows[0].lead == 0,
          bg.worldArrows.empty() ? "none" : std::to_string(bg.worldArrows[0].size) + " / " + std::to_string(bg.worldArrows[0].height));
    // Mod pages with sections and sliders (0.8.1): the route arrows page uses both
    int secs = 0, sliders = 0;
    const lh::Item* size = nullptr;
    size_t sizeAt = 0;
    for (size_t i = 0; ra && raPage && i < ra->pages[raPage].rows.size(); i++) {
        const lh::Item& it = ra->pages[raPage].rows[i];
        secs += it.kind == lh::Item::SECTION;
        sliders += it.kind == lh::Item::SLIDER;
        if (it.kind == lh::Item::SLIDER && it.label == "Size") size = &it, sizeAt = i;
    }
    check("mod page: sections and sliders", secs == 6 && sliders == 3, std::to_string(secs) + " / " + std::to_string(sliders));
    check("slider: steps, start value and the shown text",
          size && size->options.size() == 16 && size->options.front() == "50 %" && std::fabs(size->number() - 120.0) < 0.01,
          size ? std::to_string(size->options.size()) + " / " + size->options.front() + " / " + std::to_string(size->number()) : "no Size slider");
    if (size) {
        *size->value = 15;  // 200 %
        bh.select(bh.generation(), raMod, raPage, sizeAt);
        bg.worldArrows.clear();
        bh.frame();
        check("slider: the mod gets the value and uses it", !bg.worldArrows.empty() && std::fabs(bg.worldArrows[0].size - 2.0f) < 0.01f,
              bg.worldArrows.empty() ? "none" : std::to_string(bg.worldArrows[0].size));
    }
}

// ---- every built-in mod for twelve minutes in a game that answers anything
void anythingGoes(const TempFolder& mods) {
    const std::wstring builtin = mods.path().wstring() + L"\\builtin";
    WildGame wg;
    wg.clock = 5000;
    wg.level = 0x000C00;
    lh::Host wh(wg);
    std::map<std::string, bool> on;
    wh.loadAll(builtin);
    for (auto& m : wh.mods()) on[m->folder] = true;
    wh.setChoices(on);
    wh.loadAll(builtin);
    if (!check("built-in: there are mods for twelve minutes of anything", !wh.mods().empty())) return;
    std::map<std::string, std::string> broken;
    std::size_t metersMost = 0;
    for (const char* name : {"Route arrows", "Needs", "Hardcore", "Street race", "Injuries", "Economy & money balancer", "Home and sleep", "City traffic", "Street life", "Police Supremacy", "Map markers", "Body feedback", "Firefights", "City rhythm", "Traffic rules", "Car care", "Small businesses", "Friends", "Backroom", "Rides", "City services"})  // Better Life's parts that start switched off
        for (std::size_t mi = 0; mi < wh.mods().size(); ++mi)
            for (std::size_t it = 0; wh.mods()[mi]->folder == "better-life" && it < wh.mods()[mi]->pages[0].rows.size(); ++it) {
                lh::Item& i = wh.mods()[mi]->pages[0].rows[it];
                if (i.kind != lh::Item::TOGGLE || i.label != name) continue;
                *i.on = true;
                wh.select(wh.generation(), mi, 0, it);
                break;
            }
    const char* const events[] = {"player_spawned", "player_died", "entered_vehicle", "left_vehicle", "menu_opened", "menu_closed"};
    for (int frame = 0; frame < 14400; ++frame) {
        wg.clock += 50;
        if (frame % 6 == 0) {  // a row of a mod, by its kind
            const std::size_t mi = static_cast<std::size_t>(wg.pick(static_cast<int>(wh.mods().size())));
            lh::Mod& m = *wh.mods()[mi];
            const std::size_t pg = m.pages.empty() ? 0 : static_cast<std::size_t>(wg.pick(static_cast<int>(m.pages.size())));
            if (m.on && !m.pages.empty() && !m.pages[pg].rows.empty()) {
                const std::size_t it = static_cast<std::size_t>(wg.pick(static_cast<int>(m.pages[pg].rows.size())));
                lh::Item& i = m.pages[pg].rows[it];
                if (i.kind == lh::Item::CHOICE || i.kind == lh::Item::SLIDER) *i.value = wg.pick(static_cast<int>(i.options.size()));
                if (i.kind == lh::Item::TOGGLE) *i.on = wg.pick(2) != 0;
                wh.select(wh.generation(), mi, pg, it);
            }
        }
        if (frame % 9 == 0) {
            lh::Mod& m = *wh.mods()[static_cast<std::size_t>(wg.pick(static_cast<int>(wh.mods().size())))];
            if (m.on && !m.keys.empty()) wh.hotkey(m.keys[static_cast<std::size_t>(wg.pick(static_cast<int>(m.keys.size())))].first);
        }
        if (frame % 200 == 199) wh.event(events[wg.pick(6)], "{}");
        if (frame % 500 == 499) wh.event("wanted_changed", "{\"level\":2,\"was\":0}"), wh.event("goods_changed", "{}");
        if (frame % 700 == 699) wh.answer("New name");
        wg.act();
        wh.frame();
        metersMost = std::max(metersMost, vhmeter::all().size());
        for (std::size_t i = 0; i < wh.mods().size(); ++i) {
            lh::Mod& m = *wh.mods()[i];
            if (m.on) continue;
            if (!broken.count(m.folder)) broken[m.folder] = m.error.substr(0, 600);
            wh.setOn(i, true);  // on again: the next fault of the same mod is another line of this list
        }
    }
    for (const auto& l : wg.lines) {  // since 2026-12-22 an error in a part of Better Life stays with the part: read from the log
        const size_t at = l.find(": error ");
        if (l.find("better life: ") != std::string::npos && at != std::string::npos && broken.size() < 20) broken[l.substr(at > 20 ? at - 20 : 0, 160)] = "";
    }
    std::string why;
    for (auto& b : broken) why += "\n    " + b.first + ": " + b.second;
    check("built-in: twelve minutes of anything, no mod fails", broken.empty(), why);
    check("built-in: no broken place, pay or drawing", wg.bad == 0, std::to_string(wg.bad) + ", last: " + wg.badWhat);
    check("meters: hunger, thirst and rest are there (blood only when hurt)", metersMost == 3 || metersMost == 4, std::to_string(metersMost));
    for (std::size_t i = 0; i < wh.mods().size(); ++i) wh.setOn(i, false);
    check("panels: the mods ask, tell, and leave nothing open when they go", wg.shown > 0 && wg.questions.empty() && wg.offers.empty(),
          std::to_string(wg.questionsAsked) + " asked, " + std::to_string(wg.shown) + " told, " + std::to_string(wg.questions.size() + wg.offers.size()) + " left");
    check("meters: gone with their mod", vhmeter::all().empty());
    printf("     (%d natives, %d shapes, %d deleted, %d released)\n", wg.natives, wg.drawn, wg.deleted, wg.released);
}

// ---- Better Life's apps on the phone in the real host: every page, a button now and then, and a link from one part to another
void phoneApps(const TempFolder& mods) {
    struct PhoneGame : WildGame {
        vhphone::Phone phone;
        int refused = 0;
        std::string opened;  // the last one
        bool phoneApp(vhphone::App a) override { const bool ok = phone.add(std::move(a)); refused += !ok; return ok; }
        void phoneRemove(const std::string& key) override { phone.remove(key); }
        void phoneBadge(const std::string& key, int n) override { phone.badge(key, n); }
        bool phoneOpen(const std::string& key, const std::string& path) override {
            for (const auto& a : phone.apps()) if (a.key == key) return opened = key + " " + path, true;
            return false;
        }
    } pg;
    pg.clock = 5000;
    pg.level = 0x000C00;
    lh::Host ph(pg);
    const std::wstring builtin = mods.path().wstring() + L"\\builtin";
    ph.loadAll(builtin);
    ph.setChoices({{"better-life", true}});
    ph.loadAll(builtin);
    for (const char* name : {"Phone apps", "Injuries", "Economy & money balancer", "Home and sleep", "Police Supremacy", "Map markers", "Car care", "Small businesses", "Friends", "City services"})
        for (std::size_t mi = 0; mi < ph.mods().size(); ++mi)
            for (std::size_t it = 0; ph.mods()[mi]->folder == "better-life" && !ph.mods()[mi]->pages.empty() && it < ph.mods()[mi]->pages[0].rows.size(); ++it) {
                lh::Item& i = ph.mods()[mi]->pages[0].rows[it];
                if (i.kind != lh::Item::TOGGLE || i.label != name || *i.on) continue;
                *i.on = true;
                ph.select(ph.generation(), mi, 0, it);
                break;
            }
    const auto frames = [&](int n) { for (int i = 0; i < n; ++i) pg.clock += 50, pg.act(), ph.frame(); };
    frames(60);
    const auto app = [&](const std::string& key) -> const vhphone::App* { for (const auto& a : pg.phone.apps()) if (a.key == key) return &a; return nullptr; };
    std::vector<std::string> keys;
    for (const auto& a : pg.phone.apps()) keys.push_back(a.key);
    check("phone: all apps of Better Life have room", pg.refused == 0 && app("better-life:phone.docs") && app("better-life:city-services.city"), std::to_string(keys.size()) + " apps, " + std::to_string(pg.refused) + " refused");
    int pages = 0, empty = 0;
    for (int round = 0; round < 3; ++round)
        for (const std::string& key : keys) {
            std::vector<std::string> seen{""};
            for (std::size_t i = 0; i < seen.size() && i < 120; ++i) {
                vhphone::Page p;
                if (const auto* a = app(key)) a->fill(seen[i], p);
                frames(4);
                p = {};
                const auto* a = app(key);
                if (!a || !a->fill(seen[i], p)) continue;  // it may have nothing to show now
                ++pages;
                empty += p.title.empty() || p.items.empty();
                for (const auto& it : p.items) if (!it.open.empty() && std::find(seen.begin(), seen.end(), it.open) == seen.end()) seen.push_back(it.open);
                std::vector<int> acts;
                for (const auto& it : p.items) if (it.act >= 0 && it.why.empty() && it.kind != vhphone::Item::INPUT) acts.push_back(it.act);  // the phone never presses a field: it is written in
                if (round == 2) for (const auto& it : p.items) if (it.kind == vhphone::Item::INPUT && it.act >= 0 && it.why.empty()) a->type(it.act, "Ada 5");
                if (round && !acts.empty()) a->press(acts[static_cast<std::size_t>(pg.pick(static_cast<int>(acts.size())))], pg.pick(2) ? 1 : -1);
            }
        }
    std::string wrong;
    for (const auto& l : pg.lines) if (l.find(": error ") != std::string::npos && wrong.size() < 900) wrong += "\n    " + l.substr(0, 300);
    check("phone: every page of every app, buttons too", pages > 100 && empty == 0 && wrong.empty(), std::to_string(pages) + " pages, " + std::to_string(empty) + " empty" + wrong);
    std::string link;
    for (int i = 0; i < 40 && link.empty(); ++i) {  // it says "not now" while the wild game has nobody to play
        vhphone::Page p;
        pg.opened.clear();
        if (const auto* a = app("better-life:city-services.city"); a && a->fill("office:mvo", p))
            for (const auto& it : p.items) if (it.text == "Licences and papers" && it.act >= 0) { a->press(it.act, 0); link = pg.opened; break; }
        frames(2);
    }
    // To the wallet of Licence and wallet when that part runs (the wild game may have switched it on), else to Economy's papers.
    const std::string papers = app("better-life:licence.wallet") ? "better-life:licence.wallet " : "better-life:economy.papers ";
    check("phone: a link from one part to the app of another", link == papers, link);
    for (std::size_t i = 0; i < ph.mods().size(); ++i) ph.setOn(i, false);
    check("phone: the apps go with the mod", pg.phone.apps().empty(), std::to_string(pg.phone.apps().size()));
    printf("     (%zu apps, %d pages)\n", keys.size(), pages);
}

// ---- the panels: notes, lines, prompts and questions of a mod
void panelsOfAMod(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\panels";
    mods.put(L"panels\\ask\\main.lua", R"(
local page = vh.page("Ask")
local function heard(name) return function(id, why) vh.notify(name .. " " .. tostring(id) .. " " .. tostring(why)) end end
local open
page:action("Call", function() open = vh.call{name = "Kim", text = "Time?", on_answer = heard("call")}; vh.notify("id " .. tostring(open)) end)
page:action("Talk", function() vh.talk{name = "Jo", text = "Hm?", level = 4, options = {"One", {id = "gift", text = "A gift", right = "$50"}, {id = "no", text = "Off", why = "not now"}}, on_answer = heard("talk")} end)
page:action("Decide", function() vh.decide{title = "Sure?", text = "All of it", on_answer = heard("decide")} end)
page:action("Prompt", function() vh.prompt{text = "Open", at = {x = 1, y = 2, z = 3}, radius = 4, on_use = function() vh.notify("used") end} end)
page:action("Close", function() vh.note_close(open) end)
page:action("Notes", function()
  vh.note("plain"); vh.note{kind = "error", title = "Shop", text = "Closed", amount = "- $5"}
  vh.task_line("a", {left = "Way", mid = "1:00", progress = 2, warn = true}); vh.task_line("a")
  vh.notify("wrong " .. tostring(pcall(vh.note, {kind = "shout", text = "x"})) .. " " .. tostring(pcall(vh.talk, {name = "Jo", options = {{id = "x"}}, on_answer = print}))
    .. " " .. tostring(pcall(vh.prompt, {text = "no function"})) .. " " .. table.concat({vh.note_keys()}, ""))
end)
)");
    struct PanelGame : ScriptedGame {
        std::vector<vhnote::Note> notes;
        std::vector<vhnote::TaskLine> tasks;
        std::vector<std::string> ended;
        std::map<int, vhnote::Ask> asks;
        std::map<int, vhnote::Prompt> prompts;
        Vector3 place{};
        float reach = 0.f;
        int ids = 10;
        bool note(const vhnote::Note& n) override { return notes.push_back(n), true; }
        void taskLine(const vhnote::TaskLine& t) override { tasks.push_back(t); }
        void taskEnd(const std::string& key) override { ended.push_back(key); }
        int ask(vhnote::Ask a, Entity) override { return asks[++ids] = std::move(a), ids; }
        int prompt(vhnote::Prompt p, const Vector3* at, Entity, float r) override { if (at) place = *at; return reach = r, prompts[++ids] = std::move(p), ids; }
        void panelClose(int id) override { asks.erase(id), prompts.erase(id); }
        std::string panelKey(int i) override { return i == 0 ? "J" : i == 1 ? "N" : "E"; }
    } ag;
    lh::Host ah(ag);
    ah.loadAll(dir);
    lh::Mod* mod = modIn(ah, "ask");
    check("panels: the mod loads", mod && mod->on, mod ? mod->error : "none");
    if (mod && mod->on) {
        const auto press = [&](const char* label) {
            for (size_t i = 0; i < mod->pages[0].rows.size(); ++i)
                if (mod->pages[0].rows[i].label == label) return ah.select(ah.generation(), 0, 0, i), ah.frame();
        };
        press("Call");
        check("panels: a call reaches the game with its answers", ag.asks.size() == 1 && ag.asks.begin()->second.kind == vhnote::CALL && ag.asks.begin()->second.yes == "Yes" && ag.wasTold("id 11"));
        const auto answer = ag.asks[11].answer;
        answer("yes", "");
        check("panels: the answer waits for the mod's own turn", !ag.wasTold("call yes"));
        ah.frame();
        check("panels: then the mod hears it, once", ag.wasTold("call yes nil"));
        answer("no", ""), ah.frame();
        check("panels: a second answer is not passed on", !ag.wasTold("call no"));
        ag.asks.clear(), press("Talk");
        const vhnote::Ask t = ag.asks.begin()->second;
        check("panels: options with their own ids, prices and reasons", t.kind == vhnote::TALK && t.level == 3 && t.options.size() == 3 && t.options[0].id == "1" && t.options[1].right == "$50" && t.options[2].why == "not now");
        t.answer("", "timeout"), ah.frame();
        check("panels: no answer is nil and the reason", ag.wasTold("talk nil timeout"));
        ag.asks.clear(), press("Decide"), press("Call"), press("Close");
        check("panels: the mod takes a question back", ag.asks.size() == 1 && ag.asks.begin()->second.kind == vhnote::DECIDE);
        press("Prompt");
        check("panels: a prompt at a place", ag.prompts.size() == 1 && ag.place.y == 2.f && ag.reach == 4.f);
        if (!ag.prompts.empty()) ag.prompts.begin()->second.use(), ah.frame(), ag.prompts.begin()->second.use(), ah.frame();
        check("panels: it can be used again", std::count(ag.told.begin(), ag.told.end(), "used") == 2);
        press("Notes");
        check("panels: notes and their kinds", ag.notes.size() == 2 && ag.notes[0].kind == vhnote::INFO && ag.notes[1].error && ag.notes[1].amount == "- $5");
        check("panels: a line at the top, and its end", ag.tasks.size() == 1 && ag.tasks[0].progress == 1.f && ag.tasks[0].warn && ag.ended.size() == 1);
        check("panels: wrong calls are errors of the mod", ag.wasTold("wrong false") && ag.wasTold("JNE"));
        const auto late = ag.asks.empty() ? std::function<void(const std::string&, const std::string&)>{} : ag.asks.begin()->second.answer;
        ah.setOn(0, false);
        check("panels: gone with their mod", ag.asks.empty() && ag.prompts.empty());
        if (late) late("yes", ""), ah.frame();
        check("panels: an answer after that is dropped", !ag.wasTold("decide yes"));
    }
}

// ---- a mod's panel: help, status, settings, keys, set; a guide step that waits for an event
void modPanel(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\panel";
    mods.put(L"panel\\one\\main.lua", R"(
local n = 0
local page = vh.page("Panel")
page:status("Count", function() n = n + 1; return n end)
local cfg = page:settings({
  {id = "far", label = "Far", section = "Settings", min = 10, max = 50, step = 5, default = 20, unit = "m", help = "How far."},
  {id = "way", label = "Way", options = {"A", "B"}, default = 1, was = 2},
  {id = "on", label = "On", default = true, was = false},
  {id = "odd", label = "Odd", min = 1, max = 5, default = 3, was = "text"},
}, function(id, v) vh.notify("changed " .. id .. " " .. tostring(v)) end)
vh.notify(string.format("start %s %s %s %s", cfg.far, cfg.way, tostring(cfg.on), cfg.odd))
page:key("go", "Go", "NUMPAD5", function() vh.notify("went"); vh.emit("gone", {}) end)
page:key("none", "No key yet", nil, function() vh.notify("never") end)
page:action("Again", function() page:clear(); page:key("go", "Go", "NUMPAD5", function() vh.notify("went twice") end) end)
vh.notify("code " .. tostring(vh.key_code("NUMPAD5")) .. " " .. tostring(vh.key_code("CAKE")))
)");
    ScriptedGame pg;
    lh::Host ph(pg);
    ph.loadAll(dir);
    lh::Mod* one = modIn(ph, "one");
    const bool there = one && one->on && one->pages.size() == 1;
    check("panel: the mod loads", there, one ? one->error : "none");
    if (there) {
        auto& items = one->pages[0].rows;
        auto at = [&](const char* label) { for (size_t i = 0; i < items.size(); i++) if (items[i].label == label) return i; return size_t{999}; };
        check("panel: settings take the old value, or the default when it does not fit", pg.wasTold("start 20") && pg.wasTold(" 2 false 3"));
        check("panel: help belongs to its row", at("Far") != 999 && items[at("Far")].help == "How far.");
        ph.refresh(ph.generation(), 0, 0);
        check("panel: a status row is asked again", at("Count") != 999 && items[at("Count")].text && *items[at("Count")].text == "1");
        ph.select(ph.generation(), 0, 0, at("Back to the defaults"));
        check("panel: back to the defaults changes only what differs", pg.wasTold("changed way 1") && pg.wasTold("changed on true") && !pg.wasTold("changed far"));
        check("panel: key names", pg.wasTold("code 101 nil"));
        ph.hotkey(101);
        check("panel: the key row's key works", pg.wasTold("went"));
        ph.watch("gone");
        ph.hotkey(101), ph.frame();
        check("panel: a guide step sees the mod's event", ph.watchHit());
        const std::string why = ph.bindKey(ph.generation(), 0, 0, at("No key yet"), 101);
        check("panel: a key another row has is refused", !why.empty(), why);
        check("panel: a new key is taken", ph.bindKey(ph.generation(), 0, 0, at("No key yet"), 102).empty());
        ph.hotkey(102);
        check("panel: and works", pg.wasTold("never"));
        ph.select(ph.generation(), 0, 0, at("Again"));
        check("panel: building the page again leaves one key", one->keys.size() == 1, std::to_string(one->keys.size()));
    }
}

// ---- vh.meter, vh.on_stop, vh.delete, vh.weapon, vh.road_near
void newsOfAMod(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\news";
    mods.put(L"news\\one\\main.lua", R"(
vh.meter("a", "Alpha", 0.5, "food"); vh.meter("b", "Beta", 1)
vh.notify("too much " .. tostring(pcall(vh.meter, "c", "Gamma", 1.5)))
vh.notify("bad icon " .. tostring(pcall(vh.meter, "c", "Gamma", 1, "cake")))
vh.meter("b")
local gone = vh.spawn_vehicle(vh.find_model("Milk float"), {x = 0, y = 0, z = 0}, 0)
vh.notify("release " .. tostring(vh.release(gone)) .. " " .. tostring(vh.release(gone)))
local car = vh.spawn_vehicle(vh.find_model("Milk float"), {x = 0, y = 0, z = 0}, 0)
vh.notify("not its own " .. tostring(vh.release(vh.native("PLAYER::PLAYER_PED_ID"))))
vh.notify("delete " .. tostring(vh.delete(car)) .. " " .. tostring(vh.delete(car)))
vh.notify("story " .. tostring(vh.story_person(car)) .. " " .. tostring(vh.story_person(nil)))
vh.notify("weapon " .. tostring(vh.weapon(car)) .. " road " .. tostring(vh.road_near({x = 1, y = 2, z = 3})))
local clothes = vh.wears(car); vh.notify("wears " .. #clothes .. " " .. clothes[2])
local fit = vh.outfit(car); vh.notify("outfit " .. fit.pieces .. " " .. fit.known .. " " .. fit.warm .. " " .. tostring(fit.jacket) .. " " .. tostring(fit.mask) .. " " .. fit.uniform)
vh.notify("street " .. tostring(select("#", vh.street({x = 1804, y = 725, z = 3}))) .. " " .. table.concat({tostring((vh.street({x = 1804, y = 725, z = 3}))), select(3, vh.street({x = 1804, y = 725, z = 3})), select(4, vh.street({x = 1804, y = 725, z = 3}))}, ", "))
vh.notify("say " .. tostring(pcall(vh.say, car, "greet")) .. " " .. tostring(pcall(vh.say, car, "sing")))
vh.notify("lines " .. tostring(vh.say(car, "generic_greet", 2)) .. " " .. tostring(vh.say(car, 0x9C023ECA)) .. " " .. #vh.lines() .. " " .. tostring(pcall(vh.say, car, "greet", 100)))
local talks, number, word = vh.speaking(car); vh.notify("speaking " .. tostring(talks) .. " " .. number .. " " .. word)
vh.notify("last line " .. tostring(select(2, vh.last_line(car))) .. ", hush " .. tostring(vh.hush(car)) .. ", nobody " .. tostring(vh.speaking(nil)) .. " " .. tostring(vh.last_line(nil)))
vh.hotkey("K", function() vh.say(car, "greet") end)
vh.on_stop(function() vh.notify("stopped"); vh.native("ENTITY::SET_ENTITY_HEADING", car, 1.0) end)
vh.on_stop(function() error("the second one breaks") end)
vh.notify("hands " .. tostring(vh.hands_up(car)) .. " " .. tostring(vh.hands_up(car, 5000, car)) .. " " .. tostring(vh.hands_up(nil)) .. " " .. tostring(pcall(vh.hands_up, car, 0)) .. " " .. tostring(pcall(vh.hands_up, car, 30000)))
)");
    ScriptedGame ng;
    ng.models = {{0xB8317D5E60F9A24Cull, "Milk float", lh::VEHICLE}};
    ng.answers[0xD72BDB9D71FB0122ull] = {1};                     // PLAY_PED_AMBIENT_SPEECH_NATIVE takes it
    ng.answers[0x56C92433B5671DD7ull] = {0xFFFFFFFF9C023ECAull};  // the line now: only the low half counts
    ng.answers[0x897996699400483Dull] = {0x12345678ull};
    ng.answers[0x90F124F047413F35ull] = {1};                     // STOP_CURRENT_PLAYING_AMBIENT_SPEECH did it
    lh::Host nh(ng);
    nh.loadAll(dir);
    const auto& all = vhmeter::all();
    check("meter: set, changed and taken away", all.size() == 1 && std::string(all[0].label) == "Alpha" && all[0].icon == vhmeter::Food &&
                                                     std::fabs(all[0].value - 0.5f) < 0.001f);
    check("outfit: what the clothes are", ng.wasTold("outfit 3 2 0.5 true false police"));
    check("wears: the pieces of clothing as a list of positive numbers", ng.worn.size() == 2 && ng.worn[1] > 0x7FFFFFFFu && ng.wasTold("wears 2 " + std::to_string(ng.worn[1])));
    check("meter: values and icons are checked", ng.wasTold("too much false") && ng.wasTold("bad icon false"));
    check("delete: what the mod spawned, once", ng.wasTold("delete true false"));
    check("release: only what the mod spawned, once", ng.wasTold("not its own false") && ng.wasTold("release true false") && ng.letGo.size() == 1 && ng.letGo[0] == ng.made[0].thing);
    check("story_person: asks the game, nobody is nobody", ng.wasTold("story true false"));
    check("hands_up: somebody, nobody, times that cannot be", ng.wasTold("hands true true false false false"));
    std::vector<std::vector<uint64_t>> raised;
    for (const auto& c : ng.asked) if (c.first == 0x865806EF0D154CE6ull) raised.push_back(c.second);
    const uint64_t forGood = 0xFFFFFFFFull;  // -1 in the low half of a cell
    const Entity who = ng.made.size() == 2 ? ng.made[1].thing : Entity{};
    check("hands_up: person, milliseconds, towards, the whole time, no flags", raised.size() == 2 && raised[0] == std::vector<uint64_t>{who.a, who.b, 10000, 0, 0, forGood, 0} && raised[1] == std::vector<uint64_t>{who.a, who.b, 5000, who.a, who.b, forGood, 0}, std::to_string(raised.size()));
    check("weapon and road_near: nil when the game gives nothing", ng.wasTold("weapon nil road nil"));
    check("street: four values, nil without a road, the part of town from the map", ng.wasTold("street 4 nil, Ocean Beach, Vice Beach"));
    check("say: a known line, no other", ng.wasTold("say true false"), ng.told.empty() ? "" : ng.told.back());
    check("say: the game's own name, its number, a take", ng.wasTold("lines true true " + std::to_string(std::size(vhspeech::kLines)) + " false"));
    check("speaking: the line, by number and name", ng.wasTold("speaking true 2617392842 generic_greet"));
    check("last_line without a name, hush, nobody", ng.wasTold("last line nil, hush true, nobody false nil"));
    uint64_t asked[3] = {};
    int said = 0;
    for (const auto& c : ng.asked) if (c.first == 0xD72BDB9D71FB0122ull && said < 3) {
        const uint64_t* q = reinterpret_cast<const uint64_t*>(c.second[2]);
        asked[said++] = q[3];
        check("say: the request as the game's scripts fill it", q[2] == 0x9C023ECAu && q[4] == 0x400000000ull && q[5] == 2 && q[8] == 0x0001010100000002ull && !q[0] && !q[1] && !q[9]);
    }
    check("say: any take, or the one asked for", asked[0] == 0xA7D938A5FFFFFFFFull && asked[1] == 0xA7D938A500000002ull);
    // At most eight a second, by the clock that vh.say looks at. The test looks at it before and after: only what is sure between the two
    // looks is judged, so it does not matter where, or for how long, the computer stands still.
    const auto greets = [&](int often) {  // how many of them reach the game
        const int before = ng.timesAsked(0xD72BDB9D71FB0122ull);
        for (int i = 0; i < often; ++i) nh.hotkey('K');
        return ng.timesAsked(0xD72BDB9D71FB0122ull) - before;
    };
    uint64_t first = 0, last = GetTickCount64();
    int through = 0;
    do {
        while (GetTickCount64() - last < 1000) Sleep(20);  // all eight places are free again
        first = GetTickCount64(), through = greets(9), last = GetTickCount64();
    } while (last - first >= 1000);  // too slow to say anything about one second: once more
    check("say: at most eight a second", through == 8, std::to_string(through) + " of 9");
    uint64_t look = 0;
    do Sleep(20), look = GetTickCount64(), through = greets(1); while (!through && look - last < 1000);
    check("say: after that second there is room again, not before", through == 1 && GetTickCount64() - first >= 1000, std::to_string(GetTickCount64() - first) + " ms");
    // the names are right: the seven numbers heard in the game, and the sounds of the greeting's three takes
    static_assert(vhspeech::half("generic_greet") == 0x9C023ECAu && vhspeech::half("greet_friendly") == 0x9123729Au && vhspeech::half("challenge_threaten") == 0x7544FF0Bu &&
                  vhspeech::half("thanks_friendly") == 0x697B520Fu && vhspeech::half("goodbye_response") == 0x9AE2B3FCu && vhspeech::half("insult_response") == 0xA2BF3AD2u &&
                  vhspeech::half("generic_agree") == 0x8A9AE125u);
    static_assert((vhspeech::full("generic_greet_01") & 0x1FFFFFFFu) == 0x0F70B760u && (vhspeech::full("generic_greet_02") & 0x1FFFFFFFu) == 0x1D66534Bu &&
                  (vhspeech::full("generic_greet_03") & 0x1FFFFFFFu) == 0x0A1BECB5u && vhspeech::full("jason") == 0x257E5BACu && vhspeech::full("lucia") == 0x2FE5AF54u);
    static_assert(vhspeech::find("greet") == 0x9C023ECAu && !vhspeech::find("sing") && !vhspeech::find("no spaces_here") && !vhspeech::find("Upper_case"));
    const std::size_t calls = ng.asked.size();
    nh.setOn(0, false);
    check("on_stop: runs before the mod goes, may call the game; a broken one stops nothing",
          ng.wasTold("stopped") && ng.asked.size() > calls && !nh.mods()[0]->on && nh.mods()[0]->switchedOff && vhmeter::all().empty());
}

// ---- manifest permissions, the script manager's log, live reload
void permissionsAndLog(const TempFolder& mods) {
    const std::wstring perm = mods.path().wstring() + L"\\perm";
    mods.put(L"perm\\limited\\manifest.ini", "name = Limited\npermissions = natives, wings\n");
    mods.put(L"perm\\limited\\main.lua", R"(
local ok1, e1 = pcall(vh.cash_add, 100)
local ok2, e2 = pcall(vh.spawn_vehicle, "x")
local ok3 = pcall(vh.native, "PLAYER::PLAYER_PED_ID")
vh.log("hello from limited")
vh.notify("limited cash=" .. tostring(ok1) .. " spawn=" .. tostring(ok2) .. " native=" .. tostring(ok3) .. " | " .. tostring(e1))
)");
    mods.put(L"perm\\open\\main.lua", "local ok = pcall(vh.cash, nil)\nvh.notify('open has cash_add=' .. tostring(vh.has('cash_add')))\n");
    ScriptedGame pg;
    pg.answers[0x6471F11FF69D8A77ull] = {5, 6};
    lh::Host ph(pg);
    ph.loadAll(perm);
    lh::Mod* lim = modIn(ph, "limited");
    check("permissions: the manifest's list is read, unknown names are left out",
          lim && lim->permsDeclared && lim->perms.size() == 1 && lim->perms[0] == "natives" && pg.wasLogged("asks for the permission \"wings\", which there is not"));
    check("permissions: a call it did not ask for fails with what to add",
          pg.wasTold("limited cash=false spawn=false native=true") && pg.wasTold("needs \"permissions = cash\""));
    check("permissions: without a permissions line everything stays allowed (older mods)",
          pg.wasTold("open has cash_add=true") && pg.wasLogged("open: no permissions line"));
    check("script manager: vh.log lines are kept for the mod", lim && !lim->logTail.empty() && lim->logTail.back() == "hello from limited");
    check("live reload: nothing changed right after the load", ph.changed().empty());
    mods.put(L"perm\\limited\\main.lua", "vh.notify('limited v2 runs')\nerror('second version breaks')\n");
    const auto changed = ph.changed();
    check("live reload: a saved main.lua is seen", changed.size() == 1 && ph.mods()[changed[0]]->folder == "limited");
    if (changed.size() == 1) ph.setOn(changed[0], true);
    lim = modIn(ph, "limited");
    check("live reload: the new version runs, its error is in the manager's log with the trace",
          pg.wasTold("limited v2 runs") && lim && !lim->on && lim->logTail.size() == 1 &&
              has(lim->logTail[0], "limited/main.lua:2: second version breaks") && has(lim->logTail[0], "stack traceback") && !has(lim->error, "stack traceback"),
          lim ? lim->error : "");
    check("live reload: unchanged after the reload", ph.changed().empty());
}

// ---- the pause, the store's writes, a UTF-8 mark in front of files, faults named, costs, one scan for all
void pauseAndCosts(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\rest";
    mods.put(L"rest\\calm\\manifest.ini", "\xEF\xBB\xBFname = Calm\npermissions = natives\n");
    mods.put(L"rest\\calm\\store.json", "\xEF\xBB\xBF{\"kept\": 5}");
    mods.put(L"rest\\calm\\main.lua", R"(
local frames = 0
vh.on_frame(function() frames = frames + 1 end)
vh.after(1000, function() vh.notify("calm timer at " .. vh.ticks()) end)
vh.on("ask", function()
  vh.notify("calm frames " .. frames .. " paused " .. tostring(vh.paused()))
  vh.store.set("one", frames); vh.store.set("two", "set in the pause")
end)
vh.notify("kept " .. tostring(vh.store.get("kept")))
)");
    mods.put(L"rest\\busy\\main.lua", "\xEF\xBB\xBFvh.on('boom', function() vh.native('PLAYER::PLAYER_PED_ID'); vh.native('PLAYER::PLAYER_PED_ID') end)\n");
    ScriptedGame rg;
    const uint64_t loaded = rg.clock;
    lh::Host rh(rg);
    rh.loadAll(dir);
    lh::Mod* calm = modIn(rh, "calm");
    check("a UTF-8 mark in front of manifest.ini, main.lua and store.json does no harm",
          calm && calm->on && calm->name == "Calm" && modIn(rh, "busy")->on && rg.wasTold("kept 5") && !fs::exists(dir + L"\\calm\\store.json.bad"));
    auto step = [&](uint64_t ms) { rg.clock += ms, rh.frame(); };
    step(100);
    rg.standing = true;                            // the pause screen: the clock stands, only events are handed out
    rh.event("ask", "null");
    for (int i = 0; i < 50; ++i) rh.frame(true);
    check("pause: events are answered, nothing else runs, vh.paused says so", rg.wasTold("calm frames 1 paused true") && !rg.wasTold("calm timer"));
    std::string kept;
    if (FILE* f = _wfopen((dir + L"\\calm\\store.json").c_str(), L"rb")) { char b[512]; const size_t n = fread(b, 1, sizeof(b), f); kept.assign(b, n), fclose(f); }
    check("pause: what a mod saves there is on the disk although its clock stands", kept.find("set in the pause") != std::string::npos, kept);
    rg.standing = false;
    for (int i = 0; i < 10; ++i) step(100);
    check("pause: afterwards the timers go on where they stood", rg.wasTold("calm timer at " + std::to_string(loaded + 1000)), rg.told.back());
    rg.faulting = true;
    rh.event("boom", "null"), step(100);
    rg.faulting = false;
    int told = 0;
    for (const auto& l : rg.lines) told += l.find("busy/main.lua:1:") != std::string::npos && l.find("PLAYER::PLAYER_PED_ID") != std::string::npos;
    check("a native that faults is named once with mod and line, the mod goes on", told == 1 && modIn(rh, "busy")->on, std::to_string(told));
    const std::string costs = rh.costs();
    check("costs: every running mod with its time and natives", costs.find("calm ") != std::string::npos && costs.find("busy ") != std::string::npos && costs.find(" natives") != std::string::npos, costs);
    check("costs: start again after they were asked", rh.costs().empty());
}

// a mod that catches the endless loop itself (Better Life's loader) goes on; one that loops again in the catch does not
void caughtLoops(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\loops";
    mods.put(L"loops\\wise\\main.lua", "vh.after(10, function() local ok, why = pcall(function() while true do end end) vh.notify('caught ' .. tostring(why)) end)\n");
    mods.put(L"loops\\mule\\main.lua", "vh.after(10, function() while true do pcall(function() while true do end end) end end)\n");
    ScriptedGame lg;
    lh::Host loops(lg);
    loops.loadAll(dir);
    for (int i = 0; i < 5; ++i) lg.clock += 20, loops.frame();
    check("endless loop: a mod that catches it has the steps to stop the part", lg.wasTold("too much work in one go") && modIn(loops, "wise")->on);
    check("endless loop: catching it again and again does not go on for ever", !modIn(loops, "mule")->on);
}

// an error ends a mod in the middle of something: vh.on_stop puts things back, the screen gets light again
void errorMidway(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\midway";
    mods.put(L"midway\\frozen\\main.lua", R"(
vh.on_stop(function() vh.notify("thawed") end)
vh.after(10, function() vh.dim(1, 300, "Moving"); vh.wait(10); vh.store.set("seen", 1); error("no ground") end)
)");
    mods.put(L"midway\\worse\\main.lua", R"(
local undone = 0
vh.on_stop(function() undone = undone + 1; vh.notify("undone " .. undone) end)
vh.on_stop(function() error("the way back breaks too") end)
vh.on_stop(function() vh.notify("reached all the same") end)
vh.after(10, function() error("first") end)
)");
    ScriptedGame mg;
    lh::Host half(mg);
    half.loadAll(dir);
    for (int i = 0; i < 6; ++i) mg.clock += 20, half.frame();
    const lh::Mod* f = modIn(half, "frozen");
    check("an error in the middle: vh.on_stop runs, the screen gets light, the first error is the one shown",
          !f->on && mg.wasTold("thawed") && mg.dimmed == 0.f && f->error.find("no ground") != std::string::npos, f->error);
    const lh::Mod* w = modIn(half, "worse");
    int undone = 0;
    for (const auto& n : mg.told) undone += n.find("undone ") != std::string::npos;
    check("an error in the middle: a broken vh.on_stop is logged and nothing runs twice",
          !w->on && undone == 1 && mg.wasTold("reached all the same") && w->error.find("first") != std::string::npos &&
              mg.wasLogged("its vh.on_stop failed too"), std::to_string(undone));
    half.setOn(0, false), half.setOn(1, false);
    for (const auto& n : mg.told) undone += n.find("undone ") != std::string::npos;
    check("an error in the middle: switching it off afterwards does not clean up again", undone == 2, std::to_string(undone));
}

void savingTheStore(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\save", file = dir + L"\\one\\store.json";
    mods.put(L"save\\one\\main.lua", R"(
vh.on("five", function() for i = 1, 5 do vh.store.set("n" .. i, i) end end)
vh.on("one", function() vh.store.set("late", true) end)
)");
    auto text = [&] {
        std::string t;
        if (FILE* f = _wfopen(file.c_str(), L"rb")) { char b[512]; const size_t n = fread(b, 1, sizeof(b), f); t.assign(b, n), fclose(f); }
        return t;
    };
    ScriptedGame sg;
    lh::Host sh(sg);
    sh.loadAll(dir);
    sh.event("five", "null"), sh.frame();
    check("store: the first change is on the disk at once, the others wait", text() == "{\"n1\":1}", text());
    sg.clock += 500, sh.frame();
    check("store: they wait a second at most", text() == "{\"n1\":1}", text());
    sg.clock += 600, sh.frame();
    check("store: and are written together", text().find("\"n5\":5") != std::string::npos && text().find("\"n2\":2") != std::string::npos, text());
    sg.clock += 5000;
    const HANDLE lock = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);  // a virus scanner has it
    sh.event("one", "null"), sh.frame();
    check("store: a file in use does not end the mod", sh.mods()[0]->on && sg.wasLogged("store.json: the file could not be written, it is tried again") &&
                                                           !fs::exists(file + L".part"));
    CloseHandle(lock);
    sg.clock += 1500, sh.frame();
    check("store: written as soon as it can be", text().find("late") != std::string::npos, text());
    sh.event("five", "null"), sh.frame();
    sg.clock += 10, sh.event("one", "null"), sh.frame();
    sh.setOn(0, false);
    check("store: switching the mod off writes what waits", text().find("\"n5\":5") != std::string::npos, text());
}

void oneScan() {
    lh::SharedScan scan;
    auto fill = [&](uint64_t now, float r) {  // people every 10 m
        const float reach = scan.start(now, r);
        for (int i = 1; i <= 12; ++i) if (i * 10.f <= reach) scan.list.push_back({i * 10.f, Entity{static_cast<uint64_t>(i), 0}});
    };
    std::vector<Entity> out;
    int scans = 0;
    const float radii[] = {120, 60, 80, 45, 50, 70, 6};
    for (uint64_t now = 1000; now < 3000; now += 50)  // seven mods, twenty ticks a second, two seconds
        for (float r : radii) {
            if (scan.due(now, r)) fill(now, r), ++scans;
            scan.cut(r, 48, &out);
            if (out.size() != static_cast<size_t>(r / 10)) scans += 1000;
        }
    check("one scan: seven mods with seven radii share it (8 in two seconds, was 280)", scans <= 9, std::to_string(scans));
    scan.cut(120, 3, &out);
    check("one scan: at most as many as asked, nearest first", out.size() == 3 && out[0].a == 1 && out[2].a == 3);
    for (uint64_t now = 3000; now < 8000; now += 50) if (scan.due(now, 20)) fill(now, 20);
    check("one scan: small again when nobody asks for more", scan.reach == 20.f, std::to_string(scan.reach));
    check("one scan: a wider question is answered at once", scan.due(8000, 90));
}

void talkingToPeople(const TempFolder& mods) {
    const std::wstring dir = mods.path().wstring() + L"\\talk";
    mods.put(L"talk\\a\\main.lua", R"(
vh.on_talk(function(ped) vh.notify("a asked"); if ped == nil then error("nobody") end return false end)
vh.on("broken", function() vh.on_talk(function() error("no words") end) end)
vh.on("mine", function() vh.on_talk(function() vh.notify("a took them") return true end) end)
vh.on("silent", function() vh.on_talk(nil) end)
vh.on("words", function() vh.notify(vh.translate("Back") .. "|" .. vh.translate("Nobody wrote this down")); vh.notify(tostring(pcall(vh.on_talk, 5))) end)
)");
    mods.put(L"talk\\b\\main.lua", R"(
vh.on("take", function() vh.on_talk(function(ped) vh.notify("b took them"); return true end) end)
)");
    ScriptedGame tg;
    lh::Host th(tg);
    th.loadAll(dir);
    const Entity who{7, 9};
    auto tell = [&](const char* name) { tg.told.clear(), th.event(name, "null"), th.frame(); };
    check("on_talk: a mod that says no leaves the person to the menu", !th.talkTo(who) && tg.wasTold("a asked"));
    tell("take");
    check("on_talk: the next one is asked, the first that says yes has them", th.talkTo(who) && tg.wasTold("a asked") && tg.wasTold("b took them"));
    tell("mine");
    check("on_talk: when one has them the next is not asked", th.talkTo(who) && tg.wasTold("a took them") && !tg.wasTold("b took them"));
    tell("silent");
    check("on_talk: nil takes it back", th.talkTo(who) && !tg.wasTold("a asked") && tg.wasTold("b took them"));
    tell("words");
    check("translate: a text without a translation stays as it is; on_talk wants a function", tg.wasTold("Back|Nobody wrote this down") && tg.wasTold("false"));
    tell("broken");
    check("on_talk: an error there does not keep the others from it", th.talkTo(who) && tg.wasTold("b took them"));
    th.setOn(0, false), th.setOn(1, false);
    check("on_talk: a mod that is off takes nobody", !th.talkTo(who));
}

}  // namespace

int main(int count, char** given) {
    source = count > 1 ? fs::path(given[1]) : fs::path(__FILE__).parent_path().parent_path();
    // one that throws, or does what Windows ends programs for, has failed; the next ones still run
    const auto group = [](const char* name, auto&& run) {
        try { run(); } catch (const std::exception& e) { check(std::string(name) + ": to its end", false, e.what()); }
        catch (...) { check(std::string(name) + ": to its end", false, "an exception of Windows"); }
    };
    const TempFolder mods{"vinco-luatest"};
#define GROUP(name) group(#name, name)
#define BLOCK(name) group(#name, [&] { name(mods); })
    GROUP(lifeOfAMod), GROUP(versions), GROUP(errors);
    GROUP(sandbox), GROUP(limits);
    GROUP(rows), GROUP(spawning), GROUP(reload);
    GROUP(switching), GROUP(files), GROUP(oddFolders);
    GROUP(cells), GROUP(natives);
    GROUP(belongings), GROUP(events), GROUP(smallRules), GROUP(texts);
    GROUP(pageAndTable), GROUP(table);
    BLOCK(switchesAndTime);
    BLOCK(builtInMods), BLOCK(anythingGoes), BLOCK(phoneApps);
    BLOCK(panelsOfAMod), BLOCK(modPanel), BLOCK(newsOfAMod);
    BLOCK(permissionsAndLog), BLOCK(pauseAndCosts), BLOCK(caughtLoops);
    BLOCK(errorMidway), BLOCK(savingTheStore), GROUP(oneScan), BLOCK(talkingToPeople);
    return vtest::finish("luatest");
}
