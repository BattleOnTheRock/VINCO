// vh.store and its file, vh.json, files of a mod (SPEC 1.4, 2.3, 2.10).
#include "inside.h"

#include <cmath>
#include <windows.h>

#include "../file_core.h"

namespace lh {
namespace {

// ---- the table --------------------------------------------------------------------------------------------------------------
// The file holds no store (broken, a list, over 4 MB): what was in it is kept beside it, and the store starts empty.
void putAside(ModState& m, const std::string& why) {
    Mod& mod = m.mod;
    const std::wstring file = mod.dir + L"\\store.json", aside = file + L".bad";
    m.store.closed = !(m.store.tooBig ? CopyFileW(file.c_str(), aside.c_str(), FALSE) != 0 : filecore::writeWhole(aside, m.store.text));  // on the disk before anything new goes over the old file
    const std::string text = "Lua " + mod.folder + ": store.json " + why +
                             (m.store.closed ? ". It could not be copied to store.json.bad: nothing is stored in this run" : ". It is kept as store.json.bad, the store starts empty");
    remember(mod, text), m.host.inside().game.log(text);
}
// No clean-up function of the mod (__gc) runs meanwhile: it could use the store as well.
struct CollectorRests {
    lua_State* const L;
    const bool ours;  // else it rests already
    explicit CollectorRests(lua_State* l) : L(l), ours(lua_gc(l, LUA_GCISRUNNING) == 1) { if (ours) lua_gc(L, LUA_GCSTOP); }
    ~CollectorRests() { if (ours) lua_gc(L, LUA_GCRESTART); }
    CollectorRests(const CollectorRests&) = delete;
    CollectorRests& operator=(const CollectorRests&) = delete;
};
void pushStore(lua_State* L, ModState& m) {
    Store& s = m.store;
    if (s.table) return s.table.push(L);
    const CollectorRests rests(L);
    // the first use: the text that was read at the start is taken apart. It stays as it is until then: putAside keeps every byte
    const bool marked = s.text.compare(0, 3, "\xEF\xBB\xBF") == 0;
    const std::string bare = marked ? s.text.substr(3) : std::string();
    const std::string& text = marked ? bare : s.text;
    const int top = lua_gettop(L);
    const size_t from = text.find_first_not_of(" \t\r\n");
    const bool blank = !s.tooBig && from == std::string::npos;
    std::string why;
    if (s.tooBig) {
        why = "is over 4 MB";
    } else if (!blank && !jsonRead(L, text, &why)) {
        why = "cannot be read: " + why;
    } else if (!blank && text[from] != '{') {
        lua_pushnil(L);  // an empty list counts as an empty store
        if (text[from] != '[' || lua_next(L, top + 1)) why = "holds a list or a single value, not a store";
    }
    if (!why.empty()) putAside(m, why);
    const bool good = !blank && why.empty();
    lua_settop(L, good ? top + 1 : top);
    if (!good) lua_newtable(L);
    s.table = Kept::take(L);
    std::string().swap(s.text);
    s.table.push(L);
}

// ---- when it is written -----------------------------------------------------------------------------------------------------
// 2026-12-22: a change alone is on the disk when set returns; more within a second are written together (Host::flushStores),
// because a mod that saves five values in one tick wrote the whole file five times. A file that cannot be written right now
// (a virus scanner has it open) is tried again and never ends the mod.
void saveStore(ModState& m) {
    Store& s = m.store;
    const uint64_t now = m.host.inside().game.ticks();
    if (s.due) return;
    if (!s.written || now - s.written >= kStoreGathers) storeWrite(m);
    else s.due = s.written + kStoreGathers;
}
struct Whole { ModState& m; std::string json, why; bool good; };
void wholeStore(lua_State* L, void* with) {
    Whole& w = *static_cast<Whole*>(with);
    // On a stack of its own, which is garbage right after: the one of the mod would stay as large as the deepest store made it, and that
    // could be the last straw for a mod whose memory is full. Room for all of it at once: an error on this stack would have no gate.
    lua_State* own = lua_newthread(L);
    if (!lua_checkstack(own, 4 * kJsonDepthMost + LUA_MINSTACK)) luaL_error(L, "not enough memory");
    w.m.store.table.push(own);
    w.good = jsonWrite(own, -1, &w.json, &w.why, kFileMost);
    if (w.json.size() > kFileMost) w.why = "it would be over 4 MB";
    if (w.json == "[]") w.json = "{}";
}

// ---- the functions ----------------------------------------------------------------------------------------------------------
ModState& open(lua_State* L) {  // a mod that is off stores nothing any more
    gameFor(L);
    return stateOf(L);
}
void keyArg(lua_State* L) {  // the key at 1 is a text from here on. Before anything else: the messages count the places as the author does
    size_t length = 0;
    textArg(L, 1, &length);  // a number at 1 has become its text now
    if (!length || length > kStoreKeyMost) refuse(L, "a key is a text of 1 to %d bytes, not of %d", static_cast<int>(kStoreKeyMost), static_cast<int>(std::min<size_t>(length, 1000000000)));
}
int storeGet(lua_State* L) {
    ModState& m = open(L);
    keyArg(L);
    lua_settop(L, 2);
    pushStore(L, m);
    lua_pushvalue(L, 1);
    if (lua_rawget(L, 3) == LUA_TNIL) lua_pushvalue(L, 2);
    return 1;
}
int storeSet(lua_State* L) {
    ModState& m = open(L);
    if (lua_gettop(L) < 2) refuse(L, "the value is missing; nil takes the key out");
    keyArg(L);
    lua_settop(L, 2);
    size_t length = 0;
    const int kind = lua_type(L, 2);
    if (kind == LUA_TSTRING) lua_tolstring(L, 2, &length);
    if (kind == LUA_TNIL || kind == LUA_TBOOLEAN || (kind == LUA_TNUMBER && std::isfinite(lua_tonumber(L, 2))) || (kind == LUA_TSTRING && length <= kStoredValueMost / 6)) {
        lua_pushvalue(L, 2);  // a copy already
    } else {  // copied inside a list: in the file it stands one table deeper than here, and a store that is too deep could never be written
        std::string json, why;
        lua_createtable(L, 1, 0);
        lua_pushvalue(L, 2);
        lua_rawseti(L, -2, 1);
        if (!jsonWrite(L, -1, &json, &why, kStoredValueMost + 2)) {
            if (json.size() > kStoredValueMost + 2) refuse(L, "the value is over 2 MB");
            refuse(L, "the value cannot be stored: %s", why.c_str());
        }
        lua_pop(L, 1);
        if (!jsonRead(L, json, &why)) refuse(L, "the value cannot be stored: %s", why.c_str());
        lua_rawgeti(L, -1, 1);
        lua_replace(L, -2);
    }
    pushStore(L, m);  // only now: making the copy may run a clean-up function of the mod, and that may empty the store
    lua_pushvalue(L, 1), lua_pushvalue(L, 3);
    lua_rawset(L, 4);
    saveStore(m);
    return 0;
}
int storeDelete(lua_State* L) {
    ModState& m = open(L);
    keyArg(L);
    lua_settop(L, 1);
    pushStore(L, m);
    lua_pushvalue(L, 1);
    lua_pushnil(L);
    lua_rawset(L, 2);
    saveStore(m);
    return 0;
}
int storeKeys(lua_State* L) {
    ModState& m = open(L);
    lua_settop(L, 0);
    pushStore(L, m);
    std::vector<std::string> names;  // copies: making the list may run a clean-up function of the mod, and that may empty the store
    for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1)) {
        size_t length = 0;
        if (lua_type(L, 2) != LUA_TSTRING) continue;  // asked for its text a number would become one, and lua_next lose its place
        const char* const name = lua_tolstring(L, 2, &length);
        names.emplace_back(name, length);
    }
    std::sort(names.begin(), names.end());
    return giveTexts(L, names);
}
int storeClear(lua_State* L) {
    ModState& m = open(L);
    pushStore(L, m);  // a file that is no store is put aside in here
    lua_newtable(L);
    m.store.table = Kept::take(L);
    return saveStore(m), 0;
}

