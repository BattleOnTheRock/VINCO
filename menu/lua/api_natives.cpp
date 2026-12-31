// vh.native, models, spawning, parts of vehicles (SPEC 3, 5.6).
#include "inside.h"

#include "../luanatives.h"
#include "../text_core.h"

#include <cstring>
#include <string_view>

namespace lh {
namespace {

// ---- a native that did not come back as it should ------------------------------------------------------------------------------
// Where the mod is now, "folder/main.lua:12: ": the nearest function of Lua, also when pcall stands between it and us.
std::string whereNow(lua_State* L) {
    lua_Debug at;
    for (int level = 0; lua_getstack(L, level, &at); ++level)
        if (lua_getinfo(L, "Sl", &at) && at.currentline > 0) return std::string(at.short_src) + ":" + std::to_string(at.currentline) + ": ";
    return "";
}
// The mod goes on with zeros. Its author hears of it once for each native: in the log and in the last lines of the mod.
void tellAuthor(lua_State* L, uint64_t id, const NativeAnswer& answer, const char* name) {
    ModState& m = stateOf(L);
    const bool cutOff = answer.end == NativeEnd::cutOff;
    std::vector<uint64_t>& told = cutOff ? m.cutOff : m.mod.faulted;
    if (std::find(told.begin(), told.end(), id) != told.end()) return;
    told.push_back(id);
    char text[32];
    if (!name) {  // a function of vh that calls it for the mod
        const NativeRow* const end = std::end(kNativeRows);
        const NativeRow* const row = std::find_if(std::begin(kNativeRows), end, [id](const NativeRow& one) { return one.id == id; });
        snprintf(text, sizeof text, "native 0x%016llX", static_cast<unsigned long long>(id));
        name = row != end ? row->name : text;
    }
    std::string line = "Lua mod " + m.mod.folder + ": " + whereNow(L) + name;
    if (cutOff) {
        line += " faulted three times in a row and is not called any more in this run of the game";
    } else {
        snprintf(text, sizeof text, "(0x%08X)", answer.fault);
        line += std::string(" faulted in the game ") + text;
    }
    line += "; the mod gets 0, false or nil for it and goes on";
    remember(m.mod, line);
    m.host.inside().game.log(line);
}
bool gaveNothing(const NativeAnswer& answer) { return answer.end == NativeEnd::faulted || answer.end == NativeEnd::cutOff; }

// ---- a name that is not in the list --------------------------------------------------------------------------------------------
bool sameLetter(char a, char b) {
    const auto small = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    return small(a) == small(b);
}
bool sameWord(std::string_view a, std::string_view b) { return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), sameLetter); }

