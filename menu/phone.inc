// Phone apps (2026-12-22), the game's side: our home screen (phone_core.h) over the glass of the phone the character holds.
// Included by menu.cpp after notes.inc.
//
// The game's phone is not replaced: its calls start story missions, so its script, its key and its own apps are left alone.
// But one phone at a time (2026-12-22): while ours is open the handset is not drawn, and it is back the moment ours shuts.
// While it has been out for a moment, one key opens our apps; with the phone in the pocket the same key takes it out for ours, and
// the game's own is never seen (phone_take.inc, 2026-12-26). They shut at once when anything about the game's phone changes
// (a call comes in, it is put away), when something urgent is asked, in a scene, in a fight, on a borrowed body and while you drive.
// Any other question of a mod waits until they are shut; a call rings on the glass, and so does what an app says (2026-12-26).
// While they are open, keyboard and mouse are ours frame by frame, so nothing can stay blocked.
//
// What the game says of the phone: _0xA0567FFC02A30D36(ped), -1 when it is put away (seen in the game).
// Every other value is written to the log the first time; the release test's part "phone" collects them. Untested in the game.
namespace vhpictures { bool draw(const std::string& what, float x, float y, float w, float h, float from, float to); }  // library_pictures.inc
namespace vhphoneui {
using vhnote::Box;
std::atomic<int> g_mode{0};  // for onKey: 0 nothing is ours, 1 the key that opens, 2 everything
enum { READS, WRITES, CALLS, RINGS };
std::atomic<int> g_does{READS};  // what the keys are for while it is open: a page, writing, a call, one with a yes and a no
std::mutex g_keyLock;
std::vector<int> g_keys;
constexpr int kToggle = 99, kShut = 98, kPutAway = 97;
constexpr int kTabBefore = 'Q', kTabNext = 'E';
std::atomic<bool> g_tabKeys{false};  // an app with tabs is open: Q and E are its keys, also when the player puts the phone away with one of them
std::vector<int> g_backKeys;  // the game's own keys to put the phone away: they shut ours as well (2026-12-29, the player's order). Under g_keyLock
bool hasBackKey() { return g_phone.isOpen() || g_fetch.hides(); }  // a prompt of ours on the same key waits

int typedKey(DWORD code, BYTE scan) {  // K_CHAR | the character, 0 none
    if (code >= VK_NUMPAD0 && code <= VK_NUMPAD9) return vhphone::K_CHAR + '0' + static_cast<int>(code - VK_NUMPAD0);
    const std::string s = typedUtf8(code, scan);
    if (s.empty()) return 0;
    const char* p = s.c_str();
    return vhphone::K_CHAR + static_cast<int>(vhfont::nextChar(p));
}
bool onKey(int vk, bool repeat, DWORD code = 0, BYTE scan = 0) {  // true: the key is ours. CODE, SCAN: for the letters
    const int mode = g_mode.load();
    if (!mode) return false;
    int k = 0;
    bool held = false;
    const int does = mode == 2 ? g_does.load() : READS;
    if (mode == 2) {  // the pad is kept from the game: D-pad, A and B (one page back; out of the writing), the shoulders turn the tabs
        if (does == READS && g_tabKeys && (vk == VK_GAMEPAD_LEFT_SHOULDER || vk == VK_GAMEPAD_RIGHT_SHOULDER)) vk = vk == VK_GAMEPAD_LEFT_SHOULDER ? kTabBefore : kTabNext;
        if (vk = vhmenukeys::padAsKey(vk, does == WRITES ? VK_ESCAPE : VK_BACK); !vk) return true;
    }
    if (does == WRITES) {  // our own key is a letter then, and Esc leaves the writing, not the phone
        held = true;
        k = vk == VK_UP ? vhphone::K_UP : vk == VK_DOWN ? vhphone::K_DOWN : vk == VK_LEFT ? vhphone::K_LEFT : vk == VK_RIGHT ? vhphone::K_RIGHT : vk == VK_BACK ? vhphone::K_BACK : 0;
        if (vk == VK_RETURN || vk == VK_ESCAPE) k = vk == VK_RETURN ? vhphone::K_ENTER : vhphone::K_ESC, held = false;
        if (!k) k = typedKey(code ? code : static_cast<DWORD>(vk), scan);
    } else if (does == RINGS && vk == vhpanels::keyOf(vhpanels::kYesKeys, vhpanels::g_yes)) k = vhphone::K_YES;
    else if (does == RINGS && vk == vhpanels::keyOf(vhpanels::kNoKeys, vhpanels::g_no)) k = vhphone::K_NO;
    else if (does >= CALLS && ((vk >= '1' && vk <= '5') || (vk >= VK_NUMPAD1 && vk <= VK_NUMPAD5))) k = vhphone::K_CHAR + '1' + (vk >= VK_NUMPAD1 ? vk - VK_NUMPAD1 : vk - '1');
    else if (vk == kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))][0]) k = kToggle;
    else if (mode == 1) return false;
    else if (vk == VK_UP || vk == 'W') k = vhphone::K_UP, held = true;
    else if (vk == VK_DOWN || vk == 'S') k = vhphone::K_DOWN, held = true;
    else if (vk == VK_LEFT || vk == 'A') k = vhphone::K_LEFT, held = true;
    else if (vk == VK_RIGHT || vk == 'D') k = vhphone::K_RIGHT, held = true;
    else if (vk == VK_RETURN || vk == VK_SPACE) k = vhphone::K_ENTER;
    else if (vk == VK_BACK) k = vhphone::K_BACK;
    else if (vk == VK_ESCAPE) k = does >= CALLS ? static_cast<int>(vhphone::K_ESC) : kShut;
    else if (does == READS && g_tabKeys && (vk == kTabBefore || vk == kTabNext)) k = vk == kTabBefore ? vhphone::K_PREV : vhphone::K_NEXT;
    else if (does == READS) {
        std::lock_guard<std::mutex> lock(g_keyLock);
        if (std::find(g_backKeys.begin(), g_backKeys.end(), vk) != g_backKeys.end()) k = kPutAway;
    }
    if (k && (!repeat || held)) {
        std::lock_guard<std::mutex> lock(g_keyLock);
        if (g_keys.size() < 16) g_keys.push_back(k);
    }
    return true;
}
bool g_fromGame = false;  // the game's key took the phone out for ours
Entity g_hidden{};  // the game's handset while ours is in its place
void handsetBack() {
    if (!g_hidden.valid()) return;
    if (ENTITY::DOES_ENTITY_EXIST(g_hidden)) ENTITY::SET_ENTITY_VISIBLE(g_hidden, TRUE);
    g_hidden = Entity{};
}
std::map<std::string, bool> g_pictures;  // asked for since our apps opened: is there one
bool picture(const std::string& what, float x, float y, float w, float h, float from, float to) {
    const bool there = vhpictures::draw(what, x, y, w, h, from, to);
    if (g_pictures.size() < 500) g_pictures[what] = there;
    return there;
}
void shut(const char* why) {
    if (!g_fetch.hides() && !g_stow) handsetBack();  // what came from the pocket for ours goes back there unseen
    if (!g_phone.isOpen()) return;
    g_phone.shut();
    std::string pictures;
    if (!g_pictures.empty()) {  // for the log: which pictures of the libraries its pages had
        size_t there = 0;
        for (const auto& [what, found] : g_pictures) there += found;
        pictures = "; pictures: " + std::to_string(there) + " of " + std::to_string(g_pictures.size()) + " found";
        g_pictures.clear();
    }
    logLine((std::string("VINCO: phone apps: closed, ") + why + pictures).c_str());
}
int state(const Ped& mine, bool fresh = false) {  // -1: put away, or not known
    static const bool has = nativeExists(0xA0567FFC02A30D36ull) != FALSE;
    static ULONGLONG at = 0;
    static int now = -1, logs = 0;
    static std::set<int> seen;
    if (!has || !mine.valid()) return -1;
    const ULONGLONG t = GetTickCount64();
    if (t - at < 100 && !fresh) return now;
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
void findHand(const Ped& mine, bool sure = false) {  // SURE: only the phone's own model, in your hand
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
        if (!taken || (sure && (!named || (!fixed && strncmp(h.from, "nearest", 7) == 0)))) continue;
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
bool larger() { return g_look != 1; }
std::string clockText() {
    char clock[8];
    snprintf(clock, sizeof(clock), "%02d:%02d", vhgs::clockNow().hours, vhgs::clockNow().minutes);
    return clock;
}
float rimSolid() { return g_look == 0 && vhscreens::g_solid < 10 ? 0.72f : 1.f; }  // the glass over it lets a little of the game through
float solid() { return static_cast<float>(vhscreens::g_solid) / 10.f; }
// The date, the weather and the part of town, once a second while the home screen may show. The game has no temperature, so none stands there.
vhphone::Around around() {
    using vhphone::Around;
    vhphone::Around a;
    const auto now = vhgs::clockNow();
    a.hour = static_cast<float>(now.hours) + static_cast<float>(now.minutes) / 60.f;
    a.date = vhphone::dateText(CLOCK::GET_CLOCK_DAY_OF_WEEK(), CLOCK::GET_CLOCK_DAY_OF_MONTH(), CLOCK::GET_CLOCK_MONTH() + 1, vhphone::shownYear(CLOCK::GET_CLOCK_YEAR()), vhlang::current().load(std::memory_order_relaxed));
    vhgs::updateWidget();
    if (vhgs::g_wt.valid && vhgs::g_wt.kind >= 0) {
        a.weather = vhgs::g_wt.sky;
        switch (vhgs::g_wt.kind) {
            case vhgs::CLEAR: a.sky = Around::SUN; break;
            case vhgs::PARTLY: a.sky = Around::PART; break;
            case vhgs::DRIZZLE: case vhgs::RAIN: case vhgs::HEAVY: case vhgs::SUNSHOWER: a.sky = Around::RAIN; break;
            case vhgs::STORM: case vhgs::HURRICANE: a.sky = Around::STORM; break;
            case vhgs::HAZE: case vhgs::FOG: case vhgs::SAND: a.sky = Around::FOG; break;
            case vhgs::HAIL: a.sky = Around::SNOW; break;
            default: a.sky = Around::CLOUD;
        }
    }
    if (const Ped mine = vhgs::meNow(); mine.valid()) {
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(mine, FALSE);
        if (const int place = vhstreet::placeAt(at.x, at.y); place >= 0) a.place = vhstreet::kPlaces[place].name;
    }
    return a;
}
// "Past notes": what the mods said, to be read again. It stands under Today and has no tile.
void addPast() {
    vhphone::App a;
    a.key = "vinco:notes", a.name = "Past notes", a.icon = vhphone::I_NOTE, a.inside = true;
    a.fill = [](const std::string&, vhphone::Page& out) {
        out.title = "Past notes";
        vhphone::Item i;
        i.kind = vhphone::Item::TEXT, i.text = "Nothing was said yet.";
        if (g_past.empty()) return out.items.push_back(i), true;
        for (const Past& p : g_past) {
            i = {};
            i.kind = vhphone::Item::NOTICE, i.tone = p.note.error || p.note.kind == vhnote::ALARM ? vhnote::T_WARN : vhnote::T_PLAIN;
            const std::string title = vhnote::say(p.note, p.note.title), body = vhnote::say(p.note, p.note.text);
            i.text = title.empty() ? body : title + ": " + body, i.sub = p.at + (p.note.amount.empty() ? "" : "  \xC2\xB7  " + p.note.amount);
            out.items.push_back(i);
        }
        return true;
    };
    g_phone.add(std::move(a));
}
vhphone::Style style() {
    static const float kWords[4] = {0.9f, 1.f, 1.15f, 1.3f};
    return {larger(), kWords[std::clamp(vhpanels::g_textSize, 0, 3)], vhgs::g_motion == 0, g_look == 0, solid()};
}
// A fight, or something that hurts: both hands are needed. FRESH: the phone has just come out.
bool attacked(const Ped& mine, bool fresh) {
    static int before = 0;
    const int health = ENTITY::GET_ENTITY_HEALTH(mine), was = std::exchange(before, health);
    return PED::IS_PED_SHOOTING(mine) || PED::IS_PED_IN_MELEE_COMBAT(mine) || (!fresh && health < was - 3);
}

// ---- what the mods say while ours is open (platform_pages.inc) ------------------------------------------------------------------
// A question that is not about somebody in front of you rings on the glass; any other one waits until the phone is away. 0: neither.
int askedNow(vhnote::Ask& a, const Entity& ped) {
    if (!g_phone.isOpen()) return 0;
    if (a.kind == vhnote::CALL && !ped.valid())
        if (const int id = g_phone.ring(a, vhphone::I_CALL, false)) return id;
    vhnote::Note hint;
    hint.title = vhlang::tr(a.name.empty() ? "Somebody wants something of you" : a.name), hint.text = vhlang::tr("It waits until you put the phone away"), hint.plain = true;
    const int id = g_phone.nextId();
    const auto lost = [answer = a.answer] { if (answer) answer("", "unseen"); };
    if (!g_held.add(id, [a, ped] { return vhpanels::ask(a, ped); }, lost)) return 0;
    g_phone.strip(std::move(hint));
    logLine(("VINCO: phone apps: a question waits: " + a.name).c_str());
    return id;
}
bool closed(int id) {  // the mod takes its call or its question back
    if (id < vhphone::Phone::kFirstId) return false;
    int shown = 0;
    if (!g_phone.drop(id) && !g_held.close(id, &shown) && shown) vhpanels::close(shown);
    return true;
}
// What a mod says while one of its own apps is open belongs on the glass. An alarm that is no answer to the player does not.
bool told(const std::string& folder, vhnote::Note n) {
    const std::string& app = g_phone.app();
    if (!g_phone.isOpen() || app.size() <= folder.size() || app.compare(0, folder.size(), folder) != 0 || app[folder.size()] != ':') return false;
    if (n.kind == vhnote::ALARM && vhpanels::g_byPlayer <= 0) return false;
    if (n.plain) n.text = vhnote::withCommas(vhlang::tr(n.text));
    for (char& c : n.text) if (c == '\n') c = ' ';
    if (n.plain) vhphone::whoAbove(n);
    g_phone.strip(std::move(n));
    return true;
}
void findSpot(const Ped& mine, const char* why) {
    float x[4] = {}, y[4] = {};
    findHand(mine);
    const bool seen = g_fetch.at != vhphone::Fetch::OURS && handCorners(x, y);  // from the pocket: the hand is still on its way
    g_spot = vhphone::spotOf(seen, x, y, state(mine) == kCloseUp, g_size, g_phone.isOpen(), larger());
    static const char* const kHow[3] = {"over the handset", "beside the handset", "at the usual place"};
    static int logs = 0;
    if (logs++ >= 40) return;
    char b[300];
    snprintf(b, sizeof(b), "VINCO: phone apps: %s at %.0f %.0f, %.0f x %.0f, %s; handset from %s, on the screen %s %.0f %.0f, %.0f x %.0f", why, g_spot.glass.x, g_spot.glass.y, g_spot.glass.w, g_spot.glass.h,
             kHow[g_spot.how], g_hand.from, seen ? "at" : "not known, taken as", g_spot.hand.x, g_spot.hand.y, g_spot.hand.w, g_spot.hand.h);
    logLine(b);
}
Box g_hintAt;  // of the line that names our key, as it was drawn last
void drawHint(const vhnote::Canvas& c) {
    g_hintAt = vhphone::hint(c, g_spot.hintX, g_spot.hintY, kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))], vhlang::tr("More apps"), g_phone.badges(), g_spot.hintLeft);
}

