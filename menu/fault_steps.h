// What may stand in a fault report besides numbers: the steps of the trail and the words of the situation (what the menu switches off by
// itself: fault_guard.h). The lists are closed, and this is the one place they stand in. No game and no file in here: tests/faultstest.cpp includes it alone.
// The format: server/test-reports/FORMAT.md. A step is noted with vhfault::step (fault_notes.h) and lies in the hook, so that a crash report
// can show it (hook/crash.cpp); the report itself is put together in fault_report.h.
//
// The rule: nothing in a step was typed by a player or comes from a mod of others. Rather one word too few.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fault_guard.h"
#include "mod_grants.h"  // kOwnMods: the ids of our own mods

namespace vhfault {

// ---- words ---------------------------------------------------------------------------------------------------------------------------------
inline constexpr size_t kWordMost = 40;
inline bool small(char c) { return c >= 'a' && c <= 'z'; }
inline bool digit(char c) { return c >= '0' && c <= '9'; }
inline bool isWord(std::string_view s) {  // form W of FORMAT.md
    return !s.empty() && s.size() <= kWordMost && small(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return small(c) || digit(c) || c == '-'; });
}
inline bool isHex(std::string_view s, size_t from, size_t to) {
    return s.size() >= from && s.size() <= to && std::all_of(s.begin(), s.end(), [](char c) { return digit(c) || (c >= 'a' && c <= 'f'); });
}
inline bool isOwnMod(std::string_view id) {
    return std::any_of(std::begin(vhmods::kOwnMods), std::end(vhmods::kOwnMods), [&](const char* own) { return id == own; });
}

