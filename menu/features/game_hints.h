// The hints with a key that the game itself shows ("F Binoculars"): which ones stand on the screen now, and what they say. Memory is only read;
// what is hidden goes through a native of the game.
// Where it stands was read in the program and seen in the running game on 2026-12-27 (mod-planung/spielwissen/spielhinweise.md). The number we took before, +15Ch of
// the same manager, was 0 while hints stood there, so with the HUD hidden they never came back.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace vinco::gamehints {

constexpr uint32_t kManager = 0x9E25800, kKind = 0x619FA10;   // a pointer to the manager; what every hint begins with
constexpr uint32_t kActions = 0xA9B3E18;                      // a pointer to the player's actions: count +ACh, one pointer each from +B0h, name +24h, hint through +610h
constexpr int kMost = 64;

struct Hint {
    uint32_t key = 0;      // the game's number of the control
    std::string text;      // as the game has it, in the player's language
    bool able = true;      // false: it stands there with a grey key ("Cigarettes (full)"), the game does not take the key now
};

// "~BLIP_STYLE_PSI_HEALTH~  Bench press": signs and colours stand between two ~. Without them, and without the spaces round it.
inline std::string plain(std::string_view from) {
    std::string out;
    bool sign = false;
    for (std::size_t i = 0; i < from.size(); ++i) {
        const char c = from[i];
        if (c == '~') { sign = !sign && from.find('~', i + 1) != std::string_view::npos; continue; }
        if (sign) continue;
        if (c == '\xC2' && i + 1 < from.size() && from[i + 1] == '\xA0') { out += ' ', ++i; continue; }  // a space that does not break
        if (static_cast<unsigned char>(c) >= 32) out += c;
    }
    const auto a = out.find_first_not_of(' '), b = out.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : out.substr(a, b - a + 1);
}

inline bool good(uint64_t p) { return p > 0x10000 && p < 0x7FFFFFFFFFFFull && !(p & 7); }

// `get(address, value)` reads and says whether it could, `base` is where the game's program lies. The game writes meanwhile, so everything is
// looked at twice or has to look right: what is torn is left out for this frame.
template <class Get>
bool readText(uint64_t hint, Get&& get, std::string& out) {
    struct Text { char byte[16]; } text{}, again{};  // sixteen bytes that hold a short text themselves, else where it is and how long
    out.clear();
    if (!get(hint + 0xB50, text)) return false;
    const auto last = static_cast<uint8_t>(text.byte[15]);
    std::string is;
    if (last & 0x80) {
        is.assign(text.byte, std::min<std::size_t>(last & 0x7F, 15));
    } else {
        uint64_t from = 0;
        uint16_t length = 0;
        std::memcpy(&from, text.byte, 8), std::memcpy(&length, text.byte + 8, 2);
        if (!length || length > 400 || from <= 0x10000 || from >= 0x7FFFFFFFFFFFull) return false;
        for (uint16_t k = 0; k < length; ++k) {
            char c = 0;
            if (!get(from + k, c) || !c) return false;
            is += c;
        }
        if (!get(hint + 0xB50, again) || std::memcmp(&text, &again, 16)) return false;
    }
    out = plain(is);
    return !out.empty();  // most have none: the game listens for a key and shows nothing
}
template <class Get>
bool isHint(uint64_t base, uint64_t hint, Get&& get) {
    uint64_t kind = 0;
    return good(hint) && get(hint, kind) && kind == base + kKind;
}
template <class Get>
bool seen(uint64_t hint, Get&& get, bool& able) {  // visible, and no reason against it. The game keeps "switched on" apart from that: off is the grey key
    uint8_t on = 0, visible = 0;
    uint32_t why = 1;
    if (!get(hint + 0xC0, on) || !get(hint + 0x124, visible) || !(visible & 1) || !get(hint + 0xBD8, why) || why) return false;
    return able = (on & 1) != 0, true;
}
template <class Get>
bool stands(uint64_t hint, Get&& get) {  // and the key does something
    bool able = false;
    return seen(hint, get, able) && able;
}

// Everything that stands on the screen now. False: not readable, that is not "none". `grey`: also those whose key does nothing now (able = false).
template <class Get>
bool shown(uint64_t base, Get&& get, std::vector<Hint>& out, bool grey = false) {
    out.clear();
    uint64_t manager = 0, list = 0;
    uint16_t count = 0;
    if (!get(base + kManager, manager) || !good(manager) || !get(manager + 0x118, list) || !get(manager + 0x120, count) || count > kMost) return false;
    if (!count) return true;
    if (!good(list)) return false;
    for (int i = 0; i < count; ++i) {
        uint64_t hint = 0;
        uint32_t keys = 0;
        Hint h;
        if (!get(list + 8ull * i, hint) || !isHint(base, hint, get) || !seen(hint, get, h.able) || (!h.able && !grey) || !readText(hint, get, h.text)) continue;
        if (get(hint + 0x40, keys) && keys && keys <= 4) get(hint + 0x30, h.key);
        out.push_back(std::move(h));
    }
    return true;
}

