// vh.native, models and spawning (SPEC lua-host 3, 5.6, 8.2 "cells" and "natives"): what reaches the game for each kind of argument, what
// a mod gets back for each kind of result, and what happens when a native is unknown, missing, faults or is cut off.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>

#include "../menu/lua/inside.h"
#include "../menu/luanatives.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
namespace {

struct World : lh::Game {
    struct Call { uint64_t id; std::vector<uint64_t> cells; };
    struct Made { uint64_t model; lh::ModelKind kind; Vector3 at; float heading; };
    std::vector<Call> calls;
    std::vector<Made> made;
    std::vector<std::string> lines, notices, orders;
    lh::NativeAnswer answer;
    std::function<void(uint64_t, const uint64_t*)> writes;
    bool spawning = true;
    uint64_t next = 0x100;
    uint64_t now = 1000;
    uint64_t ticks() override { return now; }
    uint64_t runNumber() override { return 0xF000000000000001ull; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& t) override { lines.push_back(t); }
    void notify(const std::string& t) override { notices.push_back(t); }
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) override {
        calls.push_back({id, count ? std::vector<uint64_t>(cells, cells + count) : std::vector<uint64_t>()});
        if (writes) writes(id, cells);
        return answer;
    }
    Entity create(uint64_t model, lh::ModelKind kind, Vector3 at, float heading) override {
        made.push_back({model, kind, at, heading});
        Entity e{};
        if (spawning) e.a = ++next, e.b = 7;
        return e;
    }
    std::vector<uint32_t> forgotten;
    int asks = 0, state = 1;
    uint32_t askObject(uint64_t model, Vector3, std::string* why) override { return model ? 40u + static_cast<uint32_t>(++asks) : (*why = "off", 0u); }
    int askedObject(uint32_t ticket, Entity* out) override { return state == 2 ? (*out = Entity{ticket, 7}, 2) : state; }
    void forgetObject(uint32_t ticket) override { forgotten.push_back(ticket); }
    lh::Model modelOf(uint64_t key) override { return key == 0xFEDCBA9876543210ull ? lh::Model{key, "zebra", lh::PED} : lh::Model{}; }
    lh::Model modelNamed(const std::string& name) override { return name == "zebra" ? lh::Model{0xFEDCBA9876543210ull, name, lh::PED} : name == "crate" ? lh::Model{5, name, lh::OBJECT} : lh::Model{}; }
    lh::FittedParts partsOn(Entity e) override { return orders.push_back("parts of " + std::to_string(e.a)), lh::FittedParts{{3, 0xFFFFFFFFu}, true}; }
    bool setPart(Entity, uint32_t id, bool on) override { return orders.push_back((on ? "+" : "-") + std::to_string(id)), true; }
    std::string kept;  // why nobody of these is thrown
    std::string notThrown(Entity) override { return kept; }
    bool arm(Entity, uint32_t weapon) override { return orders.push_back("arm " + std::to_string(weapon)), true; }
};

