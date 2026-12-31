// Stickers on the car: the shelf of its places, the steps through them, what was there before (menu/stickers_core.h). No game.
#include "../menu/stickers_core.h"

#include <string>

#include "support/check.h"

using namespace vinco::stickers;

int main() {
    const uint32_t order[] = {100, 200, 300, 400};
    const auto placeOf = [](uint32_t part) { return part < 1000 ? 0u : part / 10 % 10 * 100; };
    const auto fits = [](uint32_t part, uint32_t) { return part != 1013; };
    const Shelf shelf = shelfOf({1021, 1012, 1011, 1012, 1013, 5, 1091, 1033}, order, 4, placeOf, fits);
    check("only places that hold something, in our order", shelf.size() == 3 && shelf[0].place == 100 && shelf[1].place == 200 && shelf[2].place == 300);
    check("each part once, in the game's order, without what was refused", shelf[0].parts == std::vector<uint32_t>{1012, 1011} && shelf[1].parts == std::vector<uint32_t>{1021});
    check("a car without any", shelfOf({}, order, 4, placeOf, fits).empty() && shelfOf({5, 1091}, order, 4, placeOf, fits).empty());

    const On on{{1012, 100}, {7777, 300}, {1091, 900}};
    check("what is on a place", onPlace(on, 100) == 1012 && onPlace(on, 200) == 0 && onPlace(on, 300) == 7777);
    check("places used: also by a sticker the list does not offer", usedOf(shelf, on) == 2 && usedOf(shelf, {}) == 0);

    const Place& p = shelf[0];
    check("forward: first, second, nothing, first", step(p, 0, 1) == 1012 && step(p, 1012, 1) == 1011 && step(p, 1011, 1) == 0);
    check("back: last, first, nothing", step(p, 0, -1) == 1011 && step(p, 1011, -1) == 1012 && step(p, 1012, -1) == 0);
    check("from one the list does not have: as from nothing", step(p, 7777, 1) == 1012 && step(p, 7777, -1) == 1011);
    check("a place without parts stays empty", step(Place{1, {}}, 0, 1) == 0 && step(Place{1, {}}, 5, -1) == 0);
    for (const int way : {1, -1}) {
        uint32_t has = 0;
        int steps = 0;
        do has = step(p, has, way), ++steps;
        while (has && steps < 100);
        check(std::string("once round, ") + (way > 0 ? "forward" : "back"), steps == 3);
    }

    Before b;
    b.note(100, 1012), b.note(100, 1011), b.note(200, 0), b.note(0, 5);
    check("only the first one counts, an empty place is known as empty", b.all().size() == 2 && b.all()[0].second == 1012 && b.knows(200) && b.all()[1].second == 0 && !b.knows(300));
    b.clear();
    check("another car: nothing is known", b.empty() && !b.knows(100));
    return vtest::finish("stickerstest");
}
