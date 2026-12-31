// Notifications and dialogues (2026-12-22), the game's side: feeds the panels (notes_core.h) with who stands where, which
// widgets show and the player's keys, and draws them after everything else. Included by menu.cpp after game_state.inc.
//
// Input: a talk or a decision takes keyboard and mouse from the game while it is open, frame by frame, so nothing can stay
// blocked; a call or a prompt takes only its own keys. The keys arrive in onKey and wait here for the
// script tick. Written without a start of the game: places, blocking and the prompts of the game are untested there.
namespace vhguide { bool cardOn(); vhnote::Box cardBox(); }
namespace vhphoneui { vhnote::Box onScreen(); }  // phone.inc
namespace vhpanels {
using vhnote::Box;
constexpr float kPx = vhnote::kW, kPy = vhnote::kH;

enum { TAKES_ALL = 1, TAKES_CALL = 2, TAKES_USE = 4, TAKES_DECIDE = 8, TAKES_OWN = 16 };
std::atomic<int> g_takes{0};  // which keys belong to the panels now, for onKey
std::atomic<int> g_ownKey{0};  // ... and the one of a prompt with a key of its own
std::mutex g_keyLock;
std::vector<int> g_keys;
std::atomic<bool> g_walked{false};
bool g_after = false;  // a panel just closed: its keys are held back from the game until they are up
ULONGLONG g_afterAt = 0, g_askedAt = 0;  // since when; and since when this question stands there

// In onKey. True: the key is ours, neither the game nor a mod's hotkey gets it.
bool onKey(int vk, bool repeat) {
    const int takes = g_takes.load();
    if (!takes) return false;
    int k = 0;
    bool mine = false, held = false;
    if (takes & TAKES_ALL) {
        mine = true;
        if (vk == VK_GAMEPAD_A && GetTickCount64() - g_askedAt < 1000) return true;  // you were running with it: that is no answer yet
        vk = vhmenukeys::padAsKey(vk);
        if (vk >= '1' && vk <= '9') k = vhnote::K_1 + (vk - '1');
        else if (vk == '0' || vk == VK_NUMPAD0) k = vhnote::K_10;
        else if (vk >= VK_NUMPAD1 && vk <= VK_NUMPAD9) k = vhnote::K_1 + (vk - VK_NUMPAD1);
        else if (vk == VK_UP) k = vhnote::K_UP, held = true;
        else if (vk == VK_DOWN) k = vhnote::K_DOWN, held = true;
        else if (vk == VK_LEFT) k = vhnote::K_LEFT;
        else if (vk == VK_RIGHT) k = vhnote::K_RIGHT;
        else if (vk == VK_RETURN) k = vhnote::K_ENTER;
        else if (vk == VK_ESCAPE || vk == VK_BACK) k = vhnote::K_ESC;
        else if (vk == 'W' || vk == 'A' || vk == 'S' || vk == 'D') {
            if (!(takes & TAKES_DECIDE)) { if (!repeat) g_walked = true; }
            else k = vk == 'W' ? vhnote::K_UP : vk == 'S' ? vhnote::K_DOWN : vk == 'A' ? vhnote::K_LEFT : vhnote::K_RIGHT;
        }
    } else {
        if ((takes & TAKES_CALL) && vk == keyOf(kYesKeys, g_yes)) k = vhnote::K_YES;
        else if ((takes & TAKES_CALL) && vk == keyOf(kNoKeys, g_no)) k = vhnote::K_NO;
        else if ((takes & TAKES_USE) && vk == keyOf(kUseKeys, g_use)) k = vhnote::K_USE;
        else if ((takes & TAKES_OWN) && vk == g_ownKey.load()) k = vhnote::K_OWN;
        mine = k != 0;
    }
    if (k && (!repeat || held)) {
        std::lock_guard<std::mutex> lock(g_keyLock);
        if (g_keys.size() < 16) g_keys.push_back(k);
    }
    return mine;
}
// The number, Enter or arrow that closed a panel must not reach the game (it would draw a weapon).
bool closingKeyHeld() {
    if (!g_after) return false;
    for (int vk = '0'; vk <= '9'; ++vk) if (keyDownRaw(vk)) return true;
    for (int vk = VK_NUMPAD0; vk <= VK_NUMPAD9; ++vk) if (keyDownRaw(vk)) return true;
    for (const int vk : {VK_RETURN, VK_BACK, VK_SPACE, VK_TAB, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, int('E'), int('Q')}) if (keyDownRaw(vk)) return true;
    if (GetTickCount64() - g_afterAt < 2000 && (vhpad::held(VK_GAMEPAD_A) || vhpad::held(VK_GAMEPAD_B))) return true;  // not for ever: a pad can go away
    return g_after = false;
}

// In the very tick in which a panel, a screen or the phone closes, menu.cpp has asked for its blocks already: without this one the game had the
// keys for one tick, and the Esc that closed a question opened the pause menu (2026-12-29).
void keepClosingKey() {
    g_holdBlockAfterClose = g_after = true, g_afterAt = GetTickCount64();
    blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_MOUSE | VH_BLOCK_PAD_NAV);
}
// ---- who and where --------------------------------------------------------------------------------------------------
std::map<int, Ped> g_people;  // questions about a person
struct Spot { int id; bool fixed; Vector3 at; Entity on; float radius; };
std::vector<Spot> g_spots;    // where the prompts are

