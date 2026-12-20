// Lua mods: the host (luahost.h) and every function a mod can call (docs/lua-api.md).
#include "luahost.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
#include "luanatives.h"
#include "lua_keys.h"  // VINCO: the key names of ViceHook 0.9.0's settings.h

namespace lh {
namespace {

constexpr size_t kMaxMem = 64u << 20;       // per mod
constexpr int64_t kBudget = 50'000'000;      // Lua instructions per call into a mod (load, a frame, a callback)
constexpr int kHookEvery = 10'000;
constexpr size_t kMaxPages = 100, kMaxItems = 2000;
constexpr size_t kMaxFile = 4u << 20;

Mod& modOf(lua_State* L) { return **static_cast<Mod**>(lua_getextraspace(L)); }

// The game is only reached while the mod is on: not from a __gc while its state closes (a DLL unload is off the script
// thread), nor after it failed.
Game& gameOf(lua_State* L) {
    Mod& m = modOf(L);
    if (!m.on) luaL_error(L, "this mod is off");
    return m.host->game();
}

std::wstring wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
std::string narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

bool readAll(const std::wstring& path, std::string* out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    out->clear();
    char b[16384];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0 && out->size() <= kMaxFile) out->append(b, n);
    fclose(f);
    return out->size() <= kMaxFile;
}

// The temp file, then renamed over the old one: a crash midway leaves the old file.
bool writeAll(const std::wstring& path, const std::string& text) {
    std::wstring tmp = path + L".tmp";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    if (!f) return false;
    bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    ok = fclose(f) == 0 && ok;
    return ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

// A plain file name in the mod's folder: letters, digits, - _ . (not first), no folders, no device names.
bool safeName(const std::string& n) {
    if (n.empty() || n.size() > 64 || n[0] == '.' || n.back() == '.') return false;
    for (char c : n)
        if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_' && c != '.') return false;
    std::string stem = n.substr(0, n.find('.'));
    for (char& c : stem) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    static const char* kDevices[] = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6",
                                     "com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7",
                                     "lpt8", "lpt9", "conin$", "conout$"};
    for (auto d : kDevices)
        if (stem == d) return false;
    return n.find("..") == std::string::npos;
}

std::wstring fileIn(lua_State* L, int arg) {
    const char* n = luaL_checkstring(L, arg);
    if (!safeName(n))
        luaL_error(L, "\"%s\" is not a file name in the mod's folder (letters, digits, - _ . only; no folders)", n);
    return modOf(L).dir + L"\\" + wide(n);
}

// ---- values ---------------------------------------------------------------------------------------------------

const char* kEntity = "vh.entity";
const char* kPage = "vh.page";

void pushEntity(lua_State* L, Entity e) {
    if (!e.valid()) return lua_pushnil(L);
    *static_cast<Entity*>(lua_newuserdatauv(L, sizeof(Entity), 0)) = e;
    luaL_setmetatable(L, kEntity);
}
Entity checkEntity(lua_State* L, int i) {
    if (lua_isnoneornil(L, i)) return Entity{};
    return *static_cast<Entity*>(luaL_checkudata(L, i, kEntity));
}

float field(lua_State* L, int t, const char* k) {
    lua_getfield(L, t, k);
    int ok = 0;
    lua_Number n = lua_tonumberx(L, -1, &ok);
    lua_pop(L, 1);
    if (!ok) luaL_error(L, "a vector needs a number in .%s", k);
    return static_cast<float>(n);
}
Vector3 checkVector(lua_State* L, int i) {
    luaL_checktype(L, i, LUA_TTABLE);
    Vector3 v;
    v.x = field(L, i, "x"), v.y = field(L, i, "y"), v.z = field(L, i, "z");
    return v;
}
void pushVector(lua_State* L, const Vector3& v) {
    lua_createtable(L, 0, 3);
    lua_pushnumber(L, v.x), lua_setfield(L, -2, "x");
    lua_pushnumber(L, v.y), lua_setfield(L, -2, "y");
    lua_pushnumber(L, v.z), lua_setfield(L, -2, "z");
}

int ref(lua_State* L, int i) {
    luaL_checktype(L, i, LUA_TFUNCTION);
    lua_pushvalue(L, i);
    return luaL_ref(L, LUA_REGISTRYINDEX);
}

const char* kindName(ModelKind k) { return k == VEHICLE ? "vehicle" : k == PED ? "ped" : "object"; }

// ---- vh.native ------------------------------------------------------------------------------------------------

const LuaNative* findNative(const char* name) {
    auto end = std::end(kLuaNatives);
    auto it = std::lower_bound(std::begin(kLuaNatives), end, name,
                               [](const LuaNative& n, const char* s) { return strcmp(n.name, s) < 0; });
    return it != end && !strcmp(it->name, name) ? it : nullptr;
}

template <typename T> void cell(uint64_t* c, int* k, const T& v) {
    uint64_t x = 0;
    memcpy(&x, &v, sizeof(T));
    c[(*k)++] = x;
}

int vhNative(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    const LuaNative* n = findNative(name);
    if (!n) return luaL_error(L, "no native %s in natives.h (names are NAMESPACE::NAME)", name);
    int want = static_cast<int>(strlen(n->sig)) - 1, got = lua_gettop(L) - 1;
    if (got != want) return luaL_error(L, "%s takes %d arguments, not %d", name, want, got);
    uint64_t c[64];
    int k = 0;
    for (int i = 0; i < want; i++) {
        int a = i + 2;
        switch (n->sig[i + 1]) {
        case 'E': { Entity e = checkEntity(L, a); c[k++] = e.a; c[k++] = e.b; break; }
        case 'V': { Vector3 v = checkVector(L, a); uint64_t two[2]; memcpy(two, &v, 16); c[k++] = two[0]; c[k++] = two[1]; break; }
        case 'f': cell(c, &k, static_cast<float>(luaL_checknumber(L, a))); break;
        case 'i': cell(c, &k, static_cast<int32_t>(luaL_checkinteger(L, a))); break;
        case 'h': cell(c, &k, static_cast<uint32_t>(luaL_checkinteger(L, a))); break;
        case 'b': cell(c, &k, static_cast<int32_t>(lua_isboolean(L, a) ? lua_toboolean(L, a) : luaL_checkinteger(L, a) != 0)); break;
        default:  // 'a'
            c[k++] = lua_isboolean(L, a) ? static_cast<uint64_t>(lua_toboolean(L, a))
                                         : static_cast<uint64_t>(luaL_checkinteger(L, a));
        }
    }
    uint64_t r[4] = {};
    std::string why;
    if (!gameOf(L).native(n->id, c, k, r, &why)) return luaL_error(L, "%s: %s", name, why.c_str());
    switch (n->sig[0]) {
    case 'v': return 0;
    case 'E': { Entity e; e.a = r[0], e.b = r[1]; pushEntity(L, e); return 1; }
    case 'V': { Vector3 v; memcpy(&v, r, 16); pushVector(L, v); return 1; }
    case 'f': { float f; memcpy(&f, r, 4); lua_pushnumber(L, f); return 1; }
    case 'i': { int32_t i; memcpy(&i, r, 4); lua_pushinteger(L, i); return 1; }
    case 'h': { uint32_t h; memcpy(&h, r, 4); lua_pushinteger(L, h); return 1; }
    case 'b': { int32_t b; memcpy(&b, r, 4); lua_pushboolean(L, b != 0); return 1; }
    default: lua_pushinteger(L, static_cast<lua_Integer>(r[0])); return 1;
    }
}

// ---- menu -----------------------------------------------------------------------------------------------------

Page& checkPage(lua_State* L, int i, size_t* index = nullptr) {
    size_t p = *static_cast<size_t*>(luaL_checkudata(L, i, kPage));
    Mod& m = modOf(L);
    if (p >= m.pages.size()) luaL_error(L, "not a page of this mod");
    if (index) *index = p;
    return m.pages[p];
}

Item& addItem(lua_State* L, Item::Kind kind) {
    Page& p = checkPage(L, 1);
    if (p.items.size() >= kMaxItems) luaL_error(L, "a page has at most %d items", static_cast<int>(kMaxItems));
    Item it;
    it.kind = kind;
    it.label = luaL_checkstring(L, 2);
    p.items.push_back(std::move(it));
    modOf(L).host->markDirty();
    return p.items.back();
}

int vhPage(lua_State* L) {
    Mod& m = modOf(L);
    const char* title = luaL_checkstring(L, 1);
    if (m.pages.size() >= kMaxPages) return luaL_error(L, "a mod has at most %d pages", static_cast<int>(kMaxPages));
    m.pages.push_back(Page{title, {}, -1});
    *static_cast<size_t*>(lua_newuserdatauv(L, sizeof(size_t), 0)) = m.pages.size() - 1;
    luaL_setmetatable(L, kPage);
    m.host->markDirty();
    return 1;
}
int pageAction(lua_State* L) {
    int f = ref(L, 3);
    addItem(L, Item::ACTION).fn = f;
    return 0;
}
int pageToggle(lua_State* L) {
    bool on = lua_toboolean(L, 3) != 0;
    int f = lua_isnoneornil(L, 4) ? LUA_NOREF : ref(L, 4);
    Item& it = addItem(L, Item::TOGGLE);
    it.on = std::make_shared<bool>(on);
    it.fn = f;
    return 0;
}
int pageChoice(lua_State* L) {
    luaL_checktype(L, 3, LUA_TTABLE);
    std::vector<std::string> o;
    for (lua_Integer i = 1, n = luaL_len(L, 3); i <= n; i++) {
        lua_geti(L, 3, i);
        o.push_back(luaL_tolstring(L, -1, nullptr));
        lua_pop(L, 2);
    }
    if (o.empty()) return luaL_error(L, "a choice needs at least one option");
    lua_Integer at = luaL_optinteger(L, 4, 1);
    int f = lua_isnoneornil(L, 5) ? LUA_NOREF : ref(L, 5);
    Item& it = addItem(L, Item::CHOICE);
    it.options = std::move(o);
    it.value = std::make_shared<int>(static_cast<int>(std::clamp<lua_Integer>(at, 1, it.options.size()) - 1));
    it.fn = f;
    return 0;
}
// page:section(title): a heading that groups the items below it (2026-12-20, mod pages with sections).
int pageSection(lua_State* L) {
    addItem(L, Item::SECTION);
    return 0;
}
// page:slider(label, min, max, step, value, fn [, unit]): a value in steps; Left and Right move it, fn(value) after
// each change. At most 201 steps, so a slider never builds a huge list.
int pageSlider(lua_State* L) {
    const double lo = luaL_checknumber(L, 3), hi = luaL_checknumber(L, 4), step = luaL_checknumber(L, 5);
    if (!(step > 0) || !(hi >= lo) || !std::isfinite(lo) || !std::isfinite(hi)) return luaL_error(L, "a slider needs min <= max and step > 0");
    const double count = std::floor((hi - lo) / step + 1e-9) + 1;
    if (count > 201) return luaL_error(L, "a slider has at most 201 steps");
    const double at = luaL_optnumber(L, 6, lo);
    int f = lua_isnoneornil(L, 7) ? LUA_NOREF : ref(L, 7);
    const std::string unit = luaL_optstring(L, 8, "");
    Item& it = addItem(L, Item::SLIDER);
    it.low = lo, it.step = step, it.fn = f;
    const bool whole = std::floor(lo) == lo && std::floor(step) == step;
    for (int i = 0; i < static_cast<int>(count); i++) {
        char buf[48];
        const double v = lo + i * step;
        if (whole) std::snprintf(buf, sizeof buf, "%.0f", v);
        else std::snprintf(buf, sizeof buf, step >= 0.1 ? "%.1f" : "%.2f", v);
        it.options.push_back(unit.empty() ? std::string(buf) : std::string(buf) + " " + unit);
    }
    it.value = std::make_shared<int>(static_cast<int>(std::clamp(std::round((at - lo) / step), 0.0, count - 1)));
    return 0;
}
int pageLink(lua_State* L) {
    size_t to;
    checkPage(L, 3, &to);
    addItem(L, Item::LINK).page = static_cast<int>(to);
    return 0;
}
int pageInfo(lua_State* L) {
    addItem(L, Item::INFO);
    return 0;
}
int pageClear(lua_State* L) {
    Page& p = checkPage(L, 1);
    for (auto& it : p.items) luaL_unref(L, LUA_REGISTRYINDEX, it.fn);
    p.items.clear();
    modOf(L).host->markDirty();
    return 0;
}
int pageTitle(lua_State* L) {
    checkPage(L, 1).title = luaL_checkstring(L, 2);
    modOf(L).host->markDirty();
    return 0;
}
int pageOpen(lua_State* L) {
    size_t p;
    checkPage(L, 1, &p);
    modOf(L).host->requestOpen(modOf(L), p);
    return 0;
}
int vhBack(lua_State* L) {
    modOf(L).host->requestBack();
    return 0;
}
int vhAskText(lua_State* L) {
    const char* title = luaL_checkstring(L, 1);
    const char* start = luaL_optstring(L, 2, "");
    modOf(L).host->requestAsk(modOf(L), title, start, ref(L, 3));
    return 0;
}

// ---- hotkeys, frames, messages ------------------------------------------------------------------------------

int vhHotkey(lua_State* L) {
    const char* key = luaL_checkstring(L, 1);
    int vk = vm::vkFromName(key);
    if (!vk) return luaL_error(L, "unknown key \"%s\" (names as in ViceMenu.ini: F7, NUMPAD5, K, ...)", key);
    Mod& m = modOf(L);
    for (auto it = m.keys.begin(); it != m.keys.end(); ++it)
        if (it->first == vk) {
            luaL_unref(L, LUA_REGISTRYINDEX, it->second);
            m.keys.erase(it);
            break;
        }
    if (!lua_isnoneornil(L, 2)) m.keys.push_back({vk, ref(L, 2)});
    return 0;
}
int vhOnFrame(lua_State* L) {
    modOf(L).frameFns.push_back(ref(L, 1));
    return 0;
}
int vhNotify(lua_State* L) {
    gameOf(L).notify(luaL_checkstring(L, 1));
    return 0;
}
std::string joined(lua_State* L) {
    std::string s;
    for (int i = 1, n = lua_gettop(L); i <= n; i++) {
        if (i > 1) s += '\t';
        s += luaL_tolstring(L, i, nullptr);
        lua_pop(L, 1);
    }
    return s;
}
int vhLog(lua_State* L) {
    Mod& m = modOf(L);
    const std::string text = joined(L);
    m.note(text);
    m.host->game().log("Lua " + m.folder + ": " + text);
    return 0;
}
// VINCO 0.8.5: a vh function the manifest did not ask for. Upvalues: its name, the permission it needs.
int vhDenied(lua_State* L) {
    return luaL_error(L, "vh.%s needs \"permissions = %s\" in this mod's manifest.ini", lua_tostring(L, lua_upvalueindex(1)),
                      lua_tostring(L, lua_upvalueindex(2)));
}
int vhTicks(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(gameOf(L).ticks()));
    return 1;
}
int vhVersion(lua_State* L) {
    uint32_t v = gameOf(L).version();
    lua_pushfstring(L, "%d.%d.%d", static_cast<int>(v >> 16), static_cast<int>((v >> 8) & 0xFF), static_cast<int>(v & 0xFF));
    return 1;
}

