// JSON, the store and the files of a mod (menu/lua/json.cpp, store.cpp; SPEC lua-host 1.4, 2.3, 2.10): what the contract in Lua cannot
// see, because it needs a look at the bytes on the disk, a file somebody holds, or a Lua state without a mod.
#include <windows.h>

#include <algorithm>
#include <functional>
#include <thread>

#include "../menu/file_core.h"
#include "../menu/lua/inside.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
namespace {

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
bool is(const std::string& what, const std::string& got, const std::string& wanted) {
    return check(what, got == wanted, "\"" + got.substr(0, 200) + "\", not \"" + wanted.substr(0, 200) + "\"");
}
std::string times(const std::string& part, int count) {
    std::string all;
    while (count-- > 0) all += part;
    return all;
}

// What this thread has worked so far, in ms: other programs on a busy computer do not count.
uint64_t worked() {
    FILETIME begun, ended, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &begun, &ended, &kernel, &user)) return 0;
    const auto ms = [](const FILETIME& t) { return ((static_cast<uint64_t>(t.dwHighDateTime) << 32) + t.dwLowDateTime) / 10000; };
    return ms(kernel) + ms(user);
}

// ---- JSON on a Lua state of its own ---------------------------------------------------------------------------------------------
struct Lua {
    lua_State* const L = luaL_newstate();
    Lua() { luaL_openlibs(L); }
    ~Lua() { lua_close(L); }
    // The value of a piece of Lua as JSON, or "no: " and the reason.
    std::string write(const std::string& code) {
        if (luaL_dostring(L, code.c_str()) != LUA_OK) return std::string("lua: ") + lua_tostring(L, -1);
        lua_settop(L, 1);
        std::string out, why;
        const bool good = lh::jsonWrite(L, 1, &out, &why);
        const int top = lua_gettop(L);
        lua_settop(L, 0);
        return top != 1 ? "the stack is not as it was" : good ? out : "no: " + why;
    }
    // A text read and written again, or "no: " and the reason.
    std::string again(const std::string& text) {
        std::string out, why;
        const bool good = lh::jsonRead(L, text, &why);
        const int top = lua_gettop(L);
        const bool written = good && lh::jsonWrite(L, 1, &out, &why);
        lua_settop(L, 0);
        return top != (good ? 1 : 0) ? "the stack is not as it was" : written ? out : "no: " + why;
    }
};

void writing() {
    Lua lua;
    const struct { const char *code, *json; } good[] = {
        {"return nil", "null"}, {"return true", "true"}, {"return 7", "7"}, {"return math.mininteger", "-9223372036854775808"},
        {"return 1.0", "1.0"}, {"return -0.0", "-0.0"}, {"return 0.1", "0.10000000000000001"}, {"return 1/3", "0.33333333333333331"}, {"return 1e17", "1e+17"},
        {"return 2.0^53", "9007199254740992.0"}, {"return 1e-7", "9.9999999999999995e-08"},
        {"return '\"\\\\/\\n\\r\\t\\0\\b\\x1f\\x7f\\xff'", "\"\\\"\\\\/\\n\\r\\t\\u0000\\b\\u001f\x7f\xff\""},
        {"return {}", "[]"}, {"return {{}, 'a', {b = {}}}", "[[],\"a\",{\"b\":[]}]"}, {"return {['1'] = 1}", "{\"1\":1}"}, {"return {[1.0] = true}", "[true]"}, {"return {['a\\0b'] = 1}", "{\"a\\u0000b\":1}"},
        // no code of a mod runs: neither its lengths nor its fields count
        {"return setmetatable({1}, {__index = function() error('x') end, __len = function() error('x') end, __pairs = function() error('x') end})", "[1]"},
    };
    for (const auto& one : good) is(std::string("written: ") + one.code, lua.write(one.code), one.json);
    for (const char* code : {"0/0", "1/0", "-1/0", "{1, nil, 3}", "{[0] = 1}", "{[-1] = 1}", "{[1.5] = 1}", "{1, a = 1}", "{a = 1, 2}", "{[true] = 1}", "{[{}] = 1}", "{a = 1, [true] = 1}", "print", "{print}", "coroutine.create(print)",
                             "io.stdout", "{x = {y = {0/0}}}"}) {
        const std::string said = lua.write(std::string("return ") + code);
        check(std::string("not written: ") + code, said.compare(0, 4, "no: ") == 0 && said.size() > 8, said);
    }
    const std::string deep = "local t = {} for _ = 2, %d do t = {t} end return t", named = "local t = {} for _ = 2, %d do t = {a = t} end return t";
    const auto with = [](std::string code, int n) { return code.replace(code.find("%d"), 2, std::to_string(n)); };
    is("64 deep", lua.write(with(deep, 64)), times("[", 64) + times("]", 64));
    check("65 are too many, of both kinds", has(lua.write(with(deep, 65)), "more than 64") && has(lua.write(with(named, 65)), "more than 64"));
    check("a table that holds itself", has(lua.write("local t = {} t.t = t return t"), "hold itself"));
    const uint64_t from = worked();
    const std::string shared = lua.write("local t = {'x'} for _ = 1, 40 do t = {t, t} end return t");
    check("tables that share tables end at a size", has(shared, "64 MB"), shared.substr(0, 100));
    check("and in a moment", worked() - from < 5000, std::to_string(worked() - from) + " ms");
    check("the size a caller can take is the end of it, to the byte", [&] {
        luaL_dostring(lua.L, "local t = {'x'} for _ = 1, 40 do t = {t, t} end return t, {1, 2}, 'four'");
        std::string out, why;
        const bool stopped = !lh::jsonWrite(lua.L, 1, &out, &why, 32u << 10) && out.size() > (32u << 10) && out.size() < (33u << 10) && why == "more than 32 KB";
        const bool exact = lh::jsonWrite(lua.L, 2, &out, &why, 5) && out == "[1,2]" && !lh::jsonWrite(lua.L, 2, &out, &why, 4) && lh::jsonWrite(lua.L, 3, &out, &why, 6) && !lh::jsonWrite(lua.L, 3, &out, &why, 5);
        lua_settop(lua.L, 0);
        return stopped && exact;
    }());
    check("one long text many times, too", has(lua.write("local s = ('x'):rep(8 << 20) local t = {} for i = 1, 1000 do t[i] = s end return t"), "64 MB"));
}

