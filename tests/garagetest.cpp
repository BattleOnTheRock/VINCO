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
    CHECK(garageHash(10) == 0x94EEF809u && garageSpots(0x94EEF809u) == 10 && garageHash(5) == 0xE0E98F09u);  // read in game
    CHECK(vehicleSpot(spotSlot(7)) == 7 && vehicleSpot(0x1234) == -1);

    auto it = [](uint64_t p, uint32_t h, uint64_t parent, uint32_t slot) { return InvItem{p, h, parent, slot}; };
    // property 1 -> 2 -> garage_02 (3) with a car (4, spot 1) and its parts (5, 6); a garage_01 (9) without a car.
    const std::vector<InvItem> all = {
        it(1, 0xAAAA0001u, 0, 0),           it(2, 0xBBBB0002u, 1, 0),
        it(3, garageHash(2), 2, 0),         it(4, 0xCAFE0004u, 3, spotSlot(1)),
        it(5, 0x0000D005u, 4, 0x51u),       it(6, 0x0000D006u, 4, 0x52u),
        it(7, 0xAAAA0007u, 0, 0),           it(8, 0xBBBB0008u, 7, 0),
        it(9, garageHash(1), 8, 0),
    };
    // The free spot 0 of the garage_02, the car from a shown spot, with its parts; full garages: no plan.
    Plan f = planFreeSpot(all);
    CHECK(f.ok && f.garage == 3 && f.extraSpot == 0 && f.source == 4 && f.parts.size() == 2 && f.property == 0xAAAA0001u);
    CHECK(!planFreeSpot({it(1, garageHash(1), 0, 0), it(2, 0xCAFE0004u, 1, spotSlot(0))}).ok);
    CHECK(!planFreeSpot({it(1, garageHash(1), 0, 0)}).ok);

    // Garages you drive into are told from the parking of a safehouse, and are taken first.
    const uint32_t real = joaat("slotid_garage_container"), ambient = joaat("slotid_garage_container_ambient");
    const uint32_t in = joaat("slotid_garage");
    CHECK(real == 0x8D67A626u && ambient == 0xBBAA729Fu);
    const std::vector<InvItem> own = {
        it(1, 0xA1u, 0, 0), it(2, 0xB1u, 1, ambient), it(3, garageHash(1), 2, in),                        // safehouse
        it(11, 0xA2u, 0, 0), it(12, 0xB2u, 11, real), it(13, garageHash(1), 12, in),                      // holds a car
        it(14, 0xCAu, 13, spotSlot(0)), it(15, 0xD1u, 14, 0x51u),
        it(21, 0xA3u, 0, 0), it(22, 0xB3u, 21, real), it(23, garageHash(3), 22, in),                      // 3 spots already
    };
    CHECK(planFreeSpot(own).garage == 23);  // not the safehouse parking, though it comes first

    // The user's choice: car and garage, and what is refused.
    std::vector<InvItem> pick = {
        it(1, 0xA9u, 0, 0), it(2, 0xB1u, 1, real), it(3, garageHash(1), 2, in),
        it(4, 0xCAu, 3, spotSlot(0)), it(5, 0xD1u, 4, 0x51u),
        it(11, 0xA2u, 0, 0), it(12, 0xB2u, 11, real), it(13, garageHash(3), 12, in),
        it(14, 0xCBu, 13, spotSlot(1)), it(15, 0xD1u, 14, 0x51u), it(16, 0xD2u, 14, 0x52u),
        it(21, 0xA1u, 0, 0), it(22, 0xB3u, 21, ambient), it(23, garageHash(2), 22, in),
    };
    const auto views = listGarages(pick);
    CHECK(views.size() == 3 && views[0].ptr == 23 && !views[0].real && views[1].ptr == 13 && views[2].ptr == 3);
    CHECK(views[1].cars.size() == 1 && views[1].cars[0].spot == 1 && views[1].cars[0].parts == 2);
    Plan c = planFreeSpot(pick, 14, 23);
    CHECK(c.ok && c.source == 14 && c.garage == 23 && c.extraSpot == 0 && c.parts.size() == 2);
    CHECK(!planFreeSpot(pick, 14, 3).ok);    // full
    CHECK(!planFreeSpot(pick, 99, 13).ok);   // car gone
    c = planFreeSpot(pick, 4, 13);
    CHECK(c.ok && c.extraSpot == 0);
    std::string why;
    CHECK(planRemoveCopy(pick, 4, why).empty() && !why.empty());
    pick.insert(pick.end(), {it(17, 0xCAu, 13, spotSlot(0)), it(18, 0xD1u, 17, 0x51u)});  // car 4 copied into garage 13
    CHECK(planRemoveCopy(pick, 17, why) == (std::vector<uint64_t>{18, 17}) && why.empty());
    CHECK(planRemoveCopy(pick, 14, why).empty());

    // The game's list of places: a one-car garage gets the two missing ones, to the right and left of the first.
    Lot spot{}, door{};
    spot.name = spotSlot(0), spot.id = 7, spot.x = spot.w = 100.f, spot.y = 50.f, spot.type = kParkingLot, spot.flags = 1;
    door.name = 0x98C52740u, door.type = 0x836114FEu;
    const std::vector<Lot> before = {door, spot, door};
    CHECK(parkingLots(before) == 1);
    const std::vector<Lot> after = extendLots(before, 3);
    CHECK(after.size() == 5 && parkingLots(after) == 3 && after[1].x == 100.f);
    CHECK(after[3].name == spotSlot(1) && after[3].x == 103.f && after[3].w == 103.f && after[3].y == 50.f && after[3].id == 7);
    CHECK(after[4].name == spotSlot(2) && after[4].x == 97.f && after[4].flags == 1);
    const std::vector<Lot> ten = extendLots(before, 10);
    CHECK(ten.size() == 12 && parkingLots(ten) == 10);
    for (std::size_t a = 3; a < ten.size(); ++a)
        for (std::size_t b = 3; b < a; ++b) CHECK(std::abs(ten[a].x - ten[b].x) > 2.9f && ten[a].name != ten[b].name);
    CHECK(extendLots(after, 3).size() == 5 && extendLots(before, 1).size() == 3 && extendLots({door}, 3).size() == 1);
    spot.name = joaat("valet_parking");
    CHECK(parkingLots({spot}) == 0);

    std::printf("garagetest PASS\n");
    return 0;
}