// ---- files --------------------------------------------------------------------------------------------------

int vhReadFile(lua_State* L) {
    std::string text;
    if (!readAll(fileIn(L, 1), &text)) return lua_pushnil(L), 1;
    lua_pushlstring(L, text.data(), text.size());
    return 1;
}
int vhWriteFile(lua_State* L) {
    std::wstring path = fileIn(L, 1);
    size_t n;
    const char* s = luaL_checklstring(L, 2, &n);
    if (n > kMaxFile) return luaL_error(L, "a file is at most %d bytes", static_cast<int>(kMaxFile));
    if (!writeAll(path, std::string(s, n))) return luaL_error(L, "could not write %s", luaL_checkstring(L, 1));
    return 0;
}

// ---- spawning, models, vehicle parts ------------------------------------------------------------------------

int spawnAs(lua_State* L, ModelKind kind) {
    uint64_t model = static_cast<uint64_t>(luaL_checkinteger(L, 1));
    Vector3 at = checkVector(L, 2);
    float heading = static_cast<float>(luaL_optnumber(L, 3, 0));
    Entity e{};
    if (!gameOf(L).spawn(kind, model, at, heading, &e)) return lua_pushnil(L), 1;
    pushEntity(L, e);
    return 1;
}
int vhSpawnVehicle(lua_State* L) { return spawnAs(L, VEHICLE); }
int vhSpawnPed(lua_State* L) { return spawnAs(L, PED); }
int vhSpawnObject(lua_State* L) { return spawnAs(L, OBJECT); }

// GET_ENTITY_MODEL's whole 64-bit key (natives.h types it as a 32-bit Hash).
int vhModelKey(lua_State* L) {
    Entity e = checkEntity(L, 1);
    uint64_t c[2] = {e.a, e.b}, r[4] = {};
    std::string why;
    if (!gameOf(L).native(0x6DEF2C9A2589560Cull, c, 2, r, &why)) return luaL_error(L, "model_key: %s", why.c_str());
    lua_pushinteger(L, static_cast<lua_Integer>(r[0]));
    return 1;
}
int vhModelName(lua_State* L) {
    std::string name;
    ModelKind k;
    if (!gameOf(L).modelInfo(static_cast<uint64_t>(luaL_checkinteger(L, 1)), &name, &k)) return lua_pushnil(L), 1;
    lua_pushstring(L, name.c_str());
    lua_pushstring(L, kindName(k));
    return 2;
}
int vhFindModel(lua_State* L) {
    uint64_t key;
    ModelKind k;
    if (!gameOf(L).findModel(luaL_checkstring(L, 1), &key, &k)) return lua_pushnil(L), 1;
    lua_pushinteger(L, static_cast<lua_Integer>(key));
    lua_pushstring(L, kindName(k));
    return 2;
}
int vhVehicleParts(lua_State* L) {
    bool full = false;
    auto ids = gameOf(L).parts(checkEntity(L, 1), &full);
    lua_createtable(L, static_cast<int>(ids.size()), 0);
    for (size_t i = 0; i < ids.size(); i++) lua_pushinteger(L, ids[i]), lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    lua_pushboolean(L, full);
    return 2;
}
int vhAddPart(lua_State* L) {
    Entity v = checkEntity(L, 1);
    lua_pushboolean(L, gameOf(L).addPart(v, static_cast<uint32_t>(luaL_checkinteger(L, 2))));
    return 1;
}
int vhRemovePart(lua_State* L) {
    Entity v = checkEntity(L, 1);
    lua_pushboolean(L, gameOf(L).removePart(v, static_cast<uint32_t>(luaL_checkinteger(L, 2))));
    return 1;
}
int vhSession(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(gameOf(L).session()));
    return 1;
}

// ---- entity values ------------------------------------------------------------------------------------------

int entityEq(lua_State* L) {
    lua_pushboolean(L, checkEntity(L, 1) == checkEntity(L, 2));
    return 1;
}
int entityText(lua_State* L) {
    Entity e = checkEntity(L, 1);
    lua_pushfstring(L, "entity %p:%p", reinterpret_cast<void*>(e.a), reinterpret_cast<void*>(e.b));
    return 1;
}

// ---- VINCO: timers, JSON, storage, events, markers, weapons -------------------------------------------------
// Ported from ViceHook 0.16.0's menu/luahost.cpp (Copyright (c) 2026 Ethan Aldrich, MIT): the same functions and
// rules as its docs/lua-api.md, so mods written for them run here. Drawing (vh.draw) is not here.

constexpr size_t kMaxTimers = 1000;  // per mod

