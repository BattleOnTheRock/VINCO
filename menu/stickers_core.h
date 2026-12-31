// Stickers on the car: which places of its own list hold stickers and designs, which one comes next, and what was there before. They are parts
// of the game's workshop: each has its place, and its size and lie come with the part. No game. Tested by tests/stickerstest.cpp; the game's
// side is stickers.inc.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace vinco::stickers {

struct Place {
    uint32_t place = 0;
    std::vector<uint32_t> parts;  // in the game's order
};
using Shelf = std::vector<Place>;

// OFFERED: the numbers of the car's own list. ORDER: the places that count, in the order of the row. FITS says no to what this model has refused.
template <class PlaceOf, class Fits>
Shelf shelfOf(const std::vector<uint32_t>& offered, const uint32_t* order, std::size_t places, PlaceOf&& placeOf, Fits&& fits) {
    Shelf all(places);
    for (std::size_t i = 0; i < places; ++i) all[i].place = order[i];
    for (const uint32_t part : offered) {
        const uint32_t at = placeOf(part);
        for (Place& p : all)
            if (at && p.place == at && std::find(p.parts.begin(), p.parts.end(), part) == p.parts.end() && fits(part, at)) p.parts.push_back(part);
    }
    all.erase(std::remove_if(all.begin(), all.end(), [](const Place& p) { return p.parts.empty(); }), all.end());
    return all;
}
// The part of PLACE the car has, 0: none. A part that is not on the shelf counts as well: ON has each part of the car with its place.
using On = std::vector<std::pair<uint32_t, uint32_t>>;  // part, place
inline uint32_t onPlace(const On& on, uint32_t place) {
    for (const auto& [part, at] : on) if (at == place) return part;
    return 0;
}
inline std::size_t usedOf(const Shelf& shelf, const On& on) {
    return static_cast<std::size_t>(std::count_if(shelf.begin(), shelf.end(), [&](const Place& p) { return onPlace(on, p.place) != 0; }));
}
// One step from HAS: through the parts of the place, and after the last one nothing (0), then from the front again.
inline uint32_t step(const Place& place, uint32_t has, int way) {
    const int n = static_cast<int>(place.parts.size());
    const auto at = std::find(place.parts.begin(), place.parts.end(), has);
    const int from = has && at != place.parts.end() ? static_cast<int>(at - place.parts.begin()) : n;  // n: nothing, or one the shelf does not have
    const int to = (from + (way < 0 ? n : 1)) % (n + 1);
    return to == n ? 0 : place.parts[static_cast<std::size_t>(to)];
}

// What each place of one car had before the first change here.
class Before {
public:
    void note(uint32_t place, uint32_t had) {
        if (place && !knows(place)) all_.emplace_back(place, had);
    }
    bool knows(uint32_t place) const {
        return std::any_of(all_.begin(), all_.end(), [place](const auto& b) { return b.first == place; });
    }
    const std::vector<std::pair<uint32_t, uint32_t>>& all() const { return all_; }  // place, part; 0: it was empty
    bool empty() const { return all_.empty(); }
    void clear() { all_.clear(); }

private:
    std::vector<std::pair<uint32_t, uint32_t>> all_;
};

}  // namespace vinco::stickers
