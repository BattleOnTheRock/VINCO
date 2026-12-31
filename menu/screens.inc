// Screens of the mods (2026-12-24), the game's side: reads the moment for screens_core.h, gives it keys and mouse, draws it
// (screens_small.h, screens_look.h) with the pictures of the libraries, and tells the mods which screens of the game open and close.
// Included by menu.cpp after esc_menu.inc.
//
// Nothing can stay blocked: keyboard, mouse and pad are kept from the game for 400 ms at a time and asked for again in every tick, as the
// page over the pause menu does it. If the script stands still under a screen of the game, the picture goes after half a second by
// itself, the keys are the game's again, and the thread of esc_menu.inc gives the pointer back (watch). The file VINCO_NoLaunch.txt
// keeps these away as well.
//
// Leaving one that lies over the game's shop also has to close the shop. No call of the game that does it is known, so the game's own
// pause key is pressed, the way the pause page ends the pause. Whether a shop takes it was not known when this was written: the line
// "screens: the game's shop_menu went after N ms" or "did NOT go" says so, and the release test's part "screens" measures it.
namespace vhscreens {
using namespace vhscreen;
constexpr uint32_t kHoldMs = 400;
std::mutex g_keyLock;
std::vector<int> g_keys;
std::vector<vhbag::Press> g_rawKeys;          // the same as they are, for the inventory
std::atomic<bool> g_bagUp{false};
std::atomic<int> g_padWay{0};                // the direction of the pad that is held
vhmenukeys::OpeningKey g_opening;            // onKey and the script run on one thread
std::atomic<ULONGLONG> g_seen{0};            // the last frame with one of ours
std::atomic<bool> g_pointer{false};          // the pointer is ours
std::atomic<int> g_leftBy{0};                // for the release test: how often the game's key was pressed for the last one
int g_testStars = -1;                        // the release test's own stars
bool g_testSeen = true;                      // and whether an officer sees the player with them
void logTo(const std::string& s) {
    static int logs = 0;
    if (++logs <= 400) logLine(("VINCO: screens: " + s).c_str());
}

// ---- keys -----------------------------------------------------------------------------------------------------------------
int keyFor(int vk, bool* held) {
    const auto again = [held](int k) { return *held = true, k; };
    if (vk >= '0' && vk <= '9') return K_0 + (vk - '0');
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return K_0 + (vk - VK_NUMPAD0);
    switch (vk) {
        case VK_UP: case 'W': case VK_GAMEPAD_DPAD_UP: return again(K_UP);
        case VK_DOWN: case 'S': case VK_GAMEPAD_DPAD_DOWN: return again(K_DOWN);
        case VK_LEFT: case 'A': case VK_GAMEPAD_DPAD_LEFT: return again(K_LEFT);
        case VK_RIGHT: case 'D': case VK_GAMEPAD_DPAD_RIGHT: return again(K_RIGHT);
        case VK_RETURN: case VK_SPACE: case VK_GAMEPAD_A: return K_ENTER;
        case VK_ESCAPE: case VK_BACK: case VK_GAMEPAD_B: return K_BACK;
        case VK_ADD: case VK_OEM_PLUS: return again(K_PLUS);
        case VK_SUBTRACT: case VK_OEM_MINUS: return again(K_MINUS);
        case VK_TAB: case VK_GAMEPAD_Y: return K_NEXT;
        case VK_PRIOR: return again(K_PAGE_UP);
        case VK_NEXT: return again(K_PAGE_DOWN);
        case VK_HOME: return K_FIRST;
        case VK_END: return K_LAST;
        case 'Q': case VK_GAMEPAD_LEFT_SHOULDER: return K_GROUP_BEFORE;
        case 'E': case VK_GAMEPAD_RIGHT_SHOULDER: return K_GROUP_AFTER;
        default: return 0;
    }
}
bool onKey(int vk, bool repeat, DWORD code, BYTE scan) {  // CODE, SCAN: what Windows calls it, for the letter it writes. True: the key is ours. While one of ours is up that is every key but the one that opens the menu
    bool held = false;
    const auto down = [](int key) { return keyDownRaw(key); };
    const bool bag = g_up && g_bagUp;
    vhbag::Press p{vk, repeat, down(VK_SHIFT), down(VK_CONTROL), {}};
    switch (g_opening.press(vk, repeat, g_up, bag && g_screens.bag().typing(), bag ? vhbag::keyOf(p, &held) != vhbag::B_NONE : keyFor(vk, &held) != 0)) {
        case vhmenukeys::OpeningKey::CLOSES: g_screens.close(std::string(g_screens.key())); return true;  // with the next tick, as the mod itself would
        case vhmenukeys::OpeningKey::HELD: return true;
        default: break;
    }
    held = false;
    if (!g_up) return false;
    if (bag) {
        if (code && !p.pad() && !(p.ctrl && !down(VK_MENU))) p.text = typedUtf8(code, scan);
        std::lock_guard<std::mutex> lock(g_keyLock);
        if (g_rawKeys.size() < 16) g_rawKeys.push_back(std::move(p));
        if (vk >= VK_GAMEPAD_DPAD_UP && vk <= VK_GAMEPAD_DPAD_RIGHT) g_padWay = vk;
        return true;
    }
    const int k = keyFor(vk, &held);
    if (k && (!repeat || held)) {
        std::lock_guard<std::mutex> lock(g_keyLock);
        if (g_keys.size() < 16) g_keys.push_back(k);
        if (held && vk >= VK_GAMEPAD_DPAD_UP && vk <= VK_GAMEPAD_DPAD_RIGHT) g_padWay = vk;
    }
    return true;
}
bool anyHeld() {
    if (vhpad::g_held) return true;
    for (const int vk : {VK_LBUTTON, VK_RBUTTON, VK_RETURN, VK_SPACE, VK_ESCAPE, VK_BACK}) if (keyDownRaw(vk)) return true;
    return false;
}
// The pad sends a held direction once: it counts again as in the menu.
void padAgain(ULONGLONG now, Input& in) {
    static vhmenukeys::Repeat again;
    static int was = 0;
    const int way = g_padWay;
    if (!way) return void(was = 0);
    if (!vhpad::held(way)) return again.change(true), g_padWay = 0, void(was = 0);
    if (was != way) again.change(false), again.ask(true, now), was = way;
    else if (bool held = false; again.ask(false, now)) in.keys.push_back(keyFor(way, &held)), in.raw.push_back({way, true, false, false, {}});
}

// ---- the moment ------------------------------------------------------------------------------------------------------------
const char* danger(bool fresh) {  // FRESH: nothing of before counts, one is about to open
    static int health = 0;
    static bool armed = false, foes = false;
    static ULONGLONG foesAt = 0;
    const Ped p = me();
    if (!p.valid()) return nullptr;
    if (const char* const end = vhgs::theEnd()) return end;
    if (PED::IS_PED_SHOOTING(p) || PED::IS_PED_IN_MELEE_COMBAT(p)) return "you are fighting";
    const ULONGLONG now = GetTickCount64();
    if (now - foesAt >= 500) {
        foesAt = now, foes = false;
        static std::vector<Entity> near_;
        vhgs::nearbyPeopleShared(25.f, 24, &near_);
        for (const Entity& e : near_) foes = foes || PED::IS_PED_IN_COMBAT(Ped(e), p);
        near_.clear();
    }
    if (foes) return "somebody fights you";
    const bool own = fresh || g_screens.actedLately();  // a mod has just done something for the player: what changes now may come from it
    const int h = ENTITY::GET_ENTITY_HEALTH(p);
    const bool gun = WEAPON::IS_PED_ARMED(p, 7) != FALSE, hurt = !own && h < health - 3, drawn = !own && gun && !armed;
    health = h, armed = gun;
    return hurt ? "you were hurt" : drawn ? "you have drawn a weapon" : nullptr;
}
const char* wanted() {
    const Ped p = me();
    return g_testStars > 0 || (p.valid() && PLAYER::GET_PLAYER_WANTED_LEVEL(p) > 0) ? "you are wanted" : nullptr;
}
// Does an officer have the player in sight? As the widget "Police sight" counts it (wanted_widget.inc). When nobody can tell, somebody does.
bool seenByPolice(bool fresh) {
    if (g_testStars > 0) return g_testSeen;
    static ULONGLONG at = 0, listed = 0;
    static bool seen = true;
    static std::vector<Entity> people;
    const ULONGLONG now = GetTickCount64();
    if (!fresh && now - at < 250) return seen;
    at = now;
    const Ped p = me();
    if (!p.valid()) return seen = true;
    if (fresh || now - listed >= 1000) listed = now, people.clear(), vhgs::nearbyPeopleShared(90.f, 32, &people);
    const Vector3 me_ = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    seen = false;
    int asked = 0;
    for (const Entity& e : people) {
        if (seen || asked >= 8) break;
        if (!ENTITY::DOES_ENTITY_EXIST(e) || ENTITY::IS_ENTITY_DEAD(e) || !policePed(e) || isGuard(e)) continue;
        ++asked;
        const Vector3 o = ENTITY::GET_ENTITY_COORDS(e, FALSE), f = ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
        const float dx = me_.x - o.x, dy = me_.y - o.y, d = std::sqrt(dx * dx + dy * dy);
        seen = (d < 3.f || dx * f.x + dy * f.y > 0.26f * d) && ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(e, p, TRUE, FALSE);
    }
    return seen;
}
const char* scene(const Def& d) {
    if (!me().valid() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) return "the game is loading";
    if (CAM::IS_SCREEN_FADED_OUT()) return "the picture is black";
    // A page of the game's pause menu, or the start of the game. Under a shop's screen the game may stand still, so its pause alone says nothing there.
    for (const uint32_t part : {vhstate::kHudPauseMenu, vhstate::partHash("map"), vhstate::partHash("settings_menu"), vhstate::partHash("saveload_menu")})
        if (vhgs::hudShown(part) == 1) return "a page of the game's pause menu is open";
    if (!d.over.empty()) return nullptr;  // the camera and the pause belong to the shop
    if (vhgs::readScreen()) return "a screen of the game is open";
    // A mod turns its own camera to the player's figure or to the thing it shows: only these two looks may have one.
    if (d.look != MIRROR && d.look != CASE && vhgs::sceneRuns() && !vhgs::onlyFilmed()) return "a scene runs";
    if (const Vehicle v = myVehicle(); v.valid() && !(d.look == BAG && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()) && ENTITY::GET_ENTITY_SPEED(v) > 1.5f && !d.anytime) return "you are on the road";
    return nullptr;
}
float letters() {  // the player's text size of the panels: the card and the strip grow with it
    static const float kSize[4] = {0.9f, 1.f, 1.15f, 1.3f};
    return kSize[std::clamp(vhpanels::g_textSize, 0, 3)];
}
Signs signs(const Def* d, bool fresh) {
    Signs s;
    s.now = GetTickCount64();
    s.window = g_windows, s.size = letters();
    s.all = g_all, std::copy(std::begin(g_on), std::end(g_on), std::begin(s.on));
    s.menu = g_open || g_arrange;
    s.shown = [](const std::string& part) { return vhgs::hudShown(vhstate::partHash(part)); };
    s.held = anyHeld();
    if (!d) return s;
    s.emergency = vhesc::emergency();  // looks at the disk every two seconds: only while a screen is up or one is asked for
    s.mission = vhgs::missionMayRun();
    s.question = vhesc::question();
    if (d->question) {
        const vhnote::Ask* const ask = vhpanels::g_notes.current();
        s.asked = ask && !(ask->kind == vhnote::TALK && ask->options.empty()), s.phone = vhphoneui::onScreen().w > 0.f;
    }
    s.scene = scene(*d);
    s.danger = d->anytime ? vhgs::theEnd() : danger(fresh);
    s.wanted = d->anytime ? nullptr : wanted();
    if (s.wanted && d->hidden) s.seen = seenByPolice(fresh);
    if (d->look == BAG) s.front = gameInFront();
    return s;
}
bool open(const std::string& key, const std::string& path, bool alone, std::string* why) {
    std::string own;
    const Def* const d = g_screens.def(key);
    const bool here = g_screens.up() && g_screens.key() == key;
    const bool ok = g_screens.open(key, path, signs(d, !here), &own, alone);
    if (!ok) {
        static std::map<std::string, std::string> told;  // each reason once in a row
        if (told[key] != own) told[key] = own, logTo("\"" + key + "\" stays shut: " + own);
        if (why) *why = own;
    } else if (!here || g_keyNow) g_opening.opened(g_keyNow);
    return ok;
}

// ---- the game's own screens --------------------------------------------------------------------------------------------------
bool partsNow(std::vector<std::string>* names) {
    std::vector<uint32_t> up;
    if (!vhgs::ready() || !vhstate::partsShown(vinco::image::copyOut, vhgs::at(0), up)) return false;
    if (names) for (const uint32_t h : up) names->push_back(vhstate::partName(h));
    return true;
}
std::map<std::string, ULONGLONG> g_partSince;  // open now, since when
void tellParts(ULONGLONG now) {  // the event "game_screen"
    static ULONGLONG next = 0;
    static std::set<std::string> logged;
    if (now < next || luaRests()) return;
    next = now + 50;
    // Twenty times a second, and almost always the same parts as before: then no name is built and nothing is compared.
    static std::vector<uint32_t> parts, before;
    static bool known = false;
    if (!vhgs::ready() || !vhstate::partsShown(vinco::image::copyOut, vhgs::at(0), parts)) return;
    if (known && parts == before) return;
    known = true, before = parts;
    std::vector<std::string> up;
    for (const uint32_t h : parts) up.push_back(vhstate::partName(h));
    std::vector<std::pair<std::string, bool>> changes;
    for (auto it = g_partSince.begin(); it != g_partSince.end();)
        if (std::find(up.begin(), up.end(), it->first) == up.end()) changes.push_back({it->first, false}), it = g_partSince.erase(it);
        else ++it;
    for (const std::string& p : up) if (g_partSince.emplace(p, now).second) changes.push_back({p, true});
    for (const auto& [name, open_] : changes) {
        if (logged.size() < 60 && logged.insert(name + (open_ ? "+" : "-")).second) logTo("the game's " + name + (open_ ? " opened" : " closed"));  // each one once
        g_lua.event("game_screen", "{\"name\":\"" + name + "\",\"open\":" + (open_ ? "true" : "false") + "}");
    }
}
// The game's key, on the key thread of game_bridge.inc. Pressed only while the game's screen is there; the second time only if it still is.
void askGameToGo(const std::string& over) {
    const uint32_t part = vhstate::partHash(over);
    std::string why;
    g_leftBy = 0;
    // The cash machine is left with the key for back; the pause key opened the pause menu over it, and with that gone the machine was there again (2026-12-29).
    const int back = over == "atm" ? vhgame::keyNamed(0) : 0;
    const bool begun = vhgame::begin([part, over, back, pause = vhgame::keyOf(vhgame::PAGE_PAUSE)] {
        const auto gone = [part](ULONGLONG ms) {
            for (const ULONGLONG from = GetTickCount64(); !vhgame::g_keysStop && GetTickCount64() - from < ms; Sleep(16)) if (vhgs::hudShown(part) == 0) return true;
            return vhgs::hudShown(part) == 0;
        };
        for (int i = 0; back && i < 3 && vhgs::hudShown(part) == 1 && !vhgame::asksSomething(); ++i) {
            if (!vhgame::press(back)) return;
            ++g_leftBy;
            if (gone(900)) return;
        }
        for (int i = 0; !back && i < 2 && vhgs::hudShown(part) == 1 && !vhgame::asksSomething(); ++i) {
            if (!vhgame::press(pause)) return;
            ++g_leftBy;
            if (gone(1100)) break;
        }
        // The key opened the pause menu instead: it goes again, by the same key.
        if (vhgs::hudShown(vhstate::kHudPauseMenu) == 1) vhgame::logMenu("the pause key opened the pause menu over the game's " + over), vhgame::leavePages(pause);
    }, &why);
    if (!begun) logTo("the game's " + over + " was not asked to go: " + why);
}

// ---- drawing --------------------------------------------------------------------------------------------------------------
bool picture(const std::string& what, float x, float y, float w, float h) {  // places of the layout
    const float x0 = vhlaunchui::fitX(x), y0 = vhlaunchui::fitY(y);
    return vhpictures::draw(what, x0, y0, vhlaunchui::fitX(x + w) - x0, vhlaunchui::fitY(y + h) - y0, 0.f, 1.f);
}
vhlaunchui::Fit fitNow(const Def& d) { return vhscreen::fitOf(vhlaunch::windowWide(), d.look, g_screens.window(), g_screens.size()); }
// Where a result of the notifications stands beside the open window: its middle, its lower edge, how wide it may be (noteSpotOf).
void noteSpot(float* mid, float* floor, float* room) {
    const Def* const d = g_screens.current();
    if (!d) return;
    const NoteSpot s = noteSpotOf(g_screens.window(), g_screens.plan().panel, fitNow(*d), !g_screens.said().empty());
    *mid = vhpanels::g_look && g_screens.window() == W_CARD ? 440.f : s.mid, *floor = s.floor, *room = s.room;
}
void draw() {
    const Def* const d = g_screens.current();
    if (!d) return;
    const vhpanels::Drawing raw;
    if (!g_open) g_thumbPages.BeginFrame();
    const vhlaunchui::Canvas base = vhpanels::canvas();  // Fitting keeps its address
    const vhlaunchui::Fitting fit(base, fitNow(*d));
    if (d->look == BAG) return vhbag::paintBag(fit.fitted, g_screens.bag(), vhtheme::mode() == vhtheme::DARK, [](uint32_t c) { return vhtheme::colour(c); }, static_cast<float>(g_solid) / 10.f, vhgs::g_motion != 0, picture);
    paintScreen(fit.fitted, g_screens, vhtheme::mode() == vhtheme::DARK, [](uint32_t c) { return vhtheme::colour(c); }, static_cast<float>(g_solid) / 10.f, picture);
}

// ---- one tick ---------------------------------------------------------------------------------------------------------------
Input inputNow(ULONGLONG now, const Def* d, bool was) {
    static bool left = true, right = true;
    static int notches = 0;
    Input in;
    {
        std::lock_guard<std::mutex> lock(g_keyLock);
        in.keys.swap(g_keys), in.raw.swap(g_rawKeys);
    }
    const bool front = gameInFront(), l = front && keyDownRaw(VK_LBUTTON), r = front && keyDownRaw(VK_RBUTTON);
    if (!was) {  // what is down now was not meant for this page
        in.keys.clear(), in.raw.clear(), overlayTakeMouseWheel(), notches = 0, left = right = true, g_padWay = 0;
        return in;
    }
    padAgain(now, in);
    in.down = l, in.shift = front && keyDownRaw(VK_SHIFT), in.ctrl = front && keyDownRaw(VK_CONTROL);
    notches += overlayTakeMouseWheel();
    in.wheel = notches / WHEEL_DELTA, notches %= WHEEL_DELTA;
    if (float x, y; d && overlayMousePosition(&x, &y)) {
        vhlaunchui::Input at;
        at.mx = x, at.my = y, at = vhlaunchui::fitInput(at, fitNow(*d));
        in.mx = at.mx * kW, in.my = at.my * kH, in.known = true;
        in.click = l && !left, in.back = r && !right;
    }
    left = l, right = r;
    return in;
}
// "Games of one key": the menu goes on with the key the player began with.
void pressForYou(ULONGLONG now) {
    static uint64_t done = 0;
    static std::atomic<bool> on{false};
    const bool may = vhgs::g_keyGames == 1 && g_labsEnabled && vhgs::g_keyGame.up() && !g_open && !g_screens.up() && !myVehicle().valid() && now - vhgs::g_keyGame.began() < 8000;
    if (!may) return void(on = false);
    const int key = vhgs::g_keyGame.with();
    if (!key || key == VK_LBUTTON || done == vhgs::g_keyGame.began()) return;
    done = vhgs::g_keyGame.began(), on = true;
    if (!vhgame::begin([key] {
            int n = 0;
            for (; on && n < 70; ++n) {
                bool other = false;
                for (const int vk : {0x57, 0x41, 0x53, 0x44, VK_ESCAPE, VK_F4}) other = other || keyDownRaw(vk);
                if (other || !vhgame::press(key)) break;
                Sleep(45);
            }
            on = false;
            logTo("a game of one key: pressed " + std::to_string(n) + " times for you");
        }, nullptr)) on = false;
}
void tellMeals(ULONGLONG now) {  // the event "hand_meal"
    static vinco::gamehints::HandMeal meal;
    const auto e = meal.tick(now, vhgs::gameHints());
    if (!e.is) return;
    logTo("eaten from the hand: " + (e.what.empty() ? std::string("no name") : e.what) + (e.drink ? ", a drink" : ""));
    std::string what;
    for (const char c : e.what) if (static_cast<unsigned char>(c) >= 0x20 && c != '"' && c != '\\' && what.size() < 60) what += c;
    g_lua.event("hand_meal", "{\"kind\":\"" + std::string(e.drink ? "drink" : "food") + "\",\"what\":\"" + what + "\"}");
}
void frame() {
    static ULONGLONG last = 0, since = 0;
    static bool took = false, drawn = false;
    static std::string shown, over;
    static int times = 0;
    const ULONGLONG now = GetTickCount64();
    const float dt = last ? std::min(0.1f, static_cast<float>(now - last) / 1000.f) : 0.016f;
    last = now;
    tellParts(now);  // a mod may open one now
    if (!luaRests()) tellMeals(now);
    pressForYou(now);
    const bool was = g_screens.blocks();
    const Def* const d = g_screens.up() ? g_screens.current() : nullptr;
    const Input in = was ? inputNow(now, d, took) : Input{};
    const Signs s = signs(d, false);
    bool press = false;
    {
        const vhpanels::ByPlayer you;  // what a mod says now is the answer to the player
        press = g_screens.tick(dt, s, in);
    }
    const bool blocks = g_screens.blocks(), isUp = g_screens.up();
    g_up = isUp, g_bagUp = isUp && g_screens.current() && g_screens.current()->look == BAG;
    if (g_screens.key() != shown) {
        if (!shown.empty()) logTo("\"" + shown + "\" closed after " + vhesc::seconds(now - since) + (s.danger ? std::string(": ") + s.danger : s.wanted && s.seen ? std::string(": ") + s.wanted : s.scene ? std::string(": ") + s.scene : s.mission ? ": a mission" : ""));
        shown = g_screens.key(), since = now;
        if (const Def* const n = g_screens.current()) {
            over = n->over;
            const auto it = g_partSince.find(over);
            logTo("\"" + shown + "\" opened, " + lookWord(n->look) + ", " + (g_screens.window() == W_FULL ? "the full page" : g_screens.window() == W_STRIP ? "a strip" : "a card") + (over.empty() ? "" : ", over the game's " + over + (it == g_partSince.end() ? "" : ", " + std::to_string(now - it->second) + " ms after it")));
            danger(true);  // from here on: what changes
        }
    }
    if (const auto& l = g_screens.left(); l.times != times) {
        times = l.times;
        logTo("the game's " + l.over + (l.gone ? " went after " + std::to_string(l.ms) + " ms" : " did NOT go within " + std::to_string(l.ms) + " ms") + ", " + std::to_string(g_leftBy.load()) + " press(es) of its key");
    }
    if (blocks) {
        g_seen = now;
        blockGameInputFor(VH_BLOCK_KEYBOARD | VH_BLOCK_MOUSE | VH_BLOCK_PAD_NAV, kHoldMs);
        overlaySetMouseMode(true), g_pointer = true;  // again each tick: the overlay drops the wish whenever the game loses the focus
    } else if (took) {
        blockGameInputFor(0, 0);
        g_pointer = false;
        if (!g_open) {  // else our menu has them now
            overlaySetMouseMode(false);
            if (!press) vhpanels::keepClosingKey();  // the key that closed it does not reach the game
        }
    }
    if (press) askGameToGo(over);
    if (isUp) draw();
    else if (drawn && !g_open) g_thumbPages.ReleaseAll();  // nothing shows a preview any more
    took = blocks, drawn = isUp;
}
void watch() {  // from the thread of esc_menu.inc: the script stands still, so nobody else can give the pointer back
    if (!g_pointer || GetTickCount64() - g_seen < 600) return;
    g_pointer = false;
    if (!g_open) overlaySetMouseMode(false);
    blockGameInputFor(0, 0);
    logTo("the script stands still: keys and pointer are the game's again");
}
void shutdown() {
    g_screens.shutNow(GONE);
    g_up = false;
    if (g_pointer.exchange(false)) blockGameInputFor(0, 0), overlaySetMouseMode(false);
}
}  // namespace vhscreens
