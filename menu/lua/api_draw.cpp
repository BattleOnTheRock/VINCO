// Shapes on the screen for this frame (SPEC 1.9). What stands at no place or has no size is not drawn, and that is no error: a mod
// works such numbers out anew in every frame.
#include "inside.h"

#include <cmath>
#include <cstring>

namespace lh {
namespace {

float numberAt(lua_State* L, int i) { return static_cast<float>(numArg(L, i)); }
bool finite(std::initializer_list<float> numbers) {
    return std::all_of(numbers.begin(), numbers.end(), [](float n) { return std::isfinite(n); });
}

// Who draws: the folder of the mod, or the part of a bundle, which is loaded under its own name ("=enemy-bars"). What is shown when
// (hud_scene.h) goes by it.
std::string partOf(lua_State* L) {
    lua_Debug at;
    for (int level = 0; lua_getstack(L, level, &at) && lua_getinfo(L, "S", &at); ++level) {
        if (!std::strcmp(at.source, "=[C]")) continue;
        if (at.source[0] == '=') return at.source + 1;
        break;
    }
    return stateOf(L).mod.folder;
}
Game& canvasOf(lua_State* L) {
    Game& game = gameFor(L);
    game.drawer(partOf(L).c_str(), nullptr);
    return game;
}
int vhDrawAs(lua_State* L) {  // vh.draw_as(kind): what this mod draws in this frame from now on
    const std::string kind = textArg(L, 1);
    if (!gameFor(L).drawer(partOf(L).c_str(), kind.c_str())) refuse(L, "\"display\", \"marker\", \"guide\", \"threat\", \"effect\" or \"warning\", not \"%s\"", cutText(kind, 24).c_str());
    return 0;
}

int vhWorldToScreen(lua_State* L) {  // vh.world_to_screen(x, y, z) -> sx, sy (0..1) or nil
    Vector3 p{};
    p.x = numberAt(L, 1), p.y = numberAt(L, 2), p.z = numberAt(L, 3);
    float sx = 0.f, sy = 0.f;
    if (!gameFor(L).worldToScreen(p, &sx, &sy)) return giveNil(L);
    return giveValue(L, sx), giveValue(L, sy), 2;
}
int vhDrawArrow(lua_State* L) {  // vh.draw_arrow(x, y, size, angle [, opacity = 1])
    const float x = numberAt(L, 1), y = numberAt(L, 2), size = numberAt(L, 3), angle = numberAt(L, 4);
    const float opacity = static_cast<float>(numOr(L, 5, 1.0));
    Game& game = canvasOf(L);
    if (finite({x, y, angle, opacity}) && size > 0.f && size < 0.5f) game.drawArrow(x, y, size, angle, std::clamp(opacity, 0.f, 1.f));
    return 0;
}
int vhDrawMark(lua_State* L) {  // vh.draw_mark(x, y, size, angle, rgba): a slim dart in one colour
    const float x = numberAt(L, 1), y = numberAt(L, 2), size = numberAt(L, 3), angle = numberAt(L, 4);
    const uint32_t rgba = static_cast<uint32_t>(intArg(L, 5));
    Game& game = canvasOf(L);
    if (finite({x, y, angle}) && size > 0.f && size < 0.5f) game.drawMark(x, y, size, angle, rgba);
    return 0;
}
int vhDrawArrow3d(lua_State* L) {  // vh.draw_arrow3d(x, y, z, heading [, {size, opacity, pitch, height, lead, color, turn, hover, light, style}])
    Arrow3d a;
    a.x = numberAt(L, 1), a.y = numberAt(L, 2), a.z = numberAt(L, 3), a.heading = numberAt(L, 4);
    if (lua_istable(L, 5)) {
        const auto number = [L](const char* key, float otherwise) {  // what is not finite counts as missing
            lua_getfield(L, 5, key);
            const float v = lua_isnumber(L, -1) ? static_cast<float>(lua_tonumber(L, -1)) : otherwise;
            lua_pop(L, 1);
            return std::isfinite(v) ? v : otherwise;
        };
        const auto truth = [L](const char* key) {
            lua_getfield(L, 5, key);
            const bool v = lua_toboolean(L, -1) != 0;
            lua_pop(L, 1);
            return v;
        };
        const auto word = [L](const char* key) {
            lua_getfield(L, 5, key);
            const std::string v = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
            lua_pop(L, 1);
            return v;
        };
        a.size = number("size", a.size), a.opacity = number("opacity", a.opacity), a.pitch = number("pitch", a.pitch), a.height = number("height", a.height);
        a.lead = static_cast<int>(std::clamp(number("lead", 0.f), 0.f, 2.f));
        static const char* const colours[] = {"mint", "blue", "amber", "pink", "white"};  // as Arrow3d::color; another name: mint
        const auto colour = std::find(std::begin(colours), std::end(colours), word("color"));
        a.color = colour == std::end(colours) ? 0 : static_cast<int>(colour - colours);
        a.turn = truth("turn"), a.hover = truth("hover"), a.light = truth("light");
        a.style = word("style") == "arrow" ? 1 : 0;
    }
    Game& game = canvasOf(L);
    if (finite({a.x, a.y, a.z, a.heading})) game.drawArrow3d(a);
    return 0;
}
int vhDrawIcon(lua_State* L) {  // vh.draw_icon(name, x, y, size, rgba [, plate rgba]) -> bool: false for a name there is no symbol for
    const std::string name = textArg(L, 1);
    const float x = numberAt(L, 2), y = numberAt(L, 3), size = numberAt(L, 4);
    const uint32_t rgba = static_cast<uint32_t>(intArg(L, 5)), plate = static_cast<uint32_t>(intOr(L, 6, 0));
    Game& game = canvasOf(L);
    return lua_pushboolean(L, finite({x, y}) && size > 0.f && size <= 0.5f && game.drawIcon(name, x, y, size, rgba, plate)), 1;
}
int vhDrawRect(lua_State* L) {  // vh.draw_rect(x, y, w, h, rgba)
    const float x = numberAt(L, 1), y = numberAt(L, 2), w = numberAt(L, 3), h = numberAt(L, 4);
    const uint32_t rgba = static_cast<uint32_t>(intArg(L, 5));
    Game& game = canvasOf(L);
    if (finite({x, y, w, h}) && w > 0.f && h > 0.f) game.drawRect(x, y, w, h, rgba);
    return 0;
}
int vhDrawText(lua_State* L) {  // vh.draw_text(text, x, y, size, rgba [, align = 0 left, 1 centre, 2 right])
    const std::string text = cutText(textArg(L, 1), 120);
    const float x = numberAt(L, 2), y = numberAt(L, 3), size = numberAt(L, 4);
    const uint32_t rgba = static_cast<uint32_t>(intArg(L, 5));
    const int align = static_cast<int>(std::clamp<lua_Integer>(intOr(L, 6, 0), 0, 2));
    Game& game = canvasOf(L);
    if (!text.empty() && finite({x, y}) && size > 0.f && size < 0.2f) game.drawText(text, x, y, size, rgba, align);
    return 0;
}

const ApiEntry entries[] = {
    {"world_to_screen", vhWorldToScreen, nullptr, "x, y, z", "sx, sy; or nil"},
    {"draw_as", vhDrawAs, nullptr, "kind", "nothing"},
    {"draw_rect", vhDrawRect, nullptr, "x, y, w, h, rgba", "nothing"},
    {"draw_text", vhDrawText, nullptr, "text, x, y, size, rgba, [align = 0]", "nothing"},
    {"draw_icon", vhDrawIcon, nullptr, "name, x, y, size, rgba, [plate = 0]", "bool"},
    {"draw_mark", vhDrawMark, nullptr, "x, y, size, angle, rgba", "nothing"},
    {"draw_arrow", vhDrawArrow, nullptr, "x, y, size, angle, [opacity = 1]", "nothing"},
    {"draw_arrow3d", vhDrawArrow3d, nullptr, "x, y, z, heading, [{size, opacity, pitch, height, lead, color, turn, hover, light, style}]", "nothing"},
};

}  // namespace

ApiChapter drawApi() { return {"Drawing", entries, std::size(entries)}; }

}  // namespace lh
