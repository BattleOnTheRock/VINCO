// The interface the setup assistant put together, as it stands in VINCO_Launch.ini (2026-12-24). No game, no Windows, no file access:
// both sides use this file, the launch screen to write it and the menu to take it over once. tests/interfacefiletest.cpp includes it
// with menu/widget_layout.h alone.
//
//   hud_set=standard            standard, help, game, all (vhlayout::kSets) or own
//   hud_parts=status wanted     the keys of vhlayout::kParts that are on, between spaces. Always written whole: a key that is
//                               not named is off. Keys this version does not know are passed over.
//   hud_places=compass:mid,0.0100 money:0.8800,0.0210
//                               only the displays the player moved by hand: key:x,y in parts of the screen (its upper left
//                               corner), or key:mid,y for one that is centred whatever its width. Every display that is not
//                               named stands where vhlayout::arrange puts it, with the sizes the menu has for it.
//   hud_bundle=gamehud route-arrows
//                               the parts of the bundle better-life the chosen displays cannot do without (Part::must). The
//                               bundle itself is switched on in VINCO_LuaMods.ini by the assistant; these parts are for whoever
//                               takes the interface over to switch on in it.
//   hud_kept=1                  the pages began with the interface that was there: what is as chosen already is not touched
//   hud_apply=3                 counts up each time the assistant saves an interface
//   hud_applied=3               written by the menu when it has taken that one over. Unequal: take it over once.
// A file without hud_set (older, or "Just the menu") leaves the interface alone: known is false, nothing is pending.
#pragma once
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "widget_layout.h"

namespace vhiface {
using Ini = std::map<std::string, std::string>;
using Moved = std::array<bool, vhlayout::kCount>;
struct Interface {
    bool known = false;               // the file says something about the interface
    int set = vhlayout::STANDARD;     // a vhlayout::Set
    vhlayout::Choice choice = vhlayout::choiceOf(vhlayout::STANDARD);
    vhlayout::Spots spots{};          // only where moved is true
    Moved moved{};
    std::string bundle;               // as hud_bundle, without spaces around
    bool kept = false;                // it was put together from the interface that was there, not from a proposal
    int apply = 0, applied = 0;
};
inline bool pending(const Interface& i) { return i.known && i.apply != i.applied; }

// The interface that is there already, as the menu keeps it in its own files (read by interface_now.h). The assistant begins with it, and
// writes nothing about the interface while it stays as it is: who only wants other mods keeps every display and every place.
struct Present {
    bool there = false;  // somebody has set it up; false: a new player, who gets a proposal
    Interface is;
    vhlayout::Sizes size = vhlayout::sizes();  // the displays as large as the player has them
    int dial = vhlayout::DIAL_RIGHT;           // the row "Speedometer position"
    int nav = vhlayout::NAV_BANNER;            // the row "Navigation look"
    // Three displays that are nothing to choose on the pages. They stay where they are, and the others keep clear of them.
    bool story = false, storyOwn = false, modMeters = false, trip = false;
    vhlayout::On put{};         // of those three: one that was put by hand
    vhlayout::Spots putAt{};
};
inline vhlayout::On beside(const Present& p, const vhlayout::Choice& c) {  // which of them stand on the screen with this choice
    const vhlayout::On on = vhlayout::widgetsOf(c);
    vhlayout::On out{};
    if (c == vhlayout::choiceOf(vhlayout::GAME)) return out;  // nothing of ours, these neither
    out[vhlayout::STORY] = p.story && (!on[vhlayout::STATUS] || p.storyOwn);
    out[vhlayout::MOD_METERS] = p.modMeters && !on[vhlayout::STATUS];
    out[vhlayout::TRIP] = p.trip;
    return out;
}
inline bool samePlace(const vhlayout::Spot& a, const vhlayout::Spot& b) {  // as far as the files know it
    return a.mid == b.mid && std::fabs(a.y - b.y) < 0.0002f && (a.mid || std::fabs(a.x - b.x) < 0.0002f);
}
inline bool sameInterface(const Interface& a, const Interface& b) {
    if (a.choice != b.choice) return false;
    const vhlayout::On on = vhlayout::widgetsOf(a.choice);
    for (size_t k = 0; k < on.size(); ++k)
        if (on[k] && (a.moved[k] != b.moved[k] || (a.moved[k] && !samePlace(a.spots[k], b.spots[k])))) return false;
    return true;
}

// The part of kParts that shows this widget, or -1 (the story values, the mod meters and the trip computer have none).
inline int partOfWidget(int widget) {
    for (int i = 0; i < vhlayout::kPartCount; ++i)
        if (vhlayout::kParts[i].widget == widget) return i;
    return -1;
}
// The parts of a bundle the choice cannot do without, e.g. "gamehud route-arrows" for bundle "better-life".
inline std::string bundleParts(const vhlayout::Choice& c, const char* bundle = "better-life") {
    const std::string lead = std::string(bundle) + "/";
    std::string out;
    for (int i = 0; i < vhlayout::kPartCount; ++i) {
        const vhlayout::Part& p = vhlayout::kParts[i];
        if (!c[static_cast<size_t>(i)] || !p.must) continue;
        const std::string mods = p.mods;
        for (size_t at = 0; at < mods.size();) {
            const size_t stop = std::min(mods.find(' ', at), mods.size());
            const std::string word = mods.substr(at, stop - at);
            if (word.compare(0, lead.size(), lead) == 0 && (" " + out + " ").find(" " + word.substr(lead.size()) + " ") == std::string::npos)
                out += (out.empty() ? "" : " ") + word.substr(lead.size());
            at = stop + 1;
        }
    }
    return out;
}
// The mods (folders) the choice cannot do without: the first word of each "mod/part" or "mod" of a must part.
inline bool needsMod(const vhlayout::Choice& c, const std::string& id) {
    for (int i = 0; i < vhlayout::kPartCount; ++i) {
        const vhlayout::Part& p = vhlayout::kParts[i];
        if (!c[static_cast<size_t>(i)] || !p.must) continue;
        const std::string mods = p.mods;
        if (mods.find(" " + id + " ") != std::string::npos || mods.find(" " + id + "/") != std::string::npos) return true;
    }
    return false;
}

// Numbers are written and read here, not by printf: a comma for the point (German Windows) must never get into the file.
inline std::string frac(float v) {
    const int n = static_cast<int>(std::min(1.f, std::max(0.f, v)) * 10000.f + 0.5f);
    char text[16];
    std::snprintf(text, sizeof text, "%d.%04d", n / 10000, n % 10000);
    return text;
}
inline bool fracOf(const std::string& s, float& out) {
    if (s.empty() || s.size() > 8) return false;
    long whole = 0, part = 0, scale = 1;
    size_t i = 0;
    for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) whole = whole * 10 + (s[i] - '0');
    if (i == 0) return false;
    if (i < s.size()) {
        if (s[i] != '.') return false;
        for (++i; i < s.size(); ++i) {
            if (s[i] < '0' || s[i] > '9') return false;
            part = part * 10 + (s[i] - '0'), scale *= 10;
        }
    }
    out = static_cast<float>(whole) + static_cast<float>(part) / static_cast<float>(scale);
    return out >= 0.f && out <= 1.f;
}
inline int count(const Ini& ini, const char* key) {
    const auto it = ini.find(key);
    if (it == ini.end() || it->second.empty() || it->second.size() > 9) return 0;
    for (const char ch : it->second)
        if (ch < '0' || ch > '9') return 0;
    return std::atoi(it->second.c_str());
}