int addTimer(lua_State* L, bool repeat) {
    Mod& m = modOf(L);
    const lua_Integer ms = luaL_checkinteger(L, 1);
    if (ms < 0 || ms > 0x7FFFFFFF) return luaL_error(L, "the time is 0 to 2147483647 ms");
    if (repeat && ms == 0) return luaL_error(L, "vh.every needs a time over 0 ms");
    if (m.timers.size() >= kMaxTimers) return luaL_error(L, "a mod has at most %d timers", static_cast<int>(kMaxTimers));
    const int fn = ref(L, 2);
    const int id = m.nextTimer++;
    m.timers.push_back({id, gameOf(L).ticks() + static_cast<uint64_t>(ms), repeat ? static_cast<uint64_t>(ms) : 0, fn});
    lua_pushinteger(L, id);
    return 1;
}
int vhAfter(lua_State* L) { return addTimer(L, false); }
int vhEvery(lua_State* L) { return addTimer(L, true); }
int vhCancel(lua_State* L) {
    Mod& m = modOf(L);
    const lua_Integer id = luaL_checkinteger(L, 1);
    for (auto it = m.timers.begin(); it != m.timers.end(); ++it)
        if (it->id == id) {
            luaL_unref(L, LUA_REGISTRYINDEX, it->fn);
            m.timers.erase(it);
            lua_pushboolean(L, 1);
            return 1;
        }
    lua_pushboolean(L, 0);
    return 1;
}
int vhCancelAll(lua_State* L) {
    Mod& m = modOf(L);
    const lua_Integer n = static_cast<lua_Integer>(m.timers.size());
    for (auto& t : m.timers) luaL_unref(L, LUA_REGISTRYINDEX, t.fn);
    m.timers.clear();
    lua_pushinteger(L, n);
    return 1;
}
int vhWait(lua_State* L) {
    Mod& m = modOf(L);
    const lua_Integer ms = luaL_optinteger(L, 1, 0);
    if (ms < 0 || ms > 0x7FFFFFFF) return luaL_error(L, "the time is 0 to 2147483647 ms");
    if (std::find(m.threads.begin(), m.threads.end(), L) == m.threads.end())
        return luaL_error(L, "vh.wait works only inside a function vh.after or vh.every runs");
    lua_settop(L, 0);
    lua_pushinteger(L, ms);
    return lua_yield(L, 1);
}
int vhGameTime(lua_State* L) {
    uint64_t ret[4] = {}, none = 0;
    std::string why;
    if (!gameOf(L).native(0x582C0998B0981713ull, &none, 0, ret, &why))  // MISC::GET_GAME_TIMER
        return luaL_error(L, "vh.game_time: %s", why.c_str());
    lua_pushinteger(L, static_cast<int32_t>(ret[0]));
    return 1;
}

constexpr int kJsonDepth = 64;

void jsonString(std::string& out, const char* s, size_t n) {
    out += '"';
    for (size_t i = 0; i < n; i++) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char b[8];
                    snprintf(b, sizeof(b), "\\u%04x", c);
                    out += b;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

// The value at stack index I as JSON into OUT; false with WHY for what JSON can't hold.
bool jsonEncode(lua_State* L, int i, std::string& out, int depth, std::string* why) {
    i = lua_absindex(L, i);
    switch (lua_type(L, i)) {
        case LUA_TNIL: out += "null"; return true;
        case LUA_TBOOLEAN: out += lua_toboolean(L, i) ? "true" : "false"; return true;
        case LUA_TNUMBER: {
            char b[40];
            if (lua_isinteger(L, i)) {
                snprintf(b, sizeof(b), "%lld", static_cast<long long>(lua_tointeger(L, i)));
            } else {
                const double d = lua_tonumber(L, i);
                if (!std::isfinite(d)) return *why = "a number that is not finite (nan or inf)", false;
                snprintf(b, sizeof(b), "%.17g", d);
                if (!strpbrk(b, ".eE")) strcat_s(b, ".0");  // stays a float when read back
            }
            out += b;
            return true;
        }
        case LUA_TSTRING: {
            size_t n;
            const char* s = lua_tolstring(L, i, &n);
            jsonString(out, s, n);
            return true;
        }
        case LUA_TTABLE: {
            if (depth >= kJsonDepth) return *why = "tables nested deeper than 64", false;
            if (!lua_checkstack(L, 4)) return *why = "tables nested too deep", false;
            const lua_Integer n = luaL_len(L, i);
            lua_Integer count = 0;
            bool keysOk = true, allStrings = true;
            lua_pushnil(L);
            while (lua_next(L, i)) {
                lua_pop(L, 1);
                count++;
                if (lua_type(L, -1) != LUA_TSTRING) allStrings = false;
                if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1 || lua_tointeger(L, -1) > n) keysOk = false;
            }
            if (count == 0) return out += "[]", true;  // an empty table: an empty list
            if (keysOk && count == n) {
                out += '[';
                for (lua_Integer k = 1; k <= n; k++) {
                    if (k > 1) out += ',';
                    lua_geti(L, i, k);
                    const bool ok = jsonEncode(L, -1, out, depth + 1, why);
                    lua_pop(L, 1);
                    if (!ok) return false;
                }
                out += ']';
                return true;
            }
            if (!allStrings) return *why = "a table with keys that are neither 1..n nor all strings", false;
            out += '{';
            bool first = true;
            lua_pushnil(L);
            while (lua_next(L, i)) {
                if (!first) out += ',';
                first = false;
                size_t kn;
                const char* k = lua_tolstring(L, -2, &kn);
                jsonString(out, k, kn);
                out += ':';
                const bool ok = jsonEncode(L, -1, out, depth + 1, why);
                lua_pop(L, 1);
                if (!ok) return lua_pop(L, 1), false;
            }
            out += '}';
            return true;
        }
        default: return *why = std::string("a ") + luaL_typename(L, i) + " can't be JSON", false;
    }
}

struct JsonReader {
    lua_State* L;
    const char* p;
    const char* end;
    std::string why;
    void ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
    bool fail(const char* w) { return why.empty() && (why = w, true), false; }
    bool lit(const char* s) {
        size_t n = strlen(s);
        if (static_cast<size_t>(end - p) < n || memcmp(p, s, n)) return false;
        p += n;
        return true;
    }
    void utf8(std::string& o, uint32_t c) {
        if (c < 0x80) o += static_cast<char>(c);
        else if (c < 0x800) o += static_cast<char>(0xC0 | c >> 6), o += static_cast<char>(0x80 | (c & 0x3F));
        else if (c < 0x10000) o += static_cast<char>(0xE0 | c >> 12), o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)), o += static_cast<char>(0x80 | (c & 0x3F));
        else o += static_cast<char>(0xF0 | c >> 18), o += static_cast<char>(0x80 | ((c >> 12) & 0x3F)), o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)), o += static_cast<char>(0x80 | (c & 0x3F));
    }
    bool hex4(uint32_t* v) {
        if (end - p < 4) return false;
        *v = 0;
        for (int k = 0; k < 4; k++) {
            const char c = *p++;
            *v = *v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 99);
            if (*v > 0xFFFF) return false;
        }
        return true;
    }
    bool str() {  // after the opening quote; pushes the string
        std::string o;
        while (p < end && *p != '"') {
            const unsigned char c = static_cast<unsigned char>(*p++);
            if (c < 0x20) return fail("a control character in a string");
            if (c != '\\') { o += static_cast<char>(c); continue; }
            if (p >= end) return fail("a string that doesn't end");
            switch (*p++) {
                case '"': o += '"'; break;
                case '\\': o += '\\'; break;
                case '/': o += '/'; break;
                case 'b': o += '\b'; break;
                case 'f': o += '\f'; break;
                case 'n': o += '\n'; break;
                case 'r': o += '\r'; break;
                case 't': o += '\t'; break;
                case 'u': {
                    uint32_t c1;
                    if (!hex4(&c1)) return fail("a bad \\u escape");
                    if (c1 >= 0xD800 && c1 < 0xDC00) {
                        uint32_t c2;
                        if (!lit("\\u") || !hex4(&c2) || c2 < 0xDC00 || c2 > 0xDFFF) return fail("a lone surrogate in \\u");
                        c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                    }
                    utf8(o, c1);
                    break;
                }
                default: return fail("a bad escape in a string");
            }
        }
        if (p >= end) return fail("a string that doesn't end");
        p++;
        lua_pushlstring(L, o.data(), o.size());
        return true;
    }
    bool value(int depth) {
        if (depth > kJsonDepth) return fail("nested deeper than 64");
        if (!lua_checkstack(L, 4)) return fail("nested too deep");
        ws();
        if (p >= end) return fail("the text ends where a value should be");
        const char c = *p;
        if (c == '"') return p++, str();
        if (lit("true")) return lua_pushboolean(L, 1), true;
        if (lit("false")) return lua_pushboolean(L, 0), true;
        if (lit("null")) return lua_pushnil(L), true;
        if (c == '[') {
            p++;
            lua_newtable(L);
            ws();
            if (p < end && *p == ']') return p++, true;
            for (lua_Integer k = 1;; k++) {
                if (!value(depth + 1)) return false;
                lua_seti(L, -2, k);  // a null leaves a hole, as nil does in Lua
                ws();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == ']') return p++, true;
                return fail("a list that is not closed with ]");
            }
        }
        if (c == '{') {
            p++;
            lua_newtable(L);
            ws();
            if (p < end && *p == '}') return p++, true;
            for (;;) {
                ws();
                if (p >= end || *p != '"') return fail("an object key that is not a string");
                p++;
                if (!str()) return false;
                ws();
                if (p >= end || *p != ':') return fail("a key without a : after it");
                p++;
                if (!value(depth + 1)) return false;
                lua_rawset(L, -3);
                ws();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == '}') return p++, true;
                return fail("an object that is not closed with }");
            }
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            const char* s = p;
            if (*p == '-') p++;
            while (p < end && ((*p >= '0' && *p <= '9') || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-')) p++;
            std::string num(s, p);
            if (lua_stringtonumber(L, num.c_str()) != num.size() + 1) return fail("a bad number");
            return true;
        }
        return fail("not JSON");
    }
};

// Decodes JSON TEXT and pushes the value; false with WHY (nothing pushed) when it isn't JSON.
bool jsonDecode(lua_State* L, const char* text, size_t n, std::string* why) {
    const int top = lua_gettop(L);
    JsonReader r{L, text, text + n, {}};
    bool ok = r.value(0);
    if (ok) {
        r.ws();
        if (r.p != r.end) ok = r.fail("more text after the value");
    }
    if (!ok) {
        lua_settop(L, top);
        *why = r.why + " (at byte " + std::to_string(r.p - text) + ")";
    }
    return ok;
}

int vhJsonEncode(lua_State* L) {
    luaL_checkany(L, 1);
    std::string out, why;
    if (!jsonEncode(L, 1, out, 0, &why)) return luaL_error(L, "vh.json.encode: %s", why.c_str());
    lua_pushlstring(L, out.data(), out.size());
    return 1;
}
int vhJsonDecode(lua_State* L) {
    size_t n;
    const char* s = luaL_checklstring(L, 1, &n);
    std::string why;
    if (!jsonDecode(L, s, n, &why)) return lua_pushnil(L), lua_pushstring(L, why.c_str()), 2;
    return 1;
}

