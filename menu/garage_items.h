// Garage experiment [Lab] (2026-12-14, docs/GARAGE-RESEARCH.md): the pure part, no game access, tested by
// tests/garagetest.cpp. Garage items are named garage_0N (N parking spots); a parked car is an item whose slot is
// slotid_vehicle_K under the garage item, its parts are child items under the car.
// The item layout and the garage naming follow worldsmith by worldsmithh (as used in Raxu14/palmline, GPL-3.0);
// this is our own code, see NOTICE.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace vhgarage {

// The garage items in the game's item database (read in game 2026-12-17): garage_01, 02, 03, 05 and 10.
constexpr int kMaxGarageSize = 10;
constexpr int kMaxSpot = 39;        // slotid_vehicle_0 .. slotid_vehicle_39

// Rockstar's one-at-a-time hash, as the game hashes item and slot names (names here are lower case already).
inline uint32_t joaat(const std::string& s) {
    uint32_t h = 0;
    for (unsigned char c : s) {
        h += c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

inline uint32_t garageHash(int spots) { return joaat((spots < 10 ? "garage_0" : "garage_") + std::to_string(spots)); }
inline uint32_t spotSlot(int spot) { return joaat("slotid_vehicle_" + std::to_string(spot)); }

// N for garage_0N, 0 for anything else.
inline int garageSpots(uint32_t itemHash) {
    for (int n = 1; n <= kMaxGarageSize; ++n)
        if (garageHash(n) == itemHash) return n;
    return 0;
}
// K for slotid_vehicle_K, -1 for anything else.
inline int vehicleSpot(uint32_t slot) {
    for (int k = 0; k <= kMaxSpot; ++k)
        if (spotSlot(k) == slot) return k;
    return -1;
}

struct InvItem {
    uint64_t ptr = 0;
    uint32_t hash = 0;
    uint64_t parent = 0;
    uint32_t slot = 0;
};

inline const InvItem* byPtr(const std::vector<InvItem>& all, uint64_t p) {
    for (const InvItem& i : all)
        if (i.ptr == p) return &i;
    return nullptr;
}

// Which car to copy and where. The car's parts are copied with it.
struct Plan {
    bool ok = false;
    std::string why;              // when !ok
    uint64_t garage = 0;          // garage item
    int spots = 0;                // N of garage_0N
    uint32_t property = 0;        // hash of the garage's grandparent (the property it belongs to)
    uint64_t source = 0;          // car item to copy
    uint32_t sourceHash = 0;
    int extraSpot = -1;           // the spot it goes to
    std::vector<std::pair<uint32_t, uint32_t>> parts;  // (slot, hash) of the source car's children
};

// A garage_0N sits in slotid_garage of a container, the container in a property. slotid_garage_container is a garage you
// drive into; slotid_garage_container_ambient is the parking of a safehouse (fact from NotHGM/save-garage).
inline bool inRealGarage(const std::vector<InvItem>& all, const InvItem& garage) {
    const InvItem* container = byPtr(all, garage.parent);
    return container && container->slot == joaat("slotid_garage_container");
}

// The first free spot 0..N-1, in a garage you drive into when there is one, and the first parked car as the source.
// source / target: the item of the car / garage the user chose, 0 = take the first one.
inline Plan planFreeSpot(const std::vector<InvItem>& all, uint64_t source = 0, uint64_t target = 0) {
    Plan p;
    p.why = source ? "the chosen car is not parked there any more" : "no parked car found (garage_01..09)";
    for (const InvItem& i : all) {
        if (source && i.ptr != source) continue;
        const InvItem* g = byPtr(all, i.parent);
        const int n = g ? garageSpots(g->hash) : 0, k = vehicleSpot(i.slot);
        if (!n || k < 0 || k >= n || i.hash == 0) continue;
        p.source = i.ptr;
        p.sourceHash = i.hash;
        break;
    }
    if (!p.source) return p;
    p.why = target ? "the chosen garage has no free spot" : "every garage is full, no free spot";
    for (std::size_t pass = 0; pass < 2 * all.size(); ++pass) {  // garages you drive into first, then any
        const InvItem& g = all[pass % all.size()];
        const int n = garageSpots(g.hash);
        if (!n || (target ? g.ptr != target : pass < all.size() && !inRealGarage(all, g))) continue;
        for (int k = 0; k < n && !p.ok; ++k) {
            bool used = false;
            for (const InvItem& i : all) used = used || (i.parent == g.ptr && i.slot == spotSlot(k));
            if (used) continue;
            p.ok = true;
            p.garage = g.ptr;
            p.spots = n;
            p.extraSpot = k;
            const InvItem* parent = byPtr(all, g.parent);
            const InvItem* grand = parent ? byPtr(all, parent->parent) : nullptr;
            p.property = grand ? grand->hash : 0;
        }
        if (p.ok) break;
    }
    if (!p.ok) return p;
    for (const InvItem& i : all)
        if (i.parent == p.source) p.parts.push_back({i.slot, i.hash});
    return p;
}

inline std::vector<std::pair<uint32_t, uint32_t>> partsOf(const std::vector<InvItem>& all, uint64_t car) {
    std::vector<std::pair<uint32_t, uint32_t>> parts;
    for (const InvItem& i : all)
        if (i.parent == car) parts.push_back({i.slot, i.hash});
    std::sort(parts.begin(), parts.end());
    return parts;
}

// Another parked car with the same item and the same parts exists.
inline bool hasExactCopy(const std::vector<InvItem>& all, const InvItem& car, uint64_t notInGarage = 0) {
    const auto parts = partsOf(all, car.ptr);
    for (const InvItem& o : all) {
        if (o.hash != car.hash || o.ptr == car.ptr || o.parent == notInGarage || vehicleSpot(o.slot) < 0) continue;
        const InvItem* g = byPtr(all, o.parent);
        if (g && garageSpots(g->hash) && partsOf(all, o.ptr) == parts) return true;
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
