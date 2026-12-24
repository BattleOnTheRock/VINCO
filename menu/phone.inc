// Phone apps (2026-12-22), the game's side: our home screen (phone_core.h) over the glass of the phone the character holds.
// Included by menu.cpp after notes.inc.
//
// The game's phone is not replaced: its calls start story missions, so its script, its key and its own apps are left alone.
// But one phone at a time (2026-12-22): while ours is open the handset is not drawn, and it is back the moment ours shuts.
// While it has been out for a moment, one key opens our apps. They shut at once when anything about the game's phone changes
// (a call comes in, it is put away), when a question of a mod opens, in a scene, on a borrowed body and while you drive.
// While they are open, keyboard and mouse are ours frame by frame, so nothing can stay blocked.
//
// What the game says of the phone: _0xA0567FFC02A30D36(ped), -1 when it is put away (seen in the game).
// Every other value is written to the log the first time; the release test's part "phone" collects them. Untested in the game.
namespace vhphoneui {
using vhnote::Box;
std::atomic<int> g_mode{0};  // for onKey: 0 nothing is ours, 1 the key that opens, 2 everything
std::mutex g_keyLock;
std::vector<int> g_keys;
constexpr int kToggle = 99, kShut = 98;

bool onKey(int vk, bool repeat) {  // true: the key is ours
    const int mode = g_mode.load();
    if (!mode) return false;
    int k = 0;
    bool held = false;
    if (vk == kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))][0]) k = kToggle;
    else if (mode == 1) return false;
    else if (vk == VK_UP || vk == 'W') k = vhphone::K_UP, held = true;
    else if (vk == VK_DOWN || vk == 'S') k = vhphone::K_DOWN, held = true;
    else if (vk == VK_LEFT || vk == 'A') k = vhphone::K_LEFT, held = true;
    else if (vk == VK_RIGHT || vk == 'D') k = vhphone::K_RIGHT, held = true;
    else if (vk == VK_RETURN || vk == VK_SPACE) k = vhphone::K_ENTER;
    else if (vk == VK_BACK) k = vhphone::K_BACK;
    else if (vk == VK_ESCAPE) k = kShut;
    if (k && (!repeat || held)) {
        std::lock_guard<std::mutex> lock(g_keyLock);
        if (g_keys.size() < 16) g_keys.push_back(k);
    }
    return true;
}
Entity g_hidden{};  // the game's handset while ours is in its place
void handsetBack() {
    if (!g_hidden.valid()) return;
    if (ENTITY::DOES_ENTITY_EXIST(g_hidden)) ENTITY::SET_ENTITY_VISIBLE(g_hidden, TRUE);
    g_hidden = Entity{};
}
void shut(const char* why) {
    handsetBack();
    if (!g_phone.isOpen()) return;
    g_phone.shut();
    logLine((std::string("VINCO: phone apps: closed, ") + why).c_str());
}
int state(const Ped& mine) {  // -1: put away, or not known
    static const bool has = nativeExists(0xA0567FFC02A30D36ull) != FALSE;
    static ULONGLONG at = 0;
    static int now = -1, logs = 0;
    static std::set<int> seen;
    if (!has || !mine.valid()) return -1;
    const ULONGLONG t = GetTickCount64();
    if (t - at < 100) return now;
    at = t;
    const int s = vh::invoke<int>(0xA0567FFC02A30D36ull, mine);
    if (s != now && (logs < 40 || seen.insert(s).second)) {
        ++logs, seen.insert(s);
        logLine(("VINCO: phone: state " + std::to_string(now) + " -> " + std::to_string(s) + (g_phone.isOpen() ? ", our apps were open" : "")).c_str());
    }
    return now = s;
}
// The handset. It is no weapon, so the two weapon calls never gave it (in the game on 2026-12-22: "handset NOT found"). It is an
// object at one of the two hand slots of the character; the game's own scripts compare the model of what is in the hand with
// the one that _0xC9C4698B309482AE names for this character's phone. Asked in this order,
// and what looks like a phone but is not held by you is somebody else's.
struct Hand { Entity thing{}; float lo[3] = {}, hi[3] = {}; int thin = -1; const char* from = "nowhere"; } g_hand;
struct InHand { const char* from; Entity thing; };
uint64_t phoneModel(const Ped& mine) {  // the 64-bit key; 0: not told
    static const bool has = nativeExists(0xC9C4698B309482AEull) != FALSE;
    return has && mine.valid() ? vh::invoke<uint64_t>(0xC9C4698B309482AEull, mine) : 0;
}
std::vector<InHand> handsOf(const Ped& mine) {
    static const bool has[3] = {nativeExists(0x562E4C2A72A20A2Full) != FALSE, nativeExists(0xECDA45FE2912BC38ull) != FALSE, nativeExists(0x4B9A8E71926063E3ull) != FALSE};
    std::vector<InHand> out;
    const auto put = [&](const char* from, const Entity& e) { if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e)) out.push_back({from, e}); };
    if (has[0]) put("right hand", vh::invoke<Entity>(0x562E4C2A72A20A2Full, mine));  // _GET_PED_RIGHT_HAND_ENTITY
    if (has[1]) put("left hand", vh::invoke<Entity>(0xECDA45FE2912BC38ull, mine));   // _GET_PED_LEFT_HAND_ENTITY
    if (has[2]) put("held item", vh::invoke<Entity>(0x4B9A8E71926063E3ull, mine));
    // The nearest object of the phone's model: place, metres, the 64-bit model, a cell the game does not read, only a mission's.
    if (const uint64_t model = phoneModel(mine)) put("nearest of its model", vh::invoke<Entity>(0xB6C9BC961EBC05DDull, ENTITY::GET_ENTITY_COORDS(mine, FALSE), 2.f, model, 0, FALSE, FALSE));
    put("weapon", vh::invoke<Entity>(0x650F4A03C4C6F56Cull, mine, 0));
    return out;
}
struct Size3 { float lo[3], hi[3], size[3]; int thin, tall; bool ok; };
Size3 sizeOf(uint64_t key) {
    Size3 s{};
    alignas(16) float lo[4] = {}, hi[4] = {};
    if (key) vh::invoke<void>(0x2FAB58182347222Aull, key, lo, hi);  // GET_MODEL_DIMENSIONS
    s.ok = key != 0;
    for (int i = 0; i < 3; ++i) {
        s.lo[i] = lo[i], s.hi[i] = hi[i], s.size[i] = hi[i] - lo[i];
        s.ok = s.ok && std::isfinite(s.size[i]) && s.size[i] > 0.f && s.size[i] < 20.f;
        if (s.size[i] < s.size[s.thin]) s.thin = i;
        if (s.size[i] > s.size[s.tall]) s.tall = i;
    }
    return s;
}
// Its thin side faces you, its long side is the height.
bool phoneSized(const Size3& s) { return s.ok && s.size[s.tall] > 0.10f && s.size[s.tall] < 0.26f && s.size[s.thin] < 0.05f && s.thin != s.tall; }
void findHand(const Ped& mine) {
    if (g_hand.thin >= 0 && ENTITY::DOES_ENTITY_EXIST(g_hand.thing)) return;  // forgotten when the phone's state changes (frame)
    g_hand = Hand{};
    if (!mine.valid()) return;
    const uint64_t model = phoneModel(mine);
    for (const InHand& h : handsOf(mine)) {
        const uint64_t key = ENTITY::GET_ENTITY_MODEL(h.thing);
        const Size3 s = sizeOf(key);
        const bool named = model && key == model, fixed = ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(h.thing, mine) != FALSE;
        // What comes from a hand is yours; of the nearest one that has to be shown: fixed to you, or as near as an arm is long.
        const bool held = strncmp(h.from, "nearest", 7) != 0 || fixed || distanceBetween(ENTITY::GET_ENTITY_COORDS(h.thing, FALSE), ENTITY::GET_ENTITY_COORDS(mine, FALSE)) < 1.f;
        // The named model may be a little larger than a phone (a case, a charm); any other one has to have a phone's size.
        const bool taken = s.ok && held && (named ? s.size[s.tall] < 0.45f && s.thin != s.tall : phoneSized(s));
        static std::set<std::pair<uint64_t, std::string>> told;
        if (told.size() < 16 && told.insert({key, h.from}).second) {
            char b[260];
            snprintf(b, sizeof(b), "VINCO: phone: %s: 0x%016llX, box %.3f x %.3f x %.3f m, %s, %s%s", h.from, static_cast<unsigned long long>(key), s.size[0], s.size[1], s.size[2],
                     fixed ? "attached to you" : held ? "yours, not attached" : "somebody else's", model ? named ? "the phone's model" : "not the phone's model" : "the game names no model", taken ? ", taken as the phone" : "");
            logLine(b);
        }
        if (!taken) continue;
        g_hand.thing = h.thing, g_hand.thin = s.thin, g_hand.from = h.from;
        for (int i = 0; i < 3; ++i) g_hand.lo[i] = s.lo[i], g_hand.hi[i] = s.hi[i];
        return;
    }
}
bool handCorners(float (&xs)[4], float (&ys)[4]) {  // of the handset on the screen, in px
    if (g_hand.thin < 0 || !ENTITY::DOES_ENTITY_EXIST(g_hand.thing)) return false;
    const int a = (g_hand.thin + 1) % 3, b = (g_hand.thin + 2) % 3;
    for (int i = 0; i < 4; ++i) {
        float p[3];
        p[g_hand.thin] = (g_hand.lo[g_hand.thin] + g_hand.hi[g_hand.thin]) / 2;
        p[a] = (i & 1) ? g_hand.hi[a] : g_hand.lo[a], p[b] = (i & 2) ? g_hand.hi[b] : g_hand.lo[b];
        const auto on = vhgs::screenPlace(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_hand.thing, vec(p[0], p[1], p[2])));
        if (!on) return false;
        xs[i] = on.x * vhnote::kW, ys[i] = on.y * vhnote::kH;
    }
    return true;
}
// Where ours is drawn (spotOf in phone_core.h). It is asked for when the phone comes out and when our apps open, and stays put
// in between, so nothing trembles with the hand.
constexpr int kCloseUp = 9;  // the game's state with the phone held at a slant in the middle (seen 2026-12-22)
vhphone::Spot g_spot;
void findSpot(const Ped& mine, const char* why) {
    float x[4] = {}, y[4] = {};
    findHand(mine);
    const bool seen = handCorners(x, y);
    g_spot = vhphone::spotOf(seen, x, y, state(mine) == kCloseUp, g_size, g_phone.isOpen());
    static const char* const kHow[3] = {"over the handset", "beside the handset", "at the usual place"};
    static int logs = 0;
    if (logs++ >= 40) return;
    char b[300];
    snprintf(b, sizeof(b), "VINCO: phone apps: %s at %.0f %.0f, %.0f x %.0f, %s; handset from %s, on the screen %s %.0f %.0f, %.0f x %.0f", why, g_spot.glass.x, g_spot.glass.y, g_spot.glass.w, g_spot.glass.h,
             kHow[g_spot.how], g_hand.from, seen ? "at" : "not known, taken as", g_spot.hand.x, g_spot.hand.y, g_spot.hand.w, g_spot.hand.h);
    logLine(b);
}
void drawHint(const vhnote::Canvas& c) {
    vhphone::hint(c, g_spot.hintX, g_spot.hintY, kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))], vhlang::tr("More apps"), g_phone.badges(), g_spot.hintLeft);
}

