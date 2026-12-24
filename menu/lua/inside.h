// What the parts of the Lua host offer each other (SPEC 5). Only menu/lua/*.cpp includes it; the menu sees menu/luahost.h.
//
//   sandbox.cpp   a Lua state with its limits          json.cpp       values <-> JSON
//   gate.cpp      every way into a mod's code          store.cpp      vh.store and its file
//   values.cpp    arguments, entities, vectors         api.cpp        the table of functions, permissions, vh.has
//   files.cpp     files of a mod's folder              api_*.cpp      the functions
//   host.cpp      life of the mods, one tick           testing.cpp    test.lua of the mods
#pragma once
#include "../luahost.h"
#include "../mod_text.h"

#include <cmath>
#include <deque>

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

struct NativeRow;  // menu/luanatives.h

namespace lh {

// ---- limits (SPEC 2.7) ----------------------------------------------------------------------------------------------------
constexpr size_t kMemoryMost = 64u << 20;            // one mod; 4 MB more while it cleans up after an error
constexpr size_t kMemoryToCleanUp = 4u << 20;
constexpr int64_t kStepsMost = 50000000;             // Lua instructions of one call into a mod
constexpr int kStepsBetweenLooks = 10000;
constexpr size_t kPagesMost = 100, kRowsMost = 2000, kSliderStepsMost = 201, kOptionsMost = 2000, kOptionTextMost = 1u << 20;
constexpr size_t kTimersMost = 1000, kListenersMost = 1024, kEventsMost = 1024;
constexpr size_t kFileMost = 4u << 20, kStoredValueMost = 2u << 20, kPayloadMost = 32u << 10, kStoreKeyMost = 256;
constexpr int kJsonDepthMost = 64;
constexpr size_t kSpawnedKept = 256, kPromptsMost = 16, kTasksMost = 24, kPhoneAppsMost = 24, kLogTail = 20, kLogTailLine = 8000;
constexpr size_t kStatusMost = 1000, kErrorMost = 1000;  // bytes of what a status row says, and of the error the player is shown
constexpr uint64_t kStoreGathers = 1000;             // ms: later changes are written together
constexpr int64_t kLongestTime = 0x7FFFFFFF;         // ms, for timers and waits

// ---- one running mod ------------------------------------------------------------------------------------------------------
struct Timer { lua_Integer id; uint64_t due, every; Kept fn; };           // every 0: once. fn empty: over, swept out after the round
// A function that may vh.wait, from its first step to its last one (gate.cpp). It owns its coroutine: when this goes, nothing of it is left.
struct Timed {
    Kept hold;                        // the coroutine, for as long as this lives
    lua_State* co = nullptr;          // the same, to run it
    uint64_t due = 0;                 // when it goes on, by the mods' clock; 0: at the next look
};
struct Listener { lua_Integer id; std::string name; Kept fn; };           // "*": every event
struct OpenPanel { uint32_t token; int id; Kept fn; bool prompt; };
struct PhoneAppOfMod { std::string key; Kept view, page; };               // page: the table it gave last, for the presses
struct TaskOfMod { std::string key; uint64_t told; };
struct ToWrite {                      // when a store is written, and tried again (SPEC 2.10)
    uint64_t due = 0;                 // by the mods' clock; 0: nothing waits
    int fails = 0;                    // to write it, one after the other
    uint64_t tried = 0;               // when it failed last, by nowNs in ms: in a pause the mods' clock stands
    bool isTime(uint64_t clock, bool all) const;
    void failed(uint64_t clock);
};
struct Store : ToWrite {
    std::string text;                 // store.json as it was when the mod was loaded, until the first use
    Kept table;
    uint64_t written = 0;
    bool tooBig = false;              // the file is over kFileMost: put aside at the first use like any other that is no store
    bool closed = false;              // it could not be put aside: the file is not touched in this run
    bool refused = false;             // it holds what a file cannot hold: said once, until it can be written again
};
struct Costs { uint64_t ns = 0, tickNs = 0, longestNs = 0, natives = 0, nativesSeen = 0, nativesOfTicks = 0, testNs = 0; };

// Whether a Lua state is still open, for the values of it that are kept (gate.cpp). One thread only, so a plain count is enough.
struct Life { lua_State* lua; size_t kept; };

struct ModState {
    std::shared_ptr<lua_State> lua;   // first of all, so that it is closed last
    Life* life = nullptr;             // goes with the state, or with the last kept value of it
    Mod& mod;
    Host& host;
    lua_State* running = nullptr;     // the thread that runs now: a call that comes back into the mod has to use it (SPEC 5.4)
    int depth = 0;                    // of calls into this mod: the outermost one gives fresh steps and is timed
    bool leaving = false;             // switched while Lua ran: nothing of it is called any more in this tick
    size_t memoryMost = kMemoryMost;
    size_t outside = 0;               // of Mod::mem: the rows and titles of its pages, which Lua does not hold
    int64_t stepsLeft = 0;
    bool overran = false;             // the error for too many steps was raised in this call already
    bool cleaning = false;            // its vh.on_stop functions run: an error in there is only told
    bool dimmed = false;              // its last vh.dim left the screen dark
    lua_Integer nextId = 1;           // timers and listeners count together
    lua_Integer heardTo = 0;          // listeners from this number on were added while an event is told: they do not hear it
    Timed* timed = nullptr;           // the one of its functions with vh.wait that runs now, also while a call out of it comes back into the mod
    std::vector<Kept> onFrame, onStop;
    Kept onTalk;
    std::vector<Timer> timers;
    size_t timersOver = 0;            // of them, during a round
    std::vector<Timed> waits;         // those that pause
    std::vector<Listener> listeners;
    std::vector<OpenPanel> panels;
    std::vector<PhoneAppOfMod> phone;
    std::vector<TaskOfMod> tasks;
    std::vector<int> markers;
    std::vector<uint64_t> cutOff;     // natives the hook does not call any more: told to the author, each once (SPEC 3.5)
    std::vector<std::pair<std::string, std::string>> closeNames;  // names that are no native, with what is close to each: searched once
    Store store;
    Costs costs;
    ModState(Mod& m, Host& h) : mod(m), host(h) {}
};

struct Host::Inside {
    Game& game;
    std::vector<std::unique_ptr<Mod>> mods;
    std::map<std::string, bool> choices;
    uint32_t generation = 0, token = 0, ticks = 0;
    int depth = 0;                                                    // of calls into any mod
    std::vector<std::pair<std::string, bool>> switches;               // setOn while Lua ran: folder, on
    std::wstring loadFrom;                                            // loadAll while Lua ran: its folder
    bool goodbye = false;                                             // the menu goes: the game is not asked for anything any more
    std::deque<std::pair<std::string, std::string>> events;
    uint32_t dropped = 0;                                             // events beyond kEventsMost since the last line about them
    uint64_t droppedTold = 0;                                         // when that line was written: one a second (SPEC 2.7)
    struct Answer { uint32_t token; std::string option, why; };
    std::vector<Answer> answers;
    struct { std::string folder; Kept fn; } question;                 // vh.ask_text
    Host::Wishes wishes;
    std::string watched;
    bool watchHit = false;
    struct Waiting { std::string folder; uint64_t since; bool told; };  // another program holds a file of it (SPEC 2.4)
    std::vector<Waiting> waiting;
    uint64_t nextTry = 0;                                             // of those; both by nowNs, in ms
    struct Left : ToWrite { std::wstring dir; std::string json; };    // the last store of a mod that ended while its file was held:
    std::vector<Left> left;                                           // written as soon as it can be, and what the mod starts with again
    explicit Inside(Game& g) : game(g) {}
};

inline bool runs(const Mod& m) { return m.on && m.state && !m.state->leaving; }
inline size_t timersOf(const ModState& m) { return m.timers.size() - m.timersOver; }
inline bool roomToWait(const ModState& m) { return timersOf(m) + m.waits.size() < kTimersMost; }

ModState& stateOf(lua_State* L);      // of any thread of a mod
Mod& modIn(lua_State* L);
Game& gameFor(lua_State* L);          // refuses "this mod is off"; notes L as the running thread
Tap* purse(lua_State* L);             // the mod is under test: what it does is written down; else null
void rebuild(lua_State* L);           // the menu shall build its pages again
uint64_t nowNs();                     // a clock that never stands and is never set
inline uint64_t steadyMs() { return nowNs() / 1000000; }

// ---- sandbox.cpp ------------------------------------------------------------------------------------------------------------
std::shared_ptr<lua_State> openLua(ModState& m);  // null: no memory. Limits, libraries, load, print; without the functions of vh
void freshSteps(ModState& m);
// The last functions of a mod, and the writing of its store, may go as deep as any other call, however deep the one was that failed: Lua
// allows 200 calls inside each other on one thread. The real stack is looked after by the gate.
struct FreshCalls {
    explicit FreshCalls(lua_State* on);
    ~FreshCalls();
    FreshCalls(const FreshCalls&) = delete;
    FreshCalls& operator=(const FreshCalls&) = delete;
private:
    lua_State* const L;
    const uint32_t before;
};
// What the host keeps for a mod outside of Lua is memory of the mod as well: "not enough memory" when there is no room for it. True: it had
// to make room, which may have run clean-up functions of the mod. Whatever was looked up before has to be looked up again then.
bool holdOutside(lua_State* L, size_t bytes);
void letGoOutside(ModState& m, size_t bytes);

// ---- gate.cpp ---------------------------------------------------------------------------------------------------------------
using OnStack = void (*)(lua_State* L, void* with);
// Calls fn. push puts the arguments on the stack, take finds the results from index 1 on; both may be null, and both run under the
// protection of the call. False: it failed, and the mod is off.
bool enter(ModState& m, const Kept& fn, int results = 0, OnStack push = nullptr, OnStack take = nullptr, void* with = nullptr);
// The host's own work on the stack of a mod (JSON of the store, a parsed table). False, with why, instead of an error of the mod.
bool guarded(ModState& m, OnStack work, void* with, std::string* why);
void startTimed(ModState& m, const Kept& fn);     // as a function that may vh.wait
void goOn(ModState& m, Timed one);               // with one of ModState::waits, taken off that list before
void turnOff(ModState& m, const std::string& why); // an error ends the mod (SPEC 2.8)
void endMod(ModState& m, bool failed);            // steps 2 to 5 of it. The Lua state stays; after an ordinary end the caller closes it
void remember(Mod& m, const std::string& line);   // its last lines, for the script manager

// Each function of Host that may call into a mod does its work in here. No mod is closed meanwhile: switches and loads that come up
// wait until the outermost one is over, so a ModState and its lists stay where they are over a call (what is in the lists does not).
struct Unprotected { ModState* mod; };            // thrown by the panic function of a state: must never happen (SPEC 5.4)
void caught(const Unprotected& e);
void carryOut(Host& h);
template <typename Work> void hosted(Host& h, Work&& work) {
    struct Deeper {
        int& depth;
        explicit Deeper(int& d) : depth(d) { ++depth; }
        ~Deeper() { --depth; }
    };
    try {
        const Deeper deeper(h.inside().depth);
        work();
    } catch (const Unprotected& e) {
        caught(e);
    }
    if (!h.inside().depth) carryOut(h);
}

// ---- values.cpp: arguments and results ----------------------------------------------------------------------------------------
// i is the place on the stack, below 0 a field that was just read from a table. A refusal names the function out of the table of
// api.cpp and counts as the author of the mod does: the page in front of the arguments of a page: function is none of them.
// Neither comes back: both raise an error of Lua, and "return refuse(...)" ends a function.
int refuse(lua_State* L, const char* format, ...);                                  // as lua_pushfstring; "vh.name: ..." in front
int badArg(lua_State* L, int i, const char* wanted);                                // "vh.name, argument i: <wanted>, not <what it is>"
lua_Integer intArg(lua_State* L, int i, lua_Integer least = LUA_MININTEGER, lua_Integer most = LUA_MAXINTEGER);
lua_Integer intOr(lua_State* L, int i, lua_Integer otherwise, lua_Integer least = LUA_MININTEGER, lua_Integer most = LUA_MAXINTEGER);
double numArg(lua_State* L, int i);
double numOr(lua_State* L, int i, double otherwise);
const char* textArg(lua_State* L, int i, size_t* length = nullptr);
const char* textOr(lua_State* L, int i, const char* otherwise);
Entity entityArg(lua_State* L, int i);                                              // nil or nothing: nobody
Vector3 vectorArg(lua_State* L, int i);
Kept functionArg(lua_State* L, int i);
void giveEntity(lua_State* L, const Entity& e);                                     // nobody: nil
void giveVector(lua_State* L, const Vector3& v);
std::string cutText(const std::string& text, size_t most);                          // never inside a character
inline int giveNil(lua_State* L) { return lua_pushnil(L), 1; }                       // ends a function: return giveNil(L);
// One value, by its kind in C++: a truth, a number, a text of its full length (a null pointer: nil), an entity, a vector.
inline void giveValue(lua_State* L, const std::string& text) { lua_pushlstring(L, text.data(), text.size()); }
inline void giveValue(lua_State* L, const char* text) { lua_pushstring(L, text); }
inline void giveValue(lua_State* L, const Entity& e) { giveEntity(L, e); }
inline void giveValue(lua_State* L, const Vector3& v) { giveVector(L, v); }
template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>> void giveValue(lua_State* L, T value) {
    if constexpr (std::is_same_v<T, bool>) lua_pushboolean(L, value);
    else if constexpr (std::is_integral_v<T>) lua_pushinteger(L, static_cast<lua_Integer>(value));
    else lua_pushnumber(L, static_cast<lua_Number>(value));
}
inline void giveNumber(lua_State* L, double number) {  // of a slider: whole when it is
    if (std::floor(number) == number && std::fabs(number) < 9e15) lua_pushinteger(L, static_cast<lua_Integer>(number));
    else lua_pushnumber(L, number);
}
template <typename T> void giveField(lua_State* L, const char* name, const T& value) {  // into the table on top of the stack
    giveValue(L, value);
    lua_setfield(L, -2, name);
}
// A list of C++ as a list of Lua from 1 on; give(L, element) puts exactly one value on the stack. Ends a function as well.
template <typename List, typename Give> int giveList(lua_State* L, const List& list, Give&& give) {
    luaL_checkstack(L, 8, "a list");
    lua_createtable(L, static_cast<int>(std::min<size_t>(std::size(list), 1u << 20)), 0);
    lua_Integer number = 0;
    for (const auto& element : list) give(L, element), lua_rawseti(L, -2, ++number);
    return 1;
}
inline int giveTexts(lua_State* L, const std::vector<std::string>& texts) {
    return giveList(L, texts, [](lua_State* to, const std::string& text) { giveValue(to, text); });
}
const char* wordFor(ModelKind kind);                                                // "vehicle", "ped", "object"
inline bool letterOrDigit(char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }  // of ASCII, in every language of Windows

// ---- json.cpp, store.cpp, files.cpp -------------------------------------------------------------------------------------------
// May raise Lua's memory error: under a gate only. Over most bytes it stops and fails, with more than most in out: a few tables that
// hold each other many times would else hold the game for seconds.
bool jsonWrite(lua_State* L, int index, std::string* out, std::string* why, size_t most = kMemoryMost);
bool jsonRead(lua_State* L, const std::string& text, std::string* why);             // one value on the stack, nothing on failure
bool storeWrite(ModState& m, bool last = false);                                    // at once; true too when there is nothing to write. last: the state is closed next
inline bool storeWaits(const Store& s) { return s.due || s.refused; }               // for the end of a mod: what JSON could not hold may be gone again
bool writeLeft(const Host::Inside::Left& left);                                     // true: it is over
enum class Reading { done, notThere, held, tooBig };                                // held: there, but another program does not let us
Reading readWhole(const std::wstring& path, std::string* text);
bool writeWhole(const std::wstring& path, const std::string& text);                 // the whole new file or the old one, never a half
bool plainName(const std::string& name);                                            // of a file or folder right inside the mod's folder (SPEC 2.3)
std::wstring readPathIn(lua_State* L, int i);                                       // "parts/needs/main.lua" in the mod's folder, or a refusal
std::wstring toWide(const std::string& utf8);
std::string toUtf8(const std::wstring& wide);

// ---- api.cpp: the table -------------------------------------------------------------------------------------------------------
struct ApiEntry {
    const char* name;      // "marker_add"; "store.get"; "page:action"
    lua_CFunction run;     // its first upvalue is this entry
    const char* group;     // the permission it needs, or null
    const char* takes;     // "position, [style]"
    const char* gives;     // "id or nil"
};
struct ApiChapter { const char* title; const ApiEntry* first; size_t count; };
const std::vector<ApiChapter>& apiChapters();     // in the order of docs/lua-api.md
void bindApi(lua_State* L, ModState& m);          // under a gate; m.mod.perms has to be read
int laterOn(lua_State* L);                        // stands in for a function that is not written yet: no row may keep it
ApiChapter basicsApi(), nativesApi(), storeApi(), pagesApi(), panelsApi(), worldApi(), goodsApi(), mapApi(), drawApi();

// ---- api_pages.cpp, api_panels.cpp: what the life of a mod needs of them --------------------------------------------------------
void bindPages(lua_State* L);                     // the kind of a page value, page:key and page:settings; vh and its table of pages at 1 and 2
ModPage& pageArg(lua_State* L, int i);
void closePanel(ModState& m, int id);
void dropThings(ModState& m);                     // its markers, meters, panels, job lines and phone apps

// ---- api_natives.cpp ----------------------------------------------------------------------------------------------------------
const NativeRow* nativeNamed(const char* name);   // null: not in the list
uint32_t joaat(const char* text);
bool callWith(lua_State* L, uint64_t id, const uint64_t* cells, int count, uint64_t* ret);  // for functions that hand over an address:
                                                  // four cells back, zeros unless true

// ---- testing.cpp: for the calls of a mod under test (Tap* tap = purse(L)); the arguments of the native stand on the stack from 2 on
void tapNative(lua_State* L, Tap& t, const char* name, int args);  // writes the call down
bool tapFake(lua_State* L, Tap& t, const char* name, int args);    // true: the test answers in the game's place, its answer is on top

}  // namespace lh
