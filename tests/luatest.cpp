// Lua mods without the game: menu/luahost.cpp with a stand-in game. Writes test mods into a temp folder, then checks
// load, the menu items, hotkeys, frames, files, reload, a failing mod turned off alone (file and line in the log), and
// the sandbox. build/Release/luatest.exe; prints PASS or FAIL.
#include <windows.h>

#include <cstdio>
#include <cmath>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "../menu/luahost.h"

namespace {

int g_fail, g_pass;
void check(const char* what, bool ok, const std::string& detail = "") {
    printf("%s %s%s%s\n", ok ? "pass" : "FAIL", what, ok || detail.empty() ? "" : ": ", ok ? "" : detail.c_str());
    (ok ? g_pass : g_fail)++;
}

struct FakeGame : lh::Game {
    std::vector<std::string> notes, logs;
    std::vector<std::pair<uint64_t, std::vector<uint64_t>>> calls;
    std::map<uint64_t, std::vector<uint64_t>> results;  // native id -> result cells
    std::vector<uint64_t> spawned;
    uint64_t now = 1000;
    bool native(uint64_t id, const uint64_t* cells, int n, uint64_t* ret, std::string* why) override {
        if (id == 0x1111111111111111ull) return *why = "not in this game", false;
        calls.push_back({id, std::vector<uint64_t>(cells, cells + n)});
        auto r = results.find(id);
        for (int i = 0; i < 4; i++) ret[i] = r != results.end() && i < static_cast<int>(r->second.size()) ? r->second[i] : 0;
        return true;
    }
    void notify(const std::string& t) override { notes.push_back(t); }
    void log(const std::string& t) override { logs.push_back(t); }
    bool spawn(lh::ModelKind, uint64_t model, Vector3, float, Entity* out) override {
        if (model != 0xABCDEF0123ull) return false;
        spawned.push_back(model);
        out->a = 7, out->b = 9;
        return true;
    }
    bool modelInfo(uint64_t key, std::string* name, lh::ModelKind* kind) override {
        if (key != 0xABCDEF0123ull) return false;
        *name = "Test car", *kind = lh::VEHICLE;
        return true;
    }
    bool findModel(const std::string& name, uint64_t* key, lh::ModelKind* kind) override {
        if (name != "Test car") return false;
        *key = 0xABCDEF0123ull, *kind = lh::VEHICLE;
        return true;
    }
    std::vector<uint32_t> parts(Entity, bool* full) override { return *full = true, std::vector<uint32_t>{11, 22}; }
    bool addPart(Entity, uint32_t id) override { return id == 33; }
    bool removePart(Entity, uint32_t id) override { return id == 11; }
    uint64_t session() override { return 0x1234567890ull; }
    uint64_t ticks() override { return now; }
    uint32_t ver = 0x000900;
    uint32_t version() override { return ver; }
    // VINCO: markers and weapons (ViceHook 0.12-0.16's API)
    std::map<int, Vector3> markers;
    int nextMarker = 100;
    std::vector<uint32_t> weapons;
    int markerAdd(Vector3 pos, uint32_t, Entity) override { return markers[++nextMarker] = pos, nextMarker; }
    bool markerMove(int id, Vector3 pos) override { return markers.count(id) ? (markers[id] = pos, true) : false; }
    bool markerRemove(int id) override { return markers.erase(id) != 0; }
    bool giveWeapon(Entity, uint32_t w) override { return weapons.push_back(w), true; }
    int64_t wallet = 100;
    float dimTo = -1.f;
    std::string dimText;
    int64_t cash() override { return wallet; }
    bool cashAdd(int64_t a, std::string* why) override {
        if (wallet + a > 20000) return *why = "Wallet: full", false;
        return wallet += a, *why = "Wallet: added", true;
    }
    bool cashTake(int64_t a, std::string* why) override {
        if (wallet < a) return *why = "Wallet: not enough cash", false;
        return wallet -= a, *why = "Wallet: took", true;
    }
    void dim(float a, uint32_t, const std::string& c) override { dimTo = a, dimText = c; }
    bool keyDown(int vk) override { return vk == 'S'; }
    // VINCO 2026-12-19: the game's hint box, tips and toasts, and guides
    std::vector<std::string> hints;
    std::vector<std::vector<std::string>> guides;
    int hudHint(const std::string& t, const std::string& b, float s) override { return hints.push_back(t + "|" + b + "|" + std::to_string(int(s))), 7; }
    int hudNotice(int kind, const std::string& t, float) override { return hints.push_back(std::to_string(kind) + "|" + t), kind == 4 ? 8 : 0; }
    bool guide(const std::string& t, const std::vector<std::string>& steps) override {
        guides.push_back(steps);
        guides.back().insert(guides.back().begin(), t);
        return true;
    }