constexpr size_t kMaxKey = 256;

// Pushes the mod's store table, reading store.json the first time. A file that isn't a JSON object is kept as
// store.json.bad and the store starts empty: a broken file never stops the mod.
void pushStore(lua_State* L) {
    Mod& m = modOf(L);
    if (m.store == -2) {
        const int top = lua_gettop(L);
        const std::wstring path = m.dir + L"\\store.json";
        std::string text, why;
        bool ok = false;
        if (readAll(path, &text)) {
            if (jsonDecode(L, text.data(), text.size(), &why)) {
                if (lua_istable(L, -1)) ok = true;
                else why = "not a JSON object";
            }
            if (!ok) {
                MoveFileExW(path.c_str(), (path + L".bad").c_str(), MOVEFILE_REPLACE_EXISTING);
                m.host->game().log("Lua " + m.folder + ": store.json could not be read (" + why +
                                   "): kept as store.json.bad, the store starts empty");
            }
        }
        if (!ok) lua_settop(L, top), lua_newtable(L);
        m.store = luaL_ref(L, LUA_REGISTRYINDEX);
    }
    lua_rawgeti(L, LUA_REGISTRYINDEX, m.store);
}
const char* storeKey(lua_State* L) {
    size_t n;
    const char* k = luaL_checklstring(L, 1, &n);
    if (n == 0 || n > kMaxKey) luaL_error(L, "a store key is a string of 1 to %d bytes", static_cast<int>(kMaxKey));
    return k;
}
int saveStore(lua_State* L) {  // the store table on top
    Mod& m = modOf(L);
    std::string json, why;
    if (!jsonEncode(L, -1, json, 0, &why)) return luaL_error(L, "vh.store.set: %s", why.c_str());
    if (json.size() > kMaxFile) return luaL_error(L, "vh.store: the store would be %d bytes, over 4 MB", static_cast<int>(json.size()));
    if (json == "[]") json = "{}";  // an empty store is an object
    if (!writeAll(m.dir + L"\\store.json", json)) return luaL_error(L, "vh.store: could not write store.json");
    return 0;
}
int storeGet(lua_State* L) {
    const char* k = storeKey(L);
    lua_settop(L, 2);  // the default, or nil, at 2 before the store goes on top
    pushStore(L);
    lua_getfield(L, -1, k);
    if (lua_isnil(L, -1)) lua_pushvalue(L, 2);
    return 1;
}
int storeSet(lua_State* L) {
    const char* k = storeKey(L);
    luaL_checkany(L, 2);
    std::string json, why;
    if (!jsonEncode(L, 2, json, 0, &why)) return luaL_error(L, "vh.store.set: %s", why.c_str());
    pushStore(L);
    jsonDecode(L, json.data(), json.size(), &why);  // a copy: a table changed later does not change the store
    lua_setfield(L, -2, k);
    return saveStore(L);
}
int storeDelete(lua_State* L) {
    const char* k = storeKey(L);
    pushStore(L);
    lua_pushnil(L);
    lua_setfield(L, -2, k);
    return saveStore(L);
}
int storeKeys(lua_State* L) {
    pushStore(L);
    std::vector<std::string> keys;
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        lua_pop(L, 1);
        if (lua_type(L, -1) == LUA_TSTRING) keys.push_back(lua_tostring(L, -1));
    }
    std::sort(keys.begin(), keys.end());
    lua_createtable(L, static_cast<int>(keys.size()), 0);
    for (size_t i = 0; i < keys.size(); i++) lua_pushstring(L, keys[i].c_str()), lua_seti(L, -2, static_cast<lua_Integer>(i + 1));
    return 1;
}
int storeClear(lua_State* L) {
    Mod& m = modOf(L);
    pushStore(L);
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_rawseti(L, LUA_REGISTRYINDEX, m.store);
    return saveStore(L);
}

uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        h += static_cast<uint8_t>(tolower(static_cast<unsigned char>(*s)));
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
int vhJoaat(lua_State* L) { return lua_pushinteger(L, joaat(luaL_checkstring(L, 1))), 1; }

constexpr size_t kMaxEventSubs = 256, kMaxPayload = 32 * 1024;

bool eventName(const char* s) {
    if (strcmp(s, "*") == 0) return true;
    size_t n = 0;
    for (; s[n]; n++) {
        const char c = s[n];
        if (n >= 128 || !(isalnum(static_cast<unsigned char>(c)) || c == '_' || c == ':' || c == '.' || c == '-')) return false;
    }
    return n > 0;
}
int vhOn(lua_State* L) {
    Mod& m = modOf(L);
    const char* name = luaL_checkstring(L, 1);
    if (!eventName(name)) return luaL_error(L, "\"%s\" is not an event name (1 to 128 letters, digits, _ : . -, or *)", name);
    if (m.eventSubs.size() >= kMaxEventSubs) return luaL_error(L, "a mod has at most %d event handlers", static_cast<int>(kMaxEventSubs));
    const int fn = ref(L, 2);
    const int id = m.nextTimer++;
    m.eventSubs.push_back({id, name, fn});
    lua_pushinteger(L, id);
    return 1;
}
int vhOff(lua_State* L) {
    Mod& m = modOf(L);
    const lua_Integer id = luaL_checkinteger(L, 1);
    for (auto it = m.eventSubs.begin(); it != m.eventSubs.end(); ++it)
        if (it->id == id) {
            luaL_unref(L, LUA_REGISTRYINDEX, it->fn);
            m.eventSubs.erase(it);
            lua_pushboolean(L, 1);
            return 1;
        }
    lua_pushboolean(L, 0);
    return 1;
}
int vhEmit(lua_State* L) {  // VINCO: to the Lua mods of this menu (there is no plugin bus here)
    const char* name = luaL_checkstring(L, 1);
    if (!eventName(name) || strcmp(name, "*") == 0)
        return luaL_error(L, "\"%s\" is not an event name (1 to 128 letters, digits, _ : . -)", name);
    std::string json, why;
    if (lua_isnone(L, 2)) json = "null";
    else if (!jsonEncode(L, 2, json, 0, &why)) return luaL_error(L, "vh.emit: %s", why.c_str());
    if (json.size() > kMaxPayload) return luaL_error(L, "vh.emit: the payload is %d bytes as JSON, over 32 KiB", static_cast<int>(json.size()));
    modOf(L).host->event(name, json);
    lua_pushboolean(L, 1);
    return 1;
}