int jsonEncode(lua_State* L) {
    if (lua_gettop(L) < 1) badArg(L, 1, "a value");
    std::string json, why;
    if (!jsonWrite(L, 1, &json, &why)) refuse(L, "the value cannot be written: %s", why.c_str());
    return lua_pushlstring(L, json.data(), json.size()), 1;
}
int jsonDecode(lua_State* L) {
    size_t length = 0;
    const char* text = textArg(L, 1, &length);
    std::string why;
    if (jsonRead(L, std::string(text, length), &why)) return 1;
    return lua_pushnil(L), lua_pushstring(L, why.c_str()), 2;
}

int vhReadFile(lua_State* L) {
    const std::wstring path = readPathIn(L, 1);
    std::string text;
    const Reading got = readWhole(path, &text);
    if (got == Reading::held) return lua_pushnil(L), lua_pushliteral(L, "the file is in use by another program"), 2;  // it is there: do not write over it
    if (got != Reading::done) return lua_pushnil(L), 1;
    const size_t from = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    return lua_pushlstring(L, text.data() + from, text.size() - from), 1;
}
int vhWriteFile(lua_State* L) {
    gameFor(L);  // like the store: a mod that is off writes nothing any more
    size_t named = 0, length = 0;
    const char* bytes = textArg(L, 1, &named);
    const std::string name(bytes, named);
    const char* text = textArg(L, 2, &length);
    if (!plainName(name)) refuse(L, "\"%s\" is not a file in the mod's folder (letters, digits, - _ . only)", name.c_str());
    if (length > kFileMost) refuse(L, "over 4 MB");
    if (!writeWhole(modIn(L).dir + L"\\" + toWide(name), std::string(text, length))) refuse(L, "%s could not be written", name.c_str());
    return 0;
}

