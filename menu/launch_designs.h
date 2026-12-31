// The setup assistant's page "How should it look?" (2026-12-31), between "What do you want to see?" and "Where should it be?": every design the
// displays can have, drawn, and the choice large on a small sample of the screen. One press gives everything the same design; under it what has
// a look of its own. Which designs there are: vhwlook::kAll and vhdesigns::kKinds. What is not touched stays as it is, and is not written.
// The displays are the small copies of launch_interface.h, in the colours the menu draws the real ones with: the real drawing belongs to the
// script's fiber, which does not run yet. SETTINGS > Designs in the menu shows the real ones.
// Included by launch_ui.h behind launch_interface.h. Plain C++17, no Windows: tests/launchtest.cpp.
#pragma once

namespace vhlaunchui {
constexpr int kOneSel = 100;  // the focus: 0.. a design, kOneSel + k a single one, kHudBackSel the step back

inline void designSettle(State& s) {  // after every change on the page
    if (vhdesigns::same(s.designNow, s.design)) s.design = {};
    // the navigation is as large as its look: the next page and the places reckon with it
    const int nav = vhdesigns::valueOf(s.designNow, s.design, vhdesigns::NAVI);
    if (nav == s.hudNow.nav) return;
    const vhlayout::Size was = vhlayout::kNavSizes[std::clamp(s.hudNow.nav, 0, 2)], is = vhlayout::kNavSizes[nav];
    vhlayout::Size& z = s.hudNow.size[vhlayout::NAV];
    z.w *= is.w / was.w, z.h *= is.h / was.h, s.hudNow.nav = nav;
}
inline void designForAll(State& s, int look) {
    s.design.all = look, s.design.one[vhdesigns::SKIN] = -1;  // one press for everything: the menu goes with it again
    designSettle(s);
}
inline void designNext(State& s, int k, int by) {
    const int n = vhdesigns::kKinds[k].count;
    s.design.one[static_cast<size_t>(k)] = (vhdesigns::valueOf(s.designNow, s.design, k) + by + n) % n;
    designSettle(s);
}
inline const char* designWord(const State& s, int k, int value) {  // one word can mean something else in another row: "Bar" (vhlang asks the same way)
    const std::string word = vhdesigns::kKinds[k].choices[static_cast<size_t>(value)], own = std::string(vhdesigns::kKinds[k].row) + " | " + word;
    return s.lang != EN && s.dict && s.dict->count(own) ? T(s, own.c_str()) : T(s, vhdesigns::kKinds[k].choices[static_cast<size_t>(value)]);
}
inline std::string designName(const State& s) {  // for the summary
    const int look = vhdesigns::allShown(s.designNow, s.design);
    return look < 0 ? T(s, "Several designs") : T(s, vhwlook::kAll[look].name);
}
inline vhiface::Ini designToWrite(const State& s, int before) { return vhdesigns::written(s.designNow, s.design, before); }
inline void designWritten(State& s) { s.designNow = vhdesigns::after(s.designNow, s.design), s.design = {}; }

// ---- the sample ------------------------------------------------------------------------------------------------
inline void sampleStreet(const Canvas& c, float x, float y, float w, float h) {  // an evening in town: light and dark behind the cards
    roundedBlend(c, x, y, w, h, 0.012f, col(0x35506E), col(0xB48A72));
    static const float houses[][3] = {{0.02f, 0.13f, 0.30f}, {0.16f, 0.09f, 0.44f}, {0.27f, 0.15f, 0.24f}, {0.45f, 0.08f, 0.50f}, {0.55f, 0.13f, 0.33f}, {0.70f, 0.10f, 0.55f}, {0.82f, 0.16f, 0.38f}};
    const float ground = y + 0.72f * h;
    int n = 0;
    for (const auto& b : houses) {
        c.rect(x + b[0] * w, ground - b[2] * h, b[1] * w, b[2] * h, col(n++ % 2 ? 0x2C3A4A : 0x384757));
        for (int i = 0; i < 3; ++i) c.rect(x + (b[0] + 0.02f + 0.03f * static_cast<float>(i)) * w, ground - (b[2] - 0.05f - 0.06f * static_cast<float>(i)) * h, 0.010f * w, 0.020f * h, col(0xE9C98A, 0xB0));
    }
    c.rect(x + 0.006f, ground, w - 0.012f, y + h - ground - 0.012f, col(0x4B4F55));
    for (int i = 0; i < 5; ++i) c.rect(x + (0.08f + 0.19f * static_cast<float>(i)) * w, y + 0.86f * h, 0.09f * w, 0.010f * h, col(0xD9D2C0, 0xC0));
}
// The menu: its tabs, its list and a few rows with their switches, in the colours of its skin (theme.h: the look Modern, and Slate).
inline void sampleMenu(const Canvas& c, const State& s, float x, float y, float w, float h) {
    const bool slate = vhdesigns::valueOf(s.designNow, s.design, vhdesigns::SKIN) == 1;
    const uint32_t ground = col(slate ? 0x1E272B : 0x09121B, 0xEC), row = col(slate ? 0x29353A : 0x0F1C28), edge = col(slate ? 0x4A5F62 : 0x1F5A63), accent = col(slate ? 0x91D5C7 : 0x2EE6DC),
                   text = col(slate ? 0xEFF4F1 : 0xF2F6FA), quiet = col(slate ? 0x7F8E8A : 0x8193A6), off = col(slate ? 0x4B5A60 : 0x46566A);
    rounded(c, x, y, w, h, 0.007f, ground), ring(c, x, y, w, h, 0.007f, vhslate::kHair, edge);
    label(c, T(s, "Menu"), x + 0.05f * w, y + 0.11f * h, 0.0145f, text, 0, 0.30f * w);
    for (int i = 0; i < 4; ++i) rounded(c, x + (0.40f + 0.145f * static_cast<float>(i)) * w, y + 0.075f * h, 0.12f * w, 0.07f * h, 0.003f, i == 1 ? accent : row);
    for (int i = 0; i < 5; ++i) rounded(c, x + 0.05f * w, y + (0.27f + 0.135f * static_cast<float>(i)) * h, (i % 2 ? 0.18f : 0.23f) * w, 0.045f * h, 0.002f, i == 0 ? accent : quiet);
    for (int i = 0; i < 4; ++i) {
        const float ry = y + (0.235f + 0.180f * static_cast<float>(i)) * h, rh = 0.145f * h;
        rounded(c, x + 0.36f * w, ry, 0.59f * w, rh, 0.004f, row);
        rounded(c, x + 0.40f * w, ry + rh * 0.36f, (i % 2 ? 0.22f : 0.30f) * w, rh * 0.28f, 0.002f, text);
        const float sw = 0.030f * kAspect, sh = 0.014f, sx = x + 0.92f * w - sw, sy = ry + (rh - sh) / 2;
        rounded(c, sx, sy, sw, sh, sh / 2, i % 2 ? off : accent);
        disc(c, i % 2 ? sx + sh / 2 * kAspect : sx + sw - sh / 2 * kAspect, sy + sh / 2, sh * 0.36f, i % 2 ? text : ground);
    }
}
// What the menu and the mods say: small and see-through as notes_small.h draws it, or larger and solid as before.
inline void sampleNotice(const Canvas& c, const State& s, float cx, float yMid) {
    const bool tiny = vhdesigns::valueOf(s.designNow, s.design, vhdesigns::TALK) == 0;
    const vhpanel::Skin full = vhpanel::panelSkin(true, [](uint32_t v) { return v; }), k = tiny ? vhpanel::seeThrough(full, 0.3f) : full;
    const char* const words = T(s, "Messages look like this");
    const float size = tiny ? 0.0145f : 0.0170f, w = textWidth(words, size) + (tiny ? 0.022f : 0.040f), h = tiny ? 0.032f : 0.052f, x = cx - w / 2, y = yMid - h / 2, r = tiny ? 0.007f : 0.010f;
    rounded(c, x, y, w, h, r, tiny ? seen(k.bar, static_cast<uint32_t>(vhpanel::dense(0.3f) * 255.f)) : k.ground);
    ring(c, x, y, w, h, r, vhslate::kHair, tiny ? seen(k.line, 0x90) : k.line);
    if (!tiny) rounded(c, x + 0.006f, y + 0.010f, 0.0022f, h - 0.020f, 0.001f, k.accent);
    label(c, words, cx + (tiny ? 0.f : 0.004f), yMid, size, k.text, 1);
}
inline void sampleCross(const Canvas& c, const State& s, float cx, float cy) {  // crosshairAt in weapon_widget.inc, a little larger
    const int is = vhdesigns::valueOf(s.designNow, s.design, vhdesigns::CROSS);
    const float px = 1.5f / 1080.f;
    const auto bar = [&](float dx, float dy, float w, float h) {
        for (const float g : {1.f, 0.f}) c.rect(cx + (dx - w / 2 - g) * px * kAspect, cy + (dy - h / 2 - g) * px, (w + 2 * g) * px * kAspect, (h + 2 * g) * px, g > 0.f ? 0x000000A0u : 0xF5F7FAFFu);
    };
    if (is == 1 || is == 2) bar(-10.5f, 0.f, 9.f, 2.f), bar(10.5f, 0.f, 9.f, 2.f), bar(0.f, -10.5f, 2.f, 9.f), bar(0.f, 10.5f, 2.f, 9.f);
    if (is == 3) ring(c, cx - 14.f * px * kAspect, cy - 14.f * px, 28.f * px * kAspect, 28.f * px, 14.f * px, 4.f * px, 0x000000A0u), ring(c, cx - 13.f * px * kAspect, cy - 13.f * px, 26.f * px * kAspect, 26.f * px, 13.f * px, 2.f * px, 0xF5F7FAFFu);
    if (is != 1) bar(0.f, 0.f, 3.f, 3.f);
}
inline void sampleScreen(const Canvas& c, const State& s, float x, float y, float w, float h) {
    using namespace vhlayout;
    sampleStreet(c, x, y, w, h);
    const auto X = [&](float u) { return x + u * w; };
    const auto Y = [&](float v) { return y + v * h; };
    sampleMenu(c, s, X(0.235f), Y(0.17f), 0.37f * w, 0.42f * h);
    sampleCross(c, s, X(0.71f), Y(0.38f));
    sampleNotice(c, s, X(0.47f), Y(0.685f));
    if (hudCount(s.hud.choice)) {  // nothing of ours on the screen: then only what the menu says is ours
        constexpr float kLarger = 1.45f;  // than on the real screen, to be seen at all
        const auto put = [&](int k, float u, float v, const vhwlook::Look& as) {  // U, V: its corner, from the right or from below when negative
            const Size z = k == NAV ? kNavSizes[vhdesigns::valueOf(s.designNow, s.design, vhdesigns::NAVI)] : kFull[static_cast<size_t>(k)];
            const float ww = z.w * kLarger, wh = z.h * kLarger;
            miniWidget(c, s, k, X(u < 0.f ? 1.f + u - ww : u), Y(v < 0.f ? 1.f + v - wh : v), ww * w, wh * h, 1.f, true, &as);
        };
        const auto look = [&](int k) -> const vhwlook::Look& { return vhwlook::kAll[vhdesigns::lookOf(s.designNow, s.design, k)]; };
        put(WEATHER, 0.015f, 0.025f, look(WEATHER)), put(MONEY, -0.015f, 0.025f, look(MONEY)), put(STATUS, 0.015f, -0.025f, look(STATUS));
        const Size nav = kNavSizes[vhdesigns::valueOf(s.designNow, s.design, vhdesigns::NAVI)];
        put(NAV, 0.5f - nav.w * kLarger / 2, -0.025f, look(NAV));
        if (vhdesigns::valueOf(s.designNow, s.design, vhdesigns::SPEEDO) == 0) put(SPEEDO, -0.015f, -0.025f, look(SPEEDO));
        else label(c, "42 mph", X(0.985f), Y(0.94f), 0.0240f, look(SPEEDO).text1, 2);
    }
    ring(c, x, y, w, h, 0.012f, vhslate::kHair, col(0x46535B));
}

// ---- the page -------------------------------------------------------------------------------------------------
constexpr float kDesignY = 0.236f, kDesignH = 0.380f, kDesignW = 0.322f;
inline HudBox designRow(int i) {
    const float h = std::min(0.0600f, kDesignH / static_cast<float>(vhwlook::kLooks));
    return {kL, kDesignY + static_cast<float>(i) * h, kDesignW, h};
}
inline HudBox designOne(int k) {
    const float gap = 0.012f, w = (kR - kL - 2 * gap) / 3;
    return {kL + static_cast<float>(k % 3) * (w + gap), 0.7000f + static_cast<float>(k / 3) * 0.0500f, w, 0.0460f};
}
inline void pageDesigns(const Canvas& c, State& s, const Input& in) {
    using namespace vhdesigns;
    head(c, T(s, "How should it look?"), T(s, "One press gives everything the same design. The picture shows it before anything is changed."));
    const auto mayBack = [&] { return !same(s.designNow, s.design); };
    const int last = vhwlook::kLooks - 1, now = allNow(s.designNow), chosen = allShown(s.designNow, s.design);
    if (s.sel == kHudBackSel && !mayBack()) s.sel = 0;
    if (s.sel == kHudBackSel) {
        if (in.up) s.sel = kOneSel + 3;
    } else if (s.sel < kOneSel) {
        s.sel = std::clamp(s.sel, 0, last);
        if (in.up && s.sel > 0) --s.sel;
        else if (in.down) s.sel = s.sel < last ? s.sel + 1 : kOneSel;
        else if (in.right) s.sel = kOneSel;
    } else {
        const int k = std::clamp(s.sel - kOneSel, 0, kOnes - 1);
        s.sel = kOneSel + k;
        if (in.left) s.sel = k > 0 ? s.sel - 1 : std::max(0, chosen);
        else if (in.right && k + 1 < kOnes) ++s.sel;
        else if (in.up) s.sel = k >= 3 ? s.sel - 3 : last;
        else if (in.down) s.sel = k < 3 ? kOneSel + std::min(k + 3, kOnes - 1) : mayBack() ? kHudBackSel : s.sel;
    }
    int tell = s.sel < kOneSel ? s.sel : std::max(0, chosen);
    for (int i = 0; i <= last; ++i) {  // the designs: a small mark of each, its name
        const vhwlook::Look& d = vhwlook::kAll[i];
        const auto [x, y, w, h] = designRow(i);
        const bool hot = inside(in, x, y, w, h), on = i == chosen;
        if (hot) tell = i;
        if ((hot && in.click) || (s.sel == i && in.space)) s.sel = i, designForAll(s, i);
        surface(c, x, y + 0.002f, w, h - 0.004f, look::kRoundRow, on ? kTint : hot ? kRaised : kSurface, 0.f);
        if (s.sel == i) focusRing(c, x + 0.002f, y + 0.005f, w - 0.004f, h - 0.010f, look::kRoundRow);
        else if (on) ring(c, x, y + 0.002f, w, h - 0.004f, look::kRoundRow, 0.0022f, kMint);
        const float bh = h - 0.018f, bw = 0.066f, bx = x + 0.010f, by = y + (h - bh) / 2;
        roundedBlend(c, bx, by, bw, bh, 0.004f, col(0x35506E), col(0xB48A72));
        if (d.card & 0xFFu) roundedBlend(c, bx + 0.006f, by + 0.004f, bw - 0.012f, bh - 0.008f, 0.004f, d.card, d.low);
        if (d.rim) ring(c, bx + 0.006f, by + 0.004f, bw - 0.012f, bh - 0.008f, 0.004f, 0.0012f, d.rim);
        const float lx = bx + 0.011f, lw = bw - 0.022f, lh = 0.0034f;
        for (int row = 0; row < 2; ++row) {
            const float ly = by + bh * (row ? 0.62f : 0.34f);
            if (d.edge) c.rect(lx - 0.0006f, ly - 0.001f, (row ? lw : lw * 0.6f) + 0.0012f, lh + 0.002f, 0x000000A0);
            if (row) rounded(c, lx, ly, lw, lh, lh / 2, seen(d.text2, 0x50)), rounded(c, lx, ly, lw * 0.35f, lh, lh / 2, d.mark), rounded(c, lx + lw * 0.30f, ly, lw * 0.35f, lh, lh / 2, d.mark2);
            else rounded(c, lx, ly, lw * 0.6f, lh, lh / 2, d.text1);
        }
        const std::string is = i == now ? T(s, "as it is now") : "";
        const float iw = is.empty() ? 0.f : textWidth(is.c_str(), look::kCaption) + 0.010f, tx = bx + bw + 0.014f;
        label(c, T(s, d.name), tx, y + h / 2, look::kSmall, on || hot ? kText : kText2, 0, x + w - 0.012f - iw - tx);
        if (iw > 0.f) label(c, is.c_str(), x + w - 0.012f, y + h / 2, look::kCaption, on ? kMint : kText2, 2);
    }
    const float sh = kDesignH, sw = sh;  // the shape of a 16:9 screen
    sampleScreen(c, s, kR - sw, kDesignY, sw, sh);
    std::string words = std::string(T(s, vhwlook::kAll[tell].name)) + ": " + T(s, vhwlook::kAll[tell].text);
    if (!hudCount(s.hud.choice)) words = T(s, "You chose no display of ours, so this is for the menu and its messages. You can switch displays on later.");
    para(c, words, kL, 0.6260f, kR - kL, look::kCaption, kText2, 1, 2);
    label(c, T(s, "Or choose one by one. All of it is in the menu, too: SETTINGS > Designs."), 0.5f, 0.6860f, look::kCaption, kQuiet, 1, kR - kL);
    for (int k = 0; k < kOnes; ++k) {
        const auto [x, y, w, h] = designOne(k);
        const bool hot = inside(in, x, y, w, h), focus = s.sel == kOneSel + k;
        if ((hot && in.click) || (focus && in.space)) s.sel = kOneSel + k, designNext(s, k, 1);
        rounded(c, x, y, w, h, look::kRoundRow, hot ? kRaised : kSurface);
        if (focus) ring(c, x, y, w, h, look::kRoundRow, vhslate::kFocus, kMint);
        const int is = valueOf(s.designNow, s.design, k);
        const bool other = is != s.designNow.one[static_cast<size_t>(k)];
        label(c, T(s, kKinds[k].row), x + 0.012f, y + 0.0135f, 0.0145f, kText2, 0, w - 0.024f);
        label(c, designWord(s, k, is), x + 0.012f, y + 0.0320f, look::kCaption, other ? kMint : kText, 0, w - 0.050f);
        for (int i = 0; i < kKinds[k].count; ++i) disc(c, x + w - 0.012f - static_cast<float>(kKinds[k].count - 1 - i) * 0.0065f, y + 0.0320f, 0.0032f, i == is ? kMint : kText3);
    }
    const int go = actions(c, in, s, T(s, "Continue"), false);
    if (mayBack()) {
        const char* const back = T(s, "Back to how it is now");
        const float bw = buttonWidth(back, vhslate::kButton, 0.15f);
        if (button(c, in, 0.5f - bw / 2, kActY, bw, vhslate::kButton, back, SECONDARY, s.sel == kHudBackSel) || (in.space && s.sel == kHudBackSel)) s.design = {}, designSettle(s);
    } else {
        label(c, T(s, "As it is now"), 0.5f, kActY + vhslate::kButton / 2, look::kSmall, kText2, 1, 0.30f);
    }
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x91 \xE2\x86\x93 \xE2\x86\x92", T(s, "Navigate")}, {T(s, "Space"), T(s, "Choose")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go) turnTo(s, go > 0 ? PLACE : SEE);
}
}  // namespace vhlaunchui
