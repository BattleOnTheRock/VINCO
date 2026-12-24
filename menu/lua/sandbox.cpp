// A Lua state for one mod: its libraries and its limits (SPEC 1.12, 2.7).
#include "inside.h"

#include <cstring>

// The one place that looks inside Lua: what it offers from outside switches the hook off exactly where a mod can still loop for ever, in
// the handler of xpcall, in __close behind such an error and in __gc. The build takes these files by their checksum.
#pragma warning(push, 0)
#include "lstate.h"
#pragma warning(pop)
static_assert(LUA_VERSION_RELEASE_NUM == 50407, "another Lua: look at allowhook, hookcount, nCcalls and tmname in its lstate.h, and at _UBOX* in its lauxlib.c");

namespace lh {
namespace {

// The memory of a mod is counted in Mod::mem. Making something smaller is never refused: Lua counts on that.
void* memory(void* with, void* block, size_t had, size_t wanted) {
    ModState& m = *static_cast<ModState*>(with);
    if (!block) had = 0;  // of a new block Lua says what it is for, not how large it was
    if (!wanted) return free(block), m.mod.mem -= had, nullptr;
    if (wanted > had && m.mod.mem + (wanted - had) > m.memoryMost) return nullptr;
    void* now = realloc(block, wanted);
    if (!now) {
        if (wanted > had) return nullptr;
        now = block;
    }
    m.mod.mem = m.mod.mem - had + wanted;
    return now;
}

// ---- the steps ----------------------------------------------------------------------------------------------------------------
// Called every kStepsBetweenLooks instructions. After the first error a fiftieth of the steps is left to tidy up; behind that every
// single instruction is an error, so that no pcall in a loop holds the game. Coroutines take the hook over from the one that makes them.
void look(lua_State* L, lua_Debug*) {
    ModState& m = stateOf(L);
    m.stepsLeft -= kStepsBetweenLooks;
    if (m.stepsLeft > 0) return;
    if (!m.overran) m.overran = true, m.stepsLeft = kStepsMost / 50;
    else m.stepsLeft = 0, L->hookcount = 1;
    L->allowhook = 1;  // the handler of an xpcall and __close run before anything else switches it on again
    luaL_where(L, 0);
    lua_pushliteral(L, "stopped: too much work in one go (a loop that never ends?)");  // Better Life looks for "too much work in one go"
    lua_concat(L, 2);
    lua_error(L);
}

// Lua counts for each thread by itself, and many short coroutines would never come to a look. So resume, wrap and close of a mod go
// through here, and the count goes along: as long as a OneCount lives, the thread L runs the other one (null: there is none).
struct OneCount {
    lua_State* const from;
    lua_State* const to;
    OneCount(lua_State* L, lua_State* other) : from(L), to(other ? other : L) { to->hookcount = from->hookcount; }
    ~OneCount() { from->hookcount = to->hookcount; }
    OneCount(const OneCount&) = delete;
    OneCount& operator=(const OneCount&) = delete;
};
lua_CFunction below(lua_State* L, int i) { return lua_tocfunction(L, lua_upvalueindex(i)); }
int counted(lua_State* L) {  // coroutine.resume and close: (co, ...). Upvalue: Lua's own function
    const OneCount count(L, lua_tothread(L, 1));
    return below(L, 1)(L);
}
int countedWrap(lua_State* L) {  // what coroutine.wrap gave. Upvalues as there, the coroutine first; behind it Lua's own function
    const OneCount count(L, lua_tothread(L, lua_upvalueindex(1)));
    return below(L, 2)(L);
}
int wrap(lua_State* L) {  // coroutine.wrap. Upvalue: Lua's own function
    below(L, 1)(L);
    const lua_CFunction resume = lua_tocfunction(L, -1);
    lua_getupvalue(L, -1, 1);
    lua_pushcfunction(L, resume);
    return lua_pushcclosure(L, countedWrap, 2), 1;
}

// ---- clean-up functions -----------------------------------------------------------------------------------------------------
// Lua runs a __gc with the hook off and forgets its errors. So it does not find the __gc of a mod at all: it looks for kCleanUpName, which
// setmetatable puts beside it, and cleanUp calls the mod's function with the steps counted.
const char kCleanUpName[] = "__gc of the host";
int cleanUp(lua_State* L) {  // (table)
    ModState& m = stateOf(L);
    const bool before = m.overran;
    if (before && m.stepsLeft <= 0) return 0;  // it would end at its first step
    if (!lua_getmetatable(L, 1)) return 0;
    lua_pushliteral(L, "__gc");
    if (lua_rawget(L, -2) == LUA_TNIL) return 0;
    lua_pushvalue(L, 1);
    L->allowhook = 1;  // Lua sets it back behind this function
    if (lua_pcall(L, 1, 0, 0) != LUA_OK && m.overran && !before) m.stepsLeft = 0, L->hookcount = 1;  // nobody hears this error: the call it came up in ends
    return 0;
}
int withCleanUp(lua_State* L) {  // setmetatable. Upvalues: Lua's own, "__gc", kCleanUpName
    if (lua_istable(L, 1) && lua_istable(L, 2)) {
        lua_pushvalue(L, lua_upvalueindex(2));
        if (lua_rawget(L, 2) != LUA_TNIL) lua_pushvalue(L, lua_upvalueindex(3)), lua_pushcfunction(L, cleanUp), lua_rawset(L, 2);
        lua_pop(L, 1);
    }
    return below(L, 1)(L);
}
void ownCleanUp(lua_State* L) {
    lua_pushstring(L, kCleanUpName);
    G(L)->tmname[TM_GC] = tsvalue(s2v(L->top.p - 1));
    lua_getglobal(L, "setmetatable");
    lua_pushliteral(L, "__gc"), lua_pushvalue(L, -3);
    lua_pushcclosure(L, withCleanUp, 3), lua_setglobal(L, "setmetatable");
    lua_rawsetp(L, LUA_REGISTRYINDEX, kCleanUpName);  // the name lives as long as the state
    luaL_Buffer long_;                                // Lua's own long texts in the making have a __gc as well, that of C: it keeps it
    luaL_buffinitsize(L, &long_, 2 * LUAL_BUFFERSIZE), luaL_pushresultsize(&long_, 0);
    if (luaL_getmetatable(L, "_UBOX*") == LUA_TTABLE) lua_getfield(L, -1, "__gc"), lua_setfield(L, -2, kCleanUpName);
    lua_pop(L, 2);
}

int neverUnprotected(lua_State* L) {
#ifdef _DEBUG
    __debugbreak();
#endif
    throw Unprotected{&stateOf(L)};  // Lua would end the program
}

// load as in Lua, but for source text only: compiled code is not checked by Lua and could do anything.
int loadText(lua_State* L) {
    if (lua_gettop(L) < 3) lua_settop(L, 3);  // the count matters: a fourth argument that is nil is an environment
    const char* mode = luaL_optstring(L, 3, "t");
    lua_pushstring(L, strchr(mode, 't') ? "t" : "");
    lua_replace(L, 3);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
    return lua_gettop(L);
}

int furnish(lua_State* L) {
    static const luaL_Reg libraries[] = {{LUA_GNAME, luaopen_base}, {LUA_COLIBNAME, luaopen_coroutine}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string},
                                         {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}};
    for (const luaL_Reg& l : libraries) luaL_requiref(L, l.name, l.func, 1), lua_pop(L, 1);
    for (const char* name : {"dofile", "loadfile"}) lua_pushnil(L), lua_setglobal(L, name);
    lua_getglobal(L, "load");
    lua_pushcclosure(L, loadText, 1), lua_setglobal(L, "load");
    lua_pushcfunction(L, luaopen_os), lua_call(L, 0, 1);  // of os only what tells the time
    lua_newtable(L);
    for (const char* name : {"clock", "date", "difftime", "time"}) lua_getfield(L, -2, name), lua_setfield(L, -2, name);
    lua_setglobal(L, "os");
    lua_getglobal(L, "coroutine");
    for (const char* name : {"resume", "close"}) lua_getfield(L, -1, name), lua_pushcclosure(L, counted, 1), lua_setfield(L, -2, name);
    lua_getfield(L, -1, "wrap"), lua_pushcclosure(L, wrap, 1), lua_setfield(L, -2, "wrap");
    return ownCleanUp(L), 0;
}

}  // namespace