constexpr size_t kLettersMost = 4;  // changed, added or missing ones: more is another name
size_t lettersBetween(std::string_view a, std::string_view b) {
    if (std::max(a.size(), b.size()) - std::min(a.size(), b.size()) > kLettersMost) return kLettersMost + 1;
    std::vector<size_t> row(b.size() + 1);  // the way from the letters of a so far to each beginning of b
    for (size_t k = 0; k <= b.size(); ++k) row[k] = k;
    for (size_t i = 1; i <= a.size(); ++i) {
        size_t corner = row[0], least = i;
        row[0] = i;
        for (size_t k = 1; k <= b.size(); ++k) {
            const size_t changed = corner + (sameLetter(a[i - 1], b[k - 1]) ? 0 : 1);
            corner = row[k];
            row[k] = std::min({changed, row[k] + 1, row[k - 1] + 1});
            least = std::min(least, row[k]);
        }
        if (least > kLettersMost) return least;  // it only grows from here
    }
    return row[b.size()];
}
struct SplitName { std::string_view group, name; };  // "ENTITY", "GET_ENTITY_COORDS"
SplitName split(std::string_view whole) {
    const size_t at = whole.find("::");
    return at == std::string_view::npos ? SplitName{{}, whole} : SplitName{whole.substr(0, at), whole.substr(at + 2)};
}
// Up to three names the author may have meant: the same one in another group, then what differs by a few letters in the same group.
std::string closeNames(std::string_view wanted) {
    const SplitName asked = split(wanted);
    struct Near { size_t letters; const char* name; };
    std::vector<Near> found;
    for (const NativeRow& row : kNativeRows) {
        const SplitName there = split(row.name);
        size_t letters = kLettersMost + 1;
        if (sameWord(there.name, asked.name)) letters = 0;
        else if (sameWord(there.group, asked.group)) letters = lettersBetween(asked.name, there.name);
        if (letters <= kLettersMost && letters < asked.name.size()) found.push_back({letters, row.name});
    }
    std::stable_sort(found.begin(), found.end(), [](const Near& a, const Near& b) { return a.letters < b.letters; });
    std::string text;
    for (size_t i = 0; i < found.size() && i < 3; ++i) text += (i ? ", " : "") + std::string(found[i].name);
    return text;
}
// The search goes through the whole list and Lua's count of steps does not see it (SPEC 2.7). So each wrong name of a mod is searched
// once, and only the first ones: neither an optional native tried in every frame nor a pcall in a loop costs more than any other error.
constexpr size_t kNameMost = 100;  // letters; the longest native has 69
constexpr size_t kWrongNamesMost = 32;
std::string closeNamesOnce(ModState& m, std::string_view wanted) {
    if (wanted.size() > kNameMost) return "";
    for (const auto& [name, close] : m.closeNames) if (name == wanted) return close;
    if (m.closeNames.size() >= kWrongNamesMost) return "";
    return m.closeNames.emplace_back(wanted, closeNames(wanted)).second;
}
int noSuchNative(lua_State* L, std::string_view name) {
    const std::string close = closeNamesOnce(stateOf(L), name);
    const std::string shown = cutText(std::string(name.substr(0, kNameMost + 4)), kNameMost);  // 4: a character of UTF-8 that is cut is seen
    if (close.empty()) return refuse(L, "there is no native %s (names are written as ENTITY::GET_ENTITY_COORDS)", shown.c_str());
    return refuse(L, "there is no native %s; close to it: %s", shown.c_str(), close.c_str());
}

// ---- arguments and result ------------------------------------------------------------------------------------------------------
constexpr int kCellsMost = 32;  // of one call, the hook's limit
constexpr uint64_t kTakeOver = 0xF7D1A79123E63D77ull;  // ENTITY::SET_ENTITY_AS_MISSION_ENTITY(entity, TRUE, TRUE)

const char* wantedFor(char kind) {
    switch (kind) {
    case 'E': return "an entity or nil";
    case 'V': return "a table with x, y and z";
    case 'f': return "a number";
    case 'b': return "a bool";
    case 'a': return "a whole number or a bool";
    default: return "a whole number";
    }
}
int badCell(lua_State* L, const NativeRow& row, int number, const char* wanted) {  // number: without the name of the native
    if (lua_type(L, number + 1) == LUA_TNUMBER && !strstr(wanted, "number"))  // "an entity or nil, not 5" leaves open what the 5 is
        return refuse(L, "%s, argument %d: %s, not the number %s", row.name, number, wanted, luaL_tolstring(L, number + 1, nullptr));
    const std::string text = std::string(row.name) + ", argument " + std::to_string(number) + ": " + wanted;
    return badArg(L, number - lua_gettop(L), text.c_str());  // counted from the top, so that badArg adds no number of its own
}
int wrongCount(lua_State* L, const NativeRow& row, int given) {
    std::string wants;
    for (const char* kind = row.kinds + 1; *kind; ++kind) wants += (wants.empty() ? ": " : "; ") + std::string(wantedFor(*kind));
    return refuse(L, "%s takes %d arguments, not %d%s", row.name, static_cast<int>(strlen(row.kinds)) - 1, given, wants.c_str());
}