// ---- the steps -------------------------------------------------------------------------------------------------------------------------------
// What stands behind the colon. MOD: one of ours. PAGE and STUDIO: of the two lists below. ROW: eight hex letters.
enum class Behind { nothing, mod, page, studio, row };
struct StepWord {
    const char* word;
    Behind behind = Behind::nothing;
    const char* says = "";  // for the player, in "Show what would be sent"
};
inline constexpr StepWord kStepWords[] = {
    {"menu-start", Behind::nothing, "the menu began"},
    {"launch-screen", Behind::nothing, "the launch screen came up"},
    {"launch-closed", Behind::nothing, "the launch screen went"},
    {"menu-open", Behind::nothing, "you opened the menu"},
    {"menu-closed", Behind::nothing, "you closed the menu"},
    {"page", Behind::page, "a page of the menu"},
    {"row", Behind::row, "a row of the menu was used"},
    {"row-own", Behind::nothing, "a row was used that shows a name of yours, or one of a mod: which one is not said"},
    {"mod-row", Behind::mod, "a row on the page of this mod was used"},
    {"mod-on", Behind::mod, "one of our mods went on"},
    {"mod-off", Behind::mod, "one of our mods went off"},
    {"mod-on-foreign", Behind::nothing, "a mod of somebody else went on: which one is not said"},
    {"mod-off-foreign", Behind::nothing, "a mod of somebody else went off: which one is not said"},
    {"mods-loaded", Behind::nothing, "the mods were loaded"},
    {"enter-car", Behind::nothing, "you got into a car"},
    {"enter-bike", Behind::nothing, "you got on a bike"},
    {"enter-boat", Behind::nothing, "you got into a boat"},
    {"enter-plane", Behind::nothing, "you got into a plane"},
    {"enter-heli", Behind::nothing, "you got into a helicopter"},
    {"enter-other", Behind::nothing, "you got into another vehicle"},
    {"leave-vehicle", Behind::nothing, "you got out"},
    {"mission-begin", Behind::nothing, "a mission began"},
    {"mission-end", Behind::nothing, "a mission ended"},
    {"load", Behind::nothing, "the game was loading"},
    {"film", Behind::nothing, "a scene of the game"},
    {"pause", Behind::nothing, "the game was paused"},
    {"play", Behind::nothing, "you were playing again"},
    {"death", Behind::nothing, "you died"},
    {"arrest", Behind::nothing, "you were arrested"},
    {"other-character", Behind::nothing, "the game changed between Jason and Lucia"},
    {"stars-up", Behind::nothing, "more stars"},
    {"stars-down", Behind::nothing, "fewer stars"},
    {"teleport", Behind::nothing, "the menu or a mod moved you"},
    {"made-vehicle", Behind::nothing, "the menu put a vehicle into the world"},
    {"made-person", Behind::nothing, "the menu put a person or an animal into the world"},
    {"made-object", Behind::nothing, "the menu put an object into the world"},
    {"model-change", Behind::nothing, "you took another body"},
    {"outfit-change", Behind::nothing, "the menu or a mod changed your clothes"},
    {"garage", Behind::nothing, "the menu worked on your garages"},
    {"game-save", Behind::nothing, "the game saved"},
    {"weather-set", Behind::nothing, "the menu changed the weather"},
    {"time-set", Behind::nothing, "the menu changed the time"},
    {"studio", Behind::studio, "a studio of the menu opened"},
    {"studio-closed", Behind::nothing, "the studio closed"},
    {"release-test", Behind::nothing, "the Release test began"},
    {"release-test-end", Behind::nothing, "the Release test ended"},
};
// The names of fault_guard.h, in its order.
inline constexpr const char* kGuards[] = {
    "menu-script",       // the menu's whole script ended with an error
    "left-behind",       // the menu before a reload still held, hid or protected something
    "character-height", "uniforms", "customize-weapon", "guards-stand", "throw-people", "training", "impact-effect", "wide-view", "weather", "rear-camera", "game-texts", "bank", "garage",
    "save-builder", "own-radio",
    "game-map",          // the game's own small map was still switched off by us from the last time
    "car-parts",         // parts did not come back on a car after a try
    "own-look",          // your own look could not be put back
    "foreign-plugin",    // the game ended right after a plugin for another loader had started
    "launch-screen", "map-names",
};
static_assert(std::size(kGuards) == static_cast<size_t>(Guard::count));
inline constexpr const char* kStudios[] = {"vehicle", "weapon", "character", "wardrobe", "inspector"};
// The tabs of the menu (redesign_layout.inc): pageWord() of their group and name. Every other page is "other".
inline constexpr const char* kPages[] = {
    "home", "other", "me-vitals", "me-moves", "me-wanted", "me-look", "me-view", "inventory-weapons", "inventory-workshop", "inventory-items-money", "vehicle-this-vehicle", "vehicle-handling",
    "vehicle-garage", "vehicle-workshop", "travel-go-to", "travel-places", "people-nearby", "people-crowd", "people-bodyguards", "world-time-weather", "world-city", "world-build", "world-story",
    "research-discovery", "research-libraries", "research-explorer", "research-signals", "research-known-gaps", "mods-library", "mods-built-in", "settings-menu", "settings-labs", "settings-system",
    "settings-about", "settings-release-test",
};
template <class List>
inline bool in(const List& list, std::string_view s) {
    return std::any_of(std::begin(list), std::end(list), [&](const char* one) { return s == one; });
}
// "INVENTORY", "Items & money" -> "inventory-items-money", or "other".
inline std::string pageWord(std::string_view group, std::string_view name) {
    std::string s;
    for (const char c : std::string(group) + " " + std::string(name)) {
        const char l = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        if (small(l) || digit(l)) s += l;
        else if (!s.empty() && s.back() != '-') s += '-';
    }
    return in(kPages, s) ? s : "other";
}
inline const StepWord* stepOf(std::string_view step) {  // null: no step of ours
    const size_t colon = step.find(':');
    const std::string_view word = step.substr(0, colon), more = colon == std::string_view::npos ? std::string_view() : step.substr(colon + 1);
    for (const StepWord& w : kStepWords) {
        if (word != w.word) continue;
        if ((colon == std::string_view::npos) != (w.behind == Behind::nothing)) return nullptr;
        const bool good = w.behind == Behind::nothing || (w.behind == Behind::mod && isOwnMod(more)) || (w.behind == Behind::page && in(kPages, more)) || (w.behind == Behind::studio && in(kStudios, more)) ||
                          (w.behind == Behind::row && isHex(more, 8, 8));
        return good ? &w : nullptr;
    }
    return nullptr;
}
inline bool isStep(std::string_view step) { return stepOf(step) != nullptr; }