void reading() {
    Lua lua;
    const struct { const char *text, *json; } good[] = {
        {" \t\r\n1 \n", "1"}, {"01", "1"}, {"-0", "0"}, {"1.", "1.0"}, {"1.e2", "100.0"}, {"1E+2", "100.0"}, {"-9223372036854775808", "-9223372036854775808"}, {"9223372036854775807", "9223372036854775807"},
        {"9223372036854775808", "9.2233720368547758e+18"}, {"\"\\b\\f\\/\\u0041\\u00E4\\u20ac\\uD83D\\uDE42\"", "\"\\b\\f/A\xC3\xA4\xE2\x82\xAC\xF0\x9F\x99\x82\""},
        {"\"\\ud800\\udc00\\udbff\\udfff\"", "\"\xF0\x90\x80\x80\xF4\x8F\xBF\xBF\""}, {"\"\xff\"", "\"\xff\""}, {"[1,null]", "[1]"}, {"[null]", "[]"}, {"{\"x\":1,\"x\":[2]}", "{\"x\":[2]}"}, {"{\"x\":1,\"x\":null}", "[]"}, {"{\"\":1}", "{\"\":1}"},
        {" { \"a\" : [ 1 , 2 ] } ", "{\"a\":[1,2]}"},
    };
    for (const auto& one : good) is(std::string("read: ") + one.text, lua.again(one.text), one.json);
    check("there and back without a loss", lua.again(lua.write("return {1, 2.0, 0.1, -1e-300, 5e-324, math.maxinteger, 'a\\0b', false}")) == lua.write("return {1, 2.0, 0.1, -1e-300, 5e-324, math.maxinteger, 'a\\0b', false}"));
    check("a number beyond all floats is read as today, and cannot be written", has(lua.again("1e999"), "inf or nan"));
    // The number is that of the bytes in front of the fault.
    const struct { const char* text; int at; } bad[] = {
        {"", 0}, {"  ", 2}, {"tru", 0}, {" nan", 1}, {"+1", 0}, {".5", 0}, {"-", 1}, {"-.5", 1}, {"1e", 2}, {"1e+", 3}, {"0x10", 1}, {"1 2", 2}, {"[1", 2}, {"[1,]", 3}, {"[1 2]", 3}, {"[,1]", 1}, {"{\"a\" 1}", 5}, {"{a:1}", 1},
        {"{\"a\":1,}", 7}, {"{\"a\":}", 5}, {"{1:2}", 1}, {"[1]]", 3}, {"\"open", 0}, {"[\"open", 1}, {"\"a\nb\"", 2}, {"\"a\tb\"", 2}, {"\"\\x\"", 1}, {"\"\\u12\"", 5}, {"\"\\u00G0\"", 5}, {"\"\\ud83d\"", 1}, {"\"\\ud83d\\u0041\"", 1},
        {"\"\\ud83dab\"", 1}, {"\"a\\ude00\"", 2}, {"\"a\\", 2}, {"'a'", 0}, {"\xEF\xBB\xBF" "1", 0}, {"// 1", 0},
    };
    for (const auto& one : bad) {
        const std::string said = lua.again(one.text), place = " (at byte " + std::to_string(one.at) + ")";
        check(std::string("refused: ") + one.text, said.compare(0, 4, "no: ") == 0 && said.size() > place.size() + 6 && said.substr(said.size() - place.size()) == place, said + ", not at " + std::to_string(one.at));
    }
    check("a zero byte is no end", has(lua.again(std::string("1\0", 2)), "at byte 1") && has(lua.again(std::string("\"a\0\"", 4)), "at byte 2") && has(lua.again(std::string("\0", 1)), "at byte 0"));
    is("64 deep", lua.again(times("[", 64) + times("]", 64)), times("[", 64) + times("]", 64));
    check("65 are too many", has(lua.again(times("[", 65) + times("]", 65)), "at byte 64") && has(lua.again(times("{\"a\":", 64) + "{}" + times("}", 64)), "more than 64"));
    check("a hundred thousand brackets hold nobody up", has(lua.again(times("[", 100000)), "at byte 64"));

    // Pieces of JSON in any order: a value that is written and read again the same, or a refusal; the stack as before either way.
    static const char* const pieces[] = {"[", "]", "{", "}", ",", ":", "\"", "\"a\"", "1", "-2.5", "null", "true", " ", "\\", "\\u0041", "\\ud83d", "\\ude42", "1e5", "\"k\":", "e", "\n", "[1,2]", "{\"x\":1}", "\xC3"};
    uint32_t seed = 20261223;
    int read = 0, wrong = 0;
    for (int i = 0; i < 60000; ++i) {
        std::string text;
        const auto dice = [&seed](uint32_t sides) { return (seed = seed * 1664525u + 1013904223u) >> 16, (seed >> 16) % sides; };
        for (uint32_t n = 1 + dice(8); n--;) text += pieces[dice(static_cast<uint32_t>(std::size(pieces)))];
        const std::string first = lua.again(text);
        if (first == "the stack is not as it was") ++wrong;
        if (first.compare(0, 4, "no: ") == 0) {
            if (!has(first, " (at byte ") && !has(first, "a list with gaps") && !has(first, "inf or nan")) ++wrong, std::printf("note  %s: %s\n", text.c_str(), first.c_str());  // 1e511
            continue;
        }
        ++read;
        if (first.find('{') == std::string::npos && lua.again(first) != first) ++wrong, std::printf("note  %s: %s\n", text.c_str(), first.c_str());  // the order in an object is free
    }
    check("60,000 texts of pieces", !wrong && read > 1000, std::to_string(read) + " read, " + std::to_string(wrong) + " wrong");
}

