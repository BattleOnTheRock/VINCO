// Arguments and results of the functions of vh: entities, vectors, texts, and refusals that name the function (SPEC 1.2, 5.5).
#include "inside.h"

#include <cmath>
#include <cstdarg>
#include <cstring>

namespace lh {
namespace {

const char kEntityKind = 0;  // its address is the key of the metatable: what a mod writes into that table changes no check

// The entity on the stack, or null when it is something else.
const void* entityAt(lua_State* L, int i) {
    const void* cells = lua_type(L, i) == LUA_TUSERDATA ? lua_touserdata(L, i) : nullptr;
    if (!cells || !lua_getmetatable(L, i)) return nullptr;
    lua_rawgetp(L, LUA_REGISTRYINDEX, &kEntityKind);
    const bool ours = lua_rawequal(L, -1, -2) != 0;
    lua_pop(L, 2);
    return ours ? cells : nullptr;
}
int sameEntity(lua_State* L) {
    const void* a = entityAt(L, 1);
    const void* b = entityAt(L, 2);
    return lua_pushboolean(L, a && b && !memcmp(a, b, sizeof(Entity))), 1;
}
int entityText(lua_State* L) {  // the menu builds the same text for its events, and mods use it as a key
    Entity e{};
    if (const void* cells = entityAt(L, 1)) memcpy(&e, cells, sizeof e);
    char text[48];
    snprintf(text, sizeof text, "entity %016llX:%016llX", static_cast<unsigned long long>(e.a), static_cast<unsigned long long>(e.b));
    return lua_pushstring(L, text), 1;
}

// What a value is, for "..., not a table".
std::string whatIs(lua_State* L, int i) {
    char text[64];
    switch (lua_type(L, i)) {
    case LUA_TNONE: return "nothing";
    case LUA_TNIL: return "nil";
    case LUA_TBOOLEAN: return lua_toboolean(L, i) ? "true" : "false";
    case LUA_TNUMBER:
        if (lua_isinteger(L, i)) return std::to_string(lua_tointeger(L, i));
        snprintf(text, sizeof text, "%.14g", lua_tonumber(L, i));
        return text;
    case LUA_TSTRING: {
        const std::string whole = lua_tostring(L, i);  // up to a zero byte
        const std::string cut = cutText(whole, 40);
        return "\"" + cut + (cut.size() < whole.size() ? "...\"" : "\"");
    }
    case LUA_TTABLE: return "a table";
    case LUA_TFUNCTION: return "a function";
    case LUA_TTHREAD: return "a coroutine";
    default: return entityAt(L, i) ? "an entity" : "a page";
    }
}

// The entry of the function that runs, out of the table of api.cpp; null in the host's own small functions.
const ApiEntry* runningEntry(lua_State* L) { return static_cast<const ApiEntry*>(lua_touserdata(L, lua_upvalueindex(1))); }

[[noreturn]] void raise(lua_State* L, const std::string& text) {
    int level = 1;  // the line that called; behind the host's own piece in Lua (page:settings) that is the line of the mod
    for (lua_Debug at; lua_getstack(L, level, &at) && lua_getinfo(L, "S", &at) && !strcmp(at.source, "=vh");) ++level;
    luaL_where(L, level);
    lua_pushlstring(L, text.data(), text.size());
    lua_concat(L, 2);
    lua_error(L);
    abort();  // lua_error does not come back
}

}  // namespace

int refuse(lua_State* L, const char* format, ...) {
    std::string text;
    if (const ApiEntry* entry = runningEntry(L)) text = (strncmp(entry->name, "page:", 5) ? "vh." : "") + std::string(entry->name) + ": ";
    va_list with;
    va_start(with, format);
    text += lua_pushvfstring(L, format, with);
    va_end(with);
    raise(L, text);
}

int badArg(lua_State* L, int i, const char* wanted) {
    const ApiEntry* entry = runningEntry(L);
    const bool ofPage = entry && !strncmp(entry->name, "page:", 5);
    std::string text = entry ? (ofPage ? "" : "vh.") + std::string(entry->name) : "";
    if (ofPage && (i == 1 || lua_type(L, 1) != LUA_TUSERDATA)) raise(L, text + ": what stands in front of the colon has to be a page, not " + whatIs(L, 1));
    if (i > 0) text += (text.empty() ? "argument " : ", argument ") + std::to_string(ofPage ? i - 1 : i) + ": ";
    else if (!text.empty()) text += ": ";
    raise(L, text + wanted + ", not " + whatIs(L, i));
}

lua_Integer intArg(lua_State* L, int i, lua_Integer least, lua_Integer most) {
    int whole = 0;
    const lua_Integer value = lua_tointegerx(L, i, &whole);
    if (whole && value >= least && value <= most) return value;
    if (least == LUA_MININTEGER && most == LUA_MAXINTEGER) badArg(L, i, "a whole number");
    const std::string range = most == LUA_MAXINTEGER ? "a whole number from " + std::to_string(least) + " on" : std::to_string(least) + " to " + std::to_string(most);
    badArg(L, i, range.c_str());
}
lua_Integer intOr(lua_State* L, int i, lua_Integer otherwise, lua_Integer least, lua_Integer most) {
    return lua_isnoneornil(L, i) ? otherwise : intArg(L, i, least, most);
}
double numArg(lua_State* L, int i) {
    int good = 0;
    const double value = lua_tonumberx(L, i, &good);
    if (!good) badArg(L, i, "a number");
    return value;
}
double numOr(lua_State* L, int i, double otherwise) { return lua_isnoneornil(L, i) ? otherwise : numArg(L, i); }

const char* textArg(lua_State* L, int i, size_t* length) {
    const char* text = lua_tolstring(L, i, length);
    if (!text) badArg(L, i, "a text");
    return text;
}
const char* textOr(lua_State* L, int i, const char* otherwise) { return lua_isnoneornil(L, i) ? otherwise : textArg(L, i); }

Kept functionArg(lua_State* L, int i) {
    if (!lua_isfunction(L, i)) badArg(L, i, "a function");
    lua_pushvalue(L, i);
    return Kept::take(L);
}

Entity entityArg(lua_State* L, int i) {
    Entity e{};
    if (lua_isnoneornil(L, i)) return e;
    const void* cells = entityAt(L, i);
    if (!cells) badArg(L, i, "an entity or nil");
    memcpy(&e, cells, sizeof e);
    return e;
}
void giveEntity(lua_State* L, const Entity& e) {
    if (!e.a && !e.b) return lua_pushnil(L);
    memcpy(lua_newuserdatauv(L, sizeof e, 0), &e, sizeof e);
    if (lua_rawgetp(L, LUA_REGISTRYINDEX, &kEntityKind) != LUA_TTABLE) {  // the first one of this mod
        lua_pop(L, 1);
        static const luaL_Reg kind[] = {{"__eq", sameEntity}, {"__tostring", entityText}, {nullptr, nullptr}};
        luaL_newlib(L, kind);
        lua_pushliteral(L, "entity"), lua_setfield(L, -2, "__name");
        lua_pushvalue(L, -1), lua_rawsetp(L, LUA_REGISTRYINDEX, &kEntityKind);
    }
    lua_setmetatable(L, -2);
}

namespace {
constexpr struct Axis { const char* name; float Vector3::*part; } kAxes[] = {{"x", &Vector3::x}, {"y", &Vector3::y}, {"z", &Vector3::z}};
}
Vector3 vectorArg(lua_State* L, int i) {
    if (!lua_istable(L, i)) badArg(L, i, "a table with x, y and z");
    const std::string which = i > 0 ? "argument " + std::to_string(i) + ": " : std::string();
    i = lua_absindex(L, i);
    Vector3 v{};
    for (const Axis& axis : kAxes) {
        int good = 0;
        lua_getfield(L, i, axis.name);
        v.*axis.part = static_cast<float>(lua_tonumberx(L, -1, &good));
        lua_pop(L, 1);
        if (good) continue;
        const ApiEntry* entry = runningEntry(L);
        raise(L, (entry ? "vh." + std::string(entry->name) + (which.empty() ? ": " : ", ") : std::string()) + which + "a number is missing in ." + axis.name);
    }
    return v;
}
void giveVector(lua_State* L, const Vector3& v) {
    lua_createtable(L, 0, static_cast<int>(std::size(kAxes)));
    for (const Axis& axis : kAxes) giveField(L, axis.name, v.*axis.part);
}

std::string cutText(const std::string& text, size_t most) {
    if (text.size() <= most) return text;
    size_t end = most;  // text[end] is the first byte that goes: while it belongs to a character that began before, that one goes too
    for (int back = 0; back < 3 && end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80; ++back) --end;
    if ((static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) end = most;  // no character of UTF-8 is that long: other bytes, cut as they are
    return text.substr(0, end);
}

const char* wordFor(ModelKind kind) {
    static constexpr struct { ModelKind kind; const char* word; } kWords[] = {{VEHICLE, "vehicle"}, {PED, "ped"}, {OBJECT, "object"}};
    for (const auto& one : kWords)
        if (one.kind == kind) return one.word;
    return nullptr;  // nil for the mod
}

}  // namespace lh
