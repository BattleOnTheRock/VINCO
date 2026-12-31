// Whose is this person just now? What the game's own hints say about it (2026-12-28): somebody of the street may bring an event of the game, and then its
// two answers are the only way on. Our talk window must not stand before them. No Windows, no natives: tests/gameanswerstest.cpp runs all of it.
//   Told      what the game answered while you hold the button on somebody, and whether a script of the game asks something there
//   Window    a window of ours is open: does a script of the game ask something now that it did not ask before?
// A hint of the game that is none of the player's own actions comes from a script (game_hints.h). Everybody in the street has the game's own answers while
// the button is held: those are kept to be shown by their words, and say nothing about whose the person is. Should those come from a script as well, which
// nobody has measured, then the same words at a second person show it, and they count for nobody from then on.
#pragma once
#include "game_hints.h"

#include <deque>
#include <utility>

namespace vinco::gameanswers {

struct Line {
    std::string text;
    bool script = false;
};
// Everything whose key does something now, and which of it comes from a script.
inline std::vector<Line> linesOf(const std::vector<gamehints::Hint>& shown, const std::vector<gamehints::Offer>& own) {
    std::vector<Line> out;
    for (const auto& h : shown) {
        if (!h.able) continue;
        const bool his = std::any_of(own.begin(), own.end(), [&](const gamehints::Offer& o) { return o.text == h.text; });
        out.push_back({h.text, !his});
    }
    return out;
}
inline int scriptsIn(const std::vector<Line>& lines) { return static_cast<int>(std::count_if(lines.begin(), lines.end(), [](const Line& l) { return l.script; })); }

constexpr uint64_t kUsual = 8000;     // a hint that stood there this long ago is nothing new when it comes back
constexpr uint64_t kAsked = 60000;    // how long somebody stays the game's after its script asked something about them
constexpr uint64_t kKnown = 600000;   // how long the words of their answers count
constexpr std::size_t kWords = 4;

class Seen {  // which texts stood there, and when last
public:
    void add(uint64_t now, const std::string& text) {
        for (auto& s : list_) if (s.first == text) { s.second = now; return; }
        if (list_.size() >= 32) list_.pop_front();
        list_.emplace_back(text, now);
    }
    bool has(uint64_t now, const std::string& text) const {
        return std::any_of(list_.begin(), list_.end(), [&](const auto& s) { return s.first == text && now - s.second <= kUsual; });
    }
    const std::deque<std::pair<std::string, uint64_t>>& all() const { return list_; }

private:
    std::deque<std::pair<std::string, uint64_t>> list_;
};

class Told {
public:
    static constexpr uint64_t kHold = 400;    // a short click opens our window: what flashes up in it says nothing
    static constexpr uint64_t kAfter = 1500;  // the answers may stand a moment longer than the button is held
    static constexpr uint64_t kStands = 700;
    // One look. WHO: whom the game itself has in its focus while you hold the button, 0: nobody. True: something new was learned about them.
    bool look(uint64_t now, uint64_t who, bool held, const std::vector<Line>& lines) {
        if (!held) {
            if (since_) since_ = 0, freed_ = now, twice_.clear(), holds_ = 0;
            const bool late = freed_ && now - freed_ < kAfter;
            int scripts = 0;
            for (const Line& l : lines) {
                if (late && !usual_.has(now, l.text)) continue;
                usual_.add(now, l.text), scripts += l.script;
            }
            if (scripts > 1) choice_ = now;
            return false;
        }
        if (!since_) since_ = now;
        if (!who) return false;
        if (who != holds_) twice_.clear(), holds_ = who;
        std::vector<std::string> here, words;
        bool script = false;
        for (const Line& l : lines) {
            if (usual_.has(now, l.text)) continue;  // it stood there before you held the button: not about them
            here.push_back(l.text);
            if (std::find(twice_.begin(), twice_.end(), l.text) == twice_.end()) continue;  // one look alone may be half written
            if (words.size() < kWords) words.push_back(l.text);
            if (l.script && now - since_ >= kHold && !common(l.text, who)) script = true;  // each of them is noted, not only the first
        }
        twice_ = std::move(here);
        if (words.empty()) return false;
        Person& p = of(who, now);
        const bool more = p.words != words || (script && !asked(now, who));
        p.at = now, p.words = std::move(words);
        if (script) p.asked = now;
        return more;
    }
    // Two hints of a script at once, without a button: somebody was asked something, and it is not said whom. Good for whoever stands close.
    bool choice(uint64_t now) const { return choice_ && now - choice_ <= kStands + (since_ ? std::min<uint64_t>(now - since_, 10000) : 0); }
    bool asked(uint64_t now, uint64_t who) const {
        const Person* const p = find(who);
        return p && p->asked && now - p->asked <= kAsked && std::any_of(p->words.begin(), p->words.end(), [&](const std::string& w) {
            return std::any_of(texts_.begin(), texts_.end(), [&](const Text& t) { return t.text == w && !t.common; });
        });
    }
    std::vector<std::string> words(uint64_t now, uint64_t who) const {  // empty: never read
        const Person* const p = find(who);
        return p && now - p->at <= kKnown ? p->words : std::vector<std::string>();
    }
    void forget() { people_.clear(), twice_.clear(), holds_ = choice_ = 0; }  // after a load the game gives the same numbers to other people

private:
    struct Person { uint64_t who = 0, at = 0, asked = 0; std::vector<std::string> words; };
    struct Text { std::string text; uint64_t who = 0; bool common = false; };  // a script's words while the button was held, and at whom first
    bool common(const std::string& text, uint64_t who) {
        for (Text& t : texts_) if (t.text == text) return t.common = t.common || t.who != who;
        if (texts_.size() >= 64) texts_.pop_front();
        texts_.push_back({text, who, false});
        return false;
    }
    const Person* find(uint64_t who) const {
        for (const Person& p : people_) if (p.who == who) return &p;
        return nullptr;
    }
    Person& of(uint64_t who, uint64_t now) {
        for (Person& p : people_) if (p.who == who) return p;
        if (people_.size() >= 16) people_.pop_front();
        people_.push_back({who, now, 0, {}});
        return people_.back();
    }
    Seen usual_;
    std::deque<Person> people_;
    std::deque<Text> texts_;
    std::vector<std::string> twice_;
    uint64_t holds_ = 0, since_ = 0, freed_ = 0, choice_ = 0;
};

class Window {
public:
    static constexpr uint64_t kBegin = 600;  // the answers of the right click that opened it may still stand
    // One look while our window about WHO is open. The next window about the same person goes on from what stood there at the first one.
    // Returns the words of a script's hint that was not there before and stands there for the second look, empty: none.
    std::string look(uint64_t now, uint64_t who, const std::vector<Line>& lines) {
        if (who != who_ || now - last_ > 1500) who_ = who, begin_ = now, new_.clear(), before_ = recent_;
        last_ = now;
        if (now - begin_ < kBegin)
            for (const Line& l : lines) if (l.script) before_.emplace_back(l.text, now);
        std::vector<std::string> fresh;
        std::string found;
        for (const Line& l : lines) {
            if (!l.script || std::any_of(before_.begin(), before_.end(), [&](const auto& s) { return s.first == l.text; })) continue;
            if (found.empty() && std::find(new_.begin(), new_.end(), l.text) != new_.end()) found = l.text;
            fresh.push_back(l.text);
        }
        new_ = std::move(fresh);
        return found;
    }
    void idle(uint64_t now, const std::vector<Line>& lines) {  // no window: what stands there is what stood there before the next one
        for (const Line& l : lines) if (l.script) seen_.add(now, l.text);
        recent_.clear();
        for (const auto& s : seen_.all()) if (now - s.second <= kUsual) recent_.push_back(s);
    }

private:
    Seen seen_;
    std::deque<std::pair<std::string, uint64_t>> recent_, before_;
    std::vector<std::string> new_;
    uint64_t who_ = 0, last_ = 0, begin_ = 0;
};

// Markers the game's scripts pinned to a person. GET_BLIP_FROM_ENTITY does not answer that: it wants the name of one certain marker (read in the program,
// 0x1444D1690). Each script of the game keeps a list of what it made; a marker is kind 16, and the thing it is pinned to stands in it.
constexpr uint32_t kContexts = 0x98C1840, kContext = 0x6308290;  // the table of those who run: count, +8 where it is, {number, pointer} each; what a script's begins with
constexpr uint16_t kMarker = 16;
constexpr uint8_t kPerson = 3;
constexpr uint32_t kTableMost = 1024;
constexpr int kListMost = 4096;
struct Spot { float x = 0.f, y = 0.f, z = 0.f; };
// `get` as in game_hints.h. The places of all people with such a marker; false: not readable, that is not "none".
template <class Get>
bool markedPeople(uint64_t base, Get&& get, std::vector<Spot>& out) {
    out.clear();
    uint32_t count = 0;
    uint64_t table = 0;
    if (!get(base + kContexts, count) || !count || count > kTableMost || !get(base + kContexts + 8, table) || !gamehints::good(table)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t number = 0;
        uint64_t script = 0, kind = 0, list = 0, thing = 0;
        if (!get(table + 16ull * i, number) || !number || !get(table + 16ull * i + 8, script) || !gamehints::good(script)) continue;
        if (!get(script, kind) || kind != base + kContext || !get(script + 0x378, list) || !gamehints::good(list) || !get(list + 0x30, thing)) continue;
        for (int k = 0; thing && k < kListMost; ++k) {
            uint16_t is = 0;
            uint64_t next = 0, on = 0;
            uint8_t type = 0;
            Spot at;
            if (!gamehints::good(thing) || !get(thing + 8, is) || !get(thing + 0x28, next)) break;
            if (is == kMarker && get(thing + 0x38, on) && gamehints::good(on) && get(on + 0x30, type) && type == kPerson && get(on + 0x70, at.x) && get(on + 0x74, at.y) && get(on + 0x78, at.z))
                out.push_back(at);
            thing = next;
        }
    }
    return true;
}
inline bool marked(const std::vector<Spot>& all, float x, float y, float z) {  // in one look people stand still: half a metre is for the frame in between
    return std::any_of(all.begin(), all.end(), [&](const Spot& s) { return (s.x - x) * (s.x - x) + (s.y - y) * (s.y - y) + (s.z - z) * (s.z - z) < 0.6f * 0.6f; });
}

}  // namespace vinco::gameanswers
