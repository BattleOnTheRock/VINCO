// The question about the test reports on the launch screen, and an example of what is sent and the details. Pulled in by launch_ui.h, whose parts it uses.
// Nothing is chosen beforehand: the focus stands nowhere until a key or the pointer puts it somewhere, so Enter alone says nothing. "Yes"
// and "No" look the same and are of one size. Esc, or anything that takes the page away, is no answer.
// The texts below are what a yes agrees to, and SETTINGS > System > Test reports shows the same ones (test_reports_page.inc). Changed what
// they say about what is sent, to whom or for how long? Then raise kText in test_reports.h.
#pragma once

namespace vhlaunchui {

inline constexpr const char* kReportsTitle = "Will you help us make VINC\xC3\x98 better?";
inline constexpr const char* kReportsText[] = {
    "VINC\xC3\x98 is free, and we need to know where it gets stuck. When something goes wrong for you, this is the best and fastest way to get it to us for a fix.",
    "If you agree, the menu sends a small report at the next start of the game, and only when a fault happened. It is made of fixed codes and is not a log.",
    "In it: what kind of fault it was and where in the program, your last 30 steps in the menu and the game as codes, how things stood in rough steps (in a car, rain, frames per second), the versions, which of our mods were on, and how many others.",
    "Never in it: logs, names, folder paths, places on the map, the date or the time, your hardware, anything you typed, the names of other people's mods, or an identifier of you or your PC.",
    "Reports only go during the first 7 days after a release, then this locks itself. Your yes also covers later versions, as long as this text stays the same.",
    "Our server runs with Cloudflare, possibly outside the EU. It necessarily sees your IP address while it receives a report, but does not store it. You can switch this off at any time: SETTINGS > System > Test reports.",
};
// Who to write to. The only mail address in the source, given by the author for this.
inline constexpr const char* kContact = "info.vinco@gmx.de";
inline constexpr const char* kReportsMore[] = {
    "Who gets it: the people who make VINC\xC3\x98, nobody else. Cloudflare runs the server for us, possibly outside the EU. We use the reports only to find faults and to make VINC\xC3\x98 better.",
    "The server adds up what arrives: how often a fault came, and with which steps. For each fault it also keeps up to 20 examples, without sender and time. Nothing says whose it is, so nobody can look up or delete a single report, not even for you. 180 days after the release all numbers of a version are deleted.",
    "The steps are words like \"menu-open\", \"enter-car\" or \"mod-on:taxi\". For a row of the menu a number stands there, made from the text of the row. When a row shows a name of yours or belongs to somebody else's mod, only \"row-own\" stands there.",
    "Each report has a number made by chance, only for this one report, so that it is not counted twice. The server forgets it after 48 hours. At most 500 reports are taken in a day; what does not fit goes by itself on a later one.",
    "It is up to you. Without the reports the menu does exactly the same, and you can still tell us about a fault by hand. A version with open tests asks for this, a finished one never does.",
    "SETTINGS > System > Test reports shows you word for word what would be sent and what was sent.",
};
inline constexpr float kReportsQuiet = 0.6f;  // seconds in which the key or click that brought the page answers nothing

inline Action pageReports(const Canvas& c, State& s, const Input& given) {
    Input in = given;
    if (s.motion && s.t - s.turnedAt < kReportsQuiet) in.click = in.enter = in.space = false;
    enum { YES, NO, NEVER, SAMPLE, DETAILS };
    if (in.left || in.right) s.sel = s.sel < 0 ? (in.left ? YES : NO) : s.sel < NEVER ? s.sel ^ 1 : std::clamp(s.sel + (in.right ? 1 : -1), int{NEVER}, int{DETAILS});
    if (in.down) s.sel = s.sel < 0 ? YES : s.sel < NEVER ? s.sel + 2 : s.sel;
    if (in.up) s.sel = s.sel < 0 ? YES : s.sel < NEVER ? s.sel : std::min(s.sel - 2, int{NO});
    label(c, T(s, kReportsTitle), 0.5f, 0.136f, look::kH1, kText, 1, 0.84f);
    panel(c, kL, 0.186f, kR - kL, 0.500f);
    float y = 0.206f;
    for (const char* text : kReportsText) y = para(c, T(s, text), kL + 0.024f, y, kR - kL - 0.048f, look::kBody, text == kReportsText[0] ? kText : kText2) + 0.0150f;
    if (y > 0.692f) countCut(c);  // a translation that is too long for the card: the test sees it
    const char *const yes = T(s, "Yes, send reports"), *const no = T(s, "No"), *const never = T(s, "Don't ask again"), *const sample = T(s, "See an example"), *const more = T(s, "Details");
    const float h = 0.062f, w = std::max(buttonWidth(yes, h, 0.23f), buttonWidth(no, h, 0.23f)), gap = 0.020f;
    int fire = in.enter || in.space ? s.sel : -1;
    if (button(c, in, 0.5f - gap / 2 - w, 0.712f, w, h, yes, SECONDARY, s.sel == YES)) fire = YES;
    if (button(c, in, 0.5f + gap / 2, 0.712f, w, h, no, SECONDARY, s.sel == NO)) fire = NO;
    const float sh = 0.048f, nw = buttonWidth(never, sh, 0.15f), ew = buttonWidth(sample, sh, 0.15f), mw = buttonWidth(more, sh, 0.10f), left = 0.5f - (nw + ew + mw + 2 * gap) / 2;
    if (button(c, in, left, 0.800f, nw, sh, never, SECONDARY, s.sel == NEVER)) fire = NEVER;
    if (button(c, in, left + nw + gap, 0.800f, ew, sh, sample, GHOST, s.sel == SAMPLE)) fire = SAMPLE;
    if (button(c, in, left + nw + ew + 2 * gap, 0.800f, mw, sh, more, GHOST, s.sel == DETAILS)) fire = DETAILS;
    label(c, T(s, "No: we ask again at the next start. Don't ask again: we never do."), 0.5f, 0.880f, look::kCaption, kText2, 1, 0.84f);
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x92 \xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Close without an answer")}});
    if (fire == SAMPLE || fire == DETAILS) return turnTo(s, fire == SAMPLE ? REPORT_SAMPLE : REPORT_DETAILS), NONE;
    if (fire < 0) return in.esc ? turnTo(s, HOME), NONE : NONE;
    turnTo(s, HOME);
    return fire == YES ? REPORTS_YES : fire == NO ? REPORTS_NO : REPORTS_NEVER;
}

inline void reportsBack(const Canvas& c, State& s, const Input& in) {  // from the example and the details to the question
    const char* const back = T(s, "Back");
    const float w = buttonWidth(back, vhslate::kButton, 0.20f);
    const bool go = button(c, in, 0.5f - w / 2, kActY, w, vhslate::kButton, back, SECONDARY, true);
    footer(c, {{"Enter", T(s, "Back")}, {"Esc", T(s, "Back")}});
    if (go || in.enter || in.esc || in.space) turnTo(s, REPORTS);
}

inline void pageReportSample(const Canvas& c, State& s, const Input& in) {
    // made up, in the form of fault_report.h
    static constexpr const char* kLines[] = {
        "\"menu\": \"1.0.1\", \"game\": \"1.0.2.1\", \"layer\": \"vodka\",", "\"kind\": \"script\", \"code\": \"nil\", \"at\": \"taxi/main:212\",",
        "\"native\": \"none\", \"thread\": \"menu\", \"stack\": [], \"count\": 3, \"played\": \"30-120\",",
        "\"state\": {\"on\": \"car\", \"mission\": \"no\", \"screen\": \"play\", \"day\": \"night\", \"weather\": \"rain\",",
        "          \"stars\": \"0\", \"fps\": \"30-60\", \"memory\": \"ok\", \"menu\": \"open\"},", "\"mods\": [\"pet\", \"taxi\"], \"foreign\": \"1-3\",", "\"trail\": [",
        "  [\"mods-loaded\", \"long\"],", "  [\"enter-car\", \"5m\"],", "  [\"menu-open\", \"30s\"],", "  [\"page:mods-built-in\", \"30s\"],", "  [\"mod-row:taxi\", \"5s\"],", "  [\"row:1f3a90bc\", \"5s\"]", "]",
    };
    head(c, T(s, "An example of a report"), T(s, "Made up, but in the form in which it is sent. \"5s\" means: at most 5 seconds before the fault."));
    panel(c, kL, 0.236f, kR - kL, 0.520f);
    float y = 0.252f;
    for (const char* line : kLines) label(c, line, kL + 0.024f, y + 0.014f, look::kSmall, kText2, 0, kR - kL - 0.048f), y += 0.0325f;
    reportsBack(c, s, in);
}

inline void pageReportDetails(const Canvas& c, State& s, const Input& in) {
    head(c, T(s, "Test reports: the details"), nullptr);
    panel(c, kL, 0.206f, kR - kL, 0.560f);
    float y = 0.226f;
    for (const char* text : kReportsMore) y = para(c, T(s, text), kL + 0.024f, y, kR - kL - 0.048f, look::kBody, kText2) + 0.0115f;
    label(c, (std::string(T(s, "Contact")) + ": " + kContact).c_str(), kL + 0.024f, y + 0.016f, look::kBody, kText);
    if (y + 0.036f > 0.766f) countCut(c);
    reportsBack(c, s, in);
}

}  // namespace vhlaunchui
