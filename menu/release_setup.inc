// Release test, part "setup" (2026-12-24): the setup assistant's two pages about the interface and the way into the game, played by itself.
// Before the game no test can run, so the pages (menu/launch_interface.h) are drawn over it here, with your mods, in your language and in the
// shape of your screen, and a pointer that nobody holds clicks and drags on them. What they would write is handed to the menu as at a start.
//   yours          the pages begin with the interface you have, every display where it stands; and when nothing is changed, nothing is written
//   the pages      a set, one display more, the ground, one dragged to a free place and one to the middle: a picture of each step
//   into the game  each display stands where its copy stood: compared box by box, all of them in the log, and a picture beside the page's
//   every set      the same comparison for the four sets as they are proposed
// Not here: the start itself, with the loading page over it. Every start with a new setup says it in the log: "interface: taken over", "stands",
// "10 s later". Pictures: setup-*. Nothing is saved to VINCO_Launch.ini, Better Life is not told, and everything goes back (interfaceEnd).
// Included by release_test.inc after release_launch.inc.
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "
struct {
    vhlaunchui::State s;
    std::map<std::string, std::string> dict;
    vhlaunchui::Canvas canvas{};
    vhlaunchui::Input at;       // where the pointer is, in the page's own measures
    vhiface::Interface handed;  // what the menu got
    int acts = 0;
} g_setup;
using SetupAct = std::function<void()>;  // one frame of the hand: sets g_setup.at

