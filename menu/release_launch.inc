// Release test, part "Launch screen" (2026-12-24, word launch): the launch screen's pages (menu/launch_ui.h, in the
// refined look of menu/launch_look.h) drawn over the game by the real overlay, each with a picture. The screen itself
// only shows before the game is up, where no test can run; here its pages are drawn with the mods that are really in
// the scripts folder and in the language that is set, so the pictures show what a player sees. It also says what the
// drawing layer offers (shapes, the blend of two colours), the window's size and proportions and how the pages fit into
// it, and how long a frame of each page takes to hand over. A page on its way in is drawn frame by frame, with pictures
// of its beginning and its end. Nothing is clicked, nothing is saved, and no key is kept from the game. One file is written for some
// seconds: lang/qaa.txt, the language "Release test" (launchEnd() and launchRecover() take it away however the run ends).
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
            r.s.motion = false, r.s.sel = page == vhlaunchui::PROFILE ? std::clamp(r.s.profile, 0, vhlaunchui::kProfileCount - 1) : 0;
            r.s.win = {}, r.s.news = r.s.newVersion = false;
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

// The language file of the test, lang/qaa.txt. Until 2026-12-26 only its own step took it away: after a stop in those seconds, or when
// the game ended in them, "Release test" stayed in the list of languages for good.
bool g_tongueFile = false;
std::filesystem::path tongueFile() { return vhlaunch::besideMenu(L"lang") / L"qaa.txt"; }
void launchEnd() {  // however the run ends (finish() calls it)
    if (!std::exchange(g_tongueFile, false)) return;
    std::error_code ec;
    std::filesystem::remove(tongueFile(), ec);
}
void launchRecover() {  // the game ended during the last test: once, at the first tick; only a file that says it is the test's
    static bool looked = false;
    if (std::exchange(looked, true)) return;
    std::error_code ec;
    if (!std::filesystem::exists(tongueFile(), ec)) return;
    std::ifstream in(tongueFile(), std::ios::binary);
    std::string first;
    if (!std::getline(in, first) || first.rfind("# language: Release test", 0) != 0) return;
    in.close();
    std::filesystem::remove(tongueFile(), ec);
    line(std::string("languages: the last test did not end by itself, its file lang/qaa.txt is ") + (ec ? "still there: it cannot be removed" : "gone"));
}
void addLaunchLook() {
    once("launch screen: what it is drawn with", [] {
        auto& r = g_launchRun;
        r = {};
        r.canvas = vhlaunchui::Canvas{vhlaunch::cRect, vinco::has(&VincoHook::polygon) ? vhlaunch::cPoly : nullptr, vhlaunch::cText, vhlaunch::cImage, false, nullptr, vhlaunch::blendFn()};
        r.s.lang = vhlang::current().load(), r.s.tongues = vhtongues::choicesNow();
        const size_t texts = vhlang::loadWords(dataFolder(), r.s.lang, r.dict);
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
                   vhlang::nameOf(r.s.lang).c_str(), texts, r.s.mods.size()));
        result(front ? PASS : SKIP, "Launch screen: the window",
               front ? fmt("%ld x %ld, %.3f to 1: the pages are %s, they fill %.0f %% of its width and %.0f %% of its height", box.right, box.bottom, static_cast<double>(wide),
                           vhlaunchui::fitsAsIs(wide) ? "drawn as they are" : "fitted into its middle", static_cast<double>(fit.kx) * 100.0, static_cast<double>(fit.ky) * 100.0)
                     : "the game is not in front");
    });
    // A language from a file, as a player makes one: put into the folder, found, translated, gone again. Its name is no code of any language.
    add("languages: a file in the folder lang", 30000, [](ULONGLONG t) {
        static std::filesystem::path file;
        static ULONGLONG found = 0, gone = 0;
        static bool wrong = false;
        const int lang = vhlang::fromCode("qaa");
        const auto offers = [] {
            const MenuRow* const row = pageRow(SETTINGS_P, "Language");
            return row && std::find(row->oneOf.texts.begin(), row->oneOf.texts.end(), "Release test") != row->oneOf.texts.end();
        };
        if (t == 0) {
            file = tongueFile(), found = gone = 0, g_tongueFile = true;
            if (wrong = !writeFileAtomic(file, "# language: Release test\n\\# days => # dn\xC3\xAD\nBack => Zp\xC4\x9Bt\n"); wrong) return result(FAIL, "Languages: a file is found", "it could not be written"), true;
        }
        vhtongues::g_lookNow = rehearsal() > 0;  // its clock runs faster than its ticks
        if (g_phase == 0 && offers()) {
            found = t, g_phase = 1;
            const vhlang::Words words = vhlang::wordsOf(dataFolder(), lang);
            result(words.table.size() == 2 && vhlang::nameOf(lang) == "Release test" ? PASS : FAIL, "Languages: a file is found", fmt("%.1f s after it was written, %zu of 2 texts", static_cast<double>(t) / 1000.0, words.table.size()));
            std::error_code ec;
            std::filesystem::remove(file, ec);
        }
        if (g_phase == 1 && !offers()) return result(PASS, "Languages: a file that goes", fmt("the language went after %.1f s", static_cast<double>(t - found) / 1000.0)), true;
        if (t < 28000) return false;
        std::error_code ec;
        std::filesystem::remove(file, ec);
        return result(FAIL, g_phase ? "Languages: a file that goes" : "Languages: a file is found", "not within 28 s"), true;
    });
    using namespace vhlaunchui;
    launchPage("language", LANG, [](State& s) { s.sel = tongueAt(s); });
    launchPage("home-first-start", HOME);
    launchPage("home-set-up", HOME, [](State& s) { s.setupDone = true, s.saved = true; });
    launchPage("welcome", WELCOME);
    launchPage("interface-choice", SEE);
    launchPage("news", HOME, [](State& s) { s.setupDone = s.newVersion = true, openNews(s, false), s.win.unfolded = 0; });
    launchPage("roadmap", HOME, [](State& s) { s.setupDone = true, openNews(s, false), s.win.tab = 1; });
    launchPage("interface-designs", DESIGNS, [](State& s) { s.sel = 5, designForAll(s, 5); });
    launchPage("interface-places", PLACE, [](State& s) { s.hudPick = vhlayout::COMPASS; });
    launchPage("profile", PROFILE);
    launchPage("life", LIFE);
    launchPage("mods", MODS, [](State& s) { s.sel = 2, s.modPage = 0; });
    launchPage("tour", TOUR, [](State& s) { s.tour = nextTour(s, 0, 1); });
    launchPage("keys-question", KEYS_ASK, [](State& s) { s.sel = 1; });
    launchPage("keys-keyboard", KEYS_BOARD, [](State& s) { vhlaunch::readKeys(s, false), s.sel = s.keys.board; });
    launchPage("keys-game", KEYS, [](State& s) { s.keys.tab = KeyPage::OF_GAME, s.keys.func = -1; });  // with the keys as the layer's file has them; nothing is written
    launchPage("keys-menu", KEYS, [](State& s) { s.keys.tab = KeyPage::OF_MENU, s.keys.open = {"t:ME / Vitals"}, s.keys.func = -1, s.keys.top = 0; });
    launchPage("keys-mods", KEYS, [](State& s) {  // the first mod that is on, opened
        keysNow(s), s.keys.tab = KeyPage::OF_MODS, s.keys.func = -1, s.keys.top = 0;
        for (const auto& f : s.keys.model.all) if (f.on && !f.mod.empty()) { s.keys.open = {keyGroup(f)}; break; }
    });
    launchPage("keys-search", KEYS, [](State& s) { s.keys.query = "horn", s.keys.func = -1, s.keys.top = 0; });
    launchPage("settings", SETTINGS, [](State& s) { s.sel = 2; });
    launchPage("saves", SAVES);
    launchPage("summary", SUMMARY);
    launchPage("loading", COVER, [](State& s) { s.coverLine = "Waiting for the game's start", s.coverKey = "Backspace"; });
    launchPage("last-start", TROUBLE, [](State& s) { s.sel = -1, s.last = {vhlastrun::CRASHED_EARLY, true, "Built-in > Taxi", "VINCO\\logs\\VINCO_crash_2026-12-31_14-03-11.log"}; });  // made up; no answer is given
    launchPage("files", FILES, [](State& s) { s.files = {}; });  // the question, the bar and a made-up result: nothing is read here
    launchPage("files-running", FILES, [](State& s) { s.files.phase = vhfilecheck::View::RUN, s.files.part = 0.42f, s.files.at = 951, s.files.of = 2287, s.files.file = "VINCO/thumbs/vehicle_12.webp"; });
    launchPage("files-changed", FILES, [](State& s) {
        s.files.phase = vhfilecheck::View::DONE, s.files.result = {}, s.files.result.end = vhfilecheck::WHOLE, s.files.result.proof = vhfilecheck::SIGNED;
        vhfilecheck::add(s.files.result, vhfilecheck::PROGRAM, "VINCO/VINCO.asi"), vhfilecheck::add(s.files.result, vhfilecheck::MOD, "scripts/taxi/main.lua");
    });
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
    // SETTINGS > Menu > Keys > All keys on a picture: opened by its row, looked at, closed again. No key is changed and no file is written.
    add("keys on a picture", 20000, [](ULONGLONG t) {
        static std::string before;
        const auto file = [] { std::string text; vhkeyfiles::textOf(menuFile(L"VINCO_Keys.ini"), text); return text; };
        if (t == 0) {
            before = file();
            setMenuOpen(true), rebuildKeysPage();
            const MenuRow* const row = pageRow(KEYS_P, "All keys on a picture");
            if (row && row->button.run) { const auto run = row->button.run; run(); }
            if (!vhkeyscreen::isOpen()) return result(FAIL, "Keys on a picture: open", row ? "the row is there, but nothing opened" : "the row is not there"), setMenuOpen(false), true;
            vhkeyscreen::g_screen->s.page = vhlaunchui::KEYS, vhkeyscreen::g_screen->s.keys.tab = vhlaunchui::KeyPage::OF_MENU;
        }
        if (t < 700) return false;
        if (!g_phase) {
            const auto& m = vhkeyscreen::g_screen->s.keys.model;
            int of[4] = {}, locked = 0;
            for (const auto& f : m.all) ++of[f.from], locked += f.from == vhkeyset::GAME && f.locked;
            result(of[vhkeyset::MENU] && of[vhkeyset::MOD] ? PASS : FAIL, "Keys on a picture: open",
                   fmt("%d of the menu, %d of the game (%s, %d only shown), %d of mods, %d row keys, keyboard %s", of[vhkeyset::MENU], of[vhkeyset::GAME], m.layerName.empty() ? "no key file" : m.layerName.c_str(), locked,
                       of[vhkeyset::MOD], of[vhkeyset::ROW], vhboard::boardNames[vhkeyscreen::g_screen->s.keys.board].name));
            g_phase = 1;
        }
        if (!snap("keys-on-a-picture", t - 700, g_phase)) return false;
        setMenuOpen(false);
        result(!vhkeyscreen::isOpen() && file() == before ? PASS : FAIL, "Keys on a picture: closed", "gone with the menu, VINCO_Keys.ini as it was");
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
