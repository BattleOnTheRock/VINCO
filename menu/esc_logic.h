// When the loading page and the page over the game's pause menu come and go (2026-12-22). Only decisions: no game, no
// Windows, no drawing and no clock in here, every round gets what was seen and the time. menu/esc_menu.inc looks at the
// game and does what is decided; tests/escmenutest.cpp plays the times of real starts and loads through it.
//
//   Cover      the loading page: from "Start", or from the load of a save, until you stand in the game and the display is
//              there. It gives way at once to a question of the game, to a scene of the story, to any screen of the game
//              and to our own menu, it goes with one key, and never stays past its limits.
//   LoadWatch  tells the load of a save from everything else that pauses or darkens the game.
//   Mask       our page over the game's pause menu: only after the pause key, only over that one menu.
//   pauseKeys  the key the game layer has for the pad's Menu button, from its key file.
//
// What the logs of 2026-12-20 to 22 say (ten loads, a dozen starts, about twenty deaths, three arrests):
//   start   no player yet, paused, system pause for 0.3 s, paused, world; 7.7 to 8.2 s later the loading screen or a fade
//           once more, for 2.8 to 3.1 s (ten starts of 2026-12-22), in it a system pause of 0.13 to 0.25 s. "The world is
//           there" is therefore true too early: a page that goes with it shows the game's own loading screen. Then the game keeps its own resting camera until somebody steers: 3 s after that the
//           widgets come. With nobody at the keyboard that took minutes, so the page has to say that the game waits.
//   load    from the pause menu: "paused", and the game's scripts say nothing for 9 to 10.4 s; then world, then as above.
//   death, arrest   a fade and a system pause of 0.13 s. Never "paused", and the scripts run on.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <istream>
#include <string>
#include <vector>

#include "key_words.h"