// ---- a row that was used -----------------------------------------------------------------------------------------------------------------------
// FNV-1a, 32 bits, of the bytes of its English label. The reader of the reports finds the label again in lang/de.txt.
inline uint32_t fnv1a(std::string_view s) {
    uint32_t h = 2166136261u;
    for (const char c : s) h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
    return h;
}
// FIXED: the label is one the program was built with, at this very place. The menu knows that from the layout of its tabs, whose texts are all
// written in the source (redesign_layout.inc). A row that is not in there may be a car or a place with a name of the player's, a file, a mod.
inline std::string rowStep(std::string_view label, bool fixed) {
    if (!fixed || label.empty()) return "row-own";
    char s[16];
    snprintf(s, sizeof s, "row:%08x", fnv1a(label));
    return s;
}

// The rows the layout names: the page they lie on and their label there. Filled by the menu's script, read by the thread that shows a player what
// would be sent.
class FixedRows {
public:
    void add(int page, std::string label) {
        if (label.empty()) return;
        const std::lock_guard<std::mutex> hold(lock_);
        labels_[fnv1a(label)] = label;
        rows_.emplace(page, std::move(label));
    }
    // The label of the layout for a row that reads CAPTION, or "". A label that ends with a colon has a value of now behind it ("Bodyguards: 3"):
    // the answer is the part from the layout, never what stands behind it.
    std::string of(int page, std::string_view caption) const {
        const std::lock_guard<std::mutex> hold(lock_);
        if (rows_.count({page, std::string(caption)})) return std::string(caption);
        const size_t colon = caption.find(':');
        if (colon == std::string_view::npos) return {};
        std::string front(caption.substr(0, colon + 1));
        for (int i = 0; i < 2; ++i, front += ' ')
            if (rows_.count({page, front})) return front;
        return {};
    }
    std::string label(uint32_t number) const {
        const std::lock_guard<std::mutex> hold(lock_);
        const auto it = labels_.find(number);
        return it == labels_.end() ? std::string() : it->second;
    }
    size_t size() const {
        const std::lock_guard<std::mutex> hold(lock_);
        return rows_.size();
    }

private:
    mutable std::mutex lock_;
    std::set<std::pair<int, std::string>> rows_;
    std::map<uint32_t, std::string> labels_;
};

// Whether a step says nothing new: a value stepped through with the key held down, or a mod that makes twenty people one after the other. Thirty
// steps are soon full.
class SameStep {
public:
    bool again(const std::string& word, unsigned long long now) {
        const bool made = word.rfind("made-", 0) == 0;
        unsigned long long& at = made ? made_[word] : at_;
        const bool is = made ? at && now - at < 10000 : word == last_ && now - at < 2000;
        if (!is) at = now, last_ = made ? last_ : word;
        return is;
    }

private:
    std::string last_;
    unsigned long long at_ = 0;
    std::map<std::string, unsigned long long> made_;
};