// ---- mods and their folder ------------------------------------------------------------------------------------------------------
struct Stage : lh::Game {
    uint64_t now = 100000;
    std::vector<std::string> lines;
    uint64_t ticks() override { return now; }
    uint64_t runNumber() override { return 1; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& t) override { lines.push_back(t); }
    std::vector<std::string> told;
    void notify(const std::string& t) override { told.push_back(t); }
    lh::NativeAnswer callNative(uint64_t, const uint64_t*, int) override { return {}; }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
};
struct Rig {
    vtest::TempFolder folder{"vinco-luastore"};
    Stage game;
    std::unique_ptr<lh::Host> host = std::make_unique<lh::Host>(game);
    // One mod "m". Its functions F1 to F9 stand for what it does later.
    explicit Rig(const std::string& code, const std::string* store = nullptr) {
        folder.put("m/main.lua", code), folder.put("m/manifest.ini", "permissions = files\n");
        if (store) folder.put("m/store.json", *store);
        host->loadAll(folder.path().wstring());
        check("it runs", on(), host->mods()[0]->error);
    }
    fs::path file(const char* name = "store.json") const { return folder.path() / "m" / name; }
    std::string store() const { return folder.read("m/store.json"); }
    bool on() const { return host->mods()[0]->on; }
    void key(int f) { host->hotkey(0x6F + f); }
    void tick(uint64_t ms = 10, bool eventsOnly = false) { game.now += ms, host->frame(eventsOnly); }
    int count(const std::string& part) const {
        return static_cast<int>(std::count_if(game.lines.begin(), game.lines.end(), [&](const std::string& l) { return has(l, part); }));
    }
    std::string said() const {  // the last line of the mod's own
        for (size_t i = game.lines.size(); i--;)
            if (game.lines[i].compare(0, 7, "Lua m: ") == 0 && game.lines[i].compare(7, 11, "store.json:")) return game.lines[i].substr(7);
        return "";
    }
};
struct Holder {  // as a virus scanner: nobody else gets in
    HANDLE it;
    explicit Holder(const fs::path& p, DWORD share = 0) : it(INVALID_HANDLE_VALUE) {
        for (int i = 0; i < 500 && it == INVALID_HANDLE_VALUE; ++i) {  // a real scanner may have it for a moment, right after it was written
            if (i) Sleep(10);
            it = CreateFileW(p.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr);
            if (it == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND) break;
        }
        if (it == INVALID_HANDLE_VALUE) check("the file is held", false, std::to_string(GetLastError()));
    }
    ~Holder() { free(); }
    void free() { if (it != INVALID_HANDLE_VALUE) CloseHandle(it), it = INVALID_HANDLE_VALUE; }
};

// A program that has files for a moment lets go of them while the host works. The host waits for 100 ms: files that are free 80 ms after it
// began have to be written, however busy the computer is. Were they free later than that, the round shows nothing and is done again.
// round() prepares it and gives {let go, work, whether all is written}; a round that went well counts always.
struct Round { std::function<void()> letGo, work; std::function<bool()> good; };
void letGoMeanwhile(const std::string& what, DWORD after, const std::function<Round()>& round) {
    for (int i = 0; i < 40; ++i) {
        const Round one = round();
        const uint64_t from = lh::nowNs();
        uint64_t free = 0;
        std::thread scanner([&] { Sleep(after), one.letGo(), free = lh::nowNs(); });
        one.work();
        scanner.join();
        const uint64_t took = (free - from) / 1000000;
        if (one.good()) return void(check(what, true));
        if (took < 80) return void(check(what, false, "free after " + std::to_string(took) + " ms, and not written"));
    }
    std::printf("note  %s: not shown, this computer is too busy\n", what.c_str());
}

// What an author reads, word for word: one sentence that says what cannot be written.
void encodeSays() {
    const struct { const char *code, *said; } all[] = {
        {"print", "a function cannot be written as JSON"},
        {"{list = {print}}", "a function cannot be written as JSON"},
        {"coroutine.create(print)", "a coroutine cannot be written as JSON"},
        {"vh.page('A page')", "an entity or a page cannot be written as JSON"},
        {"0/0", "inf or nan: JSON has no number for it"},
        {"{[true] = 1}", "a table must be a list (1, 2, 3 ...) or have only texts as keys"},
        {"{1, a = 1}", "a table must be a list (1, 2, 3 ...) or have only texts as keys"},
        {"{1, nil, 3}", "a list with gaps: an entry between 1 and the last one is nil"},
        {"(function() local t = {} t.t = t return t end)()", "more than 64 tables inside each other - does one hold itself?"},
        {"(function() local t = {'x'} for _ = 1, 40 do t = {t, t} end return t end)()", "more than 64 MB"},
    };
    for (const auto& one : all) {
        Rig r(std::string("local ok, why = pcall(vh.json.encode, ") + one.code + ") vh.log(tostring(ok) .. ' ' .. tostring(why))");
        is(std::string("vh.json.encode of ") + one.code, r.said(), std::string("false vh.json.encode: the value cannot be written: ") + one.said);
    }
}