uint32_t markerStyle(lua_State* L, int i) {
    if (lua_isnoneornil(L, i)) return 0x85C4987Bu;  // BLIP_STYLE_WAYPOINT
    if (lua_isinteger(L, i)) return static_cast<uint32_t>(lua_tointeger(L, i));
    static const struct { const char* name; uint32_t style; } kStyles[] = {
        {"waypoint", 0x85C4987Bu}, {"friendly", 0xFAAB68A9u}, {"objective", 0x1857A152u}, {"safehouse", 0xFA79D23Fu}};
    const char* s = luaL_checkstring(L, i);
    for (auto& k : kStyles)
        if (!strcmp(s, k.name)) return k.style;
    luaL_error(L, "marker style \"%s\": waypoint, friendly, objective, safehouse, or a style hash", s);
    return 0;
}
int keepMarker(lua_State* L, int id) {
    if (!id) return lua_pushnil(L), 1;
    modOf(L).markers.push_back(id);
    return lua_pushinteger(L, id), 1;
}
int vhMarkerAdd(lua_State* L) { return keepMarker(L, gameOf(L).markerAdd(checkVector(L, 1), markerStyle(L, 2), Entity{})); }
int vhMarkerAddFor(lua_State* L) {
    const Entity e = checkEntity(L, 1);
    return keepMarker(L, gameOf(L).markerAdd(Vector3{}, markerStyle(L, 2), e));
}
int vhMarkerMove(lua_State* L) {
    return lua_pushboolean(L, gameOf(L).markerMove(static_cast<int>(luaL_checkinteger(L, 1)), checkVector(L, 2))), 1;
}
int vhMarkerRemove(lua_State* L) {
    const int id = static_cast<int>(luaL_checkinteger(L, 1));
    auto& mine = modOf(L).markers;
    if (std::find(mine.begin(), mine.end(), id) == mine.end()) return lua_pushboolean(L, 0), 1;  // only its own
    mine.erase(std::remove(mine.begin(), mine.end(), id), mine.end());
    return lua_pushboolean(L, gameOf(L).markerRemove(id)), 1;
}
bool ownMarker(lua_State* L, int id) {
    auto& mine = modOf(L).markers;
    return std::find(mine.begin(), mine.end(), id) != mine.end();
}
// ViceHook 0.18.0's marker look (MIT, its menu/luahost.cpp): the same names and colours, our own game calls.
int vhMarkerSprite(lua_State* L) {  // a sprite hash, or its name ("BLIP_..."), hashed
    const int id = static_cast<int>(luaL_checkinteger(L, 1));
    const uint32_t sprite = lua_isinteger(L, 2) ? static_cast<uint32_t>(lua_tointeger(L, 2)) : joaat(luaL_checkstring(L, 2));
    return lua_pushboolean(L, ownMarker(L, id) && gameOf(L).markerSprite(id, sprite)), 1;
}
int vhMarkerColour(lua_State* L) {  // a colour by name, any blip modifier hash, or nil/0 for the style's own
    static const struct { const char* name; uint32_t mod; } kColours[] = {
        {"red", 0x4A03AC42u},  {"green", 0x0493C56Cu},  {"light_blue", 0xBAA4FFB4u}, {"yellow", 0x020EAFA0u},
        {"gold", 0x1AD05544u}, {"orange", 0x5496DDC0u}, {"purple", 0x3B249995u},     {"pink", 0x550E9B04u},
        {"white", 0x3E772F40u}, {"grey", 0x4BDC0561u}};
    const int id = static_cast<int>(luaL_checkinteger(L, 1));
    uint32_t colour = 0;
    if (lua_isinteger(L, 2)) colour = static_cast<uint32_t>(lua_tointeger(L, 2));
    else if (!lua_isnoneornil(L, 2)) {
        const char* s = luaL_checkstring(L, 2);
        bool found = false;
        for (auto& k : kColours)
            if (!strcmp(s, k.name)) colour = k.mod, found = true;
        if (!found)
            return luaL_error(L, "marker colour \"%s\": red, green, light_blue, yellow, gold, orange, purple, pink, white, "
                                 "grey, a blip modifier hash, or nil", s);
    }
    return lua_pushboolean(L, ownMarker(L, id) && gameOf(L).markerColour(id, colour)), 1;
}
int vhMarkerScale(lua_State* L) {
    const int id = static_cast<int>(luaL_checkinteger(L, 1));
    const float scale = static_cast<float>(luaL_checknumber(L, 2));
    return lua_pushboolean(L, ownMarker(L, id) && scale > 0.f && scale <= 10.f && gameOf(L).markerScale(id, scale)), 1;
}
int vhMarkerName(lua_State* L) {
    const int id = static_cast<int>(luaL_checkinteger(L, 1));
    const uint32_t label = lua_isinteger(L, 2) ? static_cast<uint32_t>(lua_tointeger(L, 2)) : joaat(luaL_checkstring(L, 2));
    auto& mine = modOf(L).markers;
    if (std::find(mine.begin(), mine.end(), id) == mine.end()) return lua_pushboolean(L, 0), 1;
    return lua_pushboolean(L, gameOf(L).markerName(id, label)), 1;
}
int vhHas(lua_State* L) {  // vh.has("store.keys"): that function or table is there
    const std::string path = luaL_checkstring(L, 1);
    lua_getglobal(L, "vh");
    for (size_t at = 0;;) {
        if (!lua_istable(L, -1)) return lua_pushboolean(L, 0), 1;
        const size_t dot = path.find('.', at);
        const std::string part = path.substr(at, dot == std::string::npos ? std::string::npos : dot - at);
        if (part.empty()) return lua_pushboolean(L, 0), 1;
        lua_getfield(L, -1, part.c_str());
        if (dot == std::string::npos) return lua_pushboolean(L, !lua_isnil(L, -1)), 1;
        at = dot + 1;
    }
}
// VINCO 0.4.2: money and a dark screen for mods (sleep, jobs, rewards). vh.cash_add pays in like a mission reward:
// the game's own inventory pay-in, at most $5,000 a call and never past the $20,000 wallet. Returns ok, message.
int vhCash(lua_State* L) {
    const int64_t c = gameOf(L).cash();
    if (c < 0) return lua_pushnil(L), 1;
    return lua_pushinteger(L, c), 1;
}
int vhCashAdd(lua_State* L) {
    const lua_Integer amount = luaL_checkinteger(L, 1);
    if (amount < 1 || amount > 5000) return luaL_argerror(L, 1, "1 to 5000");
    std::string why;
    const bool ok = gameOf(L).cashAdd(amount, &why);
    lua_pushboolean(L, ok);
    lua_pushstring(L, why.c_str());
    return 2;
}
int vhCashTake(lua_State* L) {  // vh.cash_take(amount 1..20000) -> ok, message: a price paid from the wallet
    const lua_Integer amount = luaL_checkinteger(L, 1);
    if (amount < 1 || amount > 20000) return luaL_argerror(L, 1, "1 to 20000");
    std::string why;
    const bool ok = gameOf(L).cashTake(amount, &why);
    lua_pushboolean(L, ok);
    lua_pushstring(L, why.c_str());
    return 2;
}
// vh.hud (ViceHook 0.14+'s names): the game's own hint box, tip and toast. Texts 1 to 255 bytes; seconds above 0, up to 60.
std::string hudText(lua_State* L, int at) {
    size_t n = 0;
    const char* s = luaL_checklstring(L, at, &n);
    if (n < 1 || n > 255) luaL_argerror(L, at, "a text of 1 to 255 bytes");
    return std::string(s, n);
}
float hudSeconds(lua_State* L, int at, double fallback) {
    const double s = luaL_optnumber(L, at, fallback);
    if (!(s > 0) || s > 60) luaL_argerror(L, at, "seconds above 0, up to 60");
    return static_cast<float>(s);
}
int hudPush(lua_State* L, int id) { return id > 0 ? (lua_pushinteger(L, id), 1) : (lua_pushnil(L), 1); }
int vhHudHint(lua_State* L) {  // vh.hud.hint(body [, title [, seconds]])
    const std::string body = hudText(L, 1);
    const std::string title = lua_isnoneornil(L, 2) ? std::string() : hudText(L, 2);
    return hudPush(L, gameOf(L).hudHint(title, body, hudSeconds(L, 3, 8.0)));
}
int vhHudTip(lua_State* L) { return hudPush(L, gameOf(L).hudNotice(4, hudText(L, 1), hudSeconds(L, 2, 7.5))); }
int vhHudToast(lua_State* L) { return hudPush(L, gameOf(L).hudNotice(11, hudText(L, 1), hudSeconds(L, 2, 5.0))); }
int vhHudClear(lua_State* L) { return gameOf(L).hudClear(static_cast<int>(luaL_checkinteger(L, 1))), 0; }
// vh.guide([steps [, title]]): plays the steps (a table of strings), or the mod's guide.txt, in the hint box.
int vhGuide(lua_State* L) {
    Mod& m = modOf(L);
    std::string title = luaL_optstring(L, 2, m.name.c_str());
    std::vector<std::string> steps;
    if (lua_istable(L, 1)) {
        const lua_Integer n = luaL_len(L, 1);
        for (lua_Integer i = 1; i <= n && i <= 40; ++i) {
            lua_geti(L, 1, i);
            if (lua_isstring(L, -1)) steps.emplace_back(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    } else {
        std::ifstream in(std::filesystem::path(m.dir) / L"guide.txt", std::ios::binary);
        std::string line;
        while (in && std::getline(in, line) && steps.size() < 40) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);
            if (line.empty() || line[0] == '#') continue;
            if (line.rfind("title:", 0) == 0) {
                const size_t at = line.find_first_not_of(' ', 6);
                if (at != std::string::npos) title = line.substr(at);
                continue;
            }
            steps.push_back(line);
        }
    }
    return lua_pushboolean(L, gameOf(L).guide(title, steps)), 1;
}
int vhDim(lua_State* L) {  // vh.dim(alpha 0..1 [, ms 0..10000 [, caption]])
    const double a = luaL_checknumber(L, 1);
    const lua_Integer ms = luaL_optinteger(L, 2, 500);
    const char* caption = luaL_optstring(L, 3, "");
    gameOf(L).dim(static_cast<float>(std::clamp(a, 0.0, 1.0)), static_cast<uint32_t>(std::clamp<lua_Integer>(ms, 0, 10000)),
                  std::string(caption).substr(0, 120));
    return 0;
}

int vhKeyDown(lua_State* L) {  // ViceHook 0.12's vh.key_down(name) (MIT): the key is held now
    const char* key = luaL_checkstring(L, 1);
    const int vk = vm::vkFromName(key);
    if (!vk) return luaL_error(L, "unknown key \"%s\" (names as in ViceMenu.ini: F7, NUMPAD5, K, ...)", key);
    return lua_pushboolean(L, gameOf(L).keyDown(vk)), 1;
}

int vhUnits(lua_State* L) {  // VINCO 2026-12-20: the units the menu shows (Widget units, by default like the game)
    return lua_pushstring(L, gameOf(L).imperialUnits() ? "imperial" : "metric"), 1;
}

int vhSpeedometerCruise(lua_State* L) {  // VINCO 2026-12-19: the speedometer's cruise control owns NUM 9 / NUM + / NUM -
    return lua_pushboolean(L, gameOf(L).speedometerCruise()), 1;
}

