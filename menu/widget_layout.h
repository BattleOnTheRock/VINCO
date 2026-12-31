// How the interface is put together, without a game (2026-12-24): which displays belong to which set, where each stands when nobody has
// moved it, and what stays in the middle. Used by the widgets themselves (game_state.inc), by "Arrange widgets" and by the setup assistant
// (launch_ui.h). Screen fractions, x of the width and y of the height. tests/layouttest.cpp includes this file alone.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace vhlayout {
enum Widget { WEATHER, SPEEDO, NAV, STORY, MOD_METERS, STATUS, WANTED, WEAPON, MONEY, COMPASS, MIRROR, FLIGHT, ACTION, CABIN, CARRIED, CLOCK, FINDS, MINIMAP, RADIO, TRIP, kCount };
struct Size { float w = 0.f, h = 0.f; };
struct Spot { float x = 0.f, y = 0.f; bool mid = false; };  // MID: it is centred, whatever its width; x is only where that is now
using On = std::array<bool, kCount>;
using Sizes = std::array<Size, kCount>;
using Spots = std::array<Spot, kCount>;

constexpr float kEdgeX = 0.012f, kEdgeY = 0.021f, kGapX = 0.0060f, kGapY = 0.0107f;  // the same gap both ways on a 16:9 screen
constexpr float kClearX = 0.0210f, kClearY = 0.0300f;  // and the wider one between the displays at the wheel: "too squashed" (user, 2026-12-26)
constexpr float kTopY = 0.010f;     // the compass hugs the upper edge
constexpr float kMidCatch = 0.030f;  // the magnet: a widget let go this near to the middle stands in the middle
inline float midX(float w) { return 0.5f - w / 2.f; }
inline bool nearMid(float x, float w) { return std::fabs(x + w / 2.f - 0.5f) <= kMidCatch; }

// How large each is at 100 percent, the largest it can be: the compass with the street under it, the money with loot, the status with six
// bars and two lines of signs, six guns, three finds, a cabin with a trailer, the map with its line, the real mirror (a drawn one is flatter
// and a little wider). For whoever has no game to ask (the setup assistant, the tests); the menu takes the real boxes, and the release test
// case "Interface" compares the two. They are shares of the screen, as the menu draws them: on 21:9 and on 4:3 the same ones.
constexpr Sizes kFull = {{{.135f, .108f}, {.121f, .215f}, {.235f, .0766f}, {.150f, .098f}, {.128f, .161f}, {.128f, .2305f}, {.118f, .058f}, {.132f, .074f}, {.108f, .0685f}, {.300f, .0775f},
                          {.195f, .1290f}, {.176f, .112f}, {.150f, .0455f}, {.150f, .085f}, {.150f, .140f}, {.116f, .040f}, {.150f, .0825f}, {.135f, .270f}, {.190f, .074f}, {.132f, .1240f}}};
enum NavLook { NAV_BANNER, NAV_BAR, NAV_CARD };                    // "Navigation look"
constexpr Size kNavSizes[] = {kFull[NAV], {.330f, .0520f}, {.172f, .1080f}};
constexpr Size kTripSizes[] = {{.082f, .0560f}, kFull[TRIP]};      // small, large
inline Sizes sizes(float scale = 1.f, float wider = 1.f) {  // WIDER: the widths alone
    Sizes s = kFull;
    for (Size& k : s) k.w *= scale * wider, k.h *= scale;
    return s;
}

// What else has a say in it: two rows of the menu that are older than these rules, and the game's own minimap.
enum Corner { TOP_RIGHT, TOP_LEFT, BOTTOM_RIGHT, BOTTOM_LEFT, BY_ITSELF };  // "Widget position" of the weather
enum Dial { DIAL_RIGHT, DIAL_MIDDLE, DIAL_SIDE };                          // "Speedometer position"
struct Ground { bool gameMap = false; int weather = BY_ITSELF, speedo = DIAL_RIGHT; bool gameGun = false, gameHealth = false; int nav = NAV_BANNER; };
struct Area { float x, y, w, h; };
constexpr Area kGameMap = {0.0125f, 0.776f, 0.1594f, 0.191f};  // the game's own minimap at the bottom left, measured in its pictures
constexpr float kBesideGameMap = 0.181f;
constexpr Area kGameGun = {0.935f, 0.024f, 0.052f, 0.082f};  // the game's own rounds and gun at the top right, while you hold one (picture of 2026-12-25)
constexpr float kUnderGameGun = 0.112f;
// The displays at the wheel stand further from each other than the others do.
constexpr bool atWheel(int k) { return k == SPEEDO || k == NAV || k == RADIO || k == TRIP; }
constexpr float gapDown(int a, int b) { return a == NAV || b == NAV ? kClearY : kGapY; }            // below the compass
constexpr float gapUp(int a, int b) { return atWheel(a) && atWheel(b) ? kClearY : kGapY; }
inline bool onGameGun(float x, float y, float w, float h) {
    return x < kGameGun.x + kGameGun.w && kGameGun.x < x + w && y < kGameGun.y + kGameGun.h && kGameGun.y < y + h;
}
// Its own compass at the top, the small letters and the marks (pictures of 2026-12-27). Ours covers the upper part of it, not these. Nothing tells
// the menu whether it is there, so the wanted display always begins below it: an "N" shone through its symbols.
constexpr Area kGameCompass = {0.345f, 0.030f, 0.315f, 0.037f};
constexpr float kUnderGameCompass = 0.069f;
constexpr Area kGameHealth = {0.0327f, 0.0255f, 0.0952f, 0.0155f};  // its bar at the top left, while your health changes or is low (picture of 2026-12-25)
constexpr float kUnderGameHealth = 0.047f;
inline bool onGameHealth(float x, float y, float w, float h) {
    return x < kGameHealth.x + kGameHealth.w && kGameHealth.x < x + w && y < kGameHealth.y + kGameHealth.h && kGameHealth.y < y + h;
}
inline bool onGameMap(float x, float y, float w, float h) {
    return x < kGameMap.x + kGameMap.w && kGameMap.x < x + w && y < kGameMap.y + kGameMap.h && kGameMap.y < y + h;
}

