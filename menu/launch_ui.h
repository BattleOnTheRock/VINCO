// The launch screen's pictures and its steps: language choice, home, and the setup assistant (2026-12-21; drawn anew
// in the Slate look on 2026-12-22: slate ground, matt cards, a quiet mint, line icons, one top bar and one footer).
// No game, no Windows and no file access in here: it draws through four function pointers and changes a State, so
// tools/launch_preview.cpp can render every page to a picture and tests/launchtest.cpp can walk through it, both
// without the game. menu/launch_screen.inc runs it. Texts are English in the code; T() looks them up in the chosen
// language's table (lang/de.txt, lang/es.txt) and falls back to the English text.
//
// Refined on 2026-12-24 (menu/launch_look.h): rounder, soft depth in place of outlines, pills for the actions, a
// ground with quiet depth, pages that glide in, and a layout that keeps its proportions on any window.
//
// Three states that never look alike: the pointer on something only raises its surface; a choice has a tinted
// surface, a tick and a mint ring; the keyboard's focus is a mint ring around the thing, with a gap. A held button
// goes a step darker.
// Keys: arrows move the focus (and the choice, where there is one choice among cards), Space switches a tick,
// Enter is the page's main action, Esc goes one step back (on the home page it closes the screen).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

#include "font_widths.h"
#include "interface_file.h"
#include "shape_core.h"
#include "slate_tokens.h"
#include "text_core.h"