int ask(vhnote::Ask a, Ped who) {
    if (a.game && a.kind == vhnote::TALK && !a.options.empty() && vhgs::gameRowsFor(who)) {  // the game's own two answers as the last rows: the asker only hears "game"
        vhgs::addGameRows(a, vhgs::gameWords(who));
        a.answer = [who, asker = std::move(a.answer)](const std::string& id, const std::string& why) {
            const int row = vhgs::gameRow(id);
            if (asker) asker(row ? std::string() : id, row ? std::string("game") : why);
            if (row) vhgs::leaveToGame(who, row);
        };
    }
    if (who.valid()) a.who = (who.a ^ (who.b * 0x9E3779B97F4A7C15ull)) | 1u;
    const int id = g_notes.open(std::move(a));
    if (id && who.valid()) g_people[id] = who;
    return id;
}
int prompt(vhnote::Prompt p, const Vector3* at, Entity on, float radius) {
    const int id = g_notes.prompt(std::move(p));
    if (id) g_spots.push_back({id, at != nullptr, at ? *at : Vector3{}, on, std::clamp(radius, 0.5f, 30.f)});
    return id;
}
bool close(int id) {
    g_people.erase(id);
    g_spots.erase(std::remove_if(g_spots.begin(), g_spots.end(), [id](const Spot& s) { return s.id == id; }), g_spots.end());
    return g_notes.close(id);
}
// Head and chest of somebody on the screen, with a margin (px).
bool personBox(const Ped& p, Box* out) {
    Vector3 top = ENTITY::GET_ENTITY_COORDS(p, FALSE), low = top;
    top.z += 0.86f, low.z -= 0.06f;
    const auto head = vhgs::screenPlace(top), chest = vhgs::screenPlace(low);
    if (!head || !chest) return false;
    const float h = std::max(24.f, std::fabs(chest.y - head.y) * kPy), w = std::max(46.f, h * 0.74f), x = (head.x + chest.x) / 2 * kPx, y = std::min(head.y, chest.y) * kPy;
    *out = {x - w / 2, y - h * 0.10f, w, h * 1.12f};
    return true;
}
Box widgetRoom(int i) {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    vhgs::widgetBox(i, x, y, w, h);
    return {x * kPx, y * kPy, w * kPx, h * kPy};
}
// What must stay visible: the widgets that are there or may come, the minimap, the guide card. Asked five times a second.
const std::vector<Box>& taken() {
    static std::vector<Box> boxes;
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 200) return boxes;
    at = now;
    boxes.clear();
    if (!g_hideGameRadar) boxes.push_back({24.f, 838.f, 306.f, 206.f});
    const bool inCar = vhgs::carNow().valid(), hints = !g_notes.notes().empty() || !g_notes.tasks().empty() || g_notes.current() || g_notes.activePrompt();
    if (!vhgs::g_widgetsHidden)
        for (int i = 0; i < vhgs::kWidgets; ++i)
            if (vhgs::widgetChosen(i) && vhgs::keepsRoom(i, inCar, vhgs::g_minimap != 1, hints))
                if (const Box b = widgetRoom(i); b.w > 0.f && b.h > 0.f) boxes.push_back(b);
    if (vhguide::cardOn()) boxes.push_back(vhguide::cardBox());
    return boxes;
}
// The game asks for a key itself. In a car its list also holds what is always possible there, so only on foot; and never
// longer than three seconds at one of our hints, in case the list never gets empty. A hint that comes up later counts anew.
bool gameAsks() {
    static ULONGLONG since = 0, asked = 0;
    static int last = 0, logs = 0;
    const int n = vhgs::promptsShown();
    const ULONGLONG now = GetTickCount64();
    if (now - asked > 1500) since = 0;  // nobody asked for a while: what the list held then says nothing about now
    asked = now;
    if (n != last && logs < 20) {
        ++logs;
        logLine(("VINCO: panels: a hint of ours is near, the game shows " + std::to_string(n)).c_str());
    }
    last = n;
    if (n <= 0 || vhgs::carNow().valid()) return since = 0, false;
    if (!since) since = now;
    return now - since < 3000;
}

