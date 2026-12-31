// What the Lua mods are told about the player (menu/events_core.h): the seven events, their fields and their order. No game.
#include "../menu/events_core.h"

#include "support/check.h"

using vhevents::Seen;

namespace {
Seen on(uint64_t ped) {
    Seen s;
    s.who[0] = ped, s.who[1] = 7;
    return s;
}
std::string told(const Seen& last, const Seen& now) {  // "name{fields} name{fields}"
    std::string out;
    for (const auto& e : vhevents::changes(last, now)) out += (out.empty() ? "" : " ") + e.name + e.json;
    return out;
}
void is(const char* what, const Seen& last, const Seen& now, const std::string& want) {
    const std::string got = told(last, now);
    check(what, got == want, got + " instead of " + want);
}
}  // namespace

int main() {
    const Seen a = on(1);
    is("nothing changed, nothing told", a, a, "");
    is("another ped", a, on(2), "player_spawned{}");
    Seen b = a;
    b.who[1] = 8;
    is("another ped with the same first half of its handle", a, b, "player_spawned{}");
    Seen dead = a;
    dead.alive = false;
    is("dead", a, dead, "player_died{}");
    is("still dead", dead, dead, "");
    is("alive again", dead, a, "player_spawned{\"why\":\"death\"}");
    Seen otherDead = on(2);
    otherDead.alive = false;
    is("a new ped that is dead at once", a, otherDead, "player_spawned{} player_died{}");
    is("dead, then another ped alive: one event", dead, on(2), "player_spawned{\"why\":\"death\"}");
    Seen car = a;
    car.inVehicle = true;
    is("in a vehicle", a, car, "entered_vehicle{}");
    is("out of it", car, a, "left_vehicle{}");
    Seen carDead = car;
    carDead.alive = false;
    is("dead at the wheel: a dead player is in no vehicle", car, carDead, "player_died{} left_vehicle{}");
    is("the dead one is lifted out: nothing new", carDead, dead, "");
    is("alive again in a vehicle", dead, car, "player_spawned{\"why\":\"death\"} entered_vehicle{}");
    Seen two = a;
    two.stars = 2;
    is("stars", a, two, "wanted_changed{\"level\":2,\"was\":0}");
    is("stars gone", two, a, "wanted_changed{\"level\":0,\"was\":2}");
    Seen menu = a;
    menu.menuOpen = true;
    is("menu open", a, menu, "menu_opened{}");
    is("menu closed", menu, a, "menu_closed{}");
    Seen all = on(3);
    all.inVehicle = all.menuOpen = true, all.stars = 5;
    is("all at once, always in this order", dead, all, "player_spawned{\"why\":\"death\"} entered_vehicle{} wanted_changed{\"level\":5,\"was\":0} menu_opened{}");
    // Why the player came (2026-12-26): said only where it is safe, and never a wrong word.
    const auto as = [&](uint64_t ped, int body, bool screen = false, bool alive = true) {
        Seen s = on(ped);
        s.body = body, s.screen = screen, s.alive = alive;
        return s;
    };
    const std::string load = "player_spawned{\"why\":\"load\"}", death = "player_spawned{\"why\":\"death\"}", change = "player_spawned{\"why\":\"switch\"}", none = "player_spawned{}";
    is("why: a loading screen, the same character: a load", as(1, 0), as(2, 0, true), load);
    is("why: the same in a body that nobody knows", as(1, -1), as(2, -1, true), load);
    is("why: a loading screen and the other character: a save of the other one, or a change with such a screen - not said", as(1, 0), as(2, 1, true), none);
    is("why: a loading screen after a death: not said", as(1, 0, false, false), as(2, 0, true), none);
    is("why: dead, then alive without a loading screen: a death", as(1, 1, false, false), as(2, 1), death);
    is("why: the same ped alive again: a death", as(1, 1, false, false), as(1, 1), death);
    is("why: dead, then the other character: not said", as(1, 0, false, false), as(2, 1), none);
    is("why: Jason becomes Lucia, alive, no loading screen: a change of the character", as(1, 0), as(2, 1), change);
    is("why: and back", as(1, 1), as(2, 0), change);
    is("why: another ped of the same character, nothing else: not said", as(1, 0), as(2, 0), none);
    is("why: a borrowed body, into it and out of it: not said", as(1, 0), as(2, -1), none);
    is("why: ... out of it", as(1, -1), as(2, 0), none);
    is("why: a loading screen that changes nobody tells nothing", as(1, 0), as(1, 0, true), "");
    return vtest::finish("eventstest");
}
