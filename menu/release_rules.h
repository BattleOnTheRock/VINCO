// Release test: what is decided there without the game. Where a camera has to stand so that two people are seen side by side, whether a
// car shows in a mirror whose picture never rests, when a star is good enough to measure with, and which words of
// VINCO_ReleaseTest.txt start which part. No Windows, no game in here. Tested by tests/releaserulestest.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace vhrules {
// ---- Two people in one picture. Metres; a heading in radians, forward is (-sin h, cos h); a person's place is their middle.
struct Point { float x = 0.f, y = 0.f, z = 0.f; };
struct View { Point eye, look; float fov = 45.f; };  // degrees, from the top of the picture to its bottom
constexpr float kApart = 1.5f, kAway = 4.f;          // from one to the other; from the camera to the line both stand on
struct Pair { Point other; float heading = 0.f; View view; };
inline Point stepFrom(const Point& at, float heading, float ahead, float right, float up = 0.f) {
    return {at.x - std::sin(heading) * ahead + std::cos(heading) * right, at.y + std::cos(heading) * ahead + std::sin(heading) * right, at.z + up};
}
// The game's own lighting leaves a dark strip along the bottom, about a seventh of the picture: the subject sits above it, so that the
// strip can be cut off. How much lower than its subject the camera of the test looks (release_topics.inc: topicCam).
inline float lowerBy(float away, float fov) { return 0.14f * away * std::tan(fov * 0.5f * 0.0174532925f); }
// The camera looks at the point halfway between the two, a little from the other's side.
inline View facing(const Point& you, const Point& other, float heading) {
    const Point middle = {(you.x + other.x) / 2, (you.y + other.y) / 2, (you.z + other.z) / 2};
    const float side = (other.x - you.x) * std::cos(heading) + (other.y - you.y) * std::sin(heading) > 0.f ? 1.f : -1.f;
    return {stepFrom(middle, heading, kAway, side * 0.6f, 0.35f), {middle.x, middle.y, middle.z + 0.1f}, 45.f};
}
// The other one stands at your side (1: right, -1: left) and looks the way you do.
inline Pair sideBySide(const Point& you, float heading, int side) {
    Pair p;
    p.other = stepFrom(you, heading, 0.f, kApart * static_cast<float>(side)), p.heading = heading;
    p.view = facing(you, p.other, heading);
    return p;
}
// Where a person is in a picture of 16:9: 0..1 from the left and from the top. Feet a metre under the middle, the head up to 1.15 m over
// it (110 % of a tall one), 0.45 m to each side.
struct Box { bool whole = false; float x0 = 0.f, x1 = 0.f, y0 = 0.f, y1 = 0.f, away = 0.f; };
inline Box boxOf(const View& v, const Point& at) {
    Box b;
    const float dx = v.look.x - v.eye.x, dy = v.look.y - v.eye.y, asked = v.look.z - v.eye.z;
    const float dz = asked - lowerBy(std::sqrt(dx * dx + dy * dy + asked * asked), v.fov), flat = std::hypot(dx, dy), all = std::hypot(flat, dz);
    if (flat < 0.01f) return b;
    const Point f = {dx / all, dy / all, dz / all}, r = {dy / flat, -dx / flat, 0.f}, u = {-f.z * dx / flat, -f.z * dy / flat, flat / all};
    const float half = std::tan(v.fov * 0.5f * 0.0174532925f);
    b.x0 = b.y0 = 9.f, b.x1 = b.y1 = -9.f, b.whole = true;
    for (const float side : {-0.45f, 0.45f})
        for (const float up : {-1.f, 1.15f}) {
            const Point d = {at.x + r.x * side - v.eye.x, at.y + r.y * side - v.eye.y, at.z + up - v.eye.z};
            const float z = d.x * f.x + d.y * f.y + d.z * f.z;
            if (z < 0.3f) return {};
            const float x = 0.5f + (d.x * r.x + d.y * r.y) / (z * half * 2.f * 16.f / 9.f), y = 0.5f - (d.x * u.x + d.y * u.y + d.z * u.z) / (z * half * 2.f);
            b.x0 = std::min(b.x0, x), b.x1 = std::max(b.x1, x), b.y0 = std::min(b.y0, y), b.y1 = std::max(b.y1, y), b.away = z;
        }
    b.whole = b.x0 >= 0.f && b.x1 <= 1.f && b.y0 >= 0.f && b.y1 <= 1.f;
    return b;
}
// Empty: the picture shows the whole other person, and you do not stand in front of them. Else what is wrong with it.
inline std::string pictureFault(const View& v, const Point& you, const Point& other) {
    const Box a = boxOf(v, you), b = boxOf(v, other);
    if (!b.whole) return "the other person is not whole in the picture";
    if (a.away > 0.f && a.x0 < b.x1 && b.x0 < a.x1) return a.away < b.away ? "you stand in front of the other person" : "the other person stands in front of you";
    return a.whole ? "" : "you are not whole in the picture";
}

