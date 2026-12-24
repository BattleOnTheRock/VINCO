// Where the widgets stand, and which of them shows a value (2026-12-24): the rules of widget_layout.h, fed with what is on, how large it is
// and what else is on the screen. Included by game_state.inc inside vhgs, right after the widget sizes. Every widget says how large it is
// and gets its place here (standAt); homes() says who shows the time, the street and the other values that several of them know.
bool widgetChosen(int i);
bool widgetWanted(int i);
void widgetBox(int i, float& x, float& y, float& w, float& h);
bool gameMapShown();     // minimap_widget.inc: the game's own minimap is on the screen
void moneyNow();         // hud_widgets.inc: the money widget is to be seen for a moment
float roomOf(int i);     // more_widgets.inc: how high this one can get, 0: as high as it is now
bool storyInStatus();    // below: the story values are part of the status
bool missionMayRun();    // hud_scene.inc: a mission runs, or the game does not say
extern bool g_status, g_widgetsHidden;
extern int g_wantedWidget, g_compassWidget, g_streetNames, g_speedoPos, g_speedoLook;
extern bool g_mapLine, g_mapTurn, g_limitSign, g_warnLights;
struct Stands {
    vhlayout::On on{}, stacks{}, own{};  // what is drawn over the game; of that what stands by itself; and what stands where you put it
    vhlayout::Sizes size{}; // as large as it can get, for the ones above and below it
    vhlayout::Ground ground;
    vhlayout::Show home{};
    vhlayout::Spots aside{};  // how far it stands from its usual place, because another has that
    ULONGLONG at = 0, looked = 0;
} g_stands;
static_assert(static_cast<int>(vhlayout::kCount) == kWidgets && static_cast<int>(vhlayout::MINIMAP) == W_MINIMAP && static_cast<int>(vhlayout::RADIO) == W_RADIO, "widget_layout.h counts as the menu does");
bool g_measuring = false;  // only the sizes are asked: a place would ask for the sizes again
void standsAgain() {  // something was moved or switched: the next one who asks gets the new places
    if (!::g_arrange || ::g_arrangeHeld < 0) g_stands.at = g_stands.looked = 0;
}
ULONGLONG g_mapGoes = 0;  // until then the game's own minimap counts as gone: the mod that hides it has been asked to, or is just starting
vhlayout::Spot ownSpot(int i, float w) { return {g_place[i].mid ? vhlayout::midX(w) : g_place[i].x, g_place[i].y, g_place[i].mid}; }

const Stands& standsNow() {
    Stands& s = g_stands;
    const ULONGLONG now = GetTickCount64();
    if (g_measuring || (s.looked == now && s.at)) return s;
    s.looked = now;
    if (s.at && ::g_arrange && ::g_arrangeHeld >= 0) return s;  // while one is in hand the others keep still
    vhlayout::On on{}, own{};
    bool any = false;
    for (int i = 0; i < kWidgets; ++i) {
        const size_t k = static_cast<size_t>(i);
        on[k] = widgetChosen(i), own[k] = placed(i);
        any = any || widgetWanted(i);
    }
    const vhlayout::On chosen = on;
    if (!any && ::g_arrange) on.fill(true);  // the arrange screen shows all of them then
    else if (!::g_arrange) on[vhlayout::WEATHER] = inGame();
    const bool mission = missionMayRun(), map = gameMapShown() && (mission || now >= g_mapGoes);
    static vhlayout::MapBack back;
    const bool mapBack = back.step(map, mission, now) && !::g_arrange;
    const vhlayout::Ground ground{map, g_widgetPos, g_speedoPos};
    if (s.at && now - s.at < 250 && on == s.on && ground.gameMap == s.ground.gameMap && ground.weather == s.ground.weather && ground.speedo == s.ground.speedo && !::g_arrange) return s;
    s.at = now, s.on = on, s.ground = ground;
    vhlayout::On shows = chosen;  // who has a value: what is on by its row, in the game
    shows[vhlayout::WEATHER] = inGame();
    shows[vhlayout::WANTED] = g_wantedWidget != 0;
    shows[vhlayout::SPEEDO] = chosen[vhlayout::SPEEDO] && g_speedoLook == 0;  // the simple line knows neither the tank nor the limit
    s.home = vhlayout::homes(shows, !storyInStatus(), g_streetNames != 0);    // before the sizes: a line that is not there takes no room
    vhlayout::Spots places{};
    g_measuring = true;
    for (int i = 0; i < kWidgets; ++i) {
        const size_t k = static_cast<size_t>(i);
        float x, y, w = 0.f, h = 0.f;
        widgetBox(i, x, y, w, h);
        s.size[k] = {w, std::max(h, roomOf(i))};
        if (!own[k]) continue;
        places[k] = vhlayout::whole(ownSpot(i, w), s.size[k]);
        if (mapBack && !places[k].mid && vhlayout::onGameMap(places[k].x, places[k].y, w, s.size[k].h)) own[k] = false;
    }
    g_measuring = false;
    s.own = own;
    for (size_t k = 0; k < on.size(); ++k) s.stacks[k] = on[k] && !own[k];
    const vhlayout::Spots all = vhlayout::settle(on, s.size, ground, own, places);
    for (int i = 0; i < kWidgets; ++i) {
        const size_t k = static_cast<size_t>(i);
        const vhlayout::Spot by = vhlayout::spotOf(i, s.stacks, s.size, ground);
        s.aside[k] = own[k] ? vhlayout::Spot{} : vhlayout::Spot{all[k].x - by.x, all[k].y - by.y};
    }
    return s;
}
const vhlayout::Show& homes() { return standsNow().home; }
// Where widget I stands, W wide and H high: where it was put, else (or without OWN) where it stands by itself. Always on the screen.
vhlayout::Spot spotNow(int i, float w, float h, bool own = true) {
    if (g_measuring) return {};
    const Stands& s = standsNow();
    vhlayout::Spot at;
    if (own && placed(i) && (s.own[static_cast<size_t>(i)] || ::g_arrange)) at = ownSpot(i, w);
    else {
        vhlayout::Sizes size = s.size;
        size[static_cast<size_t>(i)] = {w, h};
        at = vhlayout::spotOf(i, s.stacks, size, s.ground);
        at.x += s.aside[static_cast<size_t>(i)].x, at.y += s.aside[static_cast<size_t>(i)].y;
    }
    at.x = std::clamp(at.x, 0.f, std::max(0.f, 1.f - w)), at.y = std::clamp(at.y, 0.f, std::max(0.f, 1.f - h));
    return at;
}
void standAt(int i, float w, float h, float& x, float& y) {
    const vhlayout::Spot at = spotNow(i, w, h);
    x = at.x, y = at.y;
}

