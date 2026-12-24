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
    is("alive again", dead, a, "player_spawned{}");
    Seen otherDead = on(2);
    otherDead.alive = false;
    is("a new ped that is dead at once", a, otherDead, "player_spawned{} player_died{}");
    is("dead, then another ped alive: one event", dead, on(2), "player_spawned{}");
    Seen car = a;
    car.inVehicle = true;
    is("in a vehicle", a, car, "entered_vehicle{}");
    is("out of it", car, a, "left_vehicle{}");
    Seen carDead = car;
    carDead.alive = false;
    is("dead at the wheel: a dead player is in no vehicle", car, carDead, "player_died{} left_vehicle{}");
    is("the dead one is lifted out: nothing new", carDead, dead, "");
    is("alive again in a vehicle", dead, car, "player_spawned{} entered_vehicle{}");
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
    is("all at once, always in this order", dead, all, "player_spawned{} entered_vehicle{} wanted_changed{\"level\":5,\"was\":0} menu_opened{}");
    return vtest::finish("eventstest");
}