void noStore() {  // what lies there is no store: every byte of it is kept
    const std::string read = "vh.log(#vh.store.keys()) vh.store.set('new', 1)";
    for (const std::string& text : {std::string("\xEF\xBB\xBF{\"a\":1"), std::string("5"), std::string("{\"a\":1} x"), std::string(200, '\0'), std::string("[1]"), std::string("null"), std::string("\"\"")}) {
        Rig r(read, &text);
        is("kept as it was: " + text.substr(0, 12), r.folder.read("m/store.json.bad"), text);
        check("and the store starts empty", r.store() == "{\"new\":1}" && r.said() == "0" && r.count("It is kept as store.json.bad") == 1, r.store());
        check("and the player hears of it once", std::count_if(r.game.told.begin(), r.game.told.end(), [](const std::string& s) { return s.find("its saved data is damaged") != std::string::npos; }) == 1);
    }
    for (const std::string& text : {std::string(), std::string(" \r\n"), std::string("[]"), std::string("{}"), std::string("\xEF\xBB\xBF")}) {
        Rig r(read, &text);
        check("an empty one is none of these: " + text, r.store() == "{\"new\":1}" && !fs::exists(r.file("store.json.bad")) && !r.count("store.json"));
    }
    const std::string big = "{\"a\":\"" + std::string(4u << 20, 'x') + "\"}";
    Rig r("vh.store.clear()", &big);
    check("too big, and the first use empties it: kept as well", r.store() == "{}" && r.folder.read("m/store.json.bad") == big);
    const std::string untouched = "{broken";
    Rig quiet("vh.log('never asks')", &untouched);
    quiet.host->setOn(0, false);
    check("who never asks for the store changes nothing", quiet.store() == untouched && !fs::exists(quiet.file("store.json.bad")));
}

