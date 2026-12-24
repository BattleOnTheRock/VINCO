// How the interface is put together, without a game (2026-12-24): which displays belong to which set, where each stands when nobody has
// moved it, and what stays in the middle. Used by the widgets themselves (game_state.inc), by "Arrange widgets" and by the setup assistant
// (launch_ui.h). Screen fractions, x of the width and y of the height. tests/layouttest.cpp includes this file alone.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace vhlayout {
enum Widget { WEATHER, SPEEDO, NAV, STORY, MOD_METERS, STATUS, WANTED, WEAPON, MONEY, COMPASS, MIRROR, FLIGHT, ACTION, CABIN, CARRIED, CLOCK, FINDS, MINIMAP, RADIO, kCount };
struct Size { float w = 0.f, h = 0.f; };
struct Spot { float x = 0.f, y = 0.f; bool mid = false; };  // MID: it is centred, whatever its width; x is only where that is now
using On = std::array<bool, kCount>;
using Sizes = std::array<Size, kCount>;
using Spots = std::array<Spot, kCount>;

constexpr float kEdgeX = 0.012f, kEdgeY = 0.021f, kGapX = 0.0060f, kGapY = 0.0107f;  // the same gap both ways on a 16:9 screen
constexpr float kTopY = 0.010f;     // the compass hugs the upper edge
constexpr float kMidCatch = 0.030f;  // the magnet: a widget let go this near to the middle stands in the middle
inline float midX(float w) { return 0.5f - w / 2.f; }
inline bool nearMid(float x, float w) { return std::fabs(x + w / 2.f - 0.5f) <= kMidCatch; }

// How large each is at 100 percent, the largest it can be: the compass with the street under it, the money with loot, the status with six
// bars and two lines of signs, six guns, three finds, a cabin with a trailer, the map with its line, the real mirror (a drawn one is flatter
// and a little wider). For whoever has no game to ask (the setup assistant, the tests); the menu takes the real boxes, and the release test
// case "Interface" compares the two. They are shares of the screen, as the menu draws them: on 21:9 and on 4:3 the same ones.
constexpr Sizes kFull = {{{.135f, .108f}, {.121f, .215f}, {.235f, .0766f}, {.150f, .098f}, {.128f, .161f}, {.128f, .2305f}, {.118f, .058f}, {.132f, .074f}, {.108f, .0685f}, {.300f, .0775f},
                          {.195f, .1290f}, {.176f, .112f}, {.150f, .0455f}, {.150f, .085f}, {.150f, .140f}, {.116f, .040f}, {.150f, .0825f}, {.135f, .270f}, {.190f, .074f}}};
inline Sizes sizes(float scale = 1.f, float wider = 1.f) {  // WIDER: the widths alone
    Sizes s = kFull;
    for (Size& k : s) k.w *= scale * wider, k.h *= scale;
    return s;
}

// What else has a say in it: two rows of the menu that are older than these rules, and the game's own minimap.
enum Corner { TOP_RIGHT, TOP_LEFT, BOTTOM_RIGHT, BOTTOM_LEFT, BY_ITSELF };  // "Widget position" of the weather
enum Dial { DIAL_RIGHT, DIAL_MIDDLE, DIAL_SIDE };                          // "Speedometer position"
struct Ground { bool gameMap = false; int weather = BY_ITSELF, speedo = DIAL_RIGHT; };
struct Area { float x, y, w, h; };
constexpr Area kGameMap = {0.0125f, 0.776f, 0.1594f, 0.191f};  // the game's own minimap at the bottom left, measured in its pictures
constexpr float kBesideGameMap = 0.181f;
inline bool onGameMap(float x, float y, float w, float h) {
    return x < kGameMap.x + kGameMap.w && kGameMap.x < x + w && y < kGameMap.y + kGameMap.h && kGameMap.y < y + h;
}