namespace vhlaunchui {
struct Canvas {
    void (*rect)(float x, float y, float w, float h, uint32_t rgba);
    void (*poly)(const float* xy, int count, uint32_t rgba);  // may be null: then rounded shapes are rectangles, and no icons
    void (*text)(const char* utf8, float x, float y, float size, uint32_t rgba, int align);  // 0 from x, 1 centred on x, 2 up to x
    void (*image)(int which, float x, float y, float w, float h, float opacity);  // 0: the background picture, if there is one
    bool hasBack = false;  // a picture lies beside the menu (it shows on the language, home and loading pages only)
    int* cuts = nullptr;   // for the test: counts the texts that had to be cut to fit
    // may be null: then a blend is drawn in bands. A shape as poly, from one colour at x0, y0 to the other at x1, y1.
    void (*blend)(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) = nullptr;
};
struct Input {
    float mx = 0, my = 0;
    bool mouse = false;  // the position is known
    bool click = false;  // the left button went down in this frame
    bool held = false;   // ... and is down: what the pointer is on looks pressed
    bool enter = false, esc = false, left = false, right = false, up = false, down = false, space = false;  // went down
};
struct ModInfo {
    std::string id, name;
    bool on = false;
    std::string summary;  // the manifest's own one-line description, if it has one (mods the assistant has no text for)
};
// SEE and PLACE: the two pages about the interface (launch_interface.h). The numbers are the order of the assistant.
enum Page { LANG, HOME, WELCOME, SEE, PLACE, PROFILE, MODS, TOUR, SETTINGS, SUMMARY, COVER };
// START: hand over to the game. CLOSE: leave without it. SAVE: write everything (the assistant finished).
// PREFS: write the screen's own switches only. LANG_CHANGED: load the other language's table (and write it).
// SKIP: "just the menu" was chosen on the home page: save that (no mods) and hand over.
enum Action { NONE, START, CLOSE, SAVE, PREFS, LANG_CHANGED, SKIP };
enum { EN, DE, ES, kLangs };
struct State {
    int page = HOME, lang = EN;
    bool setupDone = false, newVersion = false, show = true, calm = false, firstLang = false, saved = false;
    bool saveFailed = false;  // the last save could not write a file; set by whoever does the saving
    bool modsLate = false;    // the mods' switches could not be written any more: the menu already runs
    int profile = -1;
    std::vector<ModInfo> mods;
    int tour = 0, modPage = 0;
    int sel = 0;                         // where the keyboard's focus is on the page
    int look = 1, theme = 0, style = 0;  // Classic / Studio, Dark / Light / High contrast, full screen / mini bar
    float t = 0;
    const char *coverTitle = nullptr, *coverLine = nullptr, *coverKey = nullptr;  // the loading page: what it waits for, and the key that takes it away
    bool coverWaits = false;                                                      // ... for you: nothing moves then
    std::string version;
    const std::map<std::string, std::string>* dict = nullptr;  // the chosen language's table, or null
    // the look (launch_look.h)
    bool motion = false;        // the caller's clock runs (t): pages glide in. Off: every page stands at once
    float wide = 16.f / 9.f;    // the window's width over its height; the layout keeps its proportions in it
    int shown = -1, shownTour = -1, comes = 0;  // what was drawn last, and from which side the page comes
    float turnedAt = 0;         // t when it changed
    // the interface (launch_interface.h): the choice and the places put by hand, as VINCO_Launch.ini keeps them
    vhiface::Interface hud;
    bool hudArranged = false;            // the page with the ground was open once
    int hudPick = -1, hudGrab = -1;      // the display the keys move, and the one the pointer holds
    float hudGrabX = 0, hudGrabY = 0;    // where in it the pointer took it
    vhlayout::Spot hudBefore;            // where it stood when it was taken
    bool hudBeforeMoved = false;
    int hudNote = 0;                     // 1: the last move went back, there was no room
    vhiface::Present hudNow;             // the interface there is already: the pages begin with it
    vhiface::Interface hudOwn, hudPut;   // for taking a step back: your own choice before a set replaced it, the places before "Put in order"
    bool hudOwnThere = false, hudPutThere = false;
};

inline const char* T(const State& s, const char* english) {
    if (s.lang == EN || !s.dict) return english;
    const auto it = s.dict->find(english);
    return it == s.dict->end() || it->second.empty() ? english : it->second.c_str();
}

// ---- what the assistant knows about the built-in mods ----------------------------------------------------------
struct ModText {
    const char* id;
    const char* sum;
    const char* how[3];
};
inline const ModText kModTexts[] = {
    {"air-service", "Fly freight, tourists and patients around the coast.",
     {"Sit in a plane or helicopter and choose a job on the mod's panel.", "Land in the marked circle, gently: bumps cost money.",
      "Passengers are in testing and have their own switch."}},
    {"arena", "Waves of opponents in a place away from the city.",
     {"Choose place, waves and weapons on the mod's panel, then start.", "Between two waves you catch your breath and pick a help.",
      "Stop ends it at once, and everything is as it was."}},
    {"better-life", "Many small parts for a more real and more comfortable game: displays, needs, cruise control and more.",
     {"Each part has its own switch on the mod's panel.", "Displays, crosshair, enemy health bars and cruise control are on from the start.",
      "Needs, route arrows and Hardcore stay off until you switch them on."}},
    {"big-jobs", "Three big jobs of our own: scout, prepare, do it, get away.",
     {"Pick a target on the mod's panel and look at it first.", "Choose your people and your way in.",
      "Lose everybody behind you before you sell what you took."}},
    {"bounty", "The police set a price on your head, and you get it if you escape.",
     {"Get wanted, stay ahead of the police for 20 seconds, then lose them.", "You are paid for the most stars you had and for every minute.",
      "Dying or an arrest ends the run without pay."}},
    {"cases", "Short stories to solve: follow, search, talk and decide.",
     {"Choose a case on the mod's panel, or wait until somebody asks you.", "Clues are kept in your notebook.",
      "Each case has more than one ending. You can put it down and go on later."}},
    {"chaos", "Disasters for sandbox fun: tornado, black hole, meteor shower and earthquake.",
     {"Choose one on the mod's panel, set power, reach and time, and start it.",
      "It ends by itself. You and your car are left alone unless you say otherwise.", "Never start it during a mission."}},
    {"city-jobs", "Work for the city as firefighter, paramedic or bus driver.",
     {"Choose the job on the mod's panel and start work.", "Fires and patients are marked on the map: get there in time.",
      "As a bus driver you stop at the marked stops."}},
    {"collector", "Shows which cards, treasures, books and valuables are in your bag and which are missing.",
     {"The mod's panel lists what you still need, group by group.", "It can pick one item as your next goal.",
      "Your finds can be shown on the map."}},
    {"come-back", "After a load it takes you back to the place where you stopped playing.",
     {"While you play it notes your place, car, weapon, time and weather.", "After a load it asks first. Do nothing and nothing changes.",
      "What comes back is chosen on the mod's panel."}},
    {"courier", "Bring parcels to people before the time runs out.",
     {"Choose the kind of parcel on the mod's panel: express, fragile or hot goods.", "Drive to the yellow marker and walk up to the customer.",
      "Punctual deliveries in a row raise your pay."}},
    {"crew", "Your own group of up to four people who keep their names, looks and guns.",
     {"Aim at someone in the street and let them join on the mod's panel.", "One key calls everyone, the same key sends them home.",
      "They walk with you and ride in your car."}},
    {"harbour", "Work on the water: deliver, tow, search and rescue.",
     {"Sit in a boat and choose a job on the mod's panel.", "Buoys and boats are marked on your map.",
      "Passengers are in testing and have their own switch."}},
    {"partner", "A companion who stays with you, fights for you and even drives you.",
     {"One key calls your partner, the same key sends them home.", "Keys for follow, wait, attack and hold at gunpoint.",
      "Aim at someone to make them your partner's target."}},
    {"pet", "Your own dog: it follows you, rides along, fetches and defends you.",
     {"Call your dog on the mod's panel. Eight breeds to choose from.", "One key makes it stay or follow.", "It goes for whoever attacks you."}},
    {"photo-mode", "Freezes the world and gives you a free camera for a good picture.",
     {"One key stops the world and hands you the camera.", "Another key changes the screen filter.",
      "The same key again and everything is as it was."}},
    {"police-duty", "Be the police: the radio sends you after suspects.",
     {"Go on duty on the mod's panel. The suspect is marked red on your map.",
      "Aim at the suspect or catch them on foot, then walk up close to cuff them.", "Armed suspects fight back."}},
    {"sandbox-guns", "Three toys for your weapon: ragdoll, freeze and gravity.",
     {"Pick one on the mod's panel.", "Aim at a person or a car and press the mod's key.",
      "Gravity grabs what you aim at and throws it where you look."}},
    {"speed-records", "Keeps your best speed, sprint, quarter mile, braking distance and longest jump for every car.",
     {"Just drive: records are kept by themselves.", "The quarter mile starts from lights on the mod's panel.",
      "Your reaction counts; moving early is a jump start."}},
    {"taxi", "Drive people around the city and get paid.",
     {"Get into any car and ask for a fare on the mod's panel.", "Stop next to the passenger with the yellow marker.",
      "The meter shows the fare, the time and how comfortable they are."}},
    {"train-driver", "Drive the city's trains yourself.",
     {"Get on a train, or let the mod take you to the nearest one.", "Keys for faster, slower and the whistle.",
      "Stopping at stations and the top speed are set on the mod's panel."}},
};
inline const ModText* modText(const std::string& id) {
    for (const auto& m : kModTexts)
        if (id == m.id) return &m;
    return nullptr;
}

enum Icon { I_FLASK, I_DISK, I_KEYCAP, I_STAR, I_BOLT, I_GEM, I_LIST, I_CUBE, I_SLIDERS, I_INFO };
struct Profile {
    const char* name;
    const char* desc;
    int icon;
    const char* ids;  // folder names, each between spaces
};
inline const Profile kProfiles[] = {
    {"More to do", "Jobs, goals and records all over the city.", I_STAR,
     " taxi courier city-jobs police-duty bounty collector speed-records train-driver come-back cases air-service harbour big-jobs "},
    {"Chaos", "Disasters, toy guns and a gang at your side.", I_BOLT, " chaos sandbox-guns bounty crew partner photo-mode arena big-jobs "},
    {"Depth and role-play", "Needs, a partner, a dog and honest work.", I_GEM,
     " better-life partner pet crew city-jobs taxi courier come-back police-duty cases "},
    {"Just the menu", "No mods. Only the menu with its cheats and tools.", I_LIST, " "},
};
inline bool inProfile(int profile, const std::string& id) {
    return profile >= 0 && profile < 4 && std::strstr(kProfiles[profile].ids, (" " + id + " ").c_str());
}
inline int modsOn(const State& s) {
    int n = 0;
    for (const auto& m : s.mods) n += m.on;
    return n;
}
inline void applyProfile(State& s) {
    for (auto& m : s.mods) m.on = inProfile(s.profile, m.id);
}
// The tour has a page for every switched-on mod there is something to say about: the assistant's own text for a
// built-in mod, else the summary from the mod's manifest. The order is the list's order and does not change.
inline bool hasTour(const ModInfo& m) { return modText(m.id) || !m.summary.empty(); }
inline int nextTour(const State& s, int from, int dir) {  // the next such mod from FROM on, or -1
    for (int i = from; i >= 0 && i < static_cast<int>(s.mods.size()); i += dir)
        if (s.mods[i].on && hasTour(s.mods[i])) return i;
    return -1;
}
inline void tourPlace(const State& s, int& at, int& count) {  // "2 of 5"
    at = count = 0;
    for (int i = 0; i < static_cast<int>(s.mods.size()); ++i)
        if (s.mods[i].on && hasTour(s.mods[i])) {
            if (i == s.tour) at = count;
            ++count;
        }
}
inline void turnTo(State& s, int page) {  // to another page, with the focus where that page starts
    s.page = page;
    s.sel = page == PROFILE ? std::clamp(s.profile, 0, 3) : page == SEE ? std::min(3, vhlayout::setOf(s.hud.choice)) : 0;
}

// ---- colours, measures, the font -------------------------------------------------------------------------------
constexpr uint32_t col(uint32_t rgb, uint32_t alpha = 0xFF) { return (rgb << 8) | alpha; }
constexpr uint32_t kBg = col(vhslate::kBg), kBar = col(vhslate::kBar), kSurface = col(vhslate::kSurface), kRaised = col(vhslate::kRaised),
                   kTint = col(vhslate::kTint), kLine = col(vhslate::kLine), kLineHot = col(vhslate::kLineHot), kText = col(vhslate::kText),
                   kText2 = col(vhslate::kText2), kText3 = col(vhslate::kText3), kMint = col(vhslate::kMint),
                   kMintHot = col(vhslate::kMintHot), kMintDim = col(vhslate::kMintDim), kInk = col(vhslate::kInk),
                   kAmber = col(vhslate::kAmber), kRed = col(vhslate::kRed);
constexpr float kAspect = 9.f / 16.f;           // one screen height in screen widths: the screen is laid out for 16:9
constexpr float kTop = 0.076f, kFoot = 0.918f;  // where the top bar ends and the footer starts
constexpr float kL = 0.14f, kR = 0.86f;         // the content's column
constexpr float kActY = 0.806f;                 // the action row
constexpr float kRad = 3.14159265f / 180.f;
// The overlay writes in Segoe UI Semibold. A text's top is Y; its capitals reach from 0.379 to 1.079 sizes below it.
constexpr float kCapMid = 0.729f;
using vhfont::advance;  // the font's widths: font_widths.h (2026-12-22: the menu measures with them too)
using vhfont::nextChar;
inline float textWidth(const char* s, float size) {  // as a fraction of the screen's width
    float sizes = 0;
    for (const char* p = s; *p;) sizes += advance(nextChar(p));
    return sizes * size * kAspect;
}
inline void countCut(const Canvas& c) {
    if (c.cuts) ++*c.cuts;
}
// The text as it is when it fits into WIDTH, else cut between two characters, with "…" at its end (font_widths.h).
inline std::string shortened(const std::string& s, float width, float size) { return vhfont::cut(s, size * kAspect, width); }
// One line of text with the middle of its capitals on Y_MID. With WIDTH it is made to fit: a little smaller first,
// and cut only if that is not enough (the test counts cuts: a translation that is too long shows up there).
inline void label(const Canvas& c, const char* text, float x, float yMid, float size, uint32_t rgba, int align = 0, float width = 0.f) {
    if (width > 0.f) {
        const float w = textWidth(text, size);
        if (w > width) {
            size = std::max(size * 0.86f, size * width / w);
            if (textWidth(text, size) > width * 1.001f) {
                countCut(c);
                c.text(shortened(text, width, size).c_str(), x, yMid - kCapMid * size, size, rgba, align);
                return;
            }
        }
    }
    c.text(text, x, yMid - kCapMid * size, size, rgba, align);
}
using vhfit::wrapBox, vhfit::wrapWords;  // text_fit.h
inline std::vector<std::string> wrap(const std::string& s, float width, float size) {
    return wrapWords(s, width, [size](const std::string& t) { return textWidth(t.c_str(), size); });
}
// Wrapped text from the top Y on; returns the top for what follows. MOST lines at most (0: as many as it takes).
inline float para(const Canvas& c, const std::string& s, float x, float y, float width, float size, uint32_t rgba, int align = 0, int most = 0) {
    auto lines = wrap(s, width, size);
    if (most > 0 && static_cast<int>(lines.size()) > most) {
        countCut(c);
        lines.resize(static_cast<size_t>(most));
        lines.back() = vhfont::cutOpen(lines.back(), size * kAspect, width);
    }
    for (const auto& l : lines) {
        c.text(l.c_str(), align == 1 ? x + width / 2 : x, y, size, rgba, align);
        y += size * 1.42f;
    }
    return y;
}

// ---- shapes ----------------------------------------------------------------------------------------------------
inline bool inside(const Input& in, float x, float y, float w, float h) {
    return in.mouse && in.mx >= x && in.mx <= x + w && in.my >= y && in.my <= y + h;
}
inline void box(const Canvas& c, float x, float y, float w, float h, float radius, uint32_t rgba) {  // radius in screen heights
    if (!c.poly || radius <= 0.f) return c.rect(x, y, w, h, rgba);
    const float ry = std::min(radius, h / 2), rx = std::min(ry * kAspect, w / 2);
    float pts[64];
    int n = 0;
    const float cx[4] = {x + w - rx, x + rx, x + rx, x + w - rx}, cy[4] = {y + h - ry, y + h - ry, y + ry, y + ry};
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i <= 6; ++i) {
            const float a = (k * 90.f + i * 15.f) * kRad;
            pts[n++] = cx[k] + std::cos(a) * rx;
            pts[n++] = cy[k] + std::sin(a) * ry;
        }
    c.poly(pts, n / 2, rgba);
}
// A matt surface with a fine outline. Both colours are opaque: the outline is the larger shape underneath.
inline void edged(const Canvas& c, float x, float y, float w, float h, float radius, uint32_t line, uint32_t fill, float thick = vhslate::kHair) {
    box(c, x, y, w, h, radius, line);
    box(c, x + thick * kAspect, y + thick, w - 2 * thick * kAspect, h - 2 * thick, std::max(0.f, radius - thick), fill);
}
inline void line(const Canvas& c, float x1, float y1, float x2, float y2, float thick, uint32_t rgba) {  // thick in screen heights
    if (!c.poly) return;
    const float dx = (x2 - x1) / kAspect, dy = y2 - y1, len = std::hypot(dx, dy);
    if (len < 1e-6f) return;
    const float ux = dx / len * thick / 2, uy = dy / len * thick / 2;  // half a thickness further at both ends: corners close
    const float p[8] = {x1 + (-ux - uy) * kAspect, y1 - uy + ux, x1 + (-ux + uy) * kAspect, y1 - uy - ux,
                        x2 + (ux + uy) * kAspect,  y2 + uy - ux, x2 + (ux - uy) * kAspect,  y2 + uy + ux};
    c.poly(p, 4, rgba);
}
inline void disc(const Canvas& c, float cx, float cy, float r, uint32_t rgba) {
    if (!c.poly) return c.rect(cx - r * kAspect, cy - r, 2 * r * kAspect, 2 * r, rgba);
    float p[40];
    for (int i = 0; i < 20; ++i) {
        p[2 * i] = cx + std::cos(i * 18.f * kRad) * r * kAspect;
        p[2 * i + 1] = cy + std::sin(i * 18.f * kRad) * r;
    }
    c.poly(p, 20, rgba);
}
inline void tick(const Canvas& c, float cx, float cy, float size, uint32_t rgba, float thick) {
    const float h = size / 2;
    line(c, cx - 0.50f * h * kAspect, cy + 0.04f * h, cx - 0.12f * h * kAspect, cy + 0.42f * h, thick, rgba);
    line(c, cx - 0.12f * h * kAspect, cy + 0.42f * h, cx + 0.56f * h * kAspect, cy - 0.38f * h, thick, rgba);
}
// Plain line icons, drawn into a square of SIZE around the centre.
inline void icon(const Canvas& c, int which, float cx, float cy, float size, uint32_t rgba, float thick = 0.0024f) {
    if (!c.poly) return;
    const float h = size / 2;
    const auto L = [&](float u1, float v1, float u2, float v2) { line(c, cx + u1 * h * kAspect, cy + v1 * h, cx + u2 * h * kAspect, cy + v2 * h, thick, rgba); };
    const auto P = [&](std::initializer_list<float> uv, bool closed) {
        const float* p = uv.begin();
        const int n = static_cast<int>(uv.size() / 2);
        for (int i = 0; i + 1 < n; ++i) L(p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3]);
        if (closed && n > 2) L(p[2 * n - 2], p[2 * n - 1], p[0], p[1]);
    };
    const auto O = [&](float u, float v, float r, int steps) {
        for (int i = 0; i < steps; ++i) {
            const float a = i * 360.f / steps * kRad, b = (i + 1) * 360.f / steps * kRad;
            L(u + std::cos(a) * r, v + std::sin(a) * r, u + std::cos(b) * r, v + std::sin(b) * r);
        }
    };
    switch (which) {
        case I_FLASK:
            P({-0.24f, -0.82f, -0.24f, -0.18f, -0.72f, 0.78f, 0.72f, 0.78f, 0.24f, -0.18f, 0.24f, -0.82f}, false);
            L(-0.40f, -0.82f, 0.40f, -0.82f), L(-0.48f, 0.30f, 0.48f, 0.30f);
            break;
        case I_DISK:
            P({-0.78f, -0.78f, 0.46f, -0.78f, 0.78f, -0.46f, 0.78f, 0.78f, -0.78f, 0.78f}, true);
            P({-0.36f, -0.78f, -0.36f, -0.28f, 0.30f, -0.28f, 0.30f, -0.78f}, false);
            P({-0.46f, 0.78f, -0.46f, 0.14f, 0.46f, 0.14f, 0.46f, 0.78f}, false);
            break;
        case I_KEYCAP:
            P({-0.60f, -0.82f, 0.60f, -0.82f, 0.82f, -0.60f, 0.82f, 0.60f, 0.60f, 0.82f, -0.60f, 0.82f, -0.82f, 0.60f, -0.82f, -0.60f}, true);
            break;
        case I_STAR:
            for (int k = 0; k < 10; ++k) {
                const float a = (-90.f + k * 36.f) * kRad, b = (-90.f + (k + 1) * 36.f) * kRad;
                const float ra = k % 2 ? 0.40f : 0.92f, rb = k % 2 ? 0.92f : 0.40f;
                L(std::cos(a) * ra, std::sin(a) * ra + 0.06f, std::cos(b) * rb, std::sin(b) * rb + 0.06f);
            }
            break;
        case I_BOLT: P({0.18f, -0.88f, -0.50f, 0.12f, -0.02f, 0.12f, -0.18f, 0.88f, 0.50f, -0.12f, 0.02f, -0.12f}, true); break;
        case I_GEM:
            P({-0.46f, -0.64f, 0.46f, -0.64f, 0.84f, -0.14f, 0.f, 0.78f, -0.84f, -0.14f}, true);
            L(-0.84f, -0.14f, 0.84f, -0.14f), L(-0.46f, -0.64f, -0.26f, -0.14f), L(0.46f, -0.64f, 0.26f, -0.14f);
            L(-0.26f, -0.14f, 0.f, 0.78f), L(0.26f, -0.14f, 0.f, 0.78f);
            break;
        case I_LIST:
            for (int k = -1; k <= 1; ++k) L(-0.80f, k * 0.54f, -0.62f, k * 0.54f), L(-0.30f, k * 0.54f, 0.80f, k * 0.54f);
            break;
        case I_CUBE:
            P({0.f, -0.84f, 0.74f, -0.42f, 0.74f, 0.42f, 0.f, 0.84f, -0.74f, 0.42f, -0.74f, -0.42f}, true);
            L(0.f, 0.f, -0.74f, -0.42f), L(0.f, 0.f, 0.74f, -0.42f), L(0.f, 0.f, 0.f, 0.84f);
            break;
        case I_SLIDERS: {
            const float knob[3] = {0.32f, -0.36f, 0.08f};
            for (int k = 0; k < 3; ++k) {
                const float v = (k - 1) * 0.56f;
                L(-0.82f, v, knob[k] - 0.20f, v), L(knob[k] + 0.20f, v, 0.82f, v);
                O(knob[k], v, 0.20f, 10);
            }
            break;
        }
        default:  // I_INFO
            O(0.f, 0.f, 0.84f, 24);
            L(0.f, -0.08f, 0.f, 0.44f), L(0.f, -0.46f, 0.f, -0.40f);
            break;
    }
}

}  // namespace vhlaunchui
#include "launch_look.h"  // the refined look: measures, soft surfaces, rings, the ground, fitting and motion
namespace vhlaunchui {

// ---- the parts every page is built from ------------------------------------------------------------------------
// The keyboard's focus: a mint ring around the thing, with a gap. A real ring: it needs no colour under it any more.
inline void focusRing(const Canvas& c, float x, float y, float w, float h, float radius, uint32_t = 0) {
    const float g = 0.0050f, t = vhslate::kFocus;
    ring(c, x - (g + t) * kAspect, y - (g + t), w + 2 * (g + t) * kAspect, h + 2 * (g + t), radius + g + t, t, kMint);
}
enum Kind { PRIMARY, SECONDARY, GHOST };
// A button, a pill; true when it was clicked. PRIMARY is the one mint action of a page, SECONDARY a quiet raised one,
// GHOST only text. Under the pointer it grows lighter, held it goes darker and lies flat.
inline bool button(const Canvas& c, const Input& in, float x, float y, float w, float h, const char* text, Kind kind, bool focus = false,
                   uint32_t under = kBg) {
    const bool hot = inside(in, x, y, w, h), down = hot && in.held;
    const float r = h / 2;
    if (focus) focusRing(c, x, y, w, h, r, under);
    if (kind == PRIMARY) {
        if (!down) shadow(c, x, y, w, h, r, hot ? 0.017f : 0.011f);
        const uint32_t fill = down ? kMintDown : hot ? kMintHot : kMint;
        rounded(c, x, y, w, h, r, shapecore::blend(fill, 0xFFFFFFFF, 0.40f));
        rounded(c, x, y + vhslate::kHair, w, h - vhslate::kHair, r, fill);
    } else if (kind == SECONDARY) {
        surface(c, x, y, w, h, r, down ? kSurface : hot ? kLift : kRaised, down ? 0.f : 0.008f);
    } else if (hot) {
        rounded(c, x, y, w, h, r, seen(kText, down ? 0x0C : 0x16));
    }
    label(c, text, x + w / 2, y + h / 2, std::min(0.030f, h * 0.36f), kind == PRIMARY ? kInk : kind == GHOST && !hot ? kText2 : kText, 1,
          w - 0.026f);
    return hot && in.click;
}
inline float buttonWidth(const char* text, float h, float least) {  // wide enough for its text
    return std::max(least, textWidth(text, std::min(0.030f, h * 0.36f)) + 0.056f);
}
inline void checkbox(const Canvas& c, float x, float yMid, float size, bool on, bool hot, bool focus, uint32_t under) {
    const float w = size * kAspect, y = yMid - size / 2, r = size * 0.30f;
    if (focus) focusRing(c, x, y, w, size, r, under);
    if (on) {
        rounded(c, x, y, w, size, r, hot ? kMintHot : kMint);
        tick(c, x + w / 2, yMid, size * 0.80f, kInk, 0.0028f);
    } else {
        rounded(c, x, y, w, size, r, kDeep);
        ring(c, x, y, w, size, r, 0.0018f, hot ? kText2 : kText3);
    }
}
// A switch for on and off: the knob at the right and the track mint when it is on.
inline void toggle(const Canvas& c, float right, float yMid, bool on, bool hot) {
    const float h = 0.032f, w = h * 1.80f * kAspect, x = right - w, y = yMid - h / 2, knob = h / 2 - 0.0045f;
    if (on) rounded(c, x, y, w, h, h / 2, hot ? kMintHot : kMint);
    else well(c, x, y, w, h, h / 2), ring(c, x, y, w, h, h / 2, 0.0016f, hot ? kText2 : kText3);
    disc(c, on ? x + w - h / 2 * kAspect : x + h / 2 * kAspect, yMid, knob, on ? kInk : hot ? kText2 : kQuiet);
}
// A card that can be chosen; true while the pointer is on it. CHOSEN: the tinted surface, a tick and a mint ring.
// FOCUS: the keyboard's ring around it, with a gap. The pointer alone only raises the surface.
inline bool card(const Canvas& c, const Input& in, float x, float y, float w, float h, bool chosen, bool focus) {
    const bool hot = inside(in, x, y, w, h);
    const float r = look::kRoundCard;
    surface(c, x, y, w, h, r, chosen ? kTint : hot ? kRaised : kSurface, hot || chosen ? 0.020f : 0.012f);
    if (focus) focusRing(c, x, y, w, h, r);
    else if (chosen) ring(c, x, y, w, h, r, 0.0022f, kMint);
    if (chosen) {
        const float cx = x + w - 0.034f * kAspect, cy = y + 0.034f;
        disc(c, cx, cy, 0.0125f, kMint);
        tick(c, cx, cy, 0.017f, kInk, 0.0026f);
    }
    return hot;
}
inline void panel(const Canvas& c, float x, float y, float w, float h) {  // a card that only holds things
    surface(c, x, y, w, h, look::kRoundCard, kSurface);
}
inline void chip(const Canvas& c, float cx, float yMid, const char* text, uint32_t rgba, uint32_t = 0) {  // a small mark: its colour, thin, behind its text
    const float size = 0.0155f, w = textWidth(text, size) + 0.026f, h = 0.030f;
    rounded(c, cx - w / 2, yMid - h / 2, w, h, h / 2, seen(rgba, 0x22));
    label(c, text, cx, yMid, size, rgba, 1);
}
// A note with the "i" in front: centred on X as a whole.
inline void note(const Canvas& c, const char* text, float x, float yMid, uint32_t rgba, float width) {
    const float size = 0.0175f, iw = 0.030f * kAspect;
    const std::string line = shortened(text, width - iw, size);
    if (line != text) countCut(c);
    const float w = textWidth(line.c_str(), size) + iw, left = x - w / 2;
    icon(c, I_INFO, left + 0.010f * kAspect, yMid, 0.019f, rgba, 0.0018f);
    label(c, line.c_str(), left + iw, yMid, size, rgba, 0);
}
// The name as a wordmark: its five letters set wide apart. ALIGN 0: from x, 1: centred on x.
inline void wordmark(const Canvas& c, float x, float yMid, float size, uint32_t rgba, float track, int align) {
    static const char* const letters[5] = {"V", "I", "N", "C", "\xC3\x98"};
    float w[5], total = 0;
    for (int i = 0; i < 5; ++i) w[i] = textWidth(letters[i], size), total += w[i];
    const float gap = track * size * kAspect;
    float at = align == 1 ? x - (total + 4 * gap) / 2 : x;
    for (int i = 0; i < 5; ++i) {
        c.text(letters[i], at + w[i] / 2, yMid - kCapMid * size, size, rgba, 1);
        at += w[i] + gap;
    }
}
inline void pointer(const Canvas& c, const Input& in) {  // our own: the game may hide the system's
    if (!in.mouse || !c.poly) return;
    const float o[6] = {in.mx - 0.0012f, in.my - 0.003f, in.mx + 0.0135f, in.my + 0.0165f, in.mx - 0.0012f, in.my + 0.027f};
    const float p[6] = {in.mx, in.my, in.mx + 0.011f, in.my + 0.0145f, in.mx, in.my + 0.022f};
    c.poly(o, 3, 0x000000B0);
    c.poly(p, 3, kText);
}

// The ground. The calm start screen is plain slate. Else the assistant's pages lie on a quiet blend, and the language,
// home and loading pages get the mood: a picture beside the menu, darkened, or the drawn coast at night
// (launch_look.h). C is the real canvas, not a fitted one.
inline void background(const Canvas& c, const State& s) {
    c.rect(0.f, 0.f, 1.f, 1.f, kBg);
    if (s.calm) return;
    if (s.page != LANG && s.page != HOME && s.page != COVER) return slate(c, s.wide);
    if (c.hasBack) {
        c.image(0, 0.f, 0.f, 1.f, 1.f, 1.f);
        c.rect(0.f, 0.f, 1.f, 1.f, col(vhslate::kBg, 0x8C));
    } else {
        coast(c, s.wide);
    }
}
inline const char* const kLangName[kLangs] = {"English", "Deutsch", "Espa\xC3\xB1ol"};
inline const char* const kLangShort[kLangs] = {"EN", "DE", "ES"};

// The assistant's steps as the top bar counts them: the tour belongs to the mods' step.
constexpr int kSteps = 7;
inline int stepOf(int page) {
    return page == WELCOME ? 0 : page == SEE ? 1 : page == PLACE ? 2 : page == PROFILE ? 3 : page == MODS || page == TOUR ? 4 : page == SETTINGS ? 5 : page == SUMMARY ? 6 : -1;
}
// The top bar, the same on every page: the name at the left, where the assistant is in the middle, the languages
// and the beta mark at the right. No line under it: it melts into the ground (a plain band on the calm screen).
inline Action topBar(const Canvas& c, State& s, const Input& in) {
    Action act = NONE;
    g_plainBars = s.calm;  // the footer that follows is of the same kind
    barGround(c, true, s.calm);
    const float mid = kTop / 2;
    wordmark(c, 0.028f, mid, 0.027f, kText, 0.32f, 0);
    const int step = stepOf(s.page);
    if (step >= 0) {
        std::string where;
        if (s.page == TOUR) {
            int at = 0, count = 0;
            tourPlace(s, at, count);
            where = std::string(T(s, "Tour")) + "  \xC2\xB7  " + std::to_string(at + 1) + " " + T(s, "of") + " " + std::to_string(count);
        } else {
            where = std::string(T(s, "Step")) + " " + std::to_string(step + 1) + " " + T(s, "of") + " " + std::to_string(kSteps);
        }
        // the steps as small pills, the one you are on longer; they and their words stand in the middle as one
        const float w = 0.024f, now = 0.046f, gap = 0.007f, th = 0.0060f, space = 0.016f, most = 0.13f;
        const float words = std::min(most, textWidth(where.c_str(), look::kCaption));
        float x = 0.5f - ((kSteps - 1) * (w + gap) + now + space + words) / 2;
        for (int i = 0; i < kSteps; ++i) {
            const float sw = i == step ? now : w;
            rounded(c, x, mid - th / 2, sw, th, th / 2, i == step ? kMint : i < step ? kMintDim : kLine);
            x += sw + gap;
        }
        label(c, where.c_str(), x - gap + space, mid, look::kCaption, kText2, 0, most);
    }
    const std::string beta = s.version + " PREVIEW ALPHA";
    const float bw = textWidth(beta.c_str(), 0.0155f) + 0.024f, bh = 0.032f, bx = 0.972f - bw;
    rounded(c, bx, mid - bh / 2, bw, bh, bh / 2, seen(kAmber, 0x22));
    label(c, beta.c_str(), bx + bw / 2, mid, 0.0155f, kAmber, 1);
    if (s.page != LANG) {  // the languages: one track, the chosen one raised in it (not the colour alone)
        const float w = 0.034f, h = 0.036f, pad = 0.0035f;
        float x = bx - 0.016f - pad * kAspect;
        well(c, x - kLangs * w - pad * kAspect, mid - h / 2 - pad, kLangs * w + 2 * pad * kAspect, h + 2 * pad, h / 2 + pad);
        for (int l = kLangs - 1; l >= 0; --l) {
            x -= w;
            const bool hot = inside(in, x, mid - 0.022f, w, 0.044f), on = l == s.lang;
            if (on) surface(c, x, mid - h / 2, w, h, h / 2, kLift, 0.f);
            else if (hot) rounded(c, x, mid - h / 2, w, h, h / 2, seen(kText, 0x14));
            label(c, kLangShort[l], x + w / 2, mid, 0.0160f, on ? kMint : hot ? kText : kText2, 1);
            if (hot && in.click && !on) s.lang = l, act = LANG_CHANGED;
        }
    }
    return act;
}
// The footer, the same on every page: which keys do what, at the right, each key on a small cap. It stands while
// the page above it arrives.
struct Hint {
    const char* key;
    const char* what;
};
inline void footer(const Canvas& c, std::initializer_list<Hint> hints) {
    const Still still;
    barGround(c, false, g_plainBars);
    const float mid = (kFoot + 1.f) / 2, size = look::kCaption;
    const Hint* h = hints.begin();
    float x = 0.972f;
    for (int i = static_cast<int>(hints.size()) - 1; i >= 0; --i) {
        label(c, h[i].what, x, mid, size, kText2, 2);
        x -= textWidth(h[i].what, size) + 0.008f;
        x -= keyCap(c, h[i].key, x, mid) + 0.022f;
    }
}
// A page's headline and its one sentence.
inline void head(const Canvas& c, const char* title, const char* sub) {
    label(c, title, 0.5f, 0.150f, look::kH1, kText, 1, 0.84f);
    if (sub && *sub) label(c, sub, 0.5f, 0.205f, look::kBody, kText2, 1, 0.84f);
}
// The action row, the same on every page of the assistant: Back at the left, the page's main action at the right.
// Returns -1, 0 or +1. Esc is Back; Enter is the main action unless the page says otherwise.
inline int actions(const Canvas& c, const Input& in, const State& s, const char* next, bool focusNext, bool enter = true) {
    int go = 0;
    if (button(c, in, kL, kActY, 0.125f, vhslate::kButton, T(s, "Back"), SECONDARY) || in.esc) go = -1;
    const float w = buttonWidth(next, vhslate::kButton, 0.20f);
    if (button(c, in, kR - w, kActY, w, vhslate::kButton, next, PRIMARY, focusNext) || (enter && in.enter)) go = 1;
    return go;
}

// ---- the pages -------------------------------------------------------------------------------------------------
inline Action pageLang(const Canvas& c, State& s, const Input& in) {
    label(c, "Choose your language", 0.5f, 0.212f, look::kH1, kText, 1);
    label(c, "W\xC3\xA4hle deine Sprache   \xC2\xB7   Elige tu idioma", 0.5f, 0.272f, look::kBody, kText2, 1);
    static const char* const go[kLangs] = {"Continue in English", "Weiter auf Deutsch", "Continuar en espa\xC3\xB1ol"};
    if (in.left || in.up) s.sel = (s.sel + kLangs - 1) % kLangs;
    if (in.right || in.down) s.sel = (s.sel + 1) % kLangs;
    s.sel = std::clamp(s.sel, 0, kLangs - 1);
    int chosen = in.enter ? s.sel : -1;
    const float w = 0.196f, h = 0.232f, gap = look::kGap, x0 = 0.5f - (3 * w + 2 * gap) / 2, y = 0.362f;
    for (int l = 0; l < kLangs; ++l) {
        const float x = x0 + l * (w + gap);
        const bool on = s.sel == l;  // here the arrows move the choice itself
        const bool hot = card(c, in, x, y, w, h, on, on);
        const float bw = 0.104f * kAspect, bh = 0.040f;  // the language's mark, a pill
        if (on) rounded(c, x + w / 2 - bw / 2, y + 0.040f, bw, bh, bh / 2, seen(kMint, 0x2E));
        else well(c, x + w / 2 - bw / 2, y + 0.040f, bw, bh, bh / 2);
        label(c, kLangShort[l], x + w / 2, y + 0.060f, look::kSmall, on ? kText : kText2, 1);
        label(c, kLangName[l], x + w / 2, y + 0.134f, look::kLead, kText, 1);
        label(c, go[l], x + w / 2, y + 0.184f, look::kCaption, on ? kMint : kQuiet, 1, w - 0.02f);
        if (hot && in.click) chosen = l;
    }
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Select")}});
    if (chosen < 0) return NONE;
    s.lang = chosen, s.firstLang = false;
    turnTo(s, HOME);
    return LANG_CHANGED;
}

inline Action pageHome(const Canvas& c, State& s, const Input& in) {
    const bool first = !s.setupDone;
    if (in.down) ++s.sel;
    if (in.up) --s.sel;
    s.sel = std::clamp(s.sel, 0, 2);
    int fire = in.enter || (in.space && s.sel == 2) ? s.sel : -1;  // 0 the main action, 1 the second one, 2 the tick
    wordmark(c, 0.5f, first ? 0.285f : 0.268f, 0.105f, kText, 0.46f, 1);
    label(c, T(s, "Your Vice City, your rules"), 0.5f, first ? 0.398f : 0.378f, 0.032f, kText, 1, 0.80f);
    const char* hero = first ? T(s, "Set up your experience") : T(s, "Start");
    const float hh = 0.086f, hw = buttonWidth(hero, hh, first ? 0.31f : 0.24f), hy = first ? 0.488f : 0.458f;
    if (button(c, in, 0.5f - hw / 2, hy, hw, hh, hero, PRIMARY, s.sel == 0)) fire = 0;
    const char* trouble = s.saveFailed  ? T(s, "Saving failed: a file beside the menu could not be written. See the log for details.")
                          : s.modsLate ? T(s, "The menu is already running: switch the mods there (F4 > MODS).")
                                       : nullptr;
    if (first) {
        const char* skip = T(s, "Skip: just the menu");
        const float sw = buttonWidth(skip, 0.054f, 0.20f);
        if (button(c, in, 0.5f - sw / 2, 0.604f, sw, 0.054f, skip, GHOST, s.sel == 1)) fire = 1;
        para(c, T(s, "For everyone who only wants the pure menu with its cheats: no mod is started."), 0.25f, 0.672f, 0.50f, look::kCaption, kText2, 1, 2);
        if (trouble) note(c, trouble, 0.5f, 0.775f, s.saveFailed ? kRed : kAmber, 0.80f);
    } else {
        const std::string line = std::string(T(s, "Saved setup")) + ":  " + (s.profile >= 0 ? T(s, kProfiles[s.profile].name) : T(s, "Your own choice")) +
                                 "   \xC2\xB7   " + std::to_string(modsOn(s)) + " " + T(s, "mods on");
        label(c, line.c_str(), 0.5f, 0.590f, look::kBody, kText2, 1, 0.80f);
        const char* again = T(s, "Set up your experience again");
        const float aw = buttonWidth(again, 0.056f, 0.26f);
        if (button(c, in, 0.5f - aw / 2, 0.630f, aw, 0.056f, again, SECONDARY, s.sel == 1)) fire = 1;
        if (trouble) note(c, trouble, 0.5f, 0.728f, s.saveFailed ? kRed : kAmber, 0.80f);
        else if (s.saved) note(c, T(s, "Saved. Start loads your game with these settings."), 0.5f, 0.728f, kMint, 0.80f);
        else if (s.newVersion) note(c, T(s, "New version: have a look at the setup again."), 0.5f, 0.728f, kAmber, 0.80f);
    }
    // the footer holds the switch for this screen
    footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Close")}});
    const char* every = T(s, "Show this screen at every start");
    const float bx = 0.028f, bm = (kFoot + 1.f) / 2, bs = 0.026f, tx = bx + bs * kAspect + 0.010f;
    const bool hot = inside(in, bx - 0.006f, bm - 0.026f, tx - bx + textWidth(every, 0.0185f) + 0.014f, 0.052f);
    checkbox(c, bx, bm, bs, s.show, hot, s.sel == 2, kBar);
    label(c, every, tx, bm, look::kSmall, hot ? kText : kText2, 0, 0.40f);
    if (hot && in.click) fire = 2;
    Action act = NONE;
    if (fire == 0) {
        if (first) turnTo(s, WELCOME);
        else act = START;
    } else if (fire == 1) {
        if (first) {
            s.profile = 3, applyProfile(s);
            s.setupDone = true, s.newVersion = false;
            act = SKIP;
        } else {
            s.saved = false, s.saveFailed = false, s.modsLate = false;
            turnTo(s, WELCOME);
        }
    } else if (fire == 2) {
        s.show = !s.show, s.sel = 2;
        act = PREFS;
    } else if (in.esc) {
        act = CLOSE;
    }
    return act;
}

inline void pageWelcome(const Canvas& c, State& s, const Input& in) {
    head(c, T(s, "Welcome to VINC\xC3\x98"), T(s, "A mod menu and a set of built-in mods for your game."));
    const char* const names[3] = {"PREVIEW ALPHA", "SAVE", "F4"};
    const char* const texts[3] = {T(s, "The built-in mods are still in testing. Not every one has been played through in the game yet."),
                                  T(s, "Back up your save before you play. Some mods write money, garages or the bank into it."),
                                  T(s, "In the game, F4 opens the menu. This screen gives the game its input back when you start.")};
    const int icons[3] = {I_FLASK, I_DISK, I_KEYCAP};
    const float gap = look::kGap, w = (kR - kL - 2 * gap) / 3, y = 0.262f, h = 0.372f;
    for (int k = 0; k < 3; ++k) {
        const float x = kL + k * (w + gap);
        panel(c, x, y, w, h);
        disc(c, x + w / 2, y + 0.092f, 0.052f, shapecore::blend(kSurface, kMint, 0.13f));  // the icon on a round ground
        icon(c, icons[k], x + w / 2, y + 0.092f, 0.050f, kMint, 0.0024f);
        if (k == 2) label(c, "F4", x + w / 2, y + 0.092f, 0.0160f, kMint, 1);
        label(c, names[k], x + w / 2, y + 0.182f, look::kTitle, kText, 1);
        para(c, texts[k], x + look::kPad, y + 0.214f, w - 2 * look::kPad, look::kSmall, kText2, 1, 5);
    }
    para(c, T(s, "Nothing is final: every mod and every setting can be changed in the menu at any time, without a restart."), 0.17f, 0.672f,
         0.66f, look::kSmall, kText2, 1, 3);
    const int go = actions(c, in, s, T(s, "Continue"), true);
    footer(c, {{"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go > 0) turnTo(s, SEE);
    if (go < 0) turnTo(s, HOME);
}
}  // namespace vhlaunchui
#include "launch_interface.h"
namespace vhlaunchui {

inline void pageProfile(const Canvas& c, State& s, const Input& in) {
    head(c, T(s, "What kind of game do you want?"), T(s, "Your choice proposes mods. You can change the list in the next step."));
    s.sel = std::clamp(s.sel, 0, 3);
    if (in.left && s.sel % 2 == 1) --s.sel;
    if (in.right && s.sel % 2 == 0) ++s.sel;
    if (in.up && s.sel >= 2) s.sel -= 2;
    if (in.down && s.sel < 2) s.sel += 2;
    const float gap = look::kGap, w = (kR - kL - gap) / 2, h = 0.232f, y0 = 0.258f;
    for (int p = 0; p < 4; ++p) {
        const Profile& pr = kProfiles[p];
        const float x = kL + (p % 2) * (w + gap), y = y0 + (p / 2) * (h + gap);
        const bool on = s.sel == p;  // the arrows move the choice itself; it becomes the profile when the page is left
        const bool hot = card(c, in, x, y, w, h, on, on);
        if (hot && in.click) s.sel = p;
        const float tile = 0.076f, tx = x + look::kPad, ty = y + 0.040f, left = tx + tile * kAspect + 0.020f, wide = x + w - 0.034f - left;
        if (on) rounded(c, tx, ty, tile * kAspect, tile, look::kRoundTile, shapecore::blend(kTint, kMint, 0.20f));
        else well(c, tx, ty, tile * kAspect, tile, look::kRoundTile);
        icon(c, pr.icon, tx + tile * kAspect / 2, ty + tile / 2, 0.040f, on ? kMint : kText2);
        label(c, T(s, pr.name), left, y + 0.062f, look::kTitle, kText, 0, wide);
        para(c, T(s, pr.desc), left, y + 0.094f, wide, look::kSmall, kText2, 0, 3);
        int n = 0;
        for (const auto& m : s.mods) n += inProfile(p, m.id);
        if (n > 0) {  // how many mods it proposes: a small pill
            const std::string count = std::to_string(n) + " " + T(s, n == 1 ? "mod" : "mods");
            const float cw = std::min(wide, textWidth(count.c_str(), look::kCaption) + 0.022f), ch = 0.030f, cy = y + h - 0.048f;
            if (on) rounded(c, left, cy - ch / 2, cw, ch, ch / 2, shapecore::blend(kTint, kMint, 0.20f));
            else well(c, left, cy - ch / 2, cw, ch, ch / 2);
            label(c, count.c_str(), left + cw / 2, cy, look::kCaption, on ? kText : kQuiet, 1, cw - 0.012f);
        }
    }
    const int go = actions(c, in, s, T(s, "Continue"), false);
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x91 \xE2\x86\x93 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go > 0) {
        if (s.profile != s.sel) s.profile = s.sel, applyProfile(s), hudMods(s);  // only a changed profile proposes anew: own ticks stay
        s.modPage = 0;
        turnTo(s, MODS);
    } else if (go < 0) {
        turnTo(s, PLACE);
    }
}

// What a mod's line says: the assistant's text for a built-in mod, else the manifest's summary, else the fallback.
inline const char* describe(const State& s, const ModInfo& m) {
    if (const ModText* mt = modText(m.id)) return T(s, mt->sum);
    return m.summary.empty() ? T(s, "Your own mod from the scripts folder.") : T(s, m.summary.c_str());
}
constexpr int kModsPerPage = 16;
inline void pageMods(const Canvas& c, State& s, const Input& in) {
    const std::string sub = s.profile >= 0 ? std::string(T(s, "Proposed for")) + " \"" + T(s, kProfiles[s.profile].name) + "\". " +
                                                 T(s, "Tick what you want. All of them are in testing.")
                                           : std::string(T(s, "Tick what you want. All of them are in testing."));
    head(c, T(s, "Choose your mods"), sub.c_str());
    const int total = static_cast<int>(s.mods.size()), pages = std::max(1, (total + kModsPerPage - 1) / kModsPerPage);
    s.modPage = std::clamp(s.modPage, 0, pages - 1);
    const auto shownOn = [&](int page) { return std::clamp(total - page * kModsPerPage, 0, kModsPerPage); };
    if (total > 0) {
        if (in.down) {
            if (s.sel + 1 < shownOn(s.modPage)) ++s.sel;
            else if (s.modPage + 1 < pages) ++s.modPage, s.sel = 0;
        }
        if (in.up) {
            if (s.sel > 0) --s.sel;
            else if (s.modPage > 0) --s.modPage, s.sel = kModsPerPage - 1;
        }
        if (in.right && s.modPage + 1 < pages) ++s.modPage;
        if (in.left && s.modPage > 0) --s.modPage;
    }
    const float rh = 0.0325f, py = 0.245f, ph = kModsPerPage * rh + 0.012f, pw = kR - kL;
    panel(c, kL, py, pw, ph);
    int turn = 0;  // the page buttons under the list
    if (pages > 1) {
        const float mid = kActY + vhslate::kButton / 2;
        const bool hotL = inside(in, 0.438f, mid - 0.026f, 0.034f, 0.052f), hotR = inside(in, 0.528f, mid - 0.026f, 0.034f, 0.052f);
        const bool canL = s.modPage > 0, canR = s.modPage + 1 < pages;
        surface(c, 0.438f, mid - 0.026f, 0.034f, 0.052f, 0.026f, hotL && canL ? (in.held ? kSurface : kLift) : kRaised, canL ? 0.006f : 0.f);
        surface(c, 0.528f, mid - 0.026f, 0.034f, 0.052f, 0.026f, hotR && canR ? (in.held ? kSurface : kLift) : kRaised, canR ? 0.006f : 0.f);
        label(c, "\xE2\x80\xB9", 0.455f, mid - 0.002f, 0.028f, canL ? kText : kText3, 1);
        label(c, "\xE2\x80\xBA", 0.545f, mid - 0.002f, 0.028f, canR ? kText : kText3, 1);
        label(c, (std::to_string(s.modPage + 1) + " / " + std::to_string(pages)).c_str(), 0.5f, mid, look::kSmall, kText, 1);
        if (in.click && hotL && canL) turn = -1;
        if (in.click && hotR && canR) turn = 1;
    }
    if (turn) s.modPage += turn;
    const int first = s.modPage * kModsPerPage, shown = shownOn(s.modPage);
    s.sel = std::clamp(s.sel, 0, std::max(0, shown - 1));
    const float right = kR - (pages > 1 ? 0.026f : 0.020f);
    for (int i = 0; i < shown; ++i) {
        ModInfo& m = s.mods[static_cast<size_t>(first + i)];
        const float y = py + 0.006f + i * rh, x = kL + 0.005f, w = pw - 0.010f - (pages > 1 ? 0.008f : 0.f);
        const bool hot = inside(in, x, y, w, rh);
        // no lines between them: the one under the pointer is raised, the one with the focus has the ring
        if (hot || s.sel == i) rounded(c, x, y + 0.0012f, w, rh - 0.0024f, look::kRoundRow, hot ? kRaised : shapecore::blend(kSurface, kRaised, 0.5f));
        if (s.sel == i) ring(c, x, y + 0.0012f, w, rh - 0.0024f, look::kRoundRow, vhslate::kFocus, kMint);
        checkbox(c, kL + 0.016f, y + rh / 2, 0.0205f, m.on, hot, false, kSurface);
        label(c, shortened(T(s, m.name.c_str()), 0.180f, look::kSmall).c_str(), kL + 0.044f, y + rh / 2, look::kSmall, m.on ? kText : kText2, 0);
        if (hudNeeds(s, m.id)) {  // a mod the chosen interface cannot do without says so, and what is missing when it is off
            const std::string says = std::string(m.on ? T(s, "Belongs to your interface:") : T(s, "Off: your interface then lacks")) + " ";
            const std::string why = says + hudPartsOf(s, m.id, says, right - (kL + 0.240f));
            label(c, shortened(why, right - (kL + 0.240f), look::kCaption).c_str(), kL + 0.240f, y + rh / 2, look::kCaption, m.on ? kMint : kAmber, 0);
        } else {
            label(c, shortened(describe(s, m), right - (kL + 0.240f), look::kCaption).c_str(), kL + 0.240f, y + rh / 2, look::kCaption, kText2, 0);
        }
        if (hot && in.click) m.on = !m.on, s.sel = i;
        else if (s.sel == i && in.space) m.on = !m.on;
    }
    if (pages > 1) {  // where this page is in the list
        const float tx = kR - 0.012f, ty = py + 0.014f, th = ph - 0.028f;
        rounded(c, tx, ty, 0.0030f, th, 0.003f, kDeep);
        rounded(c, tx, ty + th * s.modPage / pages, 0.0030f, th / pages, 0.003f, kText3);
    }
    if (!total) {
        label(c, T(s, "No mods were found in the scripts folder."), 0.5f, py + ph / 2 - 0.020f, look::kTitle, kText, 1, pw - 0.06f);
        label(c, T(s, "The menu works without them. Mods can be added at any time."), 0.5f, py + ph / 2 + 0.024f, look::kSmall, kText2, 1, pw - 0.06f);
    } else {
        const std::string count = std::to_string(modsOn(s)) + " " + T(s, "of") + " " + std::to_string(total) + " " + T(s, "on");
        label(c, count.c_str(), kL + 0.145f, kActY + vhslate::kButton / 2, look::kSmall, kText2, 0, 0.14f);
    }
    const int go = actions(c, in, s, T(s, "Continue"), false);
    if (pages > 1)
        footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {T(s, "Space"), T(s, "Toggle")}, {"\xE2\x86\x90 \xE2\x86\x92", T(s, "Page")},
                   {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    else
        footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {T(s, "Space"), T(s, "Toggle")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go > 0) {
        s.tour = nextTour(s, 0, 1);  // the tour's list is made now, from the final ticks
        turnTo(s, s.tour >= 0 ? TOUR : SETTINGS);
    } else if (go < 0) {
        turnTo(s, PROFILE);
    }
}

inline bool tourValid(const State& s) {
    return s.tour >= 0 && s.tour < static_cast<int>(s.mods.size()) && s.mods[static_cast<size_t>(s.tour)].on && hasTour(s.mods[static_cast<size_t>(s.tour)]);
}
inline void pageTour(const Canvas& c, State& s, const Input& in) {
    const ModInfo& m = s.mods[static_cast<size_t>(s.tour)];
    const ModText* mt = modText(m.id);
    head(c, T(s, "How your mods work"), T(s, "One page for each mod you switched on."));
    const float py = 0.245f, ph = 0.532f, tw = 0.200f, px = kL + tw + look::kGap, pw = kR - px;
    // the mod's tile: a neutral mark, its name, and where it stands
    panel(c, kL, py, tw, ph);
    const auto nameLines = wrap(T(s, m.name.c_str()), tw - 0.03f, 0.028f);
    const float tile = 0.150f, block = tile + 0.040f + nameLines.size() * 0.042f + 0.050f;
    float ny = py + (ph - block) / 2;
    well(c, kL + tw / 2 - tile * kAspect / 2, ny, tile * kAspect, tile, look::kRoundTile + 0.004f);
    icon(c, I_CUBE, kL + tw / 2, ny + tile / 2, 0.078f, kMint, 0.0028f);
    ny += tile + 0.040f;
    for (const auto& l : nameLines) {
        label(c, l.c_str(), kL + tw / 2, ny + 0.018f, 0.028f, kText, 1, tw - 0.02f);
        ny += 0.042f;
    }
    chip(c, kL + tw / 2, ny + 0.030f, T(s, "In testing"), kAmber, col(0x7F6E48));
    // what there is to say about it
    panel(c, px, py, pw, ph);
    // three parts, held apart by room and their mint headings, not by lines
    const float tx = px + 0.032f, wide = pw - 0.064f;
    float y = py + 0.032f;
    c.text(T(s, "What it does"), tx, y, look::kSmall, kMint, 0);
    y = para(c, describe(s, m), tx, y + 0.038f, wide, 0.0235f, kText, 0, 3) + 0.036f;
    if (mt) {
        c.text(T(s, "How it works"), tx, y, look::kSmall, kMint, 0);
        y += 0.040f;
        for (int i = 0; i < 3; ++i) {
            disc(c, tx + 0.005f * kAspect, y + look::kBody * 0.80f, 0.0036f, kMintDim);
            y = para(c, T(s, mt->how[i]), tx + 0.018f, y, wide - 0.018f, look::kBody, kText2, 0, 2) + 0.010f;
        }
        y += 0.026f;
    }
    c.text(T(s, "Where to find it"), tx, y, look::kSmall, kMint, 0);
    {  // the way there, each stop on its own small cap
        const char* const stops[3] = {"F4", "MODS", T(s, m.name.c_str())};
        const float size = look::kSmall, h = 0.036f, mid = y + 0.058f;
        float x = tx;
        for (int i = 0; i < 3; ++i) {
            const float room = tx + wide - x - (i < 2 ? 0.06f : 0.f);
            const std::string name = shortened(stops[i], room - 0.024f, size);
            if (name != stops[i]) countCut(c);
            const float w = textWidth(name.c_str(), size) + 0.024f;
            well(c, x, mid - h / 2, w, h, look::kRoundRow);
            label(c, name.c_str(), x + w / 2, mid, size, kText, 1);
            x += w;
            if (i < 2) label(c, "\xE2\x86\x92", x + 0.015f, mid, size, kQuiet, 1), x += 0.030f;
        }
    }
    y = para(c, T(s, "The mod shows its own guide when it starts."), tx, y + 0.092f, wide, look::kSmall, kText2, 0, 2);
    // the action row: Enter takes what the focus is on
    s.sel = std::clamp(s.sel, 0, 1);
    if (in.up || in.down) s.sel = 1 - s.sel;
    const char* skip = T(s, "Skip the tour");
    const float sw = buttonWidth(skip, vhslate::kButton, 0.16f);
    const bool skipped = button(c, in, 0.5f - sw / 2, kActY, sw, vhslate::kButton, skip, GHOST, s.sel == 1) || (in.enter && s.sel == 1);
    int go = actions(c, in, s, T(s, "Continue"), s.sel == 0, false);
    if (in.enter && s.sel == 0) go = 1;
    footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Back")}});
    if (skipped) return turnTo(s, SETTINGS);  // all of the tour, not only this mod
    if (go > 0 || in.right) {
        const int next = nextTour(s, s.tour + 1, 1);
        if (next >= 0) s.tour = next;
        else if (go > 0) turnTo(s, SETTINGS);
    } else if (go < 0 || in.left) {
        const int prev = nextTour(s, s.tour - 1, -1);
        if (prev >= 0) s.tour = prev;
        else if (go < 0) turnTo(s, MODS);
    }
}

// The ground of a settings line: raised under the pointer, the focus ring around it.
inline void settingsRow(const Canvas& c, float x, float y, float w, float h, bool hot, bool focus) {
    const float ix = x + 0.008f * kAspect, iy = y + 0.004f, iw = w - 0.016f * kAspect, ih = h - 0.008f, r = look::kRoundTile + 0.002f;
    if (hot || focus) rounded(c, ix, iy, iw, ih, r, hot ? kRaised : shapecore::blend(kSurface, kRaised, 0.5f));
    if (focus) ring(c, ix, iy, iw, ih, r, vhslate::kFocus, kMint);
}
// One settings line: the label at the left, its choices as a row of segments at the right. Returns the chosen
// index; TOUCHED is set when the pointer chose something in this line.
inline int segments(const Canvas& c, const Input& in, float x, float y, float w, float h, const char* text, const char* const* options, int count,
                    int value, bool focus, int step, bool& touched) {
    const bool hotRow = inside(in, x, y, w, h);
    settingsRow(c, x, y, w, h, hotRow, focus);
    // the choices: one hollow track, the chosen one a raised piece in it; mint only in the line that has the focus
    const float bw = count > 2 ? 0.112f : 0.132f, bh = 0.044f, pad = 0.004f, bx = x + w - 0.022f - count * bw;
    label(c, text, x + 0.028f, y + h / 2, look::kBody, kText, 0, bx - x - 0.044f);
    if (focus && step) value = (value + count + step) % count;
    well(c, bx - pad * kAspect, y + (h - bh) / 2 - pad, count * bw + 2 * pad * kAspect, bh + 2 * pad, look::kRoundTile);
    for (int i = 0; i < count; ++i) {
        const float ox = bx + i * bw, oy = y + (h - bh) / 2;
        const bool hot = inside(in, ox, oy, bw, bh);
        if (hot && in.click) value = i, touched = true;
        if (i == value) rounded(c, ox, oy, bw, bh, look::kRoundRow, !focus ? kLift : hot && in.held ? kMintDown : kMint);
        else if (hot) rounded(c, ox, oy, bw, bh, look::kRoundRow, kRaised);
        label(c, options[i], ox + bw / 2, oy + bh / 2, 0.0170f, i == value ? (focus ? kInk : kMint) : hot ? kText : kText2, 1, bw - 0.012f);
    }
    if (hotRow && in.click) touched = true;
    return value;
}
inline Action pageSettings(const Canvas& c, State& s, const Input& in) {
    head(c, T(s, "Your menu"), T(s, "How the menu looks. All of this is also under F4 > Settings."));
    if (in.down) ++s.sel;
    if (in.up) --s.sel;
    s.sel = std::clamp(s.sel, 0, 4);
    const int step = in.right ? 1 : in.left ? -1 : 0;
    Action act = NONE;
    const char* const look[2] = {T(s, "Classic"), T(s, "Studio")};
    const char* const theme[3] = {T(s, "Dark"), T(s, "Light"), T(s, "High contrast")};
    const char* const style[2] = {T(s, "Full screen"), T(s, "Mini bar")};
    const char* const hints[5] = {T(s, "Texts without a translation yet stay English."),
                                  T(s, "Studio is the new, calmer design. Classic is the look so far."),
                                  T(s, "Dark fits most scenes. High contrast is easier to read."),
                                  T(s, "Full screen shows everything. The mini bar sits at the edge while you play."),
                                  T(s, "Plain background and no motion on this screen.")};
    const float x = 0.20f, w = 0.60f, y0 = 0.256f, rh = 0.074f;
    panel(c, x, y0, w, 5 * rh + 0.012f);
    bool touched[5] = {};
    float y = y0 + 0.006f;
    const int lang = segments(c, in, x, y, w, rh, T(s, "Language"), kLangName, kLangs, s.lang, s.sel == 0, step, touched[0]);
    if (lang != s.lang) s.lang = lang, act = LANG_CHANGED;
    y += rh;
    s.look = segments(c, in, x, y, w, rh, T(s, "Menu look"), look, 2, s.look, s.sel == 1, step, touched[1]);
    y += rh;
    s.theme = segments(c, in, x, y, w, rh, T(s, "Panel colours"), theme, 3, s.theme, s.sel == 2, step, touched[2]);
    y += rh;
    s.style = segments(c, in, x, y, w, rh, T(s, "Menu size"), style, 2, s.style, s.sel == 3, step, touched[3]);
    y += rh;
    {  // the calm start screen: a tick
        const bool hotRow = inside(in, x, y, w, rh), focus = s.sel == 4;
        settingsRow(c, x, y, w, rh, hotRow, focus);
        label(c, T(s, "Calm start screen"), x + 0.028f, y + rh / 2, look::kBody, kText, 0, w - 0.12f);
        toggle(c, x + w - 0.022f, y + rh / 2, s.calm, hotRow);
        if ((hotRow && in.click) || (focus && (step || in.space))) s.calm = !s.calm;
        if (hotRow && in.click) touched[4] = true;
    }
    for (int i = 0; i < 5; ++i)
        if (touched[i]) s.sel = i;
    note(c, hints[s.sel], 0.5f, y0 + 5 * rh + 0.012f + 0.048f, kText2, 0.76f);
    const int go = actions(c, in, s, T(s, "Continue"), false);
    footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"\xE2\x86\x90 \xE2\x86\x92", T(s, "Change")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go > 0) {
        turnTo(s, SUMMARY);
    } else if (go < 0) {
        s.tour = nextTour(s, static_cast<int>(s.mods.size()) - 1, -1);
        turnTo(s, s.tour >= 0 ? TOUR : MODS);
    }
    return act;
}

inline Action pageSummary(const Canvas& c, State& s, const Input& in) {
    head(c, T(s, "Review your setup"), T(s, "This is saved when you finish. Start then loads your game with it."));
    const float gap = look::kGap, w = (kR - kL - 2 * gap) / 3, y = 0.256f, h = 0.458f;
    const char* const heads[3] = {T(s, "Experience"), T(s, "Mods"), T(s, "Menu")};
    const int icons[3] = {s.profile >= 0 ? kProfiles[s.profile].icon : I_STAR, I_CUBE, I_SLIDERS};
    for (int k = 0; k < 3; ++k) {
        const float x = kL + k * (w + gap), tx = x + look::kPad, wide = w - 2 * look::kPad;
        panel(c, x, y, w, h);
        disc(c, tx + 0.019f * kAspect, y + 0.048f, 0.019f, shapecore::blend(kSurface, kMint, 0.13f));  // the heading: its icon on a round ground
        icon(c, icons[k], tx + 0.019f * kAspect, y + 0.048f, 0.022f, kMint, 0.0018f);
        label(c, heads[k], tx + 0.050f * kAspect, y + 0.048f, look::kSmall, kText2, 0, wide - 0.04f);
        float ty = y + 0.096f;
        if (k == 0) {
            const bool own = s.profile < 0;
            ty = para(c, own ? T(s, "Your own choice") : T(s, kProfiles[s.profile].name), tx, ty, wide, 0.027f, kText, 0, 2) + 0.010f;
            if (!own) para(c, T(s, kProfiles[s.profile].desc), tx, ty, wide, look::kSmall, kText2, 0, 4);
            // the interface, in the same card: its set, how many displays, how many put by hand
            const int moved = hudMovedCount(s);
            const float iy = y + 0.286f;
            label(c, T(s, "Interface"), tx, iy, look::kCaption, kQuiet, 0, wide);
            label(c, hudName(s), tx, iy + 0.030f, look::kBody, kText, 0, wide);
            const std::string count = std::to_string(hudCount(s.hud.choice)) + " " + T(s, "displays");
            label(c, count.c_str(), tx, iy + 0.062f, look::kSmall, kText2, 0, wide);
            const std::string places = moved ? std::string(T(s, "Placed by hand:")) + " " + std::to_string(moved) : std::string(T(s, "Arranged by itself"));
            label(c, places.c_str(), tx, iy + 0.088f, look::kSmall, kText2, 0, wide);
            label(c, T(s, "Change it later: ME > View"), tx, iy + 0.124f, look::kCaption, kQuiet, 0, wide);
        } else if (k == 1) {
            const int n = modsOn(s);
            c.text((std::to_string(n) + " " + T(s, "mods on")).c_str(), tx, ty, 0.027f, kText, 0);
            ty += 0.027f * 1.42f + 0.010f;
            if (!n) para(c, T(s, "No mods. Only the menu with its cheats and tools."), tx, ty, wide, look::kSmall, kText2, 0, 4);
            int listed = 0;
            for (const auto& m : s.mods)
                if (m.on && listed < 8) {
                    c.text(shortened(T(s, m.name.c_str()), wide, look::kSmall).c_str(), tx, ty, look::kSmall, kText2, 0);
                    ty += look::kSmall * 1.50f;
                    ++listed;
                }
            if (n > listed) c.text(("+ " + std::to_string(n - listed)).c_str(), tx, ty, look::kSmall, kQuiet, 0);
        } else {
            const char* const lines[5][2] = {
                {T(s, "Language"), kLangName[s.lang]},
                {T(s, "Menu look"), s.look ? T(s, "Studio") : T(s, "Classic")},
                {T(s, "Panel colours"), s.theme == 1 ? T(s, "Light") : s.theme == 2 ? T(s, "High contrast") : T(s, "Dark")},
                {T(s, "Menu size"), s.style ? T(s, "Mini bar") : T(s, "Full screen")},
                {T(s, "Calm start screen"), s.calm ? T(s, "On") : T(s, "Off")}};
            for (const auto& l : lines) {
                label(c, l[0], tx, ty + 0.012f, look::kCaption, kQuiet, 0, wide);
                label(c, l[1], tx, ty + 0.040f, look::kBody, kText, 0, wide);
                ty += 0.068f;
            }
        }
    }
    note(c, T(s, "Preview Alpha: the mods are in testing. Back up your save before you play."), 0.5f, y + h + 0.038f, kText2, 0.76f);
    const int go = actions(c, in, s, T(s, "Save and finish"), true);
    footer(c, {{"Enter", T(s, "Save and finish")}, {"Esc", T(s, "Back")}});
    if (go < 0) turnTo(s, SETTINGS);
    if (go > 0) {
        s.setupDone = true, s.newVersion = false, s.saved = true, s.saveFailed = false, s.modsLate = false;
        turnTo(s, HOME);
        return SAVE;
    }
    return NONE;
}

// The cover while the game takes over: no number and no promise of how long it takes, but a line that says what it waits
// for (2026-12-22, menu/esc_logic.h) and the key that takes it away.
inline void pageCover(const Canvas& c, const State& s) {
    g_plainBars = s.calm;
    wordmark(c, 0.5f, 0.400f, 0.105f, kText, 0.46f, 1);
    label(c, T(s, s.coverTitle ? s.coverTitle : "Loading your game"), 0.5f, 0.530f, 0.032f, kText, 1, 0.80f);
    if (s.coverWaits && s.coverLine) {  // it is your turn: the line itself is the mark
        const char* const line = T(s, s.coverLine);
        const float size = look::kBody, w = textWidth(line, size) + 0.056f, h = 0.054f;
        surface(c, 0.5f - w / 2, 0.612f - h / 2, w, h, h / 2, kTint);
        ring(c, 0.5f - w / 2, 0.612f - h / 2, w, h, h / 2, 0.0020f, kMint);
        label(c, line, 0.5f, 0.612f, size, kText, 1);
    } else {
        waitDots(c, 0.5f, 0.604f, s.calm ? -1.f : s.t * 0.85f);  // they breathe, one after the other; calm: they stand
        if (s.coverLine) label(c, T(s, s.coverLine), 0.5f, 0.656f, look::kBody, kText2, 1, 0.80f);
    }
    if (s.coverKey) footer(c, {{T(s, s.coverKey), T(s, "Show the game now")}});
}

// One frame on a canvas that is ready for it (see frame): the bar, the page on its way in, the pointer.
inline Action frameOn(const Canvas& c, State& s, const Input& in, float came) {
    if (s.page == COVER) {
        pageCover(c, s);
        return NONE;
    }
    const Action bar = topBar(c, s, in);
    Action act = NONE;
    if (came < 1.f) {  // only ever on a fitted canvas
        const float left = 1.f - easeOut(came);
        g_fit.dx = static_cast<float>(s.comes) * left * look::kSlide, g_fit.dy = s.comes ? 0.f : left * look::kRise;
        g_fit.alpha = easeOut(came * 1.25f);
    }
    switch (s.page) {
        case LANG: act = pageLang(c, s, in); break;
        case HOME: act = pageHome(c, s, in); break;
        case WELCOME: pageWelcome(c, s, in); break;
        case SEE: pageSee(c, s, in); break;
        case PLACE: pagePlace(c, s, in); break;
        case PROFILE: pageProfile(c, s, in); break;
        case MODS: pageMods(c, s, in); break;
        case TOUR: pageTour(c, s, in); break;
        case SETTINGS: act = pageSettings(c, s, in); break;
        default: act = pageSummary(c, s, in); break;
    }
    if (came < 1.f) g_fit.dx = g_fit.dy = 0.f, g_fit.alpha = 1.f;
    pointer(c, in);
    return act != NONE ? act : bar;
}
// One frame: draws the page and changes the state. What the caller has to do comes back.
// CANVAS is the real one. On a 16:9 window with nothing on its way it is drawn on as it is; else through the fit
// (launch_look.h), which keeps the layout's proportions and carries a page that is arriving.
inline Action frame(const Canvas& canvas, State& s, const Input& in) {
    if (s.page == TOUR && !tourValid(s)) turnTo(s, SETTINGS);
    const float came = arrival(s);
    background(canvas, s);
    if (came >= 1.f && fitsAsIs(s.wide)) return frameOn(canvas, s, in, 1.f);
    const Fitting fitting(canvas, fitFor(s.wide));
    return frameOn(fitting.fitted, s, fitInput(in, g_fit), came);
}
}  // namespace vhlaunchui