void values() {
    Rig r(R"(
local S = vh.store
local function deep(n) local t = {} for _ = 2, n do t = {t} end return t end
S.set('deep', 1)
vh.log(S.get('deep'), pcall(S.set, 'deep', deep(64)))
S.set('deep', deep(63))
vh.hotkey('F1', function() S.set('later', 1) end)
vh.hotkey('F2', function()
  local most = 2 * 1024 * 1024
  S.set('deep', nil) S.set('text', ('x'):rep(most - 2)) local a = pcall(S.set, 'text', ('x'):rep(most - 1))
  S.set('list', {('x'):rep(most - 4)}) local b = pcall(S.set, 'list', {('x'):rep(most - 3)})
  vh.log(a, b, #S.get('text') - most, #S.get('list')[1] - most)
end)
vh.hotkey('F3', function() S.set('list', nil) end)
vh.hotkey('F4', function() S.clear() for _, k in ipairs({'b', 'a\0', 'a', '\xff', 'Z', 12, 1.5}) do S.set(k, k) end local t = S.keys() for i = 1, #t do t[i] = t[i]:gsub('\0', '0') end vh.log(table.concat(t, ' '), S.get(12), S.get('1.5')) end)
vh.hotkey('F5', function() local t = {n = 1} S.set('t', t) S.get('t').n = 2 vh.log(t.n, S.get('t').n) S.set('u', 0) end)
vh.hotkey('F6', function() vh.log(select('#', S.get('none')), S.get('none', false), select(2, pcall(S.get, '')), (select(2, pcall(S.set, 'x')))) S.set(nil, 1) end)
vh.hotkey('F7', function()
  local all = ''
  for _, e in ipairs({(select(2, pcall(S.get))), (select(2, pcall(S.delete))), (select(2, pcall(S.delete, {}))), (select(2, pcall(S.set, {}, 1)))}) do all = all .. e .. '; ' end
  vh.log(all)
end)
)");
    check("64 deep would make a store of 65 that nobody can write: refused, the old value stays", has(r.said(), "1\tfalse") && has(r.said(), "more than 64"), r.said());
    r.key(1), r.tick(1100);
    check("63 are written, with the store itself 64", has(r.store(), times("[", 63) + times("]", 63)) && has(r.store(), "\"later\":1") && !r.count("store.json: "));
    r.host->setOn(0, true);
    check("and read again", r.on() && !fs::exists(r.file("store.json.bad")));

    r.key(2), r.tick(1100);
    is("2 MiB and not one byte more", r.said(), "false\tfalse\t-2\t-4");
    check("over 4 MiB: the file stays as it was", r.count("it would be over 4 MB") == 1 && r.store().size() < 1000 && r.on(), std::to_string(r.store().size()));
    r.tick(5000);
    check("nobody tries in vain", r.count("over 4 MB") == 1);
    r.key(3), r.tick(1100);
    check("the next change tries again", has(r.store(), "\"text\":\"xxx") && !has(r.store(), "\"list\""), std::to_string(r.store().size()));
    r.key(4);
    is("keys by their bytes, numbers as texts", r.said(), "1.5 12 Z a a0 b \xff\t12\t1.5");
    r.key(5), r.tick(1100);
    check("a copy is kept, and what get gives is the stored table", r.said() == "1\t2" && has(r.store(), "\"t\":{\"n\":2}"), r.said() + r.store());
    r.key(7);
    is("what is missing is called nothing, for all three", r.said(), "vh.store.get, argument 1: a text, not nothing; vh.store.delete, argument 1: a text, not nothing; vh.store.delete, argument 1: a text, not a table; vh.store.set, argument 1: a text, not a table; ");
    r.key(6);
    check("defaults and refusals", has(r.said(), "1\tfalse") && has(r.said(), "vh.store.get: a key") && has(r.said(), "vh.store.set: the value is missing"), r.said());
    check("no key is an error of the mod", !r.on() && r.count("vh.store.set, argument 1: a text, not nil"));
}

void heldWhileWriting() {
    Rig r("local n = 0 vh.store.set('n', 0) vh.hotkey('F1', function() n = n + 1 vh.store.set('n', n) end)");
    is("at once", r.store(), "{\"n\":0}");
    r.tick(2000);
    {
        const Holder held(r.file());
        r.key(1);
        const auto told = [&r] { return r.count("could not be written"); };
        check("the first failure is told", told() == 1);
        // the next tries after 1, 2, 3 ... seconds: the tenth is 45 s later
        for (int s = 0; s < 44; ++s) r.tick(1000);
        check("the ones behind it are not", told() == 1);
        for (int s = 0; s < 3; ++s) r.tick(1000);
        check("the tenth is", told() == 2, std::to_string(told()));
        for (int s = 0; s < 600; ++s) r.tick(1000);
        check("no other one", told() == 2 && r.on());
    }
    for (int s = 0; s < 31; ++s) r.tick(1000);
    is("half a minute at most until it is there", r.store(), "{\"n\":1}");
    check("no half file stays", !fs::exists(r.file("store.json.part")));

    // The mod ends in the moment in which the scanner has the file.
    for (int way = 0; way < 2; ++way) {
        std::unique_ptr<Rig> one;
        std::unique_ptr<Holder> held;
        letGoMeanwhile(way ? "the program ends: the last value is waited for" : "switched off: the last value is waited for", 35, [&]() -> Round {
            held.reset();
            one = std::make_unique<Rig>("local n = 0 vh.store.set('n', 0) vh.hotkey('F1', function() n = n + 1 vh.store.set('n', n) end)");
            one->tick(2000), one->key(1), one->key(1);
            is("the second value waits", one->store(), "{\"n\":1}");
            held = std::make_unique<Holder>(one->file());
            return {[&] { held->free(); }, [&] { if (way) one->host.reset(); else one->host->setOn(0, false); }, [&] { return one->store() == "{\"n\":2}"; }};
        });
    }
}

// What failed because the memory was full passes, and is no store that JSON cannot hold.
void memoryFull() {
    const char* const full = R"(
local keep = {}
local t = {} for _ = 2, 60 do t = {t} end
vh.store.set('d', 0) vh.store.set('t', t) t = nil collectgarbage() collectgarbage()
vh.hotkey('F1', function()
  pcall(function() local s = 'x' while true do s = s .. s keep[#keep + 1] = s end end)
  pcall(function() while true do keep[#keep + 1] = {} end end)
  for _ = 1, 10 do keep[#keep] = nil end  -- some 500 bytes for the mod itself; to write the store takes ten times that
  vh.store.set('d', 1)
  for i = 1, 20 do local s = 'a' .. i end  -- the store has left nothing behind
end)
vh.hotkey('F2', function() keep = nil collectgarbage() end)
)";
    for (int freed = 0; freed < 2; ++freed) {  // the mod's own limit does not count for the host's work on its store
        Rig r(full);
        r.tick(5000), r.key(1);
        if (freed) r.key(2);
        r.tick(5000), r.host->setOn(0, false);
        check(freed ? "set with a full memory that is freed" : "set with a full memory that stays full", has(r.store(), "\"d\":1") && !r.count("store.json") && !r.count("turned off"), r.store());
    }

    // No memory from the system either: a store that nests makes the stack of Lua grow, and that is refused.
    static bool none = false;
    static struct { lua_Alloc call; void* with; } old;
    const auto rig = [] {
        auto r = std::make_unique<Rig>("local t = {} for _ = 2, 60 do t = {t} end vh.store.set('t', t) collectgarbage() collectgarbage() "
                                       "local n = 0 vh.hotkey('F1', function() n = n + 1 vh.store.set('n', n) end)");
        r->tick(5000), r->key(1), r->key(1);  // the second one waits
        lua_State* L = r->host->mods()[0]->state->lua.get();
        lua_gc(L, LUA_GCCOLLECT), lua_gc(L, LUA_GCCOLLECT);
        old.call = lua_getallocf(L, &old.with);
        lua_setallocf(L, [](void*, void* block, size_t had, size_t wanted) -> void* { return none && wanted && (!block || wanted > had) ? nullptr : old.call(old.with, block, had, wanted); }, nullptr);
        return r;
    };
    auto r = rig();
    none = true;
    for (int s = 0; s < 5; ++s) r->tick(1000);
    check("no memory: it is told once and tried again", r->count("not enough memory, it is tried again") == 1 && has(r->store(), "\"n\":1") && r->on(), r->game.lines.back());
    none = false;
    for (int s = 0; s < 5; ++s) r->tick(1000);
    check("and written when there is some", has(r->store(), "\"n\":2"), r->store());
    r.reset(), r = rig();  // the old one first: it still gives its memory back
    none = true, r->tick(2000), none = false;
    r->host->setOn(0, false);
    check("or when the mod ends", r->count("it is tried again") == 1 && has(r->store(), "\"n\":2"), r->store());
    r.reset(), r = rig();
    none = true, r->tick(2000), r->host->setOn(0, false), none = false;
    check("nothing is left but to say that it is lost", r->count("not enough memory, the last changes are lost") == 1 && has(r->store(), "\"n\":1"), r->store());

    // What JSON could not hold was taken out again, without another change: the end of the mod is the last chance.
    Rig mended("vh.store.set('t', {}) vh.hotkey('F1', function() vh.store.get('t').f = print vh.store.set('a', 1) end) vh.hotkey('F2', function() vh.store.get('t').f = nil end)");
    mended.tick(5000), mended.key(1), mended.key(2), mended.host->setOn(0, false);
    check("a store that became good again is written at the end", has(mended.store(), "\"a\":1") && mended.count("store.json: a function") == 1, mended.store());
}

// In a pause the mods' clock stands: what failed is tried again by the one that does not.
void heldInAPause() {
    const char* const counts = "local n = vh.store.get('n', 0) vh.store.set('n', n) vh.hotkey('F1', function() n = n + 1 vh.store.set('n', n) end)";
    const auto pause = [](Rig& r, DWORD ms) {
        for (const ULONGLONG from = GetTickCount64(); GetTickCount64() - from < ms; Sleep(10)) r.tick(0, true);
        r.tick(0, true);  // the last sleep may have been a long one
    };
    Rig r(counts);
    r.key(1);
    {
        const Holder held(r.file());
        r.tick(0, true), r.tick(0, true);
        check("one try, not one in every frame", r.host->mods()[0]->state->store.fails == 1);
    }
    pause(r, 1500);
    is("held in the first moment of a pause, written in it", r.store(), "{\"n\":1}");
    {
        const Holder held(r.file());
        r.tick(2000), r.key(1);
        for (int s = 0; s < 60; ++s) r.tick(1000);
        check("the tries are far apart by now", r.host->mods()[0]->state->store.fails > 8);
    }
    pause(r, 1500);
    is("but in a pause every second", r.store(), "{\"n\":2}");
    {
        const Holder held(r.file());
        r.tick(2000), r.key(1), r.host->setOn(0, false);
    }
    pause(r, 1500);
    is("a mod that is off already, too", r.store(), "{\"n\":3}");
}

// The file is held when the mod ends: the store waits in the host, and the mod goes on with it.
void heldAtTheEnd() {
    const char* const counts = "local n = vh.store.get('n', 0) vh.log('starts with ' .. n) vh.hotkey('F1', function() n = n + 1 vh.store.set('n', n) end) vh.hotkey('F2', function() error('x') end)";
    {
        std::unique_ptr<Rig> r;
        std::unique_ptr<Holder> held;
        letGoMeanwhile("it had failed before, and is waited for all the same", 20, [&]() -> Round {
            held.reset();
            r = std::make_unique<Rig>(counts);
            r->key(1), r->tick(5000);
            held = std::make_unique<Holder>(r->file());
            r->key(1);  // fails at once
            return {[&] { held->free(); }, [&] { r->host->setOn(0, true); }, [&] { return r->store() == "{\"n\":2}"; }};
        });
        is("and the mod goes on with it", r->said(), "starts with 2");
    }
    for (const DWORD share : {DWORD(0), DWORD(FILE_SHARE_READ)}) {
        Rig r(counts);
        r.key(1), r.tick(5000);
        {
            Holder held(r.file(), share);
            r.key(1);
            uint64_t took = 1000;
            for (int i = 0; i < 20 && took >= 180; ++i) {  // each time the same wait: a busy computer makes one longer, not all
                const uint64_t from = lh::nowNs();
                r.host->setOn(0, true);
                took = std::min(took, (lh::nowNs() - from) / 1000000);
            }
            check("held for longer: 100 ms and no more", took >= 80 && took < 180, std::to_string(took) + " ms");
            check("it runs with the last value", r.on() && r.said() == "starts with 2" && r.host->inside().left.empty(), r.said());
            r.host->setOn(0, true);
            check("and once more", r.on() && r.said() == "starts with 2", r.said());
        }
        for (int s = 0; s < 31; ++s) r.tick(1000);  // after many tries in vain the next one may be half a minute away
        is("written when the file is free, though nobody set anything", r.store(), "{\"n\":2}");
        r.key(1), r.tick(2000);
        is("and it goes on from there", r.store(), "{\"n\":3}");
        {
            const Holder held(r.file(), share);
            r.key(1), r.tick(500), r.host->setOn(0, false);
            for (int s = 0; s < 3; ++s) r.tick(1000);
            is("switched off: nothing yet", std::to_string(r.host->inside().left.size()), "1");
        }
        for (int s = 0; s < 10; ++s) r.tick(1000);
        check("then it comes by itself, too", r.store() == "{\"n\":4}" && r.host->inside().left.empty(), r.store());
        r.host->setOn(0, true);
        is("one more start", r.said(), "starts with 4");
        {
            const Holder held(r.file(), share);
            r.key(2);
            check("an error of the mod", !r.on());
            r.host->loadAll(r.folder.path().wstring());
        }
    }
    {   // held for good: a file that is write-protected
        Rig r(counts);
        r.key(1), r.tick(5000);
        SetFileAttributesW(r.file().c_str(), FILE_ATTRIBUTE_READONLY);
        r.key(1), r.host->loadAll(r.folder.path().wstring());
        check("the mod runs on", r.on() && r.said() == "starts with 2" && r.store() == "{\"n\":1}", r.said());
        r.host->setOn(0, false);
        for (int s = 0; s < 400; ++s) r.tick(1000);
        check("off: tried again without filling the log", r.count("tried again") == 2 && r.host->inside().left.size() == 1, std::to_string(r.count("tried again")));
        SetFileAttributesW(r.file().c_str(), FILE_ATTRIBUTE_NORMAL);
        fs::remove_all(r.file().parent_path());
        for (int s = 0; s < 31; ++s) r.tick(1000);
        check("the player took the mod away: over", r.host->inside().left.empty() && !fs::exists(r.file().parent_path()));
    }
    // Many at once: the wait is one for all of them.
    vtest::TempFolder folder{"vinco-luastores"};
    Stage game;
    auto host = std::make_unique<lh::Host>(game);
    const auto name = [](int i) { return "m" + std::to_string(i) + "/"; };
    for (int i = 0; i < 20; ++i) folder.put(name(i) + "main.lua", counts), folder.put(name(i) + "manifest.ini", "permissions = files\n");
    host->loadAll(folder.path().wstring());
    std::vector<std::unique_ptr<Holder>> all;
    const auto hold = [&] {  // one more value for each of them, which waits, and then the scanner has all twenty
        host->hotkey(0x70), game.now += 100, host->hotkey(0x70);
        for (int i = 0; i < 20; ++i) all.push_back(std::make_unique<Holder>(folder.path() / (name(i) + "store.json")));
    };
    const auto held = [&](const std::string& what, const std::function<void()>& work) {
        hold();
        const uint64_t from = lh::nowNs();
        work();
        const uint64_t took = (lh::nowNs() - from) / 1000000;
        all.clear();
        check(what, took < 1000, std::to_string(took) + " ms");  // 100 of them waiting; twenty waits would be 2,000
    };
    const auto files = [&](const std::string& wanted) {
        int good = 0;
        for (int i = 0; i < 20; ++i) good += folder.read(name(i) + "store.json") == wanted;
        return good;
    };
    held("twenty held stores, all loaded again", [&] { host->loadAll(folder.path().wstring()); });
    check("all of them run", std::all_of(host->mods().begin(), host->mods().end(), [](const auto& m) { return m->on; }));
    for (int s = 0; s < 5; ++s) game.now += 1000, host->frame(false);
    check("and nothing is lost", files("{\"n\":2}") == 20, std::to_string(files("{\"n\":2}")));
    held("twenty held stores, the program ends", [&] { host.reset(); });
    letGoMeanwhile("the program ends, and all twenty are free after 20 ms", 20, [&]() -> Round {
        for (int i = 0; i < 20; ++i) folder.put(name(i) + "store.json", "{\"n\":3}");
        host = std::make_unique<lh::Host>(game);
        host->loadAll(folder.path().wstring());
        hold();
        return {[&] { all.clear(); }, [&] { host.reset(); }, [&] { return files("{\"n\":5}") == 20; }};
    });
}

// Tables that hold each other: refused at the size the caller can take, not at 64 MB.
void sharedTables() {
    const uint64_t from = worked();
    Rig r("local t = {'x'} for _ = 1, 40 do t = {t, t} end for i = 1, 20 do pcall(vh.emit, 'x', t) pcall(vh.store.set, 'x', t) end "
          "vh.log((select(2, pcall(vh.emit, 'x', t))), (select(2, pcall(vh.store.set, 'x', t)))) vh.store.set('t', {}) vh.store.get('t').x = t vh.hotkey('F1', function() vh.store.set('y', 1) end)");
    is("both say what is too much", r.said(), "vh.emit: the value is over 32 KB\tvh.store.set: the value is over 2 MB");
    r.tick(5000), r.key(1);
    check("and so does the store", r.count("store.json: it would be over 4 MB") == 1);
    const uint64_t took = worked() - from;
    check("in a moment", took < 10000, std::to_string(took) + " ms");  // under 1,000 here; more than a second for each of the 43 calls if they ran to 64 MB
}

void files() {
    Rig r(R"(
local most = 4 * 1024 * 1024
vh.hotkey('F1', function() vh.write_file('a.txt', ('x'):rep(most)) vh.log(#vh.read_file('a.txt') - most, pcall(vh.write_file, 'a.txt', ('y'):rep(most + 1))) end)
vh.hotkey('F2', function() vh.log(vh.read_file('b.txt')) end)
vh.hotkey('F3', function() vh.log(pcall(vh.write_file, 'b.txt', 'new')) end)
vh.hotkey('F4', function() vh.log((select(2, pcall(vh.write_file, 'a/x', ''))), (select(2, pcall(vh.read_file, 'a/b/c/d/e')))) end)
kept = setmetatable({}, {__gc = function() vh.write_file('left.txt', 'x') end})
)");
    r.key(1);
    check("4 MiB and not one byte more", has(r.said(), "0\tfalse") && has(r.said(), "over 4 MB") && fs::file_size(r.file("a.txt")) == 4u << 20, r.said());
    r.folder.put("m/b.txt", std::string((4u << 20) + 1, 'x')), r.key(2);
    is("a bigger one is not read", r.said(), "nil");
    r.folder.put("m/b.txt", "\xEF\xBB\xBF\xEF\xBB\xBFold"), r.key(2);
    is("one mark goes, not two", r.said(), "\xEF\xBB\xBFold");
    {
        const Holder held(r.file("b.txt"));
        r.key(2);
        is("held is not missing", r.said(), "nil\tthe file is in use by another program");
        r.key(3);
        check("not written: an error, nothing half", has(r.said(), "false") && has(r.said(), "b.txt could not be written") && !fs::exists(r.file("b.txt.part")), r.said());
    }
    is("the old file is as it was", r.folder.read("m/b.txt"), "\xEF\xBB\xBF\xEF\xBB\xBFold");
    r.folder.put("m/b.txt.part", "left from a crash"), r.key(3);
    check("a leftover does not stand in the way", r.said() == "true" && r.folder.read("m/b.txt") == "new" && !fs::exists(r.file("b.txt.part")), r.said());
    r.key(4);
    check("paths that are none name the function", has(r.said(), "vh.write_file") && has(r.said(), "vh.read_file"), r.said());
    r.host->setOn(0, false);
    check("a mod that is off writes no file any more", !fs::exists(r.file("left.txt")));
}
// How many files, and how much that is still on its way to the disk. The writer here is a slow one: nothing arrives before it is told to.
struct Slow final : filecore::Behind {
    std::map<std::wstring, std::string> all;
    Slow() { filecore::g_behind = this; }
    ~Slow() { filecore::g_behind = nullptr; }
    bool write(const fs::path& path, const std::string& text) override { return all[path.wstring()] = text, true; }
    bool waits(const fs::path& path, std::string& text) override { const auto at = all.find(path.wstring()); return at != all.end() && (text = at->second, true); }
    bool ours(const fs::path&, filecore::Time) override { return false; }
    void settle(const fs::path&) override {}
    void drop(const fs::path& path) override { all.erase(path.wstring()); }
    bool finish(unsigned) override { return true; }
    void arrives() { for (const auto& [path, text] : std::exchange(all, {})) filecore::writeNow(path, text); }
};
void filesWithoutEnd() {
    const char code[] = R"(
vh.hotkey('F1', function() local n, why = 0 for i = 1, 400 do local ok, e = pcall(vh.write_file, 'n' .. i .. '.txt', 'x') if ok then n = n + 1 else why = e break end end vh.log(n, why) end)
vh.hotkey('F2', function() vh.log(pcall(vh.write_file, 'N1.txt', 'again')) end)
vh.hotkey('F3', function() vh.log(pcall(vh.write_file, 'more.txt', 'x')) end)
vh.hotkey('F4', function() local n, why = 0 for i = 1, 20 do local ok, e = pcall(vh.write_file, 'big' .. i .. '.txt', ('x'):rep(3 << 20)) if ok then n = n + 1 else why = e break end end vh.log(n, why) end)
vh.hotkey('F5', function() for i = 1, 50 do vh.write_file('same.txt', ('x'):rep(3 << 20)) end vh.log('same') end)
)";
    Rig r(code);
    r.key(1);
    check("256 files lie in the folder, with those it came with", has(r.said(), "254\tvh.write_file: ") && has(r.said(), "256 files"), r.said());
    r.key(2);
    is("one that is there can be written again", r.said(), "true");
    r.key(3);
    check("a new one cannot", has(r.said(), "false\t"), r.said());
    fs::remove(r.file("n7.txt")), r.key(3);
    is("until there is room", r.said(), "true");

    Slow slow;
    Rig s(code);
    s.key(1);
    check("those on their way count as well", has(s.said(), "254\t"), s.said());
    slow.all.clear(), s.key(3);
    is("what never came does not", s.said(), "true");
    slow.arrives(), s.key(4);
    check("16 MB may be on their way", has(s.said(), "5\tvh.write_file: ") && has(s.said(), "16 MB"), s.said());
    slow.arrives(), s.key(3), s.key(5);
    is("the same file again and again is one", s.said(), "same");
    slow.arrives(), s.key(4);
    check("and once it is on the disk there is room again", has(s.said(), "5\t"), s.said());
}

// ---- all names, and none ---------------------------------------------------------------------------------------------------------
void keysAndClear() {
    Rig r("local S = vh.store for _, k in ipairs({'b', 'a', 'B', 'a\\0b', '\\xC3\\xA4', 7}) do S.set(k, 1) end\n"
          "function show() local all = S.keys() for i, k in ipairs(all) do all[i] = k:gsub('%z', '0') end vh.log(#all, table.concat(all, ' ')) end show()\n"
          "vh.hotkey('F1', show) vh.hotkey('F2', function() S.clear() show() S.set('new', 2) show() end) vh.hotkey('F3', function() S.clear() end)");
    is("in the order of their bytes", r.said(), "6\t7 B a a0b b \xC3\xA4");
    lh::ModState& m = *r.host->mods()[0]->state;
    std::string why;
    check("other keys get in", lh::guarded(m, [](lua_State* L, void*) { lh::stateOf(L).store.table.push(L), lua_pushboolean(L, 1), lua_rawseti(L, 1, 1), lua_pushboolean(L, 1), lua_rawsetp(L, 1, L); }, nullptr, &why), why);
    r.key(1);
    is("but only names are told", r.said(), "6\t7 B a a0b b \xC3\xA4");
    r.tick(5000), r.key(2);
    is("emptied, and used again", r.said(), "1\tnew");
    r.tick(5000), r.tick(5000);
    is("so it is written", r.store(), "{\"new\":2}");
    r.key(3);
    is("empty on the disk at once", r.store(), "{}");
    const std::string broken = "{\"a\": 1, no store at all";
    Rig b("vh.store.clear() vh.log(#vh.store.keys())", &broken);
    is("what is no store is kept beside it before it is emptied", b.folder.read("m/store.json.bad"), broken);
    is("and the store is empty", b.store() + b.said(), "{}0");
}

}  // namespace

int main() {
    SetConsoleOutputCP(CP_UTF8);
    writing(), reading(), encodeSays(), noStore(), values(), heldWhileWriting(), memoryFull(), heldInAPause(), heldAtTheEnd(), sharedTables(), files(), filesWithoutEnd(), keysAndClear();
    return vtest::finish("luastoretest");
}
