// How a car drives, kept for its model ("Each model drives its own way"): the values, the file they are kept in, and what counts while you sit
// in a car. Every value is an entry of a row of VEHICLE > Handling and works on the one car you drive, as the row does; nothing here is
// written into what all cars of a model share. No game. Tested by tests/modeldrivetest.cpp; the game's side is model_drive.inc.
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "text_core.h"

namespace vinco::modeldrive {

enum Field { power, control, grip, weight, top, kFields };
// What the rows Engine power, Power control, Grip, Vehicle weight and Top speed offer, in their order. model_drive.inc compares them with the
// rows when it is built. Grip has one entry more than its row: x0.7, for the set Drift.
inline constexpr float kPower[] = {1.f, 2.f, 5.f, 10.f, 25.f, 50.f}, kControl[] = {0.f, 1.f, 2.f}, kGrip[] = {1.f, 1.5f, 2.f, 3.f, 4.f, 5.f, 0.7f},
                       kWeight[] = {1.f, 1.25f, 1.5f, 2.f}, kTop[] = {0.f, -50.f, 25.f, 50.f, 75.f, 100.f};
inline constexpr int kLoose = 6;  // the entry x0.7
struct FieldText {
    const char* key;  // in the file
    const float* from;
    int count, normal;
};
inline constexpr FieldText kField[kFields] = {{"engine", kPower, 6, 0}, {"control", kControl, 3, 1}, {"grip", kGrip, 7, 0}, {"weight", kWeight, 4, 0}, {"top", kTop, 6, 0}};

struct Values {
    std::array<int, kFields> at{0, 1, 0, 0, 0};  // entries of the tables
    int operator[](Field f) const { return at[f]; }
    bool operator==(const Values& o) const { return at == o.at; }
    bool stock() const { return !at[power] && !at[grip] && !at[weight] && !at[top]; }  // Power control alone changes nothing
};
inline Values clean(Values v) {
    for (int f = 0; f < kFields; ++f)
        if (v.at[f] < 0 || v.at[f] >= kField[f].count) v.at[f] = kField[f].normal;
    return v;
}
inline float number(const Values& v, Field f) { return kField[f].from[clean(v).at[f]]; }

// The ready sets, as the row "Ready set" counts them.
inline constexpr int kSets = 4;
inline constexpr const char* kSetName[kSets] = {"Grip", "Drift", "Heavy", "As the maker built it"};
inline Values readySet(int set) {
    switch (set) {
    case 0: return {{1, 2, 3, 0, 0}};       // twice the engine with strong control, pressed onto the road x3
    case 1: return {{2, 0, kLoose, 0, 0}};  // five times the engine, all of it at once, and less on the wheels
    case 2: return {{0, 1, 1, 2, 0}};       // one and a half times as heavy, a little more on the road
    default: return {};
    }
}

inline std::string factor(float f) {
    char b[24];
    snprintf(b, sizeof(b), "x%g", static_cast<double>(f));
    return b;
}
// "engine x5, grip x3" for the player and the log; "" when all is normal.
inline std::string shown(const Values& v) {
    std::string out;
    const auto add = [&out](const std::string& s) { out += (out.empty() ? "" : ", ") + s; };
    if (v[power]) add("engine " + factor(number(v, power)));
    if (v[grip]) add("grip " + factor(number(v, grip)));
    if (v[weight]) add("weight " + factor(number(v, weight)));
    if (v[top]) add("top speed " + std::string(number(v, top) > 0 ? "+" : "") + std::to_string(static_cast<int>(number(v, top))) + "%");
    return out;
}

// ---- The file ---------------------------------------------------------------------------------------------------------
struct Kept {
    uint64_t model = 0;
    Values values;
    std::string name;   // what the player reads for the model
    std::string asRead;  // the line as it stood there when something in it was left out: written back so until the model is kept anew
};
// One line: 0x1E4C5B339626C217|engine=5|control=2|grip=3|weight=1.5|top=25|name=Gauntlet Hellfire. What is not named is normal.
struct Line {
    enum Is { good, partly, refused } is = refused;
    Kept kept;
    std::string why;  // what was left out
};
inline Line readLine(std::string_view line) {
    Line out;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
    const std::string whole(line);
    const auto next = [&line] {
        const std::size_t at = line.find('|');
        const std::string_view cell = line.substr(0, at);
        line = at == std::string_view::npos ? std::string_view{} : line.substr(at + 1);
        return cell;
    };
    if (const std::string_view model = next(); model.rfind("0x", 0) != 0 || !textcore::hexNumber(model, out.kept.model) || !out.kept.model) return out.why = "no model", out;
    const auto leftOut = [&out](std::string_view cell, const char* why) { out.why += (out.why.empty() ? "" : ", ") + std::string(cell.substr(0, 40)) + " " + why; };
    std::array<bool, kFields> had{};
    while (!line.empty()) {
        const std::string_view cell = next();
        const std::size_t is = cell.find('=');
        const std::string_view key = cell.substr(0, is), value = is == std::string_view::npos ? std::string_view{} : cell.substr(is + 1);
        if (key == "name") {
            out.kept.name = std::string(value.substr(0, 80));
            continue;
        }
        int f = 0;
        while (f < kFields && key != kField[f].key) ++f;
        if (f == kFields || had[f]) {
            leftOut(cell, f == kFields ? "is not known" : "stands there twice");
            continue;
        }
        had[f] = true;
        float n = 0.f;
        const auto r = std::from_chars(value.data(), value.data() + value.size(), n);
        if (value.empty() || r.ec != std::errc() || r.ptr != value.data() + value.size() || !std::isfinite(n)) {
            leftOut(cell, "is not a number");
            continue;
        }
        int entry = 0;
        while (entry < kField[f].count && !(std::fabs(kField[f].from[entry] - n) < 0.001f)) ++entry;
        if (entry == kField[f].count) leftOut(cell, "is out of bounds");
        else out.kept.values.at[f] = entry;
    }
    out.is = out.why.empty() ? Line::good : Line::partly;
    if (out.is == Line::partly) out.kept.asRead = whole;
    return out;
}
inline std::string writeLine(const Kept& k) {
    if (!k.asRead.empty()) return k.asRead;
    char b[40];
    snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(k.model));
    std::string out = b;
    for (int f = 0; f < kFields; ++f) {
        if (k.values.at[f] == kField[f].normal) continue;
        snprintf(b, sizeof(b), "|%s=%g", kField[f].key, static_cast<double>(number(k.values, static_cast<Field>(f))));
        out += b;
    }
    std::string name = k.name;
    for (char& c : name) if (c == '|' || static_cast<unsigned char>(c) < 32) c = ' ';
    return out + (name.empty() ? "" : "|name=" + name);
}

