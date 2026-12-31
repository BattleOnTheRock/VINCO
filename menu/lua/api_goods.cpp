// The game's goods and its kinds of weather, by name. Both functions only read, so they need no permission.
#include "inside.h"

#include "../game/goods_groups.h"

namespace lh {
namespace {

const char* const kGroupWords = [] {  // "food, health, ... or other"
    static std::string words;
    for (int i = 0; i < vinco::goods::kGroupCount; ++i) words += std::string(!i ? "" : i + 1 < vinco::goods::kGroupCount ? ", " : " or ") + vinco::goods::kGroups[i].key;
    return words.c_str();
}();

// vh.goods(group) -> {{hash =, name =, kind =}, ...} in our order. While the game's list is being read: nil, "reading"; else nil and why.
int vhGoods(lua_State* L) {
    const std::string group = lua_type(L, 1) == LUA_TSTRING ? lua_tostring(L, 1) : "";
    if (std::none_of(std::begin(vinco::goods::kGroups), std::end(vinco::goods::kGroups), [&](const vinco::goods::GroupText& g) { return group == g.key; })) badArg(L, 1, kGroupWords);
    std::vector<Game::Good> list;
    std::string why;
    if (!gameFor(L).goods(group, &list, &why)) return lua_pushnil(L), giveValue(L, why), 2;
    return giveList(L, list, [](lua_State* on, const Game::Good& good) {
        lua_createtable(on, 0, 3);
        giveField(on, "hash", good.hash), giveField(on, "name", good.name), giveField(on, "kind", good.kind);
    });
}

// vh.weather_name(hash) -> "Scattered clouds", or nil for a kind of weather we have no words for.
int vhWeatherName(lua_State* L) {
    const uint32_t hash = static_cast<uint32_t>(intArg(L, 1, INT32_MIN, UINT32_MAX));
    const std::string name = gameFor(L).weatherName(hash);
    return name.empty() ? giveNil(L) : (giveValue(L, name), 1);
}

// vh.weather() -> {hash =, name =, next =, next_name =, part =}: what is seen now and what it turns into; nil while it cannot be read.
int vhWeather(lua_State* L) {
    Game& game = gameFor(L);
    Game::Weather w;
    if (!game.weather(&w) || !w.now) return giveNil(L);
    const auto named = [&](const char* key, uint32_t hash) {
        if (const std::string name = game.weatherName(hash); !name.empty()) giveField(L, key, name);
    };
    lua_createtable(L, 0, 5);
    giveField(L, "hash", w.now), named("name", w.now);
    if (w.coming) giveField(L, "next", w.coming), named("next_name", w.coming), giveField(L, "part", w.part);
    return 1;
}

const ApiEntry entries[] = {
    {"goods", vhGoods, nullptr, "group", "list of {hash, name, kind}; or nil, why"},
    {"weather", vhWeather, nullptr, "", "{hash, name, next, next_name, part}; or nil"},
    {"weather_name", vhWeatherName, nullptr, "hash", "text or nil"},
};

}  // namespace

ApiChapter goodsApi() { return {"Goods and weather", entries, std::size(entries)}; }

}  // namespace lh