namespace vhesclogic {
constexpr const char* logWord(const char* s) { return s; }  // a word for the log alone: it stays English (tools/lang_coverage.py knows it by the name)
// What vhgs::readScreen says, as a number.
enum Screen { WORLD, NO_PLAYER, FRONT_END, PAUSED, SYSTEM_PAUSE, PAUSE_MENU, SHOP, QUESTION, UNKNOWN };
inline int screenOf(const char* s) {
    if (!s) return WORLD;
    static const char* const names[] = {"no player yet", "front end", "paused", "system pause", "pause menu", "shop menu", "message box"};
    for (int i = 0; i < 7; ++i)
        if (!std::strcmp(s, names[i])) return i + 1;
    return UNKNOWN;
}

// ---------------------------------------------------------------------------------------------------- the loading page
struct CoverSigns {
    uint64_t now = 0;        // milliseconds
    int screen = NO_PLAYER;
    bool question = false;   // a message box of the game is open, whatever else is
    uint32_t ticks = 0;      // of our script: they stand still while the game loads
    // told by the script, so they are old while it stands still
    bool loading = false;    // the game's loading screen is up
    bool fade = false;       // the screen is dark or gets dark (with LOADING: what the garages ask before they touch anything)
    bool fadeIn = false;     // the picture comes back from the dark
    bool player = false;     // the character is there
    bool camera = false;     // the game's own camera is on the character
    bool playing = false;    // you have the control: the game's camera is on you and you have moved (vhgs::playing)
    bool display = false;    // and have been drawn, or none is chosen
    bool talk = false;       // a conversation of the story runs
    bool cut = false;        // the picture jumped to another place
    bool taken = false;      // you are being taken to where you saved (start_place.inc): nobody is to see that
    // read directly
    bool prompt = false;     // the game asks for a key
    bool key = false;        // a key or a mouse button of the player went down
    bool away = false;       // a key that takes the page away
    bool click = false;      // a click of the player's own: takes it away when it has been up for a minute
    bool ourMenu = false;    // the VINCO menu is open
};
constexpr uint64_t kSettle = 600, kNoFade = 12000, kReady = 15000, kComing = 6000, kNoCamera = 3000, kStand = 1500,
                   kStandWorld = 10000, kFresh = 1000, kSilent = 20000, kHold = 1500, kQuiet = 3000, kStartScreen = 12000, kFadeIn = 5000, kClick = 60000, kLimit = 180000;
// "You have arrived": all of these at the same time, for 1.5 s without a break. Each with the time since when it is true, so
// that the log can say what the page waited for, and none of it earlier than 3 s after the last sign of loading. What the script tells counts only while the script runs.
struct Arrived {
    enum { PLAYER, CONTROL, NO_LOADING, NO_FADE, NO_PAUSE, DISPLAY, ALL };
    bool on[ALL] = {};
    uint64_t since[ALL] = {};
    void step(const CoverSigns& s, bool fresh) {
        if (!s.fadeIn) fadeInAt = 0;
        else if (!fadeInAt) fadeInAt = s.now;
        const bool comesBack = s.fadeIn && s.now - fadeInAt < kFadeIn;  // no fade takes longer: a sign that is stuck is not believed
        const bool is[ALL] = {fresh && s.player, fresh && s.playing, fresh && !s.loading, fresh && !s.fade && !comesBack, s.screen == WORLD && !s.question, fresh && s.display};
        for (int i = 0; i < ALL; ++i)
            if (is[i] != on[i]) on[i] = is[i], since[i] = s.now;
    }
    bool all() const { return on[PLAYER] && on[CONTROL] && on[NO_LOADING] && on[NO_FADE] && on[NO_PAUSE] && on[DISPLAY]; }
    bool there() const { return on[PLAYER] && on[NO_LOADING] && on[NO_FADE] && on[NO_PAUSE]; }  // without your first key
    static const char* name(int i, bool yes) {
        static const char* const names[ALL][2] = {{logWord("no player"), logWord("the player is there")}, {logWord("not yours to steer"), logWord("yours to steer")}, {logWord("a loading screen, or not known"), logWord("no loading screen")},
                                                  {logWord("a fade, or not known"), logWord("no fade")}, {logWord("a pause"), logWord("no pause")}, {logWord("no display"), logWord("the display is drawn")}};
        return names[i][yes];
    }

private:
    uint64_t fadeInAt = 0;
};
struct Cover {
    // LOADING the game has not come up. SETTLING the world is there, the game still sets the place up; any loading screen, fade
    // or pause leads back to it from everywhere below. READY the game waits for a first key. COMING a key was pressed or the
    // camera is back: the display is on its way. HOLDING you have arrived, and it has to stay so for 1.5 s. FADING on its way out.
    enum Phase { OFF, LOADING, SETTLING, READY, COMING, HOLDING, FADING, PHASES };
    int phase = OFF;
    bool load = false;         // of a save from the running game, else a start
    bool hidden = false;       // gives way to a question of the game, and comes back when it is answered
    uint64_t began = 0, worldAt = 0, since = 0, most = kLimit;
    uint64_t fadeMs = 450;
    std::string why;           // the reason it went
    bool oldQuestion = false;  // the game said "a question is open" before the page came
    bool pressed = false;      // the player's first key, for the log
    bool brief = false;        // the row is off: only until the game is there and has held for a moment
    Arrived is;
    uint64_t spent[PHASES] = {};  // how long each phase took, for the log
    uint64_t held = 0;         // the unbroken hold it went after, 0 if it went for another reason
    int breaks = 0;            // how often the hold was broken and began again
    int returns = 0;           // how often a loading screen, a fade or a pause led back to SETTLING