    // VINCO 2026-12-20: route arrows - a straight route north, the screen: x right, further north higher up
    std::vector<lh::RoutePoint> route;
    int arrows = 0;
    float lastAngle = -1.f;
    bool gpsRoute(float ahead, float, std::vector<lh::RoutePoint>* out) override {
        for (auto& r : route)
            if (r.dist <= ahead) out->push_back(r);
        return !route.empty();
    }
    bool worldToScreen(Vector3 p, float* sx, float* sy) override {
        if (p.y < 0.f) return false;  // behind the camera
        return *sx = 0.5f + p.x / 100.f, *sy = 0.9f - p.y / 400.f, true;
    }
    void drawArrow(float, float, float, float angle, float) override { ++arrows, lastAngle = angle; }
    std::vector<lh::Arrow3d> arrows3d;
    void drawArrow3d(const lh::Arrow3d& a) override { arrows3d.push_back(a); }

    bool noted(const std::string& s) const {
        for (auto& n : notes)
            if (n.find(s) != std::string::npos) return true;
        return false;
    }
    bool logged(const std::string& s) const {
        for (auto& n : logs)
            if (n.find(s) != std::string::npos) return true;
        return false;
    }
};

std::wstring g_root;
void put(const std::wstring& rel, const std::string& text) {
    std::wstring path = g_root + L"\\" + rel;
    CreateDirectoryW(path.substr(0, path.rfind(L'\\')).c_str(), nullptr);
    FILE* f = _wfopen(path.c_str(), L"wb");
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
}
bool exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

lh::Mod* find(lh::Host& h, const char* folder) {
    for (auto& m : h.mods())
        if (m->folder == folder) return m.get();
    return nullptr;
}

size_t index(lh::Host& h, const char* folder) {
    for (size_t i = 0; i < h.mods().size(); i++)
        if (h.mods()[i]->folder == folder) return i;
    return SIZE_MAX;
}

const char* kAlpha = R"(
local page = vh.page("Alpha")
local runs, frames = 0, 0
page:action("Run", function() runs = runs + 1 vh.notify("ran " .. runs) end)
page:toggle("Flag", false, function(on) vh.notify("flag " .. tostring(on)) end)
page:choice("Pick", {"one", "two", "three"}, 2, function(i) vh.notify("picked " .. i) end)
local sub = vh.page("Alpha more")
page:link("More", sub)
sub:info("hello")
vh.hotkey("F7", function() vh.notify("F7 pressed") end)
vh.on_frame(function() frames = frames + 1 end)
page:action("Frames", function() vh.notify("frames " .. frames) end)
page:action("Save", function() vh.write_file("data.txt", "count=" .. runs) end)
page:action("Load", function() vh.notify("file " .. tostring(vh.read_file("data.txt"))) end)
page:action("Natives", function()
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
  vh.native("ENTITY::SET_ENTITY_HEADING", me, 1.5)
  vh.notify(string.format("at %.1f %.1f %.1f %s", at.x, at.y, at.z, tostring(me ~= nil)))
end)
page:action("Spawn", function()
  local key = vh.find_model("Test car")
  local car = vh.spawn_vehicle(key, {x = 1, y = 2, z = 3}, 0.5)
  local name, kind = vh.model_name(key)
  local parts, full = vh.vehicle_parts(car)
  vh.notify(string.format("spawned %s %s %d parts %s %s", name, kind, #parts, tostring(vh.add_part(car, 33)),
    tostring(vh.spawn_vehicle(5, {x = 0, y = 0, z = 0}))))
  vh.notify(string.format("full %s removed %s %s session %X", tostring(full), tostring(vh.remove_part(car, 11)),
    tostring(vh.remove_part(car, 12)), vh.session()))
end)
page:action("Ask", function() vh.ask_text("Name it", "start", function(t) vh.notify("named " .. t) end) end)
page:action("Open", function() sub:open() vh.back() end)
vh.notify("alpha " .. vh.mod.name .. " " .. vh.mod.version .. " on " .. vh.version())
)";

}  // namespace

