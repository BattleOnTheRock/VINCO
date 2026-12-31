// The studios at a place of the game: our wardrobe in its clothes shops, our workshop at its repair shops. What is decided here needs no
// game: which way a place has, whether the offer may stand, what the bill says and which purse pays, what is paid back, and the note that
// lets the next menu take unpaid parts off again. The game's side is menu/studio_place.inc and menu/workshop_bill.inc; the screens are the
// studios themselves (vehicle_studio.inc, wardrobe_studio.inc). tests/onsitetest.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace onsite {

enum Place { NOWHERE, WARDROBE, WORKSHOP };
enum Way { OFF, BESIDE, INSTEAD };
// INSTEAD counts only where it is known which window of the game that is and that it closes cleanly (proven). Until then it is BESIDE.
inline int wayNow(int chosen, bool proven) {
    const int way = std::clamp(chosen, 0, 2);
    return way == INSTEAD && !proven ? BESIDE : way;
}

// ---- where ----------------------------------------------------------------------------------------------------------------
struct Spot { int place = NOWHERE; float x = 0.f, y = 0.f, z = 0.f; bool height = false; std::string name; };
// One line of the file of places of Map markers, "kind|x|y|z|name": its clothes shops and its repair shops, nothing else.
inline bool spotOf(const std::string& line, Spot* out) {
    std::string cell[5];
    size_t from = 0;
    for (int i = 0; i < 5; ++i) {
        const size_t end = i < 4 ? line.find('|', from) : line.size();
        if (end == std::string::npos) return false;
        cell[i] = line.substr(from, end - from), from = end + 1;
    }
    Spot s;
    s.place = cell[0] == "clothes" ? WARDROBE : cell[0] == "repair" ? WORKSHOP : NOWHERE;
    char *endX = nullptr, *endY = nullptr, *endZ = nullptr;
    s.x = std::strtof(cell[1].c_str(), &endX), s.y = std::strtof(cell[2].c_str(), &endY), s.z = std::strtof(cell[3].c_str(), &endZ);
    if (s.place == NOWHERE || endX == cell[1].c_str() || endY == cell[2].c_str() || !std::isfinite(s.x) || !std::isfinite(s.y)) return false;
    s.height = endZ != cell[3].c_str() && std::isfinite(s.z);
    s.name = cell[4];
    while (!s.name.empty() && (s.name.back() == '\r' || s.name.back() == ' ')) s.name.pop_back();
    *out = std::move(s);
    return true;
}
// A line about a shop of another kind. Beside a clothes shop there is often one: our wardrobe was offered in a pawn shop and at a jeweller's (2026-12-30).
inline bool otherOf(const std::string& line, Spot* out) {
    const size_t end = line.find('|');
    if (end == std::string::npos) return false;
    const std::string kind = line.substr(0, end);
    for (const char* const k : {"pawn", "hair", "tattoo", "food", "bar", "snack", "gun", "electronics"})
        if (kind == k) return spotOf("clothes" + line.substr(end), out);
    return false;
}
constexpr float kReach[3] = {0.f, 14.f, 18.f};  // metres: the places were put on a map by people and are a little off
constexpr float kIndoors = 18.f;                // more reach inside a room: the file has the door, the wardrobe of a large shop stands far behind it
constexpr float kFloors = 8.f;                  // another floor is another place
// The closest one in reach, -1: none. SLACK: how much farther it may be, for one that is offered already (no flicker at the edge).
inline int spotAt(const std::vector<Spot>& all, int place, float x, float y, float z, float slack = 0.f) {
    int best = -1;
    float least = 0.f;
    for (size_t i = 0; i < all.size(); ++i) {
        const Spot& s = all[i];
        if (s.place != place || (s.height && std::fabs(s.z - z) > kFloors)) continue;
        const float d = std::hypot(s.x - x, s.y - y);
        if (d <= kReach[std::clamp(place, 0, 2)] + slack && (best < 0 || d < least)) best = static_cast<int>(i), least = d;
    }
    return best;
}

// Does one of the others stand closer to you than SPOT? Then you are in that one.
inline bool closerOther(const std::vector<Spot>& others, const Spot& spot, float x, float y, float z) {
    const float d = std::hypot(spot.x - x, spot.y - y);
    for (const Spot& s : others)
        if ((!s.height || std::fabs(s.z - z) <= kFloors) && std::hypot(s.x - x, s.y - y) < d) return true;
    return false;
}