// ---- A car in a mirror that shows the road as well. Seven looks at the glass: without the car, with it, without and so on. A pixel speaks
// for the car when it is one thing in the three looks with it and another in the four without. Traffic, clouds and light change pixels
// too, but that way no more often than for any other three of the seven looks: the most of those 34 is what chance gives.
constexpr std::size_t kLooks = 7;
struct Glass { const uint8_t* px = nullptr; std::size_t bytes = 0; int wide = 0; };  // three bytes a pixel, no gaps
enum class Seen { unknown, no, yes };
struct Reflection { Seen seen = Seen::unknown; double follows = NAN, chance = NAN, moved = NAN; };  // percent of the glass
inline Reflection reflected(const std::array<Glass, kLooks>& looks) {
    Reflection r;
    for (const Glass& g : looks)
        if (!g.px || g.bytes < 300 || g.bytes != looks[0].bytes || g.wide != looks[0].wide || g.wide < 8) return r;
    constexpr unsigned kWith = 0b0101010;  // the second, fourth and sixth look
    // Of two looks one bit says whether a pixel differs. Three looks stand apart from the other four when exactly the pairs across differ.
    std::array<std::pair<unsigned, unsigned>, kLooks * (kLooks - 1) / 2> pairs{};
    std::size_t n = 0;
    unsigned without = 0;
    for (unsigned a = 0; a < kLooks; ++a)
        for (unsigned b = a + 1; b < kLooks; ++b) without |= static_cast<unsigned>(!(kWith >> a & 1) && !(kWith >> b & 1)) << n, pairs[n++] = {a, b};
    struct Way { unsigned three = 0, apart = 0; std::size_t count = 0; };
    std::array<Way, 35> ways{};
    n = 0;
    for (unsigned three = 0; three < 1u << kLooks; ++three) {
        unsigned many = 0, apart = 0;
        for (unsigned look = 0; look < kLooks; ++look) many += three >> look & 1;
        if (many != 3) continue;
        for (std::size_t i = 0; i < pairs.size(); ++i) apart |= ((three >> pairs[i].first ^ three >> pairs[i].second) & 1) << i;
        ways[n++] = {three, apart, 0};
    }
    std::size_t moved = 0;
    const std::size_t all = looks[0].bytes / 3;
    for (std::size_t p = 0; p < all; ++p) {
        unsigned differ = 0;
        for (std::size_t i = 0; i < pairs.size(); ++i)
            for (std::size_t k = 0; k < 3; ++k)
                if (std::abs(static_cast<int>(looks[pairs[i].first].px[p * 3 + k]) - static_cast<int>(looks[pairs[i].second].px[p * 3 + k])) > 20) differ |= 1u << i;
        if (!differ) continue;
        for (Way& way : ways) way.count += differ == way.apart;
        moved += (differ & without) != 0;
    }
    const auto share = [&](std::size_t c) { return 100.0 * static_cast<double>(c) / static_cast<double>(all); };
    r.chance = 0.0, r.moved = share(moved);
    for (const Way& way : ways)
        if (way.three == kWith) r.follows = share(way.count);
        else r.chance = std::max(r.chance, share(way.count));
    if (r.follows > std::max(0.2, r.chance * 2.0)) r.seen = Seen::yes;
    else if (r.follows < 0.05 && r.moved < 3.0) r.seen = Seen::no;  // the glass rests and nothing follows the car
    return r;
}

// ---- A star to measure with. None for 2.5 s, then one is asked for, up to three times; it counts from the moment it shows. Four seconds
// later the reading begins, and it takes four more.
enum class Star { wait, ask, read, done, none };  // what is to be done in this tick; none: there was no star
class StarWatch {
public:
    Star tick(uint64_t ms, int stars) {
        if (since_ == 0) {  // before anybody asks for one
            if (stars && ms < 8000) quiet_ = ms;
            if (ms < quiet_ + 2500) return Star::wait;
            return ask(ms);
        }
        if (stars && !came_) came_ = ms;
        if (!stars && came_) {  // it went again: from the beginning, as long as one may still be asked for
            came_ = 0, reads_ = 0;
            return asked_ < 3 ? ask(ms) : Star::none;
        }
        if (!came_) return ms < since_ + 2500 ? Star::wait : asked_ < 3 ? ask(ms) : Star::none;
        if (ms >= came_ + 8000) return reads_ ? Star::done : Star::none;
        if (ms < came_ + 4000 || ms < next_) return Star::wait;
        next_ = ms + 500, ++reads_;
        return Star::read;
    }
    int asked() const { return asked_; }
    int reads() const { return reads_; }
    static constexpr uint64_t kMost = 2500 + 8000 + 3 * (2500 + 8000);  // no measurement takes longer

private:
    Star ask(uint64_t ms) { return ++asked_, since_ = std::max<uint64_t>(ms, 1), Star::ask; }
    uint64_t quiet_ = 0, since_ = 0, came_ = 0, next_ = 0;
    int asked_ = 0, reads_ = 0;
};