// VINCO 2026-12-20 (route arrows): the GPS route ahead, a world point on the screen, and shapes for this frame.
int vhGpsRoute(lua_State* L) {  // vh.gps_route([ahead = 120 [, step = 8]]) -> {{x, y, z, h, d, turn}, ...} or nil
    const float ahead = static_cast<float>(luaL_optnumber(L, 1, 120.0)), step = static_cast<float>(luaL_optnumber(L, 2, 8.0));
    std::vector<RoutePoint> pts;
    if (!(ahead > 0.f) || !(step >= 1.f) || !gameOf(L).gpsRoute(std::min(ahead, 500.f), step, &pts) || pts.empty())
        return lua_pushnil(L), 1;
    lua_createtable(L, static_cast<int>(pts.size()), 0);
    for (size_t i = 0; i < pts.size(); i++) {
        const RoutePoint& p = pts[i];
        lua_createtable(L, 0, 6);
        lua_pushnumber(L, p.x), lua_setfield(L, -2, "x");
        lua_pushnumber(L, p.y), lua_setfield(L, -2, "y");
        lua_pushnumber(L, p.z), lua_setfield(L, -2, "z");
        lua_pushnumber(L, p.heading), lua_setfield(L, -2, "h");
        lua_pushnumber(L, p.dist), lua_setfield(L, -2, "d");
        if (p.turn >= 0) lua_pushinteger(L, p.turn), lua_setfield(L, -2, "turn");
        lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    }
    return 1;
}
int vhAimedEntity(lua_State* L) {  // vh.aimed_entity([within_ms = 0]) -> entity or nil (2026-12-20)
    const lua_Integer within = luaL_optinteger(L, 1, 0);
    Entity e{};
    if (within < 0 || within > 60000) return luaL_error(L, "aimed_entity: within_ms must be 0 to 60000");
    if (!gameOf(L).aimedEntity(static_cast<uint32_t>(within), &e)) return lua_pushnil(L), 1;
    pushEntity(L, e);
    return 1;
}
int vhNearbyPeople(lua_State* L) {  // vh.nearby_people([radius = 60 [, max = 24]]) -> {entity, ...} (2026-12-20)
    const double radius = luaL_optnumber(L, 1, 60.0);
    const lua_Integer max = luaL_optinteger(L, 2, 24);
    if (!(radius > 0.0) || radius > 120.0) return luaL_error(L, "nearby_people: radius must be above 0, up to 120 m");
    if (max < 1 || max > 48) return luaL_error(L, "nearby_people: max must be 1 to 48");
    std::vector<Entity> found;
    gameOf(L).nearbyPeople(static_cast<float>(radius), static_cast<int>(max), &found);
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (size_t i = 0; i < found.size(); i++) pushEntity(L, found[i]), lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    return 1;
}
int vhNearbyVehicles(lua_State* L) {  // vh.nearby_vehicles([radius = 60 [, max = 16]]) -> {entity, ...} (2026-12-20)
    const double radius = luaL_optnumber(L, 1, 60.0);
    const lua_Integer max = luaL_optinteger(L, 2, 16);
    if (!(radius > 0.0) || radius > 120.0) return luaL_error(L, "nearby_vehicles: radius must be above 0, up to 120 m");
    if (max < 1 || max > 32) return luaL_error(L, "nearby_vehicles: max must be 1 to 32");
    std::vector<Entity> found;
    gameOf(L).nearbyVehicles(static_cast<float>(radius), static_cast<int>(max), &found);
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (size_t i = 0; i < found.size(); i++) pushEntity(L, found[i]), lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    return 1;
}
int vhThrow(lua_State* L) {  // vh.throw(entity, vx, vy, vz) -> ok (2026-12-20; needs "permissions = natives")
    const Entity e = checkEntity(L, 1);
    Vector3 v{};
    v.x = static_cast<float>(luaL_checknumber(L, 2)), v.y = static_cast<float>(luaL_checknumber(L, 3)), v.z = static_cast<float>(luaL_checknumber(L, 4));
    const float speed = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!(speed <= 80.f)) return luaL_error(L, "throw: at most 80 m/s");
    lua_pushboolean(L, gameOf(L).throwEntity(e, v));
    return 1;
}
// vh.row(tab, row [, value]) -> ok, state or nil, why (2026-12-20; needs "permissions = menu"). value: true/false for a
// switch, a number from 1 for a choice; without it a switch flips, a button runs, a choice moves on. vh.row_state reads.
int rowCall(lua_State* L, bool readOnly) {
    const std::string tab = luaL_checkstring(L, 1), row = luaL_checkstring(L, 2);
    int mode = readOnly ? 2 : 0, value = 0;
    if (!readOnly && !lua_isnoneornil(L, 3)) {
        mode = 1;
        if (lua_isboolean(L, 3)) value = lua_toboolean(L, 3) ? 1 : 0;
        else value = static_cast<int>(luaL_checkinteger(L, 3)) - 1;
    }
    int state = -1;
    std::string why;
    if (!gameOf(L).runRow(tab, row, mode, value, &state, &why)) return lua_pushnil(L), lua_pushstring(L, why.c_str()), 2;
    lua_pushboolean(L, 1);
    if (state < 0) lua_pushnil(L);
    else if (state <= 1 && why == "switch") lua_pushboolean(L, state == 1);
    else lua_pushinteger(L, state + 1);
    return 2;
}
int vhRow(lua_State* L) { return rowCall(L, false); }
int vhRowState(lua_State* L) { return rowCall(L, true); }
int vhWorldToScreen(lua_State* L) {  // vh.world_to_screen(x, y, z) -> sx, sy (0..1) or nil
    Vector3 p{};
    p.x = static_cast<float>(luaL_checknumber(L, 1)), p.y = static_cast<float>(luaL_checknumber(L, 2)), p.z = static_cast<float>(luaL_checknumber(L, 3));
    float sx = 0.f, sy = 0.f;
    if (!gameOf(L).worldToScreen(p, &sx, &sy)) return lua_pushnil(L), 1;
    lua_pushnumber(L, sx), lua_pushnumber(L, sy);
    return 2;
}
int vhDrawArrow(lua_State* L) {  // vh.draw_arrow(x, y, size, angle [, opacity = 1])
    gameOf(L).drawArrow(static_cast<float>(luaL_checknumber(L, 1)), static_cast<float>(luaL_checknumber(L, 2)),
                        static_cast<float>(luaL_checknumber(L, 3)), static_cast<float>(luaL_checknumber(L, 4)),
                        static_cast<float>(luaL_optnumber(L, 5, 1.0)));
    return 0;
}
// vh.draw_arrow3d(x, y, z, heading [, {size, opacity, pitch, turn, style = "chevron" | "arrow", hover, light}])
int vhDrawArrow3d(lua_State* L) {
    Arrow3d a;
    a.x = static_cast<float>(luaL_checknumber(L, 1)), a.y = static_cast<float>(luaL_checknumber(L, 2));
    a.z = static_cast<float>(luaL_checknumber(L, 3)), a.heading = static_cast<float>(luaL_checknumber(L, 4));
    if (lua_istable(L, 5)) {
        auto num = [L](const char* k, float d) {
            lua_getfield(L, 5, k);
            const float v = lua_isnumber(L, -1) ? static_cast<float>(lua_tonumber(L, -1)) : d;
            lua_pop(L, 1);
            return v;
        };
        auto flag = [L](const char* k) {
            lua_getfield(L, 5, k);
            const bool v = lua_toboolean(L, -1) != 0;
            lua_pop(L, 1);
            return v;
        };
        a.size = num("size", 1.f), a.opacity = num("opacity", 1.f), a.pitch = num("pitch", 0.f), a.height = num("height", 1.f);
        a.lead = static_cast<int>(std::clamp(num("lead", 0.f), 0.f, 2.f));
        lua_getfield(L, 5, "color");
        if (lua_isstring(L, -1)) {
            static const char* const kColors[] = {"mint", "blue", "amber", "pink", "white"};
            const std::string c = lua_tostring(L, -1);
            for (int i = 0; i < 5; ++i)
                if (c == kColors[i]) a.color = i;
        }
        lua_pop(L, 1);
        a.turn = flag("turn"), a.hover = flag("hover"), a.light = flag("light");
        lua_getfield(L, 5, "style");
        a.style = lua_isstring(L, -1) && std::string(lua_tostring(L, -1)) == "arrow" ? 1 : 0;
        lua_pop(L, 1);
    }
    gameOf(L).drawArrow3d(a);
    return 0;
}
int vhDrawRect(lua_State* L) {  // vh.draw_rect(x, y, w, h, rgba)
    gameOf(L).drawRect(static_cast<float>(luaL_checknumber(L, 1)), static_cast<float>(luaL_checknumber(L, 2)),
                       static_cast<float>(luaL_checknumber(L, 3)), static_cast<float>(luaL_checknumber(L, 4)),
                       static_cast<uint32_t>(luaL_checkinteger(L, 5)));
    return 0;
}
int vhDrawText(lua_State* L) {  // vh.draw_text(text, x, y, size, rgba [, align = 0 left, 1 centre, 2 right])
    gameOf(L).drawText(luaL_checkstring(L, 1), static_cast<float>(luaL_checknumber(L, 2)), static_cast<float>(luaL_checknumber(L, 3)),
                       static_cast<float>(luaL_checknumber(L, 4)), static_cast<uint32_t>(luaL_checkinteger(L, 5)),
                       static_cast<int>(luaL_optinteger(L, 6, 0)));
    return 0;
}

int vhGiveWeapon(lua_State* L) {
    const Entity ped = checkEntity(L, 1);
    const uint32_t w = lua_isinteger(L, 2) ? static_cast<uint32_t>(lua_tointeger(L, 2)) : joaat(luaL_checkstring(L, 2));
    lua_pushboolean(L, gameOf(L).giveWeapon(ped, w));
    return 1;
}

// ---- the state ----------------------------------------------------------------------------------------------

void* alloc(void* ud, void* p, size_t old, size_t now) {
    Mod& m = *static_cast<Mod*>(ud);
    if (!p) old = 0;
    if (now == 0) {
        free(p);
        m.mem -= old;
        return nullptr;
    }
    if (now > old && m.mem + (now - old) > kMaxMem) return nullptr;  // Lua's "not enough memory" error
    void* q = realloc(p, now);
    if (q) m.mem = m.mem - old + now;
    return q;
}

void countHook(lua_State* L, lua_Debug*) {
    Mod& m = modOf(L);
    if ((m.budget -= kHookEvery) < 0) luaL_error(L, "ran too long (an endless loop?)");
}

int traceback(lua_State* L) {
    const char* msg = lua_tostring(L, 1);
    luaL_traceback(L, L, msg ? msg : luaL_tolstring(L, 1, nullptr), 1);
    return 1;
}

// Only text chunks: Lua bytecode can break out of the sandbox.
const char* kSandbox = R"(
local load, select = load, select
_G.load = function(chunk, name, mode, ...)
  if select('#', ...) > 0 then return load(chunk, name, 't', ...) end
  return load(chunk, name, 't')
end
_G.dofile, _G.loadfile = nil, nil
local os = os
_G.os = {time = os.time, clock = os.clock, date = os.date, difftime = os.difftime}
_G.print = function(...) local t = table.pack(...) for i = 1, t.n do t[i] = tostring(t[i]) end vh.log(table.concat(t, '\t')) end
)";

