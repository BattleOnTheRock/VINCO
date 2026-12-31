// See foreign_scripts.h.
// old names on purpose, whole file: it names the loaders those mods were made for
#include "foreign_scripts.h"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <set>

#include "../font_widths.h"
#include "../foreign_files.h"
#include "../foreign_online.h"
#include "../luanatives.h"
#include "foreign_luau.h"

namespace lh::foreign {
namespace {

#include "foreign_layers.inc"

constexpr wchar_t kFolder[] = L"\\.foreign\\";
constexpr uint32_t kNewestKnown = 0x001200;  // ViceHook 0.18.0, the last one whose documentation we have read

bool endsWith(const std::wstring& s, const wchar_t* end) {
    const size_t n = wcslen(end);
    return s.size() > n && !_wcsicmp(s.c_str() + s.size() - n, end);
}
std::string fileName(const Mod& mod) { return toUtf8(mod.dir.substr(mod.dir.find_last_of(L'\\') + 1)); }
bool luau(const std::string& folder) { return endsWith(toWide(folder), L".luau"); }

// ---- the functions behind `host` ------------------------------------------------------------------------------------------------
const NativeRow* byId(uint64_t id) {
    const NativeRow* const end = std::end(kNativeRows);
    const NativeRow* const row = std::find_if(std::begin(kNativeRows), end, [id](const NativeRow& one) { return one.id == id; });
    return row != end ? row : nullptr;
}
// The name of a native in our list for its number, its number as text ("0x6471F11FF69D8A77") or its name.
int hostNativeName(lua_State* L) {
    const NativeRow* row = nullptr;
    if (lua_type(L, 1) == LUA_TNUMBER) {
        row = byId(static_cast<uint64_t>(luaL_checkinteger(L, 1)));
    } else {
        const char* const text = luaL_checkstring(L, 1);
        row = text[0] == '0' && (text[1] | 32) == 'x' ? byId(_strtoui64(text, nullptr, 16)) : nativeNamed(text);
    }
    if (!row) return luaL_error(L, "there is no native %s in VINCO's list", luaL_tolstring(L, 1, nullptr));
    return lua_pushstring(L, row->name), 1;
}
int hostOnline(lua_State* L) { return lua_pushboolean(L, lua_type(L, 1) == LUA_TSTRING && vhforeign::keptFromOnline(lua_tostring(L, 1))), 1; }
int hostNativeId(lua_State* L) {
    const NativeRow* const row = nativeNamed(luaL_checkstring(L, 1));
    if (!row) return lua_pushnil(L), 1;
    char text[24];
    snprintf(text, sizeof text, "0x%016llX", static_cast<unsigned long long>(row->id));
    return lua_pushstring(L, text), 1;
}

// A text of the game: up to 4096 letters, and nil for an address that cannot be read.
bool copyText(uint64_t address, char* out, size_t most, size_t* length) {
    __try {
        const char* const from = reinterpret_cast<const char*>(address);
        for (size_t i = 0; i < most; ++i)
            if (!(out[i] = from[i])) return *length = i, true;
        return *length = most, true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// A handle is 16 bytes in a text, and a text can hold any bytes: only those count that a native gave to some script. The older half is
// forgotten when there are too many; one that is still used moves up.
constexpr size_t kHandlesMost = 16384;
using HandleBytes = std::pair<uint64_t, uint64_t>;
struct { std::set<HandleBytes> fresh, old; } g_given;  // on the script thread only
void rememberHandle(const HandleBytes& one) {
    if (!one.first && !one.second) return;
    if (g_given.fresh.size() >= kHandlesMost) g_given.old.swap(g_given.fresh), g_given.fresh.clear();
    g_given.fresh.insert(one);
}
bool knownHandle(const HandleBytes& one) {
    if ((!one.first && !one.second) || g_given.fresh.count(one)) return true;
    return g_given.old.count(one) && (rememberHandle(one), true);
}

std::vector<std::string> kindsIn(const std::string& list) {
    std::vector<std::string> out;
    std::string one;
    for (const char c : list + ",") {
        if (c == ',') { if (!one.empty()) out.push_back(one); one.clear(); }
        else if (c != ' ') one += c;
    }
    return out;
}
bool isHandle(const std::string& kind) { return kind == "h" || kind == "handle"; }
bool isPlace(const std::string& kind) { return kind == "v3" || kind == "vec3"; }
bool isText(const std::string& kind) { return kind == "str" || kind == "string"; }
int cellsOf(const std::string& kind) {  // 0: there is no such kind
    static const char* const single[] = {"f32", "b", "bool", "i32", "u32", "i64", "u64", "str", "string"};
    if (isHandle(kind) || isPlace(kind)) return 2;
    return std::any_of(std::begin(single), std::end(single), [&](const char* one) { return kind == one; });
}
// Does what the script says fit what our list says (luanatives.h)? cells: a letter for each cell from this one on, '.' for the second one of a
// person or a place. Where the list knows no kind ('a') everything fits. Whole numbers and f32 may stand for each other: the list was read out
// of the game's code, and 32 bits do no harm there. A text, a person and a place are what they are.
bool fits(const std::string& kind, const char* cells) {
    if (cellsOf(kind) == 2) return cells[0] == (isHandle(kind) ? 'E' : 'V') || (cells[0] == 'a' && cells[1] == 'a');
    const bool half = kind == "i32" || kind == "u32", whole = half || kind == "i64" || kind == "u64", truth = kind == "b" || kind == "bool";
    switch (cells[0]) {
    case 'a': return true;
    case 'f': return kind == "f32" || half;
    case 'b': return truth || whole;
    case 'i': case 'h': return truth || whole || kind == "f32";
    default: return false;
    }
}
const char* wordOf(char letter) {
    switch (letter) {
    case 'E': return "an entity";
    case 'V': return "a place";
    case 'f': return "a number";
    case 'b': return "a bool";
    case 'i': case 'h': return "a whole number";
    default: return "something else";
    }
}

// host.native(name, "h,b->v3", ...): a call whose kinds the script itself says. What our list knows of the native has to agree.
int hostNative(lua_State* L) {
    const NativeRow* const row = nativeNamed(textArg(L, 1));
    if (!row) return refuse(L, "there is no native %s", lua_tostring(L, 1));
    if (vhforeign::keptFromOnline(row->name)) return refuse(L, "%s belongs to the online world. VINCO is for the story mode and does not call it", row->name);
    const std::string sig = textArg(L, 2);
    const size_t arrow = sig.find("->");
    if (arrow == std::string::npos) return refuse(L, "\"%s\" has no -> in it", sig.c_str());
    uint64_t cells[32] = {};
    int used = 0, at = 3;
    const std::vector<std::string> takes = kindsIn(sig.substr(0, arrow)), gives = kindsIn(sig.substr(arrow + 2));
    int asked = 0, answered = 0;
    for (const auto* list : {&takes, &gives})
        for (const std::string& kind : *list) {
            const int count = cellsOf(kind);
            if (!count) return refuse(L, "\"%s\" in the kinds of a native is something VINCO does not have", kind.c_str());
            (list == &takes ? asked : answered) += count;
        }
    if (asked > 32) return refuse(L, "more than 32 cells");
    if (answered > 4) return refuse(L, "a native gives four cells at most");
    std::string known;
    for (const char* k = row->kinds + 1; *k; ++k) (known += *k) += *k == 'E' || *k == 'V' ? "." : "";
    if (static_cast<int>(known.size()) != asked) return refuse(L, "%s takes %d cells, \"%s\" gives it %d", row->name, static_cast<int>(known.size()), sig.c_str(), asked);
    // Only the first thing of an answer is known, and an address of anything else must not be read as a text.
    for (size_t i = 0; i < gives.size(); ++i) {
        if (isHandle(gives[i]) && (i || row->kinds[0] != 'E')) return refuse(L, "%s gives no entity, \"%s\"", row->name, sig.c_str());
        if (isText(gives[i]) && (i || row->kinds[0] != 'a')) return refuse(L, "%s gives no text, \"%s\"", row->name, sig.c_str());
    }
    for (const std::string& kind : takes) {
        const char wanted = known[static_cast<size_t>(used)];
        if (!fits(kind, known.c_str() + used)) return refuse(L, "%s, argument %d: \"%s\", but it takes %s there", row->name, at - 2, kind.c_str(), wordOf(wanted));
        if (isHandle(kind)) {
            size_t length = 0;
            const char* const bytes = lua_tolstring(L, at, &length);
            if (!lua_isnil(L, at) && (!bytes || length != 16)) return refuse(L, "argument %d is no handle", at - 2);
            if (bytes) std::memcpy(cells + used, bytes, 16);
            if (!knownHandle({cells[used], cells[used + 1]})) return refuse(L, "argument %d is no handle the game gave", at - 2);
            used += 2, ++at;
        } else if (isPlace(kind)) {
            float v[4] = {};
            for (int i = 0; i < 3; ++i, ++at) v[i] = static_cast<float>(numArg(L, at));
            std::memcpy(cells + used, v, sizeof v), used += 2;
        } else if (kind == "f32") {
            const float v = static_cast<float>(numArg(L, at++));
            std::memcpy(cells + used++, &v, 4);
        } else if (kind == "b" || kind == "bool") {
            cells[used++] = lua_type(L, at) == LUA_TNUMBER ? lua_tonumber(L, at) != 0 : lua_toboolean(L, at) != 0, ++at;
        } else if (kind == "i32" || kind == "u32") {
            const double v = std::floor(numArg(L, at++));
            cells[used++] = std::fabs(v) < 9e15 ? static_cast<uint32_t>(static_cast<int64_t>(v)) : 0;
        } else if (kind == "i64" || kind == "u64") {
            if (lua_type(L, at) == LUA_TSTRING) cells[used++] = _strtoui64(lua_tostring(L, at), nullptr, 0);
            else cells[used++] = lua_isinteger(L, at) ? static_cast<uint64_t>(lua_tointeger(L, at)) : static_cast<uint64_t>(static_cast<int64_t>(numArg(L, at)));
            ++at;
        } else {
            cells[used++] = lua_isnil(L, at) ? 0 : reinterpret_cast<uint64_t>(textArg(L, at)), ++at;  // it stays on the stack during the call
        }
        if (wanted == 'b') cells[used - 1] = cells[used - 1] != 0;
        else if (wanted == 'i' || wanted == 'h') cells[used - 1] = static_cast<uint32_t>(cells[used - 1]);  // as vh.native does it
    }
    uint64_t back[4] = {};
    callWith(L, row->id, cells, used, back);
    int given = 0, cell = 0;
    for (const std::string& kind : gives) {
        const bool two = cellsOf(kind) == 2;
        if (isHandle(kind)) {
            rememberHandle({back[cell], back[cell + 1]});
            lua_pushlstring(L, reinterpret_cast<const char*>(back + cell), 16);
        } else if (two) {
            float v[3];
            std::memcpy(v, back + cell, sizeof v);
            for (const float one : v) lua_pushnumber(L, one);
            given += 2;
        } else if (kind == "f32") {
            float v;
            std::memcpy(&v, back + cell, 4), lua_pushnumber(L, v);
        } else if (kind == "b" || kind == "bool") {
            lua_pushboolean(L, (back[cell] & 0xFF) != 0);
        } else if (kind == "i32") {
            lua_pushinteger(L, static_cast<int32_t>(static_cast<uint32_t>(back[cell])));
        } else if (kind == "u32") {
            lua_pushinteger(L, static_cast<uint32_t>(back[cell]));
        } else if (kind == "i64") {
            lua_pushinteger(L, static_cast<lua_Integer>(back[cell]));
        } else if (kind == "u64") {
            char text[24];
            snprintf(text, sizeof text, "0x%016llX", static_cast<unsigned long long>(back[cell]));
            lua_pushstring(L, text);
        } else {
            char text[4096];
            size_t length = 0;
            if (back[cell] && copyText(back[cell], text, sizeof text, &length)) lua_pushlstring(L, text, length);
            else lua_pushnil(L);
        }
        ++given, cell += two ? 2 : 1;
    }
    return given;
}
const ApiEntry kNative = {"native", hostNative, "natives", "name, kinds, ...", "what the native gives"};

int hostWindow(lua_State* L) {
    float w = 0, h = 0;
    if (!gameFor(L).windowSize(&w, &h)) return lua_pushnil(L), 1;
    return lua_pushinteger(L, std::lround(w)), lua_pushinteger(L, std::lround(h)), 2;
}
int hostTextWidth(lua_State* L) {  // of a line of this height, as a part of the window's width
    const std::string text = luaL_checkstring(L, 1);
    const double size = luaL_checknumber(L, 2);
    float w = 1920, h = 1080;
    if (!gameFor(L).windowSize(&w, &h) || !std::isfinite(size) || size <= 0) return lua_pushnumber(L, 0), 1;
    return lua_pushnumber(L, static_cast<double>(vhfont::width(text, 1000.f)) / 1000.0 * size * h / w), 1;
}
int hostLine(lua_State* L) {  // x1, y1, x2, y2, width (of the height), aspect, colour
    float n[6];
    for (int i = 0; i < 6; ++i) n[i] = static_cast<float>(luaL_checknumber(L, i + 1));
    const uint32_t rgba = static_cast<uint32_t>(luaL_checkinteger(L, 7));
    const float dx = (n[2] - n[0]) * n[5], dy = n[3] - n[1], length = std::sqrt(dx * dx + dy * dy);
    if (!std::isfinite(length) || length <= 0 || !(n[5] > 0) || !(n[4] > 0)) return 0;
    const float ax = -dy / length * n[4] / 2 / n[5], ay = dx / length * n[4] / 2;  // half the width, across the line
    const float xy[8] = {n[0] + ax, n[1] + ay, n[2] + ax, n[3] + ay, n[2] - ax, n[3] - ay, n[0] - ax, n[1] - ay};
    return gameFor(L).drawPoly(xy, 4, rgba), 0;
}
int hostPoly(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const uint32_t rgba = static_cast<uint32_t>(luaL_checkinteger(L, 2));
    const lua_Integer count = luaL_len(L, 1) / 2;
    if (count < 3 || count > 32) return luaL_error(L, "vh.draw.poly: VINCO draws shapes of 3 to 32 corners, not %d", static_cast<int>(std::min<lua_Integer>(count, 9999)));
    float xy[64];
    for (int i = 0; i < count * 2; ++i) {
        lua_geti(L, 1, i + 1);
        xy[i] = static_cast<float>(luaL_checknumber(L, -1));
        if (!std::isfinite(xy[i])) return 0;
        lua_pop(L, 1);
    }
    return gameFor(L).drawPoly(xy, static_cast<int>(count), rgba), 0;
}

// host.module(name) -> text, where; or nil, why. In the mod's own folder, then in scripts\lib: never anywhere else.
int hostModule(lua_State* L) {
    const std::string name = luaL_checkstring(L, 1);
    const std::wstring& dir = modIn(L).dir;
    const bool alone = single(dir);
    const std::wstring scripts = alone ? dir.substr(0, dir.rfind(kFolder)) : dir.substr(0, dir.find_last_of(L'\\'));
    const bool vise = lua_getglobal(L, "vise") != LUA_TNIL;  // it runs a .lua as Luau, too; for the others a .lua is Lua
    lua_pop(L, 1);
    std::string path;
    for (size_t at = 0, steps = 0; at <= name.size(); ++steps) {
        const size_t end = std::min(name.find_first_of("./", at), name.size());
        const std::string step = name.substr(at, end - at);
        if (!plainName(step) || steps > 4) return lua_pushnil(L), lua_pushliteral(L, "a name has letters, digits, _ and - only, and dots between them"), 2;
        path += (path.empty() ? "" : "\\") + step;
        at = end + 1;
    }
    std::string text, why;
    for (const std::wstring& folder : {alone ? std::wstring() : dir, scripts + L"\\lib"})
        for (const wchar_t* ending : {L".lua", L".luau"}) {
            if (folder.empty()) continue;
            const Reading got = readWhole(folder + L"\\" + toWide(path) + ending, &text);
            if (got == Reading::notThere) continue;
            if (got != Reading::done) return lua_pushnil(L), lua_pushstring(L, got == Reading::held ? "another program holds its file" : "its file is over 4 MB"), 2;
            if (!text.compare(0, 3, "\xEF\xBB\xBF")) text.erase(0, 3);
            if (std::wstring(ending) == L".luau" || vise) {
                std::string ours;
                if (!luauToLua(text, &ours, &why)) return lua_pushnil(L), lua_pushfstring(L, "%s.luau, %s", path.c_str(), why.c_str()), 2;
                text.swap(ours);
            }
            giveValue(L, text), giveValue(L, path + toUtf8(ending));
            return 2;
        }
    return lua_pushnil(L), lua_pushliteral(L, "it is not in the folder of the mod and not in scripts\\lib"), 2;
}

// vh.keep: values that outlive a new start of the mod, but not the game. On the script thread only, like everything here.
std::map<std::string, std::string>& keptOf(lua_State* L) {
    static std::map<std::string, std::map<std::string, std::string>> all;
    return all[modIn(L).folder];
}
int hostKeep(lua_State* L) {
    const std::string name = luaL_checkstring(L, 1), value = luaL_checkstring(L, 2);
    auto& mine = keptOf(L);
    if (name.size() > kStoreKeyMost) return luaL_error(L, "vh.keep: a name has %d bytes at most", static_cast<int>(kStoreKeyMost));
    if (value.size() > 256 * 1024 || (mine.size() >= 64 && !mine.count(name))) return luaL_error(L, "vh.keep: 64 values of 256 KB at most");
    return mine[name] = value, 0;
}
int hostKept(lua_State* L) {
    const auto& mine = keptOf(L);
    const auto at = mine.find(luaL_checkstring(L, 1));
    if (at == mine.end()) return lua_pushnil(L), 1;
    return giveValue(L, at->second), 1;
}

// Numbers as Luau writes them: it has one kind of them, and a whole one has no ".0". The translator puts __s around what .. joins and around
// the values in a text. all: tostring as well, which vise.log uses.
const char kLuauNumbers[] = R"LUA(
local G, all = ...
local tostring, kind, format = tostring, math.type, string.format
local function s(v)
    if kind(v) == "float" and v % 1 == 0 and v > -1e15 and v < 1e15 then return format("%.0f", v) end
    return v
end
G.__s = s
if all then G.tostring = function(v) return tostring(s(v)) end end
)LUA";

void giveHost(lua_State* L) {
    lua_newtable(L);
    static const luaL_Reg all[] = {{"native_name", hostNativeName}, {"native_id", hostNativeId}, {"online", hostOnline}, {"window", hostWindow}, {"text_width", hostTextWidth}, {"line", hostLine},
                                   {"poly", hostPoly}, {"module", hostModule}, {"keep", hostKeep}, {"kept", hostKept}, {nullptr, nullptr}};
    luaL_setfuncs(L, all, 0);
    bindOne(L, kNative, lua_gettop(L));
}
// Runs a piece of ours with what stands on the stack behind it (count arguments); its results stay.
void runPiece(lua_State* L, const char* code, size_t length, int count, int results) {
    if (luaL_loadbufferx(L, code, length, "=vh", "t") != LUA_OK) lua_error(L);
    lua_insert(L, -count - 1);
    lua_call(L, count, results);
}

void giveLuau(lua_State* L, bool all) {  // what a script or a module in Luau takes for granted
    lua_pushglobaltable(L), runPiece(L, kLuauWords, sizeof kLuauWords - 1, 1, 0);
    lua_pushglobaltable(L), lua_pushboolean(L, all), runPiece(L, kLuauNumbers, sizeof kLuauNumbers - 1, 2, 0);
}

// Is there something under this name? vh and its tables are ours, so nothing of the mod can run here.
bool isThere(lua_State* L, const std::string& path) {
    const int top = lua_gettop(L);
    lua_pushglobaltable(L);
    for (size_t at = 0; at <= path.size();) {
        const size_t end = std::min(path.find('.', at), path.size());
        if (!lua_istable(L, -1)) return lua_settop(L, top), false;
        lua_pushlstring(L, path.data() + at, end - at), lua_rawget(L, -2);
        lua_remove(L, -2);  // the table it was in: a path may be long, the stack is not
        at = end + 1;
    }
    const bool there = !lua_isnil(L, -1);
    return lua_settop(L, top), there;
}
std::vector<std::string> missingOf(lua_State* L, const std::string& code, const char* root) {
    std::vector<std::string> out;
    for (const std::string& name : callsOf(code, root))
        if (!isThere(L, name)) out.push_back(name);
    return out;
}
bool hasModules(const std::wstring& dir) {  // code beside its main.lua, or the folder all mods share: else require would find nothing
    const auto files = codeFiles(dir);
    return std::any_of(files.begin(), files.end(), [](const std::wstring& f) { return f != L"main.lua" && f != L"manifest.ini"; }) ||
           GetFileAttributesW((dir.substr(0, dir.find_last_of(L'\\')) + L"\\lib").c_str()) != INVALID_FILE_ATTRIBUTES;
}
bool inLayer(const std::string& name) {  // one that kViceHook adds
    static const char* const names[] = {"vh.draw.", "vh.native_id", "vh.model_hash", "vh.on_unload", "vh.platform", "vh.text_width", "vh.key_pressed", "vh.on_key", "vh.hud.objective", "vh.hud.subtitle", "vh.keep", "vh.kept"};
    return std::any_of(std::begin(names), std::end(names), [&](const char* one) { return !name.compare(0, strlen(one), one); });
}
std::string listed(const std::vector<std::string>& names) {
    std::string text;
    for (size_t i = 0; i < names.size() && i < 6; ++i) text += (i ? ", " : "") + names[i];
    if (names.size() > 6) text += " and " + std::to_string(names.size() - 6) + " more";
    return text;
}

}  // namespace

std::vector<std::wstring> singleFiles(const std::wstring& scripts) {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW f;
    const HANDLE walk = FindFirstFileExW((scripts + L"\\*.lua*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, 0);
    if (walk == INVALID_HANDLE_VALUE) return out;
    do {
        const std::wstring name = f.cFileName;
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || name[0] == L'.' || f.nFileSizeHigh || f.nFileSizeLow > (1u << 20)) continue;
        if (endsWith(name, L".luau")) {
            out.push_back(scripts + kFolder + name);
        } else if (endsWith(name, L".lua") && _wcsicmp(name.c_str(), L"main.lua") && _wcsicmp(name.c_str(), L"test.lua")) {  // those lost their folder: the list of foreign files says so
            const vhforeign::Found what = vhforeign::lookAtFile(scripts + L"\\" + name, toUtf8(name));
            if (what.maker == vhforeign::Maker::viseScript || (what.maker == vhforeign::Maker::luaScript && what.note == "a single Lua file that uses vh")) out.push_back(scripts + kFolder + name);
        }
    } while (out.size() < 64 && FindNextFileW(walk, &f));
    FindClose(walk);
    std::sort(out.begin(), out.end());
    return out;
}
bool single(const std::wstring& dir) {
    const size_t at = dir.rfind(kFolder);
    return at != std::wstring::npos && dir.find(L'\\', at + std::size(kFolder) - 1) == std::wstring::npos;
}
std::wstring mainFile(const std::wstring& dir) {
    if (!single(dir)) return dir + L"\\main.lua";
    const size_t at = dir.rfind(kFolder);
    return dir.substr(0, at + 1) + dir.substr(at + std::size(kFolder) - 1);
}
uint64_t stampOf(const std::wstring& dir) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (!GetFileAttributesExW(mainFile(dir).c_str(), GetFileExInfoStandard, &d)) return 0;
    uint64_t sum = (static_cast<uint64_t>(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime) * 0x9E3779B97F4A7C15ull;
    sum = (sum ^ (sum >> 32) ^ d.nFileSizeLow) * 0x9E3779B97F4A7C15ull;
    return sum ? sum : 1;
}

bool ready(const Mod& mod, std::string* code, std::string* why) {
    if (!single(mod.dir)) return true;
    const vhforeign::Found what = vhforeign::lookAtScript(*code, fileName(mod));
    if (what.maker == vhforeign::Maker::broken) return *why = "it is " + what.note, false;
    std::string ours;
    const bool vise = what.maker == vhforeign::Maker::viseScript;
    if (vise && !luauToLua(*code, &ours, why)) return *why = "VINCO cannot read this script: " + *why, false;
    // Where it keeps things. Every script of one file has that folder, not only those of VISE: without it a .lua that uses vh could never
    // write its store, and what it had kept was dropped at the end.
    const std::wstring above = mod.dir.substr(0, mod.dir.find_last_of(L'\\'));
    CreateDirectoryW(above.c_str(), nullptr), CreateDirectoryW(mod.dir.c_str(), nullptr);
    if (vise) code->swap(ours);
    return true;
}

std::string wantsInOurWords(const std::string& code) {
    std::string out;
    for (const std::string& name : callsOf(code, "vise"))
        if (!name.compare(0, 12, "vise.native.")) out += " vh.native ";
    return out;
}

bool byItsNames(const Mod& mod, uint32_t version) { return version <= kNewestKnown && !vhmods::ownModAsBuilt(mod.dir, mod.folder, mod.author); }

void bindLayer(lua_State* L, ModState& m, const std::string& code) {
    const Mod& mod = m.mod;
    if (vhmods::ownModAsBuilt(mod.dir, mod.folder, mod.author)) return;
    const int top = lua_gettop(L);
    const bool alone = single(mod.dir);
    const bool vise = alone && vhforeign::lookAtScript(code, fileName(mod)).maker == vhforeign::Maker::viseScript;
    const bool forOther = !mod.minVersion.compare(0, 9, "ViceHook ");
    uint32_t wants = 0;
    const bool newer = forOther && vhmods::parseVersion(mod.minVersion.substr(9), &wants) && wants > m.host.inside().game.apiLevel();
    std::vector<std::string> missing;
    if (!vise) {
        missing = missingOf(L, code, "vh");
        if (!mod.minVersion.compare(0, 6, "VINCO ") || (!forOther && !alone && std::none_of(missing.begin(), missing.end(), inLayer) && !(callsWord(code, "require") && hasModules(mod.dir)))) return;  // written for us
    }
    giveHost(L);
    const int host = lua_gettop(L);
    if (vise) {
        giveLuau(L, true);
        lua_pushvalue(L, host), lua_getglobal(L, "vh"), lua_pushglobaltable(L);
        runPiece(L, kVise, sizeof kVise - 1, 3, 0);
        missing = missingOf(L, code, "vise");
    } else {
        const std::vector<std::wstring> files = codeFiles(mod.dir);
        if (callsWord(code, "require") && std::any_of(files.begin(), files.end(), [](const std::wstring& f) { return endsWith(f, L".luau"); })) giveLuau(L, false);
        lua_pushvalue(L, host), lua_getglobal(L, "vh"), lua_pushglobaltable(L);
        runPiece(L, kViceHook, sizeof kViceHook - 1, 3, 0);
        missing = missingOf(L, code, "vh");
    }
    if (callsWord(code, "require")) {  // the sandbox stays as it is for all that do without
        lua_pushvalue(L, host), lua_pushglobaltable(L), lua_pushnil(L);
        runPiece(L, kRequire, sizeof kRequire - 1, 3, 0);
    }
    lua_settop(L, top);
    if (missing.empty()) return;
    const std::string names = listed(missing);
    m.host.inside().game.log("Lua mod " + mod.folder + ": made for " + (vise ? "VISE" : "ViceHook") + ", VINCO does not have: " + listed(missing));
    // One that says a newer ViceHook, or a script for VISE, would stop in the middle of something. The others ran before, and still do.
    if (vise || alone || newer) {
        lua_pushfstring(L, "it was made for %s and needs what VINCO does not have: %s", vise ? "VISE" : mod.minVersion.empty() ? "ViceHook" : mod.minVersion.c_str(), names.c_str());
        lua_error(L);
    }
}

}  // namespace lh::foreign