struct Rig {
    vtest::TempFolder folder{"vinco-luanatives"};
    World game;
    std::unique_ptr<lh::Host> host = std::make_unique<lh::Host>(game);
    // Runs one mod "m" and gives back what it logged, line by line with " / " between.
    std::string run(const std::string& code, const char* permissions = "natives, spawn") {
        folder.put("m/main.lua", code);
        folder.put("m/manifest.ini", std::string("permissions = ") + permissions + "\n");
        game.calls.clear(), game.lines.clear(), game.made.clear(), game.orders.clear();
        host->loadAll(folder.path().wstring());
        const std::string head = "Lua m: ";
        std::string all;
        for (const std::string& l : game.lines) if (!l.compare(0, head.size(), head)) all += (all.empty() ? "" : " / ") + l.substr(head.size());
        return all;
    }
    lh::Mod& mod() { return *host->mods().at(0); }
    int count(const char* part) const {
        return static_cast<int>(std::count_if(game.lines.begin(), game.lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
    }
};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
bool is(const std::string& what, const std::string& got, const std::string& wanted) { return check(what, got == wanted, "\"" + got + "\", not \"" + wanted + "\""); }

const char* named(const char* kinds) {  // any native of this form
    for (const NativeRow& row : kNativeRows) if (!strcmp(row.kinds, kinds)) return row.name;
    check(std::string("the list has a native of the form ") + kinds, false);
    return "PLAYER::PLAYER_PED_ID";
}
uint32_t bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

// ---- arguments ------------------------------------------------------------------------------------------------------------------
void cells() {
    const struct { const char *kinds, *value; std::vector<uint64_t> cells; } good[] = {
        {"bE", "nil", {0, 0}},
        {"bE", "me", {0x1122334455667788ull, 0x99AABBCCDDEEFF00ull}},
        {"vb", "true", {1}}, {"vb", "false", {0}}, {"vb", "0", {0}}, {"vb", "7", {1}}, {"vb", "1 << 32", {1}}, {"vb", "1.0", {1}},
        {"vi", "5", {5}}, {"vi", "-1", {0xFFFFFFFFu}}, {"vi", "3.0", {3}}, {"vi", "'12'", {12}}, {"vi", "0xB779A091", {0xB779A091u}}, {"vi", "0x123456789ABCDEF0", {0x9ABCDEF0u}},
        {"vh", "0xB779A091", {0xB779A091u}}, {"vh", "0xB779A091 - (1 << 32)", {0xB779A091u}},
        {"vf", "1.5", {bits(1.5f)}}, {"vf", "2", {bits(2.f)}}, {"vf", "'-0.5'", {bits(-.5f)}},
        {"va", "true", {1}}, {"va", "false", {0}}, {"va", "-1", {~0ull}}, {"va", "0x123456789ABCDEF0", {0x123456789ABCDEF0ull}},
        {"vV", "{x = 1.5, y = -2, z = '3'}", {static_cast<uint64_t>(bits(-2.f)) << 32 | bits(1.5f), bits(3.f)}},
        {"vV", "{x = 0/0, y = 1/0, z = 0, w = 9, 'more'}", {static_cast<uint64_t>(bits(INFINITY)) << 32, 0}},
    };
    Rig r;
    for (const auto& c : good) {
        r.game.answer = {}, r.game.answer.cell[0] = 0x1122334455667788ull, r.game.answer.cell[1] = 0x99AABBCCDDEEFF00ull;
        const std::string said = r.run(std::string("local me = vh.native('PLAYER::PLAYER_PED_ID') vh.native('") + named(c.kinds) + "', " + c.value + ")");
        bool same = r.game.calls.size() == 2 && r.game.calls[1].id == lh::nativeNamed(named(c.kinds))->id && r.game.calls[1].cells.size() == c.cells.size();
        if (same && has(c.value, "0/0")) same = std::isnan([&] { float f; memcpy(&f, r.game.calls[1].cells.data(), 4); return f; }()) && r.game.calls[1].cells[0] >> 32 == bits(INFINITY) && !r.game.calls[1].cells[1];
        else same = same && r.game.calls[1].cells == c.cells;
        check(std::string("cells of ") + c.kinds + " " + c.value, same && r.mod().on, r.mod().error);
    }
    const struct { const char *kinds, *value, *why; } bad[] = {
        {"bE", "5", "argument 1: an entity or nil, not the number 5"}, {"bE", "'5'", "argument 1: an entity or nil, not \"5\""}, {"bE", "{}", "argument 1: an entity or nil, not a table"}, {"bE", "vh.page('P')", "argument 1: an entity or nil, not a page"}, {"bE", "false", "argument 1: an entity or nil, not false"},
        {"vb", "'x'", "argument 1: a bool, not \"x\""}, {"vb", "nil", "argument 1: a bool, not nil"}, {"vb", "0.5", "argument 1: a bool, not the number 0.5"},
        {"vi", "1.5", "argument 1: a whole number, not 1.5"}, {"vi", "nil", "argument 1: a whole number, not nil"}, {"vi", "true", "argument 1: a whole number, not true"}, {"vi", "1e30", "argument 1: a whole number, not 1e+30"},
        {"vh", "{}", "argument 1: a whole number, not a table"}, {"vf", "'x'", "argument 1: a number, not \"x\""}, {"vf", "nil", "argument 1: a number, not nil"}, {"va", "0.5", "argument 1: a whole number or a bool, not 0.5"},
        {"vV", "5", "argument 1: a table with x, y and z, not the number 5"}, {"vV", "{x = 1, z = 1}", "argument 1: a number is missing in .y"}, {"vV", "{x = 1, y = 1, z = {}}", "argument 1: a number is missing in .z"},
        {"vEiEii", "nil, {}, nil, 0, 0", "argument 2: a whole number, not a table"}, {"vEiEii", "nil, 1, 'x', 0, 0", "argument 3: an entity or nil, not \"x\""}, {"vEiEii", "nil, 1, nil, 0, print", "argument 5: a whole number, not a function"},
    };
    for (const auto& b : bad) {
        const std::string name = !strcmp(b.kinds, "vEiEii") ? "TASK::TASK_HANDS_UP" : named(b.kinds);
        const std::string said = r.run("vh.log(pcall(vh.native, '" + name + "', " + b.value + "))");
        is("refused: " + std::string(b.kinds) + " " + b.value, said, "false\tvh.native: " + name + ", " + b.why);
        check("  and nothing was called", r.game.calls.empty());
    }
}

void everyRow() {  // each native of the list can be called, and its own id and as many cells as its arguments need arrive
    std::string code = "local v, n = {x = 1, y = 2, z = 3}, vh.native\nlocal values = {E = nil, V = v, f = 1.5, b = true, i = 1, h = 1, a = 1}\nfor name, kinds in ([[\n";
    for (const NativeRow& row : kNativeRows) code += std::string(row.name) + " " + row.kinds + "\n";
    code += "]]):gmatch('(%S+) (%S+)') do\n  local args = {}\n  for i = 2, #kinds do args[i - 1] = values[kinds:sub(i, i)] end\n  n(name, table.unpack(args, 1, #kinds - 1))\nend\n";
    Rig r;
    r.run(code);
    size_t wrong = 0;
    check("every native of the list is called", r.mod().on && r.game.calls.size() == std::size(kNativeRows), r.mod().error);
    for (size_t i = 0; i < r.game.calls.size(); ++i) {
        size_t wanted = 0;
        for (const char* k = kNativeRows[i].kinds + 1; *k; ++k) wanted += *k == 'E' || *k == 'V' ? 2 : 1;
        wrong += r.game.calls[i].id != kNativeRows[i].id || r.game.calls[i].cells.size() != wanted;
    }
    check("with its id and its cells", !wrong, std::to_string(wrong));
}

// ---- results ----------------------------------------------------------------------------------------------------------------------
void results() {
    Rig r;
    const auto gives = [&](const char* kinds, uint64_t a, uint64_t b, const std::string& wanted) {
        r.game.answer = {}, r.game.answer.cell[0] = a, r.game.answer.cell[1] = b;
        const std::string code = "local function kind(v) return math.type(v) or type(v) end\nlocal t = table.pack(vh.native('" + std::string(named(kinds)) + "'))\nlocal v = t[1]\n"
                                 "if type(v) == 'table' then local n = 0 for _ in pairs(v) do n = n + 1 end vh.log(t.n, n, math.type(v.x), v.x, v.y, v.z) elseif t.n == 0 then vh.log(0) else vh.log(t.n, kind(v), v) end";
        is(std::string("result ") + kinds + " " + std::to_string(a), r.run(code), wanted);
    };
    gives("v", 5, 5, "0");
    gives("E", 1, 0xAB, "1\tuserdata\tentity 0000000000000001:00000000000000AB"), gives("E", 0, 2, "1\tuserdata\tentity 0000000000000000:0000000000000002"), gives("E", 0, 0, "1\tnil\tnil");
    gives("V", static_cast<uint64_t>(bits(2.5f)) << 32 | bits(1.f), bits(-3.f), "1\t3\tfloat\t1.0\t2.5\t-3.0"), gives("V", 0, 0, "1\t3\tfloat\t0.0\t0.0\t0.0");
    gives("f", 0xAAAAAAAA00000000ull | bits(1.5f), 0, "1\tfloat\t1.5"), gives("f", 0, 0, "1\tfloat\t0.0");
    gives("i", 0x55555555FFFFFFFFull, 0, "1\tinteger\t-1"), gives("i", 7, 0, "1\tinteger\t7");
    gives("h", 0x55555555FFFFFFFFull, 0, "1\tinteger\t4294967295");
    gives("b", 1, 0, "1\tboolean\ttrue"), gives("b", 0, 0, "1\tboolean\tfalse"), gives("b", 0xFFFFFFFFFFFFFF00ull, 0, "1\tboolean\tfalse"), gives("b", 0x80, 0, "1\tboolean\ttrue");
    gives("a", ~0ull, 0, "1\tinteger\t-1"), gives("a", 0x123456789ABCDEF0ull, 0, "1\tinteger\t1311768467463790320");
}

// ---- names, counts and what the game answers -----------------------------------------------------------------------------------------
void names() {
    Rig r;
    const auto why = [&](const char* args) { return r.run(std::string("local ok, e = pcall(vh.native, ") + args + ") vh.log(e)"); };
    const std::string typo = why("'ENTITY::GET_ENTITY_COORD', nil, true");
    check("a letter is missing", has(typo, "no native ENTITY::GET_ENTITY_COORD;") && has(typo, "close to it: ENTITY::GET_ENTITY_COORDS"), typo);
    const std::string group = why("'PED::GET_ENTITY_COORDS', nil, true");
    check("the wrong group", has(group, "close to it: ENTITY::GET_ENTITY_COORDS"), group);
    const std::string bare = why("'GET_ENTITY_COORDS', nil, true");
    check("no group", has(bare, "close to it: ENTITY::GET_ENTITY_COORDS"), bare);
    const std::string lower = why("'entity::get_entity_coords', nil, true");
    check("small letters", has(lower, "close to it: ENTITY::GET_ENTITY_COORDS"), lower);
    const std::string nothing = why("'ENTITY::NOTHING_LIKE_THIS_AT_ALL'");
    check("nothing is close", has(nothing, "no native ENTITY::NOTHING_LIKE_THIS_AT_ALL (names are written"), nothing);
    const std::string many = why("'ENTITY::GET_ENTITY_HEALT'");
    check("three at most", std::count(many.begin(), many.end(), ',') <= 2, many);
    check("a zero byte does not end the name", has(why("'PLAYER::PLAYER_PED_ID\\0x'"), "no native"));
    check("a very long name", has(why("('X'):rep(1000000)"), "no native XXX"));
    check("an empty name", has(why("''"), "no native"));
    is("no name", why("nil"), "vh.native, argument 1: a text, not nil");
    for (const char* bad : {"DEBUG::VI_CRASH_NOW_INT", "DEBUG::VI_CRASH_NOW_STRING"}) check(std::string("not in the list: ") + bad, !lh::nativeNamed(bad) && has(why((std::string("'") + bad + "', 0").c_str()), "no native"));
    is("too few", why("'ENTITY::GET_ENTITY_COORDS', nil"), "vh.native: ENTITY::GET_ENTITY_COORDS takes 2 arguments, not 1: an entity or nil; a bool");
    is("nil at the end counts", why("'PLAYER::PLAYER_PED_ID', nil"), "vh.native: PLAYER::PLAYER_PED_ID takes 0 arguments, not 1");
    check("nothing of all that was called", r.game.calls.empty());
    for (const char* name : {"ENTITY::GET_ENTITY_SPEED_VECTOR", "ENTITY::GET_ENTITY_QUATERNION", "ENTITY::GET_ENTITY_ROTATION_VELOCITY", "ENTITY::_GET_ENTITY_FORWARD_VECTOR_YX", "ENTITY::_GET_ENTITY_WORLD_POSITION_OF_DIMENSIONS"})
        check(std::string("takes an entity: ") + name, lh::nativeNamed(name) && lh::nativeNamed(name)->kinds[1] == 'E');
    check("the key of a model has 64 bits", lh::nativeNamed("ENTITY::GET_ENTITY_MODEL")->kinds[0] == 'a');
    check("no permission, no call", has(r.run("vh.log(pcall(vh.native, 'PLAYER::PLAYER_PED_ID'))", "none"), "permissions = natives") && r.game.calls.empty());
}
// The search for close names is work that Lua's count of steps does not see: it must not make a loop around a wrong name last for hours.
void wrongNamesAgain() {
    Rig r;
    size_t longest = 0;
    for (const NativeRow& row : kNativeRows) longest = std::max(longest, strlen(row.name));
    check("no native has a name as long as those that are not looked up", longest + 4 <= 100, std::to_string(longest));
    const std::string same = r.run("for i = 1, 3 do vh.log(select(2, pcall(vh.native, 'PED::SET_PED_CONFIG_FLAGG'))) end");
    const std::string once = "vh.native: there is no native PED::SET_PED_CONFIG_FLAGG; close to it: PED::SET_PED_CONFIG_FLAG";
    check("every time the same close names", !same.compare(0, once.size(), once) && [&] {
        const std::string first = same.substr(0, same.find(" / "));
        return same == first + " / " + first + " / " + first;
    }(), same);

    // Measured against another error of the same function, the fastest of three rounds: a search costs some hundred times as much.
    const std::string timed = r.run("local long = ('X'):rep(1 << 20)\nlocal function took(name, ...)\n  local least = math.huge\n  for round = 1, 3 do\n    local from = os.clock()\n"
        "    for i = 1, 1000 do pcall(vh.native, name or 'PED::SET_PED_CONFIG_FLAGG' .. round * 1000 + i, ...) end\n    least = math.min(least, os.clock() - from)\n  end\n  return least\nend\n"
        "local usual = math.max(took('ENTITY::GET_ENTITY_COORDS'), 0.002)\n"
        "local function fine(what, name) local t = took(name) vh.log(what, t < 20 * usual and 'fine' or string.format('%.4f s, not %.4f', t, usual)) end\n"
        "fine('the same', 'PED::SET_PED_CONFIG_FLAGG') fine('others') fine('long', long)");
    const bool quick = is("a thousand wrong names cost what other errors cost", timed, "the same\tfine / others\tfine / long\tfine");
    if (!quick) return;  // the loop below would not end today
    // Most of the steps are used up before the loop, so that this takes a moment only.
    r.run("vh.on_frame(function() for i = 1, 49900000 do end while true do pcall(vh.native, 'PED::SET_PED_CONFIG_FLAGG') end end)");
    r.host->frame();
    check("a pcall of a wrong name in an endless loop ends the mod", !r.mod().on && has(r.mod().error, "too much work in one go"), r.mod().error);
}
void answers() {
    Rig r;
    r.game.answer.end = lh::NativeEnd::kept;
    is("kept from it by the save protection: nil and why, no error", r.run("vh.log(vh.native('PLAYER::PLAYER_PED_ID'))"), "nil\tnot called: it changes the save, and the player's save protection says no");
    r.game.answer.end = lh::NativeEnd::missing;
    is("not in this game: an error that can be caught", r.run("vh.log(pcall(vh.native, 'PLAYER::PLAYER_PED_ID')) vh.log(vh.model_key(nil))"), "false\tvh.native: PLAYER::PLAYER_PED_ID is not in this game / nil");
    check("and no fault", r.mod().on && r.mod().faulted.empty());
    for (const auto end : {lh::NativeEnd::tooMany, lh::NativeEnd::wrongPlace}) {
        r.game.answer.end = end;
        check("refused by the hook", has(r.run("vh.log(pcall(vh.native, 'PLAYER::PLAYER_PED_ID'))"), "could not be called"));
    }
    const std::string all = std::string("local n = vh.native\nlocal function all()\n  local v = n('") + named("V") + "')\n  return n('" + named("E") + "'), n('" + named("f") + "'), n('" + named("i") + "'), n('" + named("b") + "'), v.x + v.y + v.z\nend\n"
                            "vh.log(all())\nvh.log(all())\nvh.log(pcall(n, '" + named("v") + "'))\n";
    r.game.answer.end = lh::NativeEnd::faulted, r.game.answer.fault = 0xC0000005u;
    r.game.answer.cell[0] = r.game.answer.cell[1] = 77;  // what a careless game side leaves in the cells
    is("faulted: zeros, and the mod goes on", r.run(all), "nil\t0.0\t0\tfalse\t0.0 / nil\t0.0\t0\tfalse\t0.0 / true");
    check("each native is told once", r.count("faulted in the game (0xC0000005)") == 6 && r.mod().faulted.size() == 6, std::to_string(r.count("faulted in the game")));
    check("with the mod, the place and the name", r.count((std::string("Lua mod m: m/main.lua:4: ") + named("E") + " faulted in the game").c_str()) == 1, r.game.lines.empty() ? "" : r.game.lines.back());
    check("also in the last lines of the mod", std::count_if(r.mod().logTail.begin(), r.mod().logTail.end(), [](const std::string& l) { return has(l, "faulted in the game"); }) == 6);
    r.run("\n\npcall(vh.native, 'PLAYER::PLAYER_PED_ID')");
    check("the place behind a pcall", r.count("m/main.lua:3: PLAYER::PLAYER_PED_ID faulted in the game") == 1, r.game.lines.empty() ? "" : r.game.lines.back());
    r.run("vh.log(vh.model_key(vh.spawn_ped(1, {x = 0, y = 0, z = 0})))");
    check("a native that a function of vh calls", r.count("m/main.lua:1: ENTITY::GET_ENTITY_MODEL faulted in the game") == 1 && r.mod().faulted == std::vector<uint64_t>{0x6DEF2C9A2589560Cull});
    r.game.answer.end = lh::NativeEnd::cutOff;
    is("cut off: zeros as well", r.run(all), "nil\t0.0\t0\tfalse\t0.0 / nil\t0.0\t0\tfalse\t0.0 / true");
    check("that is told once, too", r.count("is not called any more in this run of the game") == 6 && r.mod().faulted.empty());
}

// ---- the body: two natives that take the address of a block ----------------------------------------------------------------------------
void body() {
    Rig r;
    std::vector<uint8_t> block;
    r.game.answer.cell[0] = 1, r.game.answer.cell[1] = 2;
    r.game.writes = [&](uint64_t id, const uint64_t* c) {
        if (id == 0x54B629567F80CD9Aull || id == 0xB818030E885E113Aull) block.assign(reinterpret_cast<const uint8_t*>(c[2]), reinterpret_cast<const uint8_t*>(c[2]) + 256);
    };
    const auto at = [&](size_t where) { uint32_t v = 0; if (block.size() == 256) memcpy(&v, block.data() + where, 4); return v; };
    const auto zero = [&](size_t from, size_t to) { return block.size() == 256 && std::all_of(block.begin() + from, block.begin() + to, [](uint8_t b) { return !b; }); };
    const std::string me = "local me = vh.native('PLAYER::PLAYER_PED_ID') ";
    is("go limp", r.run(me + "vh.log(vh.go_limp(me, 1500, 3000))"), "true");
    r.game.kept = "yours";
    is("your own body may, but no clip is played on it", r.run(me + "vh.log(vh.go_limp(me, 1500, 3000)) vh.log(vh.anim_play(me, 'a', 'b'))"), "true / false\tyours");
    r.game.kept = "story";
    is("somebody of the story: still no", r.run(me + "vh.log(vh.go_limp(me, 1500, 3000))"), "false\tstory");
    r.game.kept.clear();
    r.run(me + "vh.go_limp(me, 1500, 3000)");
    check("the block of relax", at(0) == 0x4349E22Bu && at(4) == 1500 && at(8) == 3000 && zero(12, 256));
    check("the person comes first", r.game.calls.back().id == 0x54B629567F80CD9Aull && r.game.calls.back().cells.size() == 3 && r.game.calls.back().cells[0] == 1 && r.game.calls.back().cells[1] == 2);
    r.run(me + "vh.go_limp(me, 700, nil, 'script')");
    check("the block of script, with its preset", at(0) == 0xE7A8CDF1u && at(4) == 700 && at(8) == 700 && at(12) == 0xAEF795DBu && zero(16, 256));
    r.run(me + "vh.go_limp(me, 700, 700, 'plain')");
    check("nothing of the one before is left", at(0) == 0x1D381118u && zero(12, 256));
    for (const char* bad : {"me, 0", "me, 20001", "me, 500, 400", "me, 500, 20001", "me, 500, 500, 'explosion'", "5, 500", "me"}) check(std::string("go_limp refuses: ") + bad, has(r.run(me + "vh.log(pcall(vh.go_limp, " + bad + "))"), "false\tvh.go_limp"));
    check("nobody", has(r.run("vh.log(vh.go_limp(nil, 500)) vh.log(vh.anim_play(nil, 'a', 'b'))"), "false\tgone / false\tgone"));
    is("one clip", r.run(me + "vh.log(vh.anim_play(me, 'a@b', 'c', 1200, 0, 4))"), "true");
    const float one = 1.f, four = 4.f, eight = 8.f;
    const auto real = [&](size_t where, float v) { return block.size() == 256 && !memcmp(block.data() + where, &v, 4); };
    check("the block of a clip", zero(0, 8) && at(8) == lh::joaat("a@b") && at(12) == lh::joaat("c") && zero(16, 20) && real(0x14, one) && real(0x18, one) && real(0x20, four) && real(0x24, four) && at(0x28) == 1200 &&
          zero(0x2C, 0x50) && real(0x50, eight) && zero(0x54, 256));
    r.run(me + "vh.anim_play(me, 'a@b', 'c')");
    check("left out: without an end, again and again", at(0x28) == 0xFFFFFFFFu && at(0x38) == 1 && zero(0x2C, 0x38) && real(0x20, 0.25f) && real(0x24, 0.25f) && real(0x50, eight));
    for (const char* bad : {"me, '', 'c'", "me, 'a', ''", "me, 'a'", "me, 'a', 'b', 0", "me, 'a', 'b', -2", "me, 'a', 'b', 5, -1", "me, 'a', 'b', 5, 0, 0"}) check(std::string("anim_play refuses: ") + bad, has(r.run(me + "vh.log(pcall(vh.anim_play, " + bad + "))"), "false\t"));
    r.game.answer.cell[0] = 0;
    check("a dictionary that is not loaded is not handed on", has(r.run("local me = vh.spawn_ped(0xFEDCBA9876543210, {x = 1, y = 2, z = 3}) vh.log(vh.anim_play(me, 'a', 'b')) vh.log(vh.go_limp(me, 500))"), "false\tnot loaded / false\tthe game refused it"));
}

// ---- hands up, and a mod under test ----------------------------------------------------------------------------------------------------
void handsUp() {
    Rig r;
    r.game.answer.cell[0] = 1, r.game.answer.cell[1] = 2;
    const std::string me = "local me = vh.native('PLAYER::PLAYER_PED_ID') ";
    is("hands up", r.run(me + "vh.log(vh.hands_up(me)) vh.log(vh.hands_up(me, 500, me)) vh.log(vh.hands_up(me, -1)) vh.log(vh.hands_up(nil))"), "true / true / true / false");
    using Cells = std::vector<uint64_t>;
    check("the cells of the native", r.game.calls.size() == 4 && r.game.calls[1].id == 0x865806EF0D154CE6ull && r.game.calls[1].cells == Cells{1, 2, 10000, 0, 0, 0xFFFFFFFFu, 0} &&
          r.game.calls[2].cells == Cells{1, 2, 500, 1, 2, 0xFFFFFFFFu, 0} && r.game.calls[3].cells == Cells{1, 2, 0xFFFFFFFFu, 0, 0, 0xFFFFFFFFu, 0});
    for (const char* bad : {"me, 0", "me, 20001", "me, -2", "5", "me, 1, 5"}) check(std::string("refused: ") + bad, has(r.run(me + "vh.log(pcall(vh.hands_up, " + bad + "))"), "false\tvh.hands_up"));

    r.folder.put("m/main.lua", "function off() vh.log('x') end vh.after(100000, function() end)");
    r.host->loadAll(r.folder.path().wstring());
    r.game.calls.clear(), r.game.lines.clear();
    r.host->tap.rehearsal = true;  // as modtest does: what only the game can answer is skipped
    std::string why;
    const bool began = r.host->testStart(0, "@m/main.lua", "m", R"(
local N, S = vh.native, "ENTITY::SET_ENTITY_HEALTH"
local me = N("PLAYER::PLAYER_PED_ID")
local function count() return (select(2, vh.clock())) end
T.fake(S, 5)
local before = count()
T.ok("the answer of a native without a result is dropped", select("#", N(S, me, 200, nil, false, false)) == 0)
T.ok("it counts as called", count() == before + 1)
T.ok("wrong values are refused although the test answers", not pcall(N, S, me, "x", nil, false, false) and not pcall(N, S, me))
T.ok("and are no call", T.called(S) == 1 and count() == before + 1)
T.fake("PLAYER::PLAYER_PED_ID", nil)
T.ok("nobody", select("#", N("PLAYER::PLAYER_PED_ID")) == 1 and N("PLAYER::PLAYER_PED_ID") == nil)
T.real("PLAYER::PLAYER_PED_ID")
local seen
T.fake("TASK::TASK_HANDS_UP", function(...) seen = table.pack(...) end)
T.ok("hands up is answered by the test", vh.hands_up(me, 700, me) and seen.n == 5 and seen[1] == me and seen[2] == 700 and seen[3] == me and seen[4] == -1 and seen[5] == 0)
T.real("TASK::TASK_HANDS_UP")
N("TASK::TASK_HANDS_UP", me, 9, nil, -1, 0)
T.ok("the game again, and noted", T.called("TASK::TASK_HANDS_UP") == 2)
T.ok("a detail may be any value", true, {x = 1})
T.game("also of what only the game can answer", false, {x = 1})
T.game("a truth", false, true)
T.game("nothing", false)
)", "", &why);
    check("the test of a mod starts", began, why);
    for (int i = 0; i < 20 && r.host->tap.busy; ++i) r.host->frame();
    for (const auto& s : r.host->tap.said) check("under test: " + s.name, s.verdict != 1, s.detail);
    check("what only the game can answer is skipped, whatever its detail is", std::count_if(r.host->tap.said.begin(), r.host->tap.said.end(), [](const auto& s) { return s.verdict == 3 && has(s.detail, "only in the game: "); }) == 3);
    check("it said eleven things", r.host->tap.said.size() == 11 && r.host->tap.error.empty(), std::to_string(r.host->tap.said.size()) + " " + r.host->tap.error);
    check("only what is not faked reached the game", std::count_if(r.game.calls.begin(), r.game.calls.end(), [](const World::Call& c) { return c.id == 0x865806EF0D154CE6ull; }) == 1);
}

// ---- models, spawning, parts ----------------------------------------------------------------------------------------------------------------
void things() {
    Rig r;
    const std::string at = "{x = 1, y = 2, z = 3}";
    is("three kinds are made", r.run("local at = " + at + " vh.log(vh.spawn_vehicle(-1, at, 1.5), vh.spawn_ped(0x123456789ABCDEF0, at), vh.spawn_object(7, at, nil))"),
       "entity 0000000000000101:0000000000000007\tentity 0000000000000102:0000000000000007\tentity 0000000000000103:0000000000000007");
    const auto& made = r.game.made;
    check("with the whole key, the place and the heading", made.size() == 3 && made[0].model == ~0ull && made[0].kind == lh::VEHICLE && made[0].heading == 1.5f && made[0].at.z == 3.f &&
          made[1].model == 0x123456789ABCDEF0ull && made[1].kind == lh::PED && made[1].heading == 0.f && made[2].kind == lh::OBJECT);
    check("they belong to the mod", r.mod().spawned.size() == 3 && r.mod().spawned[2].a == 0x103);
    r.run("local at = " + at + " vh.spawn_ped(1, at, 9.0) vh.spawn_ped(1, at, -1.0) vh.spawn_ped(1, at, 1/0)");  // each run begins with an empty list
    check("an angle over a turn is brought round, one below nothing too", made.size() == 3 && std::fabs(made[0].heading - 2.7168147f) < 1e-4f && std::fabs(made[1].heading - 5.2831853f) < 1e-4f && made[2].heading == 0.f);
    // The list is full and everything in it is still there: nothing new is made, and nothing is forgotten (before, the oldest fell out: it was
    // nobody's, vh.delete said no to it, and the end of the mod left it in the world).
    const lh::NativeAnswer plain = r.game.answer;
    const std::string most = std::to_string(lh::kSpawnedKept), fill = "local at = " + at + " local n = 0 for i = 1, ";
    r.game.answer.cell[0] = 1;  // DOES_ENTITY_EXIST: yes
    const uint64_t first = r.game.next + 1;
    is("as many as the list holds, then no, and why; the log says it once",
       r.run(fill + most + " do if vh.spawn_ped(1, at) then n = n + 1 end end vh.log(n) vh.log(vh.spawn_ped(1, at)) vh.log(vh.spawn_object(1, at))"),
       most + " / " + most + " things it made are still in the world, so it gets no new one until it deletes or releases some (vh.delete, vh.release) / nil\tfull / nil\tfull");
    check("the game was not asked to make it, and the first thing is still the mod's", r.game.made.size() == lh::kSpawnedKept && r.mod().spawned.size() == lh::kSpawnedKept && r.mod().spawned.front().a == first);
    check("the full list was looked through once for the two that asked in the same second, not twice",
          std::count_if(r.game.calls.begin(), r.game.calls.end(), [](const World::Call& c) { return c.id == 0xD1F0E9882BD42914ull; }) == static_cast<std::ptrdiff_t>(lh::kSpawnedKept));
    r.game.answer.cell[0] = 0;  // the game says they are gone
    is("what is gone makes room", r.run(fill + most + " + 5 do if vh.spawn_ped(1, at) then n = n + 1 end end vh.log(n)"), std::to_string(lh::kSpawnedKept + 5));
    check("the list holds what came after", r.mod().spawned.size() == 5 && r.mod().spawned.back().a == r.game.next);
    r.game.answer = plain;
    r.game.spawning = false;
    is("refused or not made", r.run("vh.log(vh.spawn_vehicle(5, " + at + "))"), "nil");
    check("then it is not remembered", r.mod().spawned.empty());
    r.game.spawning = true;
    const std::string ask = "local at = " + at + " local a = vh.ask_object(9, at) ";
    is("asked for: a ticket, and it is on its way", r.run(ask + "vh.log(a, vh.asked_object(a))"), "41\tnil\twaiting");
    r.game.asks = 0, r.game.state = 2;
    is("it is there, told once", r.run(ask + "vh.log(vh.asked_object(a)) vh.log(vh.asked_object(a)) vh.log(vh.asked_object(5))"), "entity 0000000000000029:0000000000000007 / nil\tno / nil\tno");
    check("and belongs to the mod", r.mod().spawned.size() == 1 && r.mod().spawned[0].a == 41);
    r.game.asks = 0, r.game.state = 3;
    is("the game has none", r.run(ask + "vh.log(vh.asked_object(a)) vh.log(vh.asked_object(a))"), "nil\tno / nil\tno");
    is("refused, and why", r.run("vh.log(vh.ask_object(0, " + at + "))"), "nil\toff");
    r.game.asks = 0, r.game.state = 1, r.game.forgotten.clear();
    is("eight at a time", r.run(ask + "for i = 2, 8 do vh.ask_object(9, at) end vh.log(vh.ask_object(9, at))"), "nil\tbusy");
    r.run("");
    check("a mod that ends wants none of them", r.game.forgotten.size() == 8 && r.game.forgotten[0] == 41, std::to_string(r.game.forgotten.size()));
    is("a model is a number", r.run("vh.log(pcall(vh.spawn_ped, 'somebody', " + at + "))"), "false\tvh.spawn_ped, argument 1: a whole number, not \"somebody\"");
    is("a place is a vector", r.run("vh.log(pcall(vh.spawn_ped, 5, {x = 0, y = 0}))"), "false\tvh.spawn_ped, argument 2: a number is missing in .z");
    is("a heading is a number", r.run("vh.log(pcall(vh.spawn_ped, 5, " + at + ", {}))"), "false\tvh.spawn_ped, argument 3: a number, not a table");
    check("nothing was made", r.game.made.empty());

    r.game.answer = {}, r.game.answer.cell[0] = 0xFEDCBA9876543210ull;
    const std::string who = "local who = vh.spawn_ped(1, " + at + ") ";
    is("the key of a model, and its name", r.run(who + "local k = vh.model_key(who) vh.log(string.format('%X', k), vh.model_name(k))"), "FEDCBA9876543210\tzebra\tped");
    check("asked with the entity", r.game.calls.size() == 1 && r.game.calls[0].id == 0x6DEF2C9A2589560Cull && r.game.calls[0].cells.size() == 2 && r.game.calls[0].cells[1] == 7);
    is("nobody has no model", r.run("vh.log(vh.model_key(nil), select('#', vh.model_key())) vh.log(vh.model_name(vh.model_key(nil)))"), "nil\t1 / nil");
    check("and the game is not asked", r.game.calls.empty());
    is("no such model", r.run("vh.log(vh.model_name(9)) vh.log(vh.find_model('Zebra')) vh.log(vh.find_model('zebra\\0'))"), "nil / nil / nil");
    is("found by its name", r.run("vh.log(vh.find_model('crate')) vh.log(vh.find_model('zebra') == -0x123456789ABCDF0)"), "5\tobject / true");
    check("a name has to be there", has(r.run("vh.log(pcall(vh.find_model)) vh.log(pcall(vh.model_name))"), "vh.find_model, argument 1: a text, not nothing / false\tvh.model_name, argument 1: a whole number, not nothing"));

    is("parts of a vehicle", r.run(who + "local ids, whole = vh.vehicle_parts(who) vh.log(#ids, ids[1], ids[2], whole)"), "2\t3\t4294967295\ttrue");
    is("of nobody", r.run("local ids, whole = vh.vehicle_parts(nil) vh.log(#ids, whole, vh.add_part(nil, 5), vh.remove_part(nil, 5), vh.give_weapon(nil, 5))"), "0\tfalse\tfalse\tfalse\tfalse");
    check("  which nobody asks the game", r.game.orders.empty());
    is("parts on and off, and a weapon", r.run(who + "vh.log(vh.add_part(who, 5), vh.remove_part(who, -1), vh.give_weapon(who, -1), vh.give_weapon(who, 'ADDER'))"), "true\ttrue\ttrue\ttrue");
    check("  as 32 bits, a name as its hash", r.game.orders == std::vector<std::string>{"+5", "-4294967295", "arm 4294967295", "arm 3078201489"});
    check("a weapon has a name or a number", has(r.run(who + "vh.log(pcall(vh.give_weapon, who))"), "vh.give_weapon, argument 2: the hash of a weapon or its name, not nothing"));
    is("the run of the game", r.run("vh.log(vh.session(), vh.session() == vh.session())"), "-1152921504606846975\ttrue");
    is("hashes", r.run("vh.log(vh.joaat('ADDER') == 0xB779A091, vh.joaat(''), vh.joaat(5) == vh.joaat('5'), vh.joaat('a\\0b') ~= vh.joaat('a'))"), "true\t0\ttrue\ttrue");
}

// Everything that reaches the game says so once the mod is off.
void whenOff() {
    Rig r;
    r.run("vh.on_stop(function() vh.log(vh.native('PLAYER::PLAYER_PED_ID') ~= nil) end) setmetatable({}, {__gc = function()\n"
          "  for _, f in ipairs({function() vh.native('PLAYER::PLAYER_PED_ID') end, function() vh.spawn_ped(1, {x = 0, y = 0, z = 0}) end, vh.session, function() vh.model_name(5) end, function() vh.vehicle_parts(nil) end}) do\n"
          "    local ok, e = pcall(f) vh.log(ok, e:match('this mod is off')) end end})");
    r.game.answer.cell[0] = 1;
    r.game.calls.clear(), r.game.lines.clear();
    r.host->setOn(0, false);
    check("vh.on_stop may still ask the game", r.count("Lua m: true") == 1 && r.game.calls.size() == 1);
    check("afterwards five functions refuse", r.count("false\tthis mod is off") == 5, r.game.lines.empty() ? "" : r.game.lines.back());
}

}  // namespace

int main() {
    cells();
    everyRow();
    results();
    names();
    wrongNamesAgain();
    answers();
    body();
    handsUp();
    things();
    whenOff();
    return vtest::finish("luanativestest");
}
