// Pictures of your own cars: the rules, without the game and without a file. tests/carpicturestest.cpp includes it alone.
//
// A picture belongs to one car and not to its model: whose it is says an owner, a number that is made from what tells this car apart from
// its twin. With it lies the look the car had: model, paint and visible parts as one number. When the look is another one now, the old
// picture stays and counts as old until there is a new one. In doubt there is no picture: a row without one is right, a wrong one is not.
//
// The list says nothing about the player: numbers only, no name, no place, no path.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vinco::carpics {

// ---- whose picture ----------------------------------------------------------------------------------------------------
using Owner = uint64_t;  // 0: nobody, or it cannot be told
constexpr uint64_t mixed(uint64_t seed, uint64_t v) {
    uint64_t x = seed ^ (v + 0x9E3779B97F4A7C15ull + (seed << 6) + (seed >> 2));
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull, x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
constexpr uint64_t mixed(uint64_t seed, std::string_view text) {
    for (const char c : text) seed = mixed(seed, static_cast<unsigned char>(c));
    return mixed(seed, text.size());
}
constexpr Owner somebody(uint64_t v) { return v ? v : 1; }
// A car of the game's own garages: its item and the number the game gave this one car. No number: nobody can tell it from its twin.
constexpr Owner garageCar(uint32_t item, uint32_t serial) { return item && serial ? somebody(mixed(mixed(0x47, item), serial)) : 0; }
// A line of "My vehicles": the model and the second it was put there.
constexpr Owner listCar(uint64_t model, std::string_view added) { return model && !added.empty() ? somebody(mixed(mixed(0x4C, model), added)) : 0; }
// A saved car: what it is made of. Two that are the same in all look the same as well.
inline Owner savedCar(uint64_t model, const std::vector<uint32_t>& parts) {
    if (!model) return 0;
    uint64_t v = mixed(0x53, model);
    for (const uint32_t p : parts) v = mixed(v, p);
    return somebody(v);
}
// A car of a mod: its folder and its own word for this one car.
constexpr Owner modCar(std::string_view folder, std::string_view id) { return !folder.empty() && !id.empty() ? somebody(mixed(mixed(0x4D, folder), id)) : 0; }

// ---- how it looks -----------------------------------------------------------------------------------------------------
// The order of the parts does not matter, and none counts twice. shows(part): can one see it? Dirt and damage are no parts.
template <class Shows> uint64_t lookOf(uint64_t model, std::vector<uint32_t> parts, Shows&& shows) {
    parts.erase(std::remove_if(parts.begin(), parts.end(), [&](uint32_t p) { return !p || !shows(p); }), parts.end());
    std::sort(parts.begin(), parts.end());
    parts.erase(std::unique(parts.begin(), parts.end()), parts.end());
    uint64_t v = mixed(0x10, model);
    for (const uint32_t p : parts) v = mixed(v, p);
    return somebody(v);
}

// Which car of the game's garages stands there? `has`: the parts of the car in the world, sorted. Each candidate is of its model, with the parts
// the game's list names for it. Exactly one whose parts are all on the car, and at least kProof of them, or none.
struct Candidate { Owner owner = 0; std::vector<uint32_t> parts; };
constexpr size_t kProof = 3;
inline Owner whichOf(const std::vector<Candidate>& all, const std::vector<uint32_t>& has) {
    Owner found = 0;
    for (const Candidate& c : all) {
        const bool fits = std::all_of(c.parts.begin(), c.parts.end(), [&](uint32_t p) { return std::binary_search(has.begin(), has.end(), p); });
        if (!fits) continue;
        if (found || !c.owner || c.parts.size() < kProof) return 0;  // a second one, or one about which too little is known
        found = c.owner;
    }
    return found;
}

// ---- what of the screen is taken --------------------------------------------------------------------------------------
struct Box {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool any() const { return w > 0.f && h > 0.f; }
};
inline bool overlap(const Box& a, const Box& b) { return a.any() && b.any() && a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom(); }
struct Spot { float x = 0.f, y = 0.f; bool there = false; };  // a corner of the car as parts of the screen; there: in front of the camera
enum class Cut { ok, away, edge, small, large, covered };
inline const char* wordOf(Cut c) {
    constexpr const char* const kWord[] = {"ok", "not in the picture", "over the edge", "too small", "too close", "something of the display lies over it"};
    return kWord[static_cast<size_t>(c)];
}
struct Crop { Cut cut = Cut::away; Box car, take; int by = -1; };  // in pixels of the window; by: which of `lies` is in the way
constexpr float kMargin = 0.08f;                      // of the car's width and height, on each side
constexpr float kLeastWide = 0.16f, kMostWide = 0.92f;  // the car, of the window
constexpr float kLeastPx = 360.f;                     // less than that is no picture
// The room of your own figure. PERSON: head to hips and as wide as you are with your arms down, as vhpanels::personBox has it. On 2026-12-27 it was
// 529 pixels wide where you were 293, and beside you was no place for a car. ARMED: a weapon in your hand, or a fist, reaches out to the side.
inline Box figureOf(const Box& person, bool armed) {
    const float wide = armed ? 1.8f : 1.3f;
    return {person.x - person.w * (wide - 1.f) / 2.f, person.y, person.w * wide, person.h * 2.6f};  // from the head to the feet
}
// All eight corners of the car have to be in the window. The piece is 16:9; at the edge of the window it moves inwards. `lies`: what is
// drawn over the game, in pixels.
inline Crop cropOf(const std::array<Spot, 8>& corners, float w, float h, const std::vector<Box>& lies) {
    Crop c;
    float x0 = 9.f, x1 = -9.f, y0 = 9.f, y1 = -9.f;
    for (const Spot& s : corners) {
        if (!s.there || !std::isfinite(s.x) || !std::isfinite(s.y)) return c;
        x0 = std::min(x0, s.x), x1 = std::max(x1, s.x), y0 = std::min(y0, s.y), y1 = std::max(y1, s.y);
    }
    if (w < 1.f || h < 1.f || x1 <= 0.f || x0 >= 1.f || y1 <= 0.f || y0 >= 1.f) return c;
    c.car = {x0 * w, y0 * h, (x1 - x0) * w, (y1 - y0) * h};
    if (x1 - x0 > kMostWide || y1 - y0 > kMostWide) return c.cut = Cut::large, c;
    if (x0 < 0.f || y0 < 0.f || x1 > 1.f || y1 > 1.f) return c.cut = Cut::edge, c;
    float wide = c.car.w * (1.f + 2.f * kMargin), high = c.car.h * (1.f + 2.f * kMargin);
    if (wide * 9.f < high * 16.f) wide = high * 16.f / 9.f;
    else high = wide * 9.f / 16.f;
    if (wide > w || high > h) return c.cut = Cut::large, c;
    c.take = {std::clamp(c.car.x + c.car.w / 2.f - wide / 2.f, 0.f, w - wide), std::clamp(c.car.y + c.car.h / 2.f - high / 2.f, 0.f, h - high), wide, high};
    if (std::max(c.car.w / w, c.car.h / h) < kLeastWide || wide < kLeastPx) return c.cut = Cut::small, c;
    for (size_t i = 0; i < lies.size(); ++i) if (overlap(lies[i], c.take)) return c.cut = Cut::covered, c.by = static_cast<int>(i), c;
    return c.cut = Cut::ok, c;
}
// The game's own sign over the vehicle you used last: a small car or motorbike, drawn with the game's HUD (2026-12-28: gone without it). SIGN: the
// middle of the top of its box in pixels; the sign's lower edge was 6 to 12 of 1707 pixels above that in every picture of that day. TOP: the highest
// thing the car really has in the picture. When there is air between the two, the piece begins there and is as much smaller as the car allows, so
// that the car does not stand at its upper edge. Else it stays: a roof cut off is worse than a sign.
constexpr float kSignOver = 0.0012f;  // of the window's width
inline Crop withoutSign(Crop c, float sign, float top, float w, float h, const std::vector<Box>& lies, bool* out) {
    *out = false;
    const float from = sign - kSignOver * w;
    if (c.cut != Cut::ok || !std::isfinite(from) || !std::isfinite(top)) return c;
    if (from <= c.take.y) return *out = true, c;
    const float high = std::max(std::max(kLeastPx, c.car.w * 1.1f) * 9.f / 16.f, c.car.bottom() + c.car.h * 0.04f - from), wide = high * 16.f / 9.f;
    if (wide > c.take.w) return c;
    const Box lower{std::clamp(c.car.x + c.car.w / 2.f - wide / 2.f, 0.f, w - wide), from, wide, high};
    if (from + 2.f > top || lower.bottom() > h || std::any_of(lies.begin(), lies.end(), [&](const Box& b) { return overlap(b, lower); })) return c;
    return *out = true, c.take = lower, c;
}
// A door that stands open: it is waited for, and a moment longer until it is shut whole. One that stays open is no reason for no picture.
constexpr uint64_t kDoorMost = 8000, kDoorShuts = 1000;  // ms
struct Door { uint64_t first = 0, last = 0; };
inline bool doorWaits(Door& d, bool open, uint64_t now) {
    if (open) d.last = now, d.first = d.first ? d.first : now;
    return d.first && now < d.first + kDoorMost && now < d.last + kDoorShuts;
}
// A ray from the camera to a point of the car ended at AT, seen from the car. In its own box that is the car, whatever the game calls it: what a
// lorry carries can be a thing of its own.
inline bool inItsBox(const std::array<float, 3>& at, const std::array<float, 3>& lo, const std::array<float, 3>& hi) {
    constexpr float kSpare = 0.15f;  // m
    for (size_t i = 0; i < 3; ++i) if (!(at[i] >= lo[i] - kSpare && at[i] <= hi[i] + kSpare)) return false;
    return true;
}
// The picture shows the car where it was reckoned: it has not moved by more than a thirtieth of the piece meanwhile.
inline bool still(const Crop& before, const Crop& after) {
    if (!before.take.any() || !after.take.any()) return false;
    const float most = before.take.w * 0.03f;
    return std::fabs(before.car.x - after.car.x) <= most && std::fabs(before.car.y - after.car.y) <= most && std::fabs(before.car.right() - after.car.right()) <= most &&
           std::fabs(before.car.bottom() - after.car.bottom()) <= most;
}

// ---- the colour of the car's side, for the release test ----------------------------------------------------------------
struct Rgb { int r = -1, g = -1, b = -1; };
// Where the doors are, seen from the front left as the test stands, in the box of the car: tried out on twelve pictures of 2026-12-28.
inline Box doorsOf(const Box& car) { return {car.x + car.w * 0.5f, car.y + car.h * 0.42f, car.w * 0.22f, car.h * 0.2f}; }
// The middle value of each colour in that part (0 to 1) of a picture; three bytes a pixel, blue first. -1: too small.
inline Rgb middleOf(const uint8_t* px, int w, int h, int stride, const Box& part) {
    const auto at = [](float v, int n) { return std::clamp(static_cast<int>(v * static_cast<float>(n)), 0, n); };
    const int x0 = at(part.x, w), x1 = at(part.right(), w), y0 = at(part.y, h), y1 = at(part.bottom(), h);
    if (!px || (x1 - x0) * (y1 - y0) < 30) return {};
    int out[3] = {};
    for (int k = 0; k < 3; ++k) {
        std::array<int, 256> many{};
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) ++many[px[static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x) * 3 + static_cast<size_t>(k)]];
        int left = (x1 - x0) * (y1 - y0) / 2;
        while (out[k] < 255 && (left -= many[static_cast<size_t>(out[k])]) >= 0) ++out[k];
    }
    return {out[2], out[1], out[0]};
}
// Roughly the paint that was asked for? By daylight. On 2026-12-28 "red" was 151 34 37 when it showed, and 188 167 141 under a silver shine.
enum class Paint { red, blue, green, black, white };
inline bool looksLike(const Rgb& c, Paint p) {
    if (c.r < 0) return false;
    switch (p) {
    case Paint::red: return c.r >= 2 * std::max(c.g, c.b);
    case Paint::blue: return c.b * 10 >= 13 * std::max(c.r, c.g);
    case Paint::green: return c.g * 10 >= 14 * std::max(c.r, c.b);
    case Paint::black: return std::max({c.r, c.g, c.b}) <= 80;
    case Paint::white: return std::min({c.r, c.g, c.b}) >= 120;
    }
    return false;
}