vhnote::Canvas canvas() {
    vhnote::Canvas c{};
    c.rect = [](float x, float y, float w, float h, uint32_t rgba) { vinco::draw::fill({x, y, w, h}, rgba); };
    c.poly = vhgs::widgetPoly();
    c.text = [](const char* s, float x, float y, float size, uint32_t rgba, int align) { vinco::draw::text(s, x, y, size, rgba, align); };
    return c;
}
// The small look in the player's colours; how solid it is, is the row it has in common with the shop windows.
void wear(vhnote::Scene& s) {
    vhnote::wear(s, vhtheme::mode() == vhtheme::DARK, [](uint32_t c) { return vhtheme::colour(c); }, static_cast<float>(vhscreens::g_solid) / 10.f);
    s.wide = vhlaunch::windowWide();
}
using Drawing = vhlang::AsItIs;  // the texts are translated already

// "Bank: $250 paid in" -> a small headline and the message.
void takeIn() {
    std::vector<vhnote::Note> in;
    {
        std::lock_guard<std::mutex> lock(g_inLock);
        in.swap(g_in);
    }
    for (vhnote::Note& n : in) {
        if (n.plain) {
            if (g_open) n.kind = vhnote::RECEIPT;
            n.text = vhnote::withCommas(vhlang::tr(n.text));
            for (char& c : n.text) if (c == '\n') c = ' ';
            const size_t at = n.text.find(": ");
            if (n.kind == vhnote::INFO && at != std::string::npos && at >= 2 && at <= 26 && n.text.find('"') > at && at + 2 < n.text.size()) {
                n.title = n.text.substr(0, at);
                n.text.erase(0, at + 2);
            }
        }
        g_notes.add(std::move(n));
    }
}

// In cuffs, stunned or lying there limp you pick up nothing, open nothing and get into nothing (2026-12-29): no hint of ours is offered, and the
// game's own two keys for it rest. Talking with the right mouse button stays, and so do the hints of a ride in the back of a car.
bool handsBound() {
    static ULONGLONG at = 0;
    static bool bound = false;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 100) return bound;
    at = now;
    const Ped mine = vhgs::meNow();
    return bound = mine.valid() && vhgs::playing() && !ENTITY::IS_ENTITY_DEAD(mine) && (TASK::IS_PED_CUFFED(mine) || PED::IS_PED_RAGDOLL(mine) || PED::IS_PED_BEING_STUNNED(mine, 0));
}

