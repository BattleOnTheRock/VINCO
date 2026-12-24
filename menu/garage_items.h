// The garages of the player's inventory: the pure part, no access to the game, tested by tests/garagetest.cpp.
// Read in the game (docs/GARAGE-RESEARCH.md): a parked car is an item in a slot slotid_vehicle_K of a garage item garage_NN,
// which has NN spots, 0 to NN - 1. The parts of a car are items under the car. The garage item lies in a container and the
// container in the property.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "text_core.h"

namespace vhgarage {

constexpr int kMaxGarageSize = 10;                       // garage_10 is the largest one
constexpr int kGarageSizes[] = {1, 2, 3, 5, 10};         // all garage items of the game
// The highest spot we know by its slot. More than the ten of the largest garage, because all 388 items that fit into a spot
// fit into slotid_vehicle_0 to _19: a car can lie beyond the size of its garage, and the list has to show it.
constexpr int kMaxSpot = 19;

constexpr uint32_t joaat(std::string_view name) { return textcore::nameHash(name); }

// The hash of a name that ends in a number of at least `digits` digits. The texts are short and ours.
constexpr uint32_t numberedHash(std::string_view name, int number, int digits) {
    char text[40] = {}, turned[12] = {};
    std::size_t length = 0;
    int count = 0;
    for (const char c : name) text[length++] = c;
    for (; number > 0 || count < digits; number /= 10) turned[count++] = static_cast<char>('0' + number % 10);
    while (count > 0) text[length++] = turned[--count];
    return joaat({text, length});
}

// 0 for a negative number.
constexpr uint32_t garageHash(int spots) { return spots < 0 ? 0 : numberedHash("garage_", spots, 2); }

// Made once, at compile time: the list of garages asks thousands of times.
constexpr auto kGarageHashes = [] {
    std::array<uint32_t, std::size(kGarageSizes)> all{};
    for (std::size_t i = 0; i < all.size(); ++i) all[i] = garageHash(kGarageSizes[i]);
    return all;
}();
constexpr auto kSpotSlots = [] {
    std::array<uint32_t, kMaxSpot + 1> all{};
    for (std::size_t i = 0; i < all.size(); ++i) all[i] = numberedHash("slotid_vehicle_", static_cast<int>(i), 1);
    return all;
}();

// The slot of a spot; 0 for a negative number. A number above kMaxSpot has its slot as well: who counts up the slots that
// an item offers must find an end.
constexpr uint32_t spotSlot(int spot) {
    if (spot < 0) return 0;
    return spot <= kMaxSpot ? kSpotSlots[static_cast<std::size_t>(spot)] : numberedHash("slotid_vehicle_", spot, 1);
}
// The spot of a slot, -1 when it is none.
constexpr int vehicleSpot(uint32_t slot) {
    for (int spot = 0; spot <= kMaxSpot; ++spot)
        if (kSpotSlots[static_cast<std::size_t>(spot)] == slot) return spot;
    return -1;
}
// The number of spots of a garage item, 0 for any other item.
constexpr int garageSpots(uint32_t itemHash) {
    for (std::size_t i = 0; i < kGarageHashes.size(); ++i)
        if (kGarageHashes[i] == itemHash) return kGarageSizes[i];
    return 0;
}

// One item of the inventory.
struct InvItem {
    uint64_t ptr = 0;     // its address
    uint32_t hash = 0;    // 0: its definition could not be read
    uint64_t parent = 0;  // address of the item it belongs to, 0 for none
    uint32_t slot = 0;
};

inline const InvItem* byPtr(const std::vector<InvItem>& all, uint64_t ptr) {
    if (!ptr) return nullptr;
    const auto it = std::find_if(all.begin(), all.end(), [ptr](const InvItem& i) { return i.ptr == ptr; });
    return it == all.end() ? nullptr : &*it;
}

// A garage one drives into; the others are the parking of a safehouse.
inline bool inRealGarage(const std::vector<InvItem>& all, const InvItem& garage) {
    constexpr uint32_t kDriveIn = joaat("slotid_garage_container");
    const InvItem* container = byPtr(all, garage.parent);
    return container && container->slot == kDriveIn;
}

struct CarPart {
    uint32_t slot = 0, hash = 0;
    friend bool operator==(const CarPart& a, const CarPart& b) { return a.slot == b.slot && a.hash == b.hash; }
    friend bool operator<(const CarPart& a, const CarPart& b) { return a.slot != b.slot ? a.slot < b.slot : a.hash < b.hash; }
};

// What sits directly on this car, sorted, so that two cars can be compared. Empty when the car is not in the list.
inline std::vector<CarPart> partsOf(const std::vector<InvItem>& all, uint64_t car) {
    std::vector<CarPart> parts;
    if (!byPtr(all, car)) return parts;
    for (const InvItem& i : all)
        if (i.parent == car) parts.push_back({i.slot, i.hash});
    std::sort(parts.begin(), parts.end());
    return parts;
}

// Whether and where a parked car can be copied.
struct Plan {
    bool ok = false;
    std::string why;  // when not ok: the reason, for the player
    uint64_t garage = 0;
    int spots = 0;
    uint32_t property = 0;  // 0: unknown
    uint64_t source = 0;    // the car
    uint32_t sourceHash = 0;
    int extraSpot = -1;     // the free spot
    std::vector<CarPart> parts;  // all of them, each with its item
};

// car, garage: what the player chose, 0 for no choice. Then it is the first parked car and the first garage with a free spot,
// the garages one drives into before the parking of a safehouse. A car with a part that could not be read is not copied: the copy
// would lack that part, and as it is no exact copy, planRemoveCopy would not take it out again.
inline Plan planFreeSpot(const std::vector<InvItem>& all, uint64_t car = 0, uint64_t garage = 0) {
    struct Room {
        const InvItem* item;
        int spots;
        uint32_t taken;  // one bit for each spot
    };
    static_assert(kMaxGarageSize < 32, "the spots of a garage fit into Room::taken");
    std::vector<Room> rooms;
    for (const InvItem& i : all)
        if (const int spots = i.ptr ? garageSpots(i.hash) : 0) rooms.push_back({&i, spots, 0});

    Plan plan;
    const InvItem* source = nullptr;
    for (const InvItem& i : all) {
        const int spot = vehicleSpot(i.slot);
        if (spot < 0) continue;
        const auto room = std::find_if(rooms.begin(), rooms.end(), [&i](const Room& r) { return r.item->ptr == i.parent; });
        if (room == rooms.end() || spot >= room->spots) continue;
        room->taken |= 1u << spot;  // also by an item that could not be read
        if (!source && i.ptr && i.hash && (!car || i.ptr == car)) source = &i;
    }
    if (!source) {
        plan.why = car ? "the chosen car is not parked there any more" : "no parked car found (garage_01..09)";
        return plan;
    }

    const auto freeSpot = [](const Room& r) {
        int spot = 0;
        while (spot < r.spots && ((r.taken >> spot) & 1u)) ++spot;
        return spot < r.spots ? spot : -1;
    };
    const Room* to = nullptr;
    for (const Room& r : rooms) {
        if (garage && r.item->ptr != garage) continue;
        if (freeSpot(r) < 0) continue;
        const bool driveIn = inRealGarage(all, *r.item);
        if (!to || driveIn) to = &r;
        if (driveIn) break;
    }
    if (!to) {
        plan.why = garage ? "the chosen garage has no free spot" : "every garage is full, no free spot";
        return plan;
    }

    std::vector<CarPart> parts = partsOf(all, source->ptr);
    if (std::any_of(parts.begin(), parts.end(), [](const CarPart& p) { return !p.hash; })) {
        plan.why = "a part of this car could not be read, so it is not copied";
        return plan;
    }

    plan.ok = true;
    plan.garage = to->item->ptr;
    plan.spots = to->spots;
    plan.extraSpot = freeSpot(*to);
    if (const InvItem* container = byPtr(all, to->item->parent))
        if (const InvItem* property = byPtr(all, container->parent)) plan.property = property->hash;
    plan.source = source->ptr;
    plan.sourceHash = source->hash;
    plan.parts = std::move(parts);
    return plan;
}

// Another parked car with the same item and the same parts stands in a spot its garage has. What could not be read is never
// taken for the same: the answer decides whether a car may leave the save.
inline bool hasExactCopy(const std::vector<InvItem>& all, const InvItem& car, uint64_t notInGarage = 0) {
    const auto parts = partsOf(all, car.ptr);
    if (!car.hash || std::any_of(parts.begin(), parts.end(), [](const CarPart& p) { return !p.hash; })) return false;
    for (const InvItem& o : all) {
        const int spot = vehicleSpot(o.slot);
        if (o.hash != car.hash || o.ptr == car.ptr || o.parent == notInGarage || spot < 0) continue;
        const InvItem* g = byPtr(all, o.parent);
        if (g && spot < garageSpots(g->hash) && partsOf(all, o.ptr) == parts) return true;
    }
    return false;
}

// The garages with their cars, for the two selection rows and the log, in a fixed order (by property), so garage 3 stays
// garage 3 while no garage is bought or sold.
struct ParkedCar {
    uint64_t ptr = 0;
    uint32_t hash = 0;
    int spot = -1, parts = 0;
};
struct GarageView {
    uint64_t ptr = 0;
    uint32_t property = 0, containerSlot = 0;
    int spots = 0;
    bool real = false;  // a garage you drive into, not the parking of a safehouse
    std::vector<ParkedCar> cars;
};
inline std::vector<GarageView> listGarages(const std::vector<InvItem>& all) {
    std::vector<GarageView> out;
    for (const InvItem& g : all) {
        GarageView v;
        v.spots = garageSpots(g.hash);
        if (!v.spots) continue;
        v.ptr = g.ptr;
        v.real = inRealGarage(all, g);
        if (const InvItem* container = byPtr(all, g.parent)) {
            v.containerSlot = container->slot;
            if (const InvItem* property = byPtr(all, container->parent)) v.property = property->hash;
        }
        for (const InvItem& c : all) {
            if (c.parent != g.ptr || vehicleSpot(c.slot) < 0 || !c.hash) continue;
            v.cars.push_back({c.ptr, c.hash, vehicleSpot(c.slot), static_cast<int>(partsOf(all, c.ptr).size())});
        }
        std::sort(v.cars.begin(), v.cars.end(), [](const ParkedCar& a, const ParkedCar& b) { return a.spot < b.spot; });
        out.push_back(v);
    }
    std::sort(out.begin(), out.end(), [](const GarageView& a, const GarageView& b) {
        return a.property != b.property ? a.property < b.property : a.containerSlot < b.containerSlot;
    });
    return out;
}

// A chosen car that has an exact copy elsewhere: its parts, then the car. Empty + why when it must stay.
inline std::vector<uint64_t> planRemoveCopy(const std::vector<InvItem>& all, uint64_t car, std::string& why) {
    const InvItem* c = byPtr(all, car);
    const InvItem* g = c ? byPtr(all, c->parent) : nullptr;
    why = "the chosen car is not parked there any more";
    if (!g || !garageSpots(g->hash) || vehicleSpot(c->slot) < 0) return {};
    why = "this car has no exact copy in another spot, so it stays";
    if (!hasExactCopy(all, *c)) return {};
    std::vector<uint64_t> out;
    for (const InvItem& part : all) {
        if (part.parent != car) continue;
        for (const InvItem& deep : all)
            if (deep.parent == part.ptr) return why = "this car has parts of an unknown kind, so it stays", std::vector<uint64_t>{};
        out.push_back(part.ptr);
    }
    out.push_back(car);
    why.clear();
    return out;
}

// The game's own list of places in a property (read in game 2026-12-17, build 1.0.2.1): 0x40 bytes each. A place of type
// 0x4A9327BF is a parking spot, named slotid_vehicle_K (or valet_parking). Their sum over the owned properties is the
// second number of "13/13 vehicles stored"; a garage_03 put into a one-car garage does not change it.
struct Lot {
    uint32_t name, id, zero[2];
    float x, y, z, w;  // w repeats x
    float heading;     // radians
    uint32_t type, unused, flags;
    uint32_t rest[4];
};
static_assert(sizeof(Lot) == 0x40, "place record");
constexpr uint32_t kParkingLot = 0x4A9327BFu;

inline int parkingLots(const std::vector<Lot>& lots) {
    int n = 0;
    for (const Lot& l : lots) n += l.type == kParkingLot && vehicleSpot(l.name) >= 0;
    return n;
}

// The list with a place for each spot of the garage item: the missing ones are copies of spot 0, in steps of 3 m to its
// right and left in turn, so that two cars never share a place. Unchanged when nothing is missing or spot 0 is not there.
inline std::vector<Lot> extendLots(const std::vector<Lot>& lots, int spots) {
    std::vector<Lot> out = lots;
    const Lot* first = nullptr;
    for (const Lot& l : lots)
        if (l.type == kParkingLot && l.name == spotSlot(0)) first = &l;
    if (!first) return out;
    for (int k = 1; k < spots && k < kMaxGarageSize; ++k) {
        bool there = false;
        for (const Lot& l : lots) there = there || (l.type == kParkingLot && l.name == spotSlot(k));
        if (there) continue;
        Lot add = *first;
        const float side = 3.f * static_cast<float>((k + 1) / 2) * (k % 2 ? 1.f : -1.f);
        add.name = spotSlot(k);
        add.x += std::cos(first->heading) * side;
        add.y += std::sin(first->heading) * side;
        add.w = add.x;
        out.push_back(add);
    }
    return out;
}

}  // namespace vhgarage
