// The displays as a whole (2026-12-24): what the setup assistant chose is taken over here in one go, and a few things happen once for a
// player who comes from an older menu. The rules are in widget_layout.h, the assistant's file in interface_file.h. Included by menu.cpp
// after the Lua host. Script thread only.
namespace vhgs {
using vhlayout::Choice;

// ---- a part of the interface as the rows have it ----
// Those of a mod belong to Better Life: its switch on its own page has this name.
struct ModPart { const char *key, *label; };
constexpr ModPart kModParts[] = {{"arrows", "Route arrows"}, {"markers", "Map markers"}, {"threats", "Threat arrows"}, {"bars", "Enemy health bars"}, {"gamehud", "Game HUD automatic"}};
const lh::Mod* betterLife() {
    for (const auto& m : g_lua.mods()) if (m->folder == "better-life") return m.get();
    return nullptr;
}
bool modPartOn(const char* key) {
    const lh::Mod* const mod = betterLife();
    if (!mod || !mod->on) return false;
    for (const ModPart& p : kModParts) {
        if (strcmp(p.key, key) != 0) continue;
        for (const lh::ModPage& page : mod->pages)
            for (const lh::Item& it : page.rows)
                if (it.kind == lh::Item::TOGGLE && it.label == p.label) return it.on && *it.on;
    }
    return false;
}
int* rowOf(int widget) {  // the row that has only "off" and ways of being on
    switch (widget) {
        case vhlayout::NAV: return &g_navWidget;
        case vhlayout::WANTED: return &g_wantedWidget;
        case vhlayout::WEAPON: return &g_weaponWidget;
        case vhlayout::MONEY: return &g_moneyWidget;
        case vhlayout::COMPASS: return &g_compassWidget;
        case vhlayout::MIRROR: return &g_mirrorWidget;
        case vhlayout::FLIGHT: return &g_flightWidget;
        case vhlayout::ACTION: return &g_actionWidget;
        case vhlayout::CABIN: return &g_cabinWidget;
        case vhlayout::CARRIED: return &g_carriedWidget;
        case vhlayout::CLOCK: return &g_clockWidget;
        case vhlayout::FINDS: return &g_findsWidget;
        case vhlayout::MINIMAP: return &g_minimap;
        case vhlayout::RADIO: return &g_radioWidget;
        case vhlayout::TRIP: return &g_tripWidget;
        default: return nullptr;
    }
}
bool partStands(int part) {
    const int widget = vhlayout::kParts[part].widget;
    if (widget < 0) return modPartOn(vhlayout::kParts[part].key);
    if (widget == vhlayout::WEATHER) return inGame();
    if (widget == vhlayout::SPEEDO) return g_wish.screen.dial;
    if (widget == vhlayout::STATUS) return g_status;
    const int* const row = rowOf(widget);
    return row && *row != 0;
}
void switchPart(int widget, bool on) {  // what is on already keeps the way it is on
    if (widget == vhlayout::WEATHER) g_widget = on ? g_widget | 1 : g_widget & 2;
    else if (widget == vhlayout::SPEEDO) g_wish.screen.dial = on;
    else if (widget == vhlayout::STATUS) g_status = on;
    else if (int* const row = rowOf(widget)) *row = on ? std::max(*row, 1) : 0;
    if (widget == vhlayout::COMPASS) g_streetNames = on ? std::max(g_streetNames, 1) : 0;  // one part: the compass and the streets
    if (widget == vhlayout::WANTED && !on) g_policeSight = 0;
}

// ---- taking it over ----
struct Handed { bool waits = false, places = false, kept = false; Choice choice{}; vhlayout::Spots spots{}; } g_handed;  // the rows are not put back yet
std::string g_partsWish;  // for Better Life: told as soon as it runs
struct Later { ULONGLONG at = 0; vhlayout::On on{}; std::string first; } g_standsLater;  // where they stood when it was taken over
std::string interfaceWords(const Choice& c) {
    std::string s = vhlayout::setOf(c) == vhlayout::OWN ? "own:" : std::string(vhlayout::kSets[vhlayout::setOf(c)].key) + ":";
    for (int i = 0; i < vhlayout::kPartCount; ++i) if (c[static_cast<size_t>(i)]) s += std::string(" ") + vhlayout::kParts[i].key;
    return s;
}
// Where each of these displays stands, x,y,w,h in parts of the screen: for the log and for the tests that compare it with the pages.
std::string standsWords(const vhlayout::On& on) {
    std::string s;
    for (int i = 0; i < kWidgets; ++i) {
        if (!on[static_cast<size_t>(i)]) continue;
        float x, y, w, h;
        widgetBox(i, x, y, w, h);
        char b[80];
        snprintf(b, sizeof b, " %s=%.4f,%.4f,%.4f,%.4f%s", vhplaces::kKeys[i], x, y, w, h, g_place[i].mid ? ",mid" : placed(i) && standsNow().own[static_cast<size_t>(i)] ? ",own" : "");
        s += b;
        if (!standsNow().on[static_cast<size_t>(i)]) s += ",waits";  // nothing to show just now (no music): it makes room for nobody yet
    }
    return s;
}
// What the interface is now, as a choice of the assistant.
Choice interfaceNow() {
    Choice c{};
    for (int i = 0; i < vhlayout::kPartCount; ++i) c[static_cast<size_t>(i)] = partStands(i);
    return c;
}
// Switches every display as CHOICE has it. PLACES: null, and everybody stays where he is; else each widget goes there (x below 0: where it
// stands by itself); one that is off keeps the place it had. The parts of Better Life are told to it; it is not switched on by this. Before
// the rows are back at the start it waits. KEPT: the choice was made from the interface that was here, so what is as chosen is not touched.
void takeInterface(const Choice& choice, const vhlayout::Spots* places, bool kept) {
    if (::g_restorePending) {
        g_handed.waits = true, g_handed.kept = kept, g_handed.choice = choice, g_handed.places = places != nullptr;
        if (places) g_handed.spots = *places;
        return;
    }
    g_handed.waits = false;
    const ByYourHand hand;  // the rows count as set by you: they are written, and the next start has them, too
    const vhlayout::On was = vhlayout::widgetsOf(interfaceNow());
    const bool leaves = kept && vhlayout::setOf(choice) == vhlayout::OWN;
    bool any = false;
    for (int i = 0; i < vhlayout::kPartCount; ++i) {
        const bool on = choice[static_cast<size_t>(i)];
        any = any || on;
        if (vhlayout::kParts[i].widget >= 0 && !(leaves && partStands(i) == on)) switchPart(vhlayout::kParts[i].widget, on);
    }
    for (const auto& [widget, row] : {std::pair<int, const bool*>{vhlayout::SPEEDO, &g_wish.screen.dial}, {vhlayout::STATUS, &g_status}})
        if (partStands(vhiface::partOfWidget(widget)) == choice[static_cast<size_t>(vhiface::partOfWidget(widget))])
            ::byYou(row);  // a mod had switched it on before: now you chose it, and it is saved as yours
    if (any) g_widgetsHidden = false;  // chosen to be seen
    // The game's own displays go in a moment: nothing makes room for its map first and jumps back then.
    g_mapGoes = choice[static_cast<size_t>(vhlayout::partOf("gamehud"))] ? GetTickCount64() + 8000 : 0;
    if (g_status || !any) g_modMeters = false;  // one home for the values of the mods
    if (!any) g_meters = g_tripWidget = 0;       // "Only the game's own": nothing of ours
    g_homesOnce = true;                          // the player has decided about the status
    if (places) {
        g_widgetPos = vhlayout::BY_ITSELF;
        const vhlayout::On on = vhlayout::widgetsOf(choice);
        vhlayout::On own{}, sure{}, all = on;
        vhlayout::Spots at = *places;
        std::string before;  // whoever misses his old arrangement finds it in the log
        for (int i = 0; i < kWidgets; ++i) {
            if (!placed(i)) continue;
            char b[64];
            if (g_place[i].mid) snprintf(b, sizeof b, " %s=mid,%.4f", vhplaces::kKeys[i], g_place[i].y);
            else snprintf(b, sizeof b, " %s=%.4f,%.4f", vhplaces::kKeys[i], g_place[i].x, g_place[i].y);
            before += b;
        }
        if (!before.empty()) logLine(("VINCO: interface: places of yours until now:" + before).c_str());
        for (int i = 0; i < kWidgets; ++i) {
            const size_t k = static_cast<size_t>(i);
            const bool here = placed(i);
            const vhlayout::Spot stood{g_place[i].x, g_place[i].y, g_place[i].mid};
            if (vhiface::partOfWidget(i) < 0) {  // the story values, the mod meters and the trip computer are nothing to choose there: they stay
                all[k] = widgetChosen(i), own[k] = sure[k] = here, at[k] = stood;
                continue;
            }
            if (!on[k]) continue;
            own[k] = at[k].x >= 0.f && at[k].y >= 0.f;
            sure[k] = own[k] && here && was[k] && vhiface::samePlace(at[k], stood);  // where you had it: it stays there
            if (!sure[k]) g_place[i] = own[k] ? Place{std::min(at[k].x, 1.f), std::min(at[k].y, 1.f), at[k].mid} : Place{};
        }
        standsAgain();
        // The assistant had no real sizes: one that lies on another now stands by itself after all. The game's own minimap goes with "gamehud".
        const vhlayout::Ground ground{gameMapShown() && !choice[static_cast<size_t>(vhlayout::partOf("gamehud"))], vhlayout::BY_ITSELF, g_speedoPos, false, false, g_navLook};
        const vhlayout::On stays = vhlayout::keepsPlace(all, standsNow().size, ground, own, at, sure);
        std::string back;
        for (int i = 0; i < kWidgets; ++i) {
            const size_t k = static_cast<size_t>(i);
            if (!own[k] || stays[k] || !on[k] || sure[k]) continue;
            g_place[i] = Place{};
            back += (back.empty() ? "" : ", ") + std::string(kWidgetNames[i]);
        }
        if (!back.empty()) logLine(("VINCO: interface: lay on another, so back to the place of its own: " + back).c_str());
    }
    standsAgain(), savePlaces();
    // The page showed each part as it was: what is off there is meant to be off.
    g_partsWish.clear();
    for (const ModPart& p : kModParts)
        g_partsWish += std::string(g_partsWish.empty() ? "{" : ",") + "\"" + p.key + "\":" + (choice[static_cast<size_t>(vhlayout::partOf(p.key))] ? "true" : "false");
    for (const char* const key : {"weather", "status"})  // displays of the menu that a part of Better Life would switch on again at every start
        if (!choice[static_cast<size_t>(vhlayout::partOf(key))]) g_partsWish += std::string(",\"") + key + "\":false";
    g_partsWish += "}";
    logLine(("VINCO: interface: taken over: " + interfaceWords(choice) + (places ? ", with its places" : "") + (kept ? ", from the one that was here" : "")).c_str());
    g_standsLater = {GetTickCount64() + 10000, vhlayout::widgetsOf(choice), standsWords(vhlayout::widgetsOf(choice))};
    logLine(("VINCO: interface: stands:" + g_standsLater.first).c_str());
}
// Ten seconds on, with the mods running and the game's own displays away: is everything still where the pages had it?
void standsStill() {
    if (!g_standsLater.at || GetTickCount64() < g_standsLater.at) return;
    g_standsLater.at = 0;
    if (releaseTestRuns()) return;  // it takes one set after the other
    const std::string now = standsWords(g_standsLater.on);
    logLine(("VINCO: interface: stands, 10 s later:" + (now == g_standsLater.first ? std::string(" the same") : now)).c_str());
}
void tellBetterLife() {
    if (g_partsWish.empty()) return;
    const lh::Mod* const mod = betterLife();
    static ULONGLONG since = 0;
    if (!since) since = GetTickCount64();
    if (mod && mod->on) {
        g_lua.event("interface", g_partsWish);
        logLine(("VINCO: interface: told to Better Life: " + g_partsWish).c_str());
        g_partsWish.clear(), since = 0;
    } else if (GetTickCount64() - since > 20000 && since != 1) {
        if (g_partsWish.find("true") == std::string::npos) return g_partsWish.clear();  // nothing of it was chosen: whoever switches it on later has it as it comes
        since = 1;  // said once; it hears of it when it is switched on
        logLine("VINCO: interface: Better Life is off: arrows, markers and the game's own displays stay as they are");
    }
}
// How the player's life begins (launch_life.h, life_*): told to Better Life once, as soon as it runs, in this session or a later one. The
// number goes with it: should the file not be writable afterwards, Better Life knows that it has done this one already.
struct LifeWish { int apply = 0; std::string say; } g_lifeWish;
void readLifeWish() {
    const vhiface::Ini ini = vhlaunch::readIni();
    const auto of = [&](const char* key) { const auto it = ini.find(key); return it == ini.end() ? std::string() : it->second; };
    const int apply = vhiface::count(ini, "life_apply");
    const std::string style = of("life");
    if (!apply || apply == vhiface::count(ini, "life_applied") || (style != "creator" && style != "roleplay")) return;
    g_lifeWish = {apply, "{\"style\":\"" + style + "\",\"start\":" + (of("life_start") == "1" ? "true" : "false") + ",\"replace\":" + (of("life_replace") == "1" ? "true" : "false") + ",\"n\":" + std::to_string(apply) + "}"};
}
void tellLife() {
    if (!g_lifeWish.apply || !inGame()) return;
    const lh::Mod* const mod = betterLife();
    if (!mod || !mod->on) return;
    g_lua.event("life_choice", g_lifeWish.say);
    logLine(("VINCO: setup: told to Better Life: " + g_lifeWish.say).c_str());
    if (!vhlaunch::changeIni({{"life_applied", std::to_string(g_lifeWish.apply)}})) logLine("VINCO: setup: VINCO_Launch.ini cannot be written: Better Life is told again at the next start");
    g_lifeWish = {};
}
// The designs, chosen on the assistant's page or put back by SETTINGS > Designs. A display that this design is nothing for keeps what it has.
void takeDesigns(const vhdesigns::Pick& p) {
    const ByYourHand hand;
    if (p.all >= 0) {
        for (int i = 0; i < kWidgets; ++i) setDesign(i, vhwlook::afterAll(i, p.all, designOf(i)));
        g_skinAll = p.all;
    }
    const auto one = [&](int k, int& row) { if (p.one[static_cast<size_t>(k)] >= 0) row = p.one[static_cast<size_t>(k)]; };
    one(vhdesigns::SPEEDO, g_speedoLook), one(vhdesigns::NAVI, g_navLook), one(vhdesigns::CROSS, g_crosshairLook), one(vhdesigns::TALK, vhpanels::g_look);
    if (p.all >= 0 && vhwlook::kAll[p.all].menu >= 0) vhtheme::skin() = vhwlook::kAll[p.all].menu;
    one(vhdesigns::SKIN, vhtheme::skin());
    standsAgain(), savePlaces(), saveTheme();
}
void readDesigns() {
    vhdesigns::Pick pick;
    int apply = 0;
    if (!vhdesigns::pending(vhlaunch::readIni(), pick, apply)) return;
    takeDesigns(pick);
    logLine(("VINCO: setup: designs: " + std::string(pick.all < 0 ? "one by one" : vhwlook::kAll[pick.all].key) + " taken over").c_str());
    if (!vhlaunch::changeIni({{"design_applied", std::to_string(apply)}})) logLine("VINCO: setup: VINCO_Launch.ini cannot be written: the designs are taken over again at the next start");
}
// The assistant ran before the game and left its answer in VINCO_Launch.ini (interface_file.h, hud_*): it counts once, and hud_applied
// says so there. What was not put by hand in the assistant stands by itself: that is how its page showed it.
void readWish() {
    static bool looked = false;
    if (looked || !(vhlaunch::g_pagesDone || vhlaunch::g_threadDone)) return;  // the assistant may still be open
    looked = true;
    readLifeWish();
    readDesigns();  // before the displays: how large the navigation is hangs on its look
    const vhiface::Interface in = vhiface::read(vhlaunch::readIni());
    if (!vhiface::pending(in)) return;
    vhlayout::Spots places{};
    for (size_t k = 0; k < places.size(); ++k) places[k] = in.moved[k] ? in.spots[k] : vhlayout::Spot{-1.f, -1.f};
    takeInterface(in.choice, &places, in.kept);
    if (!vhlaunch::changeIni({{"hud_applied", std::to_string(in.apply)}})) logLine("VINCO: interface: VINCO_Launch.ini cannot be written: the setup is taken over again at the next start");
}

// ---- once for an older file ----
void centreOnce() {
    g_centredOnce = true;
    const Stands s = standsNow();
    std::string moved;
    for (int i = 0; i < kWidgets; ++i) {
        float x, y, w, h;
        if (!placed(i) || g_place[i].mid || !vhlayout::spotOf(i, s.stacks, s.size, s.ground).mid) continue;
        widgetBox(i, x, y, w, h);
        if (!vhlayout::nearMid(g_place[i].x, w)) continue;
        char b[80];
        snprintf(b, sizeof b, "%s%s (its middle was at %.3f)", moved.empty() ? "" : ", ", kWidgetNames[i], g_place[i].x + w / 2);
        moved += b, g_place[i].x = vhlayout::midX(w), g_place[i].mid = true;
    }
    if (moved.empty()) return;
    standsAgain(), savePlaces();
    logLine(("VINCO: widgets: centred, once: " + moved).c_str());
}
// A mod sets values and there is no display for them: the status it is, not a box of its own. Once; whoever switches it off again has it off.
void homeForValues() {
    static ULONGLONG since = 0;
    if (g_homesOnce || g_status || g_modMeters || g_ownValues.now() || vhmeter::all().empty() || !playing() || releaseTestRuns()) return void(since = 0);
    const ULONGLONG now = GetTickCount64();
    if (!since) since = now;
    if (now - since < 3000) return;  // the mod may still say that it shows them itself
    {
        const ByYourHand hand;  // written like a switch of yours, or it would be off again at the next start
        g_status = g_homesOnce = true;
        ::byYou(&g_status);
    }
    savePlaces();
    logLine("VINCO: widgets: a mod sets values: the Status widget is on, once");
    notify("The Status widget is on: it shows the values of your mods. ME > View > Status widget switches it off");
}
void interfaceTick() {
    if (::g_restorePending || g_widgetFile.unread()) return;
    if (!g_centredOnce) centreOnce();  // before the assistant's answer: its pages show an older arrangement centred already
    readWish();
    if (g_handed.waits) takeInterface(g_handed.choice, g_handed.places ? &g_handed.spots : nullptr, g_handed.kept);
    homeForValues();
    tellLife();  // first: the displays the player chose count over those of a ready-made choice
    tellBetterLife();
    standsStill();
}
}  // namespace vhgs