// The arguments of a native, on the stack from 2 on, as the cells of the call. How many cells; does not come back when one is wrong.
int readCells(lua_State* L, const NativeRow& row, uint64_t (&cells)[kCellsMost]) {
    int used = 0;
    for (int number = 1; row.kinds[number]; ++number) {
        const int i = number + 1;
        const char kind = row.kinds[number];
        if (used + (kind == 'E' || kind == 'V' ? 2 : 1) > kCellsMost) return refuse(L, "%s takes more than %d cells", row.name, kCellsMost);
        int good = 0;
        switch (kind) {
        case 'E': {
            // A page is a userdata as well, a smaller one; entityArg looks once more, but does not know the native's name.
            if (!lua_isnil(L, i) && (lua_type(L, i) != LUA_TUSERDATA || lua_rawlen(L, i) != sizeof(Entity))) return badCell(L, row, number, wantedFor(kind));
            const Entity e = entityArg(L, i);
            cells[used++] = e.a, cells[used++] = e.b;
            break;
        }
        case 'V': {
            if (!lua_istable(L, i)) return badCell(L, row, number, wantedFor(kind));
            float at[4] = {};  // x and y share the first cell, z has the second one to itself
            static const char* const names[3] = {"x", "y", "z"};
            for (int k = 0; k < 3; ++k) {
                lua_getfield(L, i, names[k]);
                at[k] = static_cast<float>(lua_tonumberx(L, -1, &good));
                lua_pop(L, 1);
                if (!good) return refuse(L, "%s, argument %d: a number is missing in .%s", row.name, number, names[k]);
            }
            memcpy(cells + used, at, sizeof at);
            used += 2;
            break;
        }
        case 'f': {
            const float value = static_cast<float>(lua_tonumberx(L, i, &good));
            if (!good) return badCell(L, row, number, wantedFor(kind));
            memcpy(cells + used++, &value, sizeof value);
            break;
        }
        default: {  // b, a: a bool is 1 or 0; i, h: only the low 32 bits count, mods pass hashes with either sign
            const bool truth = (kind == 'b' || kind == 'a') && lua_isboolean(L, i);
            const lua_Integer value = truth ? lua_toboolean(L, i) : lua_tointegerx(L, i, &good);
            if (!truth && !good) return badCell(L, row, number, wantedFor(kind));
            cells[used++] = kind == 'a' ? static_cast<uint64_t>(value) : kind == 'b' ? (value != 0 ? 1u : 0u) : static_cast<uint32_t>(value);
        }
        }
    }
    return used;
}

int giveResult(lua_State* L, char kind, const uint64_t (&cell)[4]) {
    switch (kind) {
    case 'E': {
        Entity e;
        memcpy(&e, cell, sizeof e);
        return giveEntity(L, e), 1;
    }
    case 'V': {
        Vector3 v;
        memcpy(&v, cell, sizeof v);
        return giveVector(L, v), 1;
    }
    case 'f': {
        float value;
        memcpy(&value, cell, sizeof value);
        return lua_pushnumber(L, value), 1;
    }
    case 'i': return lua_pushinteger(L, static_cast<int32_t>(static_cast<uint32_t>(cell[0]))), 1;
    case 'h': return lua_pushinteger(L, static_cast<uint32_t>(cell[0])), 1;
    case 'b': return lua_pushboolean(L, (cell[0] & 0xFF) != 0), 1;  // the game fills only the lowest byte
    case 'a': return lua_pushinteger(L, static_cast<lua_Integer>(cell[0])), 1;
    default: return 0;
    }
}

