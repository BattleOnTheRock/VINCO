// Garage experiment [Lab] (2026-12-14, docs/GARAGE-RESEARCH.md): the pure part, no game access, tested by
// tests/garagetest.cpp. Garage items are named garage_0N (N parking spots); a parked car is an item whose slot is
// slotid_vehicle_K under the garage item, its parts are child items under the car.
// The item layout and the garage naming follow worldsmith by worldsmithh (as used in Raxu14/palmline, GPL-3.0);
// this is our own code, see NOTICE.md.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vhgarage {

constexpr int kMaxGarageSize = 9;   // garage_01 .. garage_09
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

inline uint32_t garageHash(int spots) { return joaat("garage_0" + std::to_string(spots)); }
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

// Which car to copy and where: the smallest garage that holds a car; the first free spot at or beyond its size
// (spot N for garage_0N, so one past the last spot the game shows). The car's parts are copied with it.
struct Plan {
    bool ok = false;
    std::string why;              // when !ok
    uint64_t garage = 0;          // garage item
    int spots = 0;                // N of garage_0N
    uint32_t property = 0;        // hash of the garage's grandparent (the property it belongs to)
    uint64_t source = 0;          // car item to copy
    uint32_t sourceHash = 0;
    int extraSpot = -1;           // spot beyond the limit
    std::vector<std::pair<uint32_t, uint32_t>> parts;  // (slot, hash) of the source car's children
};

inline Plan planExtraSpot(const std::vector<InvItem>& all) {
    Plan best;
    best.why = "no garage with a parked car found (garage_01..09)";
    for (const InvItem& g : all) {
        const int n = garageSpots(g.hash);
        if (!n || (best.ok && n >= best.spots)) continue;
        const InvItem* car = nullptr;
        bool used[kMaxSpot + 1] = {};
        for (const InvItem& i : all) {
            if (i.parent != g.ptr || i.hash == 0) continue;
            const int k = vehicleSpot(i.slot);
            if (k < 0) continue;
            used[k] = true;
            if (!car || (vehicleSpot(car->slot) >= n && k < n)) car = &i;  // prefer a car in a shown spot
        }
        if (!car) continue;
        int extra = -1;
        for (int k = n; k <= kMaxSpot && extra < 0; ++k)
            if (!used[k]) extra = k;
        if (extra < 0) continue;
        Plan p;
        p.ok = true;
        p.garage = g.ptr;
        p.spots = n;
        const InvItem* parent = byPtr(all, g.parent);
        const InvItem* grand = parent ? byPtr(all, parent->parent) : nullptr;
        p.property = grand ? grand->hash : 0;
        p.source = car->ptr;
        p.sourceHash = car->hash;
        p.extraSpot = extra;
        for (const InvItem& i : all)
            if (i.parent == car->ptr) p.parts.push_back({i.slot, i.hash});
        best = p;
    }
    return best;
}

// Cars parked at or beyond their garage's size, with every descendant: children before their parents, so each
// remove takes a leaf. Used to undo the experiment.
inline std::vector<uint64_t> extraSpotItems(const std::vector<InvItem>& all) {
    std::vector<uint64_t> out;
    for (const InvItem& car : all) {
        const InvItem* g = byPtr(all, car.parent);
        const int n = g ? garageSpots(g->hash) : 0;
        const int k = vehicleSpot(car.slot);
        if (!n || k < n || car.hash == 0) continue;
        // depth-first, post-order
        std::vector<std::pair<uint64_t, bool>> stack{{car.ptr, false}};
        while (!stack.empty()) {
            auto [p, expanded] = stack.back();
            stack.pop_back();
            if (expanded) {
                out.push_back(p);
                continue;
            }
            stack.push_back({p, true});
            for (const InvItem& c : all)
                if (c.parent == p && c.ptr != p) stack.push_back({c.ptr, false});
            if (stack.size() > 4096) break;  // a cycle would be a read error: stop
        }
    }
    return out;
}

}  // namespace vhgarage
