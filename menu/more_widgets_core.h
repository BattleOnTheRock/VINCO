// What the six widgets of more_widgets.inc reckon, without the game and without drawing: tests/morewidgetstest.cpp.
//   flight and boat   which kind of craft it is, how it lies in the air, how fast it climbs, when to warn, the picture of the horizon
//   swim, climb, fall how much air is left, and which of these things you are doing
//   cabin             where the seats stand in the small plan
//   carried weapons   their order and which of them are shown
//   finds             what came into your bag and what left it
//   clock             where the day is
//   hit marker        did that shot hit
// Lengths in metres, times in milliseconds of one clock, speeds in metres a second, angles in degrees.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace vhmore {

// ---- Flight and boat -------------------------------------------------------------------------------------------------
enum class Craft { none, helicopter, plane, boat };
// CLS is the class in our list of vehicles. That list files the armed and the police aircraft and boats under "emergency", so these six go by
// their model (names and keys: VINCO_ModelNames.tsv; the test looks every one up there).
struct ServiceCraft { uint64_t model; const char* name; Craft craft; };
constexpr ServiceCraft kServiceCraft[] = {
    {0x27169B29EB40B641ull, "cargobob", Craft::helicopter}, {0x58FC7079F9A30ABAull, "polmav", Craft::helicopter}, {0x8BE72B3190F3264Eull, "valkyrie", Craft::helicopter},
    {0x6C0088BE0B1440A1ull, "lazer", Craft::plane},         {0x785D0AEFE4DFABBBull, "crake", Craft::boat},        {0x12AD0BECCB5DE87Cull, "coastguard", Craft::boat}};
inline Craft craftOf(uint64_t model, const std::string& cls) {
    for (const ServiceCraft& s : kServiceCraft)
        if (s.model == model) return s.craft;
    return cls == "helicopter" ? Craft::helicopter : cls == "plane" || cls == "aircraft" ? Craft::plane : cls == "boat" ? Craft::boat : Craft::none;
}

struct Tilt { float pitch = 0.f, roll = 0.f; };  // nose up and right side down are positive
// From how much the craft's own axes point upwards: the z of its forward, right and up vector, each one metre long.
inline Tilt tiltOf(float forwardZ, float rightZ, float upZ) {
    Tilt t;
    if (!std::isfinite(forwardZ) || !std::isfinite(rightZ) || !std::isfinite(upZ)) return t;
    t.pitch = std::asin(std::clamp(forwardZ, -1.f, 1.f)) * 57.29578f;
    if (std::fabs(rightZ) + std::fabs(upZ) > 0.02f) t.roll = std::atan2(-rightZ, upZ) * 57.29578f;  // straight up or down there is no roll
    return t;
}
inline float turnBetween(float from, float to) {  // the short way round, -180 to 180
    float d = std::fmod(to - from, 360.f);
    if (d > 180.f) d -= 360.f;
    if (d < -180.f) d += 360.f;
    return d;
}

// How fast it climbs, from the heights themselves. A gap or a jump (a teleport, a load) starts it again.
class Climb {
public:
    float feed(uint64_t now, float z) {
        if (!std::isfinite(z)) return v_;
        const float dt = at_ ? static_cast<float>(now - at_) / 1000.f : 0.f;
        if (!at_ || dt > 1.5f || (dt > 0.f && std::fabs(z - z_) / dt > 150.f)) return at_ = now, z_ = z, v_ = 0.f;
        if (dt < 0.05f) return v_;
        const float is = (z - z_) / dt;
        v_ += (is - v_) * (1.f - std::exp(-dt * 3.f));
        if (std::fabs(v_) < 0.05f) v_ = std::fabs(is) < 0.05f ? 0.f : v_;
        at_ = now, z_ = z;
        return v_;
    }
    float value() const { return v_; }

private:
    uint64_t at_ = 0;
    float z_ = 0.f, v_ = 0.f;
};