void setupFrame() {
    auto& r = g_setup;
    r.s.wide = vhlaunch::windowWide();
    vhgs::g_pageOverAt = GetTickCount64();  // it covers everything: no display, no mark on it
    vhlaunchui::frame(r.canvas, r.s, vhlaunchui::onWindow(r.at, r.s.wide));
}
void setupPoint(float x, float y, bool click, bool held) {
    vhlaunchui::Input in;
    in.mouse = true, in.mx = x, in.my = y, in.click = click, in.held = held;
    g_setup.at = in;
}
std::vector<SetupAct> setupClick(const vhlaunchui::HudBox& box) {
    const float x = box.x + box.w * 0.6f, y = box.y + box.h / 2;
    return {[=] { setupPoint(x, y, true, true); }, [=] { setupPoint(x, y, false, false); }};
}
std::vector<SetupAct> setupDrag(int widget, float toX, float toY, bool letGo) {  // its middle to this place of the screen
    std::vector<SetupAct> out;
    static float fromX = 0.f, fromY = 0.f;
    const auto spot = [](float x, float y) {
        const vhlaunchui::HudGround g = vhlaunchui::hudGround(g_setup.s.wide);
        return std::pair{g.x + x * g.w, g.y + y * g.h};
    };
    out.push_back([=] {
        const vhlayout::Spot p = vhlaunchui::hudSpots(g_setup.s)[static_cast<size_t>(widget)];
        const vhlayout::Size z = g_setup.s.hudNow.size[static_cast<size_t>(widget)];
        fromX = p.x + z.w / 2, fromY = p.y + z.h / 2;
        const auto [x, y] = spot(fromX, fromY);
        setupPoint(x, y, true, true);
    });
    constexpr int kSteps = 20;
    for (int i = 1; i <= kSteps; ++i)
        out.push_back([=] {
            const float k = vhlaunchui::easeOut(static_cast<float>(i) / kSteps);
            const auto [x, y] = spot(fromX + (toX - fromX) * k, fromY + (toY - fromY) * k);
            setupPoint(x, y, false, true);
        });
    if (letGo) out.push_back([] { g_setup.at.held = false; });
    return out;
}
// Draws the page, frame by frame with what the hand does, then a picture of it.
void setupPage(const std::string& name, std::vector<SetupAct> acts, std::function<void()> then = nullptr) {
    add("setup: " + name, 20000, [name, acts = std::move(acts), then](ULONGLONG t) {
        static size_t done = 0;
        static ULONGLONG still = 0;
        if (t == 0) done = 0, still = 0;
        if (done < acts.size()) acts[done++](), ++g_setup.acts;
        setupFrame();
        g_setup.at.click = false;
        if (done < acts.size()) return false;
        if (!still) still = t;
        if (t - still < 400) return false;
        if (!g_phase) g_phase = 1;
        if (!snap("setup-" + name, t - still - 400, g_phase)) return false;
        if (then) then();
        return true;
    });
}
std::string setupWords(const vhiface::Interface& i) {
    const int set = vhlayout::setOf(i.choice);
    int many = 0, moved = 0;
    const vhlayout::On on = vhlayout::widgetsOf(i.choice);
    for (size_t k = 0; k < on.size(); ++k) many += on[k], moved += on[k] && i.moved[k];
    return fmt("%s, %d displays, %d put by hand", set < vhlayout::OWN ? vhlayout::kSets[set].name : "a choice of its own", many, moved);
}
// The menu gets what the pages would write, by way of the file's own lines.
void setupHand() {
    auto& r = g_setup;
    r.handed = vhiface::read(vhlaunchui::hudToWrite(r.s, 0));
    vhlayout::Spots places = byThemselves();
    for (size_t k = 0; k < places.size(); ++k) if (r.handed.moved[k]) places[k] = r.handed.spots[k];
    vhgs::takeInterface(r.handed.choice, &places, r.handed.kept);
    vhgs::g_partsWish.clear();  // Better Life keeps what it has; the two rows below do its part
    const bool away = r.handed.choice[static_cast<size_t>(vhlayout::partOf("gamehud"))];
    for (const char* k : {"View" VH_IN "Hide the game's HUD", "View" VH_IN "Hide the game's minimap"})
        if (!press(k, away ? 1 : 0) && !rehearsal()) result(FAIL, "Setup: the game's own displays", std::string("the row cannot be used: ") + k);
}
// Each real display against its copy. The copies are as large as a display can get: a real one may be smaller inside that place, and what
// stands beyond a smaller one at the same edge has closed up by as much.
void setupCompare(const std::string& what) {
    const auto& r = g_setup;
    const vhlayout::On on = vhlayout::widgetsOf(r.s.hud.choice), real = vhlayout::widgetsOf(vhgs::interfaceNow());
    const vhlayout::Spots copy = vhlaunchui::hudSpots(r.s);
    const vhlayout::Sizes& size = r.s.hudNow.size;
    const vhgs::Stands stands = vhgs::standsNow();
    vhlayout::Spots at{};
    vhlayout::Sizes is{};
    for (int i = 0; i < vhgs::kWidgets; ++i) vhgs::widgetBox(i, at[static_cast<size_t>(i)].x, at[static_cast<size_t>(i)].y, is[static_cast<size_t>(i)].w, is[static_cast<size_t>(i)].h);
    std::string bad, all;
    int many = 0;
    bool byHand = false;
    for (size_t k = 0; k < on.size(); ++k) byHand = byHand || (on[k] && r.handed.moved[k]);
    for (int i = 0; i < vhgs::kWidgets; ++i) {
        const size_t k = static_cast<size_t>(i);
        if (vhiface::partOfWidget(i) < 0) continue;
        const std::string name = vhplaces::kKeys[i];
        if (on[k] != real[k]) bad += "; " + name + (on[k] ? " is missing" : " is there and was not chosen");
        if (!on[k] || !real[k]) continue;
        ++many;
        const vhlayout::Spot &a = copy[k], &b = at[k];
        const vhlayout::Size &as = size[k], &bs = is[k];
        const char* const how = a.mid ? "mid" : r.handed.moved[k] ? "own" : "self";
        all += fmt(" %s %s %.4f,%.4f,%.4f,%.4f > %.4f,%.4f,%.4f,%.4f;", name.c_str(), how, a.x, a.y, as.w, as.h, b.x, b.y, bs.w, bs.h);
        if (!stands.on[k] && byHand) continue;  // nothing to show just now: it goes out of the others' way when it has
        if (a.mid && std::fabs(b.x + bs.w / 2 - 0.5f) > 0.001f) bad += "; " + name + " is not in the middle";
        if (r.handed.moved[k] && ((!a.mid && std::fabs(a.x - b.x) > 0.001f && std::fabs(a.x + as.w - b.x - bs.w) > 0.001f) || (std::fabs(a.y - b.y) > 0.001f && std::fabs(a.y + as.h - b.y - bs.h) > 0.001f)))
            bad += "; " + name + " is not where it was put";
        float up = 0.004f, down = 0.004f;
        for (size_t o = 0; o < on.size(); ++o) {
            const float less = on[o] && o != k ? size[o].h - is[o].h : 0.f;
            if (less > 0.f && (static_cast<int>(o) == vhlayout::MINIMAP || (copy[o].x < a.x + as.w && a.x < copy[o].x + size[o].w))) (copy[o].y < a.y ? up : down) += less;
            if (on[o] && !stands.on[o] && o != k && copy[o].x < a.x + as.w && a.x < copy[o].x + size[o].w) (copy[o].y < a.y ? up : down) += size[o].h + vhlayout::kGapY;
        }
        if (b.x < a.x - 0.004f || b.x + bs.w > a.x + as.w + 0.004f || b.y < a.y - up || b.y + bs.h > a.y + as.h + down) bad += "; " + name + fmt(" is beside its copy by %.3f, %.3f", b.x - a.x, b.y - a.y);
    }
    line("setup: " + what + ", display how copy x,y,w,h > real x,y,w,h:" + all);
    result(bad.empty() ? PASS : FAIL, "Setup: " + what + ", in the game as on the page", bad.empty() ? fmt("%d displays, each where its copy stood", many) : bad.substr(2));
}
void setupAsNew(int set) {  // a player who has never set anything up, with your sizes; -1: what is proposed to him
    auto& r = g_setup;
    r.s.hud = vhiface::Interface{}, r.s.hudNow.there = false, r.s.hudNow.is = vhiface::Interface{};
    r.s.hudNow.put = vhlayout::On{}, r.s.hudOwnThere = r.s.hudPutThere = r.s.hudArranged = false, r.s.hudPick = r.s.hudGrab = -1, r.s.hudNote = 0;
    if (set >= 0) vhlaunchui::hudChoose(r.s, vhlayout::choiceOf(set));
    r.s.page = vhlaunchui::SEE, r.s.sel = 0;
}
void addSetup() {
    using namespace vhlaunchui;
    once("setup: yours", [] {
        rowsBegin();
        auto& r = g_setup;
        r.s = State{}, r.dict.clear(), r.at = Input{}, r.handed = vhiface::Interface{}, r.acts = 0;
        r.canvas = Canvas{vhlaunch::cRect, vinco::has(&VincoHook::polygon) ? vhlaunch::cPoly : nullptr, vhlaunch::cText, vhlaunch::cImage, false, nullptr, vhlaunch::blendFn()};
        r.s.lang = std::clamp(vhlang::current().load(), 0, 2);
        if (r.s.lang) vhlang::loadFile(vhlaunch::besideMenu(L"lang") / (std::string(vhlang::kCode[r.s.lang]) + ".txt"), r.dict);
        r.s.dict = &r.dict, r.s.version = std::string(vhcompat::kVersion).substr(0, std::string(vhcompat::kVersion).rfind('.'));
        r.s.wide = vhlaunch::windowWide();
        interfaceKeep();
        // The pages begin with what the files say: is that what stands on the screen?
        r.s.hud = vhiface::read(vhlaunch::readIni()), r.s.mods = vhlaunch::findMods();
        const std::string unread = vhlaunch::files::beginInterface(r.s, dataFolder(), scriptsFolder());
        const vhlayout::Choice now = vhgs::interfaceNow();
        std::string bad;
        for (int i = 0; i < vhlayout::kPartCount; ++i)
            if (vhlayout::kParts[i].widget >= 0 && now[static_cast<size_t>(i)] != r.s.hud.choice[static_cast<size_t>(i)]) bad += std::string("; ") + vhlayout::kParts[i].key + (now[static_cast<size_t>(i)] ? " is on" : " is off");
        const vhlayout::On on = vhlayout::widgetsOf(now);
        for (int i = 0; i < vhgs::kWidgets; ++i) {
            const size_t k = static_cast<size_t>(i);
            if (on[k] && vhgs::placed(i) && !(r.s.hud.moved[k] && vhiface::samePlace(r.s.hud.spots[k], {vhgs::g_place[i].x, vhgs::g_place[i].y, vhgs::g_place[i].mid}))) bad += std::string("; ") + vhplaces::kKeys[i] + " stands elsewhere";
        }
        // Without an interface of your own the pages propose one. A row you have only just switched may not be in the file yet.
        result(!r.s.hudNow.there || !unread.empty() ? LOOK : bad.empty() ? PASS : vhlaunch::g_keepRow ? FAIL : LOOK, "Setup: the pages begin with your interface",
               !r.s.hudNow.there ? "you have none yet: they propose " + setupWords(r.s.hud) : !unread.empty() ? unread + " was in use" : setupWords(r.s.hud) + bad);
        result(!r.s.hudNow.there ? LOOK : hudToWrite(r.s, 0).empty() ? PASS : FAIL, "Setup: nothing changed, nothing written", !r.s.hudNow.there ? "there is nothing yet that could stay" : "without a change VINCO_Launch.ini gets no line about it");
        r.s.page = SEE;
        g_modsRest = true, vhgs::g_widgetsHidden = false;
        setMenuOpen(false);
    });
    setupPage("your-choice", {});
    setupPage("your-ground", {[] { g_setup.s.page = PLACE; }});
    once("setup: a new player", [] { setupAsNew(-1); });
    setupPage("1-the-choice", {});
    setupPage("2-with-help", setupClick(hudCard(vhlayout::HELP)), [] {
        result(vhlayout::setOf(g_setup.s.hud.choice) == vhlayout::HELP ? PASS : FAIL, "Setup: a click on a set takes it", setupWords(g_setup.s.hud));
    });
    setupPage("3-one-more", setupClick(hudLineOf(vhlayout::partOf("mirror"))), [] {
        const auto& s = g_setup.s;
        result(s.hud.choice[static_cast<size_t>(vhlayout::partOf("mirror"))] && vhlayout::setOf(s.hud.choice) == vhlayout::OWN ? PASS : FAIL, "Setup: a click on a line switches that display", setupWords(s.hud));
    });
    setupPage("4-the-ground", {[] { Input in; in.enter = true, g_setup.at = in; }, [] { g_setup.at = Input{}; }}, [] {
        result(g_setup.s.page == PLACE ? PASS : FAIL, "Setup: Enter leads to the ground", hudMovedCount(g_setup.s) ? "something has a place of its own already" : "everything stands arranged by itself");
    });
    setupPage("5-in-the-hand", setupDrag(vhlayout::MONEY, 0.30f, 0.45f, false));
    setupPage("6-let-go", {[] { g_setup.at.held = false; }}, [] {
        const auto& h = g_setup.s.hud;
        result(h.moved[vhlayout::MONEY] ? PASS : FAIL, "Setup: a display stays where it is let go", fmt("money at %.3f, %.3f", h.spots[vhlayout::MONEY].x, h.spots[vhlayout::MONEY].y));
    });
    setupPage("7-to-the-middle", setupDrag(vhlayout::WEATHER, 0.512f, 0.60f, true), [] {
        const auto& h = g_setup.s.hud;
        result(h.moved[vhlayout::WEATHER] && h.spots[vhlayout::WEATHER].mid ? PASS : FAIL, "Setup: near the middle it is centred", fmt("weather let go at 0.512, centred %d", h.spots[vhlayout::WEATHER].mid));
    });
    once("setup: into the game", setupHand);
    wait(2500, "setup: the displays come");
    once("setup: the comparison", [] { setupCompare("one of your own"); });
    shot("setup-8-in-the-game");
    for (int set = 0; set < vhlayout::OWN; ++set) {
        once("setup: " + std::string(vhlayout::kSets[set].name), [set] { setupAsNew(set), g_setup.s.page = PLACE, g_setup.at = Input{}, setupFrame(), setupHand(); });
        wait(1500, "setup: the displays come");
        once("setup: the comparison", [set] { setupCompare(vhlayout::kSets[set].name); });
    }
    once("setup: as it was", [] {
        interfaceEnd();
        result(interfaceBack() ? PASS : FAIL, "Setup: everything back as it was", interfaceBack() ? fmt("rows and places, after %d movements on the pages", g_setup.acts) : "something differs");
        rowsEnd();
        g_modsRest = false;
    });
}
#undef VH_IN
}  // namespace vhrt
