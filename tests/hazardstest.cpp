// Hazard lights: which way a car gets, the turns of the two sides, and that nothing stays lit (menu/hazards_core.h). No game.
#include "../menu/hazards_core.h"

#include <string>
#include <vector>

#include "support/check.h"

using namespace vinco::hazards;

int main() {
    using Do = Hazards::Do;
    check("both indicators are on: the car's own hazard light", wayOf(true, true) == Way::light);
    check("one of them only: the car has no hazard light", wayOf(true, false) == Way::turns && wayOf(false, true) == Way::turns);
    check("nothing could be read: the old way", wayOf(false, false) == Way::turns);

    // What the game does with it, as far as it is read: one indicator puts the other out, the hazard light lights both and brings back what was on.
    for (const uint64_t frame : {16ull, 35ull, 150ull}) {
        const std::string at = " at " + std::to_string(frame) + " ms a frame";
        Hazards h;
        h.on(Way::turns, 1000);
        std::vector<uint64_t> changes;
        bool left = false, both = false;
        for (uint64_t t = 1000; t < 11000; t += frame) {
            const Do d = h.step(t);
            if (d == Do::nothing) continue;
            both |= d != (changes.size() % 2 ? Do::right : Do::left);
            left = d == Do::left, changes.push_back(t);
        }
        (void)left;
        check("turns: at once, then one side after the other" + at, !changes.empty() && changes[0] == 1000 && !both);
        bool even = true;
        for (size_t i = 1; i < changes.size(); ++i) even &= changes[i] - changes[i - 1] >= 1000 && changes[i] - changes[i - 1] < 1000 + frame;
        check("turns: a second each" + at, even && changes.size() >= 9, std::to_string(changes.size()));

        h.on(Way::light, 20000);
        int asked = 0;
        for (uint64_t t = 20000; t < 40000; t += frame) asked += h.step(t) != Do::nothing;
        check("the car's own light: nothing to do while it is on" + at, asked == 0 && h.isOn() && !h.done());
        h.off(40000);
        int looks = 0;
        uint64_t last = 0;
        for (uint64_t t = 40000; !h.done() && t < 50000; t += frame)
            if (h.step(t) == Do::settle) ++looks, last = t;
        check("off: looked after for a moment, then done" + at, looks >= 4 && last >= 40600 && last < 40800 && h.done(), std::to_string(looks) + ", " + std::to_string(last));
        check("done: nothing any more" + at, h.step(60000) == Do::nothing);
    }
    Hazards h;
    check("never on: nothing", h.done() && h.step(5) == Do::nothing);
    h.on(Way::turns, 100), (void)h.step(100), h.off(200);
    check("off and on again within the moment: on", (h.on(Way::turns, 300), h.isOn() && h.step(300) == Do::left));
    return vtest::finish("hazardstest");
}
