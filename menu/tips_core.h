// The game's tips in our look (2026-12-28): reads a tip where the game's scripts and program hand it in, and takes the game's own box away once
// ours stands on the screen. No Windows and no globals of the menu in here: tests/tipstest.cpp runs it in a made-up memory. menu/tips.inc is the
// side of the game. Nothing in here writes: what goes, goes through a native of the game.
//
// Read in the game's program, build 1.0.2.1 (mod-planung, 2026-12-28), not measured in the running game: whoever wants to say something hands a
// message to one manager. It gets the next number and goes into a ring at +0x1418 of the manager: room (a power of two), read to, written to, then
// a pointer to one number for each place and a pointer to the places, 0x18 bytes each: what to do (1: show), the kind of message, the message.
// The game takes them out later. A tip is kind 4: its number is at +0x30, its seconds at +0x4C, its text as a number at +0x58 or as letters at +0x60.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "features/game_hints.h"

namespace vhtips {

constexpr uint32_t kRing = 0x1418, kPlace = 0x18, kShow = 1, kTipKind = 4;
constexpr uint32_t kMostRoom = 4096, kMostLetters = 600;

struct Tip {
    uint32_t number = 0;
    uint32_t label = 0;  // the text as a number: the game's own words belong to it
    std::string text;    // as the game has it, with its signs
    float seconds = 0.f;
};

inline bool pointerOk(uint64_t p) { return p > 0x10000 && p < 0x7FFFFFFFFFFFull && !(p & 7); }

// The words of a tip for our window. False: there is something in them that only the game can draw (the picture of a key), so it stays the game's.
inline bool wordsOf(const std::string& from, std::string& out) {
    for (std::size_t i = from.find('~'); i != std::string::npos;) {
        const std::size_t end = from.find('~', i + 1);
        if (end == std::string::npos) return false;  // torn
        // ~b~, ~s~, ~h~: a colour or bold. ~n~: a new line. Anything longer names a key, a sign or a value.
        if (end - i != 2) return false;
        i = from.find('~', end + 1);
    }
    std::string spaced = from;
    for (std::size_t i = spaced.find("~n~"); i != std::string::npos; i = spaced.find("~n~", i)) spaced.replace(i, 3, " ");
    for (char& c : spaced)
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    out = vinco::gamehints::plain(spaced);
    return !out.empty();
}

// "Tip: use the app" -> title "Tip", text "use the app": the game writes the word in front of some of its texts itself.
inline void splitHead(std::string& title, std::string& text) {
    const std::size_t at = text.find(": ");
    if (at == std::string::npos || at < 2 || at > 14 || text.find(' ') < at || at + 2 >= text.size()) return;
    title = text.substr(0, at);
    text.erase(0, at + 2);
}

// Looks through what was handed in since the last look. TABLE: what every tip begins with.
class Queue {
public:
    // False: this is not the ring we know; nothing is read. What cannot be read of one message leaves that message out.
    template <class Get>
    bool look(uint64_t manager, uint64_t table, Get&& get, std::vector<Tip>& out) {
        uint32_t room = 0, taken = 0, written = 0;
        uint64_t places = 0;
        const uint64_t ring = manager + kRing;
        if (!pointerOk(manager) || !get(ring, room) || !get(ring + 4, taken) || !get(ring + 8, written) || !get(ring + 0x18, places)) return began_ = false;
        if (!room || room > kMostRoom || (room & (room - 1)) || !pointerOk(places)) return began_ = false;
        if (!began_ || manager_ != manager || written - next_ > 0x7FFFFFFFu) {  // the first look, or it began anew: only what comes from now on
            began_ = true, manager_ = manager, next_ = written;
            return true;
        }
        if (written - next_ > room) next_ = written - room;
        for (; next_ != written; ++next_) {
            const uint64_t at = places + static_cast<uint64_t>(next_ & (room - 1)) * kPlace;
            uint32_t what = 0, kind = 0;
            uint64_t message = 0;
            Tip tip;
            if (!get(at, what) || !get(at + 4, kind) || !get(at + 8, message)) continue;
            if (what != kShow || kind != kTipKind) continue;
            ++seen_;
            if (readTip(message, table, get, tip)) out.push_back(std::move(tip));
            else ++lost_;
        }
        return true;
    }
    unsigned seen() const { return seen_; }  // tips handed in since the start
    unsigned lost() const { return lost_; }  // ... whose message was gone or not as it should be when we looked
    void startAnew() { began_ = false; }

private:
    template <class Get>
    static bool readTip(uint64_t message, uint64_t table, Get&& get, Tip& tip) {
        uint64_t first = 0, letters = 0;
        if (!pointerOk(message) || !get(message, first) || first != table) return false;
        if (!get(message + 0x30, tip.number) || !tip.number || !get(message + 0x4C, tip.seconds) || !get(message + 0x58, tip.label) || !get(message + 0x60, letters)) return false;
        if (!(tip.seconds >= 0.f && tip.seconds < 600.f)) tip.seconds = 0.f;
        if (letters) {
            if (letters <= 0x10000 || letters >= 0x7FFFFFFFFFFFull) return false;
            for (uint32_t i = 0;; ++i) {
                char c = 0;
                if (i >= kMostLetters || !get(letters + i, c)) return false;
                if (!c) break;
                tip.text += c;
            }
        }
        uint32_t number = 0;  // it may have been given back while we read
        return get(message, first) && first == table && get(message + 0x30, number) && number == tip.number && (tip.label || !tip.text.empty());
    }
    uint64_t manager_ = 0;
    uint32_t next_ = 0;
    unsigned seen_ = 0, lost_ = 0;
    bool began_ = false;
};

// The game's tips that ours stand in for: the game's box goes only after ours was in a picture. When ours does not come within two seconds
// (a page is open, the player has news switched off), the game's stays and ours is taken back.
class Swap {
public:
    void begin(uint32_t number, int ours, uint64_t now) { list_.push_back({number, ours, now}); }
    // STOOD(ours): it was in the last picture. CLEAR(number): the game's box goes. DROP(ours): take ours back.
    template <class Stood, class Clear, class Drop>
    void step(uint64_t now, Stood&& stood, Clear&& clear, Drop&& drop) {
        for (std::size_t i = 0; i < list_.size();) {
            const One one = list_[i];
            const bool there = stood(one.ours);
            if (!there && now - one.since <= kPatience) { ++i; continue; }
            list_.erase(list_.begin() + static_cast<std::ptrdiff_t>(i));
            if (there) clear(one.number);
            else drop(one.ours);
        }
    }
    std::size_t waiting() const { return list_.size(); }
    static constexpr uint64_t kPatience = 2000;

private:
    struct One { uint32_t number; int ours; uint64_t since; };
    std::vector<One> list_;
};

}  // namespace vhtips
