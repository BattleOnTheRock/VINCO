// The page "The last start did not end well" of the launch screen: before everything but the language, only when the last start never came as
// far as the game or crashed soon after it (last_run.h). As usual, or once without any mod. Nothing is chosen beforehand, nothing is written:
// the wish holds for this start only. Esc is "as usual". It leads to the page that is due next, and the game only starts there.
// Included by launch_ui.h behind launch_cheats.h, whose question it shares. Plain C++17, no Windows: tests/launchtest.cpp.
#pragma once

namespace vhlaunchui {

inline constexpr const char* kTroubleText[] = {
    "After \"Start\" the game did not come as far as the city. If you closed it yourself, all is well.",
    "The game crashed within a few minutes of the last start. A mod can be the reason, but also the program that runs the game, or the game itself.",
    "Without mods: for this one start every mod stays off, ours and those of others. The menu is there as always. Your switches, your settings and your progress stay as they are, and at the next start the mods run again.",
    "To find the mod to blame, or for a report: SETTINGS > About in the menu (F4). The logs are in the folder VINCO/logs, inside your mods folder.",
};

inline Action pageTrouble(const Canvas& c, State& s, const Input& given) {
    Input in = given;
    if (s.motion && s.t - s.turnedAt < kCheatsQuiet) in.click = in.enter = in.space = in.esc = false;
    enum { USUAL, WITHOUT };
    const bool crashed = s.last.how != vhlastrun::NOT_REACHED;
    label(c, T(s, "The last start did not end well"), 0.5f, 0.136f, look::kH1, kText, 1, 0.84f);
    panel(c, kL, 0.186f, kR - kL, 0.430f);
    const float x = kL + 0.024f, wide = kR - kL - 0.048f;
    float y = para(c, T(s, kTroubleText[crashed ? 1 : 0]), x, 0.206f, wide, look::kBody, kText) + 0.018f;
    const auto fact = [&](const char* what, const std::string& is) {  // out of the report: cut when it is long, and in no language's table
        if (is.empty()) return;
        const std::string name = std::string(T(s, what)) + " ";
        const float w = textWidth(name.c_str(), look::kSmall);
        label(c, name.c_str(), x, y + 0.014f, look::kSmall, kText2);
        label(c, shortened(is, wide - w, look::kSmall).c_str(), x + w, y + 0.014f, look::kSmall, kAmber);
        y += 0.034f;
    };
    if (crashed) fact("Last thing you chose in the menu:", s.last.action), fact("Crash report:", s.last.file);
    y += 0.010f;
    y = para(c, T(s, kTroubleText[2]), x, y, wide, look::kBody, kText) + 0.018f;
    y = para(c, T(s, kTroubleText[3]), x, y, wide, look::kBody, kText2);
    if (y > 0.606f) countCut(c);
    int fire = eitherOr(c, s, in, T(s, "How do you want to start?"), T(s, "As usual"), T(s, "Without mods this time"), T(s, "The game does not start yet: the first page of VINC\xC3\x98 comes next."));
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "As usual")}});
    if (in.esc) fire = USUAL;
    if (fire < 0) return NONE;
    s.last.asks = false, s.withoutMods = fire == WITHOUT;
    turnTo(s, nextQuestion(s));
    return fire == WITHOUT ? WITHOUT_MODS : NONE;
}

}  // namespace vhlaunchui
