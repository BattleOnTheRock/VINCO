// The garages of the inventory: name hashes, plans, places (menu/garage_items.h), the steps of a copy (menu/garage_moves.h). No access
// to the game.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../menu/garage_moves.h"

using namespace vhgarage;

#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            std::printf("garagetest FAIL line %d: %s\n", __LINE__, #c); \
            return 1;                                                    \
        }                                                                \
    } while (0)

int main() {
    // Known hashes. What the game showed us stands in docs/GARAGE-RESEARCH.md: the garage items and the storage of the properties.
    static_assert(joaat("") == 0 && joaat("adder") == 0xB779A091u && joaat("weapon_pistol") == 0x1B06D571u);
    CHECK(joaat("property_storage") == 0xBAD2E902u && joaat("Property_Storage") == 0xBAD2E902u);
    CHECK(joaat(std::string("garage_") + "03") == garageHash(3));
    CHECK(garageHash(1) == 0xB614395Bu && garageHash(3) == 0xFB904456u && garageHash(5) == 0xE0E98F09u && garageHash(10) == 0x94EEF809u);
    CHECK(garageHash(2) == joaat("garage_02") && garageHash(-1) == 0);
    for (const int spots : {1, 2, 3, 5, 10}) CHECK(garageSpots(garageHash(spots)) == spots);
    for (const int spots : {0, 4, 6, 9, 11, 20}) CHECK(garageSpots(garageHash(spots)) == 0);
    CHECK(garageSpots(0) == 0 && garageSpots(0x1234) == 0);

    // Spots 0 to 19: the slots the cars of the game fit into. Counting on finds other slots, never 0 and never one of these.
    static_assert(spotSlot(0) == 0x2255FA35u && spotSlot(1) == 0x1142580Eu && vehicleSpot(0x1142580Eu) == 1);
    static_assert(kMaxSpot == 19 && kMaxSpot + 1 >= kMaxGarageSize);
    for (int spot = 0; spot < 70; ++spot) {
        CHECK(spotSlot(spot) == joaat("slotid_vehicle_" + std::to_string(spot)) && spotSlot(spot) != 0);
        CHECK(vehicleSpot(spotSlot(spot)) == (spot <= kMaxSpot ? spot : -1));
    }
    CHECK(vehicleSpot(0) == -1 && vehicleSpot(0x1234) == -1 && spotSlot(-1) == 0 && vehicleSpot(joaat("valet_parking")) == -1);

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
    CHECK(f.why.empty() && f.spots == 2 && f.sourceHash == 0xCAFE0004u);
    CHECK((f.parts == std::vector<CarPart>{{0x51u, 0x0000D005u}, {0x52u, 0x0000D006u}}));
    CHECK(!planFreeSpot({it(1, garageHash(1), 0, 0)}).ok);

    // Finding an item; address 0 is "none", though many items belong to none.
    CHECK(byPtr(all, 4) == &all[3] && !byPtr(all, 0) && !byPtr(all, 99) && !byPtr({}, 1));
    // The parts of a car do not depend on the order of the list, and a car that is gone has none, though its parts are still there.
    std::vector<InvItem> turned(all.rbegin(), all.rend());
    CHECK(partsOf(turned, 4) == partsOf(all, 4) && partsOf(all, 4) == f.parts && partsOf(all, 5).empty());
    turned.erase(std::remove_if(turned.begin(), turned.end(), [](const InvItem& i) { return i.ptr == 4; }), turned.end());
    CHECK(partsOf(turned, 4).empty() && partsOf(all, 0).empty() && partsOf({}, 4).empty());
    // The plan does not need the garage to stand before its cars.
    const Plan t = planFreeSpot(std::vector<InvItem>(all.rbegin(), all.rend()), 4, 3);
    CHECK(t.ok && t.garage == 3 && t.extraSpot == 0 && t.property == 0xAAAA0001u);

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
    // Of several with a free spot it is the first one of the list.
    std::vector<InvItem> more = own;
    more.insert(more.end(), {it(31, 0xA0u, 0, 0), it(32, 0xB4u, 31, real), it(33, garageHash(10), 32, in)});
    CHECK(planFreeSpot(more).garage == 23 && planFreeSpot(more, 0, 33).garage == 33);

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
    // Two garages of one property keep their order by the slot of their container, however the inventory is sorted.
    const std::vector<InvItem> pair = {it(1, 0xA1u, 0, 0), it(2, 0xB1u, 1, ambient), it(3, garageHash(1), 2, in),
                                       it(4, 0xB2u, 1, real), it(5, garageHash(2), 4, in)};
    for (const auto& order : {pair, std::vector<InvItem>(pair.rbegin(), pair.rend())}) {
        const auto two = listGarages(order);
        CHECK(two.size() == 2 && two[0].property == two[1].property && two[0].ptr == 5 && two[1].ptr == 3);
    }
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

    // Each refusal has its own sentence: keys of lang/.
    CHECK(planFreeSpot({}).why == "no parked car found (garage_01..09)" && !planFreeSpot({}).ok);
    CHECK(planFreeSpot(pick, 99, 13).why == "the chosen car is not parked there any more");
    CHECK(planFreeSpot(pick, 14, 3).why == "the chosen garage has no free spot");
    CHECK(planFreeSpot(pick, 14, 98).why == "the chosen garage has no free spot");  // sold meanwhile
    CHECK(planFreeSpot({it(1, garageHash(1), 0, 0), it(2, 0xCAu, 1, spotSlot(0))}).why == "every garage is full, no free spot");

    // A full garage of ten; a car beyond the size of its garage, one that could not be read, and one under no garage are no source,
    // but what could not be read still holds its spot.
    std::vector<InvItem> big = {it(1, garageHash(10), 0, 0)};
    for (int spot = 0; spot < 10; ++spot) {
        const Plan p = planFreeSpot(big, 0, 0);
        CHECK(p.ok == (spot > 0) && (!p.ok || (p.extraSpot == spot && p.source == 2 && p.property == 0 && p.spots == 10)));
        big.push_back(it(static_cast<uint64_t>(2 + spot), 0xCAu, 1, spotSlot(spot)));
    }
    CHECK(!planFreeSpot(big).ok);
    std::vector<InvItem> odd = {it(1, garageHash(2), 0, 0), it(2, 0xCAu, 1, spotSlot(2)), it(3, 0, 1, spotSlot(0)),
                                it(4, 0xCAu, 77, spotSlot(0)), it(0, 0xCAu, 1, 0)};
    CHECK(!planFreeSpot(odd).ok && !planFreeSpot(odd, 2).ok && !planFreeSpot(odd, 3).ok && !planFreeSpot(odd, 4).ok);
    odd.push_back(it(5, 0xCBu, 1, spotSlot(1)));
    CHECK(planFreeSpot(odd).why == "every garage is full, no free spot");  // spot 0 is held by item 3
    // The list shows the car beyond the size, and it is no reason to take the other one out of the save.
    CHECK(listGarages(odd)[0].cars.size() == 2 && listGarages(odd)[0].cars[1].spot == 2);
    odd = {it(1, garageHash(1), 0, 0), it(2, 0xCAu, 1, spotSlot(0)), it(3, 0xCAu, 1, spotSlot(1))};
    CHECK(planRemoveCopy(odd, 2, why).empty() && planRemoveCopy(odd, 3, why) == std::vector<uint64_t>{3});
    // Two cars that could not be read themselves are not called the same, nor is one of them a copy of a car we know.
    odd = {it(1, garageHash(2), 0, 0), it(2, 0, 1, spotSlot(0)), it(3, 0, 1, spotSlot(1))};
    CHECK(planRemoveCopy(odd, 2, why).empty() && planRemoveCopy(odd, 3, why).empty() && !why.empty());
    odd[1].hash = 0xCAu;
    CHECK(planRemoveCopy(odd, 2, why).empty() && planRemoveCopy(odd, 3, why).empty());
    // What lies in a garage, but in no spot, is no parked car and stays, even when a car like it stands in a spot.
    odd = {it(1, garageHash(2), 0, 0), it(2, 0xCAu, 1, 0x77u), it(3, 0xCAu, 1, spotSlot(1))};
    CHECK(planRemoveCopy(odd, 2, why).empty() && why == "the chosen car is not parked there any more");
    // Parts that could not be read: no copy, because it would lack them, and two such cars are not called the same.
    odd = {it(1, garageHash(3), 0, 0), it(2, 0xCAu, 1, spotSlot(0)), it(3, 0xCAu, 1, spotSlot(1)),
           it(4, 0, 2, 0x51u),         it(5, 0, 3, 0x51u),           it(6, 0xD2u, 2, 0x52u),
           it(7, 0xD2u, 3, 0x52u)};
    CHECK(planRemoveCopy(odd, 2, why).empty() && !why.empty() && partsOf(odd, 2).size() == 2);
    Plan half = planFreeSpot(odd, 2);
    CHECK(!half.ok && half.why == "a part of this car could not be read, so it is not copied" && half.parts.empty() && !half.garage);
    odd[3].hash = 0xD1u;  // only a part of the other car is unread: that is no reason against this one
    half = planFreeSpot(odd, 2);
    CHECK(half.ok && half.parts == partsOf(odd, 2) && half.parts.size() == 2 && !planFreeSpot(odd, 3).ok);
    odd[4].hash = 0xD1u;
    CHECK(planRemoveCopy(odd, 2, why) == (std::vector<uint64_t>{4, 6, 2}));
    odd.push_back(it(8, 0xD9u, 4, 0x53u));  // a part of a part: not known to us
    CHECK(planRemoveCopy(odd, 2, why).empty() && !why.empty());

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

    // The steps of a copy. The car 14 goes from garage 13 into spot 0 of garage 23, with its parts 0x51 and 0x52.
    std::vector<InvItem> list = {
        it(13, garageHash(3), 0, 0), it(14, 0xCBu, 13, spotSlot(1)), it(15, 0xD1u, 14, 0x51u), it(16, 0xD2u, 14, 0x52u),
        it(23, garageHash(2), 0, 0), it(24, 0xCBu, 23, spotSlot(1)),  // another car of this kind stands beside the free spot
    };
    const Plan way = planFreeSpot(list, 14, 23);
    CHECK(way.ok && way.extraSpot == 0);
    Copy copy;
    CHECK(copy.stage == Copy::none && !copy.due(1000));
    copy.begin(way, list, 1000);
    CHECK(copy.stage == Copy::looking && !copy.due(1099) && copy.due(1100));
    CHECK(copy.look(list, 5, 1100) == Copy::Seen::notYet && copy.stage == Copy::looking && !copy.due(1199) && copy.due(1200));
    list.push_back(it(31, 0xCBu, 23, spotSlot(0)));  // it is there
    CHECK(copy.look(list, 60, 1200) == Copy::Seen::there && copy.stage == Copy::completing && !copy.due(1699) && copy.due(1700));
    CHECK(!copy.late(31699) && copy.late(31700) && !Copy{}.late(99999));  // it waits for a quiet moment, but not for ever
    CHECK(copy.source(list) == &list[1] && copy.made(list) == &list[6] && copy.missing(list) == way.parts);
    list.push_back(it(32, 0xD9u, 31, 0x51u));  // the game has put a part of its own into this place
    CHECK((copy.missing(list) == std::vector<CarPart>{{0x52u, 0xD2u}}));
    list.push_back(it(33, 0xD2u, 31, 0x52u));
    CHECK(copy.missing(list).empty());
    // The source car is gone, or its address holds something else after a load: nothing is copied out of it any more.
    std::vector<InvItem> later = list;
    later.erase(later.begin() + 1);
    CHECK(!copy.source(later) && copy.made(later));
    later = list;
    later[1].hash = 0xCCu;
    CHECK(!copy.source(later));
    later[1].hash = 0;
    CHECK(!copy.source(later) && !copy.source({}));
    later = list;
    later[6].slot = spotSlot(1);  // the new one was moved
    CHECK(copy.source(later) && !copy.made(later) && !copy.made({}));

    // The car never comes: 20 looks, or 2 with a slow list. Another item in the spot is not taken for it.
    list.resize(6);
    list.push_back(it(41, 0xCAu, 23, spotSlot(0)));
    list.push_back(it(42, 0, 23, spotSlot(0)));
    copy.begin(way, {list.begin(), list.begin() + 6}, 5000);
    int looks = 1;
    while (copy.look(list, 50, 5000) == Copy::Seen::notYet) ++looks;
    CHECK(looks == 20);
    CHECK(copy.strange(list).size() == 2 && copy.strange(list)[0].ptr == 41);
    copy.begin(way, {}, 5000);
    CHECK(copy.look(list, 51, 5000) == Copy::Seen::notYet && copy.look(list, 51, 5000) == Copy::Seen::never);
    for (uint64_t i = 0; i < 40; ++i) list.push_back(it(100 + i, 0xD1u, 1, 0));
    CHECK(copy.strange(list).size() == 20);

    // The record of the copy: another number, parked, the property of its garage; every other byte as it was.
    CarRecord record{};
    for (std::size_t i = 0; i < record.size(); ++i) record[i] = static_cast<unsigned char>(i + 0x80);
    const CarRecord parked = parkedCopy(record, 0x11223345u, 0xA1B2C3D4u);
    for (std::size_t i = 0; i < parked.size(); ++i) {
        const bool changed = (i >= 0x0C && i < 0x10) || i == 0x1C || (i >= 0x20 && i < 0x24);
        CHECK(changed || parked[i] == record[i]);
    }
    CHECK(parked[0x0C] == 0x45 && parked[0x0F] == 0x11 && parked[0x1C] == 0x30 && parked[0x20] == 0xD4 && parked[0x23] == 0xA1);

    // Taking a double car out: in order, and nothing more after the first item that stays.
    std::vector<uint64_t> asked;
    const auto gone = [&asked](uint64_t stays) {
        asked.clear();
        return takeInOrder(std::vector<uint64_t>{18, 19, 17}, [&](uint64_t item) { return asked.push_back(item), item != stays; });
    };
    CHECK(gone(0) == 3 && (asked == std::vector<uint64_t>{18, 19, 17}));
    CHECK(gone(19) == 1 && (asked == std::vector<uint64_t>{18, 19}));
    CHECK(gone(18) == 0 && asked.size() == 1);

    std::printf("garagetest PASS\n");
    return 0;
}
