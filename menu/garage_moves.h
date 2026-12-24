// Copying a parked car into a free spot and taking a double one out: what comes next, decided from a fresh list of the items. No
// access to the game: the menu reads the list, books and writes what these say. Tested by tests/garagetest.cpp.
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

#include "garage_items.h"

namespace vhgarage {

// A copy goes over several ticks: the game puts a booked car into its list some frames later, and adds some of the parts itself.
struct Copy {
    enum Stage { none, looking, completing };
    static constexpr uint64_t kLookEvery = 100, kSettle = 500;  // ms
    static constexpr uint64_t kMostWait = 30000;                // ms the second step waits for a quiet moment
    static constexpr int kMostLooks = 20;
    static constexpr uint64_t kSlowList = 50;                   // ms; such a list counts as ten looks: nobody stands still for 2 s
    static constexpr std::size_t kMostStrange = 20;

    int stage = none;
    uint64_t next = 0;  // the time of the next step, ms
    Plan plan;

    // Right after the car's item was booked. `before`: the items as they were.
    void begin(const Plan& p, const std::vector<InvItem>& before, uint64_t now) {
        *this = Copy{};
        stage = looking;
        next = now + kLookEvery;
        plan = p;
        for (const InvItem& i : before) before_.push_back(i.ptr);
        std::sort(before_.begin(), before_.end());
    }
    bool due(uint64_t now) const { return stage != none && now >= next; }
    bool late(uint64_t now) const { return stage != none && now >= next + kMostWait; }

    // Is the new car in its spot? `took`: how long reading the list took, ms.
    enum class Seen { there, notYet, never };
    Seen look(const std::vector<InvItem>& all, uint64_t took, uint64_t now) {
        for (const InvItem& i : all)
            if (i.ptr && i.parent == plan.garage && i.slot == spotSlot(plan.extraSpot) && i.hash == plan.sourceHash) {
                made_ = i.ptr;
                stage = completing;
                next = now + kSettle;
                return Seen::there;
            }
        looks_ += took > kSlowList ? kMostLooks / 2 : 1;
        if (looks_ >= kMostLooks) return Seen::never;
        next = now + kLookEvery;
        return Seen::notYet;
    }
    // What came into the inventory since then, for the log when the car did not get into its spot.
    std::vector<InvItem> strange(const std::vector<InvItem>& all) const {
        std::vector<InvItem> out;
        for (const InvItem& i : all)
            if (out.size() < kMostStrange && !std::binary_search(before_.begin(), before_.end(), i.ptr)) out.push_back(i);
        return out;
    }

    // The two cars, looked up anew: a load or a sale can have come in between, and then their old addresses hold something else.
    const InvItem* source(const std::vector<InvItem>& all) const { return sameCar(all, plan.source); }
    const InvItem* made(const std::vector<InvItem>& all) const {
        const InvItem* car = sameCar(all, made_);
        return car && car->parent == plan.garage && car->slot == spotSlot(plan.extraSpot) ? car : nullptr;
    }
    // The parts of the old car that the game has not put into the new one itself.
    std::vector<CarPart> missing(const std::vector<InvItem>& all) const {
        std::vector<CarPart> out;
        const std::vector<CarPart> there = partsOf(all, made_);
        for (const CarPart& p : plan.parts)
            if (std::none_of(there.begin(), there.end(), [&p](const CarPart& t) { return t.slot == p.slot; })) out.push_back(p);
        return out;
    }

private:
    const InvItem* sameCar(const std::vector<InvItem>& all, uint64_t ptr) const {
        const InvItem* car = byPtr(all, ptr);
        return car && car->hash && car->hash == plan.sourceHash ? car : nullptr;
    }
    std::vector<uint64_t> before_;  // sorted
    int looks_ = 0;
    uint64_t made_ = 0;
};

// What the game keeps about a saved car (colours, plate, damage ...). A copy is the same but for the number that tells cars apart,
// "it is parked", and the property its garage belongs to.
using CarRecord = std::array<unsigned char, 0x38>;
constexpr uint64_t kCarRecordAt = 0x50;  // in the car's item
inline CarRecord parkedCopy(CarRecord record, uint32_t serial, uint32_t property) {
    constexpr std::size_t kSerial = 0x0C, kPlace = 0x1C, kProperty = 0x20;
    constexpr unsigned char kParked = 0x30;
    std::memcpy(record.data() + kSerial, &serial, sizeof serial);
    record[kPlace] = kParked;
    std::memcpy(record.data() + kProperty, &property, sizeof property);
    return record;
}

// Takes the items away in this order and stops at the first one that stays. `take(item)`: is it gone. The answer: how many are.
template <class Take>
std::size_t takeInOrder(const std::vector<uint64_t>& items, Take&& take) {
    std::size_t gone = 0;
    while (gone < items.size() && take(items[gone])) ++gone;
    return gone;
}

}  // namespace vhgarage