// Where each stands by itself. A corner is a stack: what is on moves up, what is off leaves no hole. Every widget gets a place, also one that
// is off: the one it would have if it alone were added.
//   top left     weather, clock                      top middle     compass, mirror, wanted
//   top right    money, weapon, carried, finds       bottom middle  navigation, and what the body does above it
//   bottom left  minimap, the status beside it (the news of the menu stand above them), the story values above the status
//   bottom right speedometer, flight and boat beside it, radio and cabin above it
// With the game's own minimap on the screen ours and the status stand beside that one; with both maps the status stands above them.
inline Spot spotOf(int widget, const On& on, const Sizes& size, const Ground& ground = {}) {
    constexpr int kNone = -1;
    const auto is = [&](int k) { return k != kNone && (k == widget || on[static_cast<size_t>(k)]); };
    const auto wide = [&](int k) { return size[static_cast<size_t>(k)].w; };
    const auto tall = [&](int k) { return size[static_cast<size_t>(k)].h; };
    const auto down = [&](std::initializer_list<int> stack, float y) {  // from the upper edge
        for (const int k : stack) {
            if (k == widget) break;
            if (is(k)) y += tall(k) + kGapY;
        }
        return y;
    };
    const auto up = [&](std::initializer_list<int> stack, float bottom) {  // from the lower edge
        for (const int k : stack) {
            if (k == widget) break;
            if (is(k)) bottom -= tall(k) + kGapY;
        }
        return bottom - tall(widget);
    };
    const int sky = ground.weather >= TOP_RIGHT && ground.weather < BY_ITSELF ? ground.weather : TOP_LEFT;
    const auto skyIn = [&](int corner) { return sky == corner ? static_cast<int>(WEATHER) : kNone; };
    const int dial = ground.speedo == DIAL_RIGHT ? static_cast<int>(SPEEDO) : kNone;  // in the corner at the bottom right
    const float low = 1.f - kEdgeY, w = wide(widget), right = 1.f - kEdgeX - w;
    const auto bottomLeft = [&]() -> Spot {
        const bool two = ground.gameMap && is(MINIMAP);
        const float beside = two ? kEdgeX : ground.gameMap ? kBesideGameMap : kEdgeX + (is(MINIMAP) ? wide(MINIMAP) + kGapX : 0.f);
        const float foot = two ? std::min(kGameMap.y, low - tall(MINIMAP)) - kGapY : low;
        return {beside, up({STATUS, MOD_METERS, STORY, skyIn(BOTTOM_LEFT)}, foot)};
    };
    switch (widget) {
        case WEATHER:
            if (sky == TOP_LEFT) return {kEdgeX, kEdgeY};
            if (sky == TOP_RIGHT) return {right, kEdgeY};
            if (sky == BOTTOM_LEFT) return bottomLeft();
            return {right, up({is(dial) ? dial : static_cast<int>(FLIGHT), RADIO, CABIN, WEATHER}, low)};
        case CLOCK: return {kEdgeX, down({skyIn(TOP_LEFT), CLOCK}, kEdgeY)};
        case MONEY: case WEAPON: case CARRIED: case FINDS: return {right, down({skyIn(TOP_RIGHT), MONEY, WEAPON, CARRIED, FINDS}, kEdgeY)};
        case COMPASS: case MIRROR: case WANTED: return {midX(w), down({COMPASS, MIRROR, WANTED}, kTopY), true};
        case NAV: case ACTION: return {midX(w), up({ground.speedo == DIAL_MIDDLE ? static_cast<int>(SPEEDO) : kNone, NAV, ACTION}, low), true};
        case MINIMAP: return {ground.gameMap ? kBesideGameMap : kEdgeX, low - tall(MINIMAP)};
        case SPEEDO:
            if (ground.speedo == DIAL_MIDDLE) return {midX(w), low - tall(SPEEDO), true};
            if (ground.speedo == DIAL_SIDE) return {right, 0.550f - tall(SPEEDO) / 2.f};
            return {right, low - tall(SPEEDO)};
        case FLIGHT: return {right - (is(dial) ? wide(SPEEDO) + kGapX : 0.f), low - tall(FLIGHT)};
        case RADIO: case CABIN: return {right, up({is(dial) ? dial : static_cast<int>(FLIGHT), RADIO, CABIN}, low)};
        default: return bottomLeft();
    }
}
inline bool covers(const Spot& a, const Size& as, const Spot& b, const Size& bs) {
    constexpr float kTouch = 0.0005f;  // side by side is not on each other
    return a.x + kTouch < b.x + bs.w && b.x + kTouch < a.x + as.w && a.y + kTouch < b.y + bs.h && b.y + kTouch < a.y + as.h;
}
// The same with widgets that have a place of their own (OWN, at PLACES): they are in no stack, and what stands by itself goes out of their
// way, away from the edge it stands at, and beside them when that side is full. Who comes first keeps his place.
inline Spots settle(const On& on, const Sizes& size, const Ground& ground, const On& own, const Spots& places) {
    constexpr int kFirst[kCount] = {COMPASS, SPEEDO, STATUS, MONEY, WEAPON, NAV, MINIMAP, MIRROR, WANTED, WEATHER, CLOCK, MOD_METERS, STORY, CARRIED, FLIGHT, RADIO, ACTION, FINDS, CABIN};
    On stacks = on, stands{};
    for (size_t k = 0; k < kCount; ++k)
        if (own[k]) stacks[k] = false, stands[k] = on[k];
    Spots s = places;
    for (const int k : kFirst) {
        const size_t i = static_cast<size_t>(k);
        if (own[i]) continue;
        const Spot by = spotOf(k, stacks, size, ground);
        s[i] = by;
        if (!on[i]) continue;
        const auto free = [&](Spot at, float way) {  // the next free place that way, or y below 0
            for (int round = 0; round <= kCount; ++round) {
                if (at.y < 0.f || at.y + size[i].h > 1.f) break;
                int in = -1;
                for (int j = 0; j < kCount && in < 0; ++j)
                    if (j != k && stands[static_cast<size_t>(j)] && covers(at, size[i], s[static_cast<size_t>(j)], size[static_cast<size_t>(j)])) in = j;
                if (in < 0) return at;
                const Spot& o = s[static_cast<size_t>(in)];
                at.y = way > 0.f ? o.y + size[static_cast<size_t>(in)].h + kGapY : o.y - size[i].h - kGapY;
            }
            return Spot{at.x, -1.f, at.mid};
        };
        const float way = by.y + size[i].h / 2.f < 0.5f ? 1.f : -1.f;
        Spot at = free(by, way);
        if (at.y < 0.f) at = free(by, -way);
        if (at.y < 0.f && !by.mid) {  // full from top to bottom (large widgets): the nearest place beside one of them, towards the middle
            const bool right = by.x + size[i].w / 2.f > 0.5f;
            float nearest = 1.f;
            for (size_t j = 0; j < kCount; ++j) {
                if (!stands[j]) continue;
                const Spot side{right ? s[j].x - size[i].w - kGapX : s[j].x + size[j].w + kGapX, by.y, false};
                const float moved = right ? by.x - side.x : side.x - by.x;
                if (side.x < 0.f || side.x + size[i].w > 1.f || moved <= 0.f || moved >= nearest) continue;
                Spot there = free(side, way);
                if (there.y < 0.f) there = free(side, -way);
                if (there.y >= 0.f) nearest = moved, at = there;
            }
        }
        if (at.y >= 0.f) s[i] = at;  // no room at all: over another rather than nowhere
        stands[i] = true;
    }
    return s;
}
// Where everything stands when nobody has moved anything. With wide widgets a row can be longer than the screen (the bottom one of "Everything"
// from 120 percent on): then the later one steps out of the way.
inline Spots arrange(const On& on, const Sizes& size, const Ground& ground = {}) { return settle(on, size, ground, On{}, Spots{}); }
// A place as it is drawn: all of it on the screen. A display that is higher than when it was put there moves up.
inline Spot whole(const Spot& at, const Size& size) {
    return {std::clamp(at.mid ? midX(size.w) : at.x, 0.f, std::max(0.f, 1.f - size.w)), std::clamp(at.y, 0.f, std::max(0.f, 1.f - size.h)), at.mid};
}
// The game's own minimap is usually hidden: whoever put a display at its place did it for that. When the map comes back, for a mission or for a
// moment, that display stands by itself meanwhile, beside the map; its own place is kept. After five seconds without a mission the map is there
// to stay, and the display goes to its own place whatever is there.
struct MapBack {
    bool away = false;
    unsigned long long since = 0;  // shown without a mission
    bool step(bool map, bool mission, unsigned long long now) {
        if (!map) away = true, since = 0;
        else if (mission) since = 0;
        else if (!since) since = now;
        else if (now - since > 5000) away = false;
        return map && away;
    }
};
// What was put by hand without the real sizes (the setup assistant): of those in OWN, at PLACES, the ones that may stay there. One that lies on
// another display goes back to the place it has by itself. It lies on one that stands by itself when that one has no place free of it: not where
// it stands while everybody is at home, and not where it closes up to when those put by hand are gone from its corner.
// SURE: they stood there before, on the player's own screen. They stay whatever they lie on, and a new one goes back for them.
inline On keepsPlace(const On& on, const Sizes& size, const Ground& ground, On own, const Spots& places, const On& sure = On{}) {
    const Spots home = arrange(on, size, ground);
    Spots at = home, closed{};
    for (size_t k = 0; k < kCount; ++k) {
        own[k] = own[k] && on[k];
        if (!own[k]) continue;
        at[k] = whole(places[k], size[k]);
    }
    for (bool again = true; again;) {
        again = false;
        On stacks = on;
        for (size_t k = 0; k < kCount; ++k) stacks[k] = on[k] && !own[k];
        for (size_t k = 0; k < kCount; ++k) closed[k] = spotOf(static_cast<int>(k), stacks, size, ground);
        const auto lies = [&](size_t k, size_t j) {
            if (own[j]) return covers(at[k], size[k], at[j], size[j]);
            return covers(at[k], size[k], home[j], size[j]) && covers(at[k], size[k], closed[j], size[j]);
        };
        for (size_t k = 0; k < kCount && !again; ++k)
            for (size_t j = 0; j < kCount && own[k] && !sure[k]; ++j)
                if (j != k && on[j] && lies(k, j)) own[k] = false, again = true;
    }
    return own;
}
// A widget with a place of its own (AT, NOW large) becomes TO large. It grows away from the edge it is nearer to, so that it does not
// wander when it is made larger and smaller again; one in the middle stays there.
inline Spot resized(const Spot& at, const Size& now, const Size& to) {
    const float x = at.mid ? midX(to.w) : at.x + now.w / 2.f > 0.5f ? at.x + now.w - to.w : at.x;
    const float y = at.y + now.h / 2.f > 0.5f ? at.y + now.h - to.h : at.y;
    return {std::clamp(x, 0.f, std::max(0.f, 1.f - to.w)), std::clamp(y, 0.f, std::max(0.f, 1.f - to.h)), at.mid};
}

