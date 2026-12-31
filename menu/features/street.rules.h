// Clothes of people in the street, every rule that needs no game: whose look is worth reading, which kinds of pieces are offered, in what
// order people are read, and what a piece is called. features/street.cpp reads them through the dresser; tests/dressertest.cpp tries this
// file on made-up people.
//
// The models are those of the menu's own library (VINCO_BaseCatalog.tsv, names in VINCO_ModelNames.tsv). Nobody of the story is in the
// table below, no gang, and nobody whose look is swimwear, party underwear or nothing at all.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>
#include "../text_core.h"
#include "dresser.rules.h"

namespace vinco::street {

struct Source {  // somebody whose look is read
    uint64_t model = 0;
    std::string origin;  // "Golfer"
    bool woman = false;
};

// ---- Who --------------------------------------------------------------------------------------------------------------
struct Crowd {
    const char* word;  // in the model's name: a_<m or f>_<age>_<area>_<word>_<dress>_...
    const char* title;
};
inline constexpr Crowd kCrowds[] = {
    {"motorcyclesport", "Motorcyclist"}, {"hiphop", "Hip-hop fan"},     {"golfer", "Golfer"},          {"corporate", "Office worker"}, {"recreationalhunters", "Hunter"},
    {"cyclist", "Cyclist"},              {"motorcycleclassic", "Biker"}, {"altfashion", "Fashion fan"}, {"wealthyoldmoney", "Wealthy resident"}, {"hiker", "Hiker"},
    {"motocross", "Motocross rider"},    {"streetwear", "Streetwear"},  {"genpopcountryrural", "Country resident"}, {"hipsterarty", "Artist"}, {"genpopfishing", "Angler"},
    {"hypebeast", "Trainer collector"},  {"skatewear", "Skater"},       {"touristglam", "Holidaymaker"}, {"mudpark", "Mud park visitor"}, {"yachtwear", "Yacht guest"},
    {"entrepreneurbohemian", "Shop owner"}, {"speedwaycrowd", "Race fan"}, {"daywearelegant", "Elegant resident"}, {"raver", "Raver"}, {"basketball", "Basketball player"},
    {"activeweartennis", "Tennis player"}, {"pilothobby", "Hobby pilot"}, {"boatowner", "Boat owner"}, {"sportsfan", "Sports fan"},  {"streetartist", "Street artist"},
    {"genpopcuban", "Resident"},         {"localdaywear", "Local"},     {"shopping", "Shopper"},       {"ruralhippie", "Hippie"},
    {"rydemedriver", "Ride driver"},     {"camperrvpark", "Camper"},    {"artbuyer", "Art buyer"},      {"genpop", "Passer-by"}};
inline constexpr const char* kDress[] = {"casual", "formal", "mixed", "nightlife", "sport", "sports"};  // what the look is made for; others are left out

// The place in kCrowds, -1: not one of ours. NAME is the model's own name, in small letters.
inline int crowdOf(std::string_view name, bool* woman = nullptr) {
    const auto part = textcore::cells(name, '_');
    if (part.size() < 7 || part[0] != "a" || (part[1] != "m" && part[1] != "f")) return -1;
    if (std::none_of(std::begin(kDress), std::end(kDress), [&](const char* d) { return part[5] == d; })) return -1;
    if (woman) *woman = part[1] == "f";
    for (std::size_t i = 0; i < std::size(kCrowds); ++i)
        if (part[4] == kCrowds[i].word) return static_cast<int>(i);
    return -1;
}
// The name inside the brackets of "Shown name (model_name)", else all of it.
inline std::string_view modelNameIn(std::string_view shown) {
    const std::size_t open = shown.rfind('(');
    return !shown.empty() && shown.back() == ')' && open != std::string_view::npos ? shown.substr(open + 1, shown.size() - open - 2) : shown;
}
struct Known {  // a model of the library
    uint64_t model = 0;
    std::string name;
};
// The people of your kind of body in the order they are read: one of each group first, then the second ones. A uniform of the game stands
// behind every second group, one of each kind of work first: holsters and body armour are found there.
inline std::vector<Source> sourcesOf(const std::vector<Known>& known, const std::vector<dresser::Uniform>& uniforms, bool woman) {
    struct Placed {
        std::size_t round, group;
        Source who;
    };
    const auto inTurns = [](std::vector<Placed> all) {
        std::stable_sort(all.begin(), all.end(), [](const Placed& l, const Placed& r) { return l.round != r.round ? l.round < r.round : l.group < r.group; });
        return all;
    };
    std::array<std::size_t, std::size(kCrowds)> seen{};
    std::vector<Placed> crowd, work;
    std::vector<uint64_t> taken;
    const auto fresh = [&](uint64_t model) {
        if (!model || std::find(taken.begin(), taken.end(), model) != taken.end()) return false;
        return taken.push_back(model), true;
    };
    for (const Known& k : known) {
        bool hers = false;
        const int group = crowdOf(modelNameIn(k.name), &hers);
        if (group < 0 || hers != woman || !fresh(k.model)) continue;
        const std::size_t at = static_cast<std::size_t>(group);
        crowd.push_back({seen[at]++, at, {k.model, kCrowds[at].title, hers}});
    }
    std::array<std::size_t, dresser::kJobs> jobs{};
    for (const dresser::Uniform& u : uniforms) {
        if (u.woman != woman || !fresh(u.key)) continue;
        const std::size_t at = static_cast<std::size_t>(u.job);
        const std::size_t bracket = u.name.rfind(" (");
        work.push_back({jobs[at]++, at, {u.key, u.name.substr(0, bracket), woman}});
    }
    crowd = inTurns(std::move(crowd)), work = inTurns(std::move(work));
    std::vector<Source> out;
    for (std::size_t c = 0, w = 0; c < crowd.size() || w < work.size();) {
        for (int i = 0; i < 2 && c < crowd.size(); ++i) out.push_back(crowd[c++].who);
        if (w < work.size()) out.push_back(work[w++].who);
    }
    return out;
}

// ---- What -------------------------------------------------------------------------------------------------------------
// By the title of dresser::kCategories: what no shop has comes first. NONE of these is offered: pieces that belong under other clothes, and
// a parachute that would open for nobody.
inline constexpr const char* kFirstKinds[] = {"Gloves", "Rings", "Belts", "Holsters", "Body armor", "Vests", "Bags", "Watches", "Necklaces", "Bracelets", "Neckwear", "Suspenders"};
inline constexpr const char* kNoKinds[] = {"", "Swimsuits & bodysuits", "Piercings", "Parachutes"};
inline bool offered(uint32_t category) {
    const std::string_view kind = dresser::title(category);
    return std::none_of(std::begin(kNoKinds), std::end(kNoKinds), [&](const char* no) { return kind == no; });
}
inline std::size_t rankOf(std::string_view kind) {
    const auto at = std::find_if(std::begin(kFirstKinds), std::end(kFirstKinds), [&](const char* k) { return kind == k; });
    return static_cast<std::size_t>(at - std::begin(kFirstKinds));  // all the others share the last place
}

// ---- Its name ---------------------------------------------------------------------------------------------------------
// The first colour among the game's words for a piece, "" without one. Most pieces of no shop have no words at all.
inline const char* colourIn(std::string_view words) {
    static constexpr const char* kColours[] = {"black", "white", "grey", "gray", "red", "blue", "navy", "green", "olive", "khaki", "brown", "tan", "beige", "yellow", "orange", "pink", "purple", "gold", "silver"};
    const std::string low = textcore::lower(std::string(words));
    std::size_t first = std::string::npos;
    const char* found = "";
    for (const char* const colour : kColours) {
        const std::size_t length = std::string_view(colour).size();
        for (std::size_t at = low.find(colour); at != std::string::npos; at = low.find(colour, at + 1)) {
            const auto letter = [&](std::size_t i) { return i < low.size() && low[i] >= 'a' && low[i] <= 'z'; };
            if ((at && letter(at - 1)) || letter(at + length)) continue;
            if (at < first) first = at, found = colour;
            break;
        }
    }
    return std::string_view(found) == "gray" ? "grey" : found;
}

struct Item {
    dresser::Piece piece;
    uint64_t model = 0;  // whose look has it
    std::string origin;  // "Golfer"
    const char* kind = "";
    const char* colour = "";
    int number = 0;      // of its kind, in the order they were found
};
inline std::string nameOf(const Item& item) {  // "Gloves 3, black"
    return std::string(item.kind) + " " + std::to_string(item.number) + (*item.colour ? std::string(", ") + item.colour : std::string());
}

struct Kind {
    const char* title = "";
    int count = 0;
};
class Found {  // everything read so far, for one kind of body
public:
    // How many are new. SKIP(goods): the wardrobe has it already. WORDS(goods): the game's words for it.
    template <class Skip, class Words> int add(const Source& who, const std::vector<dresser::Piece>& pieces, Skip skip, Words words) {
        int fresh = 0;
        for (const dresser::Piece& p : pieces) {
            if (!p.goods || !offered(p.category) || skip(p.goods)) continue;
            if (std::any_of(items_.begin(), items_.end(), [&](const Item& i) { return i.piece.goods == p.goods && i.piece.variant == p.variant; })) continue;
            const char* const title = dresser::title(p.category);
            auto kind = std::find_if(kinds_.begin(), kinds_.end(), [&](const Kind& k) { return std::string_view(k.title) == title; });
            if (kind == kinds_.end()) {
                kind = std::find_if(kinds_.begin(), kinds_.end(), [&](const Kind& k) { return rankOf(k.title) > rankOf(title); });
                kind = kinds_.insert(kind, Kind{title, 0});
            }
            items_.push_back({p, who.model, who.origin, title, colourIn(words(p.goods)), ++kind->count});
            ++fresh;
        }
        return fresh;
    }
    const std::vector<Item>& items() const { return items_; }
    const std::vector<Kind>& kinds() const { return kinds_; }
    const Item* find(uint32_t goods) const {
        const auto at = std::find_if(items_.begin(), items_.end(), [goods](const Item& i) { return i.piece.goods == goods; });
        return at == items_.end() ? nullptr : &*at;
    }

private:
    std::vector<Item> items_;
    std::vector<Kind> kinds_;
};

}  // namespace vinco::street
