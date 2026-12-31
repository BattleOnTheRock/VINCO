// What a mod is, its log, time and events (SPEC 1.9, 2.6, 2.11).
#include "inside.h"

#include "../lang.h"

namespace lh {
namespace {

ModState& running(lua_State* L) {  // for what is no use to a mod that is off
    gameFor(L);
    return stateOf(L);
}

// ---- the mod and its surroundings -------------------------------------------------------------------------------------------
int vhVersion(lua_State* L) { return lua_pushstring(L, vhmods::versionText(gameFor(L).apiLevel()).c_str()), 1; }

// The global table vh as it stands now: what a mod or a bundle put into it counts, what it took out does not. No code of a mod runs.
int vhHas(lua_State* L) {
    size_t length = 0;
    const char* text = textArg(L, 1, &length);
    const std::string path(text, length);
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushliteral(L, "vh");
    lua_rawget(L, -2);
    for (size_t at = 0; at <= path.size();) {
        const size_t end = std::min(path.find('.', at), path.size());
        if (end == at || !lua_istable(L, -1)) return lua_pushboolean(L, 0), 1;
        lua_pushlstring(L, path.data() + at, end - at);
        lua_rawget(L, -2);
        lua_remove(L, -2);  // the table it was in: a path may be long, the stack of a C function is not
        at = end + 1;
    }
    return lua_pushboolean(L, !lua_isnil(L, -1)), 1;
}
// vh.api() -> "1.1": the version of this interface, which grows with what is new in it (docs/lua-api.md, "Versions of the interface")
int vhApi(lua_State* L) { return gameFor(L), giveValue(L, vhmods::apiText()), 1; }
// vh.allowed(group): may this mod use the functions of the group now? The player can change it while the mod runs.
int vhAllowed(lua_State* L) {
    const Mod& mod = running(L).mod;
    const std::string group = textArg(L, 1);
    const uint32_t bit = permissionBit(group.c_str());
    if (!bit) {
        std::string names;
        for (const Permission& p : permissions()) names += std::string(names.empty() ? "" : ", ") + p.name;
        refuse(L, "there is no permission \"%s\"; there are: %s", group.c_str(), names.c_str());
    }
    return lua_pushboolean(L, (mod.allowed & bit) != 0), 1;
}
int vhLog(lua_State* L) {  // the only one that works for a mod that is off, and while its state is closed
    ModState& m = stateOf(L);
    std::string text;
    for (int i = 1, n = lua_gettop(L); i <= n; ++i) {
        size_t length = 0;
        const char* part = luaL_tolstring(L, i, &length);
        if (i > 1) text += '\t';
        text.append(part, length);
        lua_pop(L, 1);
    }
    remember(m.mod, text);
    if (Tap* tap = purse(L)) tap->line("log", text);
    if (!m.host.inside().goodbye) m.host.inside().game.log("Lua " + m.mod.folder + ": " + text);
    return 0;
}

int vhNotify(lua_State* L) {
    Game& game = gameFor(L);
    const std::string text = textArg(L, 1);
    if (Tap* tap = purse(L)) tap->told.push_back(text), tap->line("notice", text);
    vhnote::Note n;
    n.text = text, n.plain = true, n.from = modIn(L).folder;
    if (!game.phoneTold(n.from, n)) game.notifyFrom(n.from, text);
    return 0;
}

// vh.translate(text): the text in the menu's language (lang/*.txt), or the text itself. A sentence with a name in it is not in the
// table once the name is filled in: translate "Hi {name}" first, then fill in (2026-12-22).
constexpr size_t kTranslateMost = 4096;
int vhTranslate(lua_State* L) {
    size_t length = 0;
    const char* const given = textArg(L, 1, &length);
    // A longer one is no line of the language files: the table would keep it, outside of the mod's memory, and the search for its parts
    // is work that the count of steps does not see.
    if (length > kTranslateMost) return lua_pushvalue(L, 1), 1;
    const std::string text(given, length);
    return lua_pushstring(L, vhlang::tr(text).c_str()), 1;
}

int vhOnStop(lua_State* L) {  // vh.on_stop(fn): runs once when the mod is switched off or reloaded (2026-12-21)
    ModState& m = running(L);
    return m.onStop.push_back(functionArg(L, 1)), 0;
}

// vh.on_talk(fn): the player wants to talk to somebody (a short right click, talk_menu.inc). fn(ped) -> true: this mod takes them
// and the menu's own talk menu stays away. One function for each mod, the last one counts; nil takes it back (2026-12-22).
int vhOnTalk(lua_State* L) {
    ModState& m = running(L);
    return m.onTalk = lua_isnoneornil(L, 1) ? Kept() : functionArg(L, 1), 0;
}

int vhOnFrame(lua_State* L) {
    ModState& m = running(L);
    return m.onFrame.push_back(functionArg(L, 1)), 0;
}

// ---- time -------------------------------------------------------------------------------------------------------------------
int newTimer(lua_State* L, lua_Integer least, bool again) {
    ModState& m = running(L);
    const lua_Integer ms = intArg(L, 1, least, kLongestTime);
    Kept fn = functionArg(L, 2);
    if (!roomToWait(m)) refuse(L, "at most %d timers and waiting functions for one mod", static_cast<int>(kTimersMost));
    const uint64_t time = static_cast<uint64_t>(ms);
    m.timers.push_back({m.nextId, m.host.inside().game.ticks() + time, again ? time : 0, std::move(fn)});
    return lua_pushinteger(L, m.nextId++), 1;
}
int vhAfter(lua_State* L) { return newTimer(L, 0, false); }
int vhEvery(lua_State* L) { return newTimer(L, 1, true); }

// Takes the one with this number out of a list that is sorted by numbers.
template <typename Numbered> bool takeOut(std::vector<Numbered>& list, lua_Integer id) {
    const auto it = std::lower_bound(list.begin(), list.end(), id, [](const Numbered& one, lua_Integer number) { return one.id < number; });
    if (it == list.end() || it->id != id || !it->fn) return false;
    return list.erase(it), true;
}
int vhCancel(lua_State* L) {
    ModState& m = running(L);
    return lua_pushboolean(L, takeOut(m.timers, intArg(L, 1))), 1;
}
int vhCancelAll(lua_State* L) {
    ModState& m = running(L);
    lua_pushinteger(L, static_cast<lua_Integer>(timersOf(m)));
    return m.timers.clear(), m.timersOver = 0, 1;
}

// vh.wait([ms]): only the function that vh.after or vh.every has started, and only on its own coroutine, for that is what the host goes
// on with. A row or another callback that is called out of it stands on the same one, but Lua cannot pause in there.
int vhWait(lua_State* L) {
    ModState& m = running(L);
    Timed* const one = m.timed;
    if (!one || one->co != L || !lua_isyieldable(L))
        refuse(L, "here nobody would go on after the pause: only a function of vh.after or vh.every can wait, not the main part of a mod, a callback or a coroutine of the mod's own");
    const lua_Integer ms = intOr(L, 1, 0, 0, kLongestTime);
    if (!roomToWait(m)) refuse(L, "at most %d timers and waiting functions for one mod", static_cast<int>(kTimersMost));
    one->due = m.host.inside().game.ticks() + static_cast<uint64_t>(ms);
    return lua_yield(L, 0);
}

int vhTicks(lua_State* L) { return lua_pushinteger(L, static_cast<lua_Integer>(gameFor(L).ticks())), 1; }
int vhClock(lua_State* L) {  // vh.clock() -> milliseconds with fractions, natives this mod called, milliseconds waited for the game inside of calls
    lua_pushnumber(L, static_cast<lua_Number>(nowNs() / 100) / 10000.0);
    lua_pushinteger(L, static_cast<lua_Integer>(stateOf(L).costs.natives));
    lua_pushnumber(L, static_cast<lua_Number>(gameFor(L).waitedNs() / 100) / 10000.0);
    return 3;
}
int vhPaused(lua_State* L) { return lua_pushboolean(L, gameFor(L).paused()), 1; }
int vhGameTime(lua_State* L) {
    uint64_t ret[4];
    if (!callWith(L, 0x582C0998B0981713ull, nullptr, 0, ret)) refuse(L, "this game does not tell its time");
    return lua_pushinteger(L, static_cast<int32_t>(static_cast<uint32_t>(ret[0]))), 1;
}

// ---- events -----------------------------------------------------------------------------------------------------------------
bool inEventName(char c) { return letterOrDigit(c) || c == '_' || c == ':' || c == '.' || c == '-'; }

// The name of an event at argument 1. The star, for all events, is only for those who listen.
std::string eventArg(lua_State* L, bool listens) {
    constexpr size_t kLongest = 128;
    size_t length = 0;
    const char* const text = textArg(L, 1, &length);
    std::string name(text, length);
    if (listens && name == "*") return name;
    if (name.empty()) refuse(L, "the name of the event is empty");
    if (length > kLongest) refuse(L, "the name of the event has %I bytes, %d is the most", static_cast<LUAI_UACINT>(length), static_cast<int>(kLongest));
    const auto odd = std::find_if_not(name.begin(), name.end(), inEventName);
    if (odd == name.end()) return name;
    char what[24];
    snprintf(what, sizeof what, *odd > ' ' && *odd < 0x7F ? "\"%c\"" : *odd == ' ' ? "a blank" : "the byte 0x%02X", static_cast<unsigned char>(*odd));
    refuse(L, "%s cannot stand in the name of an event (place %d of it)", what, static_cast<int>(odd - name.begin()) + 1);
    return name;
}
int vhOn(lua_State* L) {
    ModState& m = running(L);
    std::string name = eventArg(L, true);
    Kept fn = functionArg(L, 2);
    if (m.listeners.size() >= kListenersMost) refuse(L, "at most %d listeners for one mod", static_cast<int>(kListenersMost));
    if (name == "scene") gameFor(L).scene(nullptr);  // it is looked for only once somebody wants to know
    m.listeners.push_back({m.nextId, std::move(name), std::move(fn)});
    return lua_pushinteger(L, m.nextId++), 1;
}
int vhOff(lua_State* L) {
    ModState& m = running(L);
    return lua_pushboolean(L, takeOut(m.listeners, intArg(L, 1))), 1;
}
int vhEmit(lua_State* L) {
    ModState& m = running(L);
    const std::string name = eventArg(L, false);
    lua_settop(L, 2);
    std::string json, why;
    if (!jsonWrite(L, 2, &json, &why, kPayloadMost)) {
        if (json.size() > kPayloadMost) refuse(L, "the value is over 32 KB");
        refuse(L, "the value cannot be sent: %s", why.c_str());
    }
    if (Tap* tap = purse(L)) tap->sent.emplace_back(name, json), tap->line("event", name + " " + json);
    m.host.event(name, json);
    return lua_pushboolean(L, 1), 1;
}

const ApiEntry entries[] = {
    // the mod, its words and its version
    {"allowed", vhAllowed, nullptr, "group", "bool"},
    {"api", vhApi, nullptr, "", "text a.b"},
    {"has", vhHas, nullptr, "path", "bool"},
    {"log", vhLog, nullptr, "...", "nothing"},
    {"notify", vhNotify, nullptr, "text", "nothing"},
    {"translate", vhTranslate, nullptr, "text", "text"},
    {"version", vhVersion, nullptr, "", "text a.b.c"},
    // when the mod is called
    {"on_frame", vhOnFrame, nullptr, "fn", "nothing"},
    {"on_stop", vhOnStop, nullptr, "fn", "nothing"},
    {"on_talk", vhOnTalk, nullptr, "fn or nil", "nothing"},
    // messages between mods, and from the menu
    {"emit", vhEmit, nullptr, "event, [value]", "true"},
    {"off", vhOff, nullptr, "id", "bool"},
    {"on", vhOn, nullptr, "event or \"*\", fn", "id"},
    // time: clocks, waiting, timers
    {"after", vhAfter, nullptr, "ms, fn", "id"},
    {"cancel", vhCancel, nullptr, "id", "bool"},
    {"cancel_all", vhCancelAll, nullptr, "", "count"},
    {"clock", vhClock, nullptr, "", "ms with fractions, natives called, ms waited"},
    {"every", vhEvery, nullptr, "ms, fn", "id"},
    {"game_time", vhGameTime, nullptr, "", "integer ms"},
    {"paused", vhPaused, nullptr, "", "bool"},
    {"ticks", vhTicks, nullptr, "", "integer ms"},
    {"wait", vhWait, nullptr, "[ms = 0]", "nothing"},
};

}  // namespace

ApiChapter basicsApi() { return {"The mod, time and events", entries, std::size(entries)}; }

}  // namespace lh