// The models that have something kept, by name.
class Models {
public:
    static constexpr std::size_t kMost = 200;
    const std::vector<Kept>& all() const { return all_; }
    const Kept* find(uint64_t model) const {
        for (const Kept& k : all_) if (k.model == model) return &k;
        return nullptr;
    }
    bool keep(Kept one) {  // false: the list is full, or there is no model
        one.values = clean(one.values);
        for (Kept& k : all_) if (k.model == one.model) return k = std::move(one), sort(), true;
        if (!one.model || all_.size() >= kMost) return false;
        all_.push_back(std::move(one)), sort();
        return true;
    }
    bool forget(uint64_t model) {
        const std::size_t before = all_.size();
        all_.erase(std::remove_if(all_.begin(), all_.end(), [model](const Kept& k) { return k.model == model; }), all_.end());
        return all_.size() != before;
    }

private:
    void sort() { std::stable_sort(all_.begin(), all_.end(), [](const Kept& a, const Kept& b) { return a.name < b.name; }); }
    std::vector<Kept> all_;
};

// ---- What counts now --------------------------------------------------------------------------------------------------
// The rows go on saying what holds for every car. For the car you sit in, values of its own lie over them; they are never written into the
// rows, so the saved settings never take them for the player's general choice, however the game ends.
class Seat {
public:
    // Each tick. CAR: the number of the car you drive, 0: none. KEPT: what is kept for its model, null: nothing. It is asked for once, when you get in.
    // MAY: false in a mission, in a race of the game, or while nobody knows: then only the rows count, and nothing is forgotten.
    template <class Ask>
    void step(uint64_t car, uint64_t second, bool may, const Values& rows, Ask&& kept) {
        if (car != car_ || second != second_) {
            car_ = car, second_ = second, own_ = false, asked_ = false;
            seen_ = rows;
        }
        may_ = may && car_;
        if (!car_) return;
        if (!asked_ && may) {
            asked_ = true;
            if (const Kept* const k = kept(); k && !own_) own_ = true, values_ = clean(k->values), fromList_ = true;
        }
        // A row that was changed in this car counts for this car from now on, whatever is kept for it.
        for (int f = 0; f < kFields; ++f)
            if (rows.at[f] != seen_.at[f] && own_) values_.at[f] = rows.at[f], fromList_ = false;
        seen_ = rows;
    }
    void use(const Values& v) { own_ = car_ != 0, values_ = clean(v), fromList_ = false, asked_ = true; }  // until you get out
    void rowsAgain() { own_ = false; }                                                                       // this car goes by the rows
    void leave() { *this = {}; }                                                                             // switched off, a load, the end
    bool on() const { return own_ && may_; }
    bool own() const { return own_; }  // also while it rests
    bool fromList() const { return own_ && fromList_; }
    const Values& values() const { return values_; }

private:
    uint64_t car_ = 0, second_ = 0;
    bool own_ = false, asked_ = false, may_ = false, fromList_ = false;
    Values values_, seen_;
};

// Asked by the parts of the menu that hold these values on the car, each time they do: the row's entry, or the one of this car.
struct Now {
    bool on = false;
    Values values;
    int of(Field f, int row) const { return on ? values.at[f] : row; }
};
inline Now g_now;

}  // namespace vinco::modeldrive