inline Interface read(const Ini& ini) {
    Interface out;
    const auto set = ini.find("hud_set");
    if (set == ini.end()) return out;
    out.known = true, out.set = vhlayout::OWN;
    for (int k = 0; k < vhlayout::OWN; ++k)
        if (set->second == vhlayout::kSets[k].key) out.set = k;
    const auto parts = ini.find("hud_parts");
    if (parts == ini.end()) {
        out.choice = vhlayout::choiceOf(out.set == vhlayout::OWN ? static_cast<int>(vhlayout::STANDARD) : out.set);
    } else {
        out.choice = vhlayout::Choice{};
        const std::string& s = parts->second;
        for (size_t at = 0; at < s.size();) {
            const size_t stop = std::min(s.find(' ', at), s.size());
            const int part = vhlayout::partOf(s.substr(at, stop - at).c_str());
            if (part >= 0) out.choice[static_cast<size_t>(part)] = true;
            at = stop + 1;
        }
    }
    out.set = vhlayout::setOf(out.choice);  // what the parts say counts
    const auto places = ini.find("hud_places");
    if (places != ini.end()) {
        const std::string& s = places->second;
        for (size_t at = 0; at < s.size();) {
            const size_t stop = std::min(s.find(' ', at), s.size());
            const std::string one = s.substr(at, stop - at);
            at = stop + 1;
            const size_t colon = one.find(':'), comma = one.find(',');
            if (colon == std::string::npos || comma == std::string::npos || comma < colon) continue;
            const int part = vhlayout::partOf(one.substr(0, colon).c_str());
            if (part < 0 || vhlayout::kParts[part].widget < 0) continue;
            const std::string xs = one.substr(colon + 1, comma - colon - 1);
            vhlayout::Spot spot;
            spot.mid = xs == "mid";
            if (!fracOf(one.substr(comma + 1), spot.y) || (!spot.mid && !fracOf(xs, spot.x))) continue;
            const size_t w = static_cast<size_t>(vhlayout::kParts[part].widget);
            out.spots[w] = spot, out.moved[w] = true;
        }
    }
    const auto bundle = ini.find("hud_bundle");
    if (bundle != ini.end()) out.bundle = bundle->second;
    out.kept = count(ini, "hud_kept") == 1;
    out.apply = count(ini, "hud_apply"), out.applied = count(ini, "hud_applied");
    return out;
}
// The lines to set for this interface. hud_applied is not among them: only the menu writes it.
inline Ini written(const Interface& i) {
    Ini out;
    const int set = vhlayout::setOf(i.choice);
    out["hud_set"] = set < vhlayout::OWN ? vhlayout::kSets[set].key : "own";
    std::string parts, places;
    for (int p = 0; p < vhlayout::kPartCount; ++p) {
        if (!i.choice[static_cast<size_t>(p)]) continue;
        const vhlayout::Part& part = vhlayout::kParts[p];
        parts += (parts.empty() ? "" : " ") + std::string(part.key);
        if (part.widget < 0 || !i.moved[static_cast<size_t>(part.widget)]) continue;
        const vhlayout::Spot& at = i.spots[static_cast<size_t>(part.widget)];
        places += (places.empty() ? "" : " ") + std::string(part.key) + ":" + (at.mid ? std::string("mid") : frac(at.x)) + "," + frac(at.y);
    }
    out["hud_parts"] = parts, out["hud_places"] = places;
    out["hud_bundle"] = bundleParts(i.choice);
    out["hud_kept"] = i.kept ? "1" : "0";
    out["hud_apply"] = std::to_string(i.apply);
    return out;
}
}  // namespace vhiface
