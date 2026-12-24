// What the studios show, as a file: the clothes, the uniforms, one weapon and one vehicle, each with the fields the pages need. The release
// test writes such a file from the lists the running game gave the menu (menu/release_lists.inc); the page renderer reads one, so that its
// pictures show the game's own lists (tests/sample_lists.h). In it are hashes and names of the game and nothing about the player.
//
// UTF-8, one thing in a line, cells between tabs, the first cell says what it is. Each kind has a head line that begins with '#'.
// A line that is broken, or that belongs to nothing before it, is left out and counted. Pure: no Windows, no game, no menu.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "text_core.h"

namespace vinco::lists {

constexpr const char* kFileName = "game-lists.tsv";

struct Cloth {
    uint32_t goods = 0, type = 0;
    std::string who;                       // "Jason", "Lucia", "Both", "-"
    std::string name, variant;  // the game's words, "" where it has none
};
struct UniformPiece {
    uint64_t model = 0;  // whose
    int look = 0;
    uint32_t goods = 0, variant = 0, category = 0;
    std::string name;
};
struct Uniform {
    uint64_t model = 0;
    std::string name;
    bool woman = false;
    int looks = 0;
};
struct Gun {
    uint32_t goods = 0;
    std::string name, sort, calibre, mode;
};
struct GunPlace {
    uint32_t gun = 0, place = 0;
    std::string name;
    bool own = false;       // the place of the base part, on which everything else sits
    uint32_t standard = 0;  // the part it is sold with, 0: none or not known
};
enum class Lies : uint8_t { no, with, on };  // a part of a gun: only in the catalogue, among your things with the gun, fitted
struct GunPart {
    uint32_t gun = 0, place = 0, goods = 0, type = 0, mark = 0;  // mark: the tag that says what kind of part it is
    std::string name;
    int handling = 0, accuracy = 0, range = 0, damage = 0;
    Lies lies = Lies::no;
};
struct Car {
    uint64_t model = 0;
    std::string name;
};
enum class Goes : uint8_t { any, own, refused, on };  // a part of a vehicle: for every one, in its own list, refused when it was tried, on it now
struct CarPart {
    uint32_t id = 0, place = 0;
    std::string placeName, name;
    int32_t colour = -1;  // of a paint: 0xRRGGBB, -1: none
    Goes goes = Goes::own;
};

struct Lists {
    std::vector<Cloth> clothes;
    std::vector<Uniform> uniforms;
    std::vector<UniformPiece> uniformPieces;
    std::vector<Gun> guns;
    std::vector<GunPlace> gunPlaces;
    std::vector<GunPart> gunParts;
    std::vector<Car> cars;
    std::vector<CarPart> carParts;
    std::size_t size() const {
        return clothes.size() + uniforms.size() + uniformPieces.size() + guns.size() + gunPlaces.size() + gunParts.size() + cars.size() + carParts.size();
    }
};
struct Left {  // what a reader had to leave out
    int lines = 0, first = 0;  // first: the number of the first such line
    std::string why;           // about that one
};

namespace detail {
inline constexpr const char* kLies[] = {"-", "with", "on"};
inline constexpr const char* kGoes[] = {"any", "own", "refused", "on"};
inline constexpr struct {
    const char *kind, *head;
} kHeads[] = {{"clothes", "goods\ttype\twho\tname\tvariant"},
              {"uniform", "model\tname\tbody\tlooks"},
              {"uniform-piece", "model\tlook\tgoods\tvariant\tcategory\tname"},
              {"weapon", "goods\tname\tclass\tcalibre\tfire mode"},
              {"weapon-place", "weapon\tplace\tname\tbase\tstandard part"},
              {"weapon-part", "weapon\tplace\tgoods\ttype\tkind\tname\thandling\taccuracy\trange\tdamage\tfitted"},
              {"vehicle", "model\tname"},
              {"vehicle-part", "part\tplace\tname of the place\tname\tcolour\tgoes on"}};
enum Kind { kClothes, kUniform, kUniformPiece, kWeapon, kWeaponPlace, kWeaponPart, kVehicle, kVehiclePart, kKinds };

inline std::string hex(uint64_t n, int digits) {
    char text[24];
    snprintf(text, sizeof text, "0x%0*llX", digits, static_cast<unsigned long long>(n));
    return text;
}
class Writer {
public:
    std::string text;
    void head(Kind kind) { text += std::string(text.empty() ? "" : "\n") + "#" + kHeads[kind].kind + "\t" + kHeads[kind].head + "\n"; }
    Writer& begin(Kind kind) { return text += kHeads[kind].kind, *this; }
    Writer& id(uint32_t n) { return cell(hex(n, 8)); }
    Writer& model(uint64_t n) { return cell(hex(n, 16)); }
    Writer& number(int n) { return cell(std::to_string(n)); }
    Writer& words(std::string_view s) {  // a name keeps its line and its cell
        std::string held;
        for (const char c : s) held += static_cast<unsigned char>(c) < ' ' || c == '\x7F' ? ' ' : c;
        return cell(textcore::trimView(held));
    }
    Writer& cell(std::string_view s) { return text += '\t', text += s, *this; }
    void end() { text += '\n'; }
};
class Cells {  // the cells of one line in their order. The first one that is wrong says why
public:
    explicit Cells(std::string_view line) : all_(textcore::cells(line)) {}
    std::string_view kind() const { return all_[0]; }
    bool has(std::size_t cells) { return all_.size() == cells + 1 || no("another number of cells"); }
    uint32_t id(bool none = false) {
        const uint64_t n = model(none);
        return n <= 0xFFFFFFFFu ? static_cast<uint32_t>(n) : (no("a hash that is too long"), 0u);
    }
    uint64_t model(bool none = false) {
        uint64_t n = 0;
        const std::string_view cell = next();
        if (cell.substr(0, 2) != "0x" || !textcore::hexNumber(cell, n) || (!n && !none)) no("no hash where one belongs");
        return n;
    }
    int number(int least, int most) {
        int n = 0;
        if (!textcore::wholeNumber(next(), n) || n < least || n > most) no("a number that cannot be right");
        return n;
    }
    std::string words() {
        const std::string_view s = next();
        if (!isUtf8(s)) no("letters that are no UTF-8");
        return std::string(s);
    }
    template <std::size_t N>
    int one(const char* const (&of)[N]) {
        const std::string_view s = next();
        for (std::size_t i = 0; i < N; ++i)
            if (s == of[i]) return static_cast<int>(i);
        return no("a word that is not known here"), 0;
    }
    bool no(const char* why) { return why_ = why_ ? why_ : why, false; }
    const char* why() const { return why_; }

private:
    static bool isUtf8(std::string_view s) {
        for (std::size_t i = 0; i < s.size();) {
            const unsigned char c = static_cast<unsigned char>(s[i++]);
            const int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
            if (more < 0) return false;
            for (int n = 0; n < more; ++n, ++i)
                if (i >= s.size() || (static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) return false;
        }
        return true;
    }
    std::string_view next() { return at_ < all_.size() ? all_[at_++] : std::string_view(); }
    std::vector<std::string_view> all_;
    std::size_t at_ = 1;
    const char* why_ = nullptr;
};
template <class T, class F>
bool any(const std::vector<T>& all, F&& f) {
    for (const T& t : all)
        if (f(t)) return true;
    return false;
}
constexpr const char* kWhose[] = {"Jason", "Lucia", "Both", "-"};
constexpr const char* kBody[] = {"man", "woman"};
constexpr const char* kYes[] = {"-", "yes"};
}  // namespace detail

inline std::string write(const Lists& all) {
    using namespace detail;
    Writer w;
    w.head(kClothes);
    for (const Cloth& c : all.clothes) w.begin(kClothes).id(c.goods).id(c.type).words(c.who).words(c.name).words(c.variant).end();
    w.head(kUniform);
    for (const Uniform& u : all.uniforms) w.begin(kUniform).model(u.model).words(u.name).cell(kBody[u.woman]).number(u.looks).end();
    w.head(kUniformPiece);
    for (const UniformPiece& p : all.uniformPieces) w.begin(kUniformPiece).model(p.model).number(p.look).id(p.goods).id(p.variant).id(p.category).words(p.name).end();
    w.head(kWeapon);
    for (const Gun& g : all.guns) w.begin(kWeapon).id(g.goods).words(g.name).words(g.sort).words(g.calibre).words(g.mode).end();
    w.head(kWeaponPlace);
    for (const GunPlace& p : all.gunPlaces) w.begin(kWeaponPlace).id(p.gun).id(p.place).words(p.name).cell(kYes[p.own]).id(p.standard).end();
    w.head(kWeaponPart);
    for (const GunPart& p : all.gunParts)
        w.begin(kWeaponPart).id(p.gun).id(p.place).id(p.goods).id(p.type).id(p.mark).words(p.name).number(p.handling).number(p.accuracy).number(p.range).number(p.damage)
            .cell(kLies[static_cast<int>(p.lies)]).end();
    w.head(kVehicle);
    for (const Car& c : all.cars) w.begin(kVehicle).model(c.model).words(c.name).end();
    w.head(kVehiclePart);
    for (const CarPart& p : all.carParts)
        w.begin(kVehiclePart).id(p.id).id(p.place).words(p.placeName).words(p.name).cell(p.colour < 0 ? std::string("-") : hex(static_cast<uint64_t>(p.colour), 6))
            .cell(kGoes[static_cast<int>(p.goes)]).end();
    return std::move(w.text);
}

inline Lists read(std::string_view text, Left* left = nullptr) {
    using namespace detail;
    Lists all;
    Left out;
    if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);
    int number = 0;
    for (std::string_view line : textcore::cells(text, '\n')) {
        ++number;
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty() || line[0] == '#') continue;
        Cells c(line);
        int kind = 0;
        while (kind < kKinds && c.kind() != kHeads[kind].kind) ++kind;
        const auto model = [&](uint64_t m) { return any(all.uniforms, [m](const Uniform& u) { return u.model == m; }) || c.no("a piece of a uniform that is not there"); };
        const auto gun = [&](uint32_t g) { return any(all.guns, [g](const Gun& is) { return is.goods == g; }) || c.no("a part of a weapon that is not there"); };
        switch (kind) {
        case kClothes: {
            Cloth o;
            if (!c.has(5)) break;
            o.goods = c.id(), o.type = c.id(), o.who = kWhose[c.one(kWhose)], o.name = c.words(), o.variant = c.words();
            if (!c.why()) all.clothes.push_back(std::move(o));
            break;
        }
        case kUniform: {
            Uniform o;
            if (!c.has(4)) break;
            o.model = c.model(), o.name = c.words(), o.woman = c.one(kBody) == 1, o.looks = c.number(0, 32);
            if (!c.why()) all.uniforms.push_back(std::move(o));
            break;
        }
        case kUniformPiece: {
            UniformPiece o;
            if (!c.has(6)) break;
            o.model = c.model(), o.look = c.number(0, 31), o.goods = c.id(), o.variant = c.id(true), o.category = c.id(), o.name = c.words();
            if (!c.why() && model(o.model)) all.uniformPieces.push_back(std::move(o));
            break;
        }
        case kWeapon: {
            Gun o;
            if (!c.has(5)) break;
            o.goods = c.id(), o.name = c.words(), o.sort = c.words(), o.calibre = c.words(), o.mode = c.words();
            if (!c.why()) all.guns.push_back(std::move(o));
            break;
        }
        case kWeaponPlace: {
            GunPlace o;
            if (!c.has(5)) break;
            o.gun = c.id(), o.place = c.id(), o.name = c.words(), o.own = c.one(kYes) == 1, o.standard = c.id(true);
            if (!c.why() && gun(o.gun)) all.gunPlaces.push_back(std::move(o));
            break;
        }
        case kWeaponPart: {
            GunPart o;
            if (!c.has(11)) break;
            o.gun = c.id(), o.place = c.id(), o.goods = c.id(), o.type = c.id(true), o.mark = c.id(true), o.name = c.words();
            o.handling = c.number(-1000, 1000), o.accuracy = c.number(-1000, 1000), o.range = c.number(-1000, 1000), o.damage = c.number(-1000, 1000);
            o.lies = static_cast<Lies>(c.one(kLies));
            const bool there = any(all.gunPlaces, [&o](const GunPlace& p) { return p.gun == o.gun && p.place == o.place; }) || c.no("a part for a place that is not there");
            if (!c.why() && there) all.gunParts.push_back(std::move(o));
            break;
        }
        case kVehicle: {
            Car o;
            if (!c.has(2)) break;
            o.model = c.model(), o.name = c.words();
            if (!c.why()) all.cars.push_back(std::move(o));
            break;
        }
        case kVehiclePart: {
            CarPart o;
            if (!c.has(6)) break;
            o.id = c.id(), o.place = c.id(), o.placeName = c.words(), o.name = c.words();
            const std::string colour = c.words();
            uint64_t rgb = 0;
            if (colour != "-") o.colour = textcore::hexNumber(colour, rgb) && rgb <= 0xFFFFFF ? static_cast<int32_t>(rgb) : (c.no("no colour where one belongs"), -1);
            o.goes = static_cast<Goes>(c.one(kGoes));
            if (all.cars.empty()) c.no("a part of a vehicle that is not there");
            if (!c.why()) all.carParts.push_back(std::move(o));
            break;
        }
        default: c.no("a kind of line that is not known here");
        }
        if (c.why() && !out.lines++) out.first = number, out.why = c.why();
    }
    if (left) *left = out;
    return all;
}

}  // namespace vinco::lists