// ---- when -----------------------------------------------------------------------------------------------------------------
struct World {
    bool there = false;      // your character is in the world
    bool loading = false, dead = false, scene = false, paused = false;
    bool mission = true;     // also when the game does not say
    bool wanted = false, fighting = false;
    bool menu = false, screen = false;  // the menu or a screen of a mod is open
    bool car = false, stolen = false, moving = false, road = false;  // you sit in one; road: a car or a bike, no boat, no plane
};
// Why nothing may be offered or stay open here now, "" = it may. OPEN: ours is on the screen already, so the menu is no reason.
inline const char* whyNot(int place, const World& w, bool open) {
    if (!w.there) return "nobody there";
    if (w.loading) return "the game is loading";
    if (w.dead) return "you are dead";
    if (w.mission) return "a mission runs";
    if (w.scene) return "a scene runs";
    if (w.wanted) return "you are wanted";
    if (w.fighting) return "you are fighting";
    if (w.paused) return "the game's pause menu is open";
    if (w.screen) return "another screen is open";
    if (!open && w.menu) return "the menu is open";
    if (place == WARDROBE) return w.car ? "you sit in a vehicle" : "";
    if (place != WORKSHOP) return "no place";
    if (!w.car) return "you sit in no vehicle";
    if (!w.road) return "not a car or a bike";
    if (w.stolen) return "the vehicle is stolen";
    return w.moving ? "the vehicle moves" : "";
}

// ---- the bill -------------------------------------------------------------------------------------------------------------
// The prices are our own estimates, one for each group of the shelf, and every place that shows one says so. The game's own prices have not
// been read yet. In the order of carparts::Tile: paint, wheels, body, lights and glass, interior, performance, extras.
constexpr int64_t kPartPrice[7] = {250, 900, 1200, 350, 600, 2500, 150};
inline int64_t partPrice(int group) { return group >= 0 && group < 7 ? kPartPrice[group] : kPartPrice[6]; }

struct Damage { float engine = 1.f, body = 1.f, tank = 1.f; int burst = 0; };  // 1 is whole; this build also gives 1000 for it in places
constexpr int64_t kRepairBase = 100, kRepairShare = 900, kTyre = 75;
inline float shareOf(float health) {
    if (!std::isfinite(health)) return 1.f;  // not a value: nothing is charged for it
    return std::clamp(health > 1.5f ? health / 1000.f : health, 0.f, 1.f);
}
inline int64_t repairPrice(const Damage& d) {  // to full tens
    const float worst = std::min({shareOf(d.engine), shareOf(d.body), shareOf(d.tank)});
    const double raw = static_cast<double>(kRepairBase) + static_cast<double>(kRepairShare) * (1.0 - worst) + static_cast<double>(kTyre) * std::clamp(d.burst, 0, 8);
    return static_cast<int64_t>(raw / 10.0 + 0.5) * 10;
}
inline bool better(const Damage& before, const Damage& now) {  // did the repair do anything
    const auto worst = [](const Damage& d) { return std::min({shareOf(d.engine), shareOf(d.body), shareOf(d.tank)}); };
    return now.burst < before.burst || worst(now) > worst(before) + 0.005f || (now.burst == 0 && worst(now) > 0.97f);
}

enum Purse { NO_PURSE, WALLET, ACCOUNT };
// Which purse pays the whole sum. Never half of each: a refund goes back where the money came from. Below 0: that balance cannot be read.
inline int purseFor(int64_t sum, int64_t cash, int64_t account) { return sum <= 0 ? NO_PURSE : cash >= sum ? WALLET : account >= sum ? ACCOUNT : NO_PURSE; }

