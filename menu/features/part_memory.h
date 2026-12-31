// What the game would not put on a car, by model: a part that was refused, or that threw wheels or body off, is not offered again for this
// model, in no later session either. Kept in VINCO_PartsRefused.tsv, one line each: model, part, both as numbers. No game in here, no
// Windows. Tested by tests/partmemorytest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../text_core.h"

namespace vinco::partmemory {

class Refused {
public:
    static constexpr std::size_t kMost = 6000;  // the oldest go first

    void read(textcore::Lines lines) {
        all_.clear();
        for (std::string_view line; lines.next(line);) {
            const std::vector<std::string_view> c = textcore::cells(line);
            uint64_t model = 0, part = 0;
            if (c.size() >= 2 && textcore::hexNumber(c[0], model) && textcore::hexNumber(c[1], part) && part <= 0xFFFFFFFFull) add(model, static_cast<uint32_t>(part));
        }
    }
    std::string text() const {
        std::string out = "# Parts the game did not put on a model: they are not offered for it any more. Model, part. Delete a line and the part is offered again.\n";
        char b[40];
        for (const auto& [model, part] : all_) std::snprintf(b, sizeof b, "0x%016llX\t0x%08X\n", static_cast<unsigned long long>(model), part), out += b;
        return out;
    }
    // True when something changed: then it has to be written.
    bool add(uint64_t model, uint32_t part) {
        if (!model || !part || holds(model, part)) return false;
        if (all_.size() >= kMost) all_.erase(all_.begin());
        all_.emplace_back(model, part);
        return true;
    }
    bool remove(uint64_t model, uint32_t part) { return drop([&](const One& o) { return o == One(model, part); }); }  // it went on after all
    bool forget(uint64_t model) { return drop([&](const One& o) { return o.first == model; }); }
    bool holds(uint64_t model, uint32_t part) const { return std::find(all_.begin(), all_.end(), One(model, part)) != all_.end(); }
    std::size_t count(uint64_t model) const {
        return static_cast<std::size_t>(std::count_if(all_.begin(), all_.end(), [&](const One& o) { return o.first == model; }));
    }

private:
    using One = std::pair<uint64_t, uint32_t>;
    template <class Which> bool drop(Which which) {
        const auto from = std::remove_if(all_.begin(), all_.end(), which);
        const bool any = from != all_.end();
        all_.erase(from, all_.end());
        return any;
    }
    std::vector<One> all_;
};

}  // namespace vinco::partmemory