std::shared_ptr<lua_State> openLua(ModState& m) {
    lua_State* L = lua_newstate(memory, &m);
    if (!L) return nullptr;
    *static_cast<ModState**>(lua_getextraspace(L)) = &m;  // coroutines get a copy
    Life* const life = m.life = new Life{L, 0};
    std::shared_ptr<lua_State> state(L, [life](lua_State* closing) {
        life->lua = nullptr;  // from here on nobody gives a kept value back
        lua_close(closing);
        if (!life->kept) delete life;
    });
    lua_atpanic(L, neverUnprotected);
    lua_sethook(L, look, LUA_MASKCOUNT, kStepsBetweenLooks);
    freshSteps(m);
    lua_pushcfunction(L, furnish);
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) return nullptr;
    return state;
}

void freshSteps(ModState& m) { m.stepsLeft = kStepsMost, m.overran = false; }

FreshCalls::FreshCalls(lua_State* on) : L(on), before(on->nCcalls) { L->nCcalls &= 0xFFFF0000u; }  // the upper half says whether it may yield
FreshCalls::~FreshCalls() { L->nCcalls = before; }

bool holdOutside(lua_State* L, size_t bytes) {
    ModState& m = stateOf(L);
    const auto room = [&] { return m.mod.mem <= m.memoryMost && bytes <= m.memoryMost - m.mod.mem; };
    const bool full = !room();
    if (full) lua_gc(L, LUA_GCCOLLECT);
    if (full && !room()) refuse(L, "not enough memory");
    m.mod.mem += bytes, m.outside += bytes;
    return full;
}
void letGoOutside(ModState& m, size_t bytes) { m.mod.mem -= bytes, m.outside -= bytes; }

}  // namespace lh