void frame() {
    static ULONGLONG last = 0;
    static int took = 0, mouseId = 0;
    static bool left = false, right = false;
    const ULONGLONG now = GetTickCount64();
    const float dt = last ? std::min(0.1f, static_cast<float>(now - last) / 1000.f) : 0.016f;
    last = now;
    takeIn();
    vhnote::Scene s;
    s.dt = dt;
    vhnote::Input in;
    const bool bound = handsBound();
    float talkX = 0.f, talkY = 0.f;
    const bool talk = vhgs::talkHint(talkX, talkY);
    bool free = !talk && !g_open && !g_arrange && !vhscreens::up() && !g_cleanMode && !vhgs::g_widgetsHidden && !vhgs::rideNoNotes() && !vhgs::screen() && vhgs::playing() && !g_notes.current();
    for (const vhnote::Prompt& p : g_notes.prompts()) free = free && !p.near_;  // as it was in the last frame
    s.theirs.text = vhgs::pickupHint(free);
    s.theirs.id = -2, s.theirs.key = 'F', s.theirs.age = 1.f;  // the game's own key as it comes; read from its picture, 2026-12-27
    if (g_notes.idle() && !talk && s.theirs.text.empty()) {  // nothing to show or ask: only the clock of the last alarms runs
        g_takes = 0;
        g_notes.tick(s, in);
    } else {
        if (!g_look) wear(s);
        s.menu = g_open || g_arrange || vhscreens::up();  // a screen of a mod too: only results show, a question waits
        if (g_open && !g_arrange && !miniShown()) {  // a place where the open screen writes nothing
            if (cstudio::g_open) s.menuMid = cstudio::embedded() ? 1078.f : 880.f, s.menuFloor = cstudio::embedded() ? 840.f : 950.f;  // the free middle
            else if (wpstudio::g_open || (vstudio::g_open && !istudio::isOpen())) s.menuFloor = 580.f;  // above the shelf
            else if (!vstudio::g_open) s.menuHead = true;
        } else if (!g_open && !g_arrange && s.menu) {  // a screen of a mod: beside its window
            vhscreens::noteSpot(&s.menuMid, &s.menuFloor, &s.menuRoom);
        }
        s.hidden = !s.menu && (g_cleanMode || vhgs::rideNoNotes() || vhgs::screen() || !vhgs::playing());
        s.still = !vhgs::g_motion;
        static const float kSize[4] = {0.9f, 1.f, 1.15f, 1.3f}, kTime[3] = {0.7f, 1.f, 1.5f};
        s.size = kSize[std::clamp(g_textSize, 0, 3)], s.time = kTime[std::clamp(g_timePick, 0, 2)];
        s.place = vhgs::g_toastPlace, s.show = g_show, s.quiet = vhgs::g_scene.newsWait();
        s.yes = std::string(1, static_cast<char>(keyOf(kYesKeys, g_yes))), s.no = std::string(1, static_cast<char>(keyOf(kNoKeys, g_no)));
        s.use = std::string(1, static_cast<char>(keyOf(kUseKeys, g_use)));
        const Ped mine = vhgs::meNow();
        if (s.small && s.menu && !g_open && !g_arrange && mine.valid() && !vhgs::carNow().valid()) personBox(mine, &s.self);  // beside a shop's window: not across you
        if (!s.menu && !s.hidden && mine.valid()) {
            s.taken = taken();
            s.phone = vhphoneui::onScreen();
            static ULONGLONG look = 0;
            static bool moving = false, busy = false;
            const Vehicle car = vhgs::carNow();
            if (now - look > 200) {
                look = now;
                moving = car.valid() && ENTITY::GET_ENTITY_SPEED(car) > 1.5f;
                busy = PLAYER::GET_PLAYER_WANTED_LEVEL(mine) > 0 || PED::IS_PED_IN_MELEE_COMBAT(mine) || PED::IS_PED_SHOOTING(mine);
            }
            s.moving = moving, s.busy = busy;
            // the person of the question that is open, or of the next one
            const int id = g_notes.current() ? g_notes.current()->id : g_notes.nextWaiting();
            for (auto it = g_people.begin(); it != g_people.end();) it = g_notes.find(it->first) ? std::next(it) : g_people.erase(it);
            if (const auto it = g_people.find(id); it != g_people.end()) {
                const Ped p = it->second;
                const bool there = ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p);
                const float d = there ? distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_COORDS(mine, FALSE)) : 999.f;
                if (d > 14.f && g_notes.current() && g_notes.current()->kind != vhnote::CALL) g_notes.end("gone");
                else if (g_notes.current() && g_notes.current()->id == id && g_notes.current()->kind == vhnote::TALK && !g_notes.current()->options.empty() && vhgs::watchTalk(id, p)) g_notes.end("game"), vhgs::giveToGame(p, false);
                else if (there) s.person.seen = personBox(p, &s.person.face);
            }
            s.talk = talk, s.talkX = talkX * kPx, s.talkY = talkY * kPy;
            if ((s.small || talk || !s.theirs.text.empty() || g_notes.current() || !g_notes.prompts().empty()) && !car.valid()) personBox(mine, &s.self);
            // prompts: which are in reach, and where they are on the screen
            bool any = false, asked = false;
            // You stand at a cash machine or in a shop of the game: E leaves it there. A door beside it took the key (2026-12-29).
            static bool counter = false;
            static ULONGLONG counterAt = 0;
            if (now - counterAt > 100) {
                counterAt = now, counter = false;
                std::vector<std::string> parts;
                if (!g_notes.prompts().empty() && vhscreens::partsNow(&parts))
                    counter = std::any_of(parts.begin(), parts.end(), [](const std::string& s) { return s == "atm" || s == "shop_menu"; });
            }
            Vector3 here{};  // where you stand: asked once a frame, and only when a prompt has a place
            for (vhnote::Prompt& p : g_notes.prompts()) {
                const auto spot = std::find_if(g_spots.begin(), g_spots.end(), [&](const Spot& x) { return x.id == p.id; });
                p.near_ = p.seen = false;
                if (spot == g_spots.end() || moving || counter || (bound && !car.valid())) continue;
                Vector3 at = spot->at;
                const bool entity = spot->on.valid();
                if (entity) {
                    if (!ENTITY::DOES_ENTITY_EXIST(spot->on)) continue;
                    at = ENTITY::GET_ENTITY_COORDS(spot->on, FALSE);
                } else if (!spot->fixed) { p.near_ = true, any = any || !p.key, p.dist = 0.f; continue; }  // no place: low in the middle
                if (!asked) asked = true, here = ENTITY::GET_ENTITY_COORDS(mine, FALSE);
                p.dist = distanceBetween(at, here);
                if (p.dist > spot->radius) continue;
                p.near_ = true, any = any || !p.key;  // one with its own key takes nothing from the game's hint
                at.z += 0.35f;
                if (const auto on = vhgs::screenPlace(at)) p.seen = true, p.sx = on.x * kPx, p.sy = on.y * kPy;
            }
            // The hint for the right click steps aside in the same way; the click itself still counts.
            const bool asks = (any || talk) && gameAsks();
            s.gamePrompt = any && asks, s.talk = talk && !asks;
        }
        // No time for news (notes_rules.h): a fight or the police, cuffs, a mission, a talk of the game, the free camera, and a few seconds after
        // each. Dangers, the answers to your keys, questions, job lines and hints do not ask.
        static vhnote::rules::Calm calm;
        if (calm.quiet(s.busy || bound || g_freecam || vhgs::conversationUp() || vhgs::missionRuns() == 1, dt)) s.quiet = true;
        {
            std::lock_guard<std::mutex> lock(g_keyLock);
            in.keys.swap(g_keys);
        }
        in.walk = g_walked.exchange(false);
        const bool front = gameInFront(), l = front && keyDownRaw(VK_LBUTTON), r = front && keyDownRaw(VK_RBUTTON);
        if (took == 1) {
            float x, y;
            if (overlayMousePosition(&x, &y)) in.mx = x * kPx, in.my = y * kPy;
            in.click = l && !left, in.right = r && !right;
        }
        left = l, right = r;
        g_notes.tick(s, in);  // may run a mod's or the talk menu's answer
    }
    const int takes = g_notes.takes();
    const bool use = g_notes.activePrompt() != nullptr && !vhphoneui::hasBackKey();  // the key puts the phone away first
    if (takes == 1) {
        blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_MOUSE | VH_BLOCK_PAD_NAV);
        if (!g_open) overlaySetMouseMode(true);
        mouseId = 1;
    } else if (mouseId) {
        mouseId = 0;
        if (!g_open) {
            overlaySetMouseMode(false);
            keepClosingKey();
        }
    }
    static vhnote::TalkGuard guard;
    const vhnote::Ask* const now_ = g_notes.current();
    static int asked = 0;
    if (const int id = now_ ? now_->id : 0; std::exchange(asked, id) != id) g_askedAt = now;
    const bool talks = now_ && now_->kind == vhnote::TALK;
    const bool out_ = (talks || guard.last) && me().valid() && vh::invoke<int>(0xA0567FFC02A30D36ull, me()) >= 0;  // as phone.inc asks it: -1 in the pocket
    if (guard.keeps(talks, out_, GetTickCount64())) blockPhoneKeys();
    if (takes == 2) blockGameKey(keyOf(kYesKeys, g_yes)), blockGameKey(keyOf(kNoKeys, g_no));
    if (use) blockGameKey(keyOf(kUseKeys, g_use));
    if (bound)
        for (int button = 0; button < 2; ++button)
            if (const int key = vhgame::keyNamed(button)) blockGameKey(key);
    // Our own page for the machine is offered here: the game's key for its own one rests meanwhile (2026-12-29: "F is not locked").
    if (use && g_notes.activePrompt()->text == "Use the cash machine") {
        const int key = vhgame::keyNamed(1);
        if (key && key != keyOf(kUseKeys, g_use)) blockGameKey(key);
    }
    const vhnote::Prompt* const own = takes == 1 ? nullptr : g_notes.ownPrompt();
    if (own) blockGameKey(g_ownKey = own->key);
    took = takes;
    const bool decides = takes == 1 && g_notes.current()->kind == vhnote::DECIDE;
    g_takes = (takes == 1 ? TAKES_ALL : takes == 2 ? TAKES_CALL : 0) | (use && takes != 1 ? TAKES_USE : 0) | (own ? TAKES_OWN : 0) | (decides ? TAKES_DECIDE : 0);
    if (!g_takes) {
        std::lock_guard<std::mutex> lock(g_keyLock);
        g_keys.clear();
    }
    g_notes.nothingDrawn();
    if (g_cleanMode || vhgs::rideNoNotes() || (g_notes.idle() && !s.talk && s.theirs.text.empty())) return;
    const Drawing raw;
    g_notes.draw(canvas(), s);
    vhgs::g_pickupDrawn = g_notes.tookTheirs();
}
// The page renderer's sample (tests): the talk menu beside somebody.
void sample(const vhnote::Ask& a) {
    vhnote::Notes n;
    vhnote::Scene s;
    if (!g_look) wear(s);
    s.still = true, s.dt = 0.02f, s.person.seen = true, s.person.face = {760.f, 250.f, 210.f, 300.f};
    n.open(a);
    n.tick(s, {});
    const Drawing raw;
    n.draw(canvas(), s);
}
}  // namespace vhpanels
