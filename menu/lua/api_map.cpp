// Markers on the map (SPEC 1.9). A marker belongs to the mod that made it: no other one can change it, and it goes with the mod.
#include "inside.h"
#include "../marker_colours.h"

#include <optional>
#include <utility>

namespace lh {
namespace {

int keepMarker(lua_State* L, int id) {  // 0: the game made none
    if (!id) return giveNil(L);
    stateOf(L).markers.push_back(id);
    return lua_pushinteger(L, id), 1;
}
// The marker with the number in argument 1, or 0 when it is none of this mod.
int ownMarker(lua_State* L) {
    const lua_Integer id = intArg(L, 1);
    const std::vector<int>& mine = stateOf(L).markers;
    const auto it = std::find_if(mine.begin(), mine.end(), [id](int one) { return one == id; });
    return it == mine.end() ? 0 : *it;
}
uint32_t hashArg(lua_State* L, int i, const char* wanted) {  // a number as it is, a text by its hash
    if (lua_type(L, i) == LUA_TNUMBER) return static_cast<uint32_t>(intArg(L, i));
    if (lua_type(L, i) != LUA_TSTRING) badArg(L, i, wanted);
    return joaat(lua_tostring(L, i));
}
uint32_t styleArg(lua_State* L, int i) {
    static const char* const names[] = {"waypoint", "friendly", "objective", "safehouse"};
    const char* const wanted = "\"waypoint\", \"friendly\", \"objective\", \"safehouse\" or the hash of a blip style";
    uint32_t style = 0;
    if (lua_type(L, i) == LUA_TNUMBER) {
        style = static_cast<uint32_t>(intArg(L, i));
    } else if (!lua_isnoneornil(L, i)) {
        const std::string name = lua_type(L, i) == LUA_TSTRING ? lua_tostring(L, i) : "";
        if (std::find(std::begin(names), std::end(names), name) == std::end(names)) badArg(L, i, wanted);
        style = joaat(("blip_style_" + name).c_str());
    }
    return style ? style : joaat("blip_style_waypoint");
}

// The words and their numbers: marker_colours.h. Empty: a word whose number is not known. The log says so once.
std::optional<uint32_t> colourArg(lua_State* L, int i) {
    if (lua_isnoneornil(L, i)) return 0;
    if (lua_type(L, i) == LUA_TNUMBER) return static_cast<uint32_t>(intArg(L, i));
    const std::string word = lua_type(L, i) == LUA_TSTRING ? lua_tostring(L, i) : "";
    const vhmarker::Colour* const colour = vhmarker::colourNamed(word);
    if (!colour) badArg(L, i, "red, green, light_blue, yellow, gold, orange, purple, pink, white, grey, the hash of a blip modifier or nil");
    static bool told[std::size(vhmarker::kColours)] = {};
    if (colour->modifier) return colour->modifier;
    if (!std::exchange(told[colour - vhmarker::kColours], true))
        gameFor(L).log("map markers: the game's number for the colour " + word + " is not known: the markers stay as they are, and vh.marker_colour answers false");
    return std::nullopt;
}

int vhMarkerAdd(lua_State* L) {
    const Vector3 at = vectorArg(L, 1);
    const uint32_t style = styleArg(L, 2);
    return keepMarker(L, gameFor(L).markerMake(at, style, {}));
}
int vhMarkerAddFor(lua_State* L) {
    const Entity who = entityArg(L, 1);
    const uint32_t style = styleArg(L, 2);
    Game& game = gameFor(L);
    return who.valid() ? keepMarker(L, game.markerMake({}, style, who)) : giveNil(L);  // nobody: no marker (10-23)
}
int vhMarkerMove(lua_State* L) {
    const Vector3 to = vectorArg(L, 2);
    const int id = ownMarker(L);
    Game& game = gameFor(L);
    return lua_pushboolean(L, id && game.markerTo(id, to)), 1;
}
int vhMarkerRemove(lua_State* L) {
    const int id = ownMarker(L);
    Game& game = gameFor(L);
    if (!id) return lua_pushboolean(L, 0), 1;
    std::vector<int>& mine = stateOf(L).markers;
    mine.erase(std::find(mine.begin(), mine.end(), id));
    return lua_pushboolean(L, game.markerGone(id)), 1;
}
int look(lua_State* L, Game::Look what, uint32_t hash) {
    const int id = ownMarker(L);
    Game& game = gameFor(L);
    return lua_pushboolean(L, id && game.markerLook(id, what, hash)), 1;
}
int vhMarkerName(lua_State* L) { return look(L, Game::Look::label, hashArg(L, 2, "a text or the hash of one")); }
int vhMarkerSprite(lua_State* L) { return look(L, Game::Look::icon, hashArg(L, 2, "the name of an icon or its hash")); }
int vhMarkerColour(lua_State* L) {
    const std::optional<uint32_t> number = colourArg(L, 2);
    if (number) return look(L, Game::Look::colour, *number);
    return intArg(L, 1), lua_pushboolean(L, 0), 1;  // true would mean that the colour is on the marker
}
int vhMarkerScale(lua_State* L) {
    const double size = numArg(L, 2);
    const int id = ownMarker(L);
    Game& game = gameFor(L);
    return lua_pushboolean(L, id && size > 0.0 && size <= 10.0 && game.markerSize(id, static_cast<float>(size))), 1;
}

const ApiEntry entries[] = {
    // putting one on the map and taking it away
    {"marker_add", vhMarkerAdd, nullptr, "vector, [style = \"waypoint\"]", "id or nil"},
    {"marker_add_for", vhMarkerAddFor, nullptr, "entity, [style = \"waypoint\"]", "id or nil"},
    {"marker_remove", vhMarkerRemove, nullptr, "id", "bool"},
    // changing one of yours
    {"marker_colour", vhMarkerColour, nullptr, "id, name or hash or nil", "bool"},
    {"marker_move", vhMarkerMove, nullptr, "id, vector", "bool"},
    {"marker_name", vhMarkerName, nullptr, "id, text or hash", "bool"},
    {"marker_scale", vhMarkerScale, nullptr, "id, size", "bool"},
    {"marker_sprite", vhMarkerSprite, nullptr, "id, name or hash", "bool"},
};

}  // namespace

ApiChapter mapApi() { return {"Markers on the map", entries, std::size(entries)}; }

}  // namespace lh