// ---- is it a picture one can use ----------------------------------------------------------------------------------------
enum class Light { ok, nothing, dark, flat, glare };
inline const char* wordOf(Light l) {
    constexpr const char* const kWord[] = {"ok", "no picture", "too dark", "nothing to be seen", "too bright"};
    return kWord[static_cast<size_t>(l)];
}
struct Lit { Light light = Light::nothing; int low = 0, high = 0, glare = 0; };  // the 10th and the 75th of a hundred, white in percent
// Three bytes a pixel, blue first. A black car by day passes, for the ground round it is bright; any car at night does not.
inline Lit litOf(const uint8_t* px, int w, int h, int stride) {
    Lit l;
    if (!px || w < 16 || h < 9 || stride < w * 3) return l;
    std::array<uint32_t, 256> many{};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t* p = px + static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x) * 3;
            ++many[(p[0] * 7u + p[1] * 72u + p[2] * 21u) / 100u];
        }
    const auto all = static_cast<uint64_t>(w) * static_cast<uint64_t>(h);
    const auto at = [&](uint64_t percent) {
        uint64_t sum = 0;
        for (int i = 0; i < 256; ++i) if ((sum += many[static_cast<size_t>(i)]) * 100 >= all * percent) return i;
        return 255;
    };
    uint64_t white = 0;
    for (size_t i = 250; i < 256; ++i) white += many[i];
    l.low = at(10), l.high = at(75), l.glare = static_cast<int>(white * 100 / all);
    l.light = l.high < 45 ? Light::dark : l.glare > 35 ? Light::glare : at(95) - at(5) < 24 ? Light::flat : Light::ok;
    return l;
}