// The stack holds the name of the native, then exactly its arguments. A test of the mod may answer in the game's place, and that
// comes before "this mod is off"; what a native without a result is answered with is dropped, as the game gives nothing either.
int callNamed(lua_State* L) {
    size_t length = 0;
    const char* name = textArg(L, 1, &length);
    const NativeRow* const row = length <= kNameMost && strlen(name) == length ? nativeNamed(name) : nullptr;
    if (!row) return noSuchNative(L, {name, length});
    const int given = lua_gettop(L) - 1;
    if (static_cast<size_t>(given) != strlen(row->kinds) - 1) return wrongCount(L, *row, given);
    uint64_t cells[kCellsMost] = {};
    const int used = readCells(L, *row, cells);
    const char result = row->kinds[0];
    ModState& m = stateOf(L);
    if (Tap* tap = purse(L)) {
        if (tapFake(L, *tap, row->name, given)) return ++m.costs.natives, result == 'v' ? 0 : 1;
        tapNative(L, *tap, row->name, given);
    }
    Game& game = gameFor(L);
    ++m.costs.natives;
    // Somebody or something of the street that a mod takes over by the game's own name for it goes by the rules of vh.adopt and onto the
    // mod's list, so vh.release and the mod's end give it back: Lua cannot call the native that would. A no (the story, a mission, another
    // mod's) leaves it alone. What the mod made itself is held already, and more than its list takes is called as before.
    if (row->id == kTakeOver && used == 4 && cells[2] && cells[3]) {
        const Entity e{cells[0], cells[1]};
        const bool made = std::any_of(m.mod.spawned.begin(), m.mod.spawned.end(), [&e](const Entity& one) { return one.a == e.a && one.b == e.b; });
        if (e.valid() && !made && adoptFor(L, e) != "full") return 0;
    }
    NativeAnswer answer = game.callNative(row->id, cells, used);
    if (answer.end != NativeEnd::done) {
        if (answer.end == NativeEnd::missing) return refuse(L, "%s is not in this game", row->name);
        if (answer.end == NativeEnd::kept) return lua_pushnil(L), lua_pushstring(L, "not called: it changes the save, and the player's save protection says no"), 2;
        if (!gaveNothing(answer)) return refuse(L, "%s could not be called (%s)", row->name, answer.end == NativeEnd::tooMany ? "too many cells" : "not on the script thread");
        tellAuthor(L, row->id, answer, row->name);
        memset(answer.cell, 0, sizeof answer.cell);
    }
    return giveResult(L, result, answer.cell);
}

}  // namespace

// ---- for the other files ---------------------------------------------------------------------------------------------------------
const NativeRow* nativeNamed(const char* name) {  // the list is sorted by the bytes of the names
    const NativeRow* const end = std::end(kNativeRows);
    const NativeRow* const row = std::lower_bound(std::begin(kNativeRows), end, name, [](const NativeRow& one, const char* wanted) { return strcmp(one.name, wanted) < 0; });
    return row != end && !strcmp(row->name, name) ? row : nullptr;
}

uint32_t joaat(const char* text) { return textcore::nameHash(text); }

bool callWith(lua_State* L, uint64_t id, const uint64_t* cells, int count, uint64_t* ret) {
    const NativeAnswer answer = gameFor(L).callNative(id, cells, count);
    const bool done = answer.end == NativeEnd::done;
    if (gaveNothing(answer)) tellAuthor(L, id, answer, nullptr);
    for (int i = 0; i < 4; ++i) ret[i] = done ? answer.cell[i] : 0;
    return done;
}