// ---- one home for each value ------------------------------------------------------------------------------------------------------------
// The same value never stands on the screen twice. Who shows it is the first of these that is on; the others leave it out:
//   hunger, thirst, rest, blood, other values of mods   status, else the mod meters (they are never on together)
//   Together, Jason, Lucia                              status (folded out), else the story meters
//   fuel                                                speedometer, else status or mod meters
//   time of day                                         clock, else weather, else compass
//   street                                              compass, else minimap (the navigation names the street to turn into)
//   next turn                                           navigation, else minimap
//   song and station                                    radio, else cabin
//   stamina while swimming or climbing                  status, else the action widget (air and height only that one)
//   speed limit, belt                                   speedometer, else the mod that knows it
//   wallet and bank                                     money (the mod Economy shows only its bills then, beside it)
//   stars                                               wanted, else the status (as a word)
struct Show { bool modMeters, story, clockInWeather, clockInCompass, streetInMap, turnInMap, songInCabin, staminaInAction, fuelInStatus, starsInStatus; };
inline Show homes(const On& on, bool storyOwn, bool streets) {
    const auto is = [&](int k) { return on[static_cast<size_t>(k)]; };
    Show s{};
    s.modMeters = is(MOD_METERS) && !is(STATUS);
    s.story = is(STORY) && (!is(STATUS) || storyOwn);
    s.clockInWeather = !is(CLOCK);
    s.clockInCompass = !is(CLOCK) && !is(WEATHER);
    s.streetInMap = !(is(COMPASS) && streets);
    s.turnInMap = !is(NAV);
    s.songInCabin = !is(RADIO);
    s.staminaInAction = !is(STATUS);
    s.fuelInStatus = !is(SPEEDO);
    s.starsInStatus = !is(WANTED);
    return s;
}

