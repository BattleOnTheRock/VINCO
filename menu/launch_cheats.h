// The page "Cheats are still on" of the launch screen: between "Start" and the loading page, only when the settings of last time have some on
// (cheats.h). Keep them, or all off. Nothing is chosen beforehand: the Enter that pressed "Start" must not answer. Esc leads back to the first page.
// Included by launch_ui.h. Plain C++17, no Windows: tests/launchtest.cpp.
#pragma once

namespace vhlaunchui {

inline constexpr const char* kCheatsText[] = {
    "These are still switched on from last time. They change how the game and the mods play: with \"Never wanted\" on, for example, no police comes, whatever you do.",
    "Together with mods, cheats can also have effects that nobody can foresee.",
};
inline constexpr int kCheatsShown = 12;  // names in two columns; more than that are counted
inline constexpr float kCheatsQuiet = 0.6f;

// A question with two answers of one size, and nothing chosen: S.sel is -1 until a key or the pointer puts the focus somewhere. -1 no answer yet,
// 0 the left one, 1 the right one. Shared with launch_trouble.h; the arrows are read here.
inline int eitherOr(const Canvas& c, State& s, const Input& in, const char* question, const char* left, const char* right, const char* below) {
    if (in.left || in.right) s.sel = in.right ? 1 : 0;
    if ((in.up || in.down) && s.sel < 0) s.sel = 0;
    const float h = 0.062f, w = std::max(buttonWidth(left, h, 0.23f), buttonWidth(right, h, 0.23f)), gap = 0.020f;
    int fire = in.enter || in.space ? s.sel : -1;
    label(c, question, 0.5f, 0.722f, look::kTitle, kText, 1, 0.84f);
    if (button(c, in, 0.5f - gap / 2 - w, 0.756f, w, h, left, SECONDARY, s.sel == 0)) fire = 0;
    if (button(c, in, 0.5f + gap / 2, 0.756f, w, h, right, SECONDARY, s.sel == 1)) fire = 1;
    label(c, below, 0.5f, 0.862f, look::kCaption, kText2, 1, 0.84f);
    return fire;
}

inline Action pageCheats(const Canvas& c, State& s, const Input& given) {
    Input in = given;
    if (s.motion && s.t - s.turnedAt < kCheatsQuiet) in.click = in.enter = in.space = false;
    enum { KEEP, OFF };
    const std::string title = std::string(T(s, "Cheats are still on")) + " (" + std::to_string(s.cheats.size()) + ")";
    label(c, title.c_str(), 0.5f, 0.136f, look::kH1, kText, 1, 0.84f);
    panel(c, kL, 0.186f, kR - kL, 0.500f);
    float y = 0.206f;
    y = para(c, T(s, kCheatsText[0]), kL + 0.024f, y, kR - kL - 0.048f, look::kBody, kText) + 0.022f;
    const int all = static_cast<int>(s.cheats.size()), shown = all > kCheatsShown ? kCheatsShown - 1 : all;
    const float wide = (kR - kL - 0.048f) / 2, row = 0.0365f;
    const auto place = [&](int i, const char* text, uint32_t colour) { label(c, text, kL + 0.024f + static_cast<float>(i % 2) * wide, y + 0.014f + static_cast<float>(i / 2) * row, look::kSmall, colour, 0, wide - 0.020f); };
    for (int i = 0; i < shown; ++i) place(i, (std::string("\xC2\xB7  ") + T(s, s.cheats[static_cast<std::size_t>(i)].c_str())).c_str(), kAmber);
    if (all > shown) place(shown, ("+ " + std::to_string(all - shown)).c_str(), kText2);
    y += static_cast<float>((std::min(all, kCheatsShown) + 1) / 2) * row + 0.014f;
    y = para(c, T(s, kCheatsText[1]), kL + 0.024f, y, kR - kL - 0.048f, look::kBody, kText2);
    if (y > 0.692f) countCut(c);
    const int fire = eitherOr(c, s, in, T(s, "Keep these cheats?"), T(s, "Yes, keep them on"), T(s, "No, all of them off"),
                              T(s, "Everything else in your settings stays as it is. You find each of them again in the menu (F4)."));
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Back")}});
    if (fire >= 0) return fire == KEEP ? CHEATS_KEEP : CHEATS_OFF;
    if (in.esc) turnTo(s, HOME);
    return NONE;
}

}  // namespace vhlaunchui