// ---- how long before the fault ------------------------------------------------------------------------------------------------------------------
inline constexpr const char* kAgo[] = {"long", "5m", "30s", "5s"};  // the oldest first
inline const char* agoOf(unsigned long long ms) { return ms <= 5000 ? "5s" : ms <= 30000 ? "30s" : ms <= 300000 ? "5m" : "long"; }
inline constexpr size_t kTrailMost = 30;
struct Stepped {
    std::string step, ago;
};
// The lines of the hook, "  12.345 s  mod-on:taxi" or with "  (label)" behind it, the newest last. What is no step of ours is left out, and a
// step that would be younger than one behind it counts as old as that: two threads may have noted them.
inline std::vector<Stepped> trailOf(std::string_view text) {
    struct One { std::string step; unsigned long long ms; };
    std::vector<One> all;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string_view l = text.substr(at, end - at);
        at = end + 1;
        while (!l.empty() && l.front() == ' ') l.remove_prefix(1);
        const size_t dot = l.find('.'), unit = l.find(" s  ");
        if (dot == std::string_view::npos || unit != dot + 4 || !dot || dot > 9 || !std::all_of(l.begin(), l.begin() + static_cast<std::ptrdiff_t>(dot), digit) || !digit(l[dot + 1]) || !digit(l[dot + 2]) || !digit(l[dot + 3])) continue;
        const std::string_view rest = l.substr(unit + 4);
        const std::string word(rest.substr(0, std::min(rest.find(' '), rest.find('\r'))));
        if (!isStep(word)) continue;
        all.push_back({word, std::strtoull(std::string(l.substr(0, dot)).c_str(), nullptr, 10) * 1000 + std::strtoull(std::string(l.substr(dot + 1, 3)).c_str(), nullptr, 10)});
    }
    if (all.size() > kTrailMost) all.erase(all.begin(), all.end() - static_cast<std::ptrdiff_t>(kTrailMost));
    for (size_t i = all.size(); i-- > 1;) all[i - 1].ms = std::max(all[i - 1].ms, all[i].ms);
    std::vector<Stepped> out;
    for (const One& o : all) out.push_back({o.step, agoOf(o.ms)});
    return out;
}

// ---- how things stood ------------------------------------------------------------------------------------------------------------------------------
struct StateField {
    const char* name;
    std::vector<const char*> values;  // and "unknown"
};
enum StateIndex { ON, MISSION, SCREEN, DAY, WEATHER, STARS, FPS, MEMORY, MENU, kStates };
inline const std::vector<StateField>& stateFields() {
    static const std::vector<StateField> all = {{"on", {"foot", "car", "bike", "boat", "plane", "heli", "other"}},
                                                {"mission", {"yes", "no"}},
                                                {"screen", {"play", "load", "film", "pause"}},
                                                {"day", {"day", "night"}},
                                                {"weather", {"clear", "clouds", "rain", "storm", "fog", "other"}},
                                                {"stars", {"0", "1-2", "3+"}},
                                                {"fps", {"0-30", "30-60", "60+"}},
                                                {"memory", {"ok", "low"}},
                                                {"menu", {"open", "closed"}}};
    return all;
}
inline constexpr const char* kPlayed[] = {"0-5", "5-30", "30-120", "120+"};
inline constexpr const char* kForeign[] = {"0", "1-3", "4+"};
inline constexpr const char* kLayers[] = {"vodka", "cnf", "other"};
inline const char* playedOf(unsigned long long ms) { return ms < 5 * 60000ull ? "0-5" : ms < 30 * 60000ull ? "5-30" : ms < 120 * 60000ull ? "30-120" : "120+"; }
inline const char* foreignOf(size_t n) { return !n ? "0" : n <= 3 ? "1-3" : "4+"; }
inline const char* starsOf(int n) { return n < 0 || n > 6 ? "unknown" : !n ? "0" : n <= 2 ? "1-2" : "3+"; }
inline const char* fpsOf(float n) { return !(n > 0.f && n < 2000.f) ? "unknown" : n < 30.f ? "0-30" : n < 60.f ? "30-60" : "60+"; }

inline constexpr size_t kModsMost = 64;
struct Situation {
    std::string version, game = "unknown", layer = "other";
    std::string state[kStates] = {"unknown", "unknown", "unknown", "unknown", "unknown", "unknown", "unknown", "unknown", "unknown"};
    std::string played = "0-5", foreign = "0";
    std::vector<std::string> mods;  // ours that are on: sorted, each once