// ---- sets -------------------------------------------------------------------------------------------------------------------------------
// What the setup assistant proposes. "Standard" is for realism: nothing you could not see or feel yourself, so no map on the screen.
enum Set { STANDARD, HELP, GAME, ALL, OWN };  // OWN: something was changed by hand
struct SetInfo { const char *key, *name, *text; };
constexpr SetInfo kSets[] = {
    {"standard", "Standard", "Realistic and calm: your body, your gun, the car, a compass. No minimap: you find your way by street names and turns."},
    {"help", "Standard with help", "The same with a minimap, arrows on the road, markers in the world and warnings."},
    {"game", "Only the game's own", "Nothing of ours on the screen. The game's displays stay as they are."},
    {"all", "Everything", "Every display there is. What is shown when stays calm by itself."},
};
struct Part {  // something to click on the first page
    const char *key, *name, *text;
    int widget;        // or -1: a display of a mod or of the game
    const char* mods;  // the mods it belongs to, each between spaces: "better-life/needs" is a part of a bundle
    bool must;         // there is nothing to show without them; false: it shows less
    unsigned sets;     // bit per Set
};
constexpr unsigned kInS = 1u << STANDARD, kInH = 1u << HELP, kInA = 1u << ALL;
constexpr Part kParts[] = {
    {"status", "Status", "Health, stamina and focus, with hunger, thirst and rest in the same panel.", STATUS, " better-life/needs better-life/injuries ", false, kInS | kInH | kInA},
    {"wanted", "Wanted", "Your stars and whether the police see you.", WANTED, " better-life/police-supremacy ", false, kInS | kInH | kInA},
    {"weapon", "Weapon", "What you hold and what is left in it.", WEAPON, " ", false, kInS | kInH | kInA},
    {"money", "Money", "Wallet and bank, when something changes.", MONEY, " better-life/economy ", false, kInS | kInH | kInA},
    {"compass", "Compass and streets", "Where you look, and the street you are on.", COMPASS, " ", false, kInS | kInH | kInA},
    {"navigation", "Navigation", "The next turn, once you have set a waypoint.", NAV, " ", false, kInS | kInH | kInA},
    {"speedometer", "Speedometer", "Speed, fuel, trip and warning lights at the wheel.", SPEEDO, " better-life/car-care ", false, kInS | kInH | kInA},
    {"flight", "Flight and boat", "Horizon, height and depth at the controls.", FLIGHT, " ", false, kInS | kInH | kInA},
    {"action", "Swim, climb and fall", "Air, strength and height, only when it counts.", ACTION, " ", false, kInS | kInH | kInA},
    {"finds", "Finds", "What came into your bag, for a few seconds.", FINDS, " ", false, kInS | kInH | kInA},
    {"radio", "Radio", "The song your own station plays, when it changes.", RADIO, " ", false, kInS | kInH | kInA},
    {"minimap", "Minimap", "Streets, your route and who matters around you.", MINIMAP, " ", false, kInH | kInA},
    {"mirror", "Rear view", "A mirror at the wheel. Costs some frames.", MIRROR, " ", false, kInA},
    {"weather", "Weather", "The weather now and next, and the time.", WEATHER, " ", false, kInH | kInA},
    {"clock", "Clock", "The time in the game, nothing else.", CLOCK, " ", false, 0},
    {"carried", "Carried weapons", "All your guns and rounds, when you change them.", CARRIED, " ", false, kInH | kInA},
    {"cabin", "Cabin", "Who sits where, and what you tow.", CABIN, " ", false, kInA},
    {"arrows", "Arrows on the road", "Your route drawn on the street.", -1, " better-life/route-arrows ", true, kInH | kInA},
    {"markers", "Markers in the world", "Shops, garages and work, where they are.", -1, " better-life/map-markers ", true, kInH | kInA},
    {"threats", "Danger arrows", "Where you are shot at from.", -1, " better-life/threat-arrows ", true, kInH | kInA},
    {"bars", "Health bars of enemies", "Over the heads of those who fight you.", -1, " better-life/enemy-bars ", true, kInA},
    {"gamehud", "The game's own displays away", "Ours stand in for them. In missions they come back, because only they show the objective.", -1, " better-life/gamehud ", true, kInS | kInH | kInA},
};
constexpr int kPartCount = static_cast<int>(sizeof(kParts) / sizeof(kParts[0]));
using Choice = std::array<bool, static_cast<size_t>(kPartCount)>;
inline Choice choiceOf(int set) {
    Choice c{};
    for (int i = 0; i < kPartCount; ++i) c[static_cast<size_t>(i)] = set >= 0 && set < OWN && (kParts[i].sets & (1u << set)) != 0;
    return c;
}
inline int setOf(const Choice& c) {
    for (int s = 0; s < OWN; ++s) if (choiceOf(s) == c) return s;
    return OWN;
}
inline int partOf(const char* key) {
    for (int i = 0; i < kPartCount; ++i) if (!std::strcmp(kParts[i].key, key)) return i;
    return -1;
}
inline On widgetsOf(const Choice& c) {
    On on{};
    for (int i = 0; i < kPartCount; ++i) if (kParts[i].widget >= 0) on[static_cast<size_t>(kParts[i].widget)] = c[static_cast<size_t>(i)];
    return on;
}
}  // namespace vhlayout
