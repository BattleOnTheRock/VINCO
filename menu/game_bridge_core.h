// What menu/game_bridge.inc knows about the game's own menu, without the game: where its settings lie in memory, what they are
// called, the switch of the idle camera, the list of saves, and the names of keys in the layer's key file. Build 1.0.2.1 only;
// every address is checked against what the code there says before anything is read as a value or written.
// Found by reading the game file (2026-12-22). Who described the table of the saves first stands in CREDITS.md.
// Read(address, &value) -> bool and Write(address, value) -> bool have to survive a bad address. Tested by tests/bridgetest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <istream>
#include <string>
#include <vector>

#include "game/first_bytes.h"
#include "game_bridge.h"
#include "key_words.h"
#include "text_core.h"

namespace vhbridge {
template <class Read> bool same(uint64_t at, const uint8_t* want, size_t n, Read rd) {
    for (size_t i = 0; i < n; ++i) {
        uint8_t b = 0;
        if (!rd(at + i, b) || b != want[i]) return false;
    }
    return true;
}
template <class Read> bool proven(uint64_t image, uint32_t rva, Read rd) {  // the routine is where the table has it
    constexpr size_t kCount = vinco::image::kFirstBytes;
    const vinco::image::Row* const row = vinco::image::rowOf(rva);
    uint8_t now[kCount];
    for (size_t i = 0; i < kCount; ++i)
        if (!rd(image + rva + i, now[i])) return false;
    return row && vinco::image::fits(row->build[0].first, now);
}
template <class Read> bool pointer(uint64_t at, uint64_t& out, Read rd) {
    return rd(at, out) && out >= 0x10000 && out < 0x7FFFFFFF0000ull && (out & 7) == 0;
}

// ---- The idle camera ----------------------------------------------------------------------------------------------------
// The update of the gameplay cameras (+0x0420DE10) clears "the player is idle" (+0xA90) each frame, then asks one byte of the
// game's tunables whether it may be set at all. That byte is read nowhere else, so 0 in it holds off the idle camera and
// nothing but it; one that already runs ends with the next frame.
constexpr uint32_t kIdleCode = 0x0420DE10, kIdleAsk = 0x0420DE3C, kIdleMay = 0x0A9451A5, kDirector = 0x099FECE8;
static_assert(vinco::image::rowOf(kIdleCode), "the update of the cameras has no row in game/first_bytes.h");
template <class Read> bool idleKnown(uint64_t image, Read rd) {  // the code is the code we read, and it asks this very byte
    static const uint8_t kCmp[] = {0x80, 0x3D}, kOne[] = {0x01, 0x0F, 0x85};
    int32_t to = 0;
    return proven(image, kIdleCode, rd) && same(image + kIdleAsk, kCmp, 2, rd) && rd(image + kIdleAsk + 2, to) &&
           same(image + kIdleAsk + 6, kOne, 3, rd) && image + kIdleAsk + 7 + static_cast<int64_t>(to) == image + kIdleMay;
}
struct Idle {
    int state = -1;     // 1 the game may start it, 0 held off, -1 not possible here
    bool ours = false;  // the 0 in the byte is our own
    int writes = 0;
    // Once a frame: HOLD is what the row says. The byte is looked at each time, since the game may load its tunables again.
    template <class Read, class Write> void step(uint64_t image, bool hold, Read rd, Write wr) {
        uint8_t v = 0xFF;
        if (!rd(image + kIdleMay, v) || v > 1) { state = -1; return; }
        if (hold && v == 1) {
            if (wr(image + kIdleMay, uint8_t(0)) && rd(image + kIdleMay, v) && v == 0) ours = true, ++writes;
        } else if (!hold && ours) {
            if (v == 1 || (wr(image + kIdleMay, uint8_t(1)) && rd(image + kIdleMay, v) && v == 1)) ours = false, ++writes;
        }
        state = v;
    }
};
struct IdleClock { uint32_t counted = 0, onFoot = 0; bool idle = false, was = false; };  // the game's own count of milliseconds without a key, and its limit
template <class Read> bool idleClock(uint64_t image, IdleClock& out, Read rd) {
    uint64_t d = 0, meta = 0;
    uint8_t a = 0, b = 0;
    if (!pointer(image + kDirector, d, rd) || !rd(d + 0xA7C, out.counted) || !rd(d + 0xA90, a) || !rd(d + 0xA91, b)) return false;
    if (!pointer(d + 0x270, meta, rd) || !rd(meta + 0x204, out.onFoot)) out.onFoot = 0;
    return out.idle = a != 0, out.was = b != 0, true;
}

// ---- The settings ---------------------------------------------------------------------------------------------------------
// [image+0xAAD3CE0] the manager -> [+8] the provider, which holds the settings as one block at +0x848 (in use) and once more at
// +0x1D30 (as last saved). The game's settings page writes into the first and, when it is left, sets two bytes: with the next
// update the provider tells everybody what changed, copies the block and saves the file. We do exactly the same.
constexpr uint32_t kManager = 0x0AAD3CE0, kManagerVt = 0x06195790, kProviderVt = 0x06194CC0, kGetFn = 0x05073A10, kDirtyFn = 0x02242910;
constexpr uint32_t kUsed = 0x848, kSaved = 0x1D30, kPhase = 0x840, kBusyBits = 0x844, kBusy = 0x2488, kDirty = 0x2489;
static_assert(vinco::image::rowOf(kGetFn) && vinco::image::rowOf(kDirtyFn), "a routine of the settings has no row in game/first_bytes.h");

enum Type { BYTE1, WORD4 };  // a yes or no in one byte; a number of four
struct Def {
    uint32_t key;             // the name in the game's file
    uint32_t in, under;       // the groups it lies in there; under 0: directly in the first
    uint16_t at;              // in the block
    Type type;
    int group, kind;          // game_bridge.h
    uint32_t low, top;        // the values the game's own page offers; below low: "none", which it never shows
    uint32_t usual;           // the game's default
    const char* name; const char* help;
    std::vector<const char*> choices;
};
constexpr uint32_t kFileRoot = 0x8c1c3948, kInCamera = 0x25584db6, kInControls = 0x23683a0d, kInDisplay = 0x17d82a47, kInGeneral = 0x6b34fe60;
constexpr uint32_t kUnderFov = 0xe76cda01, kUnderAim = 0xa5341017, kUnderShake = 0x65b0928e, kUnderHud = 0x944fa9d9, kUnderNav = 0xb8462278;
constexpr uint32_t kSubtitles = 0xc89952df, kTips = 0x0459f938;
// Only what the game's own names, value names and code say without a doubt. About 170 more settings are in the block; what
// they do is not certain, so they are not here.
inline const std::vector<Def>& defs() {
    using namespace vhgame;
    static const std::vector<Def> all = {
        {0xb7ab4813, kInGeneral, 0, 0x414, WORD4, GENERAL, CHOICE, 1, 2, 2, "Distance and speed", "Kilometres or miles in the game's own display.", {"Metric", "Imperial"}},
        {0x9c0e774c, kInGeneral, 0, 0x418, WORD4, GENERAL, CHOICE, 1, 2, 2, "Weight", "Kilograms or pounds in the game's own texts.", {"Metric", "Imperial"}},
        {0xd649ef0f, kInGeneral, 0, 0x41C, WORD4, GENERAL, CHOICE, 1, 2, 2, "Temperature", "Celsius or Fahrenheit in the game's own texts.", {"Metric", "Imperial"}},
        {0xe608de7b, kInGeneral, 0, 0x420, WORD4, GENERAL, CHOICE, 1, 2, 1, "Clock", "How the game writes the time.", {"12 hours", "24 hours"}},
        {0x3c65ddf2, kInDisplay, kUnderHud, 0x388, WORD4, HUD, CHOICE, 0, 3, 0, "Crosshair", "The game's own crosshair.", {"Full", "Simple", "Dot", "Off"}},
        {0x125b4637, kInDisplay, kUnderHud, 0x36D, BYTE1, HUD, TOGGLE, 0, 1, 1, "Ammunition", "The rounds of your weapon on the game's display.", {}},
        {0xab1347a3, kInDisplay, kUnderHud, 0x376, BYTE1, HUD, TOGGLE, 0, 1, 1, "Relationship", "The game's display of the relationship between Jason and Lucia.", {}},
        {0x1abb5826, kInDisplay, kUnderHud, 0x379, BYTE1, HUD, TOGGLE, 0, 1, 1, "Objectives", "What to do next, as a line of text.", {}},
        {0x74aecfec, kInDisplay, kUnderHud, 0x377, BYTE1, HUD, TOGGLE, 0, 1, 1, "Help texts", "The game's boxes that explain a control.", {}},
        {kTips, kInDisplay, kUnderHud, 0x378, BYTE1, HUD, TOGGLE, 0, 1, 1, "Tips", "The game's tips while you play.", {}},
        {0x75953d64, kInDisplay, kUnderNav, 0x330, WORD4, NAVIGATION, CHOICE, 0, 2, 1, "Small map", "The game's map in the corner.", {"On", "Minimal", "Off"}},
        {0x525fbf2c, kInDisplay, kUnderNav, 0x33C, WORD4, NAVIGATION, CHOICE, 0, 1, 1, "Small map: size", "How large the map in the corner is.", {"Small", "Standard"}},
        {0xf1a2e99b, kInDisplay, kUnderNav, 0x338, BYTE1, NAVIGATION, TOGGLE, 0, 1, 1, "GPS", "The game's GPS, the way to your destination.", {}},
        {0x7db4a7fa, kInDisplay, kUnderNav, 0x344, BYTE1, NAVIGATION, TOGGLE, 0, 1, 1, "Altimeter", "The game's height meter.", {}},
        {kSubtitles, kInDisplay, kUnderHud, 0x360, WORD4, SUBTITLES, TOGGLE, 0, 4, 0, "Subtitles", "What people say as text. On brings back the kind you had before.", {}},
        {0x6a510681, kInCamera, kUnderFov, 0x0F0, WORD4, CAMERA, SLIDER, 0, 20, 13, "Field of view", "The game's own setting, 0 to 20, on foot.", {}},
        {0x9c7d4584, kInCamera, kUnderFov, 0x0F4, WORD4, CAMERA, SLIDER, 0, 20, 10, "Field of view: vehicles", "The game's own setting, 0 to 20, at the wheel.", {}},
        {0x18a3fb95, kInControls, kUnderAim, 0x248, WORD4, CONTROLS, CHOICE, 0, 2, 1, "Aiming", "How much the game helps you aim.", {"Full help", "Some help", "Free aim"}},
        {0x3301e662, kInControls, kUnderShake, 0x230, WORD4, CONTROLS, SLIDER, 0, 10, 10, "Vibration", "How strongly the controller shakes, 0 to 10.", {}},
    };
    return all;
}
inline const Def* defOf(uint32_t key) {
    for (const Def& d : defs()) if (d.key == key) return &d;
    return nullptr;
}
template <class Read> bool raw(uint64_t block, const Def& d, uint32_t& out, Read rd) {
    if (d.type == WORD4) return rd(block + d.at, out);
    uint8_t b = 0;
    return rd(block + d.at, b) && (out = b, true);
}
// The provider, 0 when this is not what we read in the game file. *why says what differs.
template <class Read> uint64_t provider(uint64_t image, Read rd, const char** why) {
    const char* none = nullptr;
    const char*& w = why ? *why : none;
    uint64_t mgr = 0, p = 0, vt = 0, fn = 0;
    if (!proven(image, kGetFn, rd) || !proven(image, kDirtyFn, rd)) return w = "the game's code differs (another mod or another build)", 0;
    if (!pointer(image + kManager, mgr, rd)) return w = "the game has no settings yet", 0;
    if (!rd(mgr, vt) || vt != image + kManagerVt || !pointer(mgr + 8, p, rd)) return w = "the game's settings are not where they belong", 0;
    if (!rd(p, vt) || vt != image + kProviderVt) return w = "the game keeps its settings in another way", 0;
    if (!rd(vt + 0x48, fn) || fn != image + kGetFn || !rd(vt + 0x70, fn) || fn != image + kDirtyFn) return w = "the game keeps its settings in another way", 0;
    for (const Def& d : defs()) {  // one value out of its range, and the block is not what we take it for
        uint32_t v = 0;
        if (!raw(p + kUsed, d, v, rd) || v > d.top) return w = "a value of the game's settings makes no sense", 0;
    }
    return p;
}
// May they be changed now? The same three questions the game asks before its own page does it.
template <class Read> bool free(uint64_t p, Read rd) {
    uint32_t phase = 0;
    uint8_t bits = 0xFF, busy = 0xFF;
    return rd(p + kPhase, phase) && rd(p + kBusyBits, bits) && rd(p + kBusy, busy) && phase > 1 && (bits & 3) == 0 && busy == 0;
}
// How many of the known ones differ from what was last saved.
template <class Read> int unsaved(uint64_t p, Read rd) {
    int n = 0;
    for (const Def& d : defs()) {
        uint32_t a = 0, b = 0;
        n += raw(p + kUsed, d, a, rd) && raw(p + kSaved, d, b, rd) && a != b;
    }
    return n;
}
// The value as the rows show it, from 0, and back. Subtitles: the game has several kinds of "on", the row has one.
inline double shown(const Def& d, uint32_t v) { return d.key == kSubtitles ? (v ? 1.0 : 0.0) : static_cast<double>(v) - static_cast<double>(d.low); }  // below 0: "none"
inline bool rawFor(const Def& d, double value, uint32_t lastOn, uint32_t& out) {
    const double top = d.key == kSubtitles ? 1.0 : static_cast<double>(d.top - d.low);
    if (!(value >= 0.0) || value > top + 0.49) return false;  // also refuses what is no number
    out = static_cast<uint32_t>(value + 0.5) + d.low;
    if (d.key == kSubtitles && out) out = lastOn >= 1 && lastOn <= d.top ? lastOn : 2;  // 2: the last one of the game's own page, the full kind
    return true;
}
template <class Read, class Write> bool put(uint64_t p, const Def& d, uint32_t v, Read rd, Write wr) {
    uint32_t back = ~v;
    const bool ok = d.type == BYTE1 ? wr(p + kUsed + d.at, static_cast<uint8_t>(v)) : wr(p + kUsed + d.at, v);
    return ok && raw(p + kUsed, d, back, rd) && back == v;
}
// When the game is told. A moment after the last change, so ten steps of a slider are one save, and not at all when the value
// is back where it was.
struct Teller {
    uint64_t changed = 0;
    bool hold = false;  // the release test changes and puts back, and nothing of it may be saved
    static constexpr uint64_t kAfter = 700, kGiveUp = 30000;
    enum Said { NOTHING, TOLD, SAME, LATER };
    template <class Read, class Write> Said step(uint64_t p, uint64_t now, Read rd, Write wr) {
        if (!changed || hold || now - changed < kAfter) return NOTHING;
        if (!unsaved(p, rd)) return changed = 0, SAME;
        if (!free(p, rd)) return now - changed > kGiveUp ? (changed = 0, LATER) : NOTHING;
        const bool ok = wr(p + kDirty, uint8_t(1)) && wr(p + kDirty + 1, uint8_t(1));
        changed = 0;
        return ok ? TOLD : LATER;
    }
};

// The game's tips held off by our row (2026-12-28). The setting "Tips" is what the game's scripts ask before they show one: a native of theirs answers
// with this byte and nothing else. It is 0 while the row holds it and has its own value again as soon as it does not. The game is not told, so it
// saves nothing of it. Should it save its settings for a reason of its own meanwhile, ours would be in the file: `stained` says so, and
// whoever holds it hands the right value in with the next change (Teller).
struct TipsOff {
    bool ours = false;      // it was on, and we hold it off
    int writes = 0;
    template <class Read, class Write> void step(uint64_t p, bool hold, Read rd, Write wr) {
        const Def& d = *defOf(kTips);
        uint32_t v = 0;
        if (!raw(p + kUsed, d, v, rd)) return;
        if (hold && v == 1) {
            if (put(p, d, 0, rd, wr)) ours = true, ++writes;
        } else if (!hold && ours) {
            if (v == 1 || put(p, d, 1, rd, wr)) ours = false, ++writes;
        }
    }
    template <class Read> bool stained(uint64_t p, Read rd) const {
        uint32_t v = 1;
        return ours && raw(p + kSaved, *defOf(kTips), v, rd) && v == 0;
    }
};
// Nobody has asked the game to save, and it does not do so now: only then is a value held that must not get into its file.
template <class Read> bool calm(uint64_t p, Read rd) {
    uint8_t a = 1, b = 1;
    return free(p, rd) && rd(p + kDirty, a) && rd(p + kDirty + 1, b) && !a && !b;
}

// ---- The settings file, for comparing only -------------------------------------------------------------------------------------
// It is text from "{" on: groups in braces, names as "$0x<hash>": numbers, true and false. Finds one value; false: not in there.
inline bool inFile(const std::string& text, const Def& d, double& out) {
    std::vector<uint32_t> want = {kFileRoot, d.in}, path;
    if (d.under) want.push_back(d.under);
    want.push_back(d.key);
    uint32_t name = 0;
    bool named = false;
    for (size_t i = text.find('{'); i != std::string::npos && i < text.size(); ++i) {
        const char c = text[i];
        if (c == '{') {
            path.push_back(named ? name : 0), named = false;
        } else if (c == '}') {
            if (path.empty()) return false;
            path.pop_back(), named = false;
            if (path.empty()) return false;
        } else if (c == ',') {
            named = false;
        } else if (c == '"') {
            const size_t end = text.find('"', i + 1);
            if (end == std::string::npos) return false;
            const std::string s = text.substr(i + 1, end - i - 1);
            if (!named) name = s.rfind("$0x", 0) == 0 ? static_cast<uint32_t>(std::strtoul(s.c_str() + 3, nullptr, 16)) : 0, named = true;
            i = end;
        } else if (c == ':' && named && name == d.key && path.size() == want.size()) {  // path[0] is the text itself
            bool right = true;
            for (size_t k = 1; k < path.size(); ++k) right = right && path[k] == want[k - 1];
            if (!right) continue;
            size_t v = i + 1;
            while (v < text.size() && (text[v] == ' ' || text[v] == '\n' || text[v] == '\r' || text[v] == '\t')) ++v;
            if (text.compare(v, 4, "true") == 0) return out = 1, true;
            if (text.compare(v, 5, "false") == 0) return out = 0, true;
            char* end = nullptr;
            out = std::strtod(text.c_str() + v, &end);
            return end != text.c_str() + v;
        }
    }
    return false;
}

// ---- The saves, as the game lists them --------------------------------------------------------------------------------------------
// 16 records of 0x138 bytes at image+0x78B4AD0: +0 when (seconds since 1970), +8 the title (64 characters of two bytes), +0x108 the
// container, "SARC0000" to "SARC0014" by hand and "SARC0015" by itself; an empty name: nothing there. Newest first, as the game does.
constexpr uint32_t kSaves = 0x078B4AD0;
constexpr int kSaveCount = 16, kAutosave = 15;
inline void utf8(std::string& s, uint32_t c) { textcore::appendLetter(s, c); }
struct Save { vhgame::Slot slot; int64_t at = 0; };
template <class Read> bool saves(uint64_t image, Read rd, std::vector<Save>& out) {  // false: this is not the list
    for (int i = 0; i < kSaveCount; ++i) {
        const uint64_t rec = image + kSaves + static_cast<uint64_t>(i) * 0x138;
        char box[9] = {};
        for (int k = 0; k < 8; ++k) if (!rd(rec + 0x108 + static_cast<uint64_t>(k), reinterpret_cast<uint8_t&>(box[k]))) return false;
        if (!box[0]) continue;
        char want[9] = {'S', 'A', 'R', 'C', '0', '0', static_cast<char>('0' + i / 10), static_cast<char>('0' + i % 10), 0};
        if (std::memcmp(box, want, 8) != 0) return false;
        Save s;
        uint64_t at = 0;
        if (!rd(rec, at)) return false;
        s.at = at > 946684800ull && at < 7258118400ull ? static_cast<int64_t>(at) : 0;  // 2000 to 2200, or no date
        for (uint64_t k = 0; k < 64; ++k) {
            uint16_t c = 0, low = 0;
            if (!rd(rec + 8 + k * 2, c)) return false;
            if (!c) break;
            if (c >= 0xD800 && c < 0xDC00) {  // the first half of a character outside the first plane
                if (k + 1 >= 64 || !rd(rec + 10 + k * 2, low) || low < 0xDC00 || low > 0xDFFF) { s.slot.name += '?'; continue; }
                ++k, utf8(s.slot.name, 0x10000u + ((static_cast<uint32_t>(c) - 0xD800u) << 10) + (static_cast<uint32_t>(low) - 0xDC00u));
            } else utf8(s.slot.name, c < 0x20 || (c >= 0xDC00 && c <= 0xDFFF) ? '?' : c);
        }
        s.slot.id = i, s.slot.automatic = i == kAutosave, s.slot.detail = box;
        if (s.slot.name.empty()) s.slot.name = i == kAutosave ? "Autosave" : "Save " + std::to_string(i + 1);
        out.push_back(std::move(s));
    }
    std::stable_sort(out.begin(), out.end(), [](const Save& a, const Save& b) { return a.at > b.at; });
    return true;
}

// ---- Keys, as the layer's key file names them ("View = M, Tab") -------------------------------------------------------------------------
// The first of NAMES that is in the file with a key we know; Esc before others on the same line, since it never types anything.
inline int keyFor(std::istream& in, const std::vector<const char*>& names) {
    size_t best = names.size();
    int key = 0;
    std::string text;
    for (vhkeywords::Line line; std::getline(in, text);) {
        if (!vhkeywords::lineOf(text, line)) continue;
        for (size_t i = 0; i < best; ++i) {
            if (line.action != names[i]) continue;
            const auto keys = vhkeywords::keysOf(line.keys, vhkeywords::KEYS_ONLY);  // the key is pressed by us: no mouse
            if (keys.empty()) continue;
            best = i, key = keys.front().code;
            for (const vhkeywords::Named& k : keys) if (k.code == 0x1B) key = k.code;
        }
    }
    return key;
}
}  // namespace vhbridge
