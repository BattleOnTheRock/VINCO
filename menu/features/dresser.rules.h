// Clothes: every rule that needs no game. What a piece covers, what comes off for something new, who wears a uniform and how those models
// are named. dresser.cpp and armour.cpp ask the game and carry out what is decided here; tests/dressertest.cpp tries it.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>
#include "../text_core.h"
#include "people.rules.h"

namespace vinco::dresser {

// ---- A piece ----------------------------------------------------------------------------------------------------------
enum Cover : uint32_t { kUpper = 1, kLegs = 2, kFeet = 4, kHead = 8, kGear = 16 };  // gear: belt, bag, badge and the like
struct Piece {
    uint32_t goods = 0, variant = 0;  // variant 0: the default one
    uint32_t category = 0;            // the game's word for its place, as a hash
    uint32_t cover = 0;               // 0: no clothing but a part of the person
};

// The game's words for the places of clothes. What is not in here (head, skin, hair, beard, underwear) belongs to the person: it is never
// read as clothes and never taken off.
struct Category {
    const char* word;
    uint32_t cover;
    const char* title;     // as the clothing library calls it, where it has the same
    bool tellsJob = true;  // counts when somebody is taken for a policeman: shoes, glasses and gloves do not
};
inline constexpr Category kCategories[] = {
    {"coats", kUpper, "Coats"},          {"gilets", kUpper, "Vests"},          {"hoodies", kUpper, "Hoodies"},       {"jackets", kUpper, "Jackets"},
    {"shirts", kUpper, "Shirts"},        {"sweatshirts", kUpper, "Sweaters"},  {"tanktops", kUpper, "Tank tops"},    {"tshirts", kUpper, "T-shirts & tops"},
    {"vests", kUpper, "Vests"},

    {"dress", kUpper | kLegs, "Dresses"}, {"costume", kUpper | kLegs, "Outfits"}, {"cycling", kUpper | kLegs, "Unitards & suits"},

    {"pants", kLegs, "Pants"},           {"shorts", kLegs, "Shorts"},          {"skirts", kLegs, "Skirts"},

    {"shoes", kFeet, "Shoes", false},    {"boots", kFeet, "Shoes", false},     {"socks", kFeet, "Socks", false},

    {"hats", kHead, "Hats & caps"},      {"headphones", kHead, "Headphones"},  {"masks", kHead, "Masks & bandanas"}, {"bandanas", kHead, "Masks & bandanas"},
    {"goggles", kHead, "Glasses", false}, {"helmets", kHead, "Helmets"},       {"haircaps", kHead, "Hats & caps"},

    {"aprons", kGear, "Aprons"},         {"armorarm", kGear, "Body armor"},    {"armorleg", kGear, "Body armor"},    {"armortorso", kGear, "Body armor"},
    {"backpacks", kGear, "Bags"},        {"badges", kGear, "Badges"},          {"bagstraps", kGear, "Bags"},         {"beltbuckles", kGear, "Belts"},
    {"bracelets", kGear, "Bracelets"},   {"dufflebags", kGear, "Bags"},        {"gloves", kGear, "Gloves", false},   {"hairaccessories", kGear, "Hair accessories"},
    {"handbags", kGear, "Bags"},         {"holstersarm", kGear, "Holsters"},   {"holstersleg", kGear, "Holsters"},   {"holstersshoulder", kGear, "Holsters"},
    {"lights", kGear, "Lights"},         {"necklaces", kGear, "Necklaces"},    {"neckwear", kGear, "Neckwear"},      {"parachutes", kGear, "Parachutes"},
    {"patches", kGear, "Badges"},        {"piercings", kGear, "Piercings"},    {"pins", kGear, "Pins"},              {"rings", kGear, "Rings"},
    {"shades", kGear, "Glasses", false}, {"slings", kGear, "Slings"},          {"suspenders", kGear, "Suspenders"},  {"swimsuit", kGear, "Swimsuits & bodysuits"},
    {"watches", kGear, "Watches"},       {"wings", kGear, "Wings"},            {"wraps", kGear, "Wraps"},
};
inline constexpr const char* kCategoryHeads[] = {"", "alt", "proxy"};  // each word exists with these in front as well
inline constexpr auto kCategoryNumbers = [] {
    std::array<std::array<uint32_t, std::size(kCategoryHeads)>, std::size(kCategories)> all{};
    for (std::size_t i = 0; i < all.size(); ++i)
        for (std::size_t k = 0; k < all[i].size(); ++k) all[i][k] = textcore::hashDone(textcore::hashOn(textcore::hashOn(0, kCategoryHeads[k]), kCategories[i].word));
    return all;
}();
constexpr const Category* categoryOf(uint32_t category) {  // null: part of the person
    for (std::size_t i = 0; i < kCategoryNumbers.size(); ++i)
        for (const uint32_t number : kCategoryNumbers[i])
            if (number == category) return &kCategories[i];
    return nullptr;
}
constexpr uint32_t cover(uint32_t category) {
    const Category* const c = categoryOf(category);
    return c ? c->cover : 0;
}
constexpr const char* title(uint32_t category) {
    const Category* const c = categoryOf(category);
    return c ? c->title : "";
}
constexpr Piece pieceOf(uint32_t goods, uint32_t variant, uint32_t category) { return {goods, variant, category, cover(category)}; }

// ---- Lists of pieces --------------------------------------------------------------------------------------------------
inline bool isIn(const std::vector<Piece>& list, uint32_t goods) {
    return std::any_of(list.begin(), list.end(), [goods](const Piece& p) { return p.goods == goods; });
}
inline std::vector<Piece> clothesOf(const std::vector<Piece>& all) {  // without the person, each piece once
    std::vector<Piece> out;
    for (const Piece& p : all)
        if (p.cover && !isIn(out, p.goods)) out.push_back(p);
    return out;
}
// What comes off for something new: a piece goes when the new ones cover every place that it covers.
inline std::vector<uint32_t> replacedBy(const std::vector<Piece>& fresh, const std::vector<Piece>& worn) {
    uint32_t covered = 0;
    for (const Piece& p : fresh) covered |= p.cover;
    std::vector<uint32_t> off;
    for (const Piece& p : clothesOf(worn))
        if (!(p.cover & ~covered) && !isIn(fresh, p.goods)) off.push_back(p.goods);
    return off;
}
// What comes off when only `wanted` shall be on, of which `fresh` really are. In the place of one that did not come the old piece stays.
struct Leaving {
    std::vector<uint32_t> off, stays;
};
inline Leaving allOthers(const std::vector<Piece>& wanted, const std::vector<Piece>& fresh, const std::vector<Piece>& worn) {
    uint32_t open = 0;
    for (const Piece& p : wanted) open |= isIn(fresh, p.goods) ? 0u : p.cover;
    Leaving old;
    for (const Piece& p : clothesOf(worn)) {
        const auto its = std::find_if(wanted.begin(), wanted.end(), [&p](const Piece& w) { return w.goods == p.goods; });
        if (its == wanted.end()) (p.cover & open ? old.stays : old.off).push_back(p.goods);
        else if (its->variant != p.variant && !isIn(fresh, p.goods)) old.stays.push_back(p.goods);  // the same piece in another colour
    }
    return old;
}

// ---- Bodies -----------------------------------------------------------------------------------------------------------
constexpr uint32_t bodyKind(uint32_t word) { return word == 0 || word == 0xF6A70676u ? 0u : 1u; }  // 0 a man's, 1 a woman's

// ---- Who wears a uniform ----------------------------------------------------------------------------------------------
enum class Job : uint8_t { police, tactical, guards, military, fire, rescue, prison, park, other };  // in the order of the list
inline constexpr std::size_t kJobs = 9;
constexpr const char* jobForMods(Job job) {  // what vh.outfit says; "": no uniform somebody would take for one
    switch (job) {
    case Job::police: return "police";
    case Job::tactical: return "tactical";
    case Job::military: return "military";
    case Job::fire: return "fire";
    case Job::park: return "ranger";
    case Job::guards:
    case Job::prison: return "guard";
    case Job::rescue:
    case Job::other: break;
    }
    return "";
}
struct Work {
    const char* word;  // in the model's name
    Job job;
    const char* title;
};
inline constexpr Work kWork[] = {
    {"policeambient", Job::police, "Police officer"},
    {"policebeach", Job::police, "Beach patrol"},
    {"policebike", Job::police, "Motorbike police"},
    {"policeairport", Job::police, "Airport police"},
    {"policehelicopter", Job::police, "Police helicopter crew"},
    {"policeboat", Job::police, "Police boat crew"},
    {"policedispatch", Job::police, "Police dispatcher"},
    {"armoredswat", Job::tactical, "SWAT, armoured"},
    {"lightarmoredswat", Job::tactical, "SWAT, light armour"},
    {"tacticalheavy", Job::tactical, "Tactical unit, heavy"},
    {"tacticallight", Job::tactical, "Tactical unit, light"},
    {"policeairporttacticallight", Job::tactical, "Airport tactical unit"},
    {"securityguard", Job::guards, "Security guard"},
    {"securityguardbank", Job::guards, "Bank guard"},
    {"securityguardwarehouse", Job::guards, "Warehouse guard"},
    {"navycombat", Job::military, "Navy, combat"},
    {"navycasual", Job::military, "Navy, casual"},
    {"navypilot", Job::military, "Navy pilot"},
    {"navydressuniform", Job::military, "Navy, dress uniform"},
    {"coastguard", Job::military, "Coast Guard"},
    {"coastguardtacticalheavy", Job::military, "Coast Guard, tactical heavy"},
    {"coastguardtacticallight", Job::military, "Coast Guard, tactical light"},
    {"elitecoastguard", Job::military, "Elite Coast Guard"},
    {"elitecoastguardheavy", Job::military, "Elite Coast Guard, heavy"},
    {"firefighteruniform", Job::fire, "Firefighter"},
    {"firefighterstation", Job::fire, "Firefighter, station wear"},
    {"emt", Job::rescue, "Paramedic"},
    {"medicalstaff", Job::rescue, "Medical staff"},
    {"securityguardprison", Job::prison, "Prison guard"},
    {"parkranger", Job::park, "Park ranger"},
    {"airplanepilot", Job::other, "Airline pilot"},
    {"airlineattendant", Job::other, "Flight attendant"},
    {"driverbus", Job::other, "Bus driver"},
    {"postalworker", Job::other, "Postal worker"},
    {"sanitationworker", Job::other, "Refuse collector"},
    {"constructionworker", Job::other, "Builder"},
    {"genmech", Job::other, "Mechanic"},
    {"taxidriver", Job::other, "Taxi driver"},
    {"towtruckdriver", Job::other, "Tow truck driver"},
    {"dockworker", Job::other, "Dock worker"},
    {"industrialcleaner", Job::other, "Industrial cleaner"},
};

// Those models have names after one pattern, so no list of them is needed: every name that is possible is made, and the game is asked
// whether it has the model. s_<m or f>_x_<area>_<job>_00; the area is two letters, and the known ones come first.
inline constexpr char kKnownAreas[] = "aaabcactdthakckllclpmcobpgrrsyvbvcvdwbyh";
inline constexpr std::size_t kAreas = 26 * 26, kFirstAreas = (sizeof kKnownAreas - 1) / 2;
inline constexpr auto kAreaOrder = [] {
    std::array<std::array<char, 2>, kAreas> order{};
    std::size_t n = 0;
    for (; n < kFirstAreas; ++n) order[n] = {kKnownAreas[n * 2], kKnownAreas[n * 2 + 1]};
    for (char a = 'a'; a <= 'z'; ++a)
        for (char b = 'a'; b <= 'z'; ++b) {
            bool known = false;
            for (std::size_t k = 0; k < kFirstAreas; ++k) known = known || (kKnownAreas[k * 2] == a && kKnownAreas[k * 2 + 1] == b);
            if (!known) order[n++] = {a, b};
        }
    return order;
}();
struct Candidate {
    uint16_t area = 0;  // in kAreaOrder
    uint8_t work = 0;   // in kWork
    bool woman = false;
};
inline constexpr std::size_t kPerArea = std::size(kWork) * 2, kFirstCandidates = kFirstAreas * kPerArea, kCandidates = kAreas * kPerArea;
constexpr Candidate candidate(std::size_t n) {
    return {static_cast<uint16_t>(n / kPerArea), static_cast<uint8_t>(n % kPerArea / 2), n % 2 != 0};
}
inline std::string modelName(const Candidate& c) {
    std::string name = c.woman ? "s_f_x_" : "s_m_x_";
    name += kAreaOrder[c.area][0], name += kAreaOrder[c.area][1];
    return ((name += '_') += kWork[c.work].word) += "_00";
}
inline uint64_t modelKey(const std::string& name) { return people::modelKey(name.c_str()); }

struct Uniform {
    std::string name;  // "Police officer (man) 2"
    uint64_t key = 0;  // of the model
    Job job = Job::other;
    bool woman = false;
};
struct Found {
    Candidate who;
    uint64_t key = 0;
};
// The list for the player: by job, the same always in the same order. A number only where several areas have the same.
inline std::vector<Uniform> uniformsOf(std::vector<Found> found) {
    const auto same = [](const Found& l, const Found& r) { return l.who.work == r.who.work && l.who.woman == r.who.woman; };
    std::sort(found.begin(), found.end(), [](const Found& l, const Found& r) {
        return l.who.work != r.who.work ? l.who.work < r.who.work : l.who.woman != r.who.woman ? r.who.woman : l.who.area < r.who.area;
    });
    std::vector<Uniform> out;
    for (std::size_t i = 0; i < found.size();) {
        std::size_t end = i + 1;
        while (end < found.size() && same(found[i], found[end])) ++end;
        const std::size_t first = i;
        for (; i < end; ++i) {
            const Work& work = kWork[found[i].who.work];
            std::string name = std::string(work.title) + (found[i].who.woman ? " (woman)" : " (man)");
            if (end - first > 1) name += " " + std::to_string(i - first + 1);
            out.push_back({std::move(name), found[i].key, work.job, found[i].who.woman});
        }
    }
    return out;
}

// What pieces belong to which job: learned from every uniform that was read. A mod can so be told that somebody wears one although he
// bought its pieces himself.
class Learned {
public:
    void learn(const std::vector<Piece>& pieces, Job job) {
        if (!*jobForMods(job)) return;
        for (const Piece& p : pieces) {
            const Category* const c = categoryOf(p.category);
            if (!c || !c->tellsJob) continue;
            const auto at = place(p.goods);
            const uint16_t bit = static_cast<uint16_t>(1u << static_cast<unsigned>(job));
            if (at != known_.end() && at->goods == p.goods) at->jobs |= bit;
            else known_.insert(at, {p.goods, bit});
        }
    }
    // The job most of the pieces belong to; two are needed, a belt alone is no uniform.
    const char* jobOf(const std::vector<Piece>& worn) const {
        int count[kJobs] = {};
        for (const Piece& p : clothesOf(worn)) {
            const auto at = place(p.goods);
            if (at == known_.end() || at->goods != p.goods) continue;
            for (std::size_t j = 0; j < kJobs; ++j) count[j] += at->jobs >> j & 1;
        }
        const auto best = std::max_element(std::begin(count), std::end(count));
        return *best >= 2 ? jobForMods(static_cast<Job>(best - std::begin(count))) : "";
    }
    std::size_t size() const { return known_.size(); }

private:
    struct Entry {
        uint32_t goods;
        uint16_t jobs;
    };
    template <class V>
    static auto placeIn(V& all, uint32_t goods) {
        return std::lower_bound(all.begin(), all.end(), goods, [](const Entry& e, uint32_t g) { return e.goods < g; });
    }
    std::vector<Entry>::iterator place(uint32_t goods) { return placeIn(known_, goods); }
    std::vector<Entry>::const_iterator place(uint32_t goods) const { return placeIn(known_, goods); }
    std::vector<Entry> known_;  // by goods
};

}  // namespace vinco::dresser
