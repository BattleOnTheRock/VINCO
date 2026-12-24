// The wardrobe studio: to which of its seven places a piece belongs that is not in the clothing catalogue (a piece of a uniform), and what
// a new piece has taken the place of. No game: tests/wornplacetest.cpp includes this file alone.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "features/dresser.rules.h"
#include "text_core.h"

namespace wornplace {

enum { HEAD, GLASSES, TOP, JACKET, LEGS, FEET, EXTRAS };  // in the order of the studio's list

// By what it covers. A dress covers the upper body and the legs: it is a top.
constexpr int ofCover(uint32_t cover) {
    using namespace vinco::dresser;
    return cover & kHead ? HEAD : cover & kUpper ? TOP : cover & kLegs ? LEGS : cover & kFeet ? FEET : EXTRAS;
}
// What a category covers, asked by its title ("Pants", "Body armor"); 0: there is none of that name.
constexpr uint32_t coverOfTitle(std::string_view title) {
    for (const auto& c : vinco::dresser::kCategories)
        if (title == c.title) return c.cover;
    return 0;
}
// By the title of its category: what is worn over something else and glasses have places of their own, for the rest it is what they cover.
inline int placeOfPieceCat(std::string_view title) {
    static constexpr struct { const char* word; int place; } kWords[] = {{"glasses", GLASSES}, {"jacket", JACKET}, {"coat", JACKET},
                                                                         {"vest", JACKET},     {"armour", JACKET}, {"armor", JACKET}};
    const std::string low = textcore::lower(std::string(title));
    for (const auto& w : kWords)
        if (low.find(w.word) != std::string::npos) return w.place;
    return ofCover(coverOfTitle(title));
}

// The categories of the pieces that were seen on somebody. What a piece is stays true, so they are kept when it comes off or when the game
// cannot be read for a moment.
class Seen {
public:
    void note(uint32_t item, uint32_t category) { category_[item] = category; }
    const char* title(uint32_t item) const {  // "": never seen
        const auto at = category_.find(item);
        return at == category_.end() ? "" : vinco::dresser::title(at->second);
    }

private:
    std::unordered_map<uint32_t, uint32_t> category_;
};

// NOW went on: the older pieces of its place that are no longer worn go out of the list of what was tried on. HERE(item): tried on since the
// last load. ISON(item): the game says it is on; asked only when it can be read (READABLE). When not, the place alone decides, and
// accessories stay, because one can wear several.
template <class Worn, class Place, class Here, class IsOn>
std::size_t dropReplaced(std::vector<Worn>& worn, uint32_t now, bool readable, Place placeOf, Here here, IsOn isOn) {
    const int place = placeOf(now);
    const std::size_t before = worn.size();
    worn.erase(std::remove_if(worn.begin(), worn.end(), [&](const Worn& w) {
                   return w.item != now && here(w.item) && placeOf(w.item) == place && (readable ? !isOn(w.item) : place != EXTRAS);
               }), worn.end());
    return before - worn.size();
}

}  // namespace wornplace