    void begin(bool ofLoad, uint64_t now, uint64_t limit = kLimit, bool questionBefore = false) {
        *this = Cover{};
        phase = LOADING, load = ofLoad, began = since = now, most = limit, oldQuestion = questionBefore;
    }
    bool up() const { return phase != OFF; }
    bool shows() const { return phase != OFF && !hidden; }
    bool leaves() const { return phase == OFF || phase == FADING; }  // the game is heard again from here on
    float alpha(uint64_t now) const {
        if (phase != FADING) return 1.f;
        return fadeMs ? std::clamp(1.f - static_cast<float>(now - since) / static_cast<float>(fadeMs), 0.f, 1.f) : 0.f;
    }
    void step(const CoverSigns& s) {
        if (phase == OFF) return;
        if (!looked) looked = true, ticks = s.ticks;
        if (s.ticks != ticks) ticks = s.ticks, tickAt = s.now;
        is.step(s, tickAt && s.now - tickAt <= kFresh);
        if (phase == FADING) {
            if (s.question || s.now - since >= fadeMs) go(OFF, s.now);
            return;
        }
        if (s.away) return leave(s.now, "you took it away with the key", 150);
        if (s.click && s.now - began > kClick) return leave(s.now, "you took it away with a click", 150);
        if (s.ourMenu) return leave(s.now, "our menu was opened", 0);
        // A question of the game. One that is said to be open from before is only believed after a while: whether the game's
        // start screen counts as one is not known.
        if (!s.question) oldQuestion = false;
        const bool asks = s.question && !(oldQuestion && s.now - began < 12000);
        if (asks && worldAt) return leave(s.now, "the game asks something", 0);
        hidden = asks;
        if (s.now - began > most) return leave(s.now, worldAt ? "the limit" : "the limit: the game has not come up", 450);
        if (phase == LOADING) {
            if (load && !hidden) {  // it was no load after all
                const bool menu = s.screen == PAUSE_MENU || s.screen == SHOP;
                if (menu) return leave(s.now, "no load: a screen of the game is open", 0);
                if (s.screen != SYSTEM_PAUSE) stood = 0;
                else if (!stood) stood = s.now;
                else if (s.now - stood > kStand) return leave(s.now, "no load: the game only stands still", 0);
                // Back to the start screen instead. In a load the scripts were silent for 10.4 s at most, and what the game
                // says meanwhile is not in the logs, so no player for that long is no sign yet.
                if (s.screen != NO_PLAYER && s.screen != FRONT_END) nobody = 0;
                else if (!nobody) nobody = s.now;
                else if (s.now - nobody > (s.screen == FRONT_END ? kStand : kStartScreen)) return leave(s.now, "no load: the game's start screen", 0);
            }
            if (s.screen != WORLD || hidden) return;
            worldAt = s.now, stood = 0;
            go(SETTLING, s.now);
        }
        if (s.talk) return leave(s.now, "the story speaks", 0);
        if (s.prompt) return leave(s.now, "the game asks for a key", 0);
        if (s.screen == PAUSE_MENU || s.screen == SHOP || s.screen == UNKNOWN) return leave(s.now, "a screen of the game is open", 0);
        if (s.now - std::max(tickAt, worldAt) > kSilent) return leave(s.now, "the game's scripts do not answer", 450);
        if (!is.on[Arrived::NO_PAUSE]) {  // the short stop of every start, or somebody paused
            if (!stood) stood = s.now;
            else if (s.now - stood > kStandWorld && !s.fade && !s.loading) return leave(s.now, "the game stands still", 0);
            return again(s.now);
        }
        stood = 0;
        if (!is.on[Arrived::NO_LOADING] || !is.on[Arrived::NO_FADE]) {  // the game loads (again), whatever was reached before
            if (settled && (s.loading || s.fade)) second = true;  // before that it may still be the end of the first one
            return again(s.now);
        }
        if (s.taken) return again(s.now);  // it has its own limit of a few seconds
        if (!clear) clear = s.now;
        settled = settled || s.now - clear >= kSettle;
        if (phase == HOLDING) {
            if (!(brief ? is.there() : is.all())) return ++breaks, go(brief ? SETTLING : COMING, s.now);
            // And 3 s after "in game" and after the last sign of loading: the game's loading screen was seen for 1 to 2 s more, and
            // which of its answers is honest then is not known yet (the lines "the game answers" in the log will say).
            if (s.now - since < kHold || s.now - clear < kQuiet) return;
            held = s.now - since;
            return leave(s.now, brief ? "the game is there (the row \"Loading page until you play\" is off)" : "you play and the display is there", 300);
        }
        if (brief) {
            if (is.there()) go(HOLDING, s.now);
            return;
        }
        if (phase == SETTLING) {
            if (s.now - clear < kSettle || (!second && s.now - worldAt < kNoFade)) return;
            return go(s.camera || s.playing ? COMING : READY, s.now);
        }
        if (phase == READY) {
            if (s.cut) return leave(s.now, "a scene: its picture has changed", 0);
            if (s.key) pressed = true;
            if (s.key || s.camera || s.playing) return go(COMING, s.now);
            if (s.now - since > kReady) return leave(s.now, "nobody pressed a key", 450);
            return;
        }
        // COMING
        if (s.camera || s.playing) camera = true;
        if (is.all()) return go(HOLDING, s.now);
        if (!camera && s.now - since > kNoCamera) return leave(s.now, "the game keeps its own camera: perhaps a scene", 450);
        if (s.now - since > kComing) return leave(s.now, "the display did not come in time", 450);
    }

private:
    uint64_t stood = 0, nobody = 0, clear = 0, tickAt = 0;
    uint32_t ticks = 0;
    bool looked = false, settled = false, second = false, camera = false;
    void go(int to, uint64_t now) { spent[phase] += now - since, phase = to, since = now; }
    void again(uint64_t now) {
        clear = 0;
        if (phase <= SETTLING) return;
        ++returns, breaks += phase == HOLDING;
        go(SETTLING, now);
    }
    void leave(uint64_t now, const char* reason, uint64_t fade) {
        why = reason, fadeMs = fade;
        go(fade && !hidden ? FADING : OFF, now);  // never back over a question it had made room for
        hidden = false;
    }
};
// Did it go too early? For ten seconds after it went: every kind of loading that comes after it, said once.
struct After {
    enum Kind { SCREEN, FADE, PAUSE, NOBODY, KINDS };
    int first = -1;  // ms after it went, of the first loading screen, fade or missing player; -1 none
    void begin(uint64_t now) { *this = After{}, from = now; }
    bool runs() const { return from != 0; }
    // What to write into the log now; empty most of the time. MENU: a menu or a page was opened, by you.
    std::string step(uint64_t now, int screen, bool loading, bool fade, bool menu) {
        if (!from) return {};
        if (menu) opened = true;
        const bool is[KINDS] = {loading, fade, !opened && (screen == PAUSED || screen == SYSTEM_PAUSE), screen == NO_PLAYER || screen == FRONT_END};
        static const char* const names[KINDS] = {logWord("a loading screen"), logWord("a fade"), logWord("a pause"), logWord("no player")};
        std::string out;
        for (int i = 0; i < KINDS; ++i) {
            if (!is[i] || said[i]) continue;
            said[i] = true;
            if (i != PAUSE && first < 0) first = static_cast<int>(now - from);
            out += std::string(out.empty() ? "" : ", ") + names[i];
        }
        if (!out.empty()) return logWord("came back after the cover: ") + out + ", " + std::to_string(now - from) + " ms after it went";
        if (now - from < 10000) return {};
        from = 0;
        return first < 0 ? std::string("nothing came back in the 10 s after the cover: no loading screen, no fade") + (said[PAUSE] ? " (a pause)" : "")
                         : "10 s after the cover: something had come back, first after " + std::to_string(first) + " ms";
    }

private:
    uint64_t from = 0;
    bool said[KINDS] = {}, opened = false;
};
// What the page says it waits for, one line a phase. English; lang/*.txt have the rest.
inline const char* coverTitle(const Cover& c) { return c.phase >= Cover::READY ? "Your game is ready" : "Loading your game"; }
inline const char* coverLine(const Cover& c, int screen) {
    switch (c.phase) {
        case Cover::LOADING:
            return !c.load && (screen == NO_PLAYER || screen == FRONT_END) ? "Waiting for the game's start" : "Waiting for your saved game";
        case Cover::SETTLING: return "Waiting for the place where you stand";
        case Cover::READY: return "Press any key to play";
        default: return "Waiting for your display";
    }
}

// How long each phase took: "the game 12.3 s, the place 8.1 s, ..."; those that did not come are left out.
inline std::string stages(const Cover& c) {
    static const char* const names[Cover::PHASES] = {"", logWord("the game"), logWord("the place"), logWord("your key"), logWord("your display"), logWord("the hold"), logWord("the fade")};
    std::string out;
    for (int i = Cover::LOADING; i < Cover::PHASES; ++i) {
        if (!c.spent[i]) continue;
        char b[64];
        std::snprintf(b, sizeof(b), "%s%s %.1f s", out.empty() ? "" : ", ", names[i], static_cast<double>(c.spent[i]) / 1000.0);
        out += b;
        if (i == Cover::HOLDING && c.breaks) out += " (began again " + std::to_string(c.breaks) + " time(s))";
    }
    if (c.returns) out += "; the game loaded, faded or stood still again " + std::to_string(c.returns) + " time(s) after it seemed ready";
    return out;
}

// ---------------------------------------------------------------------------------------------------- is a save being loaded?
struct LoadSigns {
    uint64_t now = 0;
    int screen = WORLD;
    int pauseMenu = 0;       // the pause menu's own component: 1 shown, 0 not, -1 not readable
    int pages = 0;           // any other page of it (map, settings, progress, help, store, credits, the unnamed one)
    bool question = false;
    uint32_t ticks = 0;
    uint64_t player = 0;     // the game's pointer to the local player, 0 while there is none
    uint64_t body = 0;       // the character as the script last saw it, 0 not known
};
struct LoadWatch {
    std::string why;
    // True once, when a save is being loaded.
    bool step(const LoadSigns& s) {
        const uint64_t gap = s.now - tickAt;
        const bool ticked = s.ticks != ticks;
        if (ticked) ticks = s.ticks, tickAt = s.now;
        if (s.screen == WORLD) {
            if (!worldSince) worldSince = s.now;
            if (s.now - worldSince >= 500) fromMenu = false, player = s.player, body = s.body;
            pausedSince = goneSince = 0;
            told = false;
            return false;
        }
        worldSince = 0;
        if (s.screen == PAUSE_MENU || s.pauseMenu == 1) fromMenu = true;
        if (!fromMenu || told) return false;  // a death, an arrest, a mission's fade: none of them comes out of the pause menu
        if (s.screen != PAUSED || s.pauseMenu == 1) {
            pausedSince = goneSince = 0;
            return false;
        }
        if (!pausedSince) pausedSince = s.now;
        // The character is gone, or another one is there: only a load does that.
        if (player && s.player != player) {
            if (!goneSince) goneSince = s.now;
            if (s.now - goneSince >= 200) return logReason("the character has gone");
        } else {
            goneSince = 0;
        }
        // The scripts were silent for seconds and come back with another character: the load is nearly over.
        if (ticked && gap >= 5000 && body && s.body && s.body != body) return logReason("another character after a silence of the scripts");
        // "paused" without any page of the game and without a sign of life of its scripts. In the pause menu itself "paused"
        // was only ever seen with a page that says so; a page that cannot be read counts as one.
        if (s.pauseMenu == 0 && s.pages == 0 && !s.question && s.now - std::max(tickAt, pausedSince) >= 2500) return logReason("the scripts stand still and no page is open");
        return false;
    }

private:
    bool fromMenu = false, told = false;
    uint64_t worldSince = 0, pausedSince = 0, goneSince = 0, player = 0, body = 0, tickAt = 0;
    uint32_t ticks = 0;
    bool logReason(const char* reason) {
        why = reason, told = true;
        return true;
    }
};

// ---------------------------------------------------------------------------------------------------- over the pause menu
struct MaskSigns {
    uint64_t now = 0;
    bool on = false;         // SETTINGS > Menu > pause menu: New
    bool front = false;      // the game is the window in front
    bool key = false;        // the game's pause key went down
    bool ourMenu = false;
    bool played = false;     // you were playing when the last picture was drawn: no scene, no load, nothing open
    int screen = WORLD;
    int pauseMenu = 0;       // its component: 1, 0, -1
    bool pages = false;      // another page or screen of the game is up, or one that is not known
    bool question = false;
};
struct Mask {
    // AWAY nothing of ours. UP our page. GAME the pause is the game's until the world goes on. BACK the same, and our page
    // comes back when the game's own page closes (it was opened from ours).
    enum Phase { AWAY, UP, GAME, BACK };
    int phase = AWAY;
    std::string why;  // of the last change
    bool step(const MaskSigns& s) {  // true: it changed
        const int before = phase;
        if (s.screen == WORLD && s.pauseMenu != 1) {
            if (!world) world = s.now;
        } else {
            world = 0;
        }
        const bool calm = s.pauseMenu == 1 && !s.pages && !s.question && s.screen != SHOP && s.screen != QUESTION && s.screen != UNKNOWN &&
                          s.screen != FRONT_END && s.screen != NO_PLAYER;
        if (calm) { if (!menu) menu = s.now; } else menu = 0;
        switch (phase) {
            case AWAY:
                if (s.played && !s.ourMenu && s.screen == WORLD) free = s.now;
                if (s.key && s.front && free && s.now - free <= 300 && s.now >= deaf) armed = s.now;  // a slow round may see the key after the pause
                if (s.pauseMenu == 1) {
                    const bool ours = armed && s.now - armed <= 1500;
                    armed = 0;
                    if (!s.on) set(GAME, "the row says so");
                    else if (!ours) set(GAME, "it was not opened with the pause key while you played");
                    else if (s.ourMenu) set(GAME, "our menu is open");
                    else if (!calm) set(GAME, "something else is open with it");
                    else set(UP, "the pause key");
                } else if (armed && s.now - armed > 1500) {
                    armed = 0;
                }
                break;
            case UP:
                if (s.ourMenu) set(GAME, "our menu was opened");
                else if (s.question || s.screen == QUESTION) set(BACK, "the game asks something");
                else if (s.pages || s.screen == SHOP || s.screen == UNKNOWN) set(BACK, "another page of the game is open");
                else if (s.pauseMenu == -1) set(GAME, "the pause menu cannot be read any more");
                else if (s.pauseMenu == 0) {
                    if (!gone) gone = s.now;
                    if (s.now - gone >= 150) set(s.screen == WORLD ? AWAY : GAME, "the pause menu is gone");
                }
                if (s.pauseMenu == 1) gone = 0;
                break;
            case BACK:
                if (world && s.now - world >= 300) set(AWAY, "the game goes on");
                else if (s.on && menu && s.now - menu >= 200 && !s.ourMenu) set(UP, "back from the game's page");
                break;
            default:
                // Esc again and again: the player's next press may come before the 300 ms are over. By then our own press is long done.
                if (world && s.now - world >= 120 && s.key && s.front && !s.ourMenu) armed = s.now;
                if (world && s.now - world >= 300) set(AWAY, "the game goes on"), deaf = 0, free = s.now;
                else if (s.on && armed && s.now - armed <= 1500 && calm && !s.ourMenu) armed = 0, set(UP, "the pause key");
                break;
        }
        return phase != before;
    }
    // Our page lets go of the screen by itself. BACK_AGAIN: it was a page of the game that was opened from ours.
    void let(bool backAgain, const char* reason) { set(backAgain ? BACK : GAME, reason); }
    void quiet(uint64_t until) { deaf = until; }  // our own press of the pause key is not the player's

private:
    uint64_t armed = 0, free = 0, world = 0, menu = 0, gone = 0, deaf = 0;
    void set(int to, const char* reason) {
        phase = to, why = reason;
        gone = menu = 0;
    }
};

// ---------------------------------------------------------------------------------------------------- the pause key
struct Bound {
    std::vector<int> keys;
    std::string from;  // the name in the file, empty: nothing found, Esc is taken
};
inline Bound pauseKeys(std::istream& in) {
    static const char* const kLines[] = {"menu", "start", "pause", "options"};  // the first of them that is in the file counts
    Bound out;
    int best = 4;
    std::string text;
    for (vhkeywords::Line line; std::getline(in, text);) {
        if (!vhkeywords::lineOf(text, line)) continue;
        for (int i = 0; i < best; ++i) {
            if (line.action != kLines[i]) continue;
            const auto keys = vhkeywords::keysOf(line.keys, vhkeywords::KEYS_ONLY);
            if (keys.empty()) continue;
            out.keys.clear(), out.from = line.action, best = i;
            for (const vhkeywords::Named& k : keys) out.keys.push_back(k.code);
        }
    }
    if (out.keys.empty()) out.keys = {0x1B};
    return out;
}
// The one to press when our page closes the pause: Esc if it is bound, else the first.
inline int pressFor(const Bound& b) { return std::find(b.keys.begin(), b.keys.end(), 0x1B) != b.keys.end() ? 0x1B : b.keys.front(); }
}  // namespace vhesclogic
