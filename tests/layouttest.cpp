// Where the displays stand by themselves, the magnet to the middle, the sets of the setup assistant and one home for each value
// (menu/widget_layout.h). No game.
#include "../menu/widget_layout.h"

#include <string>

#include "support/check.h"

using namespace vhlayout;

namespace {
std::string faults(const On& on, const Sizes& size, const Ground& ground = {}) {
    const Spots at = arrange(on, size, ground);
    std::string bad;
    for (size_t i = 0; i < kCount; ++i) {
        if (!on[i]) continue;
        if (at[i].x < 0.f || at[i].y < 0.f || at[i].x + size[i].w > 1.f || at[i].y + size[i].h > 1.f) bad += " off the screen " + std::to_string(i);
        if (ground.gameMap && onGameMap(at[i].x, at[i].y, size[i].w, size[i].h)) bad += " on the game's map " + std::to_string(i);
        for (size_t j = 0; j < i; ++j)
            if (on[j] && covers(at[i], size[i], at[j], size[j])) bad += " " + std::to_string(j) + " on " + std::to_string(i);
    }
    return bad;
}
// A good part of all mixtures: the first that covers itself, or nothing.
std::string mixtures(const Sizes& size, const Ground& ground) {
    int covered = 0;
    std::string first;
    for (unsigned bits = 0; bits < (1u << kCount); bits += 7) {
        On on{};
        for (int k = 0; k < kCount; ++k) on[static_cast<size_t>(k)] = (bits >> k & 1u) != 0;
        if (on[STATUS]) on[MOD_METERS] = on[STORY] = false;
        const std::string bad = faults(on, size, ground);
        if (!bad.empty() && ++covered == 1) first = std::to_string(bits) + bad;
    }
    return covered ? std::to_string(covered) + ": " + first : std::string();
}
}  // namespace