const ApiEntry entries[] = {
    {"read_file", vhReadFile, "files", "path", "text; or nil, why or nil"},
    {"write_file", vhWriteFile, "files", "name, text", "nothing"},
    {"json.encode", jsonEncode, nullptr, "value", "text"},
    {"json.decode", jsonDecode, nullptr, "text", "value; or nil, why"},
    {"store.get", storeGet, nullptr, "key, [default]", "value or default"},
    {"store.set", storeSet, nullptr, "key, value", "nothing"},
    {"store.delete", storeDelete, nullptr, "key", "nothing"},
    {"store.keys", storeKeys, nullptr, "", "list of texts"},
    {"store.clear", storeClear, nullptr, "", "nothing"},
};

}  // namespace

ApiChapter storeApi() { return {"Files, JSON, storage", entries, std::size(entries)}; }

// Whichever clock gets there first: the mods' one stands in a pause, in which everything that waits is written. What failed is then
// tried once a second, for the player may leave the game from there.
bool ToWrite::isTime(uint64_t clock, bool all) const {
    if (!due) return false;
    if (due <= clock) return true;
    if (!fails) return all;
    return nowNs() / 1000000 - tried >= kStoreGathers * static_cast<uint64_t>(all ? 1 : std::min(fails, 30));
}
void ToWrite::failed(uint64_t clock) {
    ++fails;
    tried = nowNs() / 1000000;
    due = clock + kStoreGathers * static_cast<uint64_t>(std::min(fails, 30));
}

// The whole store of a mod to its store.json. Needs its Lua state, not a running mod. What is in the way is one of two things: the
// content, which only the next change can mend, or something that passes by itself: a file that is held, too little memory.
bool storeWrite(ModState& m, bool last) {
    Store& s = m.store;
    Host::Inside& in = m.host.inside();
    const bool unused = !s.table && s.due;  // the last store of the run before (Inside::left), as a text still
    s.due = 0;
    if (!m.lua || (!s.table && !unused) || s.closed) return true;
    Whole w{m, {}, {}, unused};
    bool passes = false;
    if (unused) {
        w.json = s.text;
    } else {
        const size_t most = m.memoryMost;
        m.memoryMost = kMemoryMost + kMemoryToCleanUp;  // a mod whose memory is full does not lose its store: this takes a few KB for a moment
        passes = !guarded(m, wholeStore, &w, &w.why);
        m.memoryMost = most;
    }
    bool good = w.good;
    if (good && !writeWhole(m.mod.dir + L"\\store.json", w.json)) good = false, passes = true, w.why = "the file could not be written";
    const uint64_t now = in.goodbye ? s.written : in.game.ticks();
    s.written = now;
    if (good) return s.fails = 0, s.refused = false, true;
    const bool lost = last && passes && !w.good;
    const bool tell = passes ? lost || s.fails == 0 || s.fails == 9 : !s.refused;
    if (passes) s.failed(now);
    else s.refused = true;
    if (tell && !in.goodbye) {
        const std::string text = "Lua " + m.mod.folder + ": store.json: " + w.why + (lost ? ", the last changes are lost" : passes ? ", it is tried again" : "");
        remember(m.mod, text), in.game.log(text);
    }
    if (last && passes && !lost) {
        in.left.emplace_back();
        static_cast<ToWrite&>(in.left.back()) = s;
        in.left.back().dir = m.mod.dir, in.left.back().json = std::move(w.json);
    }
    return false;
}

bool writeLeft(const Host::Inside::Left& left) {
    if (writeWhole(left.dir + L"\\store.json", left.json)) return true;
    return GetFileAttributesW(left.dir.c_str()) == INVALID_FILE_ATTRIBUTES && (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND);  // the player took the mod away
}

}  // namespace lh
