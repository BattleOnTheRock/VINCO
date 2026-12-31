// The setup assistant's two pages about the interface (2026-12-24), included by launch_ui.h between its parts and its pages:
//   "What do you want to see?"   the sets of menu/widget_layout.h as cards, under them every part to switch by a click
//   "Where should it be?"        an empty ground in the shape of the player's screen with the chosen displays on it, to drag
// Which displays there are, what a set holds, where each stands by itself and how near the magnet reaches is all in
// menu/widget_layout.h; nothing of that is said a second time here. What this file adds is how it looks.
//
// The displays on the ground are small copies drawn here, with sample values: the real ones (vhgs::draw...(true)) keep their
// places, looks and pictures in the menu's own state, which belongs to the script's fiber, and this screen runs on a thread
// of its own before there is a game. The copies have the real proportions and the real places.
#pragma once

namespace vhlaunchui {
// ---- places ----------------------------------------------------------------------------------------------------
// Shares of the screen, as the menu draws them, on a wide one and on a narrow one the same: vhlayout::sizes(), larger or smaller when the
// player has made them so in the game. Where every display stands: where the player put it, else where it stands by itself, as vhlayout::settle
// has it in the game. While one is in your hand the others stay where they were; they close up when you let it go.
// Without "The game's own displays away" the game's minimap stays in its corner, and ours stand beside it.
inline vhlayout::Ground hudAround(const State& s) {
    return {!s.hud.choice[static_cast<size_t>(vhlayout::partOf("gamehud"))], vhlayout::BY_ITSELF, s.hudNow.dial, false, false, s.hudNow.nav};
}
inline vhlayout::On hudBeside(const State& s) { return vhiface::beside(s.hudNow, s.hud.choice); }  // on the screen, but nothing to choose or to move here
inline vhlayout::On hudOn(const State& s) {
    vhlayout::On on = vhlayout::widgetsOf(s.hud.choice);
    const vhlayout::On more = hudBeside(s);
    for (size_t k = 0; k < on.size(); ++k) on[k] = on[k] || more[k];
    return on;
}
inline vhlayout::Spot hudInside(vhlayout::Spot p, const vhlayout::Size& z) {
    if (p.mid) p.x = vhlayout::midX(z.w);
    p.x = std::clamp(p.x, 0.f, std::max(0.f, 1.f - z.w)), p.y = std::clamp(p.y, 0.f, std::max(0.f, 1.f - z.h));
    return p;
}
struct HudPut {
    vhlayout::On own{}, sure{};  // SURE: it stood there before this setup, on the player's own screen
    vhlayout::Spots at{};
};
inline HudPut hudPut(const State& s) {
    HudPut p{s.hud.moved, {}, s.hud.spots};
    const vhlayout::On was = vhlayout::widgetsOf(s.hudNow.is.choice);
    for (size_t k = 0; k < vhlayout::kCount; ++k) {
        p.sure[k] = s.hudNow.there && was[k] && s.hudNow.is.moved[k] && p.own[k] && vhiface::samePlace(s.hudNow.is.spots[k], p.at[k]);
        if (s.hudNow.put[k]) p.own[k] = p.sure[k] = true, p.at[k] = s.hudNow.putAt[k];
        p.at[k] = hudInside(p.at[k], s.hudNow.size[k]);
    }
    return p;
}
inline vhlayout::Spots hudSpots(const State& s) {
    const vhlayout::Sizes& size = s.hudNow.size;
    HudPut p = hudPut(s);
    const size_t hand = s.hudGrab >= 0 && s.hudGrab < vhlayout::kCount ? static_cast<size_t>(s.hudGrab) : vhlayout::kCount;
    if (hand < vhlayout::kCount) p.own[hand] = s.hudBeforeMoved, p.at[hand] = hudInside(s.hudBefore, size[hand]);
    const vhlayout::Ground around = hudAround(s);
    for (size_t k = 0; k < vhlayout::kCount; ++k) p.own[k] = p.own[k] && !vhlayout::makesRoom(p.at[k], size[k], around);  // as in the game: beside its map
    vhlayout::Spots at = vhlayout::settle(hudOn(s), size, around, p.own, p.at);
    if (hand < vhlayout::kCount && s.hud.moved[hand]) at[hand] = hudInside(s.hud.spots[hand], size[hand]);
    return at;
}
inline bool hudCovers(const State& s, int widget, const vhlayout::Spots& at) {  // does it lie on another one that is on, or on the game's own map
    const vhlayout::On on = hudOn(s);
    const vhlayout::Sizes& size = s.hudNow.size;
    const size_t w = static_cast<size_t>(widget);
    if (hudAround(s).gameMap && vhlayout::onGameMap(at[w].x, at[w].y, size[w].w, size[w].h)) return true;
    for (size_t k = 0; k < vhlayout::kCount; ++k)
        if (k != w && on[k] && vhlayout::covers(at[w], size[w], at[k], size[k])) return true;
    return false;
}
// Nothing covers anything: a display the player moved that lies on another one goes back to its place by itself. The menu asks the same.
inline vhlayout::On hudKeeps(const State& s) {
    const HudPut p = hudPut(s);
    return vhlayout::keepsPlace(hudOn(s), s.hudNow.size, hudAround(s), p.own, p.at, p.sure);
}
// One that is off keeps its place for when it comes back.
inline void hudSettle(State& s) {
    const vhlayout::On keeps = hudKeeps(s), on = hudOn(s);
    for (size_t k = 0; k < vhlayout::kCount; ++k) s.hud.moved[k] = s.hud.moved[k] && (keeps[k] || !on[k]);
}
inline bool hudStays(const State& s, int widget, const vhlayout::Spots& at) {  // may the one just moved stay there
    return !hudCovers(s, widget, at) && hudKeeps(s)[static_cast<size_t>(widget)];
}
// Nothing has been changed about the interface there is: then nothing is written about it either.
inline bool hudAsItIs(const State& s) { return s.hudNow.there && vhiface::sameInterface(s.hud, s.hudNow.is); }
inline vhiface::Ini hudToWrite(const State& s, int before) {  // the lines for VINCO_Launch.ini; BEFORE: hud_apply as it is there
    if (hudAsItIs(s)) return {};
    vhiface::Interface hud = s.hud;
    hud.kept = s.hudNow.is.kept, hud.apply = before + 1;
    return vhiface::written(hud);
}
inline void hudWritten(State& s) { s.hud.known = s.hudNow.there = true, s.hudNow.is = s.hud; }  // from here on that is the one there is
inline const char* hudName(const State& s) {
    const int set = vhlayout::setOf(s.hud.choice);
    return T(s, hudAsItIs(s) ? "As it is now" : set < vhlayout::OWN ? vhlayout::kSets[set].name : "Your own choice");
}
inline int hudCount(const vhlayout::Choice& c) {
    int n = 0;
    for (const bool on : c) n += on;
    return n;
}
inline int hudMovedCount(const State& s) {
    const vhlayout::On on = vhlayout::widgetsOf(s.hud.choice);
    int n = 0;
    for (size_t k = 0; k < on.size(); ++k) n += s.hud.moved[k] && on[k];
    return n;
}
// A mod the chosen displays cannot do without is switched on; the mods page says why.
inline bool hudNeeds(const State& s, const std::string& id) { return vhiface::needsMod(s.hud.choice, id); }
inline void hudMods(State& s) {
    for (auto& m : s.mods)
        if (hudNeeds(s, m.id)) m.on = true;
}
// The names of the chosen parts that hang on this mod, with commas.
// As many of them by name as fit into WIDTH after the words BEFORE, the rest as a number ("... , Danger arrows + 2").
inline std::string hudPartsOf(const State& s, const std::string& id, const std::string& before = "", float width = 9.f, float size = look::kCaption) {
    std::string out;
    int left = 0;
    for (int i = 0; i < vhlayout::kPartCount; ++i) {
        const vhlayout::Part& p = vhlayout::kParts[i];
        const std::string mods = p.mods;
        if (!s.hud.choice[static_cast<size_t>(i)] || !p.must) continue;
        if (mods.find(" " + id + " ") == std::string::npos && mods.find(" " + id + "/") == std::string::npos) continue;
        const std::string more = out + (out.empty() ? "" : ", ") + T(s, p.name);
        if (left || (!out.empty() && textWidth((before + more + " + 9").c_str(), size) > width)) ++left;
        else out = more;
    }
    if (left) out += " + " + std::to_string(left);
    return out;
}
// The parts of the bundle a display belongs to, by the names the bundle's own panel gives them.
struct BundleName {
    const char *id, *name;
};
inline const BundleName hudBundleParts[] = {
    {"needs", "Needs"}, {"injuries", "Injuries"}, {"police-supremacy", "Police Supremacy"}, {"economy", "Economy"}, {"car-care", "Car care"},
    {"route-arrows", "Route arrows"}, {"map-markers", "Map markers"}, {"threat-arrows", "Threat arrows"}, {"enemy-bars", "Enemy health bars"},
    {"gamehud", "Game HUD automatic"},
};
inline std::string hudModNames(const State& s, const vhlayout::Part& p) {
    std::string out;
    const std::string mods = p.mods;
    for (size_t at = 0; at < mods.size();) {
        const size_t stop = std::min(mods.find(' ', at), mods.size());
        std::string word = mods.substr(at, stop - at);
        at = stop + 1;
        if (word.empty()) continue;
        const size_t slash = word.find('/');
        if (slash != std::string::npos) word = word.substr(slash + 1);
        const char* name = word.c_str();
        for (const auto& b : hudBundleParts)
            if (word == b.id) name = T(s, b.name);
        out += (out.empty() ? "" : ", ") + std::string(name);
    }
    return out;
}

// ---- the small copies ------------------------------------------------------------------------------------------
inline void star(const Canvas& c, float cx, float cy, float r, uint32_t rgba) {
    if (!c.poly) return c.rect(cx - r * kAspect * 0.7f, cy - r * 0.7f, 1.4f * r * kAspect, 1.4f * r, rgba);
    float p[20];
    for (int i = 0; i < 10; ++i) {
        const float a = (-90.f + i * 36.f) * kRad, rr = i % 2 ? r * 0.46f : r;
        p[2 * i] = cx + std::cos(a) * rr * kAspect, p[2 * i + 1] = cy + std::sin(a) * rr;
    }
    c.poly(p, 10, rgba);
}
inline void triangle(const Canvas& c, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t rgba) {
    if (!c.poly) return;
    const float p[6] = {x1, y1, x2, y2, x3, y3};
    c.poly(p, 3, rgba);
}
// One display as it looks in the game, in the box x, y, w, h of the layout. FADE: 0..1, how present it is (one that is off is
// faint). WORDS: with its sample texts; without them (the small drawing of a part) only its shapes. AS: in the colours of this design (widget_looks.h).
inline void miniWidget(const Canvas& c, const State& s, int widget, float x, float y, float w, float h, float fade, bool words, const vhwlook::Look* as = nullptr) {
    using namespace vhlayout;
    const auto a = [&](uint32_t rgba) { return fade >= 1.f ? rgba : seen(rgba, static_cast<uint32_t>(static_cast<float>(rgba & 0xFFu) * fade)); };
    const auto X = [&](float u) { return x + u * w; };
    const auto Y = [&](float v) { return y + v * h; };
    const bool pale = as && (as->text1 >> 24) < 0x80;  // dark words on a light card
    const uint32_t ground = as ? as->card : col(0x12171B, 0xE6), ink = a(as ? as->text1 : kText), soft = a(as ? as->text2 : kText2), mint = a(as ? as->mark : kMint),
                   amber = a(pale ? col(0x9A6414) : kAmber), red = a(pale ? col(0xB04038) : kRed), track = a(as ? (pale ? 0x2B283850u : 0xFFFFFF40u) : col(0x3A444B)), blue = a(col(0x6FA8DC)), green = a(col(0x7FD08A));
    const auto text = [&](const char* t, float u, float v, float part, uint32_t rgba, int align = 0) {
        const float size = part * h;
        if (!words || size < 0.0070f) return;
        if (as && as->edge)
            for (const float d : {-0.0009f, 0.0009f}) label(c, t, X(u) + d * kAspect, Y(v) + d, size, 0x000000B0, align);
        label(c, t, X(u), Y(v), size, rgba, align);
    };
    const auto bar = [&](float u, float v, float wide, float fill, uint32_t rgba, float thick = 0.045f) {
        const float t = std::max(0.0016f, thick * h);
        rounded(c, X(u), Y(v) - t / 2, wide * w, t, t / 2, track);
        if (fill > 0.f) rounded(c, X(u), Y(v) - t / 2, wide * w * fill, t, t / 2, rgba);
    };
    const float sq = h / w * kAspect;  // one height of the box in parts of its width: for round things
    if (widget != SPEEDO && as && as->card != as->low) roundedBlend(c, x, y, w, h, std::min(0.011f, h * 0.20f), a(as->card), a(as->low));
    else if (widget != SPEEDO && (ground & 0xFFu)) rounded(c, x, y, w, h, std::min(0.011f, h * 0.20f), a(ground));
    if (widget != SPEEDO && as && as->rim) ring(c, x, y, w, h, std::min(0.011f, h * 0.20f), vhslate::kHair, a(as->rim));
    switch (widget) {
        case STATUS: {
            constexpr int kBars = 7;  // as full as it gets: with the bar of a wound
            static const char* const names[kBars] = {"Health", "Stamina", "Focus", "Hunger", "Thirst", "Rest", "Blood"};
            static const char* const values[kBars] = {"100", "100", "62", "71", "48", "85", "100"};
            static const float fill[kBars] = {1.f, 1.f, 0.62f, 0.71f, 0.48f, 0.85f, 1.f};
            const uint32_t tint[kBars] = {green, blue, amber, a(col(0xE09A6A)), a(col(0x79C6E8)), a(col(0xB7A6E8)), red};
            for (int i = 0; i < kBars; ++i) {
                const float v = 0.075f + i * 0.136f;
                disc(c, X(0.085f), Y(v), 0.026f * h, tint[i]);
                text(T(s, names[i]), 0.165f, v, 0.073f, ink);
                text(values[i], 0.94f, v, 0.073f, tint[i], 2);
                bar(0.165f, v + 0.060f, 0.775f, fill[i], tint[i], 0.022f);
            }
            break;
        }
        case WEATHER:
            disc(c, X(0.17f), Y(0.30f), 0.17f * h, amber);
            disc(c, X(0.24f), Y(0.38f), 0.12f * h, soft), disc(c, X(0.24f) + 0.13f * h * kAspect, Y(0.40f), 0.09f * h, soft);
            text("74 \xC2\xB0""F", 0.93f, 0.30f, 0.27f, ink, 2);
            text(T(s, "Scattered clouds"), 0.07f, 0.66f, 0.135f, ink);
            text("Sat 20:40", 0.07f, 0.85f, 0.115f, soft);
            if (!words || 0.135f * h < 0.0070f) bar(0.56f, 0.30f, 0.34f, 0.f, ink, 0.10f), bar(0.10f, 0.74f, 0.80f, 0.f, soft, 0.07f);
            break;
        case CLOCK:
            text("20:40", 0.5f, 0.50f, 0.52f, ink, 1);
            if (!words || 0.52f * h < 0.0070f) {  // a small dial and the time as a line
                disc(c, X(0.20f), Y(0.5f), 0.34f * h, ink), disc(c, X(0.20f), Y(0.5f), 0.24f * h, a(ground));
                line(c, X(0.20f), Y(0.5f), X(0.20f), Y(0.30f), std::max(0.0012f, 0.07f * h), ink);
                line(c, X(0.20f), Y(0.5f), X(0.20f) + 0.15f * h * kAspect, Y(0.5f), std::max(0.0012f, 0.07f * h), ink);
                rounded(c, X(0.40f), Y(0.5f) - 0.09f * h, 0.46f * w, 0.18f * h, 0.09f * h, ink);
            }
            break;
        case COMPASS: {
            static const char* const marks[3] = {"SW", "W", "NW"};
            text("20:45", 0.035f, 0.42f, 0.24f, ink);
            text("263\xC2\xB0", 0.965f, 0.42f, 0.24f, ink, 2);
            for (int i = 0; i < 9; ++i) {
                const float u = 0.22f + i * 0.07f;
                c.rect(X(u), Y(i % 4 == 0 ? 0.10f : 0.10f), std::max(0.0006f, 0.004f * w), (i % 4 == 0 ? 0.20f : 0.11f) * h, i % 4 == 0 ? ink : soft);
                if (i % 4 == 0) text(marks[i / 4], u, 0.56f, 0.26f, i == 4 ? ink : soft, 1);
            }
            triangle(c, X(0.5f) - 0.10f * h * kAspect, Y(0.f), X(0.5f) + 0.10f * h * kAspect, Y(0.f), X(0.5f), Y(0.16f), mint);
            text(T(s, "Ocean Drive"), 0.5f, 0.86f, 0.20f, soft, 1);
            break;
        }
        case MONEY:
            text(T(s, "Wallet"), 0.10f, 0.30f, 0.20f, soft), text("$1,240", 0.92f, 0.30f, 0.27f, ink, 2);
            text(T(s, "Bank"), 0.10f, 0.72f, 0.20f, soft), text("$56,300", 0.92f, 0.72f, 0.20f, ink, 2);
            if (!words || 0.20f * h < 0.0070f) {  // a coin and two sums
                disc(c, X(0.19f), Y(0.5f), 0.25f * h, amber);
                rounded(c, X(0.42f), Y(0.32f) - 0.07f * h, 0.46f * w, 0.14f * h, 0.07f * h, ink);
                rounded(c, X(0.54f), Y(0.70f) - 0.05f * h, 0.34f * w, 0.10f * h, 0.05f * h, soft);
            }
            break;
        case WANTED:
            for (int i = 0; i < 5; ++i) star(c, X(0.5f) + (i - 2) * 0.62f * h * kAspect, Y(0.5f), 0.26f * h, i < 2 ? amber : track);
            break;
        case WEAPON: {  // a pistol from the side, the rounds beside it
            const float gx = X(0.08f), gy = Y(0.30f), u = 0.34f * h * kAspect;
            rounded(c, gx, gy, 2.6f * u, 0.17f * h, 0.03f * h, ink);
            rounded(c, gx + 0.35f * u, gy + 0.12f * h, 0.75f * u, 0.40f * h, 0.04f * h, ink);
            text("12", 0.93f, 0.36f, 0.34f, ink, 2);
            text("/ 48", 0.93f, 0.74f, 0.20f, soft, 2);
            break;
        }
        case CARRIED:
            for (int i = 0; i < 4; ++i) {
                const float v = 0.15f + i * 0.235f;
                rounded(c, X(0.07f), Y(v) - 0.04f * h, 0.24f * w, 0.08f * h, 0.02f * h, i == 0 ? mint : soft);
                bar(0.38f, v, 0.34f, 0.f, soft, 0.035f);
                text(i == 0 ? "12 / 48" : i == 1 ? "30 / 90" : i == 2 ? "8 / 16" : "1", 0.94f, v, 0.105f, i == 0 ? ink : soft, 2);
            }
            break;
        case FINDS:
            for (int i = 0; i < 2; ++i) {
                const float v = 0.30f + i * 0.40f;
                disc(c, X(0.11f), Y(v), 0.10f * h, i == 0 ? mint : amber);
                text(i == 0 ? T(s, "Bandage") : "$120", 0.21f, v, 0.17f, ink);
                text(i == 0 ? "+1" : "+", 0.93f, v, 0.17f, soft, 2);
                if (!words || 0.17f * h < 0.0070f) bar(0.24f, v, 0.62f, 0.f, soft, 0.07f);
            }
            break;
        case ACTION:
            text(T(s, "Air"), 0.07f, 0.50f, 0.36f, ink);
            bar(0.30f, 0.50f, 0.63f, 0.64f, blue, 0.16f);
            break;
        case NAV: {  // an arrow that turns right, the distance, the street
            const float ax = X(0.11f), ay = Y(0.52f), u = 0.26f * h * kAspect, t = 0.085f * h;
            line(c, ax - u * 0.6f, ay + 0.24f * h, ax - u * 0.6f, ay - 0.12f * h, t, mint);
            line(c, ax - u * 0.6f, ay - 0.12f * h, ax + u * 0.5f, ay - 0.12f * h, t, mint);
            triangle(c, ax + u * 0.4f, ay - 0.30f * h, ax + u * 0.4f, ay + 0.06f * h, ax + u * 1.2f, ay - 0.12f * h, mint);
            text("300 ft", 0.24f, 0.34f, 0.27f, ink);
            text(T(s, "Ocean Drive"), 0.24f, 0.70f, 0.19f, soft);
            if (!words || 0.19f * h < 0.0070f) bar(0.30f, 0.36f, 0.5f, 0.f, ink, 0.10f), bar(0.30f, 0.68f, 0.6f, 0.f, soft, 0.07f);
            break;
        }
        case SPEEDO: {  // a round dial
            const float r = std::min(h, w / kAspect) / 2, cx = X(0.5f), cy = Y(0.5f);
            if (ground & 0xFFu) disc(c, cx, cy, r, a(ground));
            for (int i = 0; i <= 8; ++i) {
                const float an = (135.f + i * 33.75f) * kRad, r1 = r * 0.90f, r0 = r * (i % 2 ? 0.82f : 0.76f);
                line(c, cx + std::cos(an) * r0 * kAspect, cy + std::sin(an) * r0, cx + std::cos(an) * r1 * kAspect, cy + std::sin(an) * r1,
                     std::max(0.0010f, r * 0.030f), i < 3 ? mint : soft);
            }
            if (words && r * 0.62f >= 0.0070f) {
                label(c, "42", cx, cy - r * 0.04f, r * 0.62f, ink, 1);
                if (r * 0.20f >= 0.0070f) label(c, "mph", cx, cy + r * 0.36f, r * 0.20f, soft, 1);
            } else {
                const float an = 205.f * kRad;
                line(c, cx, cy, cx + std::cos(an) * r * 0.62f * kAspect, cy + std::sin(an) * r * 0.62f, std::max(0.0012f, r * 0.06f), ink);
                disc(c, cx, cy, r * 0.11f, ink);
            }
            for (int i = 0; i < 6; ++i) {  // the fuel: an arc at the foot
                const float a0 = (120.f - i * 10.f) * kRad, a1 = (110.f - i * 10.f) * kRad, rr = r * 0.97f;
                line(c, cx + std::cos(a0) * rr * kAspect, cy + std::sin(a0) * rr, cx + std::cos(a1) * rr * kAspect, cy + std::sin(a1) * rr,
                     std::max(0.0010f, r * 0.035f), i < 4 ? amber : track);
            }
            break;
        }
        case FLIGHT: {  // the horizon in a round window, height and speed beside it
            const float r = 0.36f * h, cx = X(0.07f) + r * kAspect, cy = Y(0.5f);
            disc(c, cx, cy, r, a(col(0x3F6E96)));
            triangle(c, cx - r * 0.93f * kAspect, cy + r * 0.30f, cx + r * 0.95f * kAspect, cy - r * 0.18f, cx + r * 0.55f * kAspect, cy + r * 0.80f, a(col(0x6B5A45)));
            triangle(c, cx - r * 0.93f * kAspect, cy + r * 0.30f, cx + r * 0.55f * kAspect, cy + r * 0.80f, cx - r * 0.50f * kAspect, cy + r * 0.84f, a(col(0x6B5A45)));
            line(c, cx - r * 0.45f * kAspect, cy, cx + r * 0.45f * kAspect, cy, std::max(0.0010f, r * 0.07f), ink);
            text("1,200 ft", 0.94f, 0.32f, 0.20f, ink, 2);
            text("140 kn", 0.94f, 0.68f, 0.17f, soft, 2);
            if (!words || 0.17f * h < 0.0070f) bar(0.52f, 0.34f, 0.40f, 0.f, ink, 0.09f), bar(0.52f, 0.66f, 0.40f, 0.f, soft, 0.07f);
            break;
        }
        case TRIP:  // its four values, a word and a number each
            for (int i = 0; i < 4; ++i) bar(0.04f, 0.29f + i * 0.20f, 0.42f, 0.f, soft, 0.06f), bar(0.68f, 0.29f + i * 0.20f, 0.28f, 0.f, ink, 0.07f);
            break;
        case CABIN:
            for (int i = 0; i < 4; ++i)
                rounded(c, X(0.09f) + (i % 2) * 0.30f * h * kAspect, Y(0.20f + (i / 2) * 0.34f), 0.24f * h * kAspect, 0.26f * h, 0.06f * h,
                        i == 0 ? mint : i == 1 ? soft : track);
            text(T(s, "2 of 4 seats"), 0.94f, 0.33f, 0.16f, ink, 2);
            text(T(s, "Trailer"), 0.94f, 0.67f, 0.15f, soft, 2);
            if (!words || 0.15f * h < 0.0070f) bar(0.52f, 0.34f, 0.40f, 0.f, ink, 0.08f), bar(0.52f, 0.66f, 0.40f, 0.f, soft, 0.07f);
            break;
        case RADIO: {
            const float nx = X(0.07f), u = 0.30f * h * kAspect;
            disc(c, nx + u * 0.5f, Y(0.66f), 0.12f * h, mint);
            line(c, nx + u * 0.5f + 0.11f * h * kAspect, Y(0.66f), nx + u * 0.5f + 0.11f * h * kAspect, Y(0.22f), std::max(0.0010f, 0.045f * h), mint);
            line(c, nx + u * 0.5f + 0.11f * h * kAspect, Y(0.22f), nx + u * 0.5f + 0.34f * h * kAspect, Y(0.30f), std::max(0.0010f, 0.045f * h), mint);
            text(T(s, "Night drive"), 0.24f, 0.33f, 0.21f, ink);
            text("VINC\xC3\x98 FM", 0.24f, 0.68f, 0.17f, soft);
            if (!words || 0.17f * h < 0.0070f) bar(0.28f, 0.34f, 0.62f, 0.f, ink, 0.09f), bar(0.28f, 0.66f, 0.44f, 0.f, soft, 0.07f);
            break;
        }
        case MIRROR:  // the road behind you: sky, ground, the lane
            rounded(c, X(0.02f), Y(0.08f), 0.96f * w, 0.84f * h, std::min(0.008f, h * 0.14f), a(col(0x47606F)));
            c.rect(X(0.03f), Y(0.56f), 0.94f * w, 0.30f * h, a(col(0x262F35)));
            triangle(c, X(0.5f), Y(0.56f), X(0.38f), Y(0.86f), X(0.62f), Y(0.86f), a(col(0x56636B)));
            break;
        case MINIMAP: {  // streets, the route, you
            const uint32_t road = a(col(0x39444B));
            rounded(c, X(0.05f), Y(0.03f), 0.90f * w, 0.94f * h, std::min(0.008f, h * 0.05f), a(col(0x1B2227)));
            const float t = std::max(0.0012f, 0.030f * h);
            line(c, X(0.10f), Y(0.30f), X(0.90f), Y(0.22f), t, road), line(c, X(0.10f), Y(0.72f), X(0.90f), Y(0.66f), t, road);
            line(c, X(0.32f), Y(0.08f), X(0.36f), Y(0.92f), t, road), line(c, X(0.70f), Y(0.08f), X(0.66f), Y(0.92f), t, road);
            line(c, X(0.34f), Y(0.50f), X(0.345f), Y(0.70f), t, mint), line(c, X(0.345f), Y(0.70f), X(0.67f), Y(0.675f), t, mint);
            line(c, X(0.67f), Y(0.675f), X(0.69f), Y(0.26f), t, mint);
            triangle(c, X(0.34f), Y(0.50f) - 0.035f * h, X(0.34f) - 0.028f * h * kAspect, Y(0.50f) + 0.030f * h, X(0.34f) + 0.028f * h * kAspect, Y(0.50f) + 0.030f * h, ink);
            disc(c, X(0.69f), Y(0.26f), 0.022f * h, amber);
            break;
        }
        default: break;
    }
    (void)sq, (void)red;
}
// The small drawing of a part: its display, or a sign of its own for what a mod draws into the world.
inline void partDrawing(const Canvas& c, const State& s, int part, float x, float y, float w, float h, bool on) {
    using namespace vhlayout;
    const Part& p = kParts[part];
    const float fade = on ? 1.f : 0.45f;
    if (p.widget >= 0) {  // as wide as tall as the real one, in the middle of the box
        const Size real = vhlayout::kFull[static_cast<size_t>(p.widget)];
        const float aspect = real.w / kAspect / real.h;  // width over height in pixels
        float dh = h, dw = h * aspect * kAspect;
        if (dw > w) dw = w, dh = w / kAspect / aspect;
        dh = std::max(dh, h * 0.44f);  // a very flat one stays visible
        return miniWidget(c, s, p.widget, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh, fade, false);
    }
    const uint32_t mint = on ? kMint : seen(kMint, 0x73), soft = on ? kText2 : seen(kText2, 0x73), red = on ? kRed : seen(kRed, 0x73);
    const float cx = x + w / 2, cy = y + h / 2, u = h * kAspect, t = std::max(0.0016f, h * 0.075f);
    const std::string key = p.key;
    if (key == "arrows") {  // three chevrons on a road
        line(c, cx - u * 0.75f, y + h, cx - u * 0.30f, y, t * 0.6f, soft), line(c, cx + u * 0.75f, y + h, cx + u * 0.30f, y, t * 0.6f, soft);
        for (int i = 0; i < 3; ++i) {
            const float yy = y + h * (0.80f - i * 0.28f), k = 0.26f - i * 0.05f;
            line(c, cx - u * k, yy, cx, yy - h * 0.16f, t, mint), line(c, cx, yy - h * 0.16f, cx + u * k, yy, t, mint);
        }
    } else if (key == "markers") {  // a pin
        disc(c, cx, y + h * 0.36f, h * 0.30f, mint);
        triangle(c, cx - u * 0.25f, y + h * 0.52f, cx + u * 0.25f, y + h * 0.52f, cx, y + h * 0.98f, mint);
        disc(c, cx, y + h * 0.36f, h * 0.12f, on ? kSurface : seen(kSurface, 0xB0));
    } else if (key == "threats") {  // you, and where it comes from
        disc(c, cx, cy, h * 0.10f, soft);
        for (int i = -1; i <= 1; ++i) {
            const float an = (-90.f + i * 22.f) * kRad, r0 = h * 0.30f, r1 = h * 0.48f;
            line(c, cx + std::cos(an) * r0 * kAspect, cy + std::sin(an) * r0, cx + std::cos(an) * r1 * kAspect, cy + std::sin(an) * r1, t * 1.3f, red);
        }
    } else if (key == "bars") {  // a head with a bar over it
        disc(c, cx, y + h * 0.66f, h * 0.22f, soft);
        rounded(c, cx - u * 0.55f, y + h * 0.10f, u * 1.10f, h * 0.16f, h * 0.08f, on ? col(0x3A444B) : col(0x3A444B, 0x73));
        rounded(c, cx - u * 0.55f, y + h * 0.10f, u * 0.70f, h * 0.16f, h * 0.08f, red);
    } else {  // the game's own displays, crossed out
        ring(c, cx - u * 0.70f, y + h * 0.12f, u * 1.40f, h * 0.76f, h * 0.12f, t * 0.8f, soft);
        c.rect(cx - u * 0.52f, y + h * 0.58f, u * 0.34f, h * 0.18f, soft);
        line(c, cx - u * 0.80f, y + h * 0.94f, cx + u * 0.80f, y + h * 0.06f, t, mint);
    }
}

// ---- page "What do you want to see?" ---------------------------------------------------------------------------
struct HudGroup {
    const char* name;
    const char* keys;  // of vhlayout::kParts, between spaces, in the order they are shown
};
inline const HudGroup hudGroups[3] = {
    {"You", " status wanted weapon carried money finds action "},
    {"On the road", " speedometer navigation compass minimap mirror flight cabin radio "},
    {"The world", " weather clock arrows markers threats bars gamehud "},
};
constexpr int kHudRows = 8, kHudBackSel = 900;
constexpr float kHudRowH = 0.0425f;
// The parts of a group in their order; a part no group names comes into the last one, so none is ever lost.
inline std::vector<int> hudGroupParts(int group) {
    std::vector<int> out;
    const std::string keys = hudGroups[group].keys;
    for (size_t at = 1; at < keys.size();) {
        const size_t stop = std::min(keys.find(' ', at), keys.size());
        const int part = vhlayout::partOf(keys.substr(at, stop - at).c_str());
        if (part >= 0) out.push_back(part);
        at = stop + 1;
    }
    if (group == 2)
        for (int i = 0; i < vhlayout::kPartCount; ++i) {
            bool named = false;
            for (const auto& g : hudGroups) named = named || std::strstr(g.keys, (std::string(" ") + vhlayout::kParts[i].key + " ").c_str());
            if (!named) out.push_back(i);
        }
    return out;
}
inline void hudChoose(State& s, const vhlayout::Choice& c) {
    if (c == s.hud.choice) return;
    if (vhlayout::setOf(c) != vhlayout::OWN && vhlayout::setOf(s.hud.choice) == vhlayout::OWN) s.hudOwn = s.hud, s.hudOwnThere = true;
    s.hud.choice = c, s.hud.set = vhlayout::setOf(c);
}
// The step back: to your own choice that a set has just replaced, else to the interface you came with. Null: there is nothing to go back to.
inline const char* hudBackName(const State& s) {
    if (hudAsItIs(s)) return nullptr;
    if (s.hudOwnThere && s.hud.choice != s.hudOwn.choice && vhlayout::setOf(s.hud.choice) != vhlayout::OWN && !(s.hudNow.there && vhiface::sameInterface(s.hudOwn, s.hudNow.is)))
        return "Back to your own choice";
    return s.hudNow.there ? "Back to how it is now" : nullptr;
}
inline void hudBack(State& s) {
    const char* const name = hudBackName(s);
    if (!name) return;
    const vhiface::Interface to = std::strcmp(name, "Back to your own choice") == 0 ? s.hudOwn : s.hudNow.is;
    s.hud.choice = to.choice, s.hud.set = to.set, s.hud.moved = to.moved, s.hud.spots = to.spots;
    s.hudOwnThere = false;
}
// Where the cards of the sets and the lines of the parts are: for the page, and for whoever clicks on them without a hand (the tests).
struct HudBox {
    float x, y, w, h;
};
inline HudBox hudCard(int set) {
    const float gap = 0.014f, w = (kR - kL - 3 * gap) / 4;
    return {kL + static_cast<float>(set) * (w + gap), 0.240f, w, 0.078f};
}
inline HudBox hudPanel(int group) {
    const float gap = 0.016f, w = (kR - kL - 2 * gap) / 3;
    return {kL + static_cast<float>(group) * (w + gap), 0.334f, w, 0.046f + kHudRows * kHudRowH + 0.010f};
}
inline HudBox hudLine(int group, int row) {
    const HudBox p = hudPanel(group);
    return {p.x + 0.006f, p.y + 0.046f + static_cast<float>(row) * kHudRowH, p.w - 0.012f, kHudRowH};
}
inline HudBox hudLineOf(int part) {
    for (int g = 0; g < 3; ++g) {
        const std::vector<int> parts = hudGroupParts(g);
        for (size_t row = 0; row < parts.size(); ++row)
            if (parts[row] == part) return hudLine(g, static_cast<int>(row));
    }
    return {};
}
inline void pageSee(const Canvas& c, State& s, const Input& in) {
    using namespace vhlayout;
    head(c, T(s, "What do you want to see?"), T(s, "Pick a set, then switch single displays on or off. You choose their design next, and after that where they stand."));
    std::vector<int> group[3];
    for (int g = 0; g < 3; ++g) group[g] = hudGroupParts(g);
    // the focus: 0..3 a set; then 100 * (group + 1) + row; kHudBackSel the button for the step back
    const auto rowsOf = [&](int g) { return static_cast<int>(group[g].size()); };
    if (s.sel == kHudBackSel && !hudBackName(s)) s.sel = 100;
    if (s.sel == kHudBackSel) {
        if (in.up) s.sel = 200 + rowsOf(1) - 1;
    } else if (s.sel < 4) {
        s.sel = std::clamp(s.sel, 0, 3);
        if (in.left && s.sel > 0) --s.sel;
        if (in.right && s.sel < 3) ++s.sel;
        if (in.down) s.sel = 100 * (std::min(2, s.sel * 3 / 4) + 1);
    } else {
        int g = std::clamp(s.sel / 100 - 1, 0, 2), row = std::clamp(s.sel % 100, 0, rowsOf(g) - 1);
        if (in.left && g > 0) --g;
        if (in.right && g < 2) ++g;
        row = std::min(row, rowsOf(g) - 1);
        const bool last = in.down && row + 1 == rowsOf(g) && hudBackName(s);
        if (in.down && row + 1 < rowsOf(g)) ++row;
        s.sel = last ? kHudBackSel : 100 * (g + 1) + row;
        if (in.up) s.sel = s.sel % 100 > 0 ? s.sel - 1 : std::min(3, g * 4 / 3 + (g == 2 ? 1 : 0));
    }
    const int set = setOf(s.hud.choice);
    int tellSet = s.sel < 4 ? s.sel : -1, tellPart = s.sel >= 4 && s.sel != kHudBackSel ? group[s.sel / 100 - 1][static_cast<size_t>(s.sel % 100)] : -1;
    {  // the sets: four cards in a row
        for (int k = 0; k < OWN; ++k) {
            const auto [x, y, w, h] = hudCard(k);
            const bool hot = card(c, in, x, y, w, h, set == k, s.sel == k);
            if (hot) tellSet = k, tellPart = -1;
            if ((hot && in.click) || (s.sel == k && in.space)) hudChoose(s, choiceOf(k)), s.sel = k;
            const float tx = x + 0.014f, tw = w - 0.028f - 0.030f * kAspect;
            label(c, T(s, kSets[k].name), tx, y + 0.029f, look::kSmall, kText, 0, tw);
            const int n = hudCount(choiceOf(k));
            const std::string count = n ? std::to_string(n) + " " + T(s, "displays") : std::string(T(s, "Nothing of ours"));
            const std::string under = k == STANDARD ? std::string(T(s, "Recommended")) + "  \xC2\xB7  " + count : count;
            label(c, under.c_str(), tx, y + 0.055f, 0.0150f, k == STANDARD ? kMint : kText2, 0, w - 0.028f);
        }
    }
    {  // the parts: three groups side by side, a line each, with its small drawing
        for (int g = 0; g < 3; ++g) {
            const auto [x, y, w, h] = hudPanel(g);
            panel(c, x, y, w, h);
            label(c, T(s, hudGroups[g].name), x + 0.016f, y + 0.027f, look::kCaption, kQuiet, 0, w - 0.032f);
            int on = 0;
            for (const int part : group[g]) on += s.hud.choice[static_cast<size_t>(part)];
            label(c, (std::to_string(on) + " / " + std::to_string(rowsOf(g))).c_str(), x + w - 0.016f, y + 0.027f, look::kCaption, kQuiet, 2);
            for (int row = 0; row < rowsOf(g) && row < kHudRows; ++row) {
                const int part = group[g][static_cast<size_t>(row)];
                const auto [rx, ry, rw, rh] = hudLine(g, row);
                const bool hot = inside(in, rx, ry, rw, rh), focus = s.sel == 100 * (g + 1) + row;
                bool isOn = s.hud.choice[static_cast<size_t>(part)];
                if (hot) tellPart = part, tellSet = -1;
                if ((hot && in.click) || (focus && in.space)) {
                    Choice next = s.hud.choice;
                    next[static_cast<size_t>(part)] = isOn = !isOn;
                    hudChoose(s, next), s.sel = 100 * (g + 1) + row;
                }
                if (hot || focus) rounded(c, rx, ry + 0.0015f, rw, rh - 0.003f, look::kRoundRow, hot ? kRaised : shapecore::blend(kSurface, kRaised, 0.5f));
                if (focus) ring(c, rx, ry + 0.0015f, rw, rh - 0.003f, look::kRoundRow, vhslate::kFocus, kMint);
                const float bw = 0.068f * kAspect, bh = 0.034f, bx = rx + 0.008f, by = ry + (rh - bh) / 2;
                partDrawing(c, s, part, bx, by, bw, bh, isOn);
                label(c, T(s, kParts[part].name), bx + bw + 0.010f, ry + rh / 2, look::kSmall, isOn ? kText : kText2, 0, rx + rw - 0.034f - (bx + bw + 0.010f));
                const float cx = rx + rw - 0.016f, cy = ry + rh / 2;  // the switch: a round tick
                if (isOn) disc(c, cx, cy, 0.0105f, kMint), tick(c, cx, cy, 0.0145f, kInk, 0.0024f);
                else disc(c, cx, cy, 0.0105f, kDeep), disc(c, cx, cy, 0.0085f, hot ? kRaised : kSurface);
            }
        }
    }
    {  // what the one under the pointer or with the focus is: one or two lines, under everything
        std::string tell;
        uint32_t tone = kText2;
        if (tellPart >= 0) {
            const Part& p = kParts[tellPart];
            tell = std::string(T(s, p.name)) + ": " + T(s, p.text);
            const std::string mods = hudModNames(s, p);
            if (!mods.empty())
                tell += std::string("  ") + (p.must ? T(s, "Needs Better Life with:") : T(s, "Shows more with Better Life and:")) + " " + mods + ".";
        } else if (tellSet >= 0) {
            tell = std::string(T(s, kSets[tellSet].name)) + ": " + T(s, kSets[tellSet].text);
        }
        para(c, tell, kL, 0.757f, kR - kL, look::kCaption, tone, 1, 2);
    }
    const int go = actions(c, in, s, T(s, "Continue"), false);
    const std::string many = std::to_string(hudCount(s.hud.choice)) + " " + T(s, "displays"), now = std::string(hudName(s)) + "  \xC2\xB7  " + many;
    if (const char* const back = hudBackName(s)) {  // in the middle the step back, beside it how many are on: which set it is says its card
        const float bw = buttonWidth(T(s, back), vhslate::kButton, 0.15f), bx = 0.5f - bw / 2;
        label(c, many.c_str(), kL + 0.145f, kActY + vhslate::kButton / 2, look::kCaption, kText2, 0, bx - 0.012f - (kL + 0.145f));
        if (button(c, in, bx, kActY, bw, vhslate::kButton, T(s, back), SECONDARY, s.sel == kHudBackSel) || (in.space && s.sel == kHudBackSel)) hudBack(s);
    } else {
        label(c, now.c_str(), 0.5f, kActY + vhslate::kButton / 2, look::kSmall, kText2, 1, 0.30f);
    }
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x91 \xE2\x86\x93 \xE2\x86\x92", T(s, "Navigate")}, {T(s, "Space"), T(s, "Toggle")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go > 0) {
        hudMods(s);
        turnTo(s, DESIGNS);
    } else if (go < 0) {
        turnTo(s, HOW);
    }
}