enum class Danger { none, sinking, pullUp };
// Only downwards and only by the time that is left: a normal landing (about 3 m/s) never warns.
inline Danger dangerOf(Craft craft, float height, float climb) {
    if (craft != Craft::plane && craft != Craft::helicopter) return Danger::none;
    if (!std::isfinite(height) || !std::isfinite(climb) || climb > -6.f || height < 2.f) return Danger::none;
    const float left = height / -climb;
    return left < 3.f && climb < -8.f ? Danger::pullUp : left < 6.f ? Danger::sinking : Danger::none;
}

// The ground half of the horizon in a circle of radius 1, y down, as a closed shape: how many points were written to OUT (x, y after each
// other; it takes up to 2 * (kHorizonSteps + 3) numbers), 0: only sky. A nose up shows more sky, a right side down lifts the horizon at the right.
constexpr int kHorizonSteps = 28;
constexpr float kHorizonSpan = 32.f;  // degrees of pitch from the middle to the rim
inline int horizonOf(Tilt t, float* out) {
    const float r = t.roll * 0.01745329f, nx = std::sin(r), ny = std::cos(r);  // towards the ground
    const float d = std::clamp(t.pitch / kHorizonSpan, -1.f, 1.f) * 0.94f;     // a little of the other half stays in sight
    const float half = std::acos(std::clamp(d, -1.f, 1.f)), mid = std::atan2(ny, nx);
    if (half < 0.02f) return 0;
    int n = 0;
    for (int i = 0; i <= kHorizonSteps; ++i) {
        const float a = mid - half + 2.f * half * static_cast<float>(i) / kHorizonSteps;
        out[n * 2] = std::cos(a), out[n * 2 + 1] = std::sin(a), ++n;
    }
    return n;
}

