// Which of the vehicles around it is (menu/nearest_vehicle.h): the wheel before every other seat, the nearest first, and what does not count.
#include "../menu/nearest_vehicle.h"

#include <limits>

#include "support/check.h"

using namespace vhnear;
namespace {
Candidate car(float metres, int seat) { return {metres, true, seat}; }
Candidate broken(float metres, int seat = kWheel) { return {metres, false, seat}; }
bool is(const Choice& c, Found found, std::size_t at = 0) {
    return c.found == found && ((found != Found::wheel && found != Found::seat) || c.at == at);
}
}  // namespace

int main() {
    check("nothing around", is(choose({}, 50.f), Found::nothing));
    check("one free car", is(choose({car(8.f, kWheel)}, 50.f), Found::wheel, 0));
    check("the nearest wheel, whatever the order of the list", is(choose({car(30.f, kWheel), car(9.f, kWheel), car(12.f, kWheel)}, 50.f), Found::wheel, 1));
    check("a wheel further away comes before a seat close by", is(choose({car(3.f, 0), car(40.f, kWheel)}, 50.f), Found::wheel, 1));
    check("no wheel free: the nearest with some seat", is(choose({car(20.f, 0), car(5.f, kNoSeat), car(11.f, 2)}, 50.f), Found::seat, 2));
    check("the nearest is full: the next one", is(choose({car(4.f, kNoSeat), car(15.f, kWheel)}, 50.f), Found::wheel, 1));
    check("all are full", is(choose({car(4.f, kNoSeat), car(15.f, kNoSeat)}, 50.f), Found::allFull));

    // what the game's own function fell over: one that cannot be read spoils nothing for the others
    check("a half loaded one between two good ones", is(choose({broken(2.f), car(6.f, kWheel), broken(4.f, kNoSeat)}, 50.f), Found::wheel, 1));
    check("only wrecks and your own car: nothing, not \"all full\"", is(choose({broken(2.f), broken(3.f, 0), broken(4.f, kNoSeat)}, 50.f), Found::nothing));

    check("at the end of the reach", is(choose({car(50.f, kWheel)}, 50.f), Found::wheel, 0));
    check("behind the reach", is(choose({car(50.1f, kWheel)}, 50.f), Found::nothing));
    check("a full one behind the reach is no \"all full\"", is(choose({car(70.f, kNoSeat)}, 50.f), Found::nothing));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check("a distance that is no number", is(choose({car(nan, kWheel), car(9.f, 1)}, 50.f), Found::seat, 1));

    check("nearest: seats do not matter", nearest({car(9.f, kWheel), car(5.f, kNoSeat)}, 12.f) == 1);
    check("nearest: what does not count", nearest({broken(1.f), car(13.f, kWheel), car(nan, 0), car(11.f, 0)}, 12.f) == 3);
    check("nearest: none", nearest({broken(1.f), car(13.f, kWheel)}, 12.f) == 2 && nearest({}, 12.f) == 0);
    return vtest::finish("nearestvehicletest");
}
