// The page "Is every file as we made it?" of the launch screen: before the first page, once for a version and once for newer mods. It asks,
// shows how far the check is, and what came of it. The check itself runs on a thread of its own (files_check.inc); this page only draws
// what State::files holds. Nothing is chosen beforehand. Esc is No, Skip and "go on", and it never reaches the page behind this one: what
// is held down when this page goes counts for nothing until it was let go (NewsWindow::waits, launch_news.h).
// The words must not promise more than is true: files_check_view.h says what the check can prove and what not.
// Included by launch_ui.h behind launch_cheats.h, whose question it shares. Plain C++17, no Windows: tests/launchtest.cpp.
#pragma once

namespace vhlaunchui {

inline constexpr float kFilesStays = 2.2f;   // seconds the good result stands before the page goes by itself
inline constexpr int kFilesShown = 8;
inline constexpr const char* kFilesText[] = {
    "VINC\xC3\x98 can compare its files once with the list of this version: is everything there, and is each file as we made it?",
    "Why it matters: a mod menu runs inside the game with your rights. A manipulated version could read your files, steal logins or load malware.",
    "The check finds damaged, incomplete, swapped or added files, and mods that somebody changed. It cannot find a menu that was forged as a whole: that one could simply lie here. So download VINC\xC3\x98 only from our GitHub page, and compare the checksum of the zip file. How: docs/INSTALL.md.",
    "Nothing is sent and no network is used. Nothing is deleted or changed. You can stop it at any time.",
};
inline constexpr const char* kFilesKinds[] = {"Program file changed", "Does not belong here", "File changed", "Mod changed", "Is missing", "Cannot be read"};  // vhfilecheck::Kind

inline Action filesLeave(State& s, Action what) {
    s.files.asks = false;
    s.win.waits = true, s.win.since = s.t;  // as after the window "What's new": what is held down now counts for no page until it was let go (shareInput)
    turnTo(s, nextQuestion(s));
    return what;
}

// The two program files with their sums, to be read off and compared outside of the game.
inline void filesSums(const Canvas& c, const State& s, float x, float y, float wide) {
    const auto& r = s.files.result;
    if (r.hookSum.empty() && r.menuSum.empty()) return;
    label(c, T(s, "SHA-256, to compare with the release page on GitHub (also in the log):"), x, y, look::kCaption, kText2, 0, wide);
    const auto sum = [&](std::string file, const std::string& of) {
        if (of.empty()) return;
        file += "  " + of;
        label(c, file.c_str(), x, y += 0.025f, look::kCaption, kText2, 0, wide);
    };
    sum("VINCOHook.dll", r.hookSum), sum("VINCO.asi", r.menuSum);
}

inline Action filesAsk(const Canvas& c, State& s, const Input& in) {
    label(c, T(s, "Is every file as we made it?"), 0.5f, 0.136f, look::kH1, kText, 1, 0.84f);
    panel(c, kL, 0.186f, kR - kL, 0.430f);
    float y = 0.214f;
    for (const char* text : kFilesText) y = para(c, T(s, text), kL + 0.024f, y, kR - kL - 0.048f, look::kBody, text == kFilesText[0] ? kText : kText2) + 0.020f;
    if (y > 0.622f) countCut(c);
    int fire = eitherOr(c, s, in, T(s, "Compare the files now?"), T(s, "Yes, compare"), T(s, "No, not now"), T(s, "You are asked once for each version. Later: SETTINGS > System > Check the files again."));
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "No, not now")}});
    if (in.esc) fire = 1;
    if (fire == 1) return filesLeave(s, FILES_NO);
    if (fire != 0) return NONE;
    s.files.phase = vhfilecheck::View::RUN, s.files.part = 0.f, s.files.at = s.files.of = 0, s.files.file.clear(), s.sel = -1;
    return FILES_YES;
}

inline Action filesRun(const Canvas& c, State& s, const Input& in) {
    label(c, T(s, "The files are being compared"), 0.5f, 0.300f, look::kH1, kText, 1, 0.84f);
    const float x = 0.25f, w = 0.50f, y = 0.392f, h = 0.022f;
    well(c, x, y, w, h, h / 2);
    const float part = std::clamp(s.files.part, 0.f, 1.f);
    if (part > 0.f) rounded(c, x, y, std::max(h * kAspect, w * part), h, h / 2, kMint);
    const std::string count = s.files.of ? std::to_string(s.files.at) + " " + T(s, "of") + " " + std::to_string(s.files.of) : std::string(T(s, "Reading the list"));
    label(c, count.c_str(), 0.5f, y + 0.056f, look::kLead, kText, 1, w);
    if (!s.files.file.empty()) label(c, shortened(s.files.file, w, look::kSmall).c_str(), 0.5f, y + 0.096f, look::kSmall, kText2, 1);
    label(c, T(s, "Nothing is sent, nothing is changed."), 0.5f, y + 0.136f, look::kSmall, kText2, 1, w);
    const std::string skip = std::string(T(s, "Skip")) + " (Esc)";
    const float bh = 0.084f, bw = buttonWidth(skip.c_str(), bh, 0.30f);
    const bool stop = button(c, in, 0.5f - bw / 2, 0.640f, bw, bh, skip.c_str(), PRIMARY);
    footer(c, {{"Esc", T(s, "Skip")}});
    return stop || in.esc ? filesLeave(s, FILES_SKIP) : NONE;
}