void frame() {
    static ULONGLONG last = 0, since = 0;
    static int before = -1;
    static bool took = false, left = false;
    const ULONGLONG now = GetTickCount64();
    const float dt = last ? std::min(0.1f, static_cast<float>(now - last) / 1000.f) : 0.016f;
    last = now;
    const Ped mine = g_on && !g_phone.apps().empty() ? me() : Ped{};
    const int s = mine.valid() ? state(mine) : -1;
    if (s != before) {
        since = now, g_hand = Hand{};
        if (s < 0) shut("the phone was put away");
        else shut("the game's phone changed");
        before = s;
    }
    bool ready = s >= 0 && now - since > 600 && !g_open && !g_arrange && !g_cleanMode && !vhgs::screen() && vhgs::playing() && !transformed();
    if (ready) {
        const Vehicle car = myVehicle();  // a passenger may use them on the way, whoever drives may not
        const bool driving = car.valid() && ENTITY::GET_ENTITY_SPEED(car) > 1.5f && VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1) == mine;
        ready = !driving && !ENTITY::IS_ENTITY_DEAD(mine) && !PLAYER::IS_PLAYER_BEING_ARRESTED(mine, TRUE);
    }
    const int takes = vhpanels::g_notes.takes();
    const bool asked = takes != 0;  // a question or a call of a mod, or the talk menu, has the keys
    if (!ready || asked) shut(asked ? "a question opened" : "not now");
    std::vector<int> keys;
    {
        std::lock_guard<std::mutex> lock(g_keyLock);
        keys.swap(g_keys);
    }
    vhphone::Input in;
    static bool fresh = true;
    if (ready && !asked)
        for (const int k : keys) {
            if (k == kToggle) {
                if (g_phone.isOpen()) shut("by its key");
                else g_phone.open(), fresh = true;
            } else if (k == kShut) shut("by Esc");
            else in.keys.push_back(k);
        }
    if (g_phone.isOpen()) {
        static int size = -1;
        if (fresh || size != g_size) findSpot(mine, "open"), size = g_size;
        if (g_hand.thin >= 0 && ENTITY::DOES_ENTITY_EXIST(g_hand.thing)) {  // every frame: the game may show it again
            if (!(g_hidden == g_hand.thing)) handsetBack(), g_hidden = g_hand.thing, logLine("VINCO: phone apps: the game's handset is out of sight while ours is open");
            if (ENTITY::IS_ENTITY_VISIBLE(g_hidden)) ENTITY::SET_ENTITY_VISIBLE(g_hidden, FALSE);
        }
        const Box at = g_spot.glass;
        fresh = false;
        const bool l = gameInFront() && keyDownRaw(VK_LBUTTON);
        static int notches = 0;
        notches = took ? notches + overlayTakeMouseWheel() : (overlayTakeMouseWheel(), 0);
        in.wheel = notches / WHEEL_DELTA, notches %= WHEEL_DELTA;
        if (took) {
            float x, y;
            if (overlayMousePosition(&x, &y)) in.mx = x * vhnote::kW, in.my = y * vhnote::kH;
            in.click = l && !left;
        }
        left = l;
        vhpanels::ByPlayer you;  // what a mod says now is the answer to the player
        g_phone.tick(dt, in, at);  // may run a mod's function
    }
    const bool open = g_phone.isOpen();
    if (open) {
        blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_MOUSE | VH_BLOCK_PAD_NAV);
        if (!took) overlaySetMouseMode(true);
    } else if (took && !g_open && takes != 1) {  // a talk or a decision keeps the mouse, a call does not use it
        overlaySetMouseMode(false);
        g_holdBlockAfterClose = vhpanels::g_after = true;  // Enter, Esc or the button that closed it does not reach the game
    }
    took = open;
    const int mode = open ? 2 : ready && !asked ? 1 : 0;
    static ULONGLONG looked = 0;
    static int shown = 0, tries = 0;
    if (mode == 1) {  // the line that names our key: where the phone is by now. It is on its way for a moment, and its object may come late
        if (shown != 1) tries = 0;
        if (tries < 3 && (!tries || now - looked > 700)) ++tries, looked = now, findSpot(mine, "ready");
    }
    shown = mode, g_mode = mode;
    if (g_mode == 1) blockGameKey(kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))][0]);
    if (!g_mode || (!open && asked)) return;
    const vhpanels::Drawing raw;
    if (open) {
        char clock[8];
        snprintf(clock, sizeof(clock), "%02d:%02d", CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES());
        const Box at = g_spot.glass;
        vhphone::rim(vhpanels::canvas(), at);
        g_phone.draw(vhpanels::canvas(), at, clock, "VINC\xC3\x98");
    } else drawHint(vhpanels::canvas());
}
}  // namespace vhphoneui
