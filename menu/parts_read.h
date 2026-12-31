// The game's list of the parts of its display, read once for somebody who asks about many parts in one go. vhgs::gamePhases() asks
// about ten parts in every frame and then what covers the world, which asks about two more: that were twelve walks through the list,
// each with its own reads of the game's memory, and is one now. The answers are those of vhstate::partShown and vhstate::coveredBy.
// Good for one moment: again(), ask, and ask anew in the next frame. No game, no window: tests/screentest.cpp counts the reads.
#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "forward/M3.state.h"

namespace vhstate {

template <class Copy>
class PartsRead {
public:
    explicit PartsRead(Copy copy) : copy_(std::move(copy)) {}  // a function, or something small that is called like one
    void again(uint64_t image) { image_ = image, taken_ = false, list_.clear(); }  // the memory of the list is kept
    // 1 it is up, 0 it is not, -1 cannot tell: as partShown. The list is read with the first question, the state of a part when it is
    // asked about first.
    int shown(uint32_t hash) {
        if (!taken_) taken_ = true, eachPart(copy_, image_, [&](const PartEntry& e) { return list_.push_back({e.hash, e.part, kNotAsked}), true; });
        for (One& o : list_) {  // what could be read of a list that broke off counts, as for partShown
            if (o.hash != hash) continue;
            if (o.state == kNotAsked) o.state = partState(copy_, image_, o.part);
            return o.state;
        }
        return -1;
    }
    const char* coveredBy() { return vhstate::coveredBy(copy_, image_, [this](uint32_t hash) { return shown(hash) == 1; }); }

private:
    static constexpr int kNotAsked = 2;
    struct One { uint32_t hash; uint64_t part; int state; };
    Copy copy_;
    uint64_t image_ = 0;
    bool taken_ = false;
    std::vector<One> list_;
};

}  // namespace vhstate
