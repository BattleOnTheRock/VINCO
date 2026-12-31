// Markers on the map (SPEC 1.9), and places with a name for the map of the pause menu. They belong to the mod that made them: no other one can
// change them, and they go with it.
#include "inside.h"
#include "../marker_colours.h"
#include "../place_icons.h"

#include <optional>
#include <utility>

namespace lh {
namespace {

int keepMarker(lua_State* L, int id) {  // 0: the game made none
    if (!id) return giveNil(L);
    // The game gives the number of a marker that is gone to the next one. Whoever still holds it has nothing left there.
    for (const auto& mod : stateOf(L).host.inside().mods) {
        if (!mod->state) continue;
        std::vector<int>& theirs = mod->state->markers;
        theirs.erase(std::remove(theirs.begin(), theirs.end(), id), theirs.end());
    }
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
    const char* const wanted = "\"waypoint\", \"friendly\", \"objective\", \"safehouse\", \"own\" or the hash of a blip style";
    uint32_t style = 0;
    if (lua_type(L, i) == LUA_TNUMBER) {
        style = static_cast<uint32_t>(intArg(L, i));
    } else if (!lua_isnoneornil(L, i)) {
        const std::string name = lua_type(L, i) == LUA_TSTRING ? lua_tostring(L, i) : "";
        if (name == "own") return kOwnMarker;  // a place the player marked: looks as an objective, and waits at the edge of the menu's minimap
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

int vhMapPlaces(lua_State* L) {  // vh.map_places(key, {{name =, x =, y = [, icon, colour, group, inside, note]}, ...} or nil) -> bool
    const std::string word = textArg(L, 1);
    const bool gives = !lua_isnoneornil(L, 2);
    if (word.empty() || word.size() > 100) badArg(L, 1, "a word of 1 to 100 letters");
    if (gives) tableArg(L, 2);
    Game& game = gameFor(L);
    ModState& m = stateOf(L);
    const lua_Integer count = gives ? luaL_len(L, 2) : 0;
    std::vector<Game::MapPlace> list;
    list.reserve(static_cast<size_t>(std::clamp<lua_Integer>(count, 0, Game::kPlacesMost)));
    for (lua_Integer i = 1; i <= std::min<lua_Integer>(count, Game::kPlacesMost); ++i) {
        const int n = static_cast<int>(i);
        if (lua_geti(L, 2, i) != LUA_TTABLE) refuse(L, "place %d has to be a table {name =, x =, y =}", n);
        const int t = lua_gettop(L);
        Game::MapPlace p;
        const auto number = [&](const char* key) {
            int good = 0;
            lua_getfield(L, t, key);
            const auto v = static_cast<float>(lua_tonumberx(L, -1, &good));
            if (!good) refuse(L, "place %d: %s has to be a number", n, key);
            return lua_pop(L, 1), v;
        };
        p.x = number("x"), p.y = number("y");
        p.name = textField(L, t, "name", 60), p.group = textField(L, t, "group", 40), p.note = textField(L, t, "note", 80), p.inside = truthField(L, t, "inside");
        for (std::string* text : {&p.name, &p.group, &p.note})
            std::replace_if(text->begin(), text->end(), [](char c) { return static_cast<unsigned char>(c) < ' '; }, ' ');  // each is one line on the map
        if (const std::string icon = textField(L, t, "icon", 40, "pin"); (p.icon = vhplace::find(icon)) < 0) refuse(L, "place %d: there is no symbol \"%s\"", n, icon.c_str());
        const std::string colour = textField(L, t, "colour", 40, "light_blue");
        const vhmarker::Colour* const is = vhmarker::colourNamed(colour);
        if (!is) refuse(L, "place %d: there is no colour \"%s\"", n, colour.c_str());
        p.colour = static_cast<int>(is - vhmarker::kColours);
        list.push_back(std::move(p));
        lua_settop(L, t - 1);
    }
    if (count > static_cast<lua_Integer>(Game::kPlacesMost)) return lua_pushboolean(L, false), 1;
    if (Tap* tap = purse(L)) tap->line("places", word + ": " + std::to_string(list.size()));
    const std::string key = modIn(L).folder + "\n" + word;
    const bool good = game.mapPlaces(key, list);
    const auto mine = std::find(m.places.begin(), m.places.end(), key);
    if (good && !list.empty() && mine == m.places.end()) m.places.push_back(key);
    if (good && list.empty() && mine != m.places.end()) m.places.erase(mine);
    return lua_pushboolean(L, good), 1;
}

const ApiEntry entries[] = {
    // places with names on the map of the pause menu
    {"map_places", vhMapPlaces, nullptr, "key, places or nil", "bool"},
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
