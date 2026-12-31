// The foundation of the Lua host and the life of a mod (SPEC lua-host 2, 5, 10), with a small game of its own: mods that never end,
// that run out of memory, that are called while they call, that switch themselves off, whose files somebody else holds.
// The rest of the host is tested by luatest and, in Lua, by modtest.
#include <windows.h>

#include <cstdio>
#include <functional>
#include <set>
#include <thread>

#include "../menu/file_core.h"
#include "../menu/lua/inside.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using lh::Host;
using lh::Item;
namespace {

struct Stage : lh::Game {
    uint64_t now = 1000;
    std::vector<std::string> lines, notices;
    std::vector<float> dark;
    int gameCalls = 0, acts = 0;
    std::function<bool(const std::string& tab, const std::string& row, int mode, int value)> row;
    std::map<uint64_t, lh::NativeAnswer> natives;
    uint64_t waited = 0;  // nanoseconds the script waited for the game inside of a call: a line with "waits" in it takes 40 ms
    uint64_t ticks() override { return now; }
    uint64_t waitedNs() override { return waited; }
    uint64_t runNumber() override { return 77; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& t) override {
        ++gameCalls, lines.push_back(t);
        if (t.find("waits") != std::string::npos) Sleep(40), waited += 40'000'000;
    }
    void notify(const std::string& t) override { ++gameCalls, notices.push_back(t); }
    void dim(float alpha, uint32_t, const std::string&) override { ++gameCalls, dark.push_back(alpha); }
    lh::NativeAnswer callNative(uint64_t id, const uint64_t*, int) override {
        const auto it = natives.find(id);
        lh::NativeAnswer none;
        none.end = lh::NativeEnd::missing;
        return it == natives.end() ? none : it->second;
    }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
    void playerActs(bool begin) override { acts += begin ? 1 : -1; }
    bool runRow(const std::string& tab, const std::string& name, int mode, int value, int* state, std::string* why) override {
        *state = -1;
        if (row && row(tab, name, mode, value)) return true;
        return *why = "no such row", false;
    }
};

// A folder of mods, the stand-in game and the host over it.
struct Rig {
    vtest::TempFolder folder{"vinco-luabase"};
    Stage game;
    std::unique_ptr<Host> host = std::make_unique<Host>(game);
    void mod(const std::string& name, const std::string& code, const std::string& manifest = "permissions = natives, spawn, cash, files, menu\n") {
        folder.put(fs::u8path(name) / "main.lua", code);
        if (!manifest.empty()) folder.put(fs::u8path(name) / "manifest.ini", manifest);
    }
    int load() { return host->loadAll(folder.path().wstring()); }
    void tick(uint64_t ms = 10, bool eventsOnly = false) { game.now += ms, host->frame(eventsOnly); }
    lh::Mod* find(const std::string& name) {
        for (auto& m : host->mods()) if (m->folder == name) return m.get();
        return nullptr;
    }
    size_t at(const std::string& name) {
        for (size_t i = 0; i < host->mods().size(); ++i) if (host->mods()[i]->folder == name) return i;
        return SIZE_MAX;
    }
    bool on(const std::string& name) { return find(name) && find(name)->on; }
    std::string error(const std::string& name) { return find(name) ? find(name)->error : "no such mod"; }
    int count(const std::string& part) const {  // log lines that hold it
        return static_cast<int>(std::count_if(game.lines.begin(), game.lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
    }
    std::string last(const std::string& part) const {
        for (size_t i = game.lines.size(); i--;) if (game.lines[i].find(part) != std::string::npos) return game.lines[i];
        return "";
    }
    // What the mod wrote with vh.log, in order, with a blank between.
    std::string said(const std::string& name) const {
        const std::string head = "Lua " + name + ": ";
        std::string all;
        for (const std::string& l : game.lines) if (l.compare(0, head.size(), head) == 0) all += (all.empty() ? "" : " ") + l.substr(head.size());
        return all;
    }
};
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
bool is(const char* what, const std::string& got, const std::string& wanted) { return check(what, got == wanted, "\"" + got + "\", not \"" + wanted + "\""); }

// Holds a file the way a virus scanner does: nobody else gets in.
struct Holder {
    HANDLE it;
    explicit Holder(const fs::path& p) : it(CreateFileW(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr)) {}
    ~Holder() { free(); }
    void free() { if (it != INVALID_HANDLE_VALUE) CloseHandle(it), it = INVALID_HANDLE_VALUE; }
};

// ---- finding and starting -----------------------------------------------------------------------------------------------------
void finding() {
    Rig r;
    r.mod("b-second", "vh.log('b')", "name = The second one\nversion = 1.2.3\nauthor = Somebody\npermissions = none\n");
    r.mod("a-first", "vh.log(vh.mod.name)", "");
    r.mod("Capital", "vh.log('C')");
    r.mod("Stra\xC3\x9F" "e", "vh.log(vh.mod.folder)");
    r.mod(".hidden", "vh.log('never')");
    r.folder.put("no-main/readme.txt", "x");
    r.folder.put("main.lua", "vh.log('never')");
    check("four mods run", r.load() == 4, std::to_string(r.host->mods().size()));
    std::string order;
    for (auto& m : r.host->mods()) order += m->folder + " ";
    is("in the order of their folders, capitals first", order, "Capital Stra\xC3\x9F" "e a-first b-second ");
    is("without a manifest the folder is the name", r.said("a-first"), "a-first");
    is("a folder with a letter of another language", r.said("Stra\xC3\x9F" "e"), "Stra\xC3\x9F" "e");
    const lh::Mod& b = *r.find("b-second");
    check("name, version and author out of the manifest", b.name == "The second one" && b.version == "1.2.3" && b.author == "Somebody" && b.permsDeclared && b.perms.empty());
    check("nobody asks for a hidden folder", !r.find(".hidden") && !r.count("never"));
    check("no permissions line is told once", r.count("a-first: no permissions line") == 1);
    const uint32_t gen = r.host->generation();
    check("the menu is asked to build its pages, once", r.host->takeWishes().rebuild && !r.host->takeWishes().rebuild);
    r.load();
    check("each load is a new generation", r.host->generation() > gen);
    check("an empty folder is no mod at all", r.host->loadAll((r.folder.path() / "nothing").wstring()) == 0 && r.host->mods().empty());
}
void versions() {
    Rig r;
    const auto with = [&](const char* name, const char* lines) { r.mod(name, "x = 1", std::string("permissions = none\n") + lines); };
    // Old names on purpose: mods made for 0.x ask with the old key of the manifest.
    with("1", "min_vinco = 1.0.0"), with("2", "min_vinco = 1.0.1"), with("3", "min_vicehook = 0.12.0"), with("4", "min_vicehook = 0.26.0");
    with("5", "min_vinco = 1.0.0\nmin_vicehook = 99.0.0"), with("6", "min_vinco = 1.0"), with("7", "");
    r.load();
    check("as new as asked for", r.on("1") && r.on("3") && r.on("7"));
    is("too new", r.error("2"), "needs VINCO 1.0.1 or newer (this is 1.0.0)");
    is("the old key", r.error("4"), "was made for ViceHook 0.26.0, VINCO offers its functions up to 0.12.0");
    check("both keys: ours counts", r.on("5"));
    check("no version at all keeps it off", !r.on("6") && has(r.error("6"), "min_vinco") && has(r.error("6"), "1.0"), r.error("6"));
    is("for the menu, with the name of the key", r.find("4")->minVersion, "ViceHook 0.26.0");
}
void switches() {
    Rig r;
    r.mod("off", "vh.log('runs')", "default = off   # until the player wants it\npermissions = none ; nothing\n");
    r.mod("on", "vh.log('runs')");
    r.host->setChoices({{"on", false}});
    check("off by the manifest and by the player", r.load() == 0 && r.find("off")->switchedOff && r.find("on")->switchedOff && r.find("off")->offByDefault);
    check("that is no error", r.error("off").empty() && r.error("on").empty());
    check("switched on", r.host->setOn(r.at("off"), true) && r.on("off") && r.host->choices().at("off"));
    r.load();
    check("the choice wins over the manifest from now on", r.on("off") && !r.on("on"));
    check("switching off answers false", !r.host->setOn(r.at("off"), false) && !r.on("off"));
    check("a number nobody has", !r.host->setOn(99, true));
}

// ---- errors -------------------------------------------------------------------------------------------------------------------
void errors() {
    Rig r;
    r.mod("a-syntax", "x = = 1");
    r.mod("b-start", "local t = nil\nt.x = 1");
    r.mod("c-table", "error({1})");
    r.mod("d-text", "error(setmetatable({}, {__tostring = function() return 'my own words' end}))");
    r.mod("e-bad", "error(setmetatable({}, {__tostring = function() error('again') end}))");
    r.mod("f-code", "\x1bLua and so on");
    r.mod("g-good", "vh.on_frame(function() vh.log('tick') end)", "name = Good one\npermissions = none\n");
    check("the good one runs", r.load() == 1);
    check("the place of a slip", has(r.error("a-syntax"), "a-syntax/main.lua:1:"), r.error("a-syntax"));
    check("the place of an error", has(r.error("b-start"), "b-start/main.lua:2: attempt to index a nil value"), r.error("b-start"));
    check("only the first line is kept and shown", !has(r.error("b-start"), "\n") && r.game.notices.size() == 6 && !has(r.game.notices[1], "stack"));
    is("shown as", r.game.notices[1], "Lua mod b-start turned off: " + r.error("b-start"));
    check("the log has the way of the calls", has(r.last("b-start turned off"), "stack traceback"));
    is("an error value without a text", r.error("c-table"), "an error without a text");
    is("one with a text of its own", r.error("d-text"), "my own words");
    is("one whose text fails", r.error("e-bad"), "an error without a text");
    check("compiled code is not run", !r.on("f-code") && has(r.error("f-code"), "attempt to load a binary chunk"), r.error("f-code"));
    r.tick(), r.tick();
    is("the others go on", r.said("g-good"), "tick tick");
}

// An error in each kind of function a mod can give ends this mod, once, and no other.
void errorsEverywhere() {
    struct Kind { const char *name, *code; std::function<void(Rig&, size_t)> use; };
    const auto next = [](Rig& r, size_t) { r.tick(); };
    const auto rowUsed = [](Rig& r, size_t at) { r.host->select(r.host->generation(), at, 0, 0); };
    const auto panel = [](bool prompt) {
        return [prompt](Rig& r, size_t at) {
            lh::ModState& m = *r.host->mods()[at]->state;
            const uint32_t token = r.host->panelToken();
            m.panels.push_back({token, 5, m.onTalk, prompt});
            r.host->panelDone(token, "yes", "");
            r.tick();
        };
    };
    const Kind kinds[] = {
        {"after", "vh.after(0, bad)", next},
        {"every", "vh.every(5, bad)", next},
        {"behind a wait", "vh.after(0, function() vh.wait(5) bad() end)", [](Rig& r, size_t) { r.tick(), r.tick(), r.tick(); }},
        {"in a coroutine of its own", "vh.after(0, function() coroutine.wrap(bad)() end)", next},
        {"frame", "vh.on_frame(bad)", next},
        {"event", "vh.on('mod_loaded', bad)", next},
        {"button", "vh.page('P'):action('A', bad)", rowUsed},
        {"switch", "vh.page('P'):toggle('A', false, bad)", rowUsed},
        {"slider", "vh.page('P'):slider('A', 0, 1, 1, 0, bad)", rowUsed},
        {"status", "vh.page('P'):status('A', bad)", [](Rig& r, size_t at) { r.host->refresh(r.host->generation(), at, 0); }},
        {"hotkey", "vh.hotkey('F7', bad)", [](Rig& r, size_t) { r.host->hotkey(0x76); }},
        {"key row", "vh.page('P'):key('id', 'A', 'F7', bad)", [](Rig& r, size_t) { r.host->hotkey(0x76); }},
        {"typed line", "vh.ask_text('Q', bad)", nullptr},
        {"asked line", "vh.ask_text('Q', '', bad)", [](Rig& r, size_t) { r.host->answer("x"); }},
        {"talk", "vh.on_talk(bad)", [](Rig& r, size_t) { check("a mod that fails takes nobody", !r.host->talkTo({})); }},
        {"answer", "vh.on_talk(bad)", panel(false)},
        {"prompt", "vh.on_talk(bad)", panel(true)},
        {"clean-up of a table", "vh.after(0, function() setmetatable({}, {__close = bad}) local x <close> = setmetatable({}, {__close = bad}) end)", next},
    };
    for (const Kind& k : kinds) {
        Rig r;
        r.mod("bad", std::string("vh.on_stop(function() vh.log('stop') end)\nlocal function bad() vh.log('called') error('on purpose') end\n") + k.code);
        r.mod("good", "vh.on_frame(function() vh.log('tick') end)");
        r.load();
        const std::string what = std::string("an error in: ") + k.name;
        if (!k.use) {  // the function is missing: a slip while loading
            check(what + ", refused", !r.on("bad") && has(r.error("bad"), "vh.ask_text, argument 2: a text, not a function"), r.error("bad"));
            continue;
        }
        check(what + ", it runs before", r.on("bad"), r.error("bad"));
        k.use(r, r.at("bad"));
        check(what, !r.on("bad") && has(r.error("bad"), "on purpose") && r.said("bad") == "called stop" && r.count("bad turned off") == 1 && r.game.notices.size() == 1, r.error("bad") + " / " + r.said("bad"));
        check(what + ", the bracket for the player is closed", r.game.acts == 0);
        r.tick(), r.tick();
        check(what + ", nothing of it comes again", r.said("bad") == "called stop" && r.on("good") && has(r.said("good"), "tick tick"));
        check(what + ", it can be started again", r.host->setOn(r.at("bad"), true), r.error("bad"));
    }
}

// ---- limits -------------------------------------------------------------------------------------------------------------------
const char* const kFill = "local kept, size = {}, 100000\nwhile size > 10 do if not pcall(function() kept[#kept + 1] = ('x'):rep(size) .. #kept end) then size = size // 2 end end\n";
void limits() {
    Rig r;
    r.mod("a-loop", "while true do end");
    r.mod("b-caught", "while true do pcall(function() while true do end end) end");
    r.mod("c-timer", "vh.after(0, function() while true do end end)");
    r.mod("d-once", "local ok, why = pcall(function() while true do end end) vh.log(ok, why)");
    r.mod("e-memory", "local t = {} while true do t[#t + 1] = {} end");
    r.mod("f-memtimer", "vh.on_stop(function() vh.log(#('x'):rep(1000000)) end) vh.after(0, function() local t = {} while true do t[#t + 1] = {} end end)");
    r.mod("g-text", "error(setmetatable({}, {__tostring = function() while true do end end}))");
    r.mod("h-inner", "vh.after(0, coroutine.wrap(function() while true do end end))");
    r.mod("i-deep", "local function f() return 1 + f() end f()");
    r.mod("z-good", "vh.on_frame(function() vh.log('tick') end)");
    r.load();
    check("an endless loop in main.lua", !r.on("a-loop") && has(r.error("a-loop"), "too much work in one go"), r.error("a-loop"));
    check("also behind a pcall in a loop", !r.on("b-caught") && has(r.error("b-caught"), "too much work in one go"), r.error("b-caught"));
    check("a mod may catch it once and tidy up", r.on("d-once") && has(r.said("d-once"), "too much work in one go"));
    check("no memory in main.lua", !r.on("e-memory") && has(r.error("e-memory"), "not enough memory"), r.error("e-memory"));
    check("an endless __tostring of an error", !r.on("g-text"), r.error("g-text"));
    check("endless calls", !r.on("i-deep") && (has(r.error("i-deep"), "stack overflow") || has(r.error("i-deep"), "not enough memory")), r.error("i-deep"));
    r.tick();
    check("an endless loop in a timer's function", !r.on("c-timer") && has(r.error("c-timer"), "too much work in one go"));
    check("no memory in a timer's function ends the mod, not the program", !r.on("f-memtimer") && has(r.error("f-memtimer"), "not enough memory"), r.error("f-memtimer"));
    is("and it has room to clean up", r.said("f-memtimer"), "1000000");
    check("an endless loop in a coroutine of its own", !r.on("h-inner") && has(r.error("h-inner"), "too much work in one go"), r.error("h-inner"));
    r.tick();
    check("the good one never stopped", r.on("z-good") && r.said("z-good") == "tick tick");
    check("each was told once", r.count("turned off: ") == 8 && r.game.notices.size() == 8, std::to_string(r.count("turned off: ")));
}
// Ends the program with a failure when what follows holds it: a loop that no limit reaches would never come back.
struct Watchdog {
    const HANDLE over = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread guard;
    explicit Watchdog(const char* what) : guard([this, what] {
        if (WaitForSingleObject(over, 120000) == WAIT_OBJECT_0) return;
        std::printf("FAIL  %s: not back after two minutes\n", what), std::fflush(stdout);
        TerminateProcess(GetCurrentProcess(), 1);
    }) {}
    ~Watchdog() { SetEvent(over), guard.join(), CloseHandle(over); }
};
uint64_t busyMs() {  // of this thread: what a busy computer does meanwhile does not count
    FILETIME made, gone, kernel, user;
    GetThreadTimes(GetCurrentThread(), &made, &gone, &kernel, &user);
    const auto ms = [](const FILETIME& t) { return ((static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime) / 10000; };
    return ms(kernel) + ms(user);
}
// Loops in the places where Lua itself does not count: behind an error of the limit, in clean-up functions, in many short coroutines.
void endless() {
    const struct { const char *what, *code, *why = "too much work in one go"; } cases[] = {
        {"the handler of an xpcall", "xpcall(forever, forever)"},
        {"the same in a timer", "vh.after(0, function() xpcall(forever, forever) end)"},
        {"a handler, around an ordinary error", "while true do xpcall(error, forever) end"},
        {"__gc", "setmetatable({}, {__gc = forever}) collectgarbage()"},
        {"__gc of many", "for i = 1, 1000 do setmetatable({}, {__gc = forever}) end collectgarbage()"},
        {"__gc that came later", "local mt = {__gc = true} setmetatable({}, mt) mt.__gc = forever collectgarbage()"},
        {"__gc in a timer", "vh.after(0, function() for i = 1, 1e6 do setmetatable({}, {__gc = forever}) end end)"},
        {"a coroutine in __gc", "setmetatable({}, {__gc = function() while true do coroutine.wrap(function() for i = 1, 900 do end end)() end end}) collectgarbage()"},
        {"__close", "local x <close> = setmetatable({}, {__close = forever}) while true do end"},
        {"__close in a timer", "vh.after(0, function() local x <close> = setmetatable({}, {__close = forever}) while true do end end)"},
        {"__close behind a wait", "vh.after(0, function() local x <close> = setmetatable({}, {__close = forever}) vh.wait(0) while true do end end)"},
        {"__close behind another error", "vh.after(0, function() local x <close> = setmetatable({}, {__close = forever}) error('the first') end)", "the first"},
        {"__close of a coroutine, below pcall", "vh.after(0, function() while true do pcall(coroutine.wrap(function() local x <close> = setmetatable({}, {__close = forever}) while true do end end)) end end)"},
        {"coroutine.close", "local co = coroutine.create(function() local x <close> = setmetatable({}, {__close = forever}) coroutine.yield() end) coroutine.resume(co) while true do coroutine.close(co) end"},
        {"short coroutines, wrap", "while true do coroutine.wrap(function() for i = 1, 4900 do end end)() end"},
        {"short coroutines, resume", "while true do coroutine.resume(coroutine.create(function() for i = 1, 900 do end end)) end"},
        {"a long one in short steps", "local f = coroutine.wrap(function() while true do for i = 1, 900 do end coroutine.yield() end end) while true do f() end"},
        {"coroutines inside of each other", "local function deep(n) if n > 0 then coroutine.wrap(deep)(n - 1) end for i = 1, 500 do end end while true do deep(20) end"},
        {"900 million steps, 9,000 at a time", "local n = 0 while n < 100000 do n = n + 1 coroutine.wrap(function() for i = 1, 9000 do end end)() end"},
    };
    const Watchdog watchdog("endless loops");
    for (const auto& c : cases) {
        Rig r;
        r.mod("bad", std::string("vh.on_stop(function() for i = 1, 2000000 do end vh.log('stop') end)\nlocal function forever() while true do end end\n") + c.code);
        r.mod("good", "vh.on_frame(function() vh.log('tick') end)");
        const uint64_t from = busyMs();
        r.load(), r.tick(), r.tick();
        const uint64_t took = busyMs() - from;
        const std::string what = std::string("endless: ") + c.what;
        check(what + ", the mod ends", !r.on("bad") && has(r.error("bad"), c.why), r.error("bad"));
        check(what + ", its on_stop has steps of its own", r.said("bad") == "stop", r.said("bad"));
        check(what + ", the game goes on", took < 15000 && r.said("good") == "tick tick", std::to_string(took) + " ms");
    }
    Rig r;  // what is left over is cleaned up when the state is closed, which has to come to an end as well
    r.mod("m", "collectgarbage('stop') for i = 1, 1000 do setmetatable({}, {__gc = function() while true do end end}) end");
    r.load();
    check("a mod with a thousand endless clean-ups runs", r.on("m"), r.error("m"));
    const uint64_t from = busyMs();
    r.host->setOn(0, false);
    check("and can be switched off", !r.find("m")->state && busyMs() - from < 15000);
}
// The host stands between a mod and setmetatable, coroutine.wrap, resume and close. A mod must not see a difference: the same code runs in
// a Lua of its own, and says the same.
void asInLua() {
    const std::string code = R"(
local function no(f, ...) local ok, why = pcall(f, ...) say(ok, why) end
local mt = {__gc = function(t) say('gc', t.name) end}
local t = {name = 'one'}
say(setmetatable(t, mt) == t, getmetatable(t) == mt, setmetatable({}, nil) ~= nil, #tostring(t) > 5)
t = nil collectgarbage()
setmetatable({}, {__gc = function() error('forgotten') end}) setmetatable({}, {__gc = true}) collectgarbage()
local late = {} setmetatable({name = 'never'}, late) late.__gc = mt.__gc collectgarbage()
late = {__gc = false} setmetatable({name = 'late'}, late) late.__gc = mt.__gc collectgarbage()
local plain, keys = {__index = mt}, 0
setmetatable({}, plain) for _ in pairs(plain) do keys = keys + 1 end say(keys)
no(setmetatable, {}) no(setmetatable, 1, {}) no(setmetatable, {}, 5) no(setmetatable, setmetatable({}, {__metatable = 'mine'}), {}) no(function() setmetatable(1) end)
local f = coroutine.wrap(function(a, b) local c = coroutine.yield(a + b) say(c) return 'end', nil, 7 end)
say(f(1, 2)) say(f('back')) no(f) no(coroutine.wrap, 5) no(coroutine.wrap) no(function() local x = coroutine.wrap() end)
no(function() coroutine.wrap(function() error('inside') end)() end)
no(function() for _ in coroutine.wrap(function() local x = nil + 1 end) do end end)
no(function() coroutine.wrap(function() error() end)() end)
local co = coroutine.create(function(...) say(select('#', ...), coroutine.isyieldable(), coroutine.status(coroutine.running())) error('x', 0) end)
say(coroutine.resume(co, 1, nil)) say(coroutine.resume(co)) say(coroutine.close(co)) say(coroutine.status(co))
no(coroutine.resume, 5) no(coroutine.resume) no(coroutine.close, coroutine.running()) no(coroutine.close) say(coroutine.resume(coroutine.running()))
local outer outer = coroutine.create(function() say(coroutine.resume(coroutine.create(function() return coroutine.resume(outer) end))) end) say(coroutine.resume(outer))
local closing = coroutine.create(function() local x <close> = setmetatable({}, {__close = function() say('closed') end}) coroutine.yield() end)
coroutine.resume(closing) say(coroutine.close(closing))
closing = coroutine.create(function() local x <close> = setmetatable({}, {__close = function() error('at the end') end}) coroutine.yield() end)
coroutine.resume(closing) say(coroutine.close(closing))
say(xpcall(function() error('x') end, function(m) return 'handled ' .. m end))
last = setmetatable({name = 'last'}, mt)
)";
    static std::string plain;
    const lua_CFunction say = [](lua_State* from) {
        for (int i = 1, n = lua_gettop(from); i <= n; ++i) plain += (i > 1 ? "\t" : "") + std::string(luaL_tolstring(from, i, nullptr));
        return plain += "\n", 0;
    };
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);
    lua_pushcfunction(L, say), lua_setglobal(L, "say");
    const bool good = luaL_loadbuffer(L, code.data(), code.size(), "@m/main.lua") == LUA_OK && lua_pcall(L, 0, 0, 0) == LUA_OK;
    if (!check("the code itself is right", good, good ? "" : lua_tostring(L, -1))) return lua_close(L);
    lua_close(L);

    Rig r;
    r.mod("m", "say = vh.log " + code);
    r.load();
    check("the mod runs", r.on("m"), r.error("m"));
    r.host->setOn(0, false);
    std::string ours;
    for (const std::string& l : r.game.lines) if (l.compare(0, 7, "Lua m: ") == 0) ours += l.substr(7) + "\n";
    size_t from = 0, line = 1;
    while (from < plain.size() && plain.compare(from, plain.find('\n', from) + 1 - from, ours, from, plain.find('\n', from) + 1 - from) == 0) from = plain.find('\n', from) + 1, ++line;
    check("it says the same as in a plain Lua, to the clean-up at the end", ours == plain && line > 35 && has(ours, "gc\tlast\n"),
          "line " + std::to_string(line) + ": " + ours.substr(std::min(from, ours.size()), 150) + "  not: " + plain.substr(from, 150));

    Rig b;  // a long text in the making is memory of Lua's own library: it has to come back when the coroutine around it dies
    b.mod("m", "local x = ('x'):rep(5000) for i = 1, 2000 do coroutine.resume(coroutine.create(function() x:gsub('x', function() if n == 1500 then n = 0 error('x') end n = (n or 0) + 1 end) end)) end\nx = nil collectgarbage() collectgarbage() vh.log(collectgarbage('count') < 1000)");
    b.load();
    is("nothing of it is left", b.said("m") + b.error("m"), "true");
    check("nor in the memory of the mod", b.find("m")->mem < 1000000, std::to_string(b.find("m")->mem));
}
void memoryWhileCalled() {  // the room ends while the host makes the arguments, the coroutine or the text
    const struct { const char *what, *code; std::function<void(Rig&)> use; } cases[] = {
        {"the value of an event", "vh.on('big', function() end)", [](Rig& r) { r.host->event("big", "\"" + std::string(30000, 'x') + "\""), r.tick(); }},
        {"a typed line", "vh.ask_text('Q', '', function() end)", [](Rig& r) { r.host->answer(std::string(100000, 'x')); }},
        {"the text of a status row", "vh.page('P'):status('A', function() return kept end)", [](Rig& r) { for (int i = 0; i < 2000 && r.on("full"); ++i) r.host->refresh(r.host->generation(), 0, 0); }},
        {"coroutines", "function again() vh.after(0, function() again() vh.wait(1000) end) vh.after(0, function() vh.wait(1000) end) end again()", [](Rig& r) { for (int i = 0; i < 900 && r.on("full"); ++i) r.tick(1); }},
    };
    for (const auto& c : cases) {
        Rig r;
        r.mod("full", std::string(c.code) + "\nvh.on_stop(function() vh.log('stop') end)\n" + kFill);
        r.load();
        if (!check(std::string("no room left, before ") + c.what, r.on("full"), r.error("full"))) continue;
        c.use(r);
        check(std::string("no room for ") + c.what + ": the mod ends or goes on, the program lives", r.on("full") || ((has(r.error("full"), "not enough memory") || has(r.error("full"), "at most 1000 timers")) && r.said("full") == "stop"), r.error("full"));
    }
    Rig r;
    r.mod("many", "t = {} for i = 1, 550000 do t[i] = {i} end\nlocal p = vh.page('Page') for i = 1, 100 do p:action('Row ' .. i, function() end) end");
    r.load();
    check("60 MB of small tables, then a page", r.on("many") ? r.find("many")->pages[0].rows.size() == 100 : has(r.error("many"), "not enough memory"), r.error("many"));
    check("the memory is counted", r.find("many")->mem > 0 && r.find("many")->mem <= lh::kMemoryMost + lh::kMemoryToCleanUp);
    r.host->setOn(0, false);
    check("and given back", r.find("many")->mem == 0);
}
void memoryOfRows() {  // texts of rows lie outside of Lua, and count all the same
    const struct { const char *what, *code; } cases[] = {
        {"labels", "p:info(long)"}, {"help", "p:info('x') p:help(long)"}, {"options", "p:choice('c', {long:sub(1, 1000000)})"}, {"titles", "vh.page(long)"},
        {"labels of keys", "p:key('id' .. i, long, nil, print)"},
    };
    for (const auto& c : cases) {
        Rig r;
        r.mod("full", std::string("local p, long = vh.page('P'), ('x'):rep(2000000)\nfor i = 1, 100 do ") + c.code + " end");
        r.load();
        check(std::string("the memory of a mod has room for ") + c.what + " only up to its limit", !r.on("full") && has(r.error("full"), "not enough memory"), r.error("full"));
    }
    Rig r;
    r.mod("m", "local p, long = vh.page('P'), ('x'):rep(10000000) for i = 1, 20 do p:info(long) p:help(long) p:help('short') p:clear() p:title(long) p:title('P') end p:status('s', function() return long end)\nlong2 = long long = nil collectgarbage()");
    r.load();
    check("what is cleared is free again", r.on("m") && r.find("m")->mem < 15000000, r.error("m") + std::to_string(r.find("m")->mem));
    Rig n;
    n.mod("m", "local p, long, no = vh.page('P'), ('x'):rep(1000000), 0\nlocal function try(...) if not pcall(...) then no = no + 1 end end\n"
               "for i = 1, 200 do try(p.info, 5, long) try(p.help, p, long) try(p.help, 5, long) try(p.title, 5, long) end vh.log(no)");
    n.load();
    check("what was refused is not counted", n.on("m") && n.said("m") == "800" && n.find("m")->state->outside < 1000, n.error("m") + n.said("m"));
    Rig s;
    s.mod("m", "vh.page('P'):status('s', function() return ('\xC3\xA4'):rep(1000000) end)");
    s.load(), s.host->refresh(s.host->generation(), 0, 0);
    const std::string& shown = *s.find("m")->pages[0].rows[0].text;
    check("a status row says what fits into its place", shown.size() == lh::kStatusMost && shown.compare(0, 2, "\xC3\xA4") == 0, std::to_string(shown.size()));
    s.mod("e", "vh.log(('x'):rep(1000000)) vh.page('P'):info('row') error(('y'):rep(1000000))"), s.load();
    size_t kept = 0;
    for (const std::string& line : s.find("e")->logTail) kept += line.size();
    check("the last lines are kept, not whole books", kept > 1000 && kept < 100000, std::to_string(kept));
    check("nor is the player shown one", s.error("e").size() == lh::kErrorMost && s.game.notices.size() == 1 && s.game.notices[0].size() < 1100);
    check("nothing of its rows is counted for a mod that failed", s.find("e")->state && !s.find("e")->state->outside);
}

// ---- a call that comes back -----------------------------------------------------------------------------------------------------
void comesBack() {
    Rig r;
    r.game.row = [&r](const std::string& tab, const std::string& name, int, int value) {  // the menu: the page of a mod, or its switch
        const size_t at = r.at(tab == "Mods" ? name : tab);
        if (at == SIZE_MAX) return false;
        if (tab == "Mods") return r.host->setOn(at, value > 0), true;
        const auto& pages = r.host->mods()[at]->pages;
        if (pages.empty()) return false;  // it is off: nothing of it is in the menu
        const auto& items = pages[0].rows;
        for (size_t i = 0; i < items.size(); ++i) if (items[i].label == name) return r.host->select(r.host->generation(), at, 0, i), true;
        return false;
    };
    const char* const rows = "local p = vh.page('P')\np:action('hello', function() vh.log('inner') end)\np:action('fail', function() error('inner error') end)\np:action('work', function() for i = 1, 1000 do end end)\n";
    r.mod("ordinary", std::string(rows) + "vh.row('ordinary', 'hello') vh.log('outer')");
    r.mod("timer", std::string(rows) + "vh.after(0, function() vh.row('timer', 'hello') vh.wait(5) vh.row('timer', 'hello') vh.log('outer') end)");
    r.mod("own", std::string(rows) + "vh.after(0, function() local f = coroutine.wrap(function() vh.row('own', 'hello') coroutine.yield() vh.row('own', 'hello') end) f() vh.log('between') f() vh.wait(0) vh.log('outer') end)");
    r.mod("fails", std::string(rows) + "vh.on_stop(function() vh.log('stop') end) vh.after(0, function() vh.log(pcall(vh.row, 'fails', 'fail')) vh.log(pcall(vh.ticks)) error('outer error') end)");
    r.mod("loop", std::string(rows) + "vh.after(0, function() while true do vh.row('loop', 'work') end end)");
    r.mod("other", std::string(rows) + "vh.after(0, function() vh.row('ordinary', 'hello') vh.row('ordinary', 'fail') vh.log(vh.row('ordinary', 'hello')) vh.log('goes on') end)");
    r.mod("self", "vh.page('P'):action('round', function() vh.row('self', 'round') end) vh.after(0, function() vh.row('self', 'round') end)");
    r.mod("ping", "vh.page('P'):action('round', function() vh.row('pong', 'round') end) vh.after(0, function() vh.row('pong', 'round') end)");
    r.mod("pong", "vh.page('P'):action('round', function() vh.row('ping', 'round') end)");
    r.load();
    is("out of an ordinary call", r.said("ordinary"), "inner outer");
    r.tick(), r.tick();
    is("out of a timer's function that waits", r.said("timer"), "inner inner outer");
    is("out of a coroutine of the mod's own", r.said("own"), "inner between inner outer");
    check("the inner error ends the mod", !r.on("fails") && has(r.error("fails"), "inner error"), r.error("fails"));
    check("the outer call sees that it is off", has(r.said("fails"), "stop true\ttrue") && has(r.said("fails"), "false\t") && has(r.said("fails"), "this mod is off"), r.said("fails"));
    check("its own error is only logged", r.count("fails: one more error, after it was turned off") == 1 && r.count("fails turned off") == 1);
    check("a loop around a row that calls back is stopped", !r.on("loop") && has(r.error("loop"), "too much work in one go"), r.error("loop"));
    check("an error in another mod does not touch the caller", !r.on("ordinary") && r.on("other") && has(r.said("other"), "goes on"), r.said("other"));
    check("a row that uses itself ends its mod", !r.on("self") && has(r.error("self"), "overflow"), r.error("self"));
    check("two that use each other: one of them ends", !r.on("ping") || !r.on("pong"), r.error("ping") + " / " + r.error("pong"));
    for (auto& m : r.host->mods()) if (m->state) check("nothing is counted as running afterwards", !m->state->depth && !m->state->running);
    check("nor in the host", !r.host->inside().depth);
}

// Mods whose rows use each other in a ring: each has 200 calls inside each other of its own, the stack is one for all.
void ringOf(const char* where) {
    for (const int mods : {3, 8, 40}) {
        Rig r;
        r.game.row = [&r](const std::string& tab, const std::string&, int, int) {
            const size_t at = r.at(tab);
            return at != SIZE_MAX && (r.host->select(r.host->generation(), at, 0, 0), true);
        };
        for (int i = 0; i < mods; ++i)
            r.mod("m" + std::to_string(i), "vh.on_stop(function() local function deep(n) if n > 0 then pcall(deep, n - 1) else vh.log('stop') end end deep(20) end) vh.store.set('v', 1) vh.page('P'):action('x', function() vh.store.set('v', 2) vh.row('m" + std::to_string((i + 1) % mods) + "', 'x') end) vh.hotkey('F5', function() vh.row('m0', 'x') end)");
        r.load(), r.tick(2000);
        r.host->hotkey(0x74);
        const std::string what = "a ring of " + std::to_string(mods) + " mods, " + where;
        const int off = static_cast<int>(std::count_if(r.host->mods().begin(), r.host->mods().end(), [](const auto& m) { return !m->on; }));
        check(what + " ends one of them, not the program", off >= 1 && off < mods && r.count("turned off: too deep") + r.count("turned off: C stack overflow") == off, std::to_string(off) + ": " + r.last("turned off"));
        check(what + ", its on_stop runs", r.count(": stop") == off && !r.count("on_stop failed"), r.last("on_stop"));
        check(what + ", what they stored is written", !r.count("store.json"), r.last("store.json"));
        r.tick(2000);
        check(what + ", the others go on", r.count("turned off") == off && !r.host->inside().depth);
    }
}
void ring() {
    ringOf("on a stack of 1 MB");
    // In the game a mod runs on the stack of the menu's script, a fiber of the hook.
    static void* back = nullptr;
    back = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
    void* const script = CreateFiberEx(64 << 10, 4 << 20, FIBER_FLAG_FLOAT_SWITCH, [](void*) { ringOf("in a script of the hook"), SwitchToFiber(back); }, nullptr);
    if (check("a script like the ones of the hook", back && script)) SwitchToFiber(script), DeleteFiber(script);
    ConvertFiberToThread();
}

// ---- switches while Lua runs ------------------------------------------------------------------------------------------------------
void switchesInside() {
    Rig r;
    const auto waiting = [](Rig& of) {  // the mods whose switch the host has only noted
        std::string all;
        for (size_t i = 0; i < of.host->mods().size() + 1; ++i) if (of.host->switchWaits(i)) all += (all.empty() ? "" : " ") + of.host->mods().at(i)->folder;
        return all;
    };
    std::string noted;
    r.game.row = [&](const std::string& tab, const std::string& name, int, int value) {
        if (tab == "Reload") return r.load(), true;
        if (r.at(name) == SIZE_MAX) return false;
        r.host->setOn(r.at(name), value > 0), noted = waiting(r);
        return true;
    };
    const std::string life = "vh.on_stop(function() vh.log('stop') end) vh.on_frame(function() vh.log('frame') end) vh.log('start')\n";
    r.mod("a-self", life + "vh.hotkey('F6', function() vh.row('Mods', 'a-self', false) vh.after(0, function() vh.log('never') end) vh.log('after') end)");
    r.mod("b-other", life + "vh.after(5, function() vh.row('Mods', 'c-victim', false) vh.log('did') end)");
    r.mod("c-victim", life);
    r.mod("d-again", life + "vh.hotkey('F7', function() vh.row('Mods', 'd-again', true) vh.log('after') end)");
    r.mod("e-loading", life + "vh.row('Mods', 'e-loading', false)");
    r.load();
    check("switched off by its own main.lua: when that is over", !r.on("e-loading") && r.said("e-loading") == "start stop" && !r.find("e-loading")->state, r.said("e-loading"));
    check("its own switch, out of a key", r.host->hotkey(0x75) && !r.on("a-self") && !r.find("a-self")->state);
    check("a switch waits as long as a mod runs, and not any more", noted == "a-self" && waiting(r).empty(), noted + " / " + waiting(r));
    check("a switch out of the menu does not wait", r.host->setOn(r.at("a-self"), true) && waiting(r).empty() && !r.host->setOn(r.at("a-self"), false) && r.said("a-self") == "start after stop start stop", r.said("a-self"));
    is("its function ends first", r.said("a-self").substr(0, 16), "start after stop");
    r.tick();
    is("another one, in the middle of a tick: skipped for the rest", r.said("c-victim"), "start stop");
    is("the one that did it goes on", r.said("b-other"), "start did frame");
    r.host->hotkey(0x76);
    is("loaded again by itself", r.said("d-again"), "start frame after stop start");
    check("and it runs", r.on("d-again"));

    Rig all;
    all.game.row = [&](const std::string&, const std::string&, int, int) { return all.load(), noted = waiting(all), true; };
    all.mod("a", "vh.on_stop(function() vh.log('stop') end) vh.ask_text('Q', '', function() vh.log('never') end) vh.after(0, function() vh.wait(50) vh.log('never') end) vh.log('start')");
    all.mod("b", "vh.hotkey('F8', function() vh.row('Reload', 'all') vh.log('after') end) vh.log('start')");
    all.load(), all.tick();
    all.host->hotkey(0x77);
    check("everything loaded again out of a key", all.said("a") == "start stop start" && all.said("b") == "start after start", all.said("a") + " / " + all.said("b"));
    check("until then all of them wait", noted == "a b" && waiting(all).empty(), noted);
    all.host->cancelAsk();
    all.tick(100), all.tick(100);
    check("questions and waits of before are gone", !has(all.said("a"), "stop start never never"));

    Rig two;  // each switches the other on when it starts, and off when it ends
    two.game.row = [&two](const std::string&, const std::string& name, int, int value) { return two.at(name) != SIZE_MAX && (two.host->setOn(two.at(name), value > 0), true); };
    two.mod("a", "vh.log('start') vh.row('M', 'b', true) vh.on_stop(function() vh.row('M', 'b', false) end)");
    two.mod("b", "vh.log('start') vh.row('M', 'a', true) vh.on_stop(function() vh.row('M', 'a', false) end)");
    two.load();
    for (int i = 0; i < 20; ++i) two.tick();
    check("two that switch each other do not hold the game", two.count("start") < 200);
}
void endings() {
    Rig r;
    r.mod("m", "vh.on_stop(function() vh.log('1') vh.store.set('left', vh.ticks()) end) vh.on_stop(function() error('second fails') end) vh.on_stop(function() vh.log('3') end) vh.hotkey('F5', function() error('x') end)");
    r.load();
    r.host->mods()[0]->state->dimmed = true;
    r.host->setOn(0, false);
    is("on_stop: in order, a failure does not keep the others", r.said("m"), "1 3");
    check("that is only logged", r.count("its vh.on_stop failed too: ") == 1 && r.game.notices.empty());
    check("the screen gets light again", r.game.dark == std::vector<float>{0.f});
    check("what it stored there is on the disk", has(r.folder.read("m/store.json"), "\"left\":"));
    r.host->setOn(0, true);
    r.host->hotkey(0x74);
    check("after an error it is off, its state stays", !r.on("m") && r.find("m")->state && r.said("m") == "1 3 1 3");
    r.load();
    is("and on_stop does not run a second time", r.said("m"), "1 3 1 3");

    lh::Kept function;
    std::string text;
    {
        Rig last;
        last.mod("m", "vh.store.set('a', 1) vh.store.set('b', 2) vh.on_stop(function() vh.log('never') end) setmetatable({}, {__gc = function() vh.log('gc') end}) vh.page('P'):action('A', function() end)");
        last.load();
        function = last.host->mods()[0]->pages[0].rows[0].fn;
        const int calls = last.game.gameCalls;
        check("the second value waits", !has(last.folder.read("m/store.json"), "\"b\""));
        last.host.reset();
        check("the end of the program: the store is written", has(last.folder.read("m/store.json"), "\"b\":2"));
        check("no mod runs and the game is not asked", last.game.gameCalls == calls && last.said("m").empty());
    }
    lh::Kept copy = function;
    check("a kept function outlives its mod", static_cast<bool>(copy));
    copy = {}, function = {};
    check("and is given back to nobody", !copy && !function);
}

// ---- files --------------------------------------------------------------------------------------------------------------------
void heldFiles() {
    Rig r;
    r.mod("a-store", "vh.log(vh.store.get('money'))");
    r.folder.put("a-store/store.json", "{\"money\":12345}");
    r.mod("b-manifest", "vh.log(pcall(vh.cash_add, 1))", "permissions = none, rockets\n");
    r.mod("c-main", "vh.log('runs')");
    r.mod("d-good", "vh.log('runs')");
    r.mod("e-old", "vh.log('runs')", ""), r.folder.put("e-old/store.json", "{}");
    Holder old(r.folder.path() / "e-old" / "store.json"), store(r.folder.path() / "a-store" / "store.json"), manifest(r.folder.path() / "b-manifest" / "manifest.ini"), code(r.folder.path() / "c-main" / "main.lua");
    const uint64_t from = GetTickCount64();
    check("the others start", r.load() == 1 && r.on("d-good"));
    check("all waiting together takes a moment", GetTickCount64() - from < 1000);
    is("the reason names the file", r.error("a-store"), "store.json is in use by another program");
    is("the manifest", r.error("b-manifest"), "manifest.ini is in use by another program");
    is("the code", r.error("c-main"), "main.lua is in use by another program");
    r.tick();
    check("nothing is changed by the live reload", r.host->changed().empty());
    check("whether they will run is not known yet", r.host->switchWaits(r.at("a-store")) && r.host->switchWaits(r.at("b-manifest")) && r.host->switchWaits(r.at("c-main")) && !r.host->switchWaits(r.at("d-good")));
    Sleep(1100);
    r.host->inside().waiting[0].since -= 5000;
    r.tick();
    check("the player hears of it after five seconds, once", r.game.notices.size() == 1 && has(r.game.notices[0], "waits"), r.game.notices.empty() ? "nothing" : r.game.notices[0]);
    check("while it waits the log stays quiet", !r.count("no permissions line"));
    old.free(), store.free(), manifest.free(), code.free();
    const uint32_t gen = r.host->generation();
    r.host->takeWishes();
    Sleep(1100);
    r.tick(10, true);
    check("free: all of them start, also while the clock stands", r.on("a-store") && r.on("b-manifest") && r.on("c-main") && r.on("e-old") && r.count("no permissions line") == 1);
    is("nothing of the store is lost", r.said("a-store"), "12345");
    check("the manifest counts", has(r.said("b-manifest"), "needs \"permissions = cash\"") && r.count("which there is not") == 1, r.said("b-manifest"));
    check("the pages are built again", r.host->generation() > gen && r.host->takeWishes().rebuild);
    check("the player who was told hears the end of it", r.game.notices.size() == 2 && has(r.game.notices[1], "runs now"));
    check("nobody waits any more", r.host->inside().waiting.empty() && !r.host->switchWaits(r.at("a-store")));
    check("the menu can see whom the player has heard of", r.find("a-store")->toldRuns && !r.find("b-manifest")->toldRuns && !r.find("d-good")->toldRuns);
    {
        Holder again(r.folder.path() / "b-manifest" / "manifest.ini");
        r.host->setOn(r.at("b-manifest"), false);
        check("switched off: that is known without the manifest", r.find("b-manifest")->switchedOff && !r.host->switchWaits(r.at("b-manifest")));
        for (auto& one : r.host->inside().waiting) one.since -= 5000;
        r.host->inside().nextTry = 0;
        r.tick();
        check("and the player hears nothing of its file", r.game.notices.size() == 2);
    }
    r.host->setOn(r.at("a-store"), true);
    check("a fresh start is told by nobody else", r.on("a-store") && !r.find("a-store")->toldRuns);

    r.folder.put("e-big/main.lua", "vh.log('never')");
    r.folder.put("e-big/manifest.ini", std::string((4u << 20) + 1, 'x'));
    r.load();
    is("a manifest that is far too big", r.error("e-big"), "manifest.ini is over 4 MB");
}
// Clean-up functions of the mod that use the store themselves, at the worst moment.
void storeAndCleanUp() {
    std::string old = "{\"money\":12345";
    for (int i = 0; i < 20000; ++i) old += ",\"k" + std::to_string(i) + "\":{\"a\":" + std::to_string(i) + "}";
    old += "}";
    Rig r;
    // Stopped until then: a clean-up function that runs earlier would be the first use itself, and none runs inside of another.
    r.mod("m", "collectgarbage('stop') for i = 1, 200 do setmetatable({}, {__gc = function() vh.store.set('gc' .. i, vh.store.get('money')) end}) end collectgarbage('restart')\nvh.log(vh.store.get('money')) vh.store.set('visits', 1) collectgarbage() vh.log(#vh.store.keys())");
    r.folder.put("m/store.json", old);
    r.load();
    is("a store that is used while it is read for the first time", r.said("m") + r.error("m"), "12345 20202");
    r.tick(2000);
    const std::string now = r.folder.read("m/store.json");
    check("nothing of it is lost", now.size() > old.size() && has(now, "\"k19999\":{\"a\":19999}") && has(now, "\"visits\":1") && has(now, "\"gc1\":12345") && !fs::exists(r.folder.path() / "m" / "store.json.bad"), std::to_string(now.size()));

    Rig c;  // the copy that set makes brings up a clean-up function, which empties the store
    c.mod("m", "local big = {} for i = 1, 20000 do big[i] = {i} end\nfor i = 1, 50 do setmetatable({}, {__gc = function() vh.store.clear() end}) end vh.store.set('big', big) vh.log(#vh.store.get('big', {}))");
    c.load();
    is("set lands in the store that is there afterwards", c.said("m") + c.error("m"), "20000");
}
// The menu's thread for files, with a disk that takes nothing yet.
struct Busy final : filecore::Behind {
    std::vector<std::wstring> taken;
    bool write(const fs::path& path, const std::string&) override { return taken.push_back(path.filename().wstring()), true; }
    bool waits(const fs::path&, std::string&) override { return false; }
    bool ours(const fs::path&, filecore::Time) override { return false; }
    void settle(const fs::path&) override {}
    void drop(const fs::path&) override {}
    bool finish(unsigned) override { return true; }
};
void brokenStoreOnABusyDisk() {
    Rig r;
    Busy busy;
    r.mod("broken", "vh.store.set('new', true)"), r.folder.put("broken/store.json", "{\"a\":1");
    filecore::g_behind = &busy;
    r.load();
    check("a broken store is on the disk beside it before the new one may go over it", r.folder.read("broken/store.json.bad") == "{\"a\":1" && busy.taken == std::vector<std::wstring>{L"store.json"});
    filecore::g_behind = nullptr;
}
void stores() {
    brokenStoreOnABusyDisk();
    Rig r;
    const auto store = [&r](const char* name) { return r.folder.read(fs::path(name) / "store.json"); };
    const auto bad = [&r](const char* name) { return fs::exists(r.folder.path() / name / "store.json.bad"); };
    const char* const read = "vh.log(vh.store.get('a'), #vh.store.keys())";
    r.mod("list", read), r.folder.put("list/store.json", "[1,2]");
    r.mod("empty", read), r.folder.put("empty/store.json", " [ ] ");
    r.mod("broken", std::string(read) + " vh.store.set('new', true)"), r.folder.put("broken/store.json", "{\"a\":1");
    r.mod("big", read), r.folder.put("big/store.json", "{\"a\":\"" + std::string(4u << 20, 'x') + "\"}");
    r.mod("mark", read), r.folder.put("mark/store.json", "\xEF\xBB\xBF{\"a\":7}");
    r.mod("shut", std::string(read) + " vh.store.set('a', 5) vh.log(vh.store.get('a'))"), r.folder.put("shut/store.json", "not a store"), r.folder.put("shut/store.json.bad/x", "a folder in its place");
    r.load();
    check("a list is no store", r.count("Lua list: nil\t0") == 1 && r.count("Lua list: store.json holds a list") == 1 && bad("list") && r.folder.read("list/store.json.bad") == "[1,2]", r.said("list"));
    check("an empty list is an empty one", r.count("Lua empty: nil\t0") == 1 && !bad("empty"));
    check("a broken one is kept beside it", bad("broken") && store("broken") == "{\"new\":true}" && r.folder.read("broken/store.json.bad") == "{\"a\":1", store("broken"));
    check("one that is too big, too", bad("big") && fs::file_size(r.folder.path() / "big" / "store.json.bad") > (4u << 20));
    is("a mark at the start is no fault", r.said("mark"), "7\t1");
    check("a folder where the copy belongs goes aside, the copy is made, the store works", store("shut") == "{\"a\":5}" && r.folder.read("shut/store.json.bad") == "not a store" && fs::exists(r.folder.path() / "shut" / "store.json.bad.old" / "x") && has(r.said("shut"), "5"), store("shut") + r.said("shut"));

    r.mod("w", "for i = 1, 5 do vh.store.set('v', i) end\nvh.hotkey('F5', function() vh.store.set('v', vh.store.get('v') + 1) end) vh.hotkey('F6', function() vh.store.get('t').f = print end)\nvh.store.set('t', {1})");
    r.load();
    is("the first change at once", store("w"), "{\"v\":1}");
    r.tick(900);
    is("the others not yet", store("w"), "{\"v\":1}");
    r.tick(200);
    check("after a second, together", has(store("w"), "\"v\":5"), store("w"));
    r.host->hotkey(0x74), r.host->hotkey(0x74);
    r.tick(1, true);
    check("a pause writes what waits", has(store("w"), "\"v\":7"), store("w"));
    r.tick(2000);
    {
        Holder held(r.folder.path() / "w" / "store.json");
        r.host->hotkey(0x74);
        check("somebody holds it: told once", r.count("w: store.json: the file could not be written, it is tried again") == 1 && r.on("w"));
        r.tick(1000);
        r.tick(1000), r.tick(1000);
        check("tried again, not told again", r.count("could not be written") == 1);
    }
    for (int i = 0; i < 6; ++i) r.tick(1000);
    check("and written when it is free", has(store("w"), "\"v\":8"), store("w"));
    check("no half files stay", !fs::exists(r.folder.path() / "w" / "store.json.part"));
    r.host->hotkey(0x75), r.host->hotkey(0x74), r.tick(2000), r.host->hotkey(0x74), r.tick(2000);
    check("what a file cannot hold is told once, the old file stays", r.count("w: store.json: ") == 2 && has(store("w"), "\"v\":8") && r.on("w"), r.last("store.json: "));
}
void liveReload() {
    Rig r;
    r.mod("m", "x = 1"), r.folder.put("m/parts/one/main.lua", "x = 1"), r.folder.put("m/test.lua", "x = 1");
    r.mod("off", "x = 1", "default = off\n");
    r.load();
    check("nothing is new", r.host->changed().empty());
    r.folder.put("m/test.lua", "x = 1, 2, 3"), r.folder.put("m/store.json", "{}"), r.folder.put("m/guide.txt", "x"), r.folder.put("off/main.lua", "x = 1, 2");
    check("tests, stores and guides do not count, nor a mod that is off", r.host->changed().empty());
    r.folder.put("m/parts/one/main.lua", "x = 1 -- longer");
    const auto news = r.host->changed();
    check("any .lua file counts, once", news.size() == 1 && news[0] == r.at("m") && r.host->changed().empty());
    r.folder.put("m/parts/two.lua", "x = 1");
    check("also a new one", r.host->changed().size() == 1);
    r.folder.put("m/manifest.ini", "name = M\npermissions = none\n");
    check("and the manifest", r.host->changed().size() == 1);
    r.folder.put("m/main.lua", "x = = 1");
    r.host->changed(), r.host->setOn(r.at("m"), true);
    r.folder.put("m/main.lua", "x = 1 -- good again");
    check("a mod that failed is looked at as well", !r.on("m") && r.host->changed().size() == 1);
    check("no folder, no stamp", lh::fileStamp((r.folder.path() / "nobody").wstring()) == 0);
}

// ---- one tick -----------------------------------------------------------------------------------------------------------------
void ticksOfAMod() {
    Rig r;
    r.mod("a", "vh.on_frame(function() vh.log('f') end)\nvh.on('e', function(n, v) vh.log('e' .. tostring(v)) end)\nvh.after(5, function() vh.log('t') vh.wait(0) vh.log('w') vh.wait(0) vh.log('w2') end)\nvh.emit('e', 1)");
    r.load();
    r.tick();
    is("events, timers, waits, frames", r.said("a"), "e1 t w f");
    r.host->event("e", "2");
    r.tick(10, true);
    is("while the clock stands: events only", r.said("a"), "e1 t w f e2");
    r.tick();
    is("the second wait goes on in the next tick", r.said("a"), "e1 t w f e2 w2 f");

    Rig e;
    e.mod("m", "vh.every(10, function() vh.log(vh.ticks()) end)\nvh.after(35, function() vh.log('after') end)");
    e.load();  // 1000
    e.tick(10), e.tick(5), e.tick(10), e.tick(100), e.tick(1), e.tick(1);
    is("nothing is caught up after a long tick", e.said("m"), "1010 1025 1125 after 1126");
    check("not twice in a tick", !has(e.said("m"), "1125 1125"));

    Rig v;
    v.mod("m", "vh.on('*', function(n, x) vh.log(n, type(x), x) end) n = 0 vh.on('many', function() n = n + 1 end) vh.hotkey('F5', function() vh.log(n) end)");
    v.load(), v.tick();
    v.host->event("odd", "{no json");
    v.tick();
    check("a text that is no JSON comes as a text", has(v.said("m"), "odd\tstring\t{no json"), v.said("m"));
    for (int i = 0; i < 1025 + 30; ++i) v.host->event("many", "null");
    v.tick();
    v.host->hotkey(0x74);
    check("1,024 of many events are told", has(v.said("m"), "1024"));
    check("and the log says how many were not", v.count("31 events were not told") == 1, v.last("events"));

    v.host->watch("odd");
    check("a guide waits", !v.host->watchHit());
    v.host->event("odd", "null"), v.tick(1, true);
    check("and hears it", v.host->watchHit());
    v.host->watch("");
    check("or waits for nothing", !v.host->watchHit());
    v.host->event("", "null"), v.tick();
    check("not even for an event without a name", !v.host->watchHit());

    for (int i = 0; i < 3; ++i) v.tick();
    const std::string costs = v.host->costs();
    check("the costs of a minute, once", has(costs, "m ") && has(costs, " ms, 0 natives") && v.host->costs().empty(), costs);
}
// ---- functions that pause -----------------------------------------------------------------------------------------------------
void pauses() {
    const auto clean = [](Rig& r, const char* name) {  // no record of a function is left, and none counts as running
        const lh::Mod* m = r.find(name);
        return m && m->state && m->state->waits.empty() && !m->state->timed && !m->state->running && !m->state->depth && !r.host->inside().depth;
    };
    {
        Rig r;
        r.game.row = [&r](const std::string&, const std::string&, int, int) { return r.host->select(r.host->generation(), r.at("who"), 0, 0), true; };
        r.mod("who", R"(
local function no(where, f, ...) local ok, why = pcall(f, ...) vh.log(where, not ok and why:find('only a function of vh.after or vh.every can wait', 1, true) ~= nil) end
vh.page('P'):action('row', function() no('row', vh.wait, 5000) end)
no('main', vh.wait)
vh.on('e', function() no('listener', vh.wait, 5) end)
vh.on_stop(function() no('stop', vh.wait, 5) end)
local once = false
vh.on_frame(function() if not once then once = true no('frame', vh.wait, 5) end end)
vh.after(0, function()
  no('own', coroutine.wrap(function() vh.wait(5) end))
  no('sort', function() table.sort({2, 1}, function(a, b) vh.wait(5000) return a < b end) end)
  vh.row('who', 'row')
  local at = vh.ticks()
  vh.log('nothing comes back', select('#', coroutine.yield(1, 2, 3)), vh.ticks() - at, select('#', vh.wait(0)), select('#', vh.wait(25)), vh.ticks() - at)
end)
vh.emit('e'))");
        r.load();
        for (int i = 0; i < 8; ++i) r.tick();
        r.host->setOn(0, false);
        // The first pause ends in the same tick; what was refused before it (5,000 ms) left no trace.
        is("who may wait, and who not", r.said("who"),
           "main\ttrue listener\ttrue own\ttrue sort\ttrue row\ttrue frame\ttrue nothing comes back\t0\t0\t0\t0\t40 stop\ttrue");
        check("nothing went wrong meanwhile", !r.count("turned off"), r.last("turned off"));
    }
    {
        Rig r;
        r.mod("m", "vh.after(0, function() vh.log(pcall(vh.wait, -1)) vh.log(pcall(vh.wait, 2147483648)) vh.log(pcall(vh.wait, 'x')) vh.wait('20') vh.log('on') end)");
        r.load(), r.tick(), r.tick();
        const std::string before = r.said("m");
        r.tick();
        check("a time outside of the range is refused, a text that is a number is good", has(before, "0 to 2147483647, not -1") && has(before, "not 2147483648") && has(before, "not \"x\"") && !has(before, "on") && has(r.said("m"), " on"), r.said("m"));
        check("and nothing is left", clean(r, "m"));
    }
    {
        Rig r;  // what it wanted closed is closed, with the error, after the way of the calls was written down
        r.mod("m", R"(
local function deep() error('it broke') end
vh.on_stop(function() vh.log('stop') end)
vh.after(0, function() local x <close> = setmetatable({}, {__close = function(_, e) vh.log('closed', e) error('another one') end}) vh.wait(5) deep() end))");
        r.load(), r.tick(), r.tick();
        is("the first error is told", r.error("m"), "m/main.lua:2: it broke");
        is("closed before the mod ends", r.said("m"), "closed\tm/main.lua:2: it broke stop");
        const std::string told = r.last("m turned off");
        check("with the calls inside the coroutine", has(told, "stack traceback") && has(told, "deep") && has(told, "m/main.lua:4: in function"), told);
        check("a failed one leaves nothing", clean(r, "m"));
    }
    {
        Rig r;
        r.game.row = [&r](const std::string&, const std::string&, int, int) { return r.host->select(r.host->generation(), r.at("m"), 0, 0), true; };
        r.mod("m", "vh.page('P'):action('row', function() error('inside') end) vh.after(0, function() pcall(vh.row, 'm', 'row') coroutine.yield() vh.log('never') end) vh.after(0, function() vh.log('never') end)");
        r.load(), r.tick(), r.tick(), r.tick();
        check("switched off while it ran: its pause is not kept", !r.on("m") && r.said("m").empty() && clean(r, "m"), r.error("m") + r.said("m"));
        check("and that is no second error", !r.count("one more error"));
    }
    {
        Rig r;
        r.mod("m", "for i = 1, 1000 do vh.after(1000000, print) end vh.hotkey('F5', function() vh.cancel_all() for i = 1, 999 do vh.after(0, function() vh.wait(60000) end) end vh.after(0, function() local x <close> = setmetatable({}, {__close = function(_, e) vh.log('closed', e) end}) vh.after(9, print) coroutine.yield() end) end)");
        r.load(), r.host->hotkey(0x74);
        r.tick();
        check("1,000 of them, and a plain yield is no way around it", !r.on("m") && has(r.error("m"), "at most 1000 timers and waiting functions"), r.error("m"));
        check("all of them are gone", clean(r, "m") && has(r.said("m"), "closed\tnil"), r.said("m"));
    }
    {
        Rig r;  // a mod can get hold of the coroutine of its function
        r.mod("closes", "local co vh.after(0, function() co = coroutine.running() vh.wait(20) vh.log('never') end) vh.hotkey('F5', function() vh.log(coroutine.close(co)) end)");
        r.mod("resumes", "local co vh.after(0, function() co = coroutine.running() vh.log(pcall(vh.wait, 20)) vh.log(pcall(vh.wait, 20)) vh.log('end') end) vh.hotkey('F5', function() vh.log(coroutine.resume(co)) end)");
        r.load(), r.tick(), r.host->hotkey(0x74);
        for (int i = 0; i < 6; ++i) r.tick();
        check("closed by the mod itself: told, not a crash", !r.on("closes") && has(r.error("closes"), "dead coroutine") && r.said("closes") == "true" && clean(r, "closes"), r.error("closes"));
        check("brought on by the mod itself: that is not the host's round", has(r.said("resumes"), "only a function of vh.after or vh.every can wait") && has(r.said("resumes"), "end true"), r.said("resumes"));
    }
    {
        Rig r;  // finished ones give their memory back
        r.mod("m", "vh.every(1, function() local t = {} for i = 1, 100 do t[i] = {i} end vh.wait(3) t[1] = 0 end) vh.on_frame(function() collectgarbage() end)");
        r.load();
        for (int i = 0; i < 50; ++i) r.tick(1);
        const size_t early = r.find("m")->mem;
        for (int i = 0; i < 2000; ++i) r.tick(1);
        check("2,000 later it holds no more", r.on("m") && r.find("m")->mem < early + 20000 && r.find("m")->state->waits.size() < 8, std::to_string(early) + " and " + std::to_string(r.find("m")->mem));
    }
    int whole = 0, ended = 0, odd = 0;  // the memory ends at every point of the way, one after the other
    for (size_t room = 0; room < 9000; room += 40) {
        Rig r;
        r.mod("m", "collectgarbage('generational') collectgarbage('incremental') collectgarbage() collectgarbage('stop')\nvh.after(0, function() local x <close> = setmetatable({}, {__close = function() end}) local a = {1, 2, 3} vh.wait(5) local b = {a, a} vh.wait(0) error('at the end ' .. #b) end)");
        r.load();
        lh::ModState& m = *r.find("m")->state;
        m.memoryMost = m.mod.mem + room;
        for (int i = 0; i < 4 && r.on("m"); ++i) r.tick();
        if (r.on("m") || !clean(r, "m")) ++odd, std::printf("note  room for %zu bytes: %s\n", room, r.on("m") ? "it is still on" : "not clean");
        else if (has(r.error("m"), "at the end 2")) ++whole;
        else if (has(r.error("m"), "not enough memory")) ++ended;
        else ++odd, std::printf("note  room for %zu bytes: %s\n", room, r.error("m").c_str());
    }
    check("wherever the memory ends, the mod is turned off and nothing is left", !odd && whole > 10 && ended > 10, std::to_string(whole) + " whole, " + std::to_string(ended) + " ended, " + std::to_string(odd) + " odd");
}
void namesOfEvents() {
    Rig r;
    r.mod("m", R"(
local function why(f, name) local ok, e = pcall(f, name, print) vh.log(ok and 'good' or e:match('event.*') and e:gsub('^.-main.lua:%d+: ', '')) end
why(vh.on, 'A1_:.-z') why(vh.emit, 'A1_:.-z') why(vh.on, '*') why(vh.on, ('x'):rep(128)) why(vh.on, 5)
why(vh.on, '') why(vh.on, ('x'):rep(129)) why(vh.on, 'two words') why(vh.emit, 'a,b') why(vh.emit, '*') why(vh.on, '**') why(vh.on, 'a\0b') why(vh.on, 'gr\xC3\xBCn'))");
    r.load();
    std::vector<std::string> said;
    for (const std::string& l : r.game.lines) if (l.compare(0, 7, "Lua m: ") == 0) said.push_back(l.substr(7, l.find('\t') == std::string::npos ? std::string::npos : l.find('\t') - 7));
    const char* const wanted[] = {"good", nullptr, "good", "good", "good", "vh.on: the name of the event is empty", "vh.on: the name of the event has 129 bytes, 128 is the most",
                                  "vh.on: a blank cannot stand in the name of an event (place 4 of it)", "vh.emit: \",\" cannot stand in the name of an event (place 2 of it)",
                                  "vh.emit: \"*\" cannot stand in the name of an event (place 1 of it)", "vh.on: \"*\" cannot stand in the name of an event (place 1 of it)",
                                  "vh.on: the byte 0x00 cannot stand in the name of an event (place 2 of it)", "vh.on: the byte 0xC3 cannot stand in the name of an event (place 3 of it)"};
    check("one line for each name", said.size() == std::size(wanted), std::to_string(said.size()) + ": " + r.said("m"));
    for (size_t i = 0; i < std::size(wanted) && i < said.size(); ++i)
        if (wanted[i]) is("the name of an event", said[i], wanted[i]);  // the second one sends print, which JSON cannot hold
}
void pages() {
    Rig r;
    r.mod("a", R"(
local p, q = vh.page('First'), vh.page('Second')
p:action('do', function(...) vh.log('do', select('#', ...)) end)
p:toggle('switch', false, function(on) vh.log('switch', on) end)
p:choice('choice', {'x', 'y'}, 1, function(n) vh.log('choice', math.type(n), n) end)
p:slider('whole', 0, 10, 2, 4, function(n) vh.log('whole', math.type(n), n) end)
p:slider('half', 0, 1, 0.5, 0, function(n) vh.log('half', math.type(n), n) end)
p:link('there', q) p:info('note') p:section('head')
p:status('state', function() return setmetatable({}, {__tostring = function() return 'made' end}) end)
p:key('k', 'key', 'F5', function() vh.log('key') end)
q:action('again', function() q:clear() q:action('new', function() vh.log('new') end) vh.log('old') end)
vh.hotkey('F6', function() vh.open_page('Second') p:open() end) vh.hotkey('F7', vh.back)
)");
    r.mod("b", "vh.hotkey('F9', print) vh.page('P'):key('k', 'key', nil, print)", "name = The other\npermissions = none\n");
    r.load();
    Host& h = *r.host;
    const uint32_t gen = h.generation();
    auto& items = r.find("a")->pages[0].rows;
    for (size_t i = 0; i < 10; ++i) {  // as the menu does: the row shows the new value first
        if (i == 1) *items[i].on = true;
        if (i >= 2 && i <= 4) ++*items[i].value;
        h.select(gen, 0, 0, i);
    }
    is("what the functions of the rows get", r.said("a"), "do\t0 switch\ttrue choice\tinteger\t2 whole\tinteger\t6 half\tfloat\t0.5");
    h.select(gen - 1, 0, 0, 0), h.select(gen, 5, 0, 0), h.select(gen, 0, 9, 0), h.select(gen, 0, 0, 99);
    check("an old generation, wrong numbers: nothing", r.count("do\t0") == 1);
    is("a status row before it is asked", *items[8].text, "-");
    h.refresh(gen, 0, 0), h.refresh(gen - 1, 0, 0), h.refresh(gen, 0, 9);
    is("and after", *items[8].text, "made");
    h.select(gen, 0, 1, 0), h.select(gen, 0, 1, 0);
    check("a row may build its page again", has(r.said("a"), "old new"), r.said("a"));

    is("key: the page changed", h.bindKey(gen - 1, 0, 0, 9, 0x76), "the page changed");
    is("key: no key row", h.bindKey(gen, 0, 0, 0, 0x76), "not a key row");
    check("key: somebody has it", has(h.bindKey(gen, 0, 0, 9, 0x78), "The other"));
    is("key: the same", h.bindKey(gen, 0, 0, 9, 0x74), "");
    is("key: a new one", h.bindKey(gen, 0, 0, 9, 0x73), "");
    check("the old one is free, the new one works", !h.hotkey(0x74) && h.hotkey(0x73) && h.bound(0x73) && !h.bound(0x74) && items[9].vk == 0x73);
    check("it is stored", has(r.folder.read("a/store.json"), "\"key.k\":115"), r.folder.read("a/store.json"));
    h.takeWishes();
    h.hotkey(0x75), h.hotkey(0x76);
    const Host::Wishes w = h.takeWishes();
    check("wishes come once", w.openMod == 0 && w.openPage == 0 && w.back && h.takeWishes().openMod == -1);
    r.load();
    check("the stored key wins", r.find("a")->pages[0].rows[9].vk == 0x73);

    Rig s;
    s.mod("bad", "vh.page('P'):status('s', function() return setmetatable({}, {__tostring = function() error('no text') end}) end)");
    s.mod("endless", "vh.page('P'):status('s', function() return setmetatable({}, {__tostring = function() while true do end end}) end)");
    s.load();
    s.host->refresh(s.host->generation(), 0, 0), s.host->refresh(s.host->generation(), 1, 0);
    check("a status whose text fails", !s.on("bad") && has(s.error("bad"), "no text"), s.error("bad"));
    check("one that never ends", !s.on("endless") && has(s.error("endless"), "too much work in one go"));

    Rig q;
    q.mod("a", "vh.hotkey('F5', function() vh.ask_text('Name?', 'me', function(t) vh.log('a ' .. #t .. t) vh.ask_text('More?', '', function(m) vh.log(m) end) end) end)");
    q.mod("b", "vh.hotkey('F6', function() vh.ask_text('Other', '', function(t) vh.log('b ' .. t) end) end)");
    q.load();
    q.host->hotkey(0x74);
    const Host::Wishes ask = q.host->takeWishes();
    check("the question for the menu", ask.ask && ask.askTitle == "Name?" && ask.askStart == "me");
    q.host->answer(std::string("x\0y", 3));
    check("the line comes whole", q.said("a") == std::string("a 3x\0y", 6), q.said("a"));
    check("its function may ask again", q.host->takeWishes().askTitle == "More?");
    q.host->hotkey(0x75), q.host->answer("me");
    check("a second question takes the place of the first", q.said("b") == "b me" && !has(q.said("a"), "me"));
    q.host->hotkey(0x75), q.host->cancelAsk(), q.host->answer("late");
    check("left: never answered", !has(q.said("b"), "late"));
    q.host->hotkey(0x75), q.host->setOn(q.at("b"), true), q.host->answer("late");
    check("a mod that was loaded again is not answered", !has(q.said("b"), "late") && !q.host->takeWishes().ask);

    Rig w2;
    w2.mod("a", "local p = vh.page('P') vh.on_stop(function() p:open() end) vh.after(0, function() p:open() vh.ask_text('How much?', '5', function() vh.log('never') end) error('broken') end)");
    w2.mod("b", "local p = vh.page('P') vh.hotkey('F6', function() p:open() vh.ask_text('Mine', '', function(t) vh.log(t) end) end) vh.hotkey('F7', function() error('b broke') end)");
    w2.mod("c", "vh.hotkey('F8', function() error('c broke') end)");
    w2.load(), w2.host->takeWishes(), w2.tick();
    const Host::Wishes gone = w2.host->takeWishes();
    check("an error takes back what the mod asked of the menu", !w2.on("a") && !gone.ask && gone.openMod == -1 && gone.openPage == -1 && gone.rebuild);
    w2.host->hotkey(0x75), w2.host->hotkey(0x77);
    const Host::Wishes stays = w2.host->takeWishes();
    check("but not what another one asked", !w2.on("c") && stays.openMod == 1 && stays.ask && stays.askTitle == "Mine");
    w2.host->hotkey(0x75), w2.host->takeWishes(), w2.host->hotkey(0x76), w2.host->answer("late");
    check("a line that is typed already is not answered either", w2.said("b").empty() && !w2.on("b"), w2.said("b"));
}

// ---- the table of functions, small helpers ----------------------------------------------------------------------------------------
void table() {
    Rig r;
    std::string names, groups;
    std::set<std::string> seen;
    size_t rows = 0, later = 0;
    for (const lh::ApiChapter& c : lh::apiChapters())
        for (size_t i = 0; i < c.count; ++i) {
            const lh::ApiEntry& e = c.first[i];
            ++rows, later += e.run == lh::laterOn;
            check(std::string(e.name) + ": once, with its texts", seen.insert(e.name).second && e.takes && e.gives && c.title);
            const bool ofPage = !strncmp(e.name, "page:", 5);
            names += std::string(ofPage ? "page[#page + 1] = '" : "all[#all + 1] = '") + (ofPage ? e.name + 5 : e.name) + "'\n";
            if (e.group) groups += std::string("need['") + e.name + "'] = '" + e.group + "'\n";
        }
    const std::string lists = "local all, page, need = {}, {}, {}\n" + names + groups;
    r.mod("all", lists + "local p = vh.page('P') for _, n in ipairs(all) do if not vh.has(n) then vh.log('missing', n) end end for _, n in ipairs(page) do if type(p[n]) ~= 'function' then vh.log('missing', n) end end vh.log('done', vh == vinco, print == vh.log)");
    r.mod("none", lists + R"(
for n, g in pairs(need) do
  local ok, why = pcall(vh[n], 1, 2, 3)
  if ok or not why:find('vh.' .. n .. ' needs "permissions = ' .. g .. '"', 1, true) or not why:find('manifest.ini', 1, true) then vh.log('wrong', n, why) end
end
vh.log(pcall(vh.on, 5)) vh.log(pcall(vh.after, 1.5, print)) vh.log(pcall(vh.page('P').info)) vh.log('done'))", "permissions = none\n");
    r.load();
    is("every row is there, under both names", r.said("all"), "done\ttrue\ttrue");
    check("what the manifest does not name is refused with words", !has(r.said("none"), "wrong") && has(r.said("none"), "done"), r.said("none"));
    check("an error names the function and the place", has(r.said("none"), "vh.on, argument 2: a function, not nothing") && has(r.said("none"), "vh.after, argument 1:") && has(r.said("none"), "page:info: what stands in front of the colon has to be a page, not nothing"), r.said("none"));
    size_t allowed = 0;
    for (const lh::Permission& p : lh::permissions()) allowed += p.functions.size() - 1, check(std::string("the list of ") + p.name + " ends with null", !p.functions.back());
    check("nine groups", lh::permissions().size() == 9 && allowed == static_cast<size_t>(std::count(groups.begin(), groups.end(), '\n')));
    std::printf("note  %zu rows, %zu of them only announced\n", rows, later);
}
void helpers() {
    is("cut between characters", lh::cutText("ab\xC3\xA4", 3), "ab");
    is("whole", lh::cutText("ab\xC3\xA4", 4), "ab\xC3\xA4");
    is("three bytes", lh::cutText("\xE2\x82\xAC\xE2\x82\xAC", 5), "\xE2\x82\xAC");
    is("four bytes", lh::cutText("x\xF0\x9F\x98\x80", 4), "x");
    is("bytes that are no text", lh::cutText("\x80\x80\x80\x80\x80\x80", 4), "\x80\x80\x80\x80");
    for (const char* good : {"a.lua", "store.json", "A-b_c.1", "com10", "console", "com0", "lpt", "com", "nu", "-", "_", "a.nul", "0", "x.y.z"}) check(std::string("a plain name: ") + good, lh::plainName(good));
    for (const char* bad : {"", ".x", "x.", "a..b", "a/b", "a\\b", "con", "NUL.txt", "Com1", "lpt9.lua", "a b", "\xC3\xA4", "conin$", ".", "..", "...", "a..", "nul.", "AUX.tar.gz", "prn", "COM9.txt", "lPt1", "a:b", "a*", "~"}) check(std::string("no plain name: ") + bad, !lh::plainName(bad));
    check("65 letters are too many", !lh::plainName(std::string(65, 'a')) && lh::plainName(std::string(64, 'a')));
    check("a zero byte is no letter", !lh::plainName(std::string("a\0b", 3)) && !lh::plainName(std::string("nul\0", 4)));
    is("the words for the kinds of models", std::string(lh::wordFor(lh::VEHICLE)) + " " + lh::wordFor(lh::PED) + " " + lh::wordFor(lh::OBJECT), "vehicle ped object");
    check("the hash of a name", lh::joaat("adder") == 0xB779A091u && lh::joaat("ADDER") == 0xB779A091u && lh::joaat("") == 0);
    check("natives by name", lh::nativeNamed("PLAYER::PLAYER_PED_ID") && !lh::nativeNamed("PLAYER::NOBODY") && !lh::nativeNamed("") && !lh::nativeNamed("~~~"));

    Rig r;
    r.mod("m", "x = 1"), r.load();
    lh::ModState& m = *r.find("m")->state;
    std::string why, json;
    const bool good = lh::guarded(m, [](lua_State* L, void* with) {
        lua_newtable(L);
        lh::giveField(L, "truth", true), lh::giveField(L, "whole", 7), lh::giveField(L, "part", 0.5f), lh::giveField(L, "text", std::string("t\0t", 3).size()), lh::giveField(L, "words", "w");
        lh::giveList(L, std::vector<int>{4, 5}, [](lua_State* to, int v) { lh::giveValue(to, v); });
        lua_setfield(L, -2, "list");
        lua_getfield(L, 1, "truth");
        if (!lua_isboolean(L, -1)) luaL_error(L, "no truth");
        lua_getfield(L, 1, "list");
        std::string no;
        lh::jsonWrite(L, -1, static_cast<std::string*>(with), &no);
        if (lh::giveNil(L) != 1 || !lua_isnil(L, -1)) luaL_error(L, "no nil");
    }, &json, &why);
    check("values and lists for Lua", good && json == "[4,5]", why + json);
    json.clear();
    const bool placed = lh::guarded(m, [](lua_State* L, void* with) {
        Vector3 v{};
        v.x = 1.5f, v.y = -2.f, v.z = 0.1f;
        lh::giveVector(L, v);
        int fields = 0;
        for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1)) ++fields, lua_isinteger(L, -1) ? luaL_error(L, "a whole number") : 0;
        const Vector3 back = lh::vectorArg(L, 1);
        if (fields == 3 && back.x == v.x && back.y == v.y && back.z == v.z) *static_cast<std::string*>(with) = "same";
        lua_settop(L, 0);
        lh::giveTexts(L, {"b", std::string("a\0c", 3)});
        size_t length = 0;
        lua_rawgeti(L, 1, 2), lua_tolstring(L, -1, &length);
        if (lua_rawlen(L, 1) != 2 || length != 3) luaL_error(L, "the list of texts");
    }, &json, &why);
    check("a place to Lua and back: three fields", placed && json == "same", why);
    check("the host's own work under protection", !lh::guarded(m, [](lua_State* L, void*) { lua_getfield(L, 5, "x"), luaL_error(L, "wrong"); }, nullptr, &why) && r.on("m"), why);
    uint64_t back[4] = {1, 2, 3, 4};
    check("a native that is missing gives zeros", !lh::callWith(m.lua.get(), 5, nullptr, 0, back) && !back[0] && !back[3]);
#ifdef NDEBUG
    lh::hosted(*r.host, [&m] { lua_pushliteral(m.lua.get(), "nobody catches this"), lua_error(m.lua.get()); });
    check("an error outside of any call ends the mod, not the program", !r.on("m") && r.count("m turned off") == 1 && !r.host->inside().depth);
#endif
}

// ---- a test of a mod -----------------------------------------------------------------------------------------------------------
void underTest() {
    Rig r;
    r.mod("m", "local secret = 5\nlocal function use() return secret end\nvh.on_frame(function() use() end)\nlocal p = vh.page('P') p:toggle('Switch', false, function(on) vh.log('switch', on) end)");
    r.load();
    std::string why;
    check("a mod that is not there", !r.host->testStart(9, "@m/main.lua", "m", "", "", &why) && !why.empty());
    const char* const test = R"(
T.case("finds", function() T.ok("the local variable", T.get("secret") == 5) T.set("secret", 6) T.ok("and sets it", T.get("secret") == 6) end)
T.case("purse", function() T.ok("its own", vh.cash() == 5000 and select(1, vh.cash_add(5)) and vh.cash() == 5005) end)
T.case("fails", function() error("broke") end)
vh.notify("told") T.ok("notices", T.told("told"), T.notices())
)";
    check("it starts, with the mark of a UTF-8 file in front", r.host->testStart(0, "@m/main.lua", "m", std::string("\xEF\xBB\xBF") + test, "", &why), why);
    for (int i = 0; i < 2000 && r.host->tap.busy; ++i) r.tick(50), r.host->tap.shot.clear();
    int pass = 0, fail = 0;
    for (const auto& s : r.host->tap.said) ++(s.verdict == 0 ? pass : fail), s.verdict == 1 ? std::printf("note  %s - %s\n", s.name.c_str(), s.detail.c_str()) : 0;
    check("it ends, with one failure", !r.host->tap.busy && fail == 1 && pass >= 4, std::to_string(pass) + " and " + std::to_string(fail));
    check("the switch was turned and turned back", has(r.said("m"), "switch\ttrue") && !*r.find("m")->pages[0].rows[0].on);
}
// ---- code review 2026-12-25 ---------------------------------------------------------------------------------------------------
void review() {
    // vh.has with a path that goes round: each part left a value on the stack of the C function, which has room for 20.
    Rig r;
    r.mod("m", "vh.round = vh\nvh.log('has', vh.has(('round.'):rep(200000) .. 'page'), vh.has(('round.'):rep(200000) .. 'nothing'), vh.has('round.round.log'), vh.has('page.x'), vh.has(''), vh.has('.'), vh.has('page.'))\n"
               "local long = ('x'):rep(5000)\nvh.log('words', vh.translate(long) == long, vh.translate('Back'))");
    r.load();
    check("a path of 200,000 parts is followed, and the mod runs on", r.on("m") && has(r.said("m"), "has\ttrue\tfalse\ttrue\tfalse\tfalse\tfalse\tfalse"), r.said("m") + r.error("m"));
    check("a text that is no line of the language files comes back as it is", has(r.said("m"), "words\ttrue\tBack"), r.said("m"));

    // What a mod waits for the game inside of a call (a thing being made) is not its work: 546 of 1,046 minutes of the logs blamed mods for it.
    Rig w;
    w.mod("m", "vh.on_frame(function() local _, _, a = vh.clock() vh.log('waits') local _, _, b = vh.clock() vh.log('rest', b - a) end)");
    w.load();
    for (int i = 0; i < 3; ++i) w.tick();
    const std::string costs = w.host->costs();
    double each = 0, longest = 0;
    const bool read = sscanf_s(costs.c_str(), "m %lf/%lf ms", &each, &longest) == 2;
    check("the time waited inside of a call is not among the costs of the mod", read && w.game.waited == 120'000'000 && longest < 20 && each < 20, costs);
    check("and vh.clock tells it", has(w.said("m"), "rest\t40.0"), w.said("m"));
}
}  // namespace

int main() {
    SetConsoleOutputCP(CP_UTF8);
    finding(), versions(), switches(), errors(), errorsEverywhere(), limits(), endless(), asInLua(), memoryWhileCalled(), memoryOfRows(), comesBack(), ring(), switchesInside(), endings();
    heldFiles(), storeAndCleanUp(), stores(), liveReload(), ticksOfAMod(), pauses(), namesOfEvents(), pages(), table(), helpers(), underTest(), review();
    return vtest::finish("luabasetest");
}