int main() {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    g_root = std::wstring(tmp) + L"vh-luatest-" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(g_root.c_str(), nullptr);
    std::wstring scripts = g_root + L"\\scripts";
    CreateDirectoryW(scripts.c_str(), nullptr);

    put(L"scripts\\alpha\\manifest.ini", "# test\nname = Alpha Mod\nversion = 1.2.3\nauthor = Tester\nmin_vicehook = 0.9.0\n");
    put(L"scripts\\alpha\\main.lua", kAlpha);
    // Fails on its third frame.
    put(L"scripts\\gamma\\main.lua", "local n = 0\nvh.page('Gamma'):info('x')\nvh.on_frame(function()\n  n = n + 1\n  if n == 3 then error('boom') end\nend)\n");
    put(L"scripts\\delta\\main.lua", "local x = 1\nlocal = 2\n");                       // syntax error, line 2
    put(L"scripts\\epsilon\\main.lua", "local t = nil\n\nprint(t.field)\n");             // runtime error at load, line 3
    put(L"scripts\\newer\\manifest.ini", "name = Newer\nmin_vicehook = 9.0.0\n");
    put(L"scripts\\newer\\main.lua", "vh.notify('newer ran')\n");
    put(L"scripts\\noscript\\readme.txt", "not a mod\n");
    std::string marker = "C:\\Windows\\Temp\\vh-luatest-os-execute.txt";
    DeleteFileA(marker.c_str());
    put(L"scripts\\sandbox\\main.lua", R"(
local r = {}
local function try(name, f) local ok, e = pcall(f) r[#r + 1] = name .. "=" .. (ok and "allowed" or "blocked") end
try("os.execute", function() os.execute("echo x > C:\\Windows\\Temp\\vh-luatest-os-execute.txt") end)
try("io.open", function() io.open("C:\\Windows\\win.ini") end)
try("io.popen", function() io.popen("dir") end)
try("package.loadlib", function() package.loadlib("kernel32.dll", "*") end)
try("require", function() require("os") end)
try("debug", function() debug.getinfo(1) end)
try("dofile", function() dofile("x.lua") end)
try("loadfile", function() loadfile("x.lua") end)
try("bytecode", function() assert(load(string.dump(function() end))) end)
try("text load", function() assert(load("return 1"))() end)
try("parent folder", function() vh.write_file("../escape.txt", "x") end)
try("absolute path", function() vh.read_file("C:\\Windows\\win.ini") end)
try("subfolder", function() vh.write_file("sub\\x.txt", "x") end)
try("device", function() vh.write_file("CON", "x") end)
try("own file", function() vh.write_file("ok.txt", "fine") end)
try("unknown native", function() vh.native("ENTITY::NO_SUCH_NATIVE") end)
try("wrong argument count", function() vh.native("PLAYER::PLAYER_PED_ID", 1) end)
vh.notify("sandbox " .. table.concat(r, " "))
)");
    // A finalizer that calls the game when the state closes (a reload, or a DLL unload off the script thread).
    put(L"scripts\\zgc\\main.lua", "setmetatable({}, {__gc = function() vh.native('PLAYER::PLAYER_PED_ID') end})\n");
    put(L"scripts\\zloop\\main.lua", "vh.page('Loop'):action('Spin', function() while true do end end)\n");
    put(L"scripts\\zmem\\main.lua", "vh.page('Mem'):action('Eat', function() local t = {} for i = 1, 1e9 do t[i] = string.rep('x', 1000) .. i end end)\n");
    put(L"scripts\\zexec\\main.lua", "vh.on_frame(function() os.execute('echo x > C:\\\\Windows\\\\Temp\\\\vh-luatest-os-execute.txt') end)\n");

    FakeGame g;
    g.results[0x6471F11FF69D8A77ull] = {5, 6};  // PLAYER_PED_ID: entity 5:6
    float xyz[4] = {10.5f, -20.25f, 30.f, 0};
    uint64_t v2[2];
    memcpy(v2, xyz, 16);
    g.results[0x6C660BB25792A0F9ull] = {v2[0], v2[1]};  // GET_ENTITY_COORDS
    lh::Host h(g);

    // ---- load
    int running = h.loadAll(scripts);
    check("load: the mods with a main.lua are listed (not noscript)", h.mods().size() == 10, std::to_string(h.mods().size()));
    lh::Mod* alpha = find(h, "alpha");
    check("load: alpha runs, with its manifest", alpha && alpha->on && alpha->name == "Alpha Mod" && alpha->version == "1.2.3" &&
                                                  alpha->author == "Tester");
    check("load: alpha's main.lua ran", g.noted("alpha Alpha Mod 1.2.3 on 0.9.0"));
    check("load: alpha made 2 pages with its items", alpha && alpha->pages.size() == 2 && alpha->pages[0].items.size() == 11);
    check("load: a mod that needs a newer ViceHook is not run", !find(h, "newer")->on && !g.noted("newer ran") &&
                                                                 find(h, "newer")->error.find("needs ViceHook 9.0.0") != std::string::npos);
    check("load: the log counts the mods", g.logged("Lua mods: ") && running == 7, std::to_string(running));
    check("load: the menu is told to build the pages", h.takeDirty());

    // ---- error isolation: file and line in the log, the mod alone turned off
    check("error: a syntax error turns delta off with file and line", !find(h, "delta")->on && g.logged("delta/main.lua:2:"));
    check("error: an error at load turns epsilon off with file and line", !find(h, "epsilon")->on && g.logged("epsilon/main.lua:3:"));
    check("error: the player is told", g.noted("Lua mod epsilon turned off: epsilon/main.lua:3:"));
    for (int i = 0; i < 5; i++) h.frame();
    check("error: gamma fails on its third frame, with file and line", !find(h, "gamma")->on && g.logged("gamma/main.lua:5: boom"));
    check("error: the log has a traceback", g.logged("stack traceback"));
    check("error: gamma's pages are gone from the menu", find(h, "gamma")->pages.empty());
    h.select(h.generation(), 0, 0, 4);  // alpha: Frames
    check("error: alpha still runs every frame", g.noted("frames 5"));

    // ---- the sandbox
    std::string box;
    for (auto& n : g.notes)
        if (n.rfind("sandbox ", 0) == 0) box = n;
    for (const char* blocked : {"os.execute", "io.open", "io.popen", "package.loadlib", "require", "debug", "dofile",
                                "loadfile", "bytecode", "parent folder", "absolute path", "subfolder", "device",
                                "unknown native", "wrong argument count"})
        check((std::string("sandbox blocks ") + blocked).c_str(), box.find(std::string(blocked) + "=blocked") != std::string::npos, box);
    check("sandbox allows a text chunk and the mod's own file",
          box.find("text load=allowed") != std::string::npos && box.find("own file=allowed") != std::string::npos);
    check("sandbox: nothing was written outside the mod folder", !exists(scripts + L"\\escape.txt") && !exists(g_root + L"\\escape.txt"));
    check("sandbox: the mod's own file is in its folder", exists(scripts + L"\\sandbox\\ok.txt"));
    check("sandbox: os.execute in a frame turns zexec off", !find(h, "zexec")->on && g.logged("zexec/main.lua:1:"));
    check("sandbox: os.execute never ran", !exists(std::wstring(marker.begin(), marker.end())));

    // ---- menu items, natives, hotkeys, files
    uint32_t gen = h.generation();
    h.select(gen, 0, 0, 0);
    h.select(gen, 0, 0, 0);
    check("item: an action runs", g.noted("ran 2"));
    *alpha->pages[0].items[1].on = true;
    h.select(gen, 0, 0, 1);
    check("item: a toggle gets its new state", g.noted("flag true"));
    check("item: a choice starts where the mod said", *alpha->pages[0].items[2].value == 1);
    *alpha->pages[0].items[2].value = 2;
    h.select(gen, 0, 0, 2);
    check("item: a choice gets its 1-based option", g.noted("picked 3"));
    check("item: a link names the other page", alpha->pages[0].items[3].kind == lh::Item::LINK && alpha->pages[0].items[3].page == 1);
    check("hotkey: F7 is bound", h.bound(VK_F7) && !h.bound(VK_F8));
    check("hotkey: F7 runs the mod's function", h.hotkey(VK_F7) && g.noted("F7 pressed"));
    g.calls.clear();
    h.select(gen, 0, 0, 7);  // Natives
    check("native: an entity and a vector come back", g.noted("at 10.5 -20.2 30.0 true"));
    check("native: the arguments are cells (entity: two, BOOL, float)",
          g.calls.size() == 3 && g.calls[1].second == std::vector<uint64_t>{5, 6, 1} &&
              g.calls[2].second.size() == 3 && g.calls[2].second[2] == 0x3FC00000ull);
    h.select(gen, 0, 0, 8);  // Spawn
    check("spawn, model and parts reach the game", g.noted("spawned Test car vehicle 2 parts true nil") && g.spawned.size() == 1);
    check("parts: the full list flag, remove_part, the game session",
          g.noted("full true removed true false session 1234567890"));
    h.select(gen, 0, 0, 5);   // Save
    h.select(gen, 0, 0, 6);   // Load
    check("file: written and read back in the mod's folder", g.noted("file count=2") && exists(scripts + L"\\alpha\\data.txt"));
    h.select(gen, 0, 0, 9);   // Ask
    std::string title, start;
    check("ask_text: the menu is asked for a name", h.takeAsk(&title, &start) && title == "Name it" && start == "start");
    h.answer("My car");
    check("ask_text: the mod gets the text", g.noted("named My car"));
    h.select(gen, 0, 0, 10);  // Open
    size_t om, op;
    check("page:open and vh.back reach the menu", h.takeOpen(&om, &op) && om == 0 && op == 1 && h.takeBack());
    lh::Mod* loop = find(h, "zloop");
    h.select(gen, index(h, "zloop"), 0, 0);
    check("limit: an endless loop is stopped and the mod turned off", loop && !loop->on && g.logged("ran too long"));
    lh::Mod* mem = find(h, "zmem");
    h.select(gen, index(h, "zmem"), 0, 0);
    check("limit: a mod that eats memory is turned off", mem && !mem->on && g.logged("not enough memory"));
    check("limit: alpha is still on", alpha->on);

    size_t before = g.calls.size();
    // ---- reload: a changed main.lua, its file kept; the old menu's items do nothing
    put(L"scripts\\alpha\\main.lua", "vh.notify('alpha v2 read ' .. vh.read_file('data.txt'))\nvh.page('Alpha v2'):info('new')\n");
    put(L"scripts\\gamma\\main.lua", "vh.notify('gamma fixed')\n");
    g.notes.clear();
    running = h.loadAll(scripts);
    check("reload: a closing mod's __gc does not reach the game", g.calls.size() == before);
    alpha = find(h, "alpha");
    check("reload: the new main.lua runs and reads the kept file", g.noted("alpha v2 read count=2"));
    check("reload: alpha's pages are the new ones", alpha->pages.size() == 1 && alpha->pages[0].title == "Alpha v2");
    check("reload: a fixed mod runs again", find(h, "gamma")->on && g.noted("gamma fixed"));
    check("reload: hotkeys of the old load are gone", !h.bound(VK_F7));
    g.notes.clear();
    h.select(gen, 0, 0, 0);
    check("reload: an item of the old menu does nothing", g.notes.empty() && h.generation() != gen);

    // ---- VINCO: ViceHook 0.12-0.16's timers, JSON, store, events, markers; switching mods on and off
    put(L"scripts\\delta\\main.lua",
        "local t = vh.json.decode(vh.json.encode({a = 1, b = {2, 3}, s = 'x\"y'}))\n"
        "vh.notify('json ' .. t.a .. t.b[2] .. t.s)\n"
        "local bad, why = vh.json.decode('{oops')\n"
        "vh.notify('bad json ' .. tostring(bad) .. ' ' .. tostring(why ~= nil))\n"
        "vh.notify('store had ' .. tostring(vh.store.get('n', 0)))\n"
        "vh.store.set('n', vh.store.get('n', 0) + 1)\n"
        "vh.notify('joaat ' .. string.format('%08x', vh.joaat('weapon_pistol')))\n"
        "vh.notify('has ' .. tostring(vh.has('store.keys')) .. tostring(vh.has('draw.rect')))\n"
        "local n = 0\n"
        "vh.every(100, function() n = n + 1 end)\n"
        "vh.after(50, function() vh.notify('after fired'); vh.wait(200); vh.notify('wait done') end)\n"
        "vh.on('wanted_changed', function(name, v) vh.notify(name .. ' ' .. v.level .. ' was ' .. v.was) end)\n"
        "vh.on('ping', function(_, v) vh.notify('ping ' .. v.x) end)\n"
        "vh.page('Delta'):action('emit', function() vh.emit('ping', {x = 5}) end)\n"
        "vh.page('Delta2'):action('count', function() vh.notify('count ' .. n) end)\n"
        "M = vh.marker_add({x = 1, y = 2, z = 3}, 'objective')\n"
        "vh.notify('marker ' .. tostring(M) .. ' ' .. tostring(vh.marker_remove(999)))\n"
        "vh.give_weapon(vh.spawn_vehicle(vh.find_model('Test car'), {x = 0, y = 0, z = 0}, 0), 'weapon_pistol')\n"
        "local ok, why = vh.cash_add(250)\n"
        "vh.notify('cash ' .. tostring(ok) .. ' ' .. why .. ' ' .. vh.cash())\n"
        "vh.notify('cash cap ' .. tostring(pcall(vh.cash_add, 6000)))\n"
        "vh.notify('take ' .. tostring(vh.cash_take(50)) .. ' ' .. tostring(vh.cash_take(9999)) .. ' ' .. vh.cash())\n"
        "vh.dim(2, 100, 'Sleeping')\n"
        "vh.notify('keys ' .. tostring(vh.key_down('S')) .. tostring(vh.key_down('SPACE')))\n"
        "vh.notify('hud ' .. tostring(vh.hud.hint('Body', 'Title')) .. ' ' .. tostring(vh.hud.tip('Tip')) .. ' ' .. tostring(vh.hud.toast('Toast')))\n"
        "vh.notify('hud long ' .. tostring(pcall(vh.hud.tip, string.rep('x', 256))) .. ' ' .. tostring(pcall(vh.hud.hint, 'a', nil, 61)))\n"
        "vh.notify('guide ' .. tostring(vh.guide({'one', 'two'}, 'Delta guide')) .. ' ' .. tostring(vh.guide()))\n");
    put(L"scripts\\delta\\guide.txt", "# a comment\r\ntitle: Delta's own\r\nStep A\r\n\r\nStep B\r\n");
    put(L"scripts\\delta\\manifest.ini", "name = Delta\nmin_vicehook = 0.9.0\n");
    put(L"scripts\\epsilon\\main.lua", "vh.notify('epsilon runs'); vh.marker_add({x = 0, y = 0, z = 0})\n");
    put(L"scripts\\epsilon\\manifest.ini", "name = Epsilon\ndefault = off\n");
    g.notes.clear();
    h.loadAll(scripts);
    lh::Mod* delta = find(h, "delta");
    lh::Mod* eps = find(h, "epsilon");
    check("api: delta loads", delta && delta->on, delta ? delta->error : "missing");
    check("api: json round trip", g.noted("json 13x\"y"));
    check("api: bad json gives nil and why", g.noted("bad json nil true"));
    check("api: store starts empty", g.noted("store had 0"));
    check("api: store.json written", exists(g_root + L"\\scripts\\delta\\store.json"));
    char jo[16];
    uint32_t hh = 0;
    for (const char* c = "weapon_pistol"; *c; ++c) hh += static_cast<uint8_t>(*c), hh += hh << 10, hh ^= hh >> 6;
    hh += hh << 3, hh ^= hh >> 11, hh += hh << 15;
    snprintf(jo, sizeof(jo), "%08x", hh);
    check("api: joaat", g.noted(std::string("joaat ") + jo));
    check("api: vh.has", g.noted("has truefalse"));
    check("api: marker made, a foreign id not removed", g.noted("marker 101 false") && g.markers.count(101));
    check("api: give_weapon reaches the game", g.weapons.size() == 1 && g.weapons[0] == hh);
    check("api: cash_add pays in and cash reads it", g.noted("cash true Wallet: added 350"));
    check("api: cash_add refuses more than $5,000 a call", g.noted("cash cap false"));
    check("api: dim is clamped to 0..1 and keeps its caption", g.dimTo == 1.f && g.dimText == "Sleeping");
    check("api: key_down asks the game by key name", g.noted("keys truefalse"));
    check("api: cash_take pays from the wallet, never past what it holds", g.noted("take true false 300"));
    check("hud: hint, tip and toast reach the game (title, body, 8 s; kinds 4 and 11)",
          g.noted("hud 7 8 nil") && g.hints.size() >= 3 && g.hints[0] == "Title|Body|8" && g.hints[1] == "4|Tip" && g.hints[2] == "11|Toast");
    check("hud: over 255 bytes or over 60 s is an error", g.noted("hud long false false"));
    check("guide: a table of steps, and guide.txt without its comment, blank line and title line",
          g.noted("guide true true") && g.guides.size() == 2 && g.guides[0] == std::vector<std::string>{"Delta guide", "one", "two"} &&
              g.guides[1] == std::vector<std::string>{"Delta's own", "Step A", "Step B"});
    check("switch: a default-off mod does not run", eps && !eps->on && eps->switchedOff && eps->error.empty() && !g.noted("epsilon runs"));
    g.notes.clear();
    g.now += 60;
    h.frame();
    check("timer: vh.after fires once due", g.noted("after fired") && !g.noted("wait done"));
    g.now += 250;
    h.frame();
    check("timer: vh.wait resumes later", g.noted("wait done"));
    h.event("wanted_changed", "{\"level\":2,\"was\":0}");
    h.frame();
    check("event: game event with its value", g.noted("wanted_changed 2 was 0"));
    size_t di = 0;
    for (size_t i = 0; i < h.mods().size(); i++)
        if (h.mods()[i]->folder == "delta") di = i;
    h.select(h.generation(), di, 0, 0);
    h.frame();
    check("event: vh.emit reaches vh.on next frame", g.noted("ping 5"));
    h.select(h.generation(), di, 1, 0);
    check("timer: vh.every ran when due", g.noted("count 1"), g.notes.empty() ? "" : g.notes.back());
    size_t ei = 0;
    for (size_t i = 0; i < h.mods().size(); i++)
        if (h.mods()[i]->folder == "epsilon") ei = i;
    g.notes.clear();
    const bool epsRuns = h.setOn(ei, true);
    check("switch: on at once", epsRuns && h.mods()[ei]->on && g.noted("epsilon runs"));
    const size_t markersBefore = g.markers.size();
    h.setOn(ei, false);
    check("switch: off at once, its markers go", !h.mods()[ei]->on && h.mods()[ei]->switchedOff && g.markers.size() == markersBefore - 1);
    check("switch: the choice is kept", h.choices().count("epsilon") && !h.choices().at("epsilon"));
    g.notes.clear();
    h.loadAll(scripts);
    check("store: kept across a reload", g.noted("store had 1"));
    check("reload: markers of the old load are gone", g.markers.count(101) == 0);

    // ---- VINCO: the built-in mods (mods-builtin/scripts) load and run a frame when switched on
    {
        std::string here = __FILE__;  // ...\tests\luatest.cpp
        here = here.substr(0, here.find_last_of("\\/"));
        here = here.substr(0, here.find_last_of("\\/"));
        std::wstring source(here.begin(), here.end());
        source += L"\\mods-builtin\\scripts";
        // 0.8.1: the mods run on a copy in the temp folder - their store.json must never land in the source (it did,
        // and went into the 0.8.0 package)
        const std::wstring builtin = g_root + L"\\builtin";
        std::error_code copyErr;
        std::filesystem::copy(source, builtin, std::filesystem::copy_options::recursive, copyErr);
        for (auto& e : std::filesystem::recursive_directory_iterator(builtin, copyErr))
            if (e.path().filename() == L"store.json") std::filesystem::remove(e.path(), copyErr);
        check("built-in: copied to the temp folder", !copyErr && std::filesystem::exists(builtin + L"\\route-arrows\\main.lua"));
        FakeGame bg;
        bg.now = 5000;
        bg.ver = 0x000C00;  // VincoLuaGame::version()
        lh::Host bh(bg);
        bh.loadAll(builtin);
        bool allOff = !bh.mods().empty();
        for (auto& m : bh.mods()) allOff = allOff && !m->on && m->switchedOff;
        check("built-in: every built-in mod is off by default", allOff, std::to_string(bh.mods().size()) + " mods");
        std::map<std::string, bool> on;
        for (auto& m : bh.mods()) on[m->folder] = true;
        bh.setChoices(on);
        int runs = bh.loadAll(builtin);
        bg.now += 2000;
        bh.frame();
        bh.event("left_vehicle", "{}");
        bh.frame();
        std::string why;
        for (auto& m : bh.mods())
            if (!m->on) why += m->folder + ": " + m->error + "; ";
        check("built-in: each loads and runs frames when switched on", runs == static_cast<int>(bh.mods().size()) && why.empty(), why);
        check("built-in: partner and map-markers are there", find(bh, "partner") && find(bh, "map-markers"));
        check("built-in: partner has its page and 7 keys", find(bh, "partner") && !find(bh, "partner")->pages.empty() &&
                                                             find(bh, "partner")->keys.size() == 7);
        const char* const kAll[] = {"partner", "map-markers", "sleep", "pet", "courier", "bounty", "houses", "cruise-control", "police-duty", "taxi", "speed-records", "route-arrows", "sandbox-guns", "threat-arrows", "photo-mode", "train-driver", "street-race", "world-events", "hardcore"};
        std::string missing;
        for (const char* f : kAll)
            if (!find(bh, f) || find(bh, f)->pages.empty()) missing += std::string(f) + " ";
        check("built-in: all nineteen are there, each with its page", missing.empty() && bh.mods().size() == 19, missing);
        std::map<int, std::string> taken;
        std::string clash;
        for (auto& m : bh.mods())
            for (auto& k : m->keys) {
                if (taken.count(k.first)) clash += taken[k.first] + "/" + m->folder + " ";
                taken[k.first] = m->folder;
            }
        check("built-in: no two built-in mods share a hotkey", clash.empty(), clash);
        // Route arrows: nothing without a route; with one, an arrow and its glow per point ahead, pointing up the road.
        bg.results[0x6471F11FF69D8A77ull] = {5, 6};  // PLAYER_PED_ID
        bg.results[0xE5D157829F6B52FEull] = {7, 9};  // GET_VEHICLE_PED_IS_USING
        bg.arrows = 0;
        bh.frame();
        const int without = bg.arrows + static_cast<int>(bg.arrows3d.size());
        for (int i = 0; i < 4; i++) {
            lh::RoutePoint r;
            r.y = 4.f + 8.f * i, r.z = 1.f, r.dist = r.y;  // the first one is under the car: not drawn
            if (i == 2) r.turn = 2;
            bg.route.push_back(r);
        }
        bh.frame();
        int turns = 0;
        for (auto& a : bg.arrows3d) turns += a.turn && a.size > 1.2f ? 1 : 0;
        check("route arrows: none without a route, a 3D arrow per point ahead, the turn bigger",
              without == 0 && bg.arrows3d.size() == 3 && turns == 1 && bg.arrows3d[0].style == 0 && std::fabs(bg.arrows3d[0].heading) < 0.01f,
              std::to_string(without) + " / " + std::to_string(bg.arrows3d.size()) + " / " + std::to_string(turns));
        check("route arrows: bigger and taller by default (0.8.1)",
              !bg.arrows3d.empty() && std::fabs(bg.arrows3d[0].size - 1.2f) < 0.01f && std::fabs(bg.arrows3d[0].height - 2.5f) < 0.01f &&
                  bg.arrows3d[0].lead == 0,
              bg.arrows3d.empty() ? "none" : std::to_string(bg.arrows3d[0].size) + " / " + std::to_string(bg.arrows3d[0].height));
        // Mod pages with sections and sliders (0.8.1): the route arrows page uses both
        lh::Mod* ra = find(bh, "route-arrows");
        int secs = 0, sliders = 0;
        const lh::Item* size = nullptr;
        size_t sizeAt = 0;
        for (size_t i = 0; ra && !ra->pages.empty() && i < ra->pages[0].items.size(); i++) {
            const lh::Item& it = ra->pages[0].items[i];
            secs += it.kind == lh::Item::SECTION;
            sliders += it.kind == lh::Item::SLIDER;
            if (it.kind == lh::Item::SLIDER && it.label == "Size") size = &it, sizeAt = i;
        }
        check("mod page: sections and sliders", secs == 3 && sliders == 3, std::to_string(secs) + " / " + std::to_string(sliders));
        check("slider: steps, start value and the shown text",
              size && size->options.size() == 16 && size->options.front() == "50 %" && std::fabs(size->number() - 120.0) < 0.01,
              size ? std::to_string(size->options.size()) + " / " + size->options.front() + " / " + std::to_string(size->number()) : "no Size slider");
        if (size) {
            *size->value = 15;  // 200 %
            size_t mi = 0;
            while (mi < bh.mods().size() && bh.mods()[mi].get() != ra) mi++;
            bh.select(bh.generation(), mi, 0, sizeAt);
            bg.arrows3d.clear();
            bh.frame();
            check("slider: the mod gets the value and uses it", !bg.arrows3d.empty() && std::fabs(bg.arrows3d[0].size - 2.0f) < 0.01f,
                  bg.arrows3d.empty() ? "none" : std::to_string(bg.arrows3d[0].size));
        }
    }

    // ---- VINCO 0.8.5: manifest permissions, the script manager's log, live reload
    {
        const std::wstring perm = g_root + L"\\perm";
        CreateDirectoryW(perm.c_str(), nullptr);
        put(L"perm\\limited\\manifest.ini", "name = Limited\npermissions = natives, wings\n");
        put(L"perm\\limited\\main.lua", R"(
local ok1, e1 = pcall(vh.cash_add, 100)
local ok2, e2 = pcall(vh.spawn_vehicle, "x")
local ok3 = pcall(vh.native, "PLAYER::PLAYER_PED_ID")
vh.log("hello from limited")
vh.notify("limited cash=" .. tostring(ok1) .. " spawn=" .. tostring(ok2) .. " native=" .. tostring(ok3) .. " | " .. tostring(e1))
)");
        put(L"perm\\open\\main.lua", "local ok = pcall(vh.cash, nil)\nvh.notify('open has cash_add=' .. tostring(vh.has('cash_add')))\n");
        FakeGame pg;
        pg.results[0x6471F11FF69D8A77ull] = {5, 6};
        lh::Host ph(pg);
        ph.loadAll(perm);
        lh::Mod* lim = find(ph, "limited");
        check("permissions: the manifest's list is read, unknown names are left out",
              lim && lim->permsDeclared && lim->perms.size() == 1 && lim->perms[0] == "natives" && pg.logged("unknown permission 'wings'"));
        check("permissions: a call it did not ask for fails with what to add",
              pg.noted("limited cash=false spawn=false native=true") && pg.noted("needs \"permissions = cash\""));
        check("permissions: without a permissions line everything stays allowed (older mods)",
              pg.noted("open has cash_add=true") && pg.logged("open: no permissions line"));
        check("script manager: vh.log lines are kept for the mod", lim && !lim->logTail.empty() && lim->logTail.back() == "hello from limited");
        check("live reload: nothing changed right after the load", ph.changed().empty());
        put(L"perm\\limited\\main.lua", "vh.notify('limited v2 runs')\nerror('second version breaks')\n");
        const auto changed = ph.changed();
        check("live reload: a saved main.lua is seen", changed.size() == 1 && ph.mods()[changed[0]]->folder == "limited");
        if (changed.size() == 1) ph.setOn(changed[0], true);
        lim = find(ph, "limited");
        check("live reload: the new version runs, its error is in the manager's log with the trace",
              pg.noted("limited v2 runs") && lim && !lim->on && lim->logTail.size() == 1 &&
                  lim->logTail[0].find("ERROR: limited/main.lua:2: second version breaks") == 0 &&
                  lim->error.find("stack traceback") != std::string::npos);
        check("live reload: unchanged after the reload", ph.changed().empty());
    }

    // Tidy up the temp folder.
    std::wstring cmd = L"cmd /c rmdir /s /q \"" + g_root + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi;
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 10000);
        CloseHandle(pi.hProcess), CloseHandle(pi.hThread);
    }
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
