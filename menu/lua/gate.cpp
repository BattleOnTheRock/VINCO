// The one way into the code of a mod (SPEC 5.4), and the end of a mod by an error (2.8).
#include "inside.h"

#include <cassert>
#include <utility>
#include <windows.h>

namespace lh {

uint64_t nowNs() {  // asked twice for every call into a mod
    static const uint64_t second = [] {
        LARGE_INTEGER f;
        return QueryPerformanceFrequency(&f), static_cast<uint64_t>(f.QuadPart);
    }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const uint64_t t = static_cast<uint64_t>(now.QuadPart);
    if (second == 10000000) return t * 100;  // nearly every computer
    return t / second * 1000000000 + t % second * 1000000000 / second;
}

// ---- kept values ------------------------------------------------------------------------------------------------------------
struct Kept::Slot {
    Life* const life;
    int ref = LUA_NOREF;
    explicit Slot(Life* l) : life(l) { ++life->kept; }
    ~Slot() {
        --life->kept;
        if (life->lua) luaL_unref(life->lua, LUA_REGISTRYINDEX, ref);  // asks for no memory
        else if (!life->kept) delete life;                            // the mod was closed, and its registry with it
    }
    Slot(const Slot&) = delete;
    Slot& operator=(const Slot&) = delete;
};
Kept Kept::take(lua_State* L) {
    Kept kept;
    if (lua_isnil(L, -1)) return lua_pop(L, 1), kept;
    const auto slot = std::make_shared<Slot>(stateOf(L).life);
    slot->ref = luaL_ref(L, LUA_REGISTRYINDEX);
    kept.slot_ = slot;
    return kept;
}
void Kept::push(lua_State* L) const {
    if (slot_ && slot_->life->lua) lua_rawgeti(L, LUA_REGISTRYINDEX, slot_->ref);
    else lua_pushnil(L);
}

// ---- who runs ---------------------------------------------------------------------------------------------------------------
ModState& stateOf(lua_State* L) { return **static_cast<ModState**>(lua_getextraspace(L)); }
Mod& modIn(lua_State* L) { return stateOf(L).mod; }
Game& gameFor(lua_State* L) {
    ModState& m = stateOf(L);
    if (!m.mod.on) refuse(L, "this mod is off");
    m.running = L;
    return m.host.inside().game;
}
Tap* purse(lua_State* L) {
    const ModState& m = stateOf(L);
    Tap& tap = m.host.tap;
    return tap.of(m.mod) ? &tap : nullptr;
}
Tap* pretended(lua_State* L) {
    Tap* const tap = purse(L);
    return tap && !tap->gameMoney ? tap : nullptr;
}

namespace {

// One entry into a mod. The outermost one gives fresh steps and is timed; a call that comes back goes on counting, or a loop around a
// row that calls back into the mod would never end.
struct Entry {
    ModState& m;
    lua_State* const before;
    const uint64_t from, waited;  // waited: by the game's count of what the script waited inside of calls; that time is not the mod's
    explicit Entry(ModState& s) : m(s), before(s.running), from(s.depth ? 0 : nowNs()), waited(s.depth ? 0 : s.host.inside().game.waitedNs()) {
        ++m.host.inside().depth;
        if (!m.depth++) {
            freshSteps(m);
            if (const Host::Inside& in = m.host.inside(); !in.held.empty()) in.game.enters(m.mod.folder);
        }
    }
    ~Entry() {
        --m.host.inside().depth;
        m.running = before;
        if (--m.depth) return;
        const uint64_t all = nowNs() - from, took = all - std::min(all, m.host.inside().game.waitedNs() - waited);
        m.costs.ns += took, m.costs.tickNs += took, m.costs.testNs += took;
    }
    Entry(const Entry&) = delete;
    Entry& operator=(const Entry&) = delete;
};

// ---- the text of an error ---------------------------------------------------------------------------------------------------
int toText(lua_State* L) { return luaL_tolstring(L, 1, nullptr), 1; }

// The value on top of the stack becomes a text, whatever it is: its own __tostring may fail as well.
void textOnTop(lua_State* L) {
    const int kind = lua_type(L, -1);
    if (kind == LUA_TSTRING) return;
    bool good = kind == LUA_TNUMBER;
    if (!good && luaL_getmetafield(L, -1, "__tostring") != LUA_TNIL) lua_pop(L, 1), good = true;
    if (good) {
        lua_pushcfunction(L, toText);
        lua_insert(L, -2);
        if (lua_pcall(L, 1, 1, 0) == LUA_OK) return;
    }
    lua_pop(L, 1);
    lua_pushliteral(L, "an error without a text");
}
int withWay(lua_State* L) {  // the message handler: the text, and the way of the calls
    lua_settop(L, 1);
    textOnTop(L);
    luaL_traceback(L, L, lua_tostring(L, 1), 1);
    return 1;
}
int bare(lua_State* L) {  // the same for the host's own work
    lua_settop(L, 1);
    textOnTop(L);
    return 1;
}

// ---- the protected call -----------------------------------------------------------------------------------------------------
// Mods can use each other's rows in a ring. Lua stops one mod at 200 calls inside each other, but every further mod begins anew, and a
// stack that is full ends the program. The next mod only gets in when all it can need is there; how large the stack is the hook decides,
// so on a small one half of it has to do. on_stop still gets in when its mod was refused, the host's own work (the store) nearly always.
constexpr size_t kStackSpare = 768u << 10;  // one mod at its worst: 490 KB, string.gsub inside of itself; the rest is for the game
enum Room { forHost = 1, forStop = 3, forMod = 4 };  // quarters of it
bool roomOnStack(Room room) {
    ULONG_PTR low = 0, high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    const ULONG_PTR here = reinterpret_cast<ULONG_PTR>(&low);
    if (here < low || here >= high) return true;  // not the stack that Windows knows of
    return here - low > std::min<size_t>(kStackSpare, (high - low) / 2) / 4 * room;
}
lua_State* threadOf(const ModState& m) { return m.running ? m.running : m.lua.get(); }  // a call that comes back runs on the thread that called the game
struct Call {
    const Kept* fn;
    int results;
    OnStack push, take;
    void* with;
};
int carried(lua_State* L) {
    const Call call = *static_cast<const Call*>(lua_touserdata(L, 1));
    lua_settop(L, 0);
    if (call.fn) call.fn->push(L);
    if (call.push) call.push(L, call.with);
    if (call.fn) lua_call(L, lua_gettop(L) - 1, call.results);
    if (call.take) call.take(L, call.with);
    return 0;
}
// Everything happens in here: also what makes the arguments and what reads the results may run out of memory or call code of the mod.
bool protect(ModState& m, const Call& call, lua_CFunction explain, Room room, std::string* why) {
    lua_State* L = threadOf(m);
    const int top = lua_gettop(L);
    if (!roomOnStack(room) || !lua_checkstack(L, LUA_MINSTACK)) return *why = "too deep: mods that call each other without an end?", false;
    lua_pushcfunction(L, explain);
    lua_pushcfunction(L, carried);
    lua_pushlightuserdata(L, const_cast<Call*>(&call));
    const bool good = lua_pcall(L, 1, 0, top + 1) == LUA_OK;
    if (!good) *why = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "an error without a text";
    lua_settop(L, top);
    return good;
}

// ---- functions that may vh.wait ---------------------------------------------------------------------------------------------
// Each runs in a coroutine of its own, and its record (Timed) is the only thing the host has of it: as long as the function runs the record
// lies in letRun, while it pauses in ModState::waits. Whichever way it ends, the record goes, and Lua takes the coroutine back.
struct Leg { Timed& one; const Kept* begins; bool pauses; };  // from one pause to the next. begins: the function, on its first one

int wayInside(lua_State* L) {  // (what was raised, the coroutine): the text, and the calls that still stand in the coroutine
    lua_State* const co = lua_tothread(L, 2);
    lua_settop(L, 1);
    textOnTop(L);
    luaL_traceback(L, co, lua_tostring(L, 1), 0);
    return 1;
}
void runLeg(lua_State* L, void* with) {
    Leg& leg = *static_cast<Leg*>(with);
    ModState& m = stateOf(L);
    if (leg.begins) {
        lua_State* const fresh = lua_newthread(L);
        leg.one.hold = Kept::take(L);
        leg.one.co = fresh;
        leg.begins->push(fresh);
    }
    lua_State* const co = leg.one.co;
    leg.one.due = 0;  // what a plain coroutine.yield asks for; vh.wait writes its own time
    int given = 0;
    const int end = lua_resume(co, L, 0, &given);
    if (end == LUA_OK) return;
    if (end == LUA_YIELD) {
        lua_pop(co, given);
        leg.pauses = runs(m.mod);  // else nobody will call it again
        if (!leg.pauses || roomToWait(m)) return;
        leg.pauses = false;
        lua_pushfstring(L, "at most %d timers and waiting functions for one mod", static_cast<int>(kTimersMost));
    } else if (end > LUA_YIELD) {
        lua_xmove(co, L, 1);
    } else {
        lua_pushnil(L);  // an exception of C++, which Lua has no error value for
    }
    // It failed. First the way of the calls, for closing takes them down. Without the memory for it what was raised has to do.
    const int raised = lua_gettop(L);
    lua_pushcfunction(L, wayInside);
    lua_pushvalue(L, raised), leg.one.hold.push(L);
    if (lua_pcall(L, 2, 1, 0) != LUA_OK) lua_pushvalue(L, raised), lua_replace(L, -2);
    if (end > LUA_YIELD) lua_pushvalue(L, raised), lua_xmove(L, co, 1);  // back into its place: what is closed gets to see it
    lua_closethread(co, L);
    lua_error(L);
}
// An error that nobody in the mod caught ends it. One kind does not: a call the player has not allowed. Only what was running breaks off,
// the player hears of each such call once, and a mod that does nothing but run into it ends after all.
void failed(ModState& m, const std::string& why) {
    if (m.refusal.empty() || m.starting || m.cleaning || !m.mod.on || why.find(m.refusal) == std::string::npos || ++m.refused > kRefusalsMost) return turnOff(m, why);
    const std::string refusal = std::exchange(m.refusal, {});
    if (std::find(m.refusals.begin(), m.refusals.end(), refusal) != m.refusals.end()) return;
    m.refusals.push_back(refusal);
    const std::string text = "Lua mod " + m.mod.folder + " goes on without it: " + why;
    remember(m.mod, text), m.host.inside().game.log(text);
    m.host.inside().game.notify("Lua mod " + m.mod.name + " wants something you have not allowed. Its page in MODS > Library says what");
}
void letRun(ModState& m, Timed one, const Kept* begins) {
    struct Now {  // the record of the function that runs; behind it that of the one before is the right one again
        ModState& m;
        Timed* const before;
        Now(ModState& s, Timed* now) : m(s), before(s.timed) { m.timed = now; }
        ~Now() { m.timed = before; }
        Now(const Now&) = delete;
        Now& operator=(const Now&) = delete;
    };
    Leg leg{one, begins, false};
    std::string why;
    bool good;
    {
        const Entry entry(m);
        const Now now(m, &one);
        good = protect(m, {nullptr, 0, runLeg, nullptr, &leg}, bare, forMod, &why);
    }
    if (!good) failed(m, why);
    else if (leg.pauses) m.waits.push_back(std::move(one));
}

}  // namespace

bool enter(ModState& m, const Kept& fn, int results, OnStack push, OnStack take, void* with) {
    std::string why;
    bool good;
    {
        const Entry entry(m);
        good = protect(m, {&fn, results, push, take, with}, withWay, m.cleaning ? forStop : forMod, &why);
    }
    if (!good) failed(m, why);
    return good;
}
bool guarded(ModState& m, OnStack work, void* with, std::string* why) {
    const Entry entry(m);
    return protect(m, {nullptr, 0, work, nullptr, with}, bare, forHost, why);
}
void startTimed(ModState& m, const Kept& fn) { letRun(m, {}, &fn); }
void goOn(ModState& m, Timed one) { letRun(m, std::move(one), nullptr); }

// ---- the end of a mod -------------------------------------------------------------------------------------------------------
void remember(Mod& m, const std::string& line) {
    m.logTail.push_back(cutText(line, kLogTailLine));
    if (m.logTail.size() > kLogTail) m.logTail.erase(m.logTail.begin());
}

// What it asked of the menu and nobody has carried out yet: a page to open, a line to type.
void takeBack(Host::Inside& in, const Mod& mod) {
    if (in.question.folder == mod.folder) in.question.folder.clear(), in.question.fn = {}, in.wishes.ask = false;
    const size_t asked = static_cast<size_t>(in.wishes.openMod);
    if (asked < in.mods.size() && in.mods[asked].get() == &mod) in.wishes.openMod = in.wishes.openPage = -1;
}

// vh.on_stop(function(why) ... end): why the mod ends. "off" the player switched it off, "reload" it or all mods are loaded again,
// "load" a save was loaded and the store of that save comes, "undo" the player took a load back, "fresh" the stores are emptied for a
// new game, "needs" a mod it needs is gone or one it cannot run beside came, "error" it was stopped by an error. With "load", "undo"
// and "fresh" what it writes into its store in there is not kept: the store of the other state takes its place.
static void pushStopWhy(lua_State* L, void* with) { lua_pushstring(L, static_cast<const char*>(with)); }
void endMod(ModState& m, bool failed, const char* why) {
    Mod& mod = m.mod;
    Host::Inside& in = m.host.inside();
    Game& game = in.game;
    m.cleaning = true;  // an error in here is only told
    const int64_t steps = m.stepsLeft;
    const bool ran = m.overran;
    freshSteps(m);
    const FreshCalls calls(threadOf(m));
    if (failed) m.memoryMost = kMemoryMost + kMemoryToCleanUp;
    std::vector<Kept> last;
    last.swap(m.onStop);
    for (const Kept& fn : last) (void)enter(m, fn, 0, pushStopWhy, nullptr, const_cast<char*>(why));  // one that fails does not keep the others from giving back
    last.clear();
    m.memoryMost = kMemoryMost;
    m.stepsLeft = steps, m.overran = ran;  // the call that brought it here does not begin anew
    if (m.dimmed) game.dim(0.f, 300, ""), m.dimmed = false;
    if (storeWaits(m.store)) storeWrite(m, !failed);  // after an error the state stays, and frame() tries again
    settingsWrite(m, !failed);
    mod.on = false;
    m.cleaning = false;
    takeBack(in, mod);
    mod.pages.clear(), mod.keys.clear();
    letGoOutside(m, m.outside);
    m.timers.clear(), m.timersOver = 0, m.waits.clear(), m.listeners.clear(), m.onFrame.clear(), m.onStop.clear();
    m.onTalk = {};
    dropThings(m);
    in.linksDue = true;
}

void turnOff(ModState& m, const std::string& why) {
    Mod& mod = m.mod;
    Host::Inside& in = m.host.inside();
    if (!mod.on || m.cleaning) {
        const std::string text = "Lua mod " + mod.folder + (m.cleaning ? ": its vh.on_stop failed too: " : ": one more error, after it was turned off: ") + why;
        remember(mod, text), in.game.log(text);
        return;
    }
    const std::string text = "Lua mod " + mod.folder + " turned off: " + why;
    remember(mod, text), in.game.log(text);
    in.game.modFailed(mod.folder, why);
    endMod(m, true, "error");
    mod.error = cutText(why.substr(0, why.find('\n')), kErrorMost);
    in.wishes.rebuild = true;
    in.game.notify("Lua mod " + mod.name + " turned off: " + mod.error);  // the language files know these words
}

void caught(const Unprotected& e) {
    assert(!"an error of Lua outside of the gate");
    if (e.mod->mod.on) turnOff(*e.mod, "an error outside of any call");
}

}  // namespace lh
