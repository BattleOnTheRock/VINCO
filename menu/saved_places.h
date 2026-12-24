// The player's saved places as text: read, checked, written, and the names for new ones. Pure: no file and no call into the game.
//
// Form since 1.0: a line for each place, its name, the point (metres, x y z) and the heading (radians), with a tab between the five.
// Before that it was "x y z heading name" with blanks between; such lines are read for ever and written in today's form.
// Lines that start with # are remarks; they stay in the file, above the same place. A line that cannot be used is counted, and stays in the
// file behind "#? " so nobody loses one.
#pragma once
#include <charconv>
#include <cmath>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../sdk/vinco/values.h"
#include "text_core.h"
#include "world_math.h"

namespace vinco::places {

constexpr std::size_t kMost = 1000;    // new ones are refused from there on; a file that holds more is read and kept
constexpr char kUnnamed[] = "Position";  // a number follows
constexpr std::string_view kOwnHead = "# VINCO: saved places.";  // our own remark, written anew each time
constexpr float kSide = 20000.f;       // the map ends well before
constexpr float kDeepest = -1000.f, kHighest = 10000.f;

struct Place {
    std::string name;
    Vector3 at{};
    float heading = 0.f;  // radians, 0 to a full turn
};
struct Remark {
    std::size_t before = 0;  // the number of the place below it; behind the last place: how many there are
    std::string line;
};
struct Book {
    std::vector<Place> places;
    std::vector<Remark> remarks;  // the player's own, in their order
    std::vector<std::string> unusable;  // lines kept as they were
    std::size_t noNumber = 0, offTheMap = 0;  // refused in this reading, not the ones already behind "#?"
};

inline bool onTheMap(const Vector3& at) {
    return finite(at) && std::fabs(at.x) <= kSide && std::fabs(at.y) <= kSide && at.z >= kDeepest && at.z <= kHighest;
}
inline float wholeTurn(float radians) {
    constexpr float kTurn = 6.28318531f;
    float r = std::fmod(radians, kTurn);
    if (r < 0.f) r += kTurn;
    return r < kTurn ? r : 0.f;
}
// The whole field has to be one number. "1e999", "nan" and "12abc" are none.
inline bool number(std::string_view field, float* out) {
    if (!field.empty() && field.front() == '+') field.remove_prefix(1);
    float v = 0.f;
    const auto end = std::from_chars(field.data(), field.data() + field.size(), v);
    if (field.empty() || end.ec != std::errc{} || end.ptr != field.data() + field.size() || !std::isfinite(v)) return false;
    *out = v;
    return true;
}
inline std::string_view bare(std::string_view field) { return textcore::trimView(field, textcore::kBlanksAndTabs); }

// A name nobody has yet. Without a wish "Position 1", "Position 2" ...; a wish that is taken gets a number behind it.
inline std::string freeName(const std::vector<Place>& places, std::string_view wish) {
    const auto taken = [&places](std::string_view name) {
        for (const Place& p : places)
            if (p.name == name) return true;
        return false;
    };
    wish = bare(wish);
    if (!wish.empty() && !taken(wish)) return std::string(wish);
    const std::string stem = std::string(wish.empty() ? std::string_view(kUnnamed) : wish);
    for (std::size_t n = wish.empty() ? 1 : 2;; ++n)
        if (std::string name = stem + " " + std::to_string(n); !taken(name)) return name;
}

enum class LineSays { place, noNumber, offTheMap };
// Takes one line apart, field by field. The name may be empty afterwards.
inline LineSays readLine(std::string_view line, Place* out) {
    std::vector<std::string_view> tabs;
    for (std::string_view rest = line;;) {
        const std::size_t tab = rest.find('\t');
        tabs.push_back(rest.substr(0, tab));
        if (tab == std::string_view::npos) break;
        rest.remove_prefix(tab + 1);
    }
    Place p;
    const auto point = [&p](const std::string_view* f) {
        return number(bare(f[0]), &p.at.x) && number(bare(f[1]), &p.at.y) && number(bare(f[2]), &p.at.z) && number(bare(f[3]), &p.heading);
    };
    if (tabs.size() == 5 && point(&tabs[1])) {
        p.name = bare(tabs[0]);
    } else {  // the old form: four numbers, the rest is the name, blanks inside it included
        std::string_view rest = bare(line), field[4];
        for (std::string_view& f : field) {
            const std::size_t end = rest.find_first_of(" \t");
            f = rest.substr(0, end);
            rest = end == std::string_view::npos ? std::string_view{} : bare(rest.substr(end));
        }
        if (!point(field)) return LineSays::noNumber;
        p.name = rest;
    }
    if (!onTheMap(p.at)) return LineSays::offTheMap;
    for (char& c : p.name)
        if (static_cast<unsigned char>(c) < 0x20) c = ' ';  // a tab in a name would make a sixth field
    p.heading = wholeTurn(p.heading);
    *out = std::move(p);
    return LineSays::place;
}

// The whole file. Places without a name get one after everything is read: "Position 2" may stand further down.
inline Book read(std::string text) {
    constexpr std::string_view kSetAside = "#? ";
    Book book;
    textcore::Lines file = textcore::Lines::of(std::move(text));
    for (std::string_view raw; file.raw(raw);) {
        const std::string_view line = raw.substr(0, raw.find_last_not_of('\r') + 1);
        if (bare(line).empty()) continue;
        if (line.front() == '#') {  // only the very first sign makes a remark: `written` puts a blank before a name with #
            if (line.size() > kSetAside.size() && line.substr(0, kSetAside.size()) == kSetAside) book.unusable.emplace_back(line.substr(kSetAside.size()));
            else if (line.substr(0, kOwnHead.size()) != kOwnHead) book.remarks.push_back({book.places.size(), std::string(line)});
            continue;
        }
        Place place;
        switch (readLine(line, &place)) {
            case LineSays::place: book.places.push_back(std::move(place)); continue;
            case LineSays::noNumber: ++book.noNumber; break;
            case LineSays::offTheMap: ++book.offTheMap; break;
        }
        book.unusable.emplace_back(line);
    }
    std::set<std::string> names;
    for (const Place& p : book.places) names.insert(p.name);
    std::size_t number = 0;
    for (Place& p : book.places) {
        if (!p.name.empty()) continue;
        do p.name = std::string(kUnnamed) + " " + std::to_string(++number);
        while (names.count(p.name));
    }
    return book;
}

// Takes one place out. The remarks above it stay, now above the next one.
inline void forget(Book& book, std::size_t i) {
    if (i >= book.places.size()) return;
    book.places.erase(book.places.begin() + static_cast<std::ptrdiff_t>(i));
    for (Remark& r : book.remarks)
        if (r.before > i) --r.before;
}

inline std::string written(const Book& book) {
    std::string text = std::string(kOwnHead) + " A line for each: name, x, y, z, heading in radians, with a tab between them.\n";
    std::size_t told = 0;
    const auto remarksAbove = [&](std::size_t place) {
        for (; told < book.remarks.size() && book.remarks[told].before <= place; ++told) text += book.remarks[told].line + "\n";
    };
    for (std::size_t i = 0; i < book.places.size(); ++i) {
        const Place& p = book.places[i];
        remarksAbove(i);
        if (!p.name.empty() && p.name.front() == '#') text += ' ';  // else it would be read as a remark
        text += p.name;
        const std::pair<float, int> fields[] = {{p.at.x, 3}, {p.at.y, 3}, {p.at.z, 3}, {p.heading, 5}};
        for (const auto& [value, digits] : fields) {
            char number[64];
            const auto end = std::to_chars(number, number + sizeof number, value, std::chars_format::fixed, digits);
            text += '\t';
            text.append(number, end.ptr);
        }
        text += '\n';
    }
    remarksAbove(static_cast<std::size_t>(-1));
    for (const std::string& line : book.unusable) text += "#? " + line + "\n";
    return text;
}

}  // namespace vinco::places