// The first free height for something X..X+W wide and H high, from Y downwards: under the widgets that are on, but for BUT.
float underWidgets(float x, float y, float w, float h, int but = -1) {
    for (int round = 0; round < kWidgets && !g_widgetsHidden; ++round) {
        bool free = true;
        for (int i = 0; i < kWidgets && free; ++i) {
            float bx, by, bw, bh;
            if (i == but || !g_stands.on[static_cast<size_t>(i)]) continue;
            widgetBox(i, bx, by, bw, bh);
            if (bx < x + w && x < bx + bw && by < y + h && y < by + bh) free = false, y = by + bh + 0.006f;
        }
        if (free) break;
    }
    return y;
}

// ---- What a mod asks: is there a display of the menu for this value? (vh.shown) ----
// A mod can say two things the menu does not know by itself. They count for two seconds, so nothing stays behind when the mod goes.
struct Told { bool yes = false; ULONGLONG at = 0; bool now() const { return yes && at && GetTickCount64() - at < 2000; } };
Told g_beltOpen, g_ownValues;  // the belt is not fastened; a mod shows the values of the mods itself
// 1: the menu shows it, 0: it does not, -1: there is no such value. AT: the widget that does, or -1. TELL: 0, 1, or -1 for only asked.
int valueShown(const std::string& what, int tell, int* at) {
    if (what == "belt" && tell >= 0) g_beltOpen = {tell == 1, GetTickCount64()};
    if (what == "values" && tell >= 0) g_ownValues = {tell == 1, GetTickCount64()};
    if (what == "money" && tell == 1) moneyNow();
    const auto on = [](int i) { return widgetChosen(i) && (i != vhlayout::WEATHER || inGame()); };
    const bool dial = on(vhlayout::SPEEDO) && g_speedoLook == 0, compass = on(vhlayout::COMPASS), map = on(vhlayout::MINIMAP);
    int who = -1;
    const auto first = [&who](bool yes, int i) { if (who < 0 && yes) who = i; };
    if (what == "speed") first(on(vhlayout::SPEEDO), vhlayout::SPEEDO);
    else if (what == "fuel") first(dial, vhlayout::SPEEDO);
    else if (what == "belt") first(dial && g_warnLights, vhlayout::SPEEDO);
    else if (what == "speed_limit") first(dial && g_limitSign, vhlayout::SPEEDO);
    else if (what == "money") first(on(vhlayout::MONEY), vhlayout::MONEY);
    else if (what == "stars") first(g_wantedWidget != 0, vhlayout::WANTED), first(on(vhlayout::STATUS), vhlayout::STATUS);
    else if (what == "ammunition") first(on(vhlayout::WEAPON), vhlayout::WEAPON);
    else if (what == "weather") first(on(vhlayout::WEATHER), vhlayout::WEATHER);
    else if (what == "time") first(on(vhlayout::CLOCK), vhlayout::CLOCK), first(on(vhlayout::WEATHER), vhlayout::WEATHER), first(g_compassWidget != 0, vhlayout::COMPASS);
    else if (what == "street") first(compass && g_streetNames != 0, vhlayout::COMPASS), first(map && g_mapLine, vhlayout::MINIMAP);
    else if (what == "turn") first(on(vhlayout::NAV), vhlayout::NAV), first(map && g_mapTurn, vhlayout::MINIMAP);
    else if (what == "health" || what == "stamina") first(on(vhlayout::STATUS), vhlayout::STATUS);
    else if (what == "values") first(on(vhlayout::STATUS), vhlayout::STATUS), first(on(vhlayout::MOD_METERS), vhlayout::MOD_METERS);
    else return *at = -1, -1;
    return *at = who, who >= 0 ? 1 : 0;
}