// ---- What the card of the police sight says. It reads twice a second while it is drawn: an older number, or none, was not measured.
inline std::string cardSays(uint64_t now, uint64_t readAt, int seeing) {
    return !readAt || now > readAt + 2000 ? "does not look (nothing measured)" : "says " + std::to_string(seeing) + " see you";
}

// ---- The words that take the part "newest" apart: newest all of it, clothes and cars the short runs for these two, mirror and mirrorwide
// the mirrors alone.
struct Newest { bool all = false, clothes = false, cars = false, mirror = false, wideOnly = false; };
inline Newest newestOf(const std::set<std::string>& words) {
    const auto has = [&](const char* word) { return words.count(word) != 0; };
    Newest n;
    n.all = has("newest");  // the others are in it
    if (n.all) return n;
    n.clothes = has("clothes"), n.cars = has("cars");
    n.mirror = has("mirror") || has("mirrorwide"), n.wideOnly = n.mirror && !has("mirror");
    return n;
}
// A mission is never disturbed by a run: none may begin in one, and a run ends when one begins. An activity (a round of darts) is no
// mission: the start by itself lets it through too. mission, activity: 1 yes, 0 no, -1 not known (vinco::weather::missionNow, activityNow).
// Without the game there is nothing to disturb.
inline bool missionStops(int mission, int activity, bool rehearsal) { return !rehearsal && mission == 1 && activity != 1; }
// The part a step belongs to, for the times and the "not run" lines at the end of a run: the word before its first colon
// ("custody: ..."). A row ("View \xE2\x80\xBA Minimap") counts as "rows"; a picture and a step without such a word belong to the part before them.
inline std::string partOf(const std::string& say, const std::string& before) {
    if (say.find("\xE2\x80\xBA") != std::string::npos) return "rows";
    const std::size_t colon = say.find(':');
    if (colon == std::string::npos || colon == 0 || colon > 28 || !say.compare(0, colon, "picture")) return before.empty() ? std::string("the run itself") : before;
    return say.substr(0, colon);
}
// The rows that stand otherwise after a run than before it, from two texts of the settings as the menu would write them
// (kind<TAB>page<TAB>row<TAB>value a line): "page \xE2\x80\xBA row: was 1, is 0". A row that is in only one of the two is left out: lists
// that are built while the game runs come and go. Two rows of one name on a page are told apart by their order.
inline std::vector<std::string> rowsLeftChanged(const std::string& before, const std::string& after) {
    const auto each = [](const std::string& text, auto take) {
        std::map<std::string, int> seen;
        for (std::size_t at = 0; at < text.size();) {
            const std::size_t end = std::min(text.find('\n', at), text.size());
            const std::string l = text.substr(at, end - at);
            at = end + 1;
            const std::size_t value = l.rfind('\t');
            if (l.empty() || l[0] == '#' || value == std::string::npos) continue;
            const std::string key = l.substr(0, value);
            take(key + '\t' + std::to_string(seen[key]++), key, l.substr(value + 1));
        }
    };
    std::map<std::string, std::string> was;
    each(before, [&](const std::string& id, const std::string&, const std::string& value) { was[id] = value; });
    std::vector<std::string> out;
    each(after, [&](const std::string& id, const std::string& key, const std::string& value) {
        const auto it = was.find(id);
        if (it == was.end() || it->second == value) return;
        const std::size_t page = key.find('\t'), row = page == std::string::npos ? page : key.find('\t', page + 1);
        if (row == std::string::npos) return;
        out.push_back(key.substr(page + 1, row - page - 1) + " \xE2\x80\xBA " + key.substr(row + 1) + ": was " + it->second + ", is " + value);
    });
    return out;
}

// ---- What a part changed of the menu's own values, kept in one place. The parts wrote this by hand: a member for each value, a line
// that fills it, a line that gives it back, a line that compares (71 such pairs in 18 files on 2026-12-26), and a value that one of
// the three lines forgot stayed changed. Here a value that is kept IS given back and compared: keep(v) before the part changes it
// (twice is once: the first value counts), back() in the part's end, same() for its question "is everything as before?", which may
// be asked after back() too; clear() before the next run.
class Held {
public:
    template <class T> void keep(T& at) {
        for (const One& o : all_) if (o.at == static_cast<const void*>(&at)) return;
        all_.push_back({&at, [&at, was = at] { at = was; }, [&at, was = at] { return at == was; }});
    }
    template <class T, class V> void set(T& at, const V& to) { keep(at), at = static_cast<T>(to); }
    bool same() const { return std::all_of(all_.begin(), all_.end(), [](const One& o) { return o.same(); }); }
    std::size_t count() const { return all_.size(); }
    void back() { for (auto o = all_.rbegin(); o != all_.rend(); ++o) o->back(); }  // the last one first; may be called again
    void clear() { all_.clear(); }
private:
    struct One { const void* at; std::function<void()> back; std::function<bool()> same; };
    std::vector<One> all_;
};
}  // namespace vhrules