// ---- page "Where should it be?" --------------------------------------------------------------------------------
struct HudGround {
    float x, y, w, h;
};
// The ground: the shape of the player's screen, as large as fits between the headline and the action row.
inline HudGround hudGround(float wide) {
    if (!(wide > 0.2f && wide < 12.f)) wide = look::kLayout;
    const float top = 0.176f, bottom = 0.790f, most = 0.94f;
    HudGround g;
    g.h = bottom - top, g.w = g.h * wide / look::kLayout;
    if (g.w > most) g.w = most, g.h = most * look::kLayout / wide;
    g.x = 0.5f - g.w / 2, g.y = top + (bottom - top - g.h) / 2;
    return g;
}
constexpr float kHudCatchX = 0.0070f, kHudCatchY = 0.0120f;  // how near a neighbour or an edge catches, in parts of the screen
constexpr float kHudStepX = 0.0050f, kHudStepY = 0.0090f;    // one press of an arrow key
inline void pagePlace(const Canvas& c, State& s, const Input& in) {
    using namespace vhlayout;
    label(c, T(s, "Where should it be?"), 0.5f, 0.112f, look::kLead, kText, 1, 0.84f);
    if (!s.hudArranged) {  // the first time everything stands arranged by itself, unless places were saved before
        if (!s.hud.known) s.hud.moved.fill(false);
        s.hudArranged = true;
    }
    if (s.hudGrab < 0) hudSettle(s);  // not the one in your hand: it may hover over the others until you let go
    const On on = hudOn(s), beside = hudBeside(s);
    const Sizes& size = s.hudNow.size;
    const HudGround g = hudGround(s.wide);
    const float mx = (in.mx - g.x) / g.w, my = (in.my - g.y) / g.h;  // the pointer on the player's screen
    Spots at = hudSpots(s);
    const auto isOn = [&](int k) { return k >= 0 && k < kCount && on[static_cast<size_t>(k)]; };
    const auto canMove = [&](int k) { return isOn(k) && !beside[static_cast<size_t>(k)]; };
    const auto nextOn = [&](int from, int dir) {
        for (int i = 1; i <= kCount; ++i) {
            const int k = ((from + dir * i) % kCount + kCount) % kCount;
            if (canMove(k)) return k;
        }
        return -1;
    };
    if (!canMove(s.hudPick)) s.hudPick = -1;
    if (!canMove(s.hudGrab)) s.hudGrab = -1;
    int hot = -1;
    if (in.mouse && s.hudGrab < 0) {
        float least = 9.f;
        for (int k = 0; k < kCount; ++k) {
            const Size z = size[static_cast<size_t>(k)];
            const Spot p = at[static_cast<size_t>(k)];
            if (canMove(k) && mx >= p.x && mx < p.x + z.w && my >= p.y && my < p.y + z.h && z.w * z.h < least) hot = k, least = z.w * z.h;
        }
    }
    float guideX = -1.f, guideY = -1.f;  // a line through the ground where something caught
    bool covers = false;
    const auto put = [&](int k, Spot p) {
        const size_t w = static_cast<size_t>(k);
        p.x = std::clamp(p.x, 0.f, std::max(0.f, 1.f - size[w].w)), p.y = std::clamp(p.y, 0.f, std::max(0.f, 1.f - size[w].h));
        s.hud.spots[w] = p, s.hud.moved[w] = true, at[w] = p;
    };
    if (in.click && hot >= 0) {
        s.hudGrab = s.hudPick = hot, s.hudNote = 0;
        s.hudGrabX = mx - at[static_cast<size_t>(hot)].x, s.hudGrabY = my - at[static_cast<size_t>(hot)].y;
        s.hudBefore = at[static_cast<size_t>(hot)], s.hudBeforeMoved = s.hud.moved[static_cast<size_t>(hot)];
    } else if (in.click && in.mouse && mx >= 0.f && mx <= 1.f && my >= 0.f && my <= 1.f) {
        s.hudPick = -1;
    }
    if (s.hudGrab >= 0) {
        const int k = s.hudGrab;
        const size_t w = static_cast<size_t>(k);
        const Size z = size[w];
        if (in.held) {
            Spot p{std::clamp(mx - s.hudGrabX, 0.f, std::max(0.f, 1.f - z.w)), std::clamp(my - s.hudGrabY, 0.f, std::max(0.f, 1.f - z.h)), false};
            if (std::fabs(p.x - s.hudBefore.x) > 0.0008f || std::fabs(p.y - s.hudBefore.y) > 0.0008f || s.hud.moved[w]) {
                // the magnet: the middle first, then the edges and the neighbours
                float bestX = kHudCatchX, bestY = kHudCatchY, toX = p.x, toY = p.y, lineX = -1.f, lineY = -1.f;
                const auto tryX = [&](float x, float where) {
                    if (std::fabs(x - p.x) < bestX) bestX = std::fabs(x - p.x), toX = x, lineX = where;
                };
                const auto tryY = [&](float y, float where) {
                    if (std::fabs(y - p.y) < bestY) bestY = std::fabs(y - p.y), toY = y, lineY = where;
                };
                tryX(kEdgeX, kEdgeX), tryX(1.f - kEdgeX - z.w, 1.f - kEdgeX);
                tryY(kEdgeY, kEdgeY), tryY(1.f - kEdgeY - z.h, 1.f - kEdgeY), tryY(kTopY, kTopY);
                for (int o = 0; o < kCount; ++o) {
                    if (o == k || !isOn(o)) continue;
                    const Spot q = at[static_cast<size_t>(o)];
                    const Size qz = size[static_cast<size_t>(o)];
                    tryX(q.x, q.x), tryX(q.x + qz.w - z.w, q.x + qz.w), tryX(q.x + qz.w + kGapX, q.x + qz.w), tryX(q.x - kGapX - z.w, q.x);
                    tryY(q.y, q.y), tryY(q.y + qz.h - z.h, q.y + qz.h), tryY(q.y + qz.h + kGapY, q.y + qz.h), tryY(q.y - kGapY - z.h, q.y);
                }
                if (nearMid(p.x, z.w)) p.x = midX(z.w), p.mid = true, guideX = 0.5f;
                else p.x = toX, guideX = lineX;
                p.y = toY, guideY = lineY;
                put(k, p);
                covers = !hudStays(s, k, at);
            }
        } else {  // let go: it stays, unless it would lie on another one
            if (s.hud.moved[w] && !hudStays(s, k, at)) {
                s.hud.spots[w] = s.hudBefore, s.hud.moved[w] = s.hudBeforeMoved, s.hudNote = 1;
                at = hudSpots(s);
            }
            s.hudGrab = -1;
        }
    } else if (in.left || in.right || in.up || in.down || in.space) {
        if (in.space || s.hudPick < 0) {
            s.hudPick = nextOn(s.hudPick < 0 ? kCount - 1 : s.hudPick, 1), s.hudNote = 0;
        } else {
            const int k = s.hudPick;
            const size_t w = static_cast<size_t>(k);
            const Spot was = at[w];
            const bool wasMoved = s.hud.moved[w];
            Spot p = was;
            const int dx = in.right ? 1 : in.left ? -1 : 0;
            if (dx) {
                // out of the middle in one step, and into it as soon as it is near enough
                if (p.mid) p.x = midX(size[w].w) + dx * (kMidCatch + kHudStepX / 2), p.mid = false;
                else p.x += dx * kHudStepX;
                p.x = std::clamp(p.x, 0.f, std::max(0.f, 1.f - size[w].w));
                if (nearMid(p.x, size[w].w)) p.x = midX(size[w].w), p.mid = true;
            }
            if (in.down) p.y += kHudStepY;
            if (in.up) p.y -= kHudStepY;
            put(k, p);
            s.hudNote = 0;
            if (!hudStays(s, k, at)) s.hud.spots[w] = was, s.hud.moved[w] = wasMoved, s.hudNote = 1, at = hudSpots(s);
        }
    }

    // the ground
    shadow(c, g.x, g.y, g.w, g.h, 0.012f, 0.016f);
    roundedBlend(c, g.x, g.y, g.w, g.h, 0.012f, col(0x1B232A), col(0x2A363D));
    ring(c, g.x, g.y, g.w, g.h, 0.012f, vhslate::kHair, col(0x46535B));
    const auto GX = [&](float fx) { return g.x + fx * g.w; };
    const auto GY = [&](float fy) { return g.y + fy * g.h; };
    const int shown = s.hudGrab >= 0 ? s.hudGrab : s.hudPick;
    const bool midShown = shown >= 0 && at[static_cast<size_t>(shown)].mid;
    if (midShown || guideX == 0.5f) c.rect(GX(0.5f) - 0.0006f, g.y + 0.006f, 0.0012f, g.h - 0.012f, seen(kMint, 0x90));
    else if (guideX >= 0.f) c.rect(GX(guideX) - 0.0005f, g.y + 0.006f, 0.0010f, g.h - 0.012f, seen(kText, 0x50));
    if (guideY >= 0.f) c.rect(g.x + 0.006f * kAspect, GY(guideY) - 0.0009f, g.w - 0.012f * kAspect, 0.0018f, seen(kText, 0x50));
    for (int pass = 0; pass < 2; ++pass)  // the one in your hand on top
        for (int k = 0; k < kCount; ++k) {
            if (!isOn(k) || (k == s.hudGrab) != (pass == 1)) continue;
            const Spot p = at[static_cast<size_t>(k)];
            const Size z = size[static_cast<size_t>(k)];
            const float x = GX(p.x), y = GY(p.y), w = z.w * g.w, h = z.h * g.h;
            if (k == s.hudGrab) shadow(c, x, y, w, h, std::min(0.011f, h * 0.20f), 0.014f);
            miniWidget(c, s, k, x, y, w, h, 1.f, true, &vhwlook::kAll[vhdesigns::lookOf(s.designNow, s.design, k)]);
            const float pad = 0.004f;
            if (k == shown) ring(c, x - pad * kAspect, y - pad, w + 2 * pad * kAspect, h + 2 * pad, std::min(0.011f, h * 0.20f) + pad, vhslate::kFocus, covers ? kRed : kMint);
            else if (k == hot) ring(c, x - pad * kAspect, y - pad, w + 2 * pad * kAspect, h + 2 * pad, std::min(0.011f, h * 0.20f) + pad, vhslate::kHair * 1.3f, seen(kText, 0x90));
        }
    const int named = shown >= 0 ? shown : hot;
    if (named >= 0) {  // its name on a small pill, above it or under it; a centred one says so
        const int part = vhiface::partOfWidget(named);
        const Spot p = at[static_cast<size_t>(named)];
        const Size z = size[static_cast<size_t>(named)];
        std::string name = part >= 0 ? T(s, kParts[part].name) : "";
        if (p.mid) name += std::string("  \xC2\xB7  ") + T(s, "centred");
        const float size16 = 0.0150f, tw = textWidth(name.c_str(), size16) + 0.020f, th = 0.028f;
        // above it, under it or beside it: the first place on the ground where it lies on no other display
        const float midX0 = GX(p.x + z.w / 2), midY0 = GY(p.y + z.h / 2) - th / 2, off = 0.010f;
        const float tries[4][2] = {{midX0, GY(p.y) - th - off}, {midX0, GY(p.y + z.h) + off}, {GX(p.x + z.w) + off * kAspect + tw / 2, midY0}, {GX(p.x) - off * kAspect - tw / 2, midY0}};
        float cx = std::clamp(midX0, g.x + tw / 2 + 0.004f, g.x + g.w - tw / 2 - 0.004f), ty = GY(p.y + z.h) + off;
        for (const auto& t : tries) {
            bool free = t[0] - tw / 2 >= g.x + 0.004f && t[0] + tw / 2 <= g.x + g.w - 0.004f && t[1] >= g.y + 0.004f && t[1] + th <= g.y + g.h - 0.004f;
            for (int o = 0; o < kCount && free; ++o) {
                if (o == named || !isOn(o)) continue;
                const Spot q = at[static_cast<size_t>(o)];
                const Size qz = size[static_cast<size_t>(o)];
                free = t[0] + tw / 2 <= GX(q.x) || t[0] - tw / 2 >= GX(q.x + qz.w) || t[1] + th <= GY(q.y) || t[1] >= GY(q.y + qz.h);
            }
            if (free) {
                cx = t[0], ty = t[1];
                break;
            }
        }
        rounded(c, cx - tw / 2, ty, tw, th, th / 2, p.mid ? kMint : kLift);
        label(c, name.c_str(), cx, ty + th / 2, size16, p.mid ? kInk : kText, 1);
    }
    if (!hudCount(s.hud.choice) || nextOn(0, 1) < 0)
        label(c, T(s, "Nothing of ours is on the screen with this choice."), 0.5f, g.y + g.h / 2, look::kBody, kText2, 1, g.w - 0.04f);

    // the action row: Back, Put in order, Continue
    const int go = actions(c, in, s, T(s, "Continue"), false);
    const bool undo = s.hudPutThere && !hudMovedCount(s);  // just put in order: your places can come back
    const char* order = T(s, undo ? "Put my places back" : "Put in order");
    const float ow = buttonWidth(order, vhslate::kButton, 0.15f), ox = 0.5f - ow / 2;
    if (button(c, in, ox, kActY, ow, vhslate::kButton, order, SECONDARY)) {
        if (undo) s.hud.moved = s.hudPut.moved, s.hud.spots = s.hudPut.spots, s.hudPutThere = false;
        else s.hudPutThere = hudMovedCount(s) > 0, s.hudPut = s.hud, s.hud.moved.fill(false);
        s.hudNote = 0, s.hudGrab = -1;
    }
    const int moved = hudMovedCount(s);
    const std::string state = moved ? std::string(T(s, "Placed by hand:")) + " " + std::to_string(moved) : std::string(T(s, "Arranged by itself"));
    label(c, state.c_str(), kL + 0.145f, kActY + vhslate::kButton / 2, look::kCaption, kText2, 0, ox - 0.012f - (kL + 0.145f));
    // under the headline: how it works, or what just happened
    bool pile = false;  // only an arrangement from before can be like that: the displays have grown since, and nothing of yours is moved unasked
    if (s.hudGrab < 0)
        for (int k = 0; k < kCount && !pile; ++k) pile = isOn(k) && hudCovers(s, k, at);
    if (s.hudNote == 1) label(c, T(s, "No room there: it went back."), 0.5f, 0.150f, look::kCaption, kAmber, 1, 0.84f);
    else if (pile) label(c, T(s, "Some of your displays lie on each other. Drag them apart, or press \"Put in order\"."), 0.5f, 0.150f, look::kCaption, kAmber, 1, 0.84f);
    else label(c, T(s, "Drag a display to its place. It catches on edges, on its neighbours and on the middle."), 0.5f, 0.150f, look::kCaption, kText2, 1, 0.84f);
    footer(c, {{T(s, "Space"), T(s, "Next display")}, {"\xE2\x86\x90 \xE2\x86\x91 \xE2\x86\x93 \xE2\x86\x92", T(s, "Move it")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go > 0) s.hudGrab = -1, turnTo(s, PROFILE);
    else if (go < 0) s.hudGrab = -1, turnTo(s, DESIGNS);
}
}  // namespace vhlaunchui