void openApi(lua_State* L, Mod& m) {
    static const luaL_Reg libs[] = {{LUA_GNAME, luaopen_base}, {LUA_COLIBNAME, luaopen_coroutine},
                                    {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string},
                                    {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8},
                                    {LUA_OSLIBNAME, luaopen_os}};
    for (auto& l : libs) {
        luaL_requiref(L, l.name, l.func, 1);
        lua_pop(L, 1);
    }
    luaL_newmetatable(L, kEntity);
    lua_pushcfunction(L, entityEq), lua_setfield(L, -2, "__eq");
    lua_pushcfunction(L, entityText), lua_setfield(L, -2, "__tostring");
    lua_pop(L, 1);
    static const luaL_Reg page[] = {{"action", pageAction}, {"toggle", pageToggle}, {"choice", pageChoice},
                                    {"section", pageSection}, {"slider", pageSlider},
                                    {"link", pageLink},     {"info", pageInfo},     {"clear", pageClear},
                                    {"title", pageTitle},   {"open", pageOpen},     {nullptr, nullptr}};
    luaL_newmetatable(L, kPage);
    luaL_newlib(L, page);
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);
    static const luaL_Reg vh[] = {
        {"native", vhNative},         {"page", vhPage},           {"back", vhBack},
        {"ask_text", vhAskText},      {"hotkey", vhHotkey},       {"on_frame", vhOnFrame},
        {"notify", vhNotify},         {"log", vhLog},             {"ticks", vhTicks},
        {"version", vhVersion},       {"read_file", vhReadFile},  {"write_file", vhWriteFile},
        {"spawn_vehicle", vhSpawnVehicle}, {"spawn_ped", vhSpawnPed}, {"spawn_object", vhSpawnObject},
        {"model_key", vhModelKey},    {"model_name", vhModelName}, {"find_model", vhFindModel},
        {"vehicle_parts", vhVehicleParts}, {"add_part", vhAddPart}, {"remove_part", vhRemovePart},
        {"session", vhSession},
        // VINCO: ViceHook 0.12-0.16's timers, events, hashes, markers and weapons (MIT)
        {"after", vhAfter},           {"every", vhEvery},         {"cancel", vhCancel},
        {"cancel_all", vhCancelAll},  {"wait", vhWait},           {"game_time", vhGameTime},
        {"on", vhOn},                 {"off", vhOff},             {"emit", vhEmit},
        {"joaat", vhJoaat},           {"give_weapon", vhGiveWeapon},
        {"marker_sprite", vhMarkerSprite}, {"marker_colour", vhMarkerColour}, {"marker_scale", vhMarkerScale},
        {"marker_add", vhMarkerAdd},  {"marker_add_for", vhMarkerAddFor},
        {"marker_move", vhMarkerMove}, {"marker_remove", vhMarkerRemove}, {"marker_name", vhMarkerName},
        {"has", vhHas},
        // VINCO 0.4.2
        {"cash", vhCash},             {"cash_add", vhCashAdd},    {"cash_take", vhCashTake},
        {"dim", vhDim},
        {"key_down", vhKeyDown},
        {"speedometer_cruise", vhSpeedometerCruise},
        {"units", vhUnits},
        {"guide", vhGuide},
        // VINCO 2026-12-20
        {"gps_route", vhGpsRoute},    {"world_to_screen", vhWorldToScreen},
        {"draw_arrow", vhDrawArrow},  {"draw_rect", vhDrawRect},  {"draw_text", vhDrawText},  {"draw_arrow3d", vhDrawArrow3d},
        {"aimed_entity", vhAimedEntity}, {"nearby_people", vhNearbyPeople}, {"nearby_vehicles", vhNearbyVehicles}, {"throw", vhThrow}, {"row", vhRow}, {"row_state", vhRowState},
        {nullptr, nullptr}};
    luaL_newlib(L, vh);
    // VINCO 0.8.5: permissions. Each function the manifest did not ask for is replaced by one that says what to add.
    if (m.permsDeclared)
        for (const Permission& p : permissions()) {
            if (m.may(p.name)) continue;
            for (const char* const* f = p.functions; *f; ++f) {
                lua_pushstring(L, *f);
                lua_pushstring(L, p.name);
                lua_pushcclosure(L, vhDenied, 2);
                lua_setfield(L, -2, *f);
            }
        }
    static const luaL_Reg json[] = {{"encode", vhJsonEncode}, {"decode", vhJsonDecode}, {nullptr, nullptr}};
    luaL_newlib(L, json);
    lua_setfield(L, -2, "json");
    static const luaL_Reg store[] = {{"get", storeGet}, {"set", storeSet}, {"delete", storeDelete}, {"keys", storeKeys},
                                     {"clear", storeClear}, {nullptr, nullptr}};
    luaL_newlib(L, store);
    lua_setfield(L, -2, "store");
    static const luaL_Reg hud[] = {{"hint", vhHudHint}, {"tip", vhHudTip}, {"toast", vhHudToast}, {"clear", vhHudClear}, {nullptr, nullptr}};
    luaL_newlib(L, hud);
    lua_setfield(L, -2, "hud");
    lua_createtable(L, 0, 4);
    lua_pushstring(L, m.folder.c_str()), lua_setfield(L, -2, "folder");
    lua_pushstring(L, m.name.c_str()), lua_setfield(L, -2, "name");
    lua_pushstring(L, m.version.c_str()), lua_setfield(L, -2, "version");
    lua_pushstring(L, m.author.c_str()), lua_setfield(L, -2, "author");
    lua_setfield(L, -2, "mod");
    lua_setglobal(L, "vh");
    if (luaL_dostring(L, kSandbox) != LUA_OK) lua_pop(L, 1);  // our own text: it runs
}

std::string trim(std::string s) {
    s.erase(0, s.find_first_not_of(" \t\r\n"));
    s.erase(s.find_last_not_of(" \t\r\n") + 1);
    return s;
}

}  // namespace

const std::vector<Permission>& permissions() {
    static const char* const natives[] = {"native", "throw", nullptr};
    static const char* const spawn[] = {"spawn_vehicle", "spawn_ped", "spawn_object", "give_weapon", "add_part", "remove_part", nullptr};
    static const char* const cash[] = {"cash_add", "cash_take", nullptr};
    static const char* const files[] = {"read_file", "write_file", nullptr};
    static const char* const menu[] = {"row", nullptr};
    static const std::vector<Permission> list = {
        {"natives", "calls any game function (vh.native)", natives},
        {"spawn", "spawns vehicles, people, objects and weapons, changes vehicle parts", spawn},
        {"cash", "pays money in or takes it from the wallet", cash},
        {"files", "reads and writes files in its own folder (vh.store always works)", files},
        {"menu", "switches and runs rows of the menu (vh.row; never risky or confirmed rows)", menu},
    };
    return list;
}

