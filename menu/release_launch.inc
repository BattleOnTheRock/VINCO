// Release test, part "Launch screen" (2026-12-24, word launch): the launch screen's pages (menu/launch_ui.h, in the
// refined look of menu/launch_look.h) drawn over the game by the real overlay, each with a picture. The screen itself
// only shows before the game is up, where no test can run; here its pages are drawn with the mods that are really in
// the scripts folder and in the language that is set, so the pictures show what a player sees. It also says what the
// drawing layer offers (shapes, the blend of two colours), the window's size and proportions and how the pages fit into
// it, and how long a frame of each page takes to hand over. A page on its way in is drawn frame by frame, with pictures
// of its beginning and its end. Nothing is clicked, nothing is saved, no file is written, and no key is kept from the game.
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
namespace vhrt {
struct {
    vhlaunchui::State s;
    std::map<std::string, std::string> dict;
    vhlaunchui::Canvas canvas{};
    double worstUs = 0, sumUs = 0;
    int frames = 0;
    std::string slowest;
} g_launchRun;

// One frame of a page, drawn into the script's own frame. Returns the microseconds it took to hand over.
double launchFrame(int page, float t) {
    auto& r = g_launchRun;
    r.s.page = page, r.s.t = t, r.s.wide = vhlaunch::windowWide();
    vhgs::g_pageOverAt = GetTickCount64();  // it covers everything: no display, no mark on it
    const auto from = std::chrono::steady_clock::now();
    vhlaunchui::frame(r.canvas, r.s, vhlaunchui::Input{});
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count();
    r.sumUs += us, ++r.frames;
    return us;
}
void launchPage(const char* name, int page, std::function<void(vhlaunchui::State&)> set = nullptr) {
    add(std::string("launch screen: ") + name, 15000, [name = std::string(name), page, set](ULONGLONG t) {
        auto& r = g_launchRun;
        static double worst = 0;
        if (t == 0) {
            worst = 0;
            r.s.motion = false, r.s.sel = page == vhlaunchui::PROFILE ? std::clamp(r.s.profile, 0, 3) : 0;
            r.s.setupDone = false, r.s.saved = false, r.s.coverTitle = nullptr, r.s.coverLine = nullptr, r.s.coverKey = nullptr, r.s.coverWaits = false;
            if (set) set(r.s);
        }
        const double us = launchFrame(page, static_cast<float>(t) / 1000.f);
        worst = std::max(worst, us);
        if (us > r.worstUs) r.worstUs = us, r.slowest = name;
        if (t < 500) return false;  // it stands for half a second first
        if (!g_phase) g_phase = 1;
        if (!snap("launch-screen-" + name, t - 500, g_phase)) return false;
        result(LOOK, "Launch screen: " + name, fmt("drawn for %.1f s, a frame took at most %.0f us to hand over; the picture shows it", static_cast<double>(t) / 1000.0, worst));
        return true;
    });
}

void addLaunchLook() {
    once("launch screen: what it is drawn with", [] {
        auto& r = g_launchRun;
        r = {};
        r.canvas = vhlaunchui::Canvas{vhlaunch::cRect, vinco::has(&VincoHook::polygon) ? vhlaunch::cPoly : nullptr, vhlaunch::cText, vhlaunch::cImage, false, nullptr, vhlaunch::blendFn()};
        r.s.lang = std::clamp(vhlang::current().load(), 0, 2);
        const size_t texts = r.s.lang ? vhlang::loadFile(vhlaunch::besideMenu(L"lang") / (std::string(vhlang::kCode[r.s.lang]) + ".txt"), r.dict) : 0;
        r.s.dict = &r.dict;
        r.s.version = std::string(vhcompat::kVersion).substr(0, std::string(vhcompat::kVersion).rfind('.'));
        r.s.mods = vhlaunch::findMods();
        r.s.profile = 2;
        for (auto& m : r.s.mods) m.on = vhlaunchui::inProfile(2, m.id);
        r.s.tour = vhlaunchui::nextTour(r.s, 0, 1);
        RECT box{};
        const HWND w = GetForegroundWindow();
        const bool front = w && gameInFront() && GetClientRect(w, &box);
        const float wide = vhlaunch::windowWide();
        const vhlaunchui::Fit fit = vhlaunchui::fitFor(wide);
        result(r.canvas.poly ? PASS : LOOK, "Launch screen: the drawing layer",
               fmt("shapes %s, blend of two colours %s (without it: bands), language %s with %zu texts, %zu mods found", r.canvas.poly ? "yes" : "NO", r.canvas.blend ? "yes" : "no",
                   vhlang::kName[r.s.lang], texts, r.s.mods.size()));
        result(front ? PASS : SKIP, "Launch screen: the window",
               front ? fmt("%ld x %ld, %.3f to 1: the pages are %s, they fill %.0f %% of its width and %.0f %% of its height", box.right, box.bottom, static_cast<double>(wide),
                           vhlaunchui::fitsAsIs(wide) ? "drawn as they are" : "fitted into its middle", static_cast<double>(fit.kx) * 100.0, static_cast<double>(fit.ky) * 100.0)
                     : "the game is not in front");
    });
    using namespace vhlaunchui;
    launchPage("language", LANG, [](State& s) { s.sel = std::clamp(s.lang, 0, 2); });
    launchPage("home-first-start", HOME);
    launchPage("home-set-up", HOME, [](State& s) { s.setupDone = true, s.saved = true; });
    launchPage("welcome", WELCOME);
    launchPage("interface-choice", SEE);
    launchPage("interface-places", PLACE, [](State& s) { s.hudPick = vhlayout::COMPASS; });
    launchPage("profile", PROFILE);
    launchPage("mods", MODS, [](State& s) { s.sel = 2, s.modPage = 0; });
    launchPage("tour", TOUR, [](State& s) { s.tour = nextTour(s, 0, 1); });
    launchPage("settings", SETTINGS, [](State& s) { s.sel = 2; });
    launchPage("summary", SUMMARY);
    launchPage("loading", COVER, [](State& s) { s.coverLine = "Waiting for the game's start", s.coverKey = "Backspace"; });
    launchPage("calm", HOME, [](State& s) { s.calm = true; });
    once("launch screen: back from the calm one", [] { g_launchRun.s.calm = false; });
    // A page on its way in: welcome, then the profile arrives. Every frame is counted; it has to stand after a fifth of a second.
    add("launch screen: a page arrives", 6000, [](ULONGLONG t) {
        auto& r = g_launchRun;
        static int moved = 0, stood = 0;
        static ULONGLONG turned = 0;
        if (t == 0) moved = stood = 0, turned = 0, r.s.motion = true, r.s.shown = -1;
        const float now = static_cast<float>(t) / 1000.f;
        if (t < 700) return launchFrame(WELCOME, now), false;
        if (!turned) turned = t;
        launchFrame(PROFILE, now);
        (moving(r.s) ? moved : stood)++;
        if (t - turned < 900) return false;
        const bool over = !moving(r.s);
        r.s.motion = false;
        result(over && r.s.comes == 1 && moved >= 1 ? PASS : FAIL, "Launch screen: a page arrives",
               fmt("%d frames on its way from the %s, then it stood (%d frames); the way takes %.0f ms", moved, r.s.comes > 0 ? "right" : r.s.comes < 0 ? "left" : "bottom", stood,
                   static_cast<double>(look::kTurn) * 1000.0));
        return true;
    });
    once("launch screen: what a frame costs", [] {
        const auto& r = g_launchRun;
        const double mean = r.frames ? r.sumUs / r.frames : 0;
        result(r.frames > 100 && mean < 2000 ? PASS : LOOK, "Launch screen: what a frame costs",
               fmt("%d frames, %.0f us each to hand over on average, the slowest %.0f us (%s); the screen itself draws 30 frames a second", r.frames, mean, r.worstUs, r.slowest.c_str()));
    });
}
}  // namespace vhrt
