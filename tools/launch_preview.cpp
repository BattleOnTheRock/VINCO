// Renders one page of the launch screen (menu/launch_ui.h) without the game: prints what it draws (preview_records.h).
// tools/launch_preview.py turns that into a picture; tools/launch_sheets.py makes sheets of all pages. Usage:
//   launch_preview <page> <lang 0|1|2> <lang file or -> [key=value ...]
// page: lang, home, welcome, how, see, place, profile, life, mods, tour, keysask, keysboard, keys, settings, summary, cover, reports, sample, details
//       files      the check of our own files: files=0 the question, 1 the bar, 2 all well, 3 not signed, 4 a program file changed, 5 mods changed, 6 too long
//       escmenu, escsettings   the page over the game's pause menu (menu/esc_menu.h)
// keys: done=1     the setup was saved before (the home page then shows Start)
//       saved=1    ... and was saved just now          newver=1  a new version since the setup
//       fail=1     the save failed                     late=1    the mods could not be written any more
//       start=1    on the page life: from the beginning   ownlife=N  switches of the player's own in Better Life
//       profile=N  the chosen profile (default 2)      sel=N     where the keyboard's focus is
//       own=N      N more mods of the player's own, without a description (sum=1: with a summary in the manifest)
//       none=1     no mods at all                      modpage=N the list's page
//       tour=N     the tour's Nth page                 calm=1    the calm start screen
//       back=1     a background picture is there       mx=, my=  the pointer
//       look=, theme=, style=   the menu's settings
//       wide=2.37  the window's width over its height (default 1.78; launch_preview.py needs the same as its third word)
//       motion=1   pages glide in: from=PAGE is the page before, at=0.08 the seconds since it changed
//       held=1     the left button is down             noblend=1 a hook that cannot blend two colours
//       set=N      the interface: 0 Standard, 1 with help, 2 only the game's own, 3 everything (default 0)
//       flip=a,b   ... with these parts (keys of vhlayout::kParts) switched the other way
//       put=key:x:y,key:mid:y   displays put by hand (parts of the screen)      pick=key  the one the keys move
//       design=N   the design chosen for everything (vhwlook::kAll), and how the rest looks now: dial= nav= cross= talk= skin=
//       grab=key   the one the pointer holds (with held=1, mx=, my=; it is taken at its middle)
//       data=DIR   the interface of the player whose data folder this is (VINCO_Settings.ini, VINCO_Widgets.ini)
//       src=DIR    the project's folder: its mods' keys on the pages about the keys     layer=N  0 no key file, 1 VODKA, 2 Larp, 3 another one
//       board=N    the keyboard, as in vhboard::Board     func=NAME  the function that is chosen    slot=N  its key
//       tab=N      0 game, 1 menu, 2 mods    open=ID,ID  groups that are open (t:ME / Vitals, m:taxi/)    query=TEXT  searched for    given=1  only with a key
//       typing=1   the search field has the focus    sub=NAME  the control of the row func=
//       wait=1     it waits for a key    press=N  ... and this one is pressed    key=N  the function has this key from before
//       phase=N    the loading page: 1 to 5 as in vhesclogic::Cover, screen=N what the game shows, load=1 a saved game
//       games=1    the game's settings and pages can be reached    area=0|1  the game's side, ours
//       row=NAME   the row with the focus      trouble=1, asleep=1, done=1   what the line under the rows says
//       before=1   the look before the open one; of the open one: theme=0|1|2 dark, light, high contrast, size=1.3 the text, solid=0.7 the ground
// The number of texts that had to be cut to fit goes to stderr ("cuts N").
#include "../menu/esc_logic.h"
#include "../menu/lang.h"
#include "../menu/mod_signed.h"
#include "../menu/launch_files.h"
#include "../menu/launch_ui.h"
#include "../menu/theme.h"
#include "../tests/support/key_example.h"
#include "esc_sample.h"
#include "preview_records.h"

#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace vhlaunchui;