namespace {

int vhNative(lua_State* L) { return callNamed(L); }

// vh.hands_up(ped [, ms = 10000 [, towards]]) -> bool (2026-12-22): as vh.native("TASK::TASK_HANDS_UP", ...), so the fakes of a test and the
// way hands go up (ped_tasks.inc) apply to both.
int vhHandsUp(lua_State* L) {
    const Entity who = entityArg(L, 1);
    const lua_Integer ms = intOr(L, 2, 10000);
    if (ms != -1 && (ms < 1 || ms > 20000)) return refuse(L, "ms must be 1 to 20000, or -1 for good");
    entityArg(L, 3);
    if (!who.valid()) return lua_pushboolean(L, 0), 1;
    lua_settop(L, 3);
    lua_pushinteger(L, ms), lua_replace(L, 2);
    lua_pushinteger(L, -1), lua_pushinteger(L, 0);
    lua_pushliteral(L, "TASK::TASK_HANDS_UP"), lua_insert(L, 1);
    callNamed(L);
    return lua_pushboolean(L, 1), 1;
}

// ---- the body ------------------------------------------------------------------------------------------------------------------------
// Two natives take an address, so vh.native cannot call them. They go through callNamed all the same: the fakes and the log of a test, the
// permission and the answer to a fault are those of every other native. The game reads the block during the call and keeps nothing of it;
// one that stays in its place keeps the log of a test the same all through.
// For whom: the rules of vh.throw. Nobody of the story or a mission, not the player, a guard, somebody in a vehicle, an animal, the dead.
// One exception: your own body may go limp (Bleeding out, 2026-12-29: the posture it had got up again by itself every eight seconds).
constexpr const char* kLetGo = "PED::_0x54B629567F80CD9A";
constexpr const char* kPlayClip = "TASK::PLAY_ENTITY_SCRIPTED_ANIM";
alignas(16) unsigned char g_block[256];  // the script thread only

template <class T>
void put(size_t at, T value) {
    memcpy(g_block + at, &value, sizeof value);
}
bool notForMods(lua_State* L, const Entity& who, std::string* why) {
    *why = who.valid() ? gameFor(L).notThrown(who) : std::string("gone");
    return !why->empty() && *why != "busy";  // busy: nothing speaks against it
}
bool itIsYou(lua_State* L, const Entity& who) {  // your figure, not your vehicle
    const NativeRow* const row = nativeNamed("PLAYER::PLAYER_PED_ID");
    uint64_t ret[4] = {};
    return row && callWith(L, row->id, nullptr, 0, ret) && ret[0] == who.a && ret[1] == who.b;
}
void callWithBlock(lua_State* L, const char* native) {  // the person is argument 1
    lua_settop(L, 1);
    lua_pushstring(L, native), lua_insert(L, 1);
    lua_pushinteger(L, static_cast<lua_Integer>(reinterpret_cast<uintptr_t>(g_block)));
    callNamed(L);
}

// The block, read in the program at 0x144BE4600: 0x00 kind, 0x04 and 0x08 the least and the most ms, 0x0C the preset of the kind "script".
// Two more kinds, explosion and 0xDE96CE13, read a place, a direction and an entity out of it as well: those are not offered.
struct LetGo {
    const char* name;
    uint32_t kind, preset;
};
constexpr LetGo kLetGoKinds[] = {{"relax", 0x4349E22Bu, 0}, {"script", 0xE7A8CDF1u, 0xAEF795DBu}, {"plain", 0x1D381118u, 0}};

int vhGoLimp(lua_State* L) {
    const Entity who = entityArg(L, 1);
    const lua_Integer least = intArg(L, 2);
    if (least < 1 || least > 20000) return refuse(L, "ms must be 1 to 20000");
    const lua_Integer most = intOr(L, 3, least);
    if (most < least || most > 20000) return refuse(L, "the most ms must be at least the least, and at most 20000");
    const std::string name = lua_isnoneornil(L, 4) ? std::string("relax") : textArg(L, 4);
    const LetGo* kind = nullptr;
    for (const LetGo& one : kLetGoKinds)
        if (name == one.name) kind = &one;
    if (!kind) return badArg(L, 4, "relax, script or plain");
    std::string why;
    if (notForMods(L, who, &why) && !(why == "yours" && itIsYou(L, who))) return refused(L, why.c_str());
    memset(g_block, 0, sizeof g_block);
    put(0x00, kind->kind), put(0x04, static_cast<int32_t>(least)), put(0x08, static_cast<int32_t>(most)), put(0x0C, kind->preset);
    callWithBlock(L, kLetGo);
    if (lua_toboolean(L, -1)) return lua_pushboolean(L, 1), 1;
    return refused(L, "the game refused it");
}

// vh.anim_play(ped, dictionary, clip, [ms = -1], [flags = 1], [blend = 0.25]) -> true; or false, why. One clip of the game.
// The block, read in the program at 0x144A4E870: 0x08 dictionary, 0x0C clip, 0x10 where it begins, 0x14 and 0x18 pace and weight, 0x20, 0x24
// the seconds it fades in and out (measured on 2026-12-30: with 8 a clip ended eight seconds early), 0x50 a third blend, left at 8,
// 0x28 how long, 0x38 the flags. That bit 1 of the flags is "again and again" and that 0x28 is ms is
// assumed. 0x34 is not a second field of flags: the program looks something up with it, so it stays 0. A dictionary that is not loaded is
// not handed on.
constexpr uint64_t kDictLoaded = 0xFF64BF35D8009017ull;  // STREAMING::HAS_ANIM_DICT_LOADED
int vhAnimPlay(lua_State* L) {
    const Entity who = entityArg(L, 1);
    const std::string dict = textArg(L, 2), clip = textArg(L, 3);
    const lua_Integer ms = intOr(L, 4, -1), flags = intOr(L, 5, 1);
    const double blend = lua_isnoneornil(L, 6) ? 0.25 : luaL_checknumber(L, 6);
    if (dict.empty() || clip.empty()) return refuse(L, "the name of a dictionary and of a clip");
    if (ms != -1 && (ms < 1 || ms > 600000)) return refuse(L, "ms must be 1 to 600000, or -1 for the whole clip");
    if (flags < 0 || flags > 0xFFFFFFFFll) return refuse(L, "flags must be 0 to 0xFFFFFFFF");
    if (!(blend >= 0.1 && blend <= 1000.0)) return refuse(L, "blend must be 0.1 to 1000");
    std::string why;
    if (notForMods(L, who, &why)) return refused(L, why.c_str());
    const uint32_t key = joaat(dict.c_str());
    const uint64_t asked[1] = {key};
    uint64_t ret[4];
    if (!purse(L) && !(callWith(L, kDictLoaded, asked, 1, ret) && (ret[0] & 0xFF))) return refused(L, "not loaded");
    memset(g_block, 0, sizeof g_block);
    put(0x08, key), put(0x0C, joaat(clip.c_str()));
    put(0x14, 1.f), put(0x18, 1.f);
    put(0x20, static_cast<float>(blend)), put(0x24, static_cast<float>(blend)), put(0x50, 8.f);
    put(0x28, static_cast<int32_t>(ms)), put(0x38, static_cast<uint64_t>(flags));
    if (Tap* tap = purse(L)) tap->line("clip", dict + " " + clip);
    callWithBlock(L, kPlayClip);
    return lua_pushboolean(L, 1), 1;
}

int vhJoaat(lua_State* L) {
    size_t length = 0;
    const char* text = textArg(L, 1, &length);
    return lua_pushinteger(L, textcore::nameHash({text, length})), 1;
}

// ---- models and spawning -----------------------------------------------------------------------------------------------------------
// May hold the script for up to 300 ticks. What was made belongs to the mod: vh.delete and vh.release take nothing else.
// The list of what a mod made has room for kSpawnedKept things. Before (2026-12-26) the next one pushed the oldest out: that one was
// nobody's any more, vh.delete said no to it, and the end of the mod left it in the world for good. Now what is gone leaves the list first,
// and when everything in it is still there, nothing new is made: the answer is nil, "full", and the log says so once. A full list is
// looked through once a second at most: a mod that asks in every frame would else ask the game 1,024 questions each time.
bool roomForOneMore(lua_State* L) {
    std::vector<Entity>& spawned = modIn(L).spawned;
    if (spawned.size() < kSpawnedKept) return true;
    ModState& state = stateOf(L);
    const uint64_t now = gameFor(L).ticks();
    if (state.fullLooked && now - state.fullLooked < 1000) return false;
    state.fullLooked = now ? now : 1;
    spawned.erase(std::remove_if(spawned.begin(), spawned.end(), [L](const Entity& e) {
        const uint64_t cells[2] = {e.a, e.b};
        uint64_t ret[4];
        return callWith(L, 0xD1F0E9882BD42914ull, cells, 2, ret) && (ret[0] & 0xFF) == 0;  // DOES_ENTITY_EXIST; no answer: it stays
    }), spawned.end());
    if (spawned.size() < kSpawnedKept) return true;
    ModState& m = stateOf(L);
    if (!std::exchange(m.fullTold, true)) {
        const std::string text = "Lua " + m.mod.folder + ": " + std::to_string(kSpawnedKept) + " things it made are still in the world, so it gets no new one until it deletes or releases some (vh.delete, vh.release)";
        remember(m.mod, text), gameFor(L).log(text);
    }
    return false;
}
// The game takes an angle from 0 to two pi. What is over it is not brought round: people made with 455 to 535 degrees all stood as if it were
// next to 0 (rooms of Better Life, 2026-12-26: the judge faced the wall). Mods add a half turn to an angle all the time, so it is done here.
float roundAngle(double a) {
    constexpr double kTurn = 6.283185307179586;
    if (!std::isfinite(a)) return 0.f;
    if (a >= 0 && a < kTurn) return static_cast<float>(a);
    a = std::fmod(a, kTurn);
    return static_cast<float>(a < 0 ? a + kTurn : a);
}
int spawn(lua_State* L, ModelKind kind) {
    const uint64_t model = static_cast<uint64_t>(intArg(L, 1));
    const Vector3 at = vectorArg(L, 2);
    const float heading = roundAngle(numOr(L, 3, 0.0));
    gameFor(L);
    if (!roomForOneMore(L)) return lua_pushnil(L), lua_pushliteral(L, "full"), 2;
    const Entity made = gameFor(L).create(model, kind, at, heading);
    if (!made.valid()) return giveNil(L);
    modIn(L).spawned.push_back(made);
    return giveEntity(L, made), 1;
}
int vhSpawnVehicle(lua_State* L) { return spawn(L, VEHICLE); }
int vhSpawnPed(lua_State* L) { return spawn(L, PED); }
int vhSpawnObject(lua_State* L) { return spawn(L, OBJECT); }
// The same without holding the menu up: a ticket now, the thing when the game has its model.
int refusedFor(lua_State* L, const std::string& why) { return lua_pushnil(L), giveValue(L, why), 2; }
int vhAskObject(lua_State* L) {
    const uint64_t model = static_cast<uint64_t>(intArg(L, 1));
    const Vector3 at = vectorArg(L, 2);
    Game& game = gameFor(L);
    std::vector<uint32_t>& asked = stateOf(L).asked;
    if (asked.size() >= kAskedMost) return refusedFor(L, "busy");
    if (!roomForOneMore(L)) return refusedFor(L, "full");
    std::string why = "no";
    const uint32_t ticket = game.askObject(model, at, &why);
    if (!ticket) return refusedFor(L, why);
    asked.push_back(ticket);
    return lua_pushinteger(L, static_cast<lua_Integer>(ticket)), 1;
}
int vhAskedObject(lua_State* L) {
    const lua_Integer ticket = intArg(L, 1);
    Game& game = gameFor(L);
    std::vector<uint32_t>& asked = stateOf(L).asked;
    const auto it = std::find_if(asked.begin(), asked.end(), [ticket](uint32_t t) { return static_cast<lua_Integer>(t) == ticket; });
    if (it == asked.end()) return refusedFor(L, "no");  // not its own, or told already
    Entity made{};
    const int state = game.askedObject(*it, &made);
    if (state == 1) return refusedFor(L, "waiting");
    asked.erase(it);
    if (state != 2 || !made.valid()) return refusedFor(L, "no");
    modIn(L).spawned.push_back(made);
    return giveEntity(L, made), 1;
}

int vhModelKey(lua_State* L) {
    const Entity who = entityArg(L, 1);
    const uint64_t cells[2] = {who.a, who.b};
    uint64_t ret[4];
    if (!who.valid() || !callWith(L, 0x6DEF2C9A2589560Cull, cells, 2, ret)) return giveNil(L);  // GET_ENTITY_MODEL
    return lua_pushinteger(L, static_cast<lua_Integer>(ret[0])), 1;
}
int vhModelName(lua_State* L) {
    Game& game = gameFor(L);
    if (lua_type(L, 1) == LUA_TNIL) return giveNil(L);  // vh.model_name(vh.model_key(nobody))
    const Model model = game.modelOf(static_cast<uint64_t>(intArg(L, 1)));
    if (!model.key) return giveNil(L);
    giveValue(L, model.name), giveValue(L, wordFor(model.kind));
    return 2;
}
int vhFindModel(lua_State* L) {
    size_t length = 0;
    const char* name = textArg(L, 1, &length);
    const Model model = gameFor(L).modelNamed(std::string(name, length));
    if (!model.key) return giveNil(L);
    lua_pushinteger(L, static_cast<lua_Integer>(model.key)), giveValue(L, wordFor(model.kind));
    return 2;
}

// ---- parts, weapons, the run of the game --------------------------------------------------------------------------------------------
int vhVehicleParts(lua_State* L) {
    const Entity vehicle = entityArg(L, 1);
    Game& game = gameFor(L);
    const FittedParts parts = vehicle.valid() ? game.partsOn(vehicle) : FittedParts{};
    giveList(L, parts.ids, [](lua_State* to, uint32_t id) { giveValue(to, id); });
    return lua_pushboolean(L, parts.complete), 2;
}
int changePart(lua_State* L, bool on) {
    const Entity vehicle = entityArg(L, 1);
    const uint32_t part = static_cast<uint32_t>(intArg(L, 2));
    Game& game = gameFor(L);
    return lua_pushboolean(L, vehicle.valid() && game.setPart(vehicle, part, on)), 1;
}
int vhAddPart(lua_State* L) { return changePart(L, true); }
int vhRemovePart(lua_State* L) { return changePart(L, false); }

int vhGiveWeapon(lua_State* L) {
    const Entity who = entityArg(L, 1);
    uint32_t weapon = 0;
    if (lua_type(L, 2) == LUA_TNUMBER) {
        weapon = static_cast<uint32_t>(intArg(L, 2));
    } else {
        size_t length = 0;
        const char* name = lua_tolstring(L, 2, &length);
        if (!name) return badArg(L, 2, "the hash of a weapon or its name");
        weapon = textcore::nameHash({name, length});
    }
    Game& game = gameFor(L);
    return lua_pushboolean(L, who.valid() && game.arm(who, weapon)), 1;
}

int vhSession(lua_State* L) { return lua_pushinteger(L, static_cast<lua_Integer>(gameFor(L).runNumber())), 1; }

const ApiEntry entries[] = {
    // the game's own functions and names
    {"joaat", vhJoaat, nullptr, "text", "integer"},
    {"native", vhNative, "natives", "name, ...", "what the native gives"},
    // looking up models
    {"find_model", vhFindModel, nullptr, "name", "key, kind; or nil"},
    {"model_key", vhModelKey, nullptr, "entity", "integer or nil"},
    {"model_name", vhModelName, nullptr, "key", "name, kind; or nil"},
    // making something
    {"ask_object", vhAskObject, "spawn", "model, vector", "ticket; or nil, why"},
    {"asked_object", vhAskedObject, "spawn", "ticket", "entity; or nil, why"},
    {"spawn_object", vhSpawnObject, "spawn", "model, vector, [heading = 0]", "entity or nil"},
    {"spawn_ped", vhSpawnPed, "spawn", "model, vector, [heading = 0]", "entity or nil"},
    {"spawn_vehicle", vhSpawnVehicle, "spawn", "model, vector, [heading = 0]", "entity or nil"},
    // dressing and arming it
    {"add_part", vhAddPart, "spawn", "entity, part id", "bool"},
    {"give_weapon", vhGiveWeapon, "spawn", "ped, hash or name", "bool"},
    {"remove_part", vhRemovePart, "spawn", "entity, part id", "bool"},
    // asking and ordering
    {"hands_up", vhHandsUp, "natives", "ped, [ms = 10000], [towards]", "bool"},
    {"go_limp", vhGoLimp, "natives", "ped, ms, [most = ms], [kind = \"relax\"]", "true; or false, why"},
    {"anim_play", vhAnimPlay, "natives", "ped, dictionary, clip, [ms = -1], [flags = 1], [blend = 0.25]", "true; or false, why"},
    {"session", vhSession, nullptr, "", "integer"},
    {"vehicle_parts", vhVehicleParts, nullptr, "entity", "list of part ids, bool"},
};

}  // namespace

ApiChapter nativesApi() { return {"Natives, models, spawning", entries, std::size(entries)}; }

}  // namespace lh