void frame() {
    static ULONGLONG last = 0, since = 0;
    static int before = -1;
    static bool took = false, left = false;
    const ULONGLONG now = GetTickCount64();
    const float dt = last ? std::min(0.1f, static_cast<float>(now - last) / 1000.f) : 0.016f;
    last = now;
    const Ped mine = g_on && g_phone.any() ? vhgs::meNow() : Ped{};
    if (!mine.valid()) g_fetch.let();
    int s = mine.valid() ? state(mine, g_fetch.hides()) : -1;
    {
        static vhphone::StillOut still;
        const bool was = still.held, came = mine.valid() && before >= 0 && g_fetch.at == vhphone::Fetch::OURS && now - g_fetch.since < 400;
        std::vector<uint32_t> up;
        const bool drawn = mine.valid() && still.asks(s >= 0, came) && vhgs::ready() && vhstate::partsShown(vinco::image::copyOut, vhgs::at(0), up) &&
                           std::find(up.begin(), up.end(), 0xC44A10D7u) != up.end();  // "cellphone" (game_parts.h)
        if (still.of(s >= 0, came, drawn) && s < 0) s = before;
        if (still.held && !was) logLine("VINCO: phone apps: the game says the phone is away, but it is still drawn: ours stays");
    }
    const bool calm = !g_open && !g_arrange && !g_cleanMode && !vhgs::screen() && vhgs::playing() && !transformed();
    const auto could = [&mine] {
        const Vehicle car = vhgs::carNow();  // a passenger may use them on the way, whoever drives may not
        const bool driving = car.valid() && ENTITY::GET_ENTITY_SPEED(car) > 1.5f && VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1) == mine;
        return !driving && !ENTITY::IS_ENTITY_DEAD(mine) && !PLAYER::IS_PLAYER_BEING_ARRESTED(mine, TRUE);
    };
    if (s >= 0) g_stow = 0;
    if (s != before) {
        if (s < 0) g_fromGame = false;
        if (s < 0 && g_hidden.valid()) g_stow = now;
        // The game puts its phone away when nothing was pressed on it for two minutes (after 116 s on 2026-12-26; five apps of the test shut).
        // You are reading ours: it stays, and the phone is taken out again behind it.
        const bool asleep = s < 0 && g_phone.isOpen() && now - since > 60000 && calm && could() && !PED::IS_PED_RAGDOLL(mine);
        since = now, g_hand = Hand{};
        if (asleep) g_fetch.ask(now), logLine("VINCO: phone apps: the game put its phone away by itself: it is taken out again, ours stays");
        else if (s < 0) shut("the phone was put away");
        // The game's own key brings ours, too (2026-12-28: the old one came and ours was looked for in vain). The word of our key goes back to the game's:
        // its calls start missions. Not while a mission may want it, and a call of the game never has this state first.
        else if (before < 0 && s == 9 && g_fetch.at == vhphone::Fetch::POCKET && calm && could() && !vhpanels::g_notes.takes() && !vhgs::missionMayRun() && !vhlicence::testStart())
            g_fetch.ask(now), g_way = Way{now}, g_fromGame = true, logLine("VINCO: phone apps: the game's key took the phone out: ours opens");
        else if (!g_fetch.settles(now)) g_fetch.let(), shut("the game's phone changed");
        before = s;
    }
    const bool ready = s >= 0 && (now - since > 600 || g_fetch.at == vhphone::Fetch::OURS) && g_fetch.at != vhphone::Fetch::GOING && calm && could();
    const int takes = vhpanels::g_notes.takes();
    const bool asked = takes != 0;  // a question or a call of a mod, or the talk menu, has the keys
    const bool again = g_fetch.at == vhphone::Fetch::COMING && g_phone.isOpen() && calm;  // the phone fell asleep behind ours
    if ((!ready && !again) || asked) shut(asked ? "something urgent is asked" : "not now");
    static bool fresh = true;
    if (g_phone.isOpen() && attacked(mine, fresh)) shut("a fight");
    std::vector<int> keys;
    {
        std::lock_guard<std::mutex> lock(g_keyLock);
        keys.swap(g_keys);
    }
    const bool lent = vinco::viewing::cameraLent();  // a mod has the camera and with it the keys: a phone that is out stays as it is
    if (lent) keys.clear();
    vhphone::Input in;
    if ((ready || again) && !asked)
        for (const int k : keys) {
            if (k == kToggle) {
                if (g_phone.isOpen()) {
                    if (std::exchange(g_fromGame, false)) g_fetch.let();  // the phone stays in the hand, and it is the game's
                    shut("by its key");
                }
                else g_phone.open(), fresh = true;
            } else if (k == kShut) shut("by Esc");
            else if (k == kPutAway) shut("by the game's own key for it");
            else in.keys.push_back(k);
        }
    static float rise = 1.f;  // from the pocket it comes up with the hand
    static float sink = 1.f;  // and goes down with it
    const auto risen = [] { Box b = g_spot.glass; const float below = 1.f - rise; b.y += below * below * below * (vhnote::kH - b.y); return b; };
    if (tapped(kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))][0], calm && !asked && !lent && mine.valid() && !g_phone.isOpen() && (s < 0 || g_fetch.at == vhphone::Fetch::GOING), now)) {
        if (could()) g_fetch.ask(now), g_way = Way{now};
        else vhpanels::tell(vhlang::tr("Your phone apps open when the car stands still"));
    }
    // A question of a mod has the keys. Without a word it looked as if the phone were broken (a film of 2026-12-28 without a phone).
    {
        static bool was = false;
        const int vk = kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))][0];
        const bool is = asked && calm && s < 0 && mine.valid() && vk != vhpanels::keyOf(vhpanels::kYesKeys, vhpanels::g_yes) && vk != vhpanels::keyOf(vhpanels::kNoKeys, vhpanels::g_no) && gameInFront() && keyDownRaw(vk);
        if (is && !was) vhpanels::tell(vhlang::tr("Answer the question on the screen first, then your phone comes out"));
        was = is;
    }
    const vhphone::Fetch::Do todo = g_fetch.tick(now, s >= 0, g_phone.isOpen(), gameInFront() && !g_open && !asked && !g_holdBlockAfterClose);
    press(todo);
    if (todo == vhphone::Fetch::OPEN) {
        if (!g_phone.isOpen()) g_phone.open(), fresh = true, rise = 0.f, g_way.opened = now;
        static int named = 0;
        if (g_fromGame && named < 3) ++named, vhpanels::tell(kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))] + ": " + vhlang::tr("the game's own phone"));
    } else if (todo == vhphone::Fetch::FAILED) {
        if (g_phone.isOpen()) shut("the game does not give the phone back");
        logLine(s < 0 ? "VINCO: phone apps: the game's phone did not come out of the pocket" : "VINCO: phone apps: the game's phone did not go back into the pocket: it is seen again");
        if (s < 0) vhpanels::tell(vhlang::tr("You cannot take your phone out right now"));
    } else if (todo == vhphone::Fetch::DONE) {
        char b[200];
        snprintf(b, sizeof(b), "VINCO: phone apps: from the pocket and back: ours was there after %llu ms, the game's handset was in sight in %d of %d looks",
                 static_cast<unsigned long long>(g_way.opened > g_way.asked ? g_way.opened - g_way.asked : 0), g_way.glimpses, g_way.looks);
        logLine(b);
    }
    const bool coming = mine.valid() && (g_fetch.at == vhphone::Fetch::COMING || (g_fetch.at == vhphone::Fetch::OURS && now - g_fetch.since < 1500 && !g_way.found));
    veil(coming ? phoneModel(mine) : 0, coming ? ENTITY::GET_ENTITY_COORDS(mine, FALSE) : Vector3{});
    if (g_phone.isOpen() || g_fetch.hides()) {  // the game's handset, every frame: the game may show it again
        static ULONGLONG looked = 0;
        if (g_hand.thin < 0 && (coming || (s >= 0 && (now - since < 1500 || now - looked > 500)))) looked = now, findHand(mine, s < 0);  // its object may come late, or before the word
        if (g_hand.thin >= 0 && ENTITY::DOES_ENTITY_EXIST(g_hand.thing)) {
            if (!(g_hidden == g_hand.thing)) handsetBack(), g_hidden = g_hand.thing, logLine("VINCO: phone apps: the game's handset is out of sight while ours is open");
            const bool seen = ENTITY::IS_ENTITY_VISIBLE(g_hidden) != FALSE;
            if (seen) ENTITY::SET_ENTITY_VISIBLE(g_hidden, FALSE);
            if (g_fetch.hides()) {
                ++g_way.looks, g_way.glimpses += seen && !(coming && g_veil.model);  // the flag knows nothing of the hidden model: the hand was empty in all pictures of the film, 2026-12-28
                if (!g_way.found) {
                    g_way.found = now;
                    logLine(("VINCO: phone apps: the handset was there " + std::to_string(now - g_way.asked) + " ms after the tap, " + (s < 0 ? "before the word of the game" : std::to_string(now - since) + " ms after its word") +
                             (seen ? coming && g_veil.model ? ", its model hidden round you" : ", in sight" : ", out of sight already")).c_str());
                }
            }
        }
    } else if (g_hidden.valid()) {  // on its way into the pocket; or shut from inside, with Backspace on the first page
        const bool stowing = g_stow && now - g_stow < kStow && mine.valid() && ENTITY::DOES_ENTITY_EXIST(g_hidden) && ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(g_hidden, mine);
        if (!stowing) {
            if (g_stow) g_way.stowed = static_cast<int>(now - g_stow), logLine(("VINCO: phone apps: the handset has left the hand " + std::to_string(now - g_stow) + " ms after the game's word, in sight in " + std::to_string(g_way.after) + " looks").c_str());
            g_stow = 0, handsetBack();
        } else if (ENTITY::IS_ENTITY_VISIBLE(g_hidden)) ENTITY::SET_ENTITY_VISIBLE(g_hidden, FALSE), ++g_way.after;
    }
    if (static bool had = false; std::exchange(had, g_phone.isOpen()) != g_phone.isOpen() && g_phone.isOpen()) {  // each time: the player may have changed the file
        std::vector<int> keys_ = backKeys();
        std::lock_guard<std::mutex> lock(g_keyLock);
        g_backKeys.swap(keys_);
    }
    if (g_phone.isOpen()) {
        static int size = -1;
        g_phone.style(style());
        static const bool past = (addPast(), true);
        (void)past;
        static ULONGLONG looked = 0;
        if (g_look == 0 && (fresh || now - looked > 1000)) looked = now, g_phone.around(around()), g_phone.skin(vhpanel::panelSkin(vhtheme::mode() == vhtheme::DARK, [](uint32_t c) { return vhtheme::colour(c); }));
        if (const int now_ = g_look * 10 + g_size; fresh || size != now_) findSpot(mine, "open"), size = now_;
        rise = std::min(1.f, rise + dt / 0.26f);
        const Box at = risen();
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
    g_tabKeys = open && g_phone.tabs().size() > 1;
    const vhnote::Ask* const call = g_phone.call();
    g_does = !open ? READS : call ? g_phone.plainCall() ? RINGS : CALLS : g_phone.writing() ? WRITES : READS;
    if (!open) for (vhnote::Note& n : g_phone.unread()) vhpanels::push(std::move(n));
    g_held.tick(dt, !open && !g_fetch.hides() && !vhpanels::g_notes.takes() && calm);
    if (open) {
        // the game's own key has to get through for the moment in which the phone is taken out again
        blockGameInput((again && g_fetch.down ? 0u : VH_BLOCK_KEYBOARD) | VH_BLOCK_MOUSE | VH_BLOCK_PAD_NAV);
        if (!took) overlaySetMouseMode(true);
    } else if (took && !g_open && takes != 1) {  // a talk or a decision keeps the mouse, a call does not use it
        overlaySetMouseMode(false);
        vhpanels::keepClosingKey();  // Enter, Esc or the button that closed it does not reach the game
    }
    if (took && !open && !g_open) g_thumbPages.ReleaseAll();  // nothing shows a preview any more
    took = open;
    // From the pocket ours goes down with the hand; before 2026-12-28 it was gone at once.
    sink = open ? 0.f : std::min(1.f, sink + dt / 0.22f);
    if (!open && sink < 1.f && g_fetch.at != vhphone::Fetch::COMING && (g_fetch.hides() || g_stow) && calm && !asked && vhgs::g_motion != 0) {
        const vhpanels::Drawing raw;
        Box at = g_spot.glass;
        at.y += sink * sink * (vhnote::kH - at.y);
        vhphone::rim(vhpanels::canvas(), at, larger(), rimSolid());
        g_phone.draw(vhpanels::canvas(), at, clockText(), "VINC\xC3\x98");
    }
    // In the very tick in which ours shuts Fetch still says OURS: the line of our key came up for two pictures of the film, and ours was given a place
    // beside the handset and went down there (2026-12-28). So as long as it is our own way back into the pocket there is no such line.
    const int mode = open ? 2 : ready && !asked && !g_fetch.hides() ? 1 : 0;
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
        static const bool given = (g_phone.pictures(picture), true);
        (void)given;
        g_thumbPages.BeginFrame();
        const Box at = risen();
        vhphone::rim(vhpanels::canvas(), at, larger(), rimSolid());
        g_phone.draw(vhpanels::canvas(), at, clockText(), "VINC\xC3\x98");
    } else drawHint(vhpanels::canvas());
}
// What of the screen the phone takes, ours or the game's; w 0: it is put away. Notices of the middle stand beside it (notes_core.h).
Box onScreen() {
    const int mode = g_mode.load();
    if (mode == 2) return g_spot.glass;
    if (mode != 1) return {};
    // With the line beside it: a notice lay over that (picture 053 of 2026-12-26).
    const Box &h = g_spot.hand, &t = g_hintAt;
    if (h.w <= 0.f || t.w <= 0.f) return h;
    const float l = std::min(h.x, t.x), top = std::min(h.y, t.y);
    return {l, top, std::max(h.x + h.w, t.x + t.w) - l, std::max(h.y + h.h, t.y + t.h) - top};
}
}  // namespace vhphoneui