int main() {
    const Sizes normal = sizes();
    check("the table of sizes goes by the widgets' numbers", normal[WEATHER].w == .135f && normal[MOD_METERS].h == .161f && normal[COMPASS].w == .300f && normal[CLOCK].h == .040f && normal[RADIO].w == .190f);
    for (int set = 0; set < OWN; ++set) {
        const On on = widgetsOf(choiceOf(set));
        const std::string bad = faults(on, normal);
        check((std::string("nothing covers anything: ") + kSets[set].name).c_str(), bad.empty(), bad);
        check((std::string("a set is known again: ") + kSets[set].name).c_str(), setOf(choiceOf(set)) == set);
    }
    On every{};
    every.fill(true), every[STORY] = every[MOD_METERS] = false;  // those two live in the status
    check("all of them at once", faults(every, normal).empty(), faults(every, normal));
    check("no mixture covers itself", mixtures(normal, {}).empty(), mixtures(normal, {}));
    for (const Ground& g : {Ground{true, BY_ITSELF, DIAL_RIGHT}, Ground{false, TOP_RIGHT, DIAL_RIGHT}, Ground{false, BOTTOM_RIGHT, DIAL_RIGHT}, Ground{false, BOTTOM_LEFT, DIAL_RIGHT},
                            Ground{true, BOTTOM_LEFT, DIAL_RIGHT}, Ground{false, BY_ITSELF, DIAL_MIDDLE}, Ground{true, TOP_LEFT, DIAL_MIDDLE}, Ground{false, BY_ITSELF, DIAL_SIDE}}) {
        const std::string bad = mixtures(normal, g);
        check("nor with the other corners and the game's own minimap", bad.empty(), "map " + std::to_string(g.gameMap) + " weather " + std::to_string(g.weather) + " dial " + std::to_string(g.speedo) + ": " + bad);
    }

    On on = widgetsOf(choiceOf(STANDARD));
    check("Standard has no map on the screen", !on[MINIMAP] && widgetsOf(choiceOf(HELP))[MINIMAP]);
    const Spots at = arrange(on, normal);
    for (const int k : {COMPASS, MIRROR, WANTED, NAV, ACTION}) {
        const Spot s = at[static_cast<size_t>(k)];
        check("stands exactly in the middle", s.mid && std::fabs(s.x + normal[static_cast<size_t>(k)].w / 2.f - 0.5f) < 1e-6f, std::to_string(k));
    }
    check("one that is off has a place too", at[RADIO].x > 0.5f && at[CARRIED].y > at[WEAPON].y);
    const Ground dialInTheMiddle{false, BY_ITSELF, DIAL_MIDDLE};
    check("the speedometer at the bottom centre is one of them", spotOf(SPEEDO, on, normal, dialInTheMiddle).mid && !spotOf(SPEEDO, on, normal).mid);
    check("a weather no row knows stands by itself", spotOf(WEATHER, on, normal, {false, 9, 0}).x == kEdgeX && spotOf(WEATHER, on, normal, {false, -1, 0}).y == kEdgeY);
    {  // with places of their own: nobody's place changes, and what stands by itself goes out of the way
        const Sizes size = normal;
        On all = widgetsOf(choiceOf(HELP)), own{};
        Spots places{};
        check("nobody has one: as arranged", [&] {
            const Spots b = settle(all, size, {}, own, places);
            for (int k = 0; k < kCount; ++k) {
                const Spot x = spotOf(k, all, size), y = b[static_cast<size_t>(k)];
                if (x.x != y.x || x.y != y.y || x.mid != y.mid) return false;
            }
            return true;
        }());
        own[STATUS] = own[MONEY] = own[NAV] = true;
        places[STATUS] = {0.f, .7845f}, places[MONEY] = {.40f, .30f}, places[NAV] = {.3878f, .9234f};
        const Spots s = settle(all, size, {}, own, places);
        check("yours stay", s[STATUS].x == 0.f && s[STATUS].y == .7845f && s[MONEY].x == .40f && s[NAV].y == .9234f);
        check("the map goes above the status that has its corner", !covers(s[MINIMAP], size[MINIMAP], s[STATUS], size[STATUS]) && s[MINIMAP].y + size[MINIMAP].h <= .7845f, std::to_string(s[MINIMAP].y));
        check("the weapon takes the free corner", s[WEAPON].y == kEdgeY);
        check("the action widget goes above the navigation", !covers(s[ACTION], size[ACTION], s[NAV], size[NAV]) && s[ACTION].mid, std::to_string(s[ACTION].y));
        int bad = 0;
        for (unsigned seed = 1; seed < 4000; ++seed) {  // any places at all: the result is on the screen and two by themselves never meet
            On o{}, mine{};
            Spots any{};
            unsigned v = seed * 2654435761u;
            const auto roll = [&v] { v ^= v << 13, v ^= v >> 17, v ^= v << 5; return static_cast<float>(v % 1000u) / 1000.f; };
            for (size_t k = 0; k < kCount; ++k) {
                o[k] = roll() < .5f, mine[k] = roll() < .3f;
                any[k] = {roll() * (1.f - size[k].w), roll() * (1.f - size[k].h)};
            }
            if (o[STATUS]) o[MOD_METERS] = o[STORY] = false;
            const Spots got = settle(o, size, {}, mine, any);
            for (size_t k = 0; k < kCount; ++k) if (o[k] && (got[k].y < 0.f || got[k].y + size[k].h > 1.0001f || (mine[k] && got[k].y != any[k].y))) ++bad;
        }
        check("whatever the places are, all of it is on the screen", bad == 0, std::to_string(bad));
        for (const float scale : {1.0f, 1.1f, 1.2f, 1.3f, 1.4f}) {  // a full column: the next one goes beside it
            const Sizes large = sizes(scale);
            for (int set = 0; set < OWN; ++set) {
                const On o = widgetsOf(choiceOf(set));
                const Spots got = settle(o, large, {}, On{}, Spots{});
                std::string over;
                for (size_t i = 0; i < kCount; ++i)
                    for (size_t j = 0; j < i; ++j)
                        if (o[i] && o[j] && covers(got[i], large[i], got[j], large[j])) over += " " + std::to_string(j) + " on " + std::to_string(i);
                check((std::string("large: ") + kSets[set].name + " at " + std::to_string(static_cast<int>(scale * 100.f + .5f)) + " percent").c_str(), over.empty(), over);
            }
        }
    }
    // Other proportions, for whoever draws them as wide as on 16:9 in pixels (the menu itself draws shares of the screen): 4:3, 5:4, 16:10, 21:9, 32:9.
    for (const float proportion : {4.f / 3.f, 5.f / 4.f, 16.f / 10.f, 43.f / 18.f, 32.f / 9.f}) {
        const Sizes size = sizes(1.f, 16.f / 9.f / proportion);
        for (int set = 0; set < OWN; ++set) {
            const std::string bad = faults(widgetsOf(choiceOf(set)), size);
            check((std::string("another screen: ") + kSets[set].name).c_str(), bad.empty(), std::to_string(proportion) + bad);
        }
    }
    check("no mixture covers itself on 4:3 either", mixtures(sizes(1.f, 4.f / 3.f), {}).empty(), mixtures(sizes(1.f, 4.f / 3.f), {}));
    {  // what was put by hand in the assistant, with the real sizes
        const On all = widgetsOf(choiceOf(HELP));
        On own{};
        Spots put{};
        own[COMPASS] = own[MONEY] = own[WEATHER] = own[CLOCK] = true;
        put[COMPASS] = {.35f, .30f, true}, put[MONEY] = {.60f, .60f}, put[WEATHER] = {.62f, .62f}, put[CLOCK] = {.10f, .60f};
        On stays = keepsPlace(all, normal, {}, own, put);
        check("nothing under it: it stays", stays[COMPASS]);
        check("two on each other: one goes back, the other stays", stays[MONEY] != stays[WEATHER]);
        check("one that is off has no place to keep", !stays[CLOCK]);
        own = {}, own[NAV] = true, put[NAV] = arrange(all, normal)[STATUS];
        check("on one that stands by itself: it goes back", !keepsPlace(all, normal, {}, own, put)[NAV]);
        own = {}, own[FINDS] = true, put[FINDS] = {.95f, .50f};
        check("beside the screen is no reason", keepsPlace(all, normal, {}, own, put)[FINDS]);
        {  // where the money stood is free as soon as it has gone: the weapon closes up, and nobody is in the way of the one put there
            On few{}, mine{};
            few[MONEY] = few[WEAPON] = mine[MONEY] = true;
            Spots stood{};
            const Spots home = arrange(few, normal);
            stood[MONEY] = {home[WEAPON].x, home[WEAPON].y + normal[WEAPON].h * .6f};
            check("a place that is free once the others have closed up is free", keepsPlace(few, normal, {}, mine, stood)[MONEY]);
        }
        {  // the player's own, from before: two of them on each other stay, and a new one goes back for them
            On o{}, mine{}, sure{};
            o[MONEY] = o[WEATHER] = o[COMPASS] = mine[MONEY] = mine[WEATHER] = mine[COMPASS] = sure[MONEY] = sure[WEATHER] = true;
            Spots stood{};
            stood[MONEY] = {.60f, .60f}, stood[WEATHER] = {.62f, .62f}, stood[COMPASS] = {.50f, .58f};
            const On keeps = keepsPlace(o, normal, {}, mine, stood, sure);
            check("places from before stay, whatever they lie on, and a new one goes back for them", keeps[MONEY] && keeps[WEATHER] && !keeps[COMPASS]);
        }
        int bad = 0;
        for (unsigned seed = 1; seed < 3000; ++seed) {  // whatever was put there: afterwards nothing covers anything
            unsigned v = seed * 2654435761u;
            const auto roll = [&v] { v ^= v << 13, v ^= v >> 17, v ^= v << 5; return static_cast<float>(v % 1000u) / 1000.f; };
            On o{}, mine{};
            Spots any{};
            for (size_t k = 0; k < kCount; ++k) o[k] = roll() < .5f, mine[k] = roll() < .4f, any[k] = {roll() * (1.f - normal[k].w), roll() * (1.f - normal[k].h)};
            if (o[STATUS]) o[MOD_METERS] = o[STORY] = false;
            const Spots got = settle(o, normal, {}, keepsPlace(o, normal, {}, mine, any), any);
            for (size_t i = 0; i < kCount; ++i)
                for (size_t j = 0; j < i; ++j) if (o[i] && o[j] && covers(got[i], normal[i], got[j], normal[j])) ++bad;
        }
        check("whatever was put by hand: nothing covers anything", bad == 0, std::to_string(bad));
    }
    {  // larger and smaller again: back where it was, and the middle stays the middle
        const Size small{.10f, .05f}, big{.16f, .08f};
        for (const Spot from : {Spot{.892f, 0.f}, Spot{.01f, .95f}, Spot{.40f, .30f}, Spot{.45f, .60f, true}}) {
            const Spot there = resized(from, small, big), back = resized(there, big, small);
            check("the size does not make it wander", (from.mid || std::fabs(back.x - from.x) < 1e-6f || from.x > .89f) && std::fabs(back.y - from.y) < 1e-6f && back.mid == from.mid);
            check("it stays on the screen", there.x >= 0.f && there.y >= 0.f && there.x + big.w <= 1.f && there.y + big.h <= 1.f);
        }
        const Spot m = resized({.892f, 0.f}, {.108f, .05f}, {.173f, .08f});
        check("one at the right edge stays at the right edge", std::fabs(m.x + .173f - 1.f) < 1e-5f && std::fabs(resized(m, {.173f, .08f}, {.108f, .05f}).x - .892f) < 1e-5f);
        check("a centred one is centred at any width", resized({0.f, .1f, true}, small, big).x == midX(big.w));
    }
    {  // the status put low while it was small, and now it is full: ours goes to where it really stands
        On o = widgetsOf(choiceOf(HELP)), mine{};
        mine[STATUS] = true;
        Spots put{};
        put[STATUS] = whole({kEdgeX, .8205f}, normal[STATUS]);
        check("a full status stays on the screen", std::fabs(put[STATUS].y + normal[STATUS].h - 1.f) < 1e-6f);
        const Spots got = settle(o, normal, {}, mine, put);
        std::string bad;
        for (size_t i = 0; i < kCount; ++i)
            for (size_t j = 0; j < i; ++j) if (o[i] && o[j] && covers(got[i], normal[i], got[j], normal[j])) bad += " " + std::to_string(j) + " on " + std::to_string(i);
        check("the minimap takes a free place beside a status of yours", bad.empty(), bad);
    }
    {  // the game's map comes back where one of yours stands
        MapBack m;
        check("the map is there from the start: nobody steps aside for long", m.step(true, false, 1000) == false);
        check("hidden: nobody steps aside", !m.step(false, false, 2000));
        check("a mission brings it back: aside", m.step(true, true, 3000) && m.step(true, true, 90000));
        check("the mission is over and it goes: back to the own place", !m.step(false, false, 91000));
        check("back for a moment: aside", m.step(true, false, 92000) && m.step(true, false, 96000));
        check("there to stay: the own place counts again", !m.step(true, false, 97100) && !m.step(true, true, 97200));
    }
    check("the magnet", nearMid(0.5f - 0.15f + 0.029f, 0.30f) && nearMid(0.3254f, 0.300f) && !nearMid(0.5f - 0.15f + 0.031f, 0.30f));

    const Show s = homes(widgetsOf(choiceOf(ALL)), false, true);
    check("hunger, thirst and rest only in the status", !s.modMeters && !s.story);
    check("the time only once", !s.clockInCompass && s.clockInWeather);
    check("song, street, turn, stamina, stars and fuel only once", !s.songInCabin && !s.streetInMap && !s.turnInMap && !s.staminaInAction && !s.fuelInStatus && !s.starsInStatus);
    on = {}, on[MOD_METERS] = on[COMPASS] = on[MINIMAP] = true;
    const Show few = homes(on, false, false);
    check("without the status the values of the mods have their own", few.modMeters && few.clockInCompass && few.streetInMap && few.turnInMap);
    for (const Part& p : kParts) check("a part is whole", p.key && *p.name && *p.text && p.mods[0] == ' ' && (p.widget >= 0 || p.must), p.key);
    check("parts by their key", partOf("minimap") >= 0 && partOf("nothing") == -1);
    return vtest::finish("layouttest");
}