// Where each stands by itself. A corner is a stack: what is on moves up, what is off leaves no hole. Every widget gets a place, also one that
// is off: the one it would have if it alone were added.
//   top left     weather, clock                      top middle     compass, the navigation as a bar, mirror, wanted
//   top right    money, weapon, carried, finds       bottom middle  navigation, and what the body does above it
//   bottom left  minimap, the status beside it (the news of the menu stand above them), the story values above the status
//   bottom right speedometer, trip computer beside it, flight and boat there too (above the trip computer), radio and cabin above the speedometer
// While the game shows the gun in your hand the top right begins below it, and the top left below its bar of your health.
// With the game's own minimap on the screen ours and the status stand beside that one; with both maps the status stands above them.
inline Spot spotOf(int widget, const On& on, const Sizes& size, const Ground& ground = {}) {
    constexpr int kNone = -1;
    const auto is = [&](int k) { return k != kNone && (k == widget || on[static_cast<size_t>(k)]); };
    const auto wide = [&](int k) { return size[static_cast<size_t>(k)].w; };
    const auto tall = [&](int k) { return size[static_cast<size_t>(k)].h; };
    const auto down = [&](std::initializer_list<int> stack, float y) {  // from the upper edge
        int last = kNone;
        for (const int k : stack) {
            if (!is(k)) continue;
            if (last != kNone) y += tall(last) + gapDown(last, k);
            if (k == widget) break;
            last = k;
        }
        return y;
    };
    const auto up = [&](std::initializer_list<int> stack, float bottom) {  // from the lower edge
        int last = kNone;
        for (const int k : stack) {
            if (!is(k)) continue;
            if (last != kNone) bottom -= tall(last) + gapUp(last, k);
            if (k == widget) break;
            last = k;
        }
        return bottom - tall(widget);
    };
    const int sky = ground.weather >= TOP_RIGHT && ground.weather < BY_ITSELF ? ground.weather : TOP_LEFT;
    const auto skyIn = [&](int corner) { return sky == corner ? static_cast<int>(WEATHER) : kNone; };
    const int dial = ground.speedo == DIAL_RIGHT ? static_cast<int>(SPEEDO) : kNone;  // in the corner at the bottom right
    const int first = is(dial) ? dial : static_cast<int>(TRIP), second = is(dial) ? kNone : static_cast<int>(FLIGHT);  // under the radio
    const int bar = ground.nav == NAV_BAR ? static_cast<int>(NAV) : kNone;
    const float roof = ground.gameGun ? kUnderGameGun : kEdgeY;  // where the top right begins
    const float eaves = ground.gameHealth ? kUnderGameHealth : kEdgeY;  // and the top left
    const float low = 1.f - kEdgeY, w = wide(widget), right = 1.f - kEdgeX - w;
    const auto bottomLeft = [&]() -> Spot {
        const bool two = ground.gameMap && is(MINIMAP);
        const float beside = two ? kEdgeX : ground.gameMap ? kBesideGameMap : kEdgeX + (is(MINIMAP) ? wide(MINIMAP) + kGapX : 0.f);
        const float foot = two ? std::min(kGameMap.y, low - tall(MINIMAP)) - kGapY : low;
        return {beside, up({STATUS, MOD_METERS, STORY, skyIn(BOTTOM_LEFT)}, foot)};
    };
    switch (widget) {
        case WEATHER:
            if (sky == TOP_LEFT) return {kEdgeX, eaves};
            if (sky == TOP_RIGHT) return {right, roof};
            if (sky == BOTTOM_LEFT) return bottomLeft();
            return {right, up({first, second, RADIO, CABIN, WEATHER}, low)};
        case CLOCK: return {kEdgeX, down({skyIn(TOP_LEFT), CLOCK}, eaves)};
        case MONEY: case WEAPON: case CARRIED: case FINDS: return {right, down({skyIn(TOP_RIGHT), MONEY, WEAPON, CARRIED, FINDS}, roof)};
        case COMPASS: case MIRROR: return {midX(w), down({COMPASS, bar, MIRROR, WANTED}, kTopY), true};
        case WANTED: return {midX(w), std::max(down({COMPASS, bar, MIRROR, WANTED}, kTopY), kUnderGameCompass), true};
        case NAV: case ACTION:
            if (widget == bar) return {midX(w), down({COMPASS, bar}, kTopY), true};
            return {midX(w), up({ground.speedo == DIAL_MIDDLE ? static_cast<int>(SPEEDO) : kNone, bar == kNone ? static_cast<int>(NAV) : kNone, ACTION}, low), true};
        case MINIMAP: return {ground.gameMap ? kBesideGameMap : kEdgeX, low - tall(MINIMAP)};
        case SPEEDO:
            if (ground.speedo == DIAL_MIDDLE) return {midX(w), low - tall(SPEEDO), true};
            if (ground.speedo == DIAL_SIDE) return {right, 0.550f - tall(SPEEDO) / 2.f};
            return {right, low - tall(SPEEDO)};
        case TRIP: return {right - (is(dial) ? wide(SPEEDO) + kClearX : 0.f), low - tall(TRIP)};
        case FLIGHT: return {right - (is(dial) ? wide(SPEEDO) + (is(TRIP) ? kClearX : kGapX) : 0.f), up({TRIP, FLIGHT}, low)};
        case RADIO: case CABIN: return {right, up({first, second, RADIO, CABIN}, low)};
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
    constexpr int kFirst[kCount] = {COMPASS, SPEEDO, STATUS, MONEY, WEAPON, NAV, TRIP, MINIMAP, MIRROR, WANTED, WEATHER, CLOCK, MOD_METERS, STORY, CARRIED, FLIGHT, RADIO, ACTION, FINDS, CABIN};
    On stacks = on, stands{};
    for (size_t k = 0; k < kCount; ++k)
        if (own[k]) stacks[k] = false, stands[k] = on[k];
    Spots s = places;
    const auto crowds = [&](int k, int j, const Spot& at) {  // on J, or too near to it: two displays at the wheel, both by themselves
        const size_t o = static_cast<size_t>(j), i = static_cast<size_t>(k);
        const bool wide = atWheel(k) && atWheel(j) && !own[o];
        const float x = wide ? kClearX - 0.001f : 0.f, y = wide ? kClearY - 0.001f : 0.f;
        return covers(at, size[i], {s[o].x - x, s[o].y - y}, {size[o].w + 2 * x, size[o].h + 2 * y});
    };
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
                    if (j != k && stands[static_cast<size_t>(j)] && crowds(k, j, at)) in = j;
                const auto game = [&](bool shown, const Area& a) { return in < 0 && shown && covers(at, size[i], {a.x, a.y}, {a.w, a.h}) ? &a : nullptr; };
                const Area* its = game(ground.gameGun, kGameGun);
                if (!its) its = game(ground.gameHealth, kGameHealth);
                if (in < 0 && !its) return at;
                const float top = its ? its->y : s[static_cast<size_t>(in)].y, high = its ? its->h : size[static_cast<size_t>(in)].h;
                const float gap = in >= 0 && !own[static_cast<size_t>(in)] ? gapUp(k, in) : kGapY;
                at.y = way > 0.f ? top + high + gap : top - size[i].h - gap;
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
                const float gap = !own[j] && atWheel(k) && atWheel(static_cast<int>(j)) ? kClearX : kGapX;
                const Spot side{right ? s[j].x - size[i].w - gap : s[j].x + size[j].w + gap, by.y, false};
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
// Does a display you put somewhere make room for the game's own? The game's minimap is usually hidden, and so are the gun and the rounds at the
// top right: whoever put a display there did it for that. As long as the game shows them, however long, that display stands by itself beside or
// below them. Its own place is kept and counts again when they are gone. (Until 2026-12-25 it went back after five seconds and lay on the map.)
inline bool makesRoom(const Spot& at, const Size& size, const Ground& ground) {
    if (at.mid) return false;
    return (ground.gameMap && onGameMap(at.x, at.y, size.w, size.h)) || (ground.gameGun && onGameGun(at.x, at.y, size.w, size.h)) ||
           (ground.gameHealth && onGameHealth(at.x, at.y, size.w, size.h));
}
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
//   distance, average, time and range of the trip       trip computer, else the line of the speedometer
//   wallet and bank                                     money (the mod Economy shows only its bills then, beside it)
//   stars                                               wanted, else the status (as a word)
struct Show { bool modMeters, story, clockInWeather, clockInCompass, streetInMap, turnInMap, songInCabin, staminaInAction, fuelInStatus, starsInStatus, tripInDial; };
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
    s.tripInDial = !is(TRIP);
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