// ---- when it is tried again ---------------------------------------------------------------------------------------------
// After a picture that was no good: later and later, and after kTries of them not before you have used the car again.
constexpr int kTries = 6;
constexpr uint64_t waitAfter(int bad) {
    constexpr uint64_t kWait[kTries] = {2'000, 5'000, 15'000, 40'000, 90'000, 180'000};
    return kWait[bad < 1 ? 0 : bad > kTries ? kTries - 1 : bad - 1];
}

// ---- the list -------------------------------------------------------------------------------------------------------------
constexpr size_t kMostPictures = 200;
constexpr size_t kMostWishes = 24;                // cars that still want a picture; the oldest goes first
constexpr uint64_t kWishLasts = 14 * 86'400ull;   // seconds
struct Wish { uint64_t model = 0, since = 0; };
struct Record {
    Owner owner = 0;
    uint64_t model = 0, look = 0;
    uint32_t number = 0;            // of its file. Never given twice, so nothing old can be shown for something new
    uint64_t made = 0, seen = 0;    // seconds since 1970
    bool studio = false, old = false;  // made with the button; the car looks different now
};
class Book {
public:
    const Record* find(Owner owner, uint64_t model) const {  // another model under the same owner: not this car
        const auto it = owner ? all_.find(owner) : all_.end();
        return it != all_.end() && it->second.model == model ? &it->second : nullptr;
    }
    const Record* find(Owner owner) const {
        const auto it = owner ? all_.find(owner) : all_.end();
        return it == all_.end() ? nullptr : &it->second;
    }
    // This is what the car looks like now. True: something in the list is different.
    bool looks(Owner owner, uint64_t model, uint64_t look, uint64_t now) {
        const auto it = all_.find(owner);
        if (it == all_.end() || !look) return false;
        if (it->second.model != model) return drop(owner);
        const bool old = it->second.look != look, news = it->second.old != old;
        it->second.old = old, it->second.seen = now;
        return news;
    }
    // Is a picture of its own accord wanted? One of the studio stays as long as the car looks like it.
    bool wants(Owner owner, uint64_t model, uint64_t look) const {
        if (!owner || !model || !look) return false;
        const Record* r = find(owner, model);
        return !r || r->look != look;
    }
    uint32_t nextNumber() { return ++last_; }
    void put(Owner owner, uint64_t model, uint64_t look, uint32_t number, bool studio, uint64_t now) {
        if (!owner || !model || !look || !number) return;
        drop(owner), wishes_.erase(owner);
        all_[owner] = {owner, model, look, number, now, now, studio, false};
        last_ = std::max(last_, number);
        gone_.erase(std::remove(gone_.begin(), gone_.end(), number), gone_.end());
    }
    // A saved car was changed: its picture goes with it and counts as old, unless one sees no difference.
    bool move(Owner from, Owner to, uint64_t model, uint64_t look) {
        if (!to || from == to) return false;
        const bool wished = unwish(from);
        if (wished) wish(to, model, wishedAt_);
        const auto it = all_.find(from);
        if (it == all_.end()) return wished;
        Record r = it->second;
        const bool same = r.model == model;
        if (same && !all_.count(to)) r.owner = to, r.old = r.look != look, all_[to] = r;
        return drop(from), true;
    }
    bool drop(Owner owner) {
        const auto it = all_.find(owner);
        if (it == all_.end()) return false;
        const uint32_t number = it->second.number;
        all_.erase(it);
        if (!used(number)) gone_.push_back(number);
        return true;
    }
    // It was seen, for the order in which they go. True when that is worth a line in the file: once a day.
    bool touch(Owner owner, uint64_t now) {
        const auto it = all_.find(owner);
        if (it == all_.end() || now < it->second.seen + 86'400) return false;
        return it->second.seen = now, true;
    }
    template <class Keep> size_t dropUnless(Keep&& keep) {
        std::vector<Owner> away;
        for (const auto& [owner, r] : all_) if (!keep(r)) away.push_back(owner);
        for (const Owner o : away) drop(o);
        return away.size();
    }
    // A car you left before there was a picture of it. It is remembered, also over an end of the game, until you come back to it. True when
    // that is worth a line in the file.
    bool wish(Owner owner, uint64_t model, uint64_t now) {
        if (!owner || !model) return false;
        Wish& w = wishes_[owner];
        const bool news = w.model != model || now >= w.since + 86'400;
        if (news) w = {model, now};
        const auto older = [](const auto& a, const auto& b) { return a.second.since < b.second.since; };
        while (wishes_.size() > kMostWishes) wishes_.erase(std::min_element(wishes_.begin(), wishes_.end(), older));
        return news;
    }
    bool unwish(Owner owner) {
        const auto it = wishes_.find(owner);
        if (it == wishes_.end()) return false;
        return wishedAt_ = it->second.since, wishes_.erase(it), true;
    }
    bool wished(uint64_t model) const {
        return std::any_of(wishes_.begin(), wishes_.end(), [&](const auto& w) { return w.second.model == model; });
    }
    size_t wishes() const { return wishes_.size(); }
    bool oldWishesGo(uint64_t now) {
        const size_t were = wishes_.size();
        for (auto it = wishes_.begin(); it != wishes_.end();) it = now > it->second.since + kWishLasts ? wishes_.erase(it) : std::next(it);
        return wishes_.size() != were;
    }
    void clear() {
        wishes_.clear();
        while (!all_.empty()) drop(all_.begin()->first);
    }
    // No more than MOST pictures. First those of cars that are not there any more, of these and of the others the one that was not seen for
    // the longest time. A picture that two of your lists share goes when neither needs it more than the others do.
    template <class There> size_t tidy(size_t most, There&& there) {
        struct Worth { bool there = false; uint64_t seen = 0; };
        std::map<uint32_t, Worth> pictures;
        for (const auto& [owner, r] : all_) {
            Worth& w = pictures[r.number];
            w.there = w.there || there(r), w.seen = std::max(w.seen, r.seen);
        }
        size_t went = 0;
        while (pictures.size() > most) {
            const auto worst = std::min_element(pictures.begin(), pictures.end(), [](const auto& a, const auto& b) {
                return a.second.there != b.second.there ? b.second.there : a.second.seen != b.second.seen ? a.second.seen < b.second.seen : a.first < b.first;
            });
            for (auto it = all_.begin(); it != all_.end();) it = it->second.number == worst->first ? all_.erase(it) : std::next(it);
            gone_.push_back(worst->first);
            pictures.erase(worst), ++went;
        }
        return went;
    }
    std::vector<uint32_t> takeGone() { return std::exchange(gone_, {}); }  // files that nobody needs any more
    bool used(uint32_t number) const {
        return std::any_of(all_.begin(), all_.end(), [&](const auto& r) { return r.second.number == number; });
    }
    size_t size() const { return all_.size(); }
    size_t pictures() const {
        std::vector<uint32_t> n;
        for (const auto& r : all_) n.push_back(r.second.number);
        std::sort(n.begin(), n.end());
        return static_cast<size_t>(std::unique(n.begin(), n.end()) - n.begin());
    }

    std::string text() const {
        std::string s = "# VINCO, pictures of your cars: car\tmodel\tlook\tpicture\tmade\tseen\tstudio\told. Numbers only; the pictures lie in car-pictures\n";
        char b[160];
        snprintf(b, sizeof b, "last\t%u\n", last_), s += b;
        for (const auto& [owner, r] : all_)
            snprintf(b, sizeof b, "%016llX\t%016llX\t%016llX\t%u\t%llu\t%llu\t%d\t%d\n", static_cast<unsigned long long>(owner), static_cast<unsigned long long>(r.model),
                     static_cast<unsigned long long>(r.look), r.number, static_cast<unsigned long long>(r.made), static_cast<unsigned long long>(r.seen), r.studio, r.old), s += b;
        for (const auto& [owner, w] : wishes_)  // a version from before 2026-12-28 passes over these lines
            snprintf(b, sizeof b, "wish\t%016llX\t%016llX\t%llu\n", static_cast<unsigned long long>(owner), static_cast<unsigned long long>(w.model), static_cast<unsigned long long>(w.since)), s += b;
        return s;
    }
    bool line(std::string_view text) {  // false: it says nothing we know, and is left out
        std::array<std::string, 8> c;
        size_t n = 0;
        for (const char ch : text) {
            if (ch == '\t') { if (++n >= c.size()) return false; }
            else if (ch != '\r' && ch != '\n') c[n] += ch;
        }
        const auto number = [](const std::string& s, int base, uint64_t& out) {
            char* end = nullptr;
            if (s.empty() || s.size() > 20 || !((s[0] >= '0' && s[0] <= '9') || (base == 16 && s[0] >= 'A' && s[0] <= 'F'))) return false;
            out = std::strtoull(s.c_str(), &end, base);
            return *end == 0;
        };
        uint64_t v[8] = {};
        if (n == 1 && c[0] == "last" && number(c[1], 10, v[0]) && v[0] <= 0xFFFFFFFFu) return last_ = std::max(last_, static_cast<uint32_t>(v[0])), true;
        if (n == 3 && c[0] == "wish") return number(c[1], 16, v[0]) && number(c[2], 16, v[1]) && number(c[3], 10, v[2]) && v[0] && v[1] && (wish(v[0], v[1], v[2]), true);
        if (n != 7) return false;
        for (size_t i = 0; i < 8; ++i) if (!number(c[i], i < 3 ? 16 : 10, v[i])) return false;
        if (!v[0] || !v[1] || !v[2] || !v[3] || v[3] > 0xFFFFFFFFu || v[6] > 1 || v[7] > 1) return false;
        all_[v[0]] = {v[0], v[1], v[2], static_cast<uint32_t>(v[3]), v[4], v[5], v[6] != 0, v[7] != 0};
        last_ = std::max(last_, static_cast<uint32_t>(v[3]));
        return true;
    }

private:
    std::map<Owner, Record> all_;
    std::map<Owner, Wish> wishes_;
    uint64_t wishedAt_ = 0;  // of the one that went last
    std::vector<uint32_t> gone_;
    uint32_t last_ = 0;
};

// The name of a picture's file, and back; 0: a file that is none of ours, which stays where it is.
inline std::string fileOf(uint32_t number) { return std::to_string(number) + ".jpg"; }
inline uint32_t numberOf(std::string_view file) {
    if (file.size() < 5 || file.size() > 14 || file.substr(file.size() - 4) != ".jpg" || file[0] == '0') return 0;
    uint64_t v = 0;
    for (const char c : file.substr(0, file.size() - 4)) {
        if (c < '0' || c > '9') return 0;
        v = v * 10 + static_cast<uint64_t>(c - '0');
    }
    return v <= 0xFFFFFFFFu ? static_cast<uint32_t>(v) : 0;
}
// What a mod hands to a page of ours for one of these: "own:" and the owner.
inline std::string wordFor(Owner owner) {
    char b[24];
    snprintf(b, sizeof b, "own:%016llX", static_cast<unsigned long long>(owner));
    return b;
}
inline Owner ownerIn(std::string_view word) {
    if (word.size() != 20 || word.substr(0, 4) != "own:") return 0;
    Owner v = 0;
    for (const char c : word.substr(4)) {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0;
        v = v << 4 | static_cast<Owner>(d);
    }
    return v;
}

}  // namespace vinco::carpics
