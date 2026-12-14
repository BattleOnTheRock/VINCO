// Garage experiment: name hashes, plan and undo list (menu/garage_items.h). No game access.
#include <cstdio>
#include <cstdlib>

#include "../menu/garage_items.h"

using namespace vhgarage;

#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            std::printf("garagetest FAIL line %d: %s\n", __LINE__, #c); \
            return 1;                                                    \
        }                                                                \
    } while (0)

int main() {
    // Known hashes (palmline tests, our garage probe report): the game's own values.
    CHECK(spotSlot(0) == 0x2255FA35u);
    CHECK(joaat("vehiclespec_vivanite_base_spec_item") == 0x42A39B7Au);
    CHECK(garageHash(1) == 0xB614395Bu);
    CHECK(garageSpots(garageHash(3)) == 3 && garageSpots(0x1234) == 0);
    CHECK(vehicleSpot(spotSlot(7)) == 7 && vehicleSpot(0x1234) == -1);

    auto it = [](uint64_t p, uint32_t h, uint64_t parent, uint32_t slot) { return InvItem{p, h, parent, slot}; };
    // property 1 -> 2 -> garage_02 (3) with a car (4, spot 1) and its parts (5, 6); a garage_01 (9) without a car.
    std::vector<InvItem> all = {
        it(1, 0xAAAA0001u, 0, 0),           it(2, 0xBBBB0002u, 1, 0),
        it(3, garageHash(2), 2, 0),         it(4, 0xCAFE0004u, 3, spotSlot(1)),
        it(5, 0x0000D005u, 4, 0x51u),       it(6, 0x0000D006u, 4, 0x52u),
        it(7, 0xAAAA0007u, 0, 0),           it(8, 0xBBBB0008u, 7, 0),
        it(9, garageHash(1), 8, 0),
    };
    Plan p = planExtraSpot(all);
    CHECK(p.ok && p.garage == 3 && p.spots == 2 && p.extraSpot == 2);
    CHECK(p.source == 4 && p.sourceHash == 0xCAFE0004u && p.property == 0xAAAA0001u);
    CHECK(p.parts.size() == 2);

    // Spot 2 taken already: the next one beyond.
    all.push_back(it(10, 0xCAFE0004u, 3, spotSlot(2)));
    all.push_back(it(11, 0x0000D005u, 10, 0x51u));
    p = planExtraSpot(all);
    CHECK(p.ok && p.extraSpot == 3 && p.source == 4);

    // Undo: the car beyond the limit and its part, part first; the car in a shown spot stays.
    const std::vector<uint64_t> undo = extraSpotItems(all);
    CHECK(undo.size() == 2 && undo[0] == 11 && undo[1] == 10);

    // No car anywhere: no plan.
    CHECK(!planExtraSpot({it(1, 0x1u, 0, 0), it(2, garageHash(1), 1, 0)}).ok);

    std::printf("garagetest PASS\n");
    return 0;
}