// Paid for, and looked at afterwards: what does not hold is paid back, each once.
struct Paid { uint32_t item = 0; int slot = 0; int64_t price = 0; int purse = NO_PURSE; std::string name; };
class Receipts {
public:
    void add(Paid p) {
        replaced(p.slot, p.item);
        all_.push_back(std::move(p));
    }
    // You put something else in its place: it is yours to throw away, so it is owed no longer.
    void replaced(int slot, uint32_t item) {
        all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const Paid& p) { return slot ? p.slot == slot : p.item == item; }), all_.end());
    }
    // holds(item, slot): 1 on the car, 0 gone, below 0 nobody can say. What is gone comes back, and is forgotten here.
    template <class Holds>
    std::vector<Paid> lost(Holds&& holds) {
        std::vector<Paid> gone;
        for (size_t i = 0; i < all_.size();) {
            if (holds(all_[i].item, all_[i].slot) != 0) { ++i; continue; }
            gone.push_back(all_[i]);
            all_.erase(all_.begin() + static_cast<std::ptrdiff_t>(i));
        }
        return gone;
    }
    void clear() { all_.clear(); }
    bool empty() const { return all_.empty(); }
    size_t size() const { return all_.size(); }

private:
    std::vector<Paid> all_;
};
inline std::string dollars(int64_t n) {  // 1800 -> "$1,800"
    std::string s = std::to_string(n < 0 ? -n : n);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
    return (n < 0 ? "-$" : "$") + s;
}

// ---- leaving --------------------------------------------------------------------------------------------------------------
// With something unpaid on the car the first Esc says so, a second one within six seconds leaves.
class Leaving {
public:
    bool ask(bool unpaid, uint64_t now) {  // true: go
        if (!unpaid || (until_ && now < until_)) return until_ = 0, true;
        until_ = now + 6000;
        return false;
    }
    void stay() { until_ = 0; }

private:
    uint64_t until_ = 0;
};

// The vehicle with unpaid parts on it and what it had before, for the menu that is loaded next in the same game (as left_behind.h does it).
struct Note { uint64_t a = 0, b = 0, model = 0; std::vector<uint32_t> parts; };
inline std::string noteText(const Note& n) {
    char head[80];
    snprintf(head, sizeof(head), "1 %llx %llx %llx", static_cast<unsigned long long>(n.a), static_cast<unsigned long long>(n.b), static_cast<unsigned long long>(n.model));
    std::string s = head;
    for (const uint32_t part : n.parts) snprintf(head, sizeof(head), " %x", part), s += head;
    return s + " .";
}
inline bool noteRead(const std::string& text, Note* out) {  // only a whole one: half a list would take parts off
    unsigned long long a = 0, b = 0, model = 0;
    int used = 0;
    if (std::sscanf(text.c_str(), "1 %llx %llx %llx%n", &a, &b, &model, &used) != 3 || text.size() < 2 || text.compare(text.size() - 2, 2, " .") != 0) return false;
    Note n{a, b, model, {}};
    const char* at = text.c_str() + used;
    for (;;) {
        char* end = nullptr;
        const unsigned long part = std::strtoul(at, &end, 16);
        if (end == at) break;
        n.parts.push_back(static_cast<uint32_t>(part)), at = end;
    }
    if (std::string(at) != " ." || n.parts.empty() || !(a | b)) return false;
    std::sort(n.parts.begin(), n.parts.end());
    *out = std::move(n);
    return true;
}

// ---- instead of the game's ------------------------------------------------------------------------------------------------
// The window of the game comes up, is closed in the game's own way, and only when it is gone ours opens. Never both, never two at the
// controls. Twice in a row it did not close: for this session the place goes back to BESIDE.
class Swap {
public:
    enum class Do { nothing, closeTheirs, openOurs };
    Do look(bool theirs, bool may, uint64_t now) {
        if (!may || fails_ >= 2) return since_ = 0, armed_ = !theirs, Do::nothing;
        if (!since_) {
            if (!theirs) return armed_ = true, Do::nothing;
            if (!armed_) return Do::nothing;  // it was up already when we were let in, or you went on in it: it stays yours
            return since_ = now ? now : 1, armed_ = false, Do::closeTheirs;
        }
        if (!theirs) return since_ = 0, fails_ = 0, armed_ = true, Do::openOurs;
        if (now - since_ > 2500) since_ = 0, ++fails_;
        return Do::nothing;
    }
    bool givenUp() const { return fails_ >= 2; }

private:
    uint64_t since_ = 0;
    int fails_ = 0;
    bool armed_ = false;
};

}  // namespace onsite
