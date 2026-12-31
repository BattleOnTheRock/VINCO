// Your own radio station, the part that only decides (2026-12-24, in testing): what a file is by its first bytes, what a song is called,
// which one comes next, how loud it is for what goes on in the game, and what happens to the volume of another program that was turned
// down. No Windows, no game and no sound in here: tests/radiotest.cpp plays all of it through.
//   radio_mix.h    mixes two songs into one stream
//   radio_files.h  finds the songs in the folder
//   features/radio_play.h  reads and plays them, features/radio_apps.h  asks Windows what plays on this PC
//   radio.inc      the rows, the keys, the widget and what the game is doing
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "text_core.h"

namespace vinco::radio {

// ---- foreign text -------------------------------------------------------------------------------------------------------------------------
// Names of files and what stands in them come from anywhere. One tidy line, at most MOST letters, nothing that turns the writing round or
// cannot be seen. It is only ever drawn or logged as it is, never used as a pattern, a path or a word of the menu.
constexpr std::size_t kNameLetters = 90;
inline std::string cleanName(std::string_view raw, std::size_t most = kNameLetters) {
    std::string out;
    std::size_t at = 0, letters = 0;
    bool gap = false;
    while (at < raw.size() && letters < most) {
        const uint32_t c = textcore::nextLetter(raw, at);
        if (c <= 0x20 || (c >= 0x7F && c <= 0xA0) || c == 0x2028 || c == 0x2029 || c == 0x3000) {
            gap = true;
            continue;
        }
        if (c == textcore::kNoLetter || c == 0xFEFF || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || (c >= 0xE000 && c <= 0xF8FF) || c >= 0xE0000) continue;
        if (gap && !out.empty()) out += ' ', ++letters;
        gap = false;
        textcore::appendLetter(out, c), ++letters;
    }
    return out;
}

struct Named { std::string artist, title; };
// What a file is called when nothing stands in it: "03 - Artist - Title", "03. Title", "Artist - Title_live".
inline Named namedBy(std::string_view stem) {
    std::string s = cleanName(stem, 200);
    std::replace(s.begin(), s.end(), '_', ' ');
    std::size_t n = 0;
    while (n < s.size() && n < 3 && s[n] >= '0' && s[n] <= '9') ++n;
    if (n && n < s.size() && (s[n] == '.' || s[n] == ' ' || s[n] == '-' || s[n] == ')')) {  // the number of the song
        std::size_t from = n;
        while (from < s.size() && (s[from] == '.' || s[from] == ' ' || s[from] == '-' || s[from] == ')')) ++from;
        if (from < s.size() && (s[n] != ' ' || (from > n + 1))) s.erase(0, from);  // "7 Seconds" keeps its seven
    }
    Named out;
    if (const std::size_t cut = s.find(" - "); cut != std::string::npos && cut > 0 && cut + 3 < s.size()) out.artist = cleanName(std::string_view(s).substr(0, cut)), out.title = cleanName(std::string_view(s).substr(cut + 3));
    else out.title = cleanName(s);
    if (out.title.empty()) out.title = "?";
    return out;
}

// ---- what a file is -----------------------------------------------------------------------------------------------------------------------
enum class Kind { none, mp3, m4a, wav, flac, wma };
inline Kind kindByName(std::string_view extension) {  // with its dot
    const std::string e = textcore::lower(extension);
    return e == ".mp3" ? Kind::mp3 : e == ".m4a" || e == ".aac" ? Kind::m4a : e == ".wav" ? Kind::wav : e == ".flac" ? Kind::flac : e == ".wma" ? Kind::wma : Kind::none;
}
// By its first bytes. Only what looks like the sound its name promises is given to Windows: a list of web addresses, a film or a program that
// was called .mp3 is not.
constexpr std::size_t kHead = 16;
inline Kind kindByBytes(std::string_view b) {
    const auto at = [&](std::size_t i) { return i < b.size() ? static_cast<unsigned char>(b[i]) : 0u; };
    if (b.size() < 12) return Kind::none;
    if (b.substr(0, 4) == "RIFF" && b.substr(8, 4) == "WAVE") return Kind::wav;
    if (b.substr(0, 4) == "fLaC") return Kind::flac;
    if (b.substr(4, 4) == "ftyp") return Kind::m4a;
    constexpr unsigned char kAsf[] = {0x30, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11};
    bool asf = true;
    for (std::size_t i = 0; i < sizeof kAsf; ++i) asf = asf && at(i) == kAsf[i];
    if (asf) return Kind::wma;
    if (b.substr(0, 3) == "ID3") return Kind::mp3;  // also in front of plain AAC: goodPair
    if (at(0) == 0xFF && (at(1) & 0xF6) == 0xF0) return Kind::m4a;                                   // AAC in ADTS frames
    if (at(0) == 0xFF && (at(1) & 0xE0) == 0xE0 && (at(1) & 0x06) && (at(2) & 0xF0) != 0xF0) return Kind::mp3;  // a frame of MPEG sound
    return Kind::none;
}
// A name and its bytes that belong together.
inline bool goodPair(Kind name, Kind bytes) { return name != Kind::none && (name == bytes || (name == Kind::m4a && bytes == Kind::mp3) || (name == Kind::mp3 && bytes == Kind::m4a)); }

// ---- by name ------------------------------------------------------------------------------------------------------------------------------
// "2 Song" before "10 Song", large and small letters alike.
inline int byName(std::string_view a, std::string_view b) {
    std::size_t i = 0, k = 0;
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    while (i < a.size() && k < b.size()) {
        if (digit(a[i]) && digit(b[k])) {
            while (i < a.size() && a[i] == '0') ++i;
            while (k < b.size() && b[k] == '0') ++k;
            std::size_t i2 = i, k2 = k;
            while (i2 < a.size() && digit(a[i2])) ++i2;
            while (k2 < b.size() && digit(b[k2])) ++k2;
            if (i2 - i != k2 - k) return i2 - i < k2 - k ? -1 : 1;
            if (const int d = a.substr(i, i2 - i).compare(b.substr(k, k2 - k))) return d < 0 ? -1 : 1;
            i = i2, k = k2;
            continue;
        }
        const auto low = [](char c) { return static_cast<unsigned char>(c >= 'A' && c <= 'Z' ? c + 32 : c); };
        if (low(a[i]) != low(b[k])) return low(a[i]) < low(b[k]) ? -1 : 1;
        ++i, ++k;
    }
    if (a.size() - i != b.size() - k) return a.size() - i < b.size() - k ? -1 : 1;
    const int same = a.compare(b);
    return same < 0 ? -1 : same > 0 ? 1 : 0;
}

// ---- which one comes next -----------------------------------------------------------------------------------------------------------------
// Every song once before any comes again, and never the same one twice in a row, also over the end of the list. Back goes the way you came,
// over the end of the last round too.
class Order {
public:
    static constexpr std::size_t kNone = static_cast<std::size_t>(-1);
    void begin(std::size_t count, bool shuffle, uint64_t seed, std::size_t first = kNone) {
        list_.clear(), before_.clear(), bad_.assign(count, false), shuffle_ = shuffle, seed_ = seed;
        deal(kNone);
        at_ = 0;
        if (first < count) bringUp(first);
    }
    // The song that runs stays, the ones behind it are dealt anew.
    void shuffled(bool on) {
        if (on == shuffle_ || list_.empty()) return void(shuffle_ = on);
        const std::size_t here = list_[at_];
        shuffle_ = on, before_.clear();
        deal(kNone);
        at_ = 0;
        bringUp(here);
    }
    std::size_t now() const { return at_ < list_.size() && !bad_[list_[at_]] ? list_[at_] : kNone; }
    std::size_t next() {
        for (std::size_t tries = 0; tries <= 2 * list_.size(); ++tries) {
            if (at_ + 1 < list_.size()) ++at_;
            else if (!list_.empty()) {
                before_ = list_;
                deal(before_.back());
                at_ = 0;
            }
            if (now() != kNone) return now();
        }
        return kNone;
    }
    std::size_t back() {
        for (std::size_t tries = 0; tries <= 2 * list_.size(); ++tries) {
            if (at_ > 0) --at_;
            else if (!before_.empty()) list_ = std::move(before_), before_.clear(), at_ = list_.size() - 1;
            else return now() != kNone ? now() : next();
            if (now() != kNone) return now();
        }
        return kNone;
    }
    void leaveOut(std::size_t song) { if (song < bad_.size()) bad_[song] = true; }  // it could not be played
    std::size_t good() const { return static_cast<std::size_t>(std::count(bad_.begin(), bad_.end(), false)); }

private:
    uint64_t number() {  // splitmix64
        uint64_t z = seed_ += 0x9E3779B97F4A7C15ull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull, z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    void deal(std::size_t last) {
        list_.resize(bad_.size());
        for (std::size_t i = 0; i < list_.size(); ++i) list_[i] = i;
        if (!shuffle_) return;
        for (std::size_t i = list_.size(); i > 1; --i) std::swap(list_[i - 1], list_[number() % i]);
        if (list_.size() > 1 && list_[0] == last) std::swap(list_[0], list_[1 + number() % (list_.size() - 1)]);
    }
    void bringUp(std::size_t song) {
        const auto it = std::find(list_.begin(), list_.end(), song);
        if (it == list_.end()) return;
        if (shuffle_) std::iter_swap(list_.begin(), it), at_ = 0;
        else at_ = static_cast<std::size_t>(it - list_.begin());
    }
    std::vector<std::size_t> list_, before_;
    std::vector<bool> bad_;
    std::size_t at_ = 0;
    bool shuffle_ = true;
    uint64_t seed_ = 1;
};

// ---- where each station was left -----------------------------------------------------------------------------------------------------------
// The song and the second, so that a station goes on there. Written as "place=93|song's file|station": no name of a file has a "|" in it.
class Places {
public:
    struct Place { std::string station, song; double at = 0.0; };
    static constexpr std::size_t kMost = 60;  // as many as there are stations
    const Place* of(std::string_view station) const {
        const auto it = std::find_if(all_.begin(), all_.end(), [&](const Place& p) { return p.station == station; });
        return it == all_.end() ? nullptr : &*it;
    }
    // True: another song than before, worth writing down at once.
    bool put(const std::string& station, const std::string& song, double at) {
        if (station.empty() || song.empty() || song.size() > 600 || station.find('|') != std::string::npos || song.find('|') != std::string::npos) return false;
        at = std::isfinite(at) ? std::clamp(at, 0.0, 86400.0) : 0.0;
        for (Place& p : all_)
            if (p.station == station) {
                const bool other = p.song != song;
                return p.song = song, p.at = at, other;
            }
        if (all_.size() >= kMost) all_.erase(all_.begin());
        return all_.push_back({station, song, at}), true;
    }
    bool read(std::string_view line) {  // what stands behind "place="
        const std::size_t one = line.find('|'), two = line.rfind('|');
        if (one == std::string_view::npos || one == two || !one || one > 6) return false;
        double at = 0.0;
        for (const char c : line.substr(0, one)) {
            if (c < '0' || c > '9') return false;
            at = at * 10 + (c - '0');
        }
        return put(std::string(line.substr(two + 1)), std::string(line.substr(one + 1, two - one - 1)), at);
    }
    std::string text() const {
        std::string out;
        for (const Place& p : all_) out += "place=" + std::to_string(static_cast<long>(p.at)) + "|" + p.song + "|" + p.station + "\n";
        return out;
    }
    std::size_t size() const { return all_.size(); }

private:
    std::vector<Place> all_;
};
// Where to begin in a song that was left at AT: at its beginning when there is next to nothing left of it, or nobody knows how long it is.
inline double goOnAt(double at, double length) { return at >= 2.0 && length > 0.0 && at < length - 10.0 ? at : 0.0; }

// ---- how loud, for what goes on in the game -----------------------------------------------------------------------------------------------
enum class Where { gone, loading, paused, scene, dead, arrested, inVehicle, onFoot };  // gone: no player, or the menu goes
enum class Talk { down, pause, leave };
struct Moment {
    Where where = Where::gone;
    bool talk = false;     // somebody speaks, you are on the phone, or the menu asks you something
    bool front = true;     // the game is the window in front
    float toCar = -1.f;    // on foot: metres to the vehicle you left, -1 there is none
};
struct Choice {
    bool onFoot = false;   // headphones: also on foot, everywhere
    bool outside = true;   // on foot beside the vehicle: muffled, and gone a little further off
    Talk talk = Talk::down;
};
struct Mix {
    float level = 0.f;     // 0 to 1, before your own volume
    float muffle = 0.f;    // 0 open, 1 through a closed door
    bool run = false;      // the song goes on; else it stands and goes on there later
    int fadeMs = 400;      // the way there
    bool talk = false;
};
constexpr float kEarshot = 18.f;  // metres from the vehicle
constexpr float kTalkLevel = 0.28f;
inline Mix mixFor(const Moment& m, const Choice& c) {
    Mix x;
    if (!m.front) return x.fadeMs = 250, x;
    switch (m.where) {
        case Where::gone: return x.fadeMs = 150, x;
        case Where::loading: return x.fadeMs = 300, x;
        case Where::paused: return x.fadeMs = 200, x;
        case Where::scene: return x.fadeMs = 900, x;
        case Where::dead:
        case Where::arrested: return x.fadeMs = 2500, x;
        case Where::inVehicle: x.level = 1.f, x.run = true, x.fadeMs = 350; break;
        case Where::onFoot:
            if (c.onFoot) { x.level = 1.f, x.run = true, x.fadeMs = 350; break; }
            if (!c.outside || m.toCar < 0.f || m.toCar >= kEarshot) return x.fadeMs = c.outside ? 700 : 450, x;
            {
                const float near_ = 1.f - m.toCar / kEarshot;
                x.level = 0.5f * near_ * near_, x.muffle = 1.f, x.run = true, x.fadeMs = 300;
            }
            break;
    }
    if (m.talk && c.talk != Talk::leave) {
        if (c.talk == Talk::pause) return x.level = 0.f, x.run = false, x.fadeMs = 500, x;
        x.level *= kTalkLevel, x.talk = true, x.fadeMs = 450;
    }
    return x;
}
// The same for a program that runs beside the game: what share of its own volume it gets, and whether it should pause. Behind another
// window it has all of it: you are not playing just then, and it is your program.
enum class Follow { volume, pause, leave };
struct Share { float part = 1.f; bool pause = false; };
constexpr float kBreakShare = 0.2f;
inline Share shareFor(const Moment& m, const Choice& c, Follow f) {
    Share s;
    if (f == Follow::leave || !m.front || m.where == Where::gone) return s;
    const Mix x = mixFor(m, c);
    if (x.run) return s.part = x.level, s;
    const bool menu = m.where == Where::paused || m.where == Where::loading || m.where == Where::scene || m.talk;
    s.part = menu ? kBreakShare : 0.f;
    s.pause = f == Follow::pause;
    return s;
}

// ---- the volume of another program --------------------------------------------------------------------------------------------------------
// Windows keeps the volume of a program for good, also after it has ended. So the one thing that must never happen is that it stays turned
// down: the volume it had is noted in a file before it is changed, given back exactly, and looked for again at the next start. What you
// change yourself meanwhile is yours: that slider is not touched any more, and not put back either.
struct Slider {
    std::string id;     // this one sound session
    std::string name;   // the same in the next run of the program: Windows keeps the volume under it
    float level = 1.f;
    bool mine = true;   // of the program that is to be turned down; the others are only given back what is theirs
};
class Borrowed {
public:
    struct Set { std::size_t at; float level; };
    // "name own lowest", one line each, as lines() wrote them.
    void left(const std::vector<std::string>& lines) {
        for (const std::string& l : lines) {
            char name[24] = {};
            Held h;
            if (sscanf_s(l.c_str(), "%16s %f %f", name, static_cast<unsigned>(sizeof name), &h.own, &h.low) != 3 || !(h.own >= 0.f && h.own <= 1.f) || !(h.low >= 0.f && h.low <= h.own)) continue;
            h.name = name, h.last = h.low, h.old = true;
            held_.push_back(h);
        }
    }
    std::vector<std::string> lines() const {
        std::vector<std::string> out;
        char b[80];
        for (const Held& h : held_)
            if (!h.theirs) snprintf(b, sizeof b, "%.16s %.9g %.9g", h.name.c_str(), static_cast<double>(h.own), static_cast<double>(h.low)), out.emplace_back(b);
        return out;
    }
    bool pending() const { return !held_.empty(); }
    // Before anything is set: what will be turned down to PART of its own volume is noted. True: write lines() to the file now, and say
    // noted() or notNoted().
    bool prepare(const std::vector<Slider>& found, float part) {
        part = std::clamp(part, 0.f, 1.f);
        if (part >= 1.f) return false;
        bool write = false;
        for (const Slider& s : found) {
            if (!s.mine) continue;
            if (Held* const h = holder(s, found)) {
                if (!h->theirs && !h->old && h->own * part < h->low - kSame) h->low = h->own * part, write = true;
                continue;
            }
            Held h;
            h.id = s.id, h.name = s.name, h.own = h.last = s.level, h.low = s.level * part, h.fresh = true;
            held_.push_back(std::move(h));
            write = true;
        }
        return write;
    }
    void noted() { for (Held& h : held_) h.fresh = false; }
    void notNoted() { held_.erase(std::remove_if(held_.begin(), held_.end(), [](const Held& h) { return h.fresh; }), held_.end()); }
    // What to set now, on the way to PART of its own volume, at most MOST further. PART 1 gives everything back.
    std::vector<Set> step(const std::vector<Slider>& found, float part, float most) {
        std::vector<Set> out;
        part = std::clamp(part, 0.f, 1.f);
        for (std::size_t i = 0; i < found.size(); ++i) {
            const Slider& s = found[i];
            const bool back = part >= 1.f || !s.mine;
            Held* const h = holder(s, found);
            if (!h) continue;
            if (h->old) {  // from the last run: ours only while it stands somewhere we may have left it
                if (s.level > h->own + kSame || s.level < h->low - kSame) h->theirs = true;
                h->old = false, h->last = s.level;
            } else if (std::fabs(s.level - h->last) > kSame) h->theirs = true;
            if (h->theirs) {
                h->done = back;
                continue;
            }
            if (back && (s.level == h->own || (h->last == h->own && std::fabs(s.level - h->own) <= kSame))) {
                h->done = true;
                continue;
            }
            const float want = back ? h->own : h->own * part;
            if (!back && std::fabs(want - s.level) <= kSame) continue;
            h->last = std::fabs(want - s.level) <= most ? want : s.level + (want > s.level ? most : -most);
            out.push_back({i, h->last});
        }
        held_.erase(std::remove_if(held_.begin(), held_.end(), [](const Held& h) { return h.done; }), held_.end());
        return out;
    }

private:
    static constexpr float kSame = 0.004f;
    struct Held {
        std::string id, name;
        float own = 1.f, last = 1.f, low = 1.f;
        bool old = false, theirs = false, done = false, fresh = false;
    };
    Held* holder(const Slider& s, const std::vector<Slider>& found) {
        for (Held& h : held_) if (h.id == s.id && !h.id.empty()) return &h;
        for (Held& h : held_) {  // the program was started again: the same name, and nobody has the old number
            if (h.name != s.name || std::any_of(found.begin(), found.end(), [&](const Slider& o) { return o.id == h.id; })) continue;
            return h.id = s.id, &h;
        }
        return nullptr;
    }
    std::vector<Held> held_;
};

// ---- the little card ----------------------------------------------------------------------------------------------------------------------
constexpr uint64_t kCardMs = 7000;
struct Card {
    uint64_t at = 0;
    std::string of;
    void look(const std::string& what, uint64_t now) {  // WHAT plays: comes up when it is another one
        if (what == of) return;
        of = what;
        if (!what.empty()) at = now;
    }
    void again(uint64_t now) { at = now; }
    bool up(uint64_t now) const { return at && !of.empty() && now - at < kCardMs; }
};
inline std::string clockText(double seconds) {
    if (!(seconds >= 0.0) || seconds > 359999.0) return "";
    const int s = static_cast<int>(seconds);
    char b[24];
    s >= 3600 ? snprintf(b, sizeof b, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60) : snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
    return b;
}

}  // namespace vinco::radio