// One of the player's own actions, by the number of its name: is it offered now, does its hint stand, what does it say.
struct Action {
    bool there = false;   // it has a hint, seen or not
    bool stands = false;  // and the hint stands on the screen
    uint32_t why = 0;     // the game's reason against it
    std::string text;
    bool grey = false;    // it stands there, but its key does nothing now: "(full)"
};
template <class Get>
bool action(uint64_t base, uint32_t name, Get&& get, Action& out) {
    out = {};
    uint64_t manager = 0;
    uint32_t count = 0;
    if (!get(base + kActions, manager) || !good(manager) || !get(manager + 0xAC, count) || count > 200) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint64_t is = 0, link = 0, hint = 0;
        uint32_t called = 0;
        if (!get(manager + 0xB0 + 8ull * i, is) || !good(is) || !get(is + 0x24, called) || called != name) continue;
        if (!get(is + 0x610, link) || !good(link) || !get(link, hint) || !isHint(base, hint, get)) continue;
        Action a;
        if (!readText(hint, get, a.text) || !get(hint + 0xBD8, a.why)) continue;
        bool able = false;
        const bool up = seen(hint, get, able);
        a.there = true, a.stands = up && able, a.grey = up && !able;
        if (!out.there || a.stands || (a.grey && !out.grey)) out = std::move(a);
        if (out.stands) break;
    }
    return true;
}

// Every action of the player whose hint stands on the screen, by the number of its name: that number is what the game's own switch hides
// (_MODIFY_PLAYER_UI_PROMPT). A hint of shown() that is not among them comes from a script. False: not readable.
struct Offer {
    uint32_t kind = 0;
    bool able = false;  // false: a grey key
    std::string text;
};
template <class Get>
bool offers(uint64_t base, Get&& get, std::vector<Offer>& out) {
    out.clear();
    uint64_t manager = 0;
    uint32_t count = 0;
    if (!get(base + kActions, manager) || !good(manager) || !get(manager + 0xAC, count) || count > 200) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint64_t is = 0, link = 0, hint = 0;
        Offer o;
        if (!get(manager + 0xB0 + 8ull * i, is) || !good(is) || !get(is + 0x24, o.kind) || !get(is + 0x610, link) || !good(link) || !get(link, hint) || !isHint(base, hint, get)) continue;
        if (seen(hint, get, o.able) && readText(hint, get, o.text)) out.push_back(std::move(o));
    }
    return true;
}

// You stand still: neither walked nor turned, nor the camera, for a moment. Slow drifting counts as moving once it has come far enough.
class Standing {
public:
    bool tick(uint64_t now, float x, float y, float z, float body, float camera) {  // degrees
        const float dx = x - x_, dy = y - y_, dz = z - z_;
        if (!since_ || dx * dx + dy * dy + dz * dz > 0.25f * 0.25f || apart(body, body_) > 20.f || apart(camera, camera_) > 25.f) x_ = x, y_ = y, z_ = z, body_ = body, camera_ = camera, since_ = now;
        return now - since_ >= 400;
    }
    void forget() { since_ = 0; }

private:
    static float apart(float a, float b) { return std::fabs(std::remainder(a - b, 360.f)); }
    float x_ = 0.f, y_ = 0.f, z_ = 0.f, body_ = 0.f, camera_ = 0.f;
    uint64_t since_ = 0;
};

// The game's hint in our look. Ours comes first and the game's goes only when ours was drawn; whatever ends it, the game has its own back.
// Seen on 2026-12-28 at 13:02: once it is hidden, the game has no hint at all from the next tick on, and has it again a tick after the switch is back.
// So while ours stands nobody says whether the thing still lies there. What we know is that nothing changed: you stand where you stood, look where
// you looked and pressed nothing. That is enough for a few seconds; each step, turn or press gives the game its hint back.
class TakeOver {
public:
    enum Left { NOT, KEY };  // left to the game for good: KEY, its key did nothing while its hint was hidden
    static constexpr uint64_t kMostHeld = 6000, kKeyTime = 1200, kKeyStart = 300;
    // `drawn`: ours was on the screen in the last frame. `still`: Standing. `key`: the hint's key is down. `hide(on)` is the game's own switch.
    // Returns the text to show, empty: nothing.
    template <class Hide>
    std::string tick(uint64_t now, bool allowed, const Action& a, bool drawn, bool still, bool key, Hide&& hide) {
        if (!still) rests_ = false;
        if (held_) {
            if (drawn) drawnAt_ = now;
            const bool over = now - since_ >= kMostHeld;
            if (allowed && still && !key && !over && !a.grey && now - drawnAt_ < 150) {
                if (a.there) text_ = a.text;
                return text_;
            }
            held_ = false, hide(false);
            rests_ = over;  // the same place again only after a step
            if (key) pressed_ = now, stood_ = true;
            return {};
        }
        if (pressed_) {  // did the key do its work? Then the hint goes, is another one or turns grey
            if (!allowed) pressed_ = 0;
            else {
                if (now - pressed_ >= kKeyStart && (!a.stands || a.text != text_)) stood_ = false;
                if (now - pressed_ < kKeyTime) return {};
                pressed_ = 0;
                if (stood_) left_ = KEY;
            }
        }
        if (!allowed || !still || key || rests_ || left_ != NOT || !a.stands) return {};
        if (drawn) held_ = true, since_ = drawnAt_ = now, hide(true);
        return text_ = a.text;
    }
    template <class Hide> void end(Hide&& hide) { if (held_) held_ = false, hide(false); pressed_ = 0; }
    bool held() const { return held_; }
    bool rests() const { return rests_; }
    Left left() const { return left_; }

private:
    bool held_ = false, rests_ = false, stood_ = false;
    Left left_ = NOT;
    uint64_t since_ = 0, drawnAt_ = 0, pressed_ = 0;
    std::string text_;
};

}  // namespace vinco::gamehints