int main(int argc, char** argv) {
    const std::string page = argc > 1 ? argv[1] : "home";
    State s;
    s.lang = argc > 2 ? std::atoi(argv[2]) : 0;
    std::map<std::string, std::string> dict;
    if (argc > 3 && std::string(argv[3]) != "-") vhlang::loadFile(argv[3], dict);
    std::map<std::string, std::string> opt;
    for (int i = 4; i < argc; ++i) {
        const std::string a = argv[i];
        const auto eq = a.find('=');
        if (eq == std::string::npos) opt[a] = "1";
        else opt[a.substr(0, eq)] = a.substr(eq + 1);
    }
    const auto num = [&](const char* key, int fallback) {
        const auto it = opt.find(key);
        return it == opt.end() ? fallback : std::atoi(it->second.c_str());
    };
    s.dict = &dict;
    s.version = "1.0";
    s.t = 0.7f;
    // the shipped mods, as the game's folder has them (names from their manifests)
    // the shipped mods by a name made from their folder ("better-life": "Better life"): the list grows, a table of names here would not
    if (!num("none", 0)) {
        for (const auto& m : kModTexts) {
            std::string name = m.id;
            for (char& ch : name)
                if (ch == '-') ch = ' ';
            name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
            s.mods.push_back({m.id, name == "Better life" ? "Better Life" : name, false, ""});
        }
    }
    s.profile = num("profile", 2);
    s.life.start = num("start", 0) != 0, s.life.own = num("ownlife", 0);
    applyProfile(s);
    if (!num("none", 0)) {
        for (int k = 1; k <= num("own", 0); ++k)
            s.mods.push_back({"own-" + std::to_string(k), "Own mod " + std::to_string(k), k % 3 == 0,
                              num("sum", 0) ? "A stand-in summary line from this mod's manifest." : ""});
    }
    s.setupDone = num("done", 0) != 0;
    s.saved = num("saved", 0) != 0, s.newVersion = num("newver", 0) != 0;
    s.saveFailed = num("fail", 0) != 0, s.modsLate = num("late", 0) != 0;
    s.calm = num("calm", 0) != 0;
    s.withoutMods = num("without", 0) != 0, s.locked = num("locked", 0) != 0;
    if (page == "news") s.page = HOME, s.setupDone = true, openNews(s, false), s.win.tab = num("tab", 0), s.win.unfolded = num("open", -1), s.win.sel = num("sel", 0), s.win.top = num("top", 0);
    s.last.how = num("last", page == "trouble" ? vhlastrun::CRASHED_EARLY : vhlastrun::FINE);  // last_run.h
    if (s.last.how == vhlastrun::CRASHED_EARLY) s.last.action = "Built-in > Taxi", s.last.file = "VINCO\\logs\\VINCO_crash_2026-12-31_14-03-11.log";
    s.look = num("look", 1), s.theme = num("theme", 0), s.style = num("style", 0);
    const char* ids[] = {"lang", "home", "welcome", "how", "see", "place", "profile", "life", "mods", "tour", "keysask", "keysboard", "keys", "settings", "saves", "summary", "cover", "reports", "sample", "details", "cheats", "trouble", "designs", "files"};
    const int kIds = 24;
    for (int i = 0; i < kIds; ++i)
        if (page == ids[i]) s.page = i;
    if (const int kind = num("files", 0); page == "files" && kind > 0) {
        namespace fc = vhfilecheck;
        fc::Result& r = s.files.result;
        s.files.phase = kind == 1 ? fc::View::RUN : fc::View::DONE, s.files.part = 0.42f, s.files.at = 951, s.files.of = 2287, s.files.file = "VINCO/thumbs/vehicle_12.webp";
        r.end = kind == 6 ? fc::TOO_LONG : fc::WHOLE, r.proof = kind == 3 ? fc::UNSIGNED : fc::SIGNED, r.at = kind == 6 ? 951 : 2287, r.of = 2287;
        r.hookSum = vhmods::signedlist::sha256Hex("an example, no file of ours"), r.menuSum = vhmods::signedlist::sha256Hex("another example");
        if (kind == 4) fc::add(r, fc::PROGRAM, "VINCO/VINCO.asi"), fc::add(r, fc::EXTRA, "VINCO/version.dll");
        if (kind == 4) for (int i = 1; i < 12; ++i) fc::add(r, fc::MISSING, "VINCO/thumbs/vehicle_" + std::to_string(i) + ".webp");
        if (kind == 5) fc::add(r, fc::MOD, "scripts/taxi/main.lua"), fc::add(r, fc::MOD, "scripts/pet/parts/walk.lua");
        fc::sort(r);
    }
    {  // the interface
        const auto words = [](const std::string& list) {
            std::vector<std::string> out;
            for (size_t at = 0; at < list.size();) {
                const size_t stop = std::min(list.find(',', at), list.size());
                if (stop > at) out.push_back(list.substr(at, stop - at));
                at = stop + 1;
            }
            return out;
        };
        const auto widgetOf = [](const std::string& key) {
            const int part = vhlayout::partOf(key.c_str());
            return part < 0 ? -1 : vhlayout::kParts[part].widget;
        };
        if (opt.count("data")) vhlaunchfiles::beginInterface(s, opt["data"], {});  // as the player of this folder sees them
        if (opt.count("set") || !s.hudNow.there) s.hud.choice = vhlayout::choiceOf(num("set", 0));
        for (const auto& key : words(opt["flip"])) {
            const int part = vhlayout::partOf(key.c_str());
            if (part >= 0) s.hud.choice[static_cast<size_t>(part)] = !s.hud.choice[static_cast<size_t>(part)];
        }
        for (const auto& one : words(opt["put"])) {
            const size_t a = one.find(':'), b = one.rfind(':');
            const int w = a == std::string::npos || a == b ? -1 : widgetOf(one.substr(0, a));
            if (w < 0) continue;
            vhlayout::Spot spot;
            spot.mid = one.substr(a + 1, b - a - 1) == "mid";
            spot.x = static_cast<float>(std::atof(one.substr(a + 1, b - a - 1).c_str())), spot.y = static_cast<float>(std::atof(one.substr(b + 1).c_str()));
            s.hud.spots[static_cast<size_t>(w)] = spot, s.hud.moved[static_cast<size_t>(w)] = true;
        }
        s.hud.known = s.hudNow.there || !opt["put"].empty();
        s.design.all = num("design", -1), s.designNow.one = {num("dial", 0), num("nav", 0), num("cross", 1), num("talk", 0), num("skin", 0)}, designSettle(s);
        s.hudPick = widgetOf(opt["pick"]);
        s.hudGrab = widgetOf(opt["grab"]);
        if (s.hudGrab >= 0) {
            const vhlayout::Sizes size = vhlayout::sizes();
            s.hudGrabX = size[static_cast<size_t>(s.hudGrab)].w / 2, s.hudGrabY = size[static_cast<size_t>(s.hudGrab)].h / 2;
            s.hudBefore = hudSpots(s)[static_cast<size_t>(s.hudGrab)];
            s.hudPick = s.hudGrab;
        }
        if (s.page >= PROFILE) hudMods(s);
    }
    if (s.page == KEYS_ASK || s.page == KEYS_BOARD || s.page == KEYS || s.page == SUMMARY) {
        using namespace vhkeyset;
        s.keys.model = vtest::exampleKeys(opt["src"], num("layer", VODKA));
        s.keys.board = s.keys.windows = num("board", s.lang == DE ? vhboard::DE : s.lang == ES ? vhboard::ES : vhboard::UK);
        keysNow(s);
        std::vector<vhboard::Cap> caps = vhboard::capsOf(s.keys.board);
        const auto mouse = vhboard::mouseParts();
        caps.insert(caps.end(), mouse.begin(), mouse.end());
        s.keys.tab = num("tab", KeyPage::OF_GAME), s.keys.query = opt["query"], s.keys.given = num("given", 0) != 0;
        for (const std::string_view id : textcore::cells(opt["open"], ',')) if (!id.empty()) s.keys.open.emplace(id);
        if (num("typing", 0)) s.keys.phase = KeyPage::TYPING, s.keys.zone = 3;
        for (int i = 0; i < static_cast<int>(s.keys.model.all.size()); ++i) {
            Func& f = s.keys.model.all[static_cast<size_t>(i)];
            if (!f.on || f.name != opt["func"] || (opt.count("sub") && f.sub != opt["sub"])) continue;
            s.keys.func = i, s.keys.tab = keyTab(f), s.keys.open.insert(keyGroup(f));
            const auto& lines = keyLines(s);
            for (int l = 0; l < static_cast<int>(lines.size()); ++l) if (lines[static_cast<size_t>(l)].kind == KeyPage::Line::FUNC && lines[static_cast<size_t>(l)].func == i) s.keys.top = std::max(0, l - 6);
            if (num("key", 0)) f.keys = {num("key", 0)};
            if (num("wait", 0)) keyWait(s, i, num("slot", 0));
            if (num("press", 0)) keyTake(s, num("press", 0), caps);
            break;
        }
    }
    s.sel = num("sel", s.page == KEYS_BOARD ? s.keys.board : s.page == PROFILE ? std::max(0, s.profile) : s.page == REPORTS ? -1 : 0);
    s.modPage = num("modpage", 0);
    if (s.page == TOUR) {
        s.tour = nextTour(s, 0, 1);
        for (int k = 1; k < num("tour", 1) && s.tour >= 0; ++k) {
            const int next = nextTour(s, s.tour + 1, 1);
            if (next >= 0) s.tour = next;
        }
    }
    int cuts = 0;
    Canvas c{preview::rect, preview::shape, preview::text, preview::picture, num("back", 0) != 0, &cuts, num("noblend", 0) ? nullptr : preview::blend};
    Input in;
    in.mouse = opt.count("mx") && opt.count("my");
    if (in.mouse) in.mx = static_cast<float>(std::atof(opt["mx"].c_str())), in.my = static_cast<float>(std::atof(opt["my"].c_str()));
    in.held = num("held", 0) != 0;
    if (opt.count("wide")) s.wide = static_cast<float>(std::atof(opt["wide"].c_str()));
    if (num("motion", 0)) {  // as if the page had been another one AT seconds ago
        s.motion = true;
        s.shown = opt.count("from") ? HOME : -1, s.shownTour = -1;
        for (int i = 0; i < kIds; ++i)
            if (opt.count("from") && opt["from"] == ids[i]) s.shown = i;
        s.t = 0.f;
        arrival(s);  // notes the change, at t 0
        s.t = static_cast<float>(std::atof(opt.count("at") ? opt["at"].c_str() : "0.08"));
    }
    if (page.rfind("esc", 0) == 0) {
        vhescui::State e = escsample::state(num("games", 0) != 0, num("games", 0) == 2);
        e.base.lang = s.lang, e.base.dict = &dict, e.base.calm = s.calm, e.base.wide = s.wide;
        e.look = num("before", 0) ? vhescui::BEFORE : vhescui::OPEN_LOOK;
        vhtheme::mode() = num("theme", 0), vhtheme::skin() = vhtheme::SLATE;
        e.skin = vhpanel::panelSkin(vhtheme::mode() == vhtheme::DARK, vhtheme::colour);
        if (opt.count("size")) e.size = static_cast<float>(std::atof(opt["size"].c_str()));
        if (opt.count("solid")) e.solid = static_cast<float>(std::atof(opt["solid"].c_str()));
        e.page = page == "escsettings" ? vhescui::P_SETTINGS : vhescui::P_HOME, e.sel = num("sel", 0);
        e.area = num("area", num("games", 0) ? vhescui::GAME : vhescui::OURS);
        for (size_t i = 0; i < e.rows.size(); ++i)
            if (e.rows[i].name == opt["row"]) vhescui::pickRow(e, e.area, static_cast<int>(i));
        if (num("trouble", 0)) e.trouble = "The change was not taken: see the log for the reason.";
        if (num("done", 0)) e.done = "Copied. Paste it into your report.";
        e.asleep = num("asleep", 0) != 0;
        vhescui::frame(c, e, in);
        std::fprintf(stderr, "cuts %d\n", cuts);
        return 0;
    }
    vhesclogic::Cover cover;
    if (num("phase", 0)) {
        cover.load = num("load", 0) != 0, cover.phase = num("phase", 0);
        s.coverTitle = vhesclogic::coverTitle(cover), s.coverLine = vhesclogic::coverLine(cover, num("screen", vhesclogic::PAUSED));
        s.coverWaits = cover.phase == vhesclogic::Cover::READY, s.coverKey = "Backspace";
    }
    frame(c, s, in);
    std::fprintf(stderr, "cuts %d\n", cuts);
    return 0;
}
