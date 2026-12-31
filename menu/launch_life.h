// The page "How does your life begin?" of the setup: only for the two kinds of game that are a life in the city (Creator's Choice, and Depth
// and role-play). In the middle of it, or from the beginning. What it cannot do itself it hands to Better Life by way of VINCO_Launch.ini:
//   life=creator|roleplay    the ready-made choice whose parts Better Life switches on
//   life_start=0|1           from the beginning (better-life/parts/first-week, menu/interface.inc tells it)
//   life_replace=0|1         1: also over switches the player set there himself; he ticked it on this page
//   life_apply=2, life_applied=2   as hud_apply and hud_applied (interface_file.h): unequal, it is still to be told
// The store of Better Life is never written here, only looked into: how many switches of its own it has.
// Included by launch_ui.h behind launch_interface.h. Plain C++17, no Windows: tests/launchtest.cpp.
#pragma once

namespace vhlaunchui {

constexpr int kRolePlay = 2, kCreators = 4;  // places in kProfiles
// The parts of Better Life that Creator's Choice leaves as they are; it switches on all the others (tests/links_test.py holds it against the bundle).
constexpr const char* kNotCreators = "|First week|Two lives|Backroom|Casino night|Your channel|Camper van|Hardcore|";
inline bool livesInCity(int profile) { return profile == kRolePlay || profile == kCreators; }
inline const char* lifeKey(int profile) { return profile == kCreators ? "creator" : profile == kRolePlay ? "roleplay" : ""; }

// How many parts of Better Life the player has switched there. Only counted: a damaged store counts for what can be read of it.
inline int ownSwitches(const std::string& store) {
    int n = 0;
    for (size_t at = store.find("\"on."); at != std::string::npos; at = store.find("\"on.", at + 4)) ++n;
    return n;
}
// The number of the last choice Better Life has taken. The file of the setup may be gone, and its count with it: a number told before is not heard again.
inline int lifeTold(const std::string& store) {
    const std::string mark = "\"style.told\":";
    size_t at = store.find(mark);
    if (at == std::string::npos) return 0;
    int n = 0;
    for (at += mark.size(); at < store.size() && store[at] == ' ';) ++at;
    for (; at < store.size() && store[at] >= '0' && store[at] <= '9' && n < 10000000; ++at) n = n * 10 + (store[at] - '0');
    return n;
}
inline void readLife(State& s, const std::map<std::string, std::string>& ini, const std::string& store) {
    const auto of = [&](const char* key) { const auto it = ini.find(key); return it == ini.end() ? std::string() : it->second; };
    s.life = {};
    s.life.waits = of("life_apply") != of("life_applied");
    s.life.was = of("life"), s.life.startWas = s.life.start = of("life_start") == "1";
    s.life.own = ownSwitches(store), s.life.told = lifeTold(store);
    s.life.displays = !s.hudNow.there;  // whoever has displays keeps them, unless he ticks it
}
// The lines for VINCO_Launch.ini. None when there is nothing new to tell: a start that was made is not made again by saving the setup.
inline std::map<std::string, std::string> lifeToWrite(const State& s, int applied) {
    if (!livesInCity(s.profile)) {  // another kind of game: a choice Better Life has not heard yet does not wait for the day it is switched on
        if (s.life.waits && !s.life.was.empty()) return {{"life", ""}};
        return {};
    }
    if (s.life.was == lifeKey(s.profile) && s.life.start == s.life.startWas && !s.life.replace) return {};
    return {{"life", lifeKey(s.profile)}, {"life_start", s.life.start ? "1" : "0"}, {"life_replace", s.life.replace ? "1" : "0"}, {"life_apply", std::to_string(std::max(applied, s.life.told) + 1)}};
}
inline void lifeWritten(State& s) {
    if (lifeToWrite(s, 0).empty()) return;
    s.life.was = lifeKey(s.profile), s.life.startWas = s.life.start, s.life.replace = false;
    s.life.waits = livesInCity(s.profile);
}

inline bool lifeAsksDisplays(const State& s) { return s.profile == kCreators && vhlayout::setOf(s.hud.choice) != vhlayout::ALL; }
inline void pageLife(const Canvas& c, State& s, const Input& in) {
    head(c, T(s, "How does your life begin?"), T(s, "This is about what VINC\xC3\x98 adds. The money, cars, homes and story of the game are never touched."));
    struct Way { const char *name, *text; int icon; };
    const Way ways[2] = {{"In the middle of it", "Everything is open from the first day, and so are the bills and the letters.", I_BOLT},
                         {"Start from the beginning", "No home, no car, no licence, no account. First an ID card, then the bank, work and a room, one after the other.", I_LIST}};
    enum { DISPLAYS, REPLACE };
    struct Tick { int what; const char *name, *text; bool* on; };
    Tick ticks[2];
    int n = 0;
    if (lifeAsksDisplays(s)) ticks[n++] = {DISPLAYS, "Every display on the screen", "Without the tick it stays with the displays you chose.", &s.life.displays};
    if (s.life.own > 0) ticks[n++] = {REPLACE, "Replace my own switches in Better Life", "Without the tick only parts you never switched yourself come on.", &s.life.replace};
    s.sel = std::clamp(s.sel, 0, 1 + n);
    if (in.up && s.sel > 0) --s.sel;
    if (in.down && s.sel < 1 + n) ++s.sel;
    if (s.sel < 2 && (in.up || in.down)) s.life.start = s.sel == 1;  // the arrows move the choice itself, as on the page before
    const float w = 0.60f, h = 0.138f, x = 0.5f - w / 2, y0 = 0.258f, step = h + look::kGap;
    for (int k = 0; k < 2; ++k) {
        const float y = y0 + static_cast<float>(k) * step;
        const bool on = s.life.start == (k == 1);
        const bool hot = card(c, in, x, y, w, h, on, s.sel == k);
        if (hot && in.click) s.sel = k, s.life.start = k == 1;
        const float tile = 0.070f, tx = x + look::kPad, ty = y + (h - tile) / 2, left = tx + tile * kAspect + 0.020f, wide = x + w - 0.050f - left;
        if (on) rounded(c, tx, ty, tile * kAspect, tile, look::kRoundTile, shapecore::blend(kTint, kMint, 0.20f));
        else well(c, tx, ty, tile * kAspect, tile, look::kRoundTile);
        icon(c, ways[k].icon, tx + tile * kAspect / 2, ty + tile / 2, 0.037f, on ? kMint : kText2);
        label(c, T(s, ways[k].name), left, y + 0.042f, look::kTitle, kText, 0, wide);
        para(c, T(s, ways[k].text), left, y + 0.068f, wide, look::kSmall, kText2, 0, 2);
    }
    const float ty = y0 + 2 * step, th = 0.064f;
    for (int k = 0; k < n; ++k) {
        const float y = ty + static_cast<float>(k) * (th + 0.010f);
        const bool hot = inside(in, x, y, w, th);
        surface(c, x, y, w, th, look::kRoundCard, hot ? kRaised : kSurface, 0.008f);
        if (s.sel == 2 + k) focusRing(c, x, y, w, th, look::kRoundCard);
        const bool pressed = (hot && in.click) || (s.sel == 2 + k && in.space);
        if (hot && in.click) s.sel = 2 + k;
        if (pressed) *ticks[k].on = !*ticks[k].on;
        checkbox(c, x + look::kPad, y + th / 2, 0.0225f, *ticks[k].on, hot, false, kSurface);
        const float left = x + look::kPad + 0.034f, wide = x + w - 0.030f - left;
        std::string name = T(s, ticks[k].name);
        if (ticks[k].what == REPLACE) name += " (" + std::to_string(s.life.own) + ")";
        label(c, name.c_str(), left, y + 0.022f, look::kSmall, kText, 0, wide);
        label(c, T(s, ticks[k].text), left, y + 0.045f, look::kCaption, kText2, 0, wide);
    }
    const int go = actions(c, in, s, T(s, "Continue"), false);
    if (n > 0) footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {T(s, "Space"), T(s, "Toggle")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    else footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go < 0) return turnTo(s, s.quick ? HOW : PROFILE);
    if (go == 0) return;
    if (lifeAsksDisplays(s) && s.life.displays) hudChoose(s, vhlayout::choiceOf(vhlayout::ALL)), hudMods(s);
    if (s.quick) return turnTo(s, SUMMARY);
    s.modPage = 0;
    turnTo(s, MODS);
}
}  // namespace vhlaunchui
