// Shapes on the screen for this frame (SPEC 1.9), and lights in the world that stay for a while. What stands at no place or has no size is not drawn, and that is no error: a mod
// works such numbers out anew in every frame.
#include "inside.h"

#include <cmath>
#include <cstring>

namespace lh {
namespace {
namespace film = vinco::film;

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
int vhDrawOver(lua_State* L) {  // vh.draw_over([x, y, z]) -> bool: what this mod draws from here on in this frame hangs over that place; without one: no longer
    Game& game = canvasOf(L);
    if (lua_isnoneornil(L, 1)) return giveValue(L, game.drawOver(nullptr)), 1;
    Vector3 p{};
    p.x = numberAt(L, 1), p.y = numberAt(L, 2), p.z = numberAt(L, 3);
    return giveValue(L, finite({p.x, p.y, p.z}) && game.drawOver(&p)), 1;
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
        a.turn = truth("turn"), a.glow = std::clamp(number("turn", 1.f), 0.f, 1.f), a.hover = truth("hover"), a.light = truth("light");
        const std::string style = word("style");
        a.style = style == "arrow" ? 1 : style == "goal" ? 2 : 0;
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

// ---- lights. The hook holds one list, so those of all mods are handed on together: with the longest time any of them has left, and lightsOver
// takes out whose own time is over.
template <class Which> bool takeOut(std::vector<ModState::Lights>& from, Which which) {
    const auto rest = std::remove_if(from.begin(), from.end(), which);
    const bool any = rest != from.end();
    return from.erase(rest, from.end()), any;
}
bool shineAll(Host::Inside& in, uint32_t* frames, uint32_t* missed) {
    const uint64_t now = in.game.ticks();
    std::vector<Game::HeldLight> all;
    uint64_t until = now;
    for (const auto& mod : in.mods) {
        if (!mod->state) continue;
        for (const auto& of : mod->state->lights) all.insert(all.end(), of.list.begin(), of.list.end()), until = std::max(until, of.until);
    }
    return in.game.holdLights(all, static_cast<int>(until - now), frames, missed);
}
int vhHoldLights(lua_State* L) {  // vh.hold_lights({{x =, y =, z = [, r, g, b, range, intensity]}, ...} [, ms = 500]) -> ok, frames, missed
    tableArg(L, 1);
    const auto ms = static_cast<uint64_t>(intOr(L, 2, 500, 1, 1000));
    Game& game = gameFor(L);
    ModState& m = stateOf(L);
    Host::Inside& in = m.host.inside();
    std::vector<Game::HeldLight> list;
    bool good = true;  // a number outside of its bounds: no light, and no error, as for all that is drawn
    const lua_Integer count = luaL_len(L, 1);
    for (lua_Integer i = 1; i <= std::min<lua_Integer>(count, Game::kLightsMost); ++i) {
        lua_geti(L, 1, i);
        const int t = lua_gettop(L);
        const auto part = [&](const char* key, float usual, bool needed, float least, float most) {
            if (lua_getfield(L, t, key) == LUA_TNIL && !needed) return lua_pop(L, 1), usual;
            int number = 0;
            const auto v = static_cast<float>(lua_tonumberx(L, -1, &number));
            if (!number) refuse(L, "light %d: %s has to be a number", static_cast<int>(i), key);
            lua_pop(L, 1);
            good = good && std::isfinite(v) && v >= least && v <= most;
            return good ? v : usual;
        };
        if (!lua_istable(L, t)) refuse(L, "light %d has to be a table {x =, y =, z =}", static_cast<int>(i));
        Game::HeldLight l;
        l.x = part("x", 0, true, -1e6f, 1e6f), l.y = part("y", 0, true, -1e6f, 1e6f), l.z = part("z", 0, true, -1e6f, 1e6f);
        l.r = static_cast<int>(std::lround(part("r", 255, false, 0, 255))), l.g = static_cast<int>(std::lround(part("g", 255, false, 0, 255)));
        l.b = static_cast<int>(std::lround(part("b", 255, false, 0, 255)));
        l.range = part("range", l.range, false, 0, 60), l.intensity = part("intensity", l.intensity, false, 0, 100000);
        list.push_back(l);
        lua_settop(L, t - 1);
    }
    const std::string part = partOf(L);  // the parts of a bundle are one mod, but none knows of the lights of the others
    const auto own = [&](const ModState::Lights& of) { return of.part == part; };
    size_t others = 0;
    for (const auto& mod : in.mods) {
        if (!mod->state) continue;
        for (const auto& of : mod->state->lights) others += mod->state.get() == &m && own(of) ? 0 : of.list.size();
    }
    uint32_t frames = 0, missed = 0;
    if (!good || static_cast<uint64_t>(count) + others > Game::kLightsMost) return lua_pushboolean(L, false), giveValue(L, 0), giveValue(L, 0), 3;  // what shone goes on
    if (Tap* tap = purse(L)) tap->line("lights", std::to_string(list.size()) + " for " + std::to_string(ms) + " ms");
    takeOut(m.lights, own);
    if (!list.empty()) m.lights.push_back({part, std::move(list), game.ticks() + ms});
    good = shineAll(in, &frames, &missed);
    if (!good) takeOut(m.lights, own);
    return lua_pushboolean(L, good), giveValue(L, frames), giveValue(L, missed), 3;
}

// ---- a camera of the mod's own, that the player steers. It is held as the lights are: for a moment, and asked for again in time -----------
// vh.hold_camera({x, y, z, pitch, yaw, lens, middle, reach, speed, move, turn} [, ms = 500]) -> state; or nil, why      vh.hold_camera(nil): back
int vhHoldCamera(lua_State* L) {
    Game& game = gameFor(L);
    ModState& m = stateOf(L);
    const std::string whose = m.mod.folder + "/" + partOf(L);
    if (lua_isnoneornil(L, 1)) {
        if (m.camera == whose) m.camera.clear(), game.cameraBack(whose);
        if (Tap* tap = purse(L)) tap->line("camera", "back");
        return giveNil(L);
    }
    tableArg(L, 1);
    const int ms = static_cast<int>(intOr(L, 2, 500, 1, 1000));
    Game::CameraWish wish;
    wish.whose = whose;
    wish.at = vectorArg(L, 1), wish.middle = wish.at;
    if (lua_getfield(L, 1, "middle") != LUA_TNIL) wish.middle = vectorArg(L, -1);
    lua_pop(L, 1);
    if (!finite({wish.at.x, wish.at.y, wish.at.z, wish.middle.x, wish.middle.y, wish.middle.z})) return giveNil(L), giveValue(L, "no such place"), 2;
    const auto yes = [L](const char* key) {  // left out: on
        const bool on = lua_getfield(L, 1, key) == LUA_TNIL || lua_toboolean(L, -1);
        return lua_pop(L, 1), on;
    };
    wish.pitch = std::clamp(numberField(L, 1, "pitch", 0.f), -1.55f, 1.55f), wish.yaw = numberField(L, 1, "yaw", 0.f);
    wish.lens = std::clamp(numberField(L, 1, "lens", 50.f), 10.f, 120.f);
    wish.reach = std::clamp(numberField(L, 1, "reach", 30.f), 1.f, 200.f), wish.speed = std::clamp(numberField(L, 1, "speed", 3.f), 0.2f, 10.f);
    wish.move = yes("move"), wish.turn = yes("turn"), wish.jump = truthField(L, 1, "jump");
    Game::CameraNow now;
    std::string why;
    if (!game.holdCamera(wish, ms, &now, &why)) return m.camera == whose ? m.camera.clear() : void(), giveNil(L), giveValue(L, why), 2;
    m.camera = whose;
    if (Tap* tap = purse(L)) tap->line("camera", "for " + std::to_string(ms) + " ms");
    lua_createtable(L, 0, 9);
    giveField(L, "x", now.at.x), giveField(L, "y", now.at.y), giveField(L, "z", now.at.z);
    giveField(L, "pitch", now.pitch), giveField(L, "yaw", now.yaw), giveField(L, "lens", now.lens);
    giveField(L, "turned_pitch", now.turnedPitch), giveField(L, "turned_yaw", now.turnedYaw), giveField(L, "shown", now.shown);
    return 1;
}

// A ride as vh.play_camera and vh.camera_path take it: {points = {{x, y, z, pitch, yaw, lens, world, ms}, ...}, soft, even, hand}. What cannot be a ride is an answer and
// no error (film_core.h, wrong()); only a point that is no table with a place is a mistake in the mod.
film::Ride rideArg(lua_State* L, int i) {
    tableArg(L, i);
    film::Ride ride;
    ride.soft = lua_getfield(L, i, "soft") == LUA_TNIL || lua_toboolean(L, -1);
    ride.even = truthField(L, i, "even"), ride.hand = std::clamp(numberField(L, i, "hand", 0.f), 0.f, 1.f);
    if (lua_getfield(L, i, "points") != LUA_TTABLE) refuse(L, "the ride needs points = {{x =, y =, z =}, ...}");
    const int list = lua_gettop(L);
    for (lua_Integer n = 1, count = std::min<lua_Integer>(luaL_len(L, list), film::kPointsMost + 1); n <= count; ++n) {
        lua_geti(L, list, n);
        const int t = lua_gettop(L);
        if (!lua_istable(L, t)) refuse(L, "point %d has to be a table {x =, y =, z =}", static_cast<int>(n));
        const auto number = [&](const char* key, float usual, bool needed = false) {
            int is = 0;
            const bool none = lua_getfield(L, t, key) == LUA_TNIL && !needed;
            const auto v = static_cast<float>(lua_tonumberx(L, -1, &is));
            if (!none && !is) refuse(L, "point %d: %s has to be a number", static_cast<int>(n), key);
            return lua_pop(L, 1), none ? usual : v;
        };
        film::Point p;
        p.at = Vector3{number("x", 0, true), number("y", 0, true), number("z", 0, true), 0.f};
        p.pitch = number("pitch", 0.f), p.yaw = number("yaw", 0.f), p.lens = number("lens", 50.f), p.world = number("world", 1.f);
        const float ms = number("ms", 2000.f);
        p.ms = ms >= 0.f && ms <= 1e6f ? static_cast<int>(std::lround(ms)) : 0;  // nan is none either
        ride.points.push_back(p);
        lua_settop(L, list);
    }
    return lua_settop(L, list - 1), ride;
}
// quiet = true, or shows = "nothing", "displays", "all". Without either: as it is.
film::Shows showsField(lua_State* L, int t) {
    const std::string word = textField(L, t, "shows", 16);
    if (word.empty()) return truthField(L, t, "quiet") ? film::Shows::nothing : film::Shows::asItIs;
    if (word == "nothing") return film::Shows::nothing;
    if (word == "displays") return film::Shows::displays;
    if (word == "all") return film::Shows::all;
    refuse(L, "shows is \"nothing\", \"displays\" or \"all\", not \"%s\"", word.c_str());
    return film::Shows::asItIs;
}
int vhPlayCamera(lua_State* L) {  // vh.play_camera(ride [, ms = 500]) -> state; or nil, why      (true [, ms]): goes on      (nil): back
    Game& game = gameFor(L);
    ModState& m = stateOf(L);
    const std::string whose = m.mod.folder + "/" + partOf(L);
    if (lua_isnoneornil(L, 1)) {
        if (m.camera == whose) m.camera.clear(), game.cameraBack(whose);
        if (Tap* tap = purse(L)) tap->line("ride", "back");
        return giveNil(L);
    }
    const int ms = static_cast<int>(intOr(L, 2, 500, 1, 1000));
    const bool on = lua_isboolean(L, 1) && lua_toboolean(L, 1);
    Game::RideWish wish;
    if (!on) {
        wish.ride = rideArg(L, 1);
        wish.bars = numberField(L, 1, "bars", 0.f), wish.shows = showsField(L, 1);
        if (!(wish.bars > 1.f && wish.bars < 4.f)) wish.bars = 0.f;
        const float from = numberField(L, 1, "from", 1.f), wait = numberField(L, 1, "wait", 0.f);
        wish.from = from >= 1.f && from <= 100.f ? static_cast<int>(from) - 1 : 0;
        wish.wait = wait > 0.f ? static_cast<int>(std::min(wait, 2000.f)) : 0;
    }
    Game::RideNow now;
    std::string why;
    if (!game.playCamera(whose, on ? nullptr : &wish, ms, &now, &why)) return giveNil(L), giveValue(L, why), 2;  // a camera the mod holds stays with it
    m.camera = whose;
    if (Tap* tap = purse(L); tap && !on) tap->line("ride", std::to_string(wish.ride.points.size()) + " points, " + std::to_string(now.total) + " ms");
    lua_createtable(L, 0, 10);
    giveField(L, "at", now.ms), giveField(L, "total", now.total);
    giveField(L, "x", now.at.x), giveField(L, "y", now.at.y), giveField(L, "z", now.at.z);
    giveField(L, "pitch", now.pitch), giveField(L, "yaw", now.yaw), giveField(L, "lens", now.lens);
    giveField(L, "shown", now.shown), giveField(L, "done", now.done);
    return 1;
}
int vhCameraPath(lua_State* L) {  // vh.camera_path(ride [, steps = 60]) -> {total, times, places}; or nil, why. Arithmetic only
    gameFor(L);  // refuses for a mod that is off
    const film::Ride ride = rideArg(L, 1);
    const int steps = static_cast<int>(intOr(L, 2, 60, 1, 200));
    if (const std::string why = film::wrong(ride, ride.points.empty() ? Vector3{} : ride.points[0].at, 2.f * Game::kRideReach); !why.empty()) return giveNil(L), giveValue(L, why), 2;
    film::Path path;
    path.set(ride);
    lua_createtable(L, 0, 3);
    giveField(L, "total", static_cast<int>(std::lround(path.ms())));
    lua_createtable(L, static_cast<int>(ride.points.size()), 0);
    for (size_t i = 0; i < ride.points.size(); ++i) giveValue(L, static_cast<int>(std::lround(path.msOf(i)))), lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    lua_setfield(L, -2, "times");
    lua_createtable(L, steps + 1, 0);
    for (int i = 0; i <= steps; ++i) {
        const double ms = path.ms() * i / steps;
        const film::Shot s = path.at(ms);
        lua_createtable(L, 0, 4);
        giveField(L, "x", s.at.x), giveField(L, "y", s.at.y), giveField(L, "z", s.at.z), giveField(L, "ms", static_cast<int>(std::lround(ms)));
        lua_rawseti(L, -2, i + 1);
    }
    return lua_setfield(L, -2, "places"), 1;
}

const ApiEntry entries[] = {
    {"world_to_screen", vhWorldToScreen, nullptr, "x, y, z", "sx, sy; or nil"},
    {"draw_over", vhDrawOver, nullptr, "[x, y, z]", "bool"},
    {"draw_as", vhDrawAs, nullptr, "kind", "nothing"},
    {"draw_rect", vhDrawRect, nullptr, "x, y, w, h, rgba", "nothing"},
    {"draw_text", vhDrawText, nullptr, "text, x, y, size, rgba, [align = 0]", "nothing"},
    {"draw_icon", vhDrawIcon, nullptr, "name, x, y, size, rgba, [plate = 0]", "bool"},
    {"draw_mark", vhDrawMark, nullptr, "x, y, size, angle, rgba", "nothing"},
    {"draw_arrow", vhDrawArrow, nullptr, "x, y, size, angle, [opacity = 1]", "nothing"},
    {"draw_arrow3d", vhDrawArrow3d, nullptr, "x, y, z, heading, [{size, opacity, pitch, height, lead, color, turn, hover, light, style}]", "nothing"},
    {"hold_lights", vhHoldLights, "natives", "lights, [ms = 500]", "bool, frames, missed"},
    {"hold_camera", vhHoldCamera, "natives", "camera or nil, [ms = 500]", "{x, y, z, pitch, yaw, lens, turned_pitch, turned_yaw, shown}; or nil, why"},
    {"play_camera", vhPlayCamera, "natives", "ride or true or nil, [ms = 500]", "{at, total, x, y, z, pitch, yaw, lens, shown, done}; or nil, why"},
    {"camera_path", vhCameraPath, nullptr, "ride, [steps = 60]", "{total, times, places}; or nil, why"},
};

}  // namespace

void lightsOver(Host::Inside& in) {
    bool gone = false;
    for (const auto& mod : in.mods)
        if (mod->state && takeOut(mod->state->lights, [&](const ModState::Lights& of) { return in.game.ticks() >= of.until; })) gone = true;
    uint32_t frames = 0, missed = 0;
    if (gone && !in.goodbye) shineAll(in, &frames, &missed);
}

ApiChapter drawApi() { return {"Drawing", entries, std::size(entries)}; }

}  // namespace lh