    bool operator==(const Situation& o) const {
        return version == o.version && game == o.game && layer == o.layer && std::equal(std::begin(state), std::end(state), std::begin(o.state)) && played == o.played && foreign == o.foreign && mods == o.mods;
    }
};
inline bool isVersion(std::string_view s) {  // as the server has it: "1.0.0-preview-alpha"
    size_t at = 0;
    for (int part = 0; part < 3; ++part) {
        const size_t from = at;
        while (at < s.size() && digit(s[at])) ++at;
        if (at == from || at - from > 5 || (part < 2 && (at >= s.size() || s[at++] != '.'))) return false;
    }
    return s.size() - at <= 30 && std::all_of(s.begin() + static_cast<std::ptrdiff_t>(at), s.end(), [](char c) { return small(c) || digit(c) || c == '.' || c == '-'; });
}
inline bool isGame(std::string_view s) {
    if (s == "unknown") return true;
    if (s.empty() || s.size() > 20 || !digit(s.front()) || !digit(s.back())) return false;
    for (size_t i = 0; i < s.size(); ++i)
        if (!digit(s[i]) && (s[i] != '.' || s[i - 1] == '.')) return false;
    return true;
}
inline std::vector<std::string> ownModsOf(std::vector<std::string> mods) {  // sorted, each once, only ours
    mods.erase(std::remove_if(mods.begin(), mods.end(), [](const std::string& m) { return !isOwnMod(m) || !isWord(m); }), mods.end());
    std::sort(mods.begin(), mods.end());
    mods.erase(std::unique(mods.begin(), mods.end()), mods.end());
    if (mods.size() > kModsMost) mods.resize(kModsMost);
    return mods;
}
inline bool fits(const Situation& s) {
    if (!isVersion(s.version) || !isGame(s.game) || !in(kLayers, s.layer) || !in(kPlayed, s.played) || !in(kForeign, s.foreign) || ownModsOf(s.mods) != s.mods) return false;
    for (int i = 0; i < kStates; ++i)
        if (s.state[i] != "unknown" && !in(stateFields()[static_cast<size_t>(i)].values, s.state[i])) return false;
    return true;
}
// One line, for the crash report and for reading it back: "version=1.0.1 game=1.0.2.1 layer=vodka on=car ... played=5-30 foreign=0 mods=pet,taxi".
inline std::string lineOf(const Situation& s) {
    std::string t = "version=" + s.version + " game=" + s.game + " layer=" + s.layer;
    for (int i = 0; i < kStates; ++i) t += std::string(" ") + stateFields()[static_cast<size_t>(i)].name + "=" + s.state[i];
    t += " played=" + s.played + " foreign=" + s.foreign + " mods=";
    for (size_t i = 0; i < s.mods.size(); ++i) t += (i ? "," : "") + s.mods[i];
    return t;
}
// False: something in it is not of the lists. Then nothing of it counts.
inline bool readSituation(std::string_view line, Situation& out) {
    Situation s;
    uint32_t seen = 0;
    for (size_t at = 0; at < line.size();) {
        const size_t end = std::min(line.find(' ', at), line.size());
        const std::string_view one = line.substr(at, end - at);
        at = end + 1;
        const size_t eq = one.find('=');
        if (eq == std::string_view::npos) return false;
        const std::string key(one.substr(0, eq)), value(one.substr(eq + 1));
        int which = -1;
        for (int i = 0; i < kStates; ++i)
            if (key == stateFields()[static_cast<size_t>(i)].name) which = i, s.state[i] = value;
        if (key == "version") which = kStates, s.version = value;
        else if (key == "game") which = kStates + 1, s.game = value;
        else if (key == "layer") which = kStates + 2, s.layer = value;
        else if (key == "played") which = kStates + 3, s.played = value;
        else if (key == "foreign") which = kStates + 4, s.foreign = value;
        else if (key == "mods") {
            which = kStates + 5;
            for (size_t a = 0; a < value.size();) {
                const size_t b = std::min(value.find(',', a), value.size());
                s.mods.push_back(value.substr(a, b - a)), a = b + 1;
            }
        }
        if (which < 0 || seen & 1u << which) return false;
        seen |= 1u << which;
    }
    if (seen != (1u << (kStates + 6)) - 1 || !fits(s)) return false;
    return out = std::move(s), true;
}

}  // namespace vhfault
