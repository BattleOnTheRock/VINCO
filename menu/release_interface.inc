// Release test, part "interface" (2026-12-24): the displays as a whole (widget_layout.h, interface.inc), every set of the setup assistant
// once on foot and once in a car, by itself.
//   taken over     takeInterface switches every row of the set, and what it reads back is the set again
//   places         no box covers another, those of the middle stand in the middle to the pixel, all of it is on the screen
//   no value twice time, street, next turn, stars, song, stamina, story and the values of the mods: each on one display at most
//   yours          places of your own stay when a set is taken over without places; the magnet of Arrange widgets near the middle; of those
//                  from the setup one that lies on another goes back; the setup's table of sizes against the real boxes
//   the game's own the HUD and the minimap away and back; whether the menu knows it; whether ours keep clear of the game's map
//   a mission      only you can bring a real one about; here the menu is told so for a moment: ours keep clear of the game's map, which is back
//                  then, and the moment is taken for a mission. The line "interface: mission" says what the game answers now
// Pictures: interface-<set>, interface-<set>-car, interface-<set>-arrange. Everything goes back in interfaceEnd, however the run ends; the
// parts of Better Life are not touched (their side of it is checked by the mods' own tests). Included by release_test.inc at its end.
namespace vhgs {
int* rowOf(int widget);
vhlayout::Choice interfaceNow();
void takeInterface(const vhlayout::Choice& choice, const vhlayout::Spots* places, bool kept = false);
extern std::string g_partsWish;
}
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "
struct InterfaceRun {
    bool on = false;
    vhrules::Held held, asked;  // the twelve switches and choices of the displays and the row of each widget (release_rules.h); ASKED: those interfaceBack asks about
    vhgs::Place places[vhgs::kWidgets];
} g_ir;
void interfaceEnd() {
    if (!std::exchange(g_ir.on, false)) return;
    vhports::wfix::g_missionTest = -2;
    if (g_arrange) arrangeEnd(false);
    for (const char* k : {"View" VH_IN "Hide the game's HUD", "View" VH_IN "Hide the game's minimap"}) putBack(k);
    g_ir.held.back();
    for (int i = 0; i < vhgs::kWidgets; ++i) vhgs::g_place[i] = g_ir.places[i];
    vhgs::g_mapGoes = 0;
    vhgs::standsAgain(), vhgs::savePlaces();
}
void interfaceKeep() {  // before a part that takes interfaces over: also release_setup.inc
    g_ir = {};
    g_ir.on = true;
    vhrules::Held &h = g_ir.held, &a = g_ir.asked;  // what is kept here is given back by interfaceEnd: no line of its own that could be forgotten there
    h.keep(g_wish.screen.dial), h.keep(vhgs::g_status), h.keep(vhgs::g_modMeters), h.keep(vhgs::g_centredOnce), h.keep(vhgs::g_homesOnce), h.keep(vhgs::g_widgetsHidden);
    h.keep(vhgs::g_widget), h.keep(vhgs::g_meters), h.keep(vhgs::g_policeSight), h.keep(vhgs::g_streetNames), h.keep(vhgs::g_widgetPos), h.keep(vhgs::g_partsWish);
    a.keep(g_wish.screen.dial), a.keep(vhgs::g_status), a.keep(vhgs::g_widgetPos);  // as before 2026-12-26: the others may move again by themselves after the end (a display that is centred once)
    for (int i = 0; i < vhgs::kWidgets; ++i) {
        if (int* const row = vhgs::rowOf(i)) h.keep(*row), a.keep(*row);
        g_ir.places[i] = vhgs::g_place[i];
    }
}
bool interfaceBack() {  // after interfaceEnd: is it?
    bool asBefore = g_ir.asked.same();
    for (int i = 0; i < vhgs::kWidgets; ++i) {
        const vhgs::Place &a = vhgs::g_place[i], &b = g_ir.places[i];
        asBefore = asBefore && a.x == b.x && a.y == b.y && a.mid == b.mid;
    }
    return asBefore;
}
vhlayout::Spots byThemselves() {
    vhlayout::Spots s{};
    s.fill({-1.f, -1.f, false});
    return s;
}
void takeSet(int set) {
    const vhlayout::Spots all = byThemselves();
    vhgs::takeInterface(vhlayout::choiceOf(set), &all);
    vhgs::g_partsWish.clear();  // Better Life keeps what it has
}
// What is wrong with the boxes now; empty: nothing.
std::string boxFaults(int* many) {
    struct Box { int i; float x, y, w, h; };
    std::vector<Box> all;
    std::string bad;
    const vhgs::Stands s = vhgs::standsNow();
    const float wide = static_cast<float>(std::max(1280, GetSystemMetrics(SM_CXSCREEN)));
    for (int i = 0; i < vhgs::kWidgets; ++i) {
        if (!s.on[static_cast<size_t>(i)]) continue;
        Box b{i, 0.f, 0.f, 0.f, 0.f};
        vhgs::widgetBox(i, b.x, b.y, b.w, b.h);
        const std::string name = vhplaces::kKeys[i];
        if (b.x < -0.0005f || b.y < -0.0005f || b.x + b.w > 1.0005f || b.y + b.h > 1.0005f) bad += "; off the screen: " + name;
        const bool middle = vhgs::placed(i) ? vhgs::g_place[i].mid : vhlayout::spotOf(i, s.stacks, s.size, s.ground).mid;
        if (middle && std::fabs(b.x + b.w / 2 - 0.5f) * wide > 1.f) bad += "; beside the middle: " + name + fmt(" by %.1f pixels", (b.x + b.w / 2 - 0.5f) * wide);
        if (s.ground.gameMap && !vhgs::placed(i) && vhlayout::onGameMap(b.x, b.y, b.w, b.h)) bad += "; on the game's own map: " + name;
        for (const Box& o : all)
            if (b.x + 0.0005f < o.x + o.w && o.x + 0.0005f < b.x + b.w && b.y + 0.0005f < o.y + o.h && o.y + 0.0005f < b.y + b.h) bad += "; " + name + " on " + vhplaces::kKeys[o.i];
        all.push_back(b);
    }
    *many = static_cast<int>(all.size());
    return bad;
}
// Every value more than one display knows, and how many of them show it now.
std::string valuesTwice() {
    using namespace vhgs;
    const vhlayout::Show& h = homes();
    const auto on = [](int i) { return widgetChosen(i); };
    const bool map = on(vhlayout::MINIMAP), compass = g_compassWidget != 0, status = on(vhlayout::STATUS), weather = inGame();
    const std::pair<const char*, int> all[] = {
        {"the time", (weather && h.clockInWeather) + on(vhlayout::CLOCK) + (compass && h.clockInCompass)},
        {"the street", (compass && g_streetNames) + (map && mapLineShown())},
        {"the next turn", on(vhlayout::NAV) + (map && mapTurnShown())},
        {"the stars", (g_wantedWidget != 0) + (status && h.starsInStatus)},
        {"the trip", on(vhlayout::TRIP) + (on(vhlayout::SPEEDO) && g_speedoLook == 0 && g_tripOn && h.tripInDial)},
        {"the song", on(vhlayout::RADIO) + (on(vhlayout::CABIN) && h.songInCabin)},
        {"stamina", status + (on(vhlayout::ACTION) && h.staminaInAction)},
        {"the story values", (status && storyInStatus()) + on(vhlayout::STORY)},
        {"the values of the mods", status + on(vhlayout::MOD_METERS)}};
    std::string bad;
    for (const auto& [what, many] : all) if (many > 1) bad += fmt("; %s %d times", what, many);
    return bad;
}
void checkSet(int set, const char* where) {
    int many = 0;
    const std::string bad = boxFaults(&many) + valuesTwice();
    result(bad.empty() ? PASS : FAIL, std::string("Interface: ") + vhlayout::kSets[set].name + where, bad.empty() ? fmt("%d displays, none on another, the middle is the middle, no value twice", many) : bad.substr(2));
}
// The two rows by hand, as you would: hidden or not.
void gamesOwn(bool away) {
    for (const char* k : {"View" VH_IN "Hide the game's HUD", "View" VH_IN "Hide the game's minimap"})
        if (!press(k, away ? 1 : 0) && !rehearsal()) result(FAIL, "Interface: the game's own displays", std::string("the row cannot be used: ") + k);
}
// The game's own displays are where the set wants them. In a real mission they are always there.
void checkOwn(int set, const char* where, bool away) {
    if (rehearsal() || vhgs::missionRuns() == 1) return;
    const bool map = vhgs::gameMapShown(), hud = !g_hideGameHud || vhgs::g_gameHudUp;
    result(map != away && hud != away ? PASS : FAIL, std::string("Interface: ") + vhlayout::kSets[set].name + ", the game's own displays" + where, fmt("HUD %d, minimap %d; both have to be %d", hud, map, away ? 0 : 1));
}
void addInterface() {
    once("interface: begin", [] {
        rowsBegin();
        interfaceKeep();
        g_modsRest = true, vhgs::g_widgetsHidden = false;
        setMenuOpen(false);
        int many = 0;
        const std::string bad = boxFaults(&many);
        result(LOOK, "Interface: your own arrangement", fmt("%d displays", many) + (bad.empty() ? std::string(", none on another") : bad));
        line(fmt("interface: mission %d (1 yes, 0 no, -1 the game does not say), the game's own minimap shown %d", vhgs::missionRuns(), vhgs::gameMapShown() ? 1 : 0));
    });
    shot("interface-yours");
    for (int set = 0; set < vhlayout::OWN; ++set) {
        const std::string name = std::string("interface-") + vhlayout::kSets[set].key;
        const bool away = vhlayout::choiceOf(set)[static_cast<size_t>(vhlayout::partOf("gamehud"))];
        once("interface: " + std::string(vhlayout::kSets[set].name), [set, away] {
            takeSet(set), gamesOwn(away);
            const vhlayout::On now = vhlayout::widgetsOf(vhgs::interfaceNow()), want = vhlayout::widgetsOf(vhlayout::choiceOf(set));
            std::string bad;
            for (int i = 0; i < vhgs::kWidgets; ++i) if (now[static_cast<size_t>(i)] != want[static_cast<size_t>(i)]) bad += std::string(" ") + vhplaces::kKeys[i];
            result(bad.empty() ? PASS : FAIL, std::string("Interface: ") + vhlayout::kSets[set].name + ", taken over", bad.empty() ? "every display is as the set has it" : "not as the set has it:" + bad);
        });
        wait(2500, "interface: the displays come");
        once("interface: the places", [set, away] {
            checkSet(set, ", on foot"), checkOwn(set, ", on foot", away);
        });
        shot(name);
        if (set == vhlayout::GAME) continue;
        once("interface: Arrange widgets", arrangeStart);
        wait(500);
        once("interface: the places in Arrange widgets", [set] { checkSet(set, ", in Arrange widgets"); });
        shot(name + "-arrange");
        once("interface: Arrange widgets ends", [] { arrangeEnd(false); });
    }
    for (const int set : {static_cast<int>(vhlayout::STANDARD), static_cast<int>(vhlayout::HELP)}) {
        const std::string key = vhlayout::kSets[set].key;
        once("interface: as in a mission", [set] {  // both hidden by hand: they have to be back by themselves
            takeSet(set), gamesOwn(true);
            vhports::wfix::g_missionTest = 1;
        });
        wait(2500, "interface: the game's own are back");
        once("interface: the places in a mission", [set] {
            checkSet(set, ", in a mission");
            if (!rehearsal()) result(vhgs::g_gameHudUp && vhgs::gameMapShown() ? PASS : FAIL, std::string("Interface: ") + vhlayout::kSets[set].name + ", the game's own displays are back in a mission", fmt("HUD %d, minimap %d", vhgs::g_gameHudUp, vhgs::gameMapShown()));
        });
        shot("interface-" + key + "-mission");
        once("interface: no mission any more", [] { vhports::wfix::g_missionTest = 0; });
        wait(2500, "interface: the game's own go again");
        once("interface: after the mission", [set] {
            if (!rehearsal()) result(!vhgs::g_gameHudUp && !vhgs::gameMapShown() ? PASS : LOOK, std::string("Interface: ") + vhlayout::kSets[set].name + ", and go again after it", fmt("HUD %d, minimap %d; the HUD also comes for a prompt or a talk", vhgs::g_gameHudUp, vhgs::gameMapShown()));
            vhports::wfix::g_missionTest = -2;
            gamesOwn(false);
        });
    }
    if (!rehearsal()) {
        takeCar("interface: a car", true);
        for (const int set : {static_cast<int>(vhlayout::STANDARD), static_cast<int>(vhlayout::HELP), static_cast<int>(vhlayout::ALL)}) {
            const bool away = vhlayout::choiceOf(set)[static_cast<size_t>(vhlayout::partOf("gamehud"))];
            once("interface: in a car", [set, away] { takeSet(set), gamesOwn(away); });
            wait(2500, "interface: the displays come");
            once("interface: the places", [set, away] { checkSet(set, ", in a car"), checkOwn(set, ", in a car", away); });
            shot(std::string("interface-") + vhlayout::kSets[set].key + "-car", [] { return myVehicle().valid(); });
        }
        once("interface: the game's own displays are back", [] { gamesOwn(false); });
        leaveCar(true);
    }
    // You put the status where the game's map used to be. A mission brings that map back: the status steps aside as long as it is there.
    static vhgs::Place yours;
    const auto onMap = [] {
        float x, y, w, h;
        vhgs::widgetBox(vhlayout::STATUS, x, y, w, h);
        return vhlayout::onGameMap(x, y, w, h);
    };
    const auto stays = [] {
        const vhgs::Place& p = vhgs::g_place[vhlayout::STATUS];
        return p.x == yours.x && p.y == yours.y;
    };
    once("interface: a place of yours where the game's map was", [] {
        takeSet(vhlayout::STANDARD), gamesOwn(true);
        yours = {0.0125f, 0.80f}, vhgs::g_place[vhlayout::STATUS] = yours, vhgs::standsAgain();
    });
    wait(1500, "interface: the game's own go");
    once("interface: it stands there", [onMap] {
        if (!rehearsal()) result(onMap() ? PASS : FAIL, "Interface: your place on the game's hidden map is used", onMap() ? "the status stands there" : "it stands elsewhere");
        vhports::wfix::g_missionTest = 1;
    });
    wait(2500, "interface: the game's own are back");
    once("interface: it steps aside", [onMap, stays] {
        if (rehearsal()) return;
        int many = 0;
        const std::string bad = boxFaults(&many);
        result(!onMap() && stays() && bad.empty() ? PASS : FAIL, "Interface: in a mission it steps aside for the game's map", fmt("on the map %d, your place kept %d", onMap(), stays()) + bad);
    });
    shot("interface-own-place-mission");
    // Without a mission the map can stay as well: when Game HUD is off. On 2026-12-25 the status went back after five seconds and lay on it.
    once("interface: the map stays, without a mission", [] { gamesOwn(false), vhports::wfix::g_missionTest = 0; });
    wait(7000, "interface: longer than five seconds");
    once("interface: it still makes room", [onMap, stays] {
        if (rehearsal()) return;
        const bool map = vhgs::gameMapShown();
        result(!map ? SKIP : !onMap() && stays() ? PASS : FAIL, "Interface: it makes room as long as the game's map is there", fmt("map shown %d, on it %d, your place kept %d", map, onMap(), stays()));
    });
    shot("interface-own-place-map-stays");
    once("interface: the game's own away again", [] { gamesOwn(true); });
    wait(2500, "interface: the game's own go again");
    once("interface: it is back at your place", [onMap, stays] {
        if (!rehearsal()) result(onMap() && stays() ? PASS : FAIL, "Interface: and goes back to your place after it", fmt("there %d, your place kept %d", onMap(), stays()));
        vhports::wfix::g_missionTest = -2;
        gamesOwn(false);
    });
    once("interface: our minimap beside a status of yours", [] {  // the status is full and near the lower edge, then our minimap comes
        takeSet(vhlayout::HELP);
        vhgs::g_place[vhlayout::STATUS] = {0.0125f, 0.8205f}, vhgs::standsAgain();
        int many = 0;
        const std::string bad = boxFaults(&many);
        result(bad.empty() ? PASS : FAIL, "Interface: our minimap takes a free place", bad.empty() ? fmt("%d displays, none on another", many) : bad.substr(2));
    });
    once("interface: places of yours", [] {
        takeSet(vhlayout::ALL);
        vhgs::g_place[vhlayout::MONEY] = {0.30f, 0.40f}, vhgs::g_place[vhlayout::NAV] = {0.10f, 0.50f};
        vhgs::standsAgain();
        vhgs::takeInterface(vhlayout::choiceOf(vhlayout::HELP), nullptr);
        vhgs::g_partsWish.clear();
        const vhgs::Place &a = vhgs::g_place[vhlayout::MONEY], &b = vhgs::g_place[vhlayout::NAV];
        const bool kept = a.x == 0.30f && a.y == 0.40f && b.x == 0.10f && b.y == 0.50f;
        result(kept ? PASS : FAIL, "Interface: places of yours stay", fmt("money %.3f %.3f, navigation %.3f %.3f", a.x, a.y, b.x, b.y));
        int many = 0;
        const std::string bad = boxFaults(&many);
        result(bad.empty() ? PASS : FAIL, "Interface: the others make room for them", bad.empty() ? fmt("%d displays, none on another", many) : bad.substr(2));
    });
    once("interface: places from the setup", [] {  // one free, one on the compass: the first stays, the second stands by itself
        vhlayout::Spots at = byThemselves();
        at[vhlayout::WEATHER] = {0.30f, 0.30f}, at[vhlayout::MONEY] = {0.45f, 0.02f};
        vhgs::takeInterface(vhlayout::choiceOf(vhlayout::HELP), &at);
        vhgs::g_partsWish.clear();
        const vhgs::Place& free = vhgs::g_place[vhlayout::WEATHER];
        const bool stays = free.x == 0.30f && free.y == 0.30f, back = !vhgs::placed(vhlayout::MONEY);
        int many = 0;
        const std::string bad = boxFaults(&many);
        result(stays && back && bad.empty() ? PASS : FAIL, "Interface: places from the setup", fmt("the free one stays %d, the one on the compass goes back %d", stays, back) + bad);
    });
    once("interface: the sizes", [] {  // the setup draws with a table of sizes: are the real ones as wide, and no higher?
        takeSet(vhlayout::ALL);
        const vhgs::Stands s = vhgs::standsNow();
        std::string bad, all;
        for (int i = 0; i < vhgs::kWidgets; ++i) {
            const size_t k = static_cast<size_t>(i);
            if (!s.on[k] || (i == vhlayout::MIRROR && vhgs::g_mirrorLook != 0)) continue;
            const float scale = vhgs::widgetScale(i), w = s.size[k].w / scale, h = s.size[k].h / scale;
            all += fmt(" %s %.4f x %.4f", vhplaces::kKeys[i], w, h);
            if (w > vhlayout::kFull[k].w + 0.0015f || h > vhlayout::kFull[k].h + 0.0015f) bad += fmt("; %s is %.4f x %.4f, the table has %.4f x %.4f", vhplaces::kKeys[i], w, h, vhlayout::kFull[k].w, vhlayout::kFull[k].h);
        }
        line("interface: sizes at 100 percent:" + all);
        result(bad.empty() ? PASS : FAIL, "Interface: the sizes the setup draws with", bad.empty() ? "none is larger than in its table" : bad.substr(2));
    });
    once("interface: the magnet", [] {
        takeSet(vhlayout::ALL);
        const bool magnet = std::exchange(vhgs::g_magnet, true);
        const int i = vhlayout::WEAPON;
        float x, y, w, h;
        vhgs::widgetBox(i, x, y, w, h);
        const float mid = vhlayout::midX(w);
        const auto put = [&](float at) { return vhgs::moveWidget(i, at, 0.60f), vhgs::g_place[i].mid; };
        const bool near_ = put(mid + vhlayout::kMidCatch * 0.8f), left = put(mid - vhlayout::kMidCatch * 0.8f), far_ = put(mid + vhlayout::kMidCatch * 2.5f);
        vhgs::g_magnet = false;
        const bool off = put(mid + vhlayout::kMidCatch * 0.8f);
        vhgs::g_magnet = magnet;
        result(near_ && left && !far_ && !off ? PASS : FAIL, "Interface: the magnet to the middle", fmt("near on the right %d, near on the left %d, farther away %d, with the magnet off %d (1: centred)", near_, left, far_, off));
    });
    once("interface: put all in order", [] {
        vhgs::orderPlaces();
        bool all = true;
        for (int i = 0; i < vhgs::kWidgets; ++i) all = all && !vhgs::placed(i);
        int many = 0;
        const std::string bad = boxFaults(&many);
        rowResult(all && bad.empty() ? PASS : FAIL, "View" VH_IN "Put all in order", !all ? "a place of its own is left" : bad.empty() ? fmt("%d displays at the places they have by themselves", many) : bad.substr(2));
    });
    once("interface: as it was", [] {
        interfaceEnd();
        const bool asBefore = interfaceBack();
        result(asBefore ? PASS : FAIL, "Interface: everything back as it was", asBefore ? "rows and places" : "something differs");
        rowsEnd();
        g_modsRest = false;
    });
}
#undef VH_IN
}  // namespace vhrt