// "380 m" or "1,250 ft". Steps, so that the picture is not painted anew for every centimetre.
inline std::string grouped(long v) {
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
    return v < 0 ? "\xE2\x88\x92" + s : s;  // with the minus of a number, as wide as the plus
}
inline std::string heightText(float metres, bool imperial) {
    if (!std::isfinite(metres)) return "-";
    const float v = imperial ? metres * 3.28084f : metres, step = v < 100.f ? 1.f : v < 1000.f ? (imperial ? 5.f : 1.f) : 10.f;
    return grouped(std::lround(v / step) * static_cast<long>(step)) + (imperial ? " ft" : " m");
}
inline std::string climbText(float rate, bool imperial) {  // "+4.5 m/s" or "+850 ft/min"
    char b[32];
    if (!std::isfinite(rate)) return "-";
    if (imperial) {
        const long v = std::lround(rate * 196.8504f / 50.f) * 50;
        return (v > 0 ? "+" : "") + grouped(v) + " ft/min";
    }
    const float v = std::round(rate * 2.f) / 2.f;
    if (v == 0.f) return "0 m/s";
    snprintf(b, sizeof b, "%s%.1f m/s", v > 0.f ? "+" : "\xE2\x88\x92", std::fabs(v));
    return b;
}
inline std::string depthText(float metres, bool imperial) {
    char b[32];
    if (!std::isfinite(metres) || metres < 0.f) return "-";
    if (imperial) return heightText(metres, true);
    if (metres >= 10.f) return heightText(metres, false);
    snprintf(b, sizeof b, "%.1f m", std::round(metres * 5.f) / 5.f);
    return b;
}
inline const char* bearingName(float bearing) {
    static const char* const k[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    if (!std::isfinite(bearing)) return "";
    return k[static_cast<int>(std::lround(std::fmod(std::fmod(bearing, 360.f) + 360.f, 360.f) / 45.f)) % 8];
}

// ---- Swim, climb and fall ---------------------------------------------------------------------------------------------
// The air you have left under water. The game's own number counts when it moves (RAW, below 0: none; whatever its unit is, full is the most
// it has been). A build where it stands still, or where there is none: reckoned by the clock, against the game's usual 30 seconds, and
// against what was really measured once somebody ran out of air: from then on the bar is empty at the moment it starts to hurt.
// The number that stands still is the most this character can stay down, in seconds (2026-12-25: 30 s set, it said 20.7; 90 s set, 62.7).
class Breath {
public:
    static constexpr float kUsual = 30.f;
    void feed(uint64_t now, bool under, bool endless, bool hurt, float raw = -1.f) {
        const float dt = at_ ? std::min(static_cast<float>(now - at_) / 1000.f, 1.f) : 0.f;
        at_ = now, endless_ = endless;
        const bool number = std::isfinite(raw) && raw >= 0.f && raw < 1.0e6f;
        if (under && !under_) dived_ = now, rawFrom_ = number ? raw : -1.f, hurtAt_ = 0, noted_ = false;
        if (number) {
            if (raw > full_) full_ = raw;
            if (under && under_ && dt > 0.f && raw_ >= 0.f && raw < raw_) {
                const float is = (raw_ - raw) / dt;
                rate_ = rate_ > 0.f ? rate_ + (is - rate_) * 0.3f : is;
            }
            if (under && now - dived_ > 4000 && !endless) {
                const bool moved = rawFrom_ - raw > full_ * 0.01f;
                if (moved) real_ = 1;
                else if (real_ != 1) real_ = -1;
                if (real_ == -1 && !measured_ && raw >= 5.f && raw <= 600.f) limit_ = std::max(raw, used_);
            }
        }
        raw_ = number ? raw : -1.f;
        if (under) used_ += under_ ? dt : 0.f;
        else used_ = std::max(0.f, used_ - dt * limit_ / 4.f);  // four breaths of a second each and it is full again
        if (under && !hurtAt_ && used_ > limit_) limit_ = std::min(used_, 600.f);  // it lasts longer than we thought: the next time it is reckoned right
        if (under && hurt && used_ > 8.f) {
            // One blow may come from anywhere. Losing health again and again under water is running out of air.
            if (hurtAt_ && now - hurtAt_ < 4000 && !noted_) noted_ = true, limit_ = std::clamp(hurtUsed_, 8.f, 600.f), measured_ = true;
            if (!hurtAt_ || now - hurtAt_ >= 4000) hurtUsed_ = used_;
            hurtAt_ = now;
        }
        under_ = under;
    }
    bool fromGame() const { return real_ == 1 && raw_ >= 0.f && full_ > 0.f; }
    bool measured() const { return measured_; }
    bool endless() const { return endless_; }
    float limit() const { return limit_; }
    float used() const { return used_; }
    float left() const {  // 0 to 1
        if (endless_) return 1.f;
        return fromGame() ? std::clamp(raw_ / full_, 0.f, 1.f) : std::clamp(1.f - used_ / limit_, 0.f, 1.f);
    }
    int seconds() const {  // -1: not known
        if (endless_) return -1;
        if (fromGame()) return rate_ > full_ * 0.001f ? static_cast<int>(raw_ / rate_ + 0.5f) : -1;
        return static_cast<int>(std::ceil(std::max(0.f, limit_ - used_)));
    }

private:
    uint64_t at_ = 0, dived_ = 0, hurtAt_ = 0;
    bool under_ = false, endless_ = false, measured_ = false, noted_ = false;
    int real_ = 0;  // the game's number: 1 it moves, -1 it stands still, 0 not known yet
    float raw_ = -1.f, rawFrom_ = -1.f, full_ = 0.f, rate_ = 0.f, used_ = 0.f, limit_ = kUsual, hurtUsed_ = 0.f;
};

enum class Act { none, swim, dive, climb, fall, freefall, chute };
struct Body {
    bool swimming = false, under = false, climbing = false, ladder = false, falling = false, freefall = false, chute = false, vehicle = false;
    float height = 0.f;  // over the ground
    float sink = 0.f;    // m/s downwards. The game says "falling" 1.5 s late (measured on 2026-12-25), when most falls are over
    bool drops() const { return !vehicle && !swimming && !under && !climbing && !ladder && (falling || sink > 6.f); }
};
inline Act actOf(const Body& b) {
    if (b.vehicle) return Act::none;
    if (b.chute) return Act::chute;
    if (b.freefall) return Act::freefall;
    if (b.under) return Act::dive;
    if (b.swimming) return Act::swim;
    if (b.drops() && b.height > 5.f) return Act::fall;
    return b.climbing || b.ladder ? Act::climb : Act::none;
}
// Climbing over a wall takes a second and is no reason for a display; and nothing flickers when a wave goes over your head.
class Acting {
public:
    Act feed(uint64_t now, Act is) {
        if (is != next_) next_ = is, since_ = now;
        const uint64_t wait = is == Act::climb ? 900 : is == Act::none ? 1200 : is == Act::swim && shown_ == Act::dive ? 700 : is == Act::fall ? 250 : 0;
        if (next_ != shown_ && now - since_ >= wait) shown_ = next_, from_ = now;
        return shown_;
    }
    Act shown() const { return shown_; }
    uint64_t from() const { return from_; }

private:
    Act next_ = Act::none, shown_ = Act::none;
    uint64_t since_ = 0, from_ = 0;
};

// ---- Cabin -------------------------------------------------------------------------------------------------------------
struct Seat { int seat; float x, y; };  // the game's number (-1 the wheel), and its place in a plan from 0 to 1, front at the top
constexpr int kMostSeats = 9;           // a bus is told in numbers
// Two in front, then rows of two; a row of three where that comes out even. ONE_BEHIND: a motorcycle.
inline std::vector<Seat> seatPlan(int seats, bool oneBehind) {
    std::vector<Seat> out;
    if (seats < 1 || seats > kMostSeats) return out;
    std::vector<int> rows;
    if (oneBehind) rows.assign(static_cast<size_t>(seats), 1);
    else {
        int left = seats;
        rows.push_back(std::min(left, 2)), left -= rows.back();
        while (left > 0) rows.push_back(left == 3 ? 3 : std::min(left, 2)), left -= rows.back();
    }
    int seat = -1;
    for (size_t r = 0; r < rows.size(); ++r)
        for (int c = 0; c < rows[r]; ++c) {
            const float x = rows[r] == 1 ? (oneBehind || seats == 1 ? 0.5f : 0.f) : static_cast<float>(c) / static_cast<float>(rows[r] - 1);
            out.push_back({seat++, x, rows.size() == 1 ? 0.5f : static_cast<float>(r) / static_cast<float>(rows.size() - 1)});
        }
    return out;
}

// ---- Carried weapons ---------------------------------------------------------------------------------------------------
enum class ArmKind { gun, thrown, hand };
struct Arm {
    uint32_t key = 0;
    std::string name;
    ArmKind kind = ArmKind::gun;
    int rounds = -1;  // -1: nothing to count, or not readable
    bool held = false;
};
// WORD: the game's own word for the weapon ("thrown_bomb"), COUNTED: it names a calibre.
inline ArmKind armKindOf(const std::string& word, bool counted) {
    if (word.rfind("thrown_", 0) == 0) return ArmKind::thrown;
    if (word.rfind("launched_", 0) == 0) return ArmKind::gun;
    return counted ? ArmKind::gun : ArmKind::hand;
}
// Guns, then what is thrown, then what is swung, each by name. At most MOST rows: the one in the hand always is among them, the rest is counted.
inline std::vector<Arm> armRows(std::vector<Arm> all, size_t most, int* more) {
    std::sort(all.begin(), all.end(), [](const Arm& a, const Arm& b) { return a.kind != b.kind ? a.kind < b.kind : a.name != b.name ? a.name < b.name : a.key < b.key; });
    if (more) *more = 0;
    if (all.size() <= most || most < 2) return all;
    const size_t room = most - 1;  // the last row says how many more there are
    if (more) *more = static_cast<int>(all.size() - room);
    const auto held = std::find_if(all.begin(), all.end(), [](const Arm& a) { return a.held; });
    if (held != all.end() && static_cast<size_t>(held - all.begin()) >= room) std::rotate(all.begin() + static_cast<std::ptrdiff_t>(room) - 1, held, held + 1);
    all.resize(room);
    return all;
}

// ---- Finds --------------------------------------------------------------------------------------------------------------
using Counts = std::unordered_map<uint32_t, int64_t>;  // goods, how many
struct Change { uint32_t goods; int64_t by; };
// What differs. More than MOST kinds at once is no find but another bag (a load, the other character): then nothing, and *other is true.
inline std::vector<Change> changesOf(const Counts& before, const Counts& now, size_t most, bool* other) {
    std::vector<Change> out;
    for (const auto& [goods, n] : now) {
        const auto was = before.find(goods);
        if (const int64_t by = n - (was == before.end() ? 0 : was->second)) out.push_back({goods, by});
    }
    for (const auto& [goods, n] : before)
        if (n && !now.count(goods)) out.push_back({goods, -n});
    *other = out.size() > most;
    if (*other) out.clear();
    std::sort(out.begin(), out.end(), [](const Change& a, const Change& b) { return a.goods < b.goods; });
    return out;
}
struct News { uint32_t goods = 0; int64_t by = 0; uint64_t first = 0, last = 0; };
class NewsList {  // the newest first; the same thing again while it is still shown is added up
public:
    static constexpr uint64_t kStay = 6000;
    void add(uint64_t now, const Change& c) {
        for (auto it = list_.begin(); it != list_.end(); ++it) {
            if (it->goods != c.goods) continue;
            News n = *it;
            n.by += c.by, n.last = now;
            list_.erase(it);
            if (n.by) list_.insert(list_.begin(), n);  // taken and put back: nothing happened
            return;
        }
        list_.insert(list_.begin(), {c.goods, c.by, now, now});
        if (list_.size() > 12) list_.pop_back();
    }
    void tick(uint64_t now) {
        list_.erase(std::remove_if(list_.begin(), list_.end(), [now](const News& n) { return now - n.last >= kStay; }), list_.end());
    }
    void clear() { list_.clear(); }
    const std::vector<News>& all() const { return list_; }

private:
    std::vector<News> list_;
};
// How long to wait before the bag is looked through again: two seconds, and longer where that takes long, so that it never costs more than
// a thousandth of the time.
inline uint64_t nextLook(double tookMs) { return static_cast<uint64_t>(std::clamp(tookMs * 1000.0, 2000.0, 15000.0)); }

// ---- Clock --------------------------------------------------------------------------------------------------------------
struct DayPlace { bool day; float share; };  // the sun or the moon, and how far along its way it is, 0 to 1
inline DayPlace dayPlace(int hours, int minutes) {  // up from six to eight in the evening, as the weather widget has it
    const float h = static_cast<float>(std::clamp(hours, 0, 23)) + static_cast<float>(std::clamp(minutes, 0, 59)) / 60.f;
    if (h >= 6.f && h < 20.f) return {true, (h - 6.f) / 14.f};
    return {false, (h >= 20.f ? h - 20.f : h + 4.f) / 10.f};
}

// ---- Hit marker ----------------------------------------------------------------------------------------------------------
enum class Hit { none, hit, down };
class HitWatch {  // one target at a time, looked at while you aim and a moment longer
public:
    // MINE is only asked for when health was lost: the game's answer to "was it you" stays true for long.
    template <class F>
    Hit feed(uint64_t id, int health, bool dead, F mine) {
        if (!id) return id_ = 0, Hit::none;
        if (id != id_) return id_ = id, health_ = health, dead_ = dead, Hit::none;
        const bool lost = health < health_ || (dead && !dead_);
        const bool falls = dead && !dead_;
        health_ = health, dead_ = dead;
        if (!lost || (!falls && dead) || !mine()) return Hit::none;
        return falls ? Hit::down : Hit::hit;
    }

private:
    uint64_t id_ = 0;
    int health_ = 0;
    bool dead_ = false;
};

}  // namespace vhmore