inline const char* filesHead(const vhfilecheck::Result& r) {
    using namespace vhfilecheck;
    if (r.proof == NOT_OURS || r.end == NOTHING) return "The list of the files is not the one we made";
    if (r.count[PROGRAM]) return "A program file is not the one we made";  // also when the rest was not reached any more
    if (r.end == TOO_LONG) return "This takes too long here";
    if (r.end != WHOLE) return "The check did not come to its end";
    return "Not every file is as it came";
}
inline const char* filesAdvice(const vhfilecheck::Result& r) {
    using namespace vhfilecheck;
    if (serious(r)) return "Our advice: close the game, download VINC\xC3\x98 again from our GitHub page and copy it over this one. Your settings stay as they are.";
    if (r.end != WHOLE) return "That is no sign of a manipulated version. You can go on, and check again later: SETTINGS > System > Check the files again.";
    if (r.count[EXTRA]) return "Files that do not belong here were not put there by us. If you did not do it either, look at them before you play.";
    if (r.count[MISSING] || r.count[DATA]) return "A copy that was cut off, or a change by your own hand, is the usual reason. If something does not work, copy the whole download again.";
    if (r.count[MOD]) return "Did you change the mods yourself? Then all is well: that is allowed. If not, copy them again from our download.";
    return "Another program holds these files just now, a virus scanner for example. That is no sign of a manipulated version.";
}

inline Action filesDone(const Canvas& c, State& s, const Input& in) {
    using namespace vhfilecheck;
    const Result& r = s.files.result;
    const bool all = good(r), byItself = all && r.proof == SIGNED;
    if (all) {
        disc(c, 0.5f, 0.300f, 0.044f, shapecore::blend(kSurface, r.proof == SIGNED ? kMint : kAmber, 0.22f));
        tick(c, 0.5f, 0.300f, 0.050f, r.proof == SIGNED ? kMint : kAmber, 0.0060f);
        label(c, T(s, r.proof == SIGNED ? "All files are complete and unchanged. The list is signed by us." : "Complete and unchanged against the list that came with it."), 0.5f, 0.400f, look::kLead, kText, 1, 0.84f);
        if (r.proof != SIGNED) label(c, T(s, "This list is not signed, so it does not prove where the files come from."), 0.5f, 0.446f, look::kBody, kAmber, 1, 0.84f);
        const std::string count = std::to_string(r.at) + " " + T(s, "of") + " " + std::to_string(r.of);
        label(c, count.c_str(), 0.5f, 0.492f, look::kSmall, kText2, 1);
        panel(c, 0.20f, 0.560f, 0.60f, 0.116f);
        filesSums(c, s, 0.22f, 0.592f, 0.56f);
        const char* const go = T(s, "Continue");
        const float w = buttonWidth(go, vhslate::kButton, 0.20f);
        const bool on = button(c, in, 0.5f - w / 2, kActY, w, vhslate::kButton, go, PRIMARY, true) || in.enter || in.space || in.esc;
        footer(c, {{"Enter", go}, {"Esc", go}});
        const bool gone = byItself && s.files.doneAt >= 0.f && s.t - s.files.doneAt >= kFilesStays;
        return on || gone ? filesLeave(s, FILES_ON) : NONE;
    }
    label(c, T(s, filesHead(r)), 0.5f, 0.136f, look::kH1, serious(r) ? kRed : kText, 1, 0.84f);
    panel(c, kL, 0.186f, kR - kL, 0.500f);
    const float x = kL + 0.024f, wide = kR - kL - 0.048f, name = 0.200f;
    float y = para(c, T(s, filesAdvice(r)), x, 0.206f, wide, look::kBody, kText) + 0.012f;
    const int most = std::min(kFilesShown, static_cast<int>(r.found.size()));
    for (int i = 0; i < most; ++i, y += 0.0310f) {
        const Found& f = r.found[static_cast<size_t>(i)];
        label(c, T(s, kFilesKinds[f.kind]), x, y + 0.014f, look::kSmall, f.kind == PROGRAM ? kRed : kAmber, 0, name - 0.014f);
        label(c, shortened(f.path, wide - name, look::kSmall).c_str(), x + name, y + 0.014f, look::kSmall, kText2);
    }
    if (const int more = vhfilecheck::all(r) - most; more > 0) label(c, (std::string(T(s, "and more:")) + " " + std::to_string(more)).c_str(), x, y + 0.014f, look::kSmall, kText2), y += 0.0310f;
    if (y > 0.592f) countCut(c);
    filesSums(c, s, x, 0.612f, wide);
    int fire = eitherOr(c, s, in, T(s, "What now?"), T(s, "Go on"), T(s, "Show the folder"), T(s, "Nothing was deleted or changed. The result is in the log and in the Diagnostic centre of the menu."));
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Go on")}});
    if (in.esc) fire = 0;
    if (fire == 1) return FILES_FOLDER;  // the page stays
    return fire == 0 ? filesLeave(s, FILES_ON) : NONE;
}

inline Action pageFiles(const Canvas& c, State& s, const Input& given) {
    using vhfilecheck::View;
    Input in = given;
    // The key that brought the page, or the picture before, answers nothing. While the check runs, only the key that began it is waited for:
    // Skip counts at once.
    if (s.motion && s.t - s.turnedAt < kCheatsQuiet) in.click = in.enter = in.space = in.esc = false;
    if (s.motion && s.files.phase == View::DONE && s.files.doneAt >= 0.f && s.t - s.files.doneAt < kCheatsQuiet) in.click = in.enter = in.space = in.esc = false;
    return s.files.phase == View::RUN ? filesRun(c, s, in) : s.files.phase == View::DONE ? filesDone(c, s, in) : filesAsk(c, s, in);
}

}  // namespace vhlaunchui