uint64_t fileStamp(const std::wstring& dir) {
    uint64_t sum = 0;
    for (const wchar_t* f : {L"\\main.lua", L"\\manifest.ini"}) {
        WIN32_FILE_ATTRIBUTE_DATA d{};
        if (!GetFileAttributesExW((dir + f).c_str(), GetFileExInfoStandard, &d)) continue;
        sum += (static_cast<uint64_t>(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime) + d.nFileSizeLow;
    }
    return sum;
}

uint32_t parseVersion(const std::string& s) {
    unsigned a, b, c;
    char tail;
    if (sscanf_s(s.c_str(), "%u.%u.%u%c", &a, &b, &c, &tail, 1u) != 3 || a > 255 || b > 255 || c > 255) return 0;
    return a << 16 | b << 8 | c;
}

Host::~Host() { close(false); }  // a DLL unload is off the script thread: no game calls

void Host::dropMarkers(Mod& m) {
    for (int id : m.markers) game_.markerRemove(id);
    m.markers.clear();
}

void Host::close(bool live) {
    for (auto& m : mods_) {
        if (live) dropMarkers(*m);  // VINCO: a mod's map markers go with it
        m->on = false;
        if (m->L) lua_close(m->L);
    }
    mods_.clear();
    askMod_ = openMod_ = openPage_ = -1;
    askNew_ = back_ = false;
    eventQueue_.clear();
}

int Host::loadAll(const std::wstring& dir) {
    close();
    gen_++;
    dirty_ = true;
    std::vector<std::wstring> folders;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') folders.push_back(fd.cFileName);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(folders.begin(), folders.end());
    int running = 0;
    for (auto& f : folders) {
        if (GetFileAttributesW((dir + L"\\" + f + L"\\main.lua").c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        auto m = std::make_unique<Mod>();
        m->folder = m->name = narrow(f);
        m->dir = dir + L"\\" + f;
        m->host = this;
        mods_.push_back(std::move(m));
        running += load(*mods_.back());
        Mod& last = *mods_.back();
        if (last.switchedOff) last.error.clear();  // off by choice: not an error
        if (last.on) event("mod_loaded", "{\"mod\":\"" + last.folder + "\"}");  // folder names are plain
    }
    char line[96];
    snprintf(line, sizeof(line), "Lua mods: %d of %d running", running, static_cast<int>(mods_.size()));
    game_.log(line);
    return running;
}

bool Host::load(Mod& m) {
    std::string text;
    if (readAll(m.dir + L"\\manifest.ini", &text)) {
        size_t at = 0;
        while (at < text.size()) {
            size_t end = text.find('\n', at);
            std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
            at = end == std::string::npos ? text.size() : end + 1;
            size_t eq = line.find('=');
            if (eq == std::string::npos || line[0] == '#' || line[0] == ';') continue;
            std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
            if (k == "name" && !v.empty()) m.name = v;
            else if (k == "version") m.version = v;
            else if (k == "author") m.author = v;
            else if (k == "min_vicehook") m.minVersion = v;
            else if (k == "default") m.offByDefault = v == "off";  // VINCO: built-in mods ship switched off
            else if (k == "permissions") {  // VINCO 0.8.5: "natives, spawn" - unknown names are logged and left out
                m.permsDeclared = true;
                size_t from = 0;
                while (from <= v.size()) {
                    size_t comma = v.find(',', from);
                    std::string p = trim(v.substr(from, comma == std::string::npos ? std::string::npos : comma - from));
                    from = comma == std::string::npos ? v.size() + 1 : comma + 1;
                    if (p.empty() || p == "none") continue;
                    bool known = false;
                    for (const Permission& q : permissions()) known = known || p == q.name;
                    if (known) m.perms.push_back(p);
                    else game_.log("Lua mod " + m.folder + ": manifest asks for an unknown permission '" + p + "' (left out)");
                }
            }
        }
    }
    m.stamp = fileStamp(m.dir);
    if (!m.permsDeclared) game_.log("Lua mod " + m.folder + ": no permissions line in manifest.ini - it may use every vh function");
    // VINCO: the player's choice on the Lua mods page wins; without one, the manifest's default.
    auto chosen = choices_.find(m.folder);
    m.switchedOff = chosen != choices_.end() ? !chosen->second : m.offByDefault;
    if (m.switchedOff) {
        m.on = false;
        game_.log("Lua mod " + m.folder + " is switched off (Lua mods page)");
        return false;
    }
    if (!m.minVersion.empty() && parseVersion(m.minVersion) > game_.version()) {
        uint32_t v = game_.version();
        char have[16];
        snprintf(have, sizeof(have), "%u.%u.%u", v >> 16, (v >> 8) & 0xFF, v & 0xFF);
        fail(m, "needs ViceHook " + m.minVersion + " or newer (this is " + have + ")");
        return false;
    }
    if (!readAll(m.dir + L"\\main.lua", &text)) {
        fail(m, m.folder + "/main.lua: could not read it");
        return false;
    }
    m.L = lua_newstate(alloc, &m);
    if (!m.L) return fail(m, "no memory for Lua"), false;
    *static_cast<Mod**>(lua_getextraspace(m.L)) = &m;
    m.on = true;
    lua_sethook(m.L, countHook, LUA_MASKCOUNT, kHookEvery);
    m.budget = kBudget;
    openApi(m.L, m);
    std::string chunk = "@" + m.folder + "/main.lua";
    if (luaL_loadbufferx(m.L, text.data(), text.size(), chunk.c_str(), "t") != LUA_OK) {
        fail(m, lua_tostring(m.L, -1));
        lua_pop(m.L, 1);
        return false;
    }
    return run(m, 0);
}

bool Host::run(Mod& m, int nargs) {
    lua_State* L = m.L;
    int fn = lua_gettop(L) - nargs;
    lua_pushcfunction(L, traceback);
    lua_insert(L, fn);
    m.budget = kBudget;
    int st = lua_pcall(L, nargs, 0, fn);
    if (st != LUA_OK) {
        std::string why = lua_tostring(L, -1) ? lua_tostring(L, -1) : "error";
        lua_pop(L, 1);
        fail(m, why);
    }
    lua_remove(L, fn);
    return st == LUA_OK;
}

void Host::fail(Mod& m, const std::string& why) {
    m.on = false;
    m.error = why;
    m.note("ERROR: " + why);
    m.frameFns.clear();
    m.keys.clear();
    m.pages.clear();  // the Lua state stays until the next load: a callback may still be on its stack
    m.timers.clear(), m.waits.clear(), m.eventSubs.clear();
    dropMarkers(m);
    dirty_ = true;
    game_.log("Lua mod " + m.folder + " turned off: " + why);
    std::string first = why.substr(0, why.find('\n'));
    game_.notify("Lua mod " + m.name + " turned off: " + first);
}

bool Host::setOn(size_t i, bool on) {
    if (i >= mods_.size()) return false;
    Mod& old = *mods_[i];
    choices_[old.folder] = on;
    dropMarkers(old);
    if (askMod_ == static_cast<long>(i)) askMod_ = -1, askFn_ = LUA_NOREF, askNew_ = false;
    if (openMod_ == static_cast<long>(i)) openMod_ = openPage_ = -1;
    old.on = false;
    if (old.L) lua_close(old.L), old.L = nullptr;
    auto fresh = std::make_unique<Mod>();
    fresh->folder = fresh->name = old.folder;
    fresh->dir = old.dir;
    fresh->host = this;
    mods_[i] = std::move(fresh);
    gen_++;  // menu items built for the old state do nothing
    dirty_ = true;
    Mod& m = *mods_[i];
    const bool ok = load(m);
    if (m.switchedOff) m.error.clear();
    if (ok) event("mod_loaded", "{\"mod\":\"" + m.folder + "\"}");
    game_.log("Lua mod " + m.folder + (on ? (ok ? " switched on" : " switched on, but it failed: " + m.error) : " switched off"));
    return ok;
}

std::vector<size_t> Host::changed() {
    std::vector<size_t> out;
    for (size_t i = 0; i < mods_.size(); ++i) {
        Mod& m = *mods_[i];
        if (m.switchedOff) continue;
        const uint64_t now = fileStamp(m.dir);
        if (now != 0 && m.stamp != 0 && now != m.stamp) out.push_back(i);
        if (now != 0) m.stamp = now;
    }
    return out;
}

void Host::event(const std::string& name, const std::string& json) {
    if (eventQueue_.size() < 1024) eventQueue_.push_back({name, json});
}

bool Host::wantsEvent(const std::string& name) const {
    for (auto& mp : mods_)
        if (mp->on)
            for (auto& s : mp->eventSubs)
                if (s.name == "*" || s.name == name) return true;
    return false;
}

void Host::start(Mod& m, int fn) {
    lua_State* co = lua_newthread(m.L);
    const int r = luaL_ref(m.L, LUA_REGISTRYINDEX);  // keeps the thread while it waits
    lua_rawgeti(co, LUA_REGISTRYINDEX, fn);
    m.threads.push_back(co);
    resume(m, co, r);
}

void Host::resume(Mod& m, lua_State* co, int r) {
    m.budget = kBudget;
    int results = 0;
    const int st = lua_resume(co, m.L, 0, &results);
    if (st == LUA_YIELD) {
        // Only vh.wait yields to the host: a mod's own coroutine.yield here is the same as vh.wait(0).
        const lua_Integer ms = results ? lua_tointeger(co, -1) : 0;
        lua_pop(co, results);
        m.waits.push_back({co, r, game_.ticks() + static_cast<uint64_t>(ms)});
        return;
    }
    m.threads.erase(std::remove(m.threads.begin(), m.threads.end(), co), m.threads.end());
    if (st != LUA_OK) {
        const char* msg = lua_tostring(co, -1);
        luaL_traceback(m.L, co, msg ? msg : "error", 0);
        std::string why = lua_tostring(m.L, -1);
        lua_pop(m.L, 1);
        luaL_unref(m.L, LUA_REGISTRYINDEX, r);
        return fail(m, why);
    }
    luaL_unref(m.L, LUA_REGISTRYINDEX, r);
}

void Host::frame() {
    // VINCO (ViceHook 0.16, MIT): events first, then due timers and finished waits, then the frame functions.
    std::vector<std::pair<std::string, std::string>> events;
    events.swap(eventQueue_);
    for (auto& ev : events)
        for (auto& mp : mods_) {
            Mod& m = *mp;
            for (auto s : std::vector<Mod::EventSub>(m.eventSubs)) {
                if (!m.on) break;
                if (s.name != "*" && s.name != ev.first) continue;
                lua_rawgeti(m.L, LUA_REGISTRYINDEX, s.fn);
                lua_pushstring(m.L, ev.first.c_str());
                std::string why;
                if (!jsonDecode(m.L, ev.second.data(), ev.second.size(), &why))
                    lua_pushlstring(m.L, ev.second.data(), ev.second.size());
                run(m, 2);
            }
        }
    const uint64_t now = game_.ticks();
    for (auto& mp : mods_) {
        Mod& m = *mp;
        if (!m.on) continue;
        std::vector<Mod::Timer> due;
        for (auto& t : m.timers)
            if (t.due <= now) due.push_back(t);
        for (auto& t : due) {
            if (!m.on) break;
            auto it = std::find_if(m.timers.begin(), m.timers.end(), [&](const Mod::Timer& x) { return x.id == t.id; });
            if (it == m.timers.end()) continue;  // cancelled by an earlier one
            const int fn = it->fn;
            if (it->every) it->due = std::max(it->due + it->every, now + 1);
            else m.timers.erase(it);
            start(m, fn);
            if (!t.every) luaL_unref(m.L, LUA_REGISTRYINDEX, fn);
        }
        std::vector<Mod::Wait> ready;
        for (auto it = m.waits.begin(); it != m.waits.end();)
            if (it->due <= now) ready.push_back(*it), it = m.waits.erase(it);
            else ++it;
        for (auto& w : ready) {
            if (!m.on) break;
            resume(m, w.co, w.ref);
        }
    }
    for (auto& mp : mods_) {
        Mod& m = *mp;
        std::vector<int> fns = m.frameFns;
        for (int f : fns) {
            if (!m.on) break;
            lua_rawgeti(m.L, LUA_REGISTRYINDEX, f);
            run(m, 0);
        }
    }
}

bool Host::bound(int vk) const {
    for (auto& m : mods_)
        for (auto& k : m->keys)
            if (k.first == vk) return true;
    return false;
}

bool Host::hotkey(int vk) {
    bool any = false;
    for (auto& mp : mods_) {
        Mod& m = *mp;
        for (auto k : std::vector<std::pair<int, int>>(m.keys)) {
            if (k.first != vk || !m.on) continue;
            lua_rawgeti(m.L, LUA_REGISTRYINDEX, k.second);
            run(m, 0);
            any = true;
        }
    }
    return any;
}

void Host::select(uint32_t gen, size_t mod, size_t page, size_t item) {
    if (gen != gen_ || mod >= mods_.size()) return;
    Mod& m = *mods_[mod];
    if (!m.on || page >= m.pages.size() || item >= m.pages[page].items.size()) return;
    const Item& it = m.pages[page].items[item];
    if (it.fn == LUA_NOREF) return;
    lua_rawgeti(m.L, LUA_REGISTRYINDEX, it.fn);
    int n = 0;
    if (it.kind == Item::TOGGLE) lua_pushboolean(m.L, *it.on), n = 1;
    if (it.kind == Item::CHOICE) lua_pushinteger(m.L, *it.value + 1), n = 1;
    if (it.kind == Item::SLIDER) {
        const double v = it.number();
        if (std::floor(v) == v && std::fabs(v) < 1e15) lua_pushinteger(m.L, static_cast<lua_Integer>(v));
        else lua_pushnumber(m.L, v);
        n = 1;
    }
    run(m, n);
}

void Host::requestOpen(Mod& m, size_t page) {
    for (size_t i = 0; i < mods_.size(); i++)
        if (mods_[i].get() == &m) openMod_ = static_cast<long>(i), openPage_ = static_cast<long>(page);
}

bool Host::takeOpen(size_t* mod, size_t* page) {
    if (openMod_ < 0) return false;
    *mod = openMod_, *page = openPage_;
    openMod_ = openPage_ = -1;
    return true;
}

void Host::requestAsk(Mod& m, const std::string& title, const std::string& start, int fn) {
    cancelAsk();
    for (size_t i = 0; i < mods_.size(); i++)
        if (mods_[i].get() == &m) askMod_ = static_cast<long>(i);
    askFn_ = fn, askTitle_ = title, askStart_ = start, askNew_ = true;
}

bool Host::takeAsk(std::string* title, std::string* start) {
    if (!askNew_) return false;
    askNew_ = false;
    *title = askTitle_, *start = askStart_;
    return true;
}

void Host::answer(const std::string& text) {
    if (askMod_ < 0 || askMod_ >= static_cast<long>(mods_.size())) return;
    Mod& m = *mods_[askMod_];
    int fn = askFn_;
    askMod_ = -1, askFn_ = LUA_NOREF;
    if (!m.on) return;
    lua_rawgeti(m.L, LUA_REGISTRYINDEX, fn);
    luaL_unref(m.L, LUA_REGISTRYINDEX, fn);
    lua_pushlstring(m.L, text.data(), text.size());
    run(m, 1);
}

void Host::cancelAsk() {
    if (askMod_ >= 0 && askMod_ < static_cast<long>(mods_.size()) && mods_[askMod_]->L)
        luaL_unref(mods_[askMod_]->L, LUA_REGISTRYINDEX, askFn_);
    askMod_ = -1, askFn_ = LUA_NOREF, askNew_ = false;
}

}  // namespace lh
