// What stands on the screen when: the one place that decides it (2026-12-24, asked for). Facts about the moment go in; out comes for every
// kind of display whether it is shown, faint or hidden, one word for the situation (vh.scene) and whether news have to wait.
// No game and no Windows in here: tests/scenetest.cpp walks through every situation and every pair of changes. The game's side, which reads
// the facts and has the row, is hud_scene.inc.
//
// A new display registers its kind with one line in its own file and asks here before it draws (docs/WIDGETS.md):
//     const int kTide = vhscene::add({"tide", 45, 1, true, false, {2, 1, 1, 1, 2, 2}, "00001110021112", 11});  // 11: its widget number
//     if (!g_scene.says(kTide, somethingToShow)) return;   // appear(11, ...) of a widget asks by itself
//     ... drawn with the opacity g_scene.strength(kTide)   // 1 shown, 0.42 faint; WidgetScale of a widget has that
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace vhscene {

enum Level : uint8_t { HIDDEN, FAINT, SHOWN };
constexpr float kFaint = 0.42f;  // as "Widgets step back when idle"

// ---- The moment -------------------------------------------------------------------------------------------------------------------------
struct Facts {
    bool loading = false, film = false, pause = false, shop = false, studio = false, menu = false, photo = false;  // another picture is up
    bool dead = false, arrested = false, dark = false;  // dark: a mod's black screen, also while you sleep
    bool talk = false, call = false, phone = false, conversation = false;  // talk: a panel of ours that has the keys. conversation: the game's own
    bool fight = false, prison = false, mission = false, armed = false;
    int stars = 0;
    float still = 0.f;  // seconds without a step and without another view
    bool seated = false, driver = false, air = false, water = false, swims = false;
    bool inside = false;  // seen through your own eyes
    uint64_t need = 0;    // kinds that matter right now: a low value, a change, a waypoint
    uint64_t urgent = 0;  // of them those that count more than quiet
};

// What goes on, the strongest first: while several are true the first one counts.
enum Event { LOADING, FILM, PAUSE, SHOP, STUDIO, MENU, PHOTO, DEAD, ARRESTED, DARK, TALK, FIGHT, WANTED, CALL, PHONE, CONVERSATION, PRISON, MISSION, ARMED, IDLE, CALM, kEvents };
constexpr int kColumns = kEvents - DEAD;  // in all before DEAD nothing of ours is on the screen
enum Way { FOOT, DRIVE, RIDE, FLY, BOAT, SWIM, kWays };
// The words are a promise to the writers of mods (docs/lua-api.md).
constexpr const char* kEventWords[kEvents] = {"loading", "film", "pause", "shop", "studio", "menu", "photo", "dead", "arrested", "dark", "talk", "fight", "wanted", "call",
                                              "phone", "conversation", "prison", "mission", "armed", "idle", "calm"};
constexpr const char* kWayWords[kWays] = {"on_foot", "driving", "passenger", "flying", "boat", "swimming"};

// Something has to be true for the first time and gone for the second before it counts: a burst of shots, a gap between two sentences or
// a hop over a kerb must not turn the screen over.
struct Delay { float in, out; };
constexpr Delay kEventDelay[kEvents] = {{0, 0.5f}, {0, 0.6f}, {0, 0.2f}, {0, 0.3f}, {0, 0}, {0, 0}, {0, 0}, {0, 1.f}, {0, 2.f}, {0, 1.f}, {0, 1.5f}, {0, 6.f}, {0, 3.f}, {0, 1.f},
                                        {0.4f, 1.f}, {0.8f, 1.5f}, {1.f, 2.f}, {1.f, 3.f}, {0.4f, 3.f}, {0, 0}, {0, 0}};
constexpr float kIdleAfter = 25.f;
constexpr float kWayIn[kWays] = {1.f, 0.3f, 0.3f, 3.f, 1.f, 1.f};
constexpr float kLanded = 4.f;   // so long on the ground until flying is over
constexpr float kNeedStays = 4.f;  // a need counts so long after it was seen last

// ---- The displays -----------------------------------------------------------------------------------------------------------------------
struct Rule {
    const char* key;
    int rank;     // who stays when there is too much: 0 to 100
    int cost;     // the room it takes on the screen. 0: it stands in the world, or only for a moment
    bool ambient;  // nice to know: "Little" shows it only when needed
    bool bare;     // has something to show at any time: "Everything" shows it always
    std::array<uint8_t, kWays> way;  // the most it may be: on foot, driving, as a passenger, flying, in a boat, swimming
    const char* events;  // the same for DEAD, ARRESTED, DARK, TALK, FIGHT, WANTED, CALL, PHONE, CONVERSATION, PRISON, MISSION, ARMED, IDLE, CALM
    int widget = -1;     // its number among the widgets, when it is one
};
// The first eleven are the widgets, in the order of vhgs::kWidgetNames.
enum Kind { WEATHER_, SPEED_, NAV_, STORY_, MOD_METERS_, STATUS_, WANTED_, WEAPON_, MONEY_, COMPASS_, MIRROR_, CARD_, TALK_HINT_,
            MOD_DISPLAY_, MOD_MARK_, MOD_GUIDE_, MOD_THREAT_, MOD_EFFECT_, MOD_WARNING_, kBuiltIn };
constexpr Rule kRules[kBuiltIn] = {
    //                                                                             d a k t f w c p g p m a i c
    //                                                                             e r a a i a a h a r i r d a
    //                           foot drv ride fly boat swim                       a r r l g n l o m i s m l l
    //                                                                             d . k k h t l n e s s d e m
    {"weather",      20, 1, true,  false, {SHOWN, FAINT, SHOWN, SHOWN, SHOWN, HIDDEN},   "00000010011112", 0},
    {"speedometer",  85, 1, false, false, {FAINT, SHOWN, FAINT, SHOWN, SHOWN, HIDDEN},   "00022222222212", 1},
    {"navigation",   80, 1, false, false, {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, FAINT},    "00011221202222", 2},
    {"meters",       25, 1, true,  true,  {SHOWN, FAINT, SHOWN, FAINT, FAINT, HIDDEN},   "00010000100101", 3},
    {"modmeters",    40, 1, true,  false, {SHOWN, FAINT, SHOWN, FAINT, FAINT, FAINT},    "00001110021112", 4},
    {"status",       90, 1, false, false, {SHOWN, FAINT, FAINT, FAINT, FAINT, SHOWN},    "00002210111201", 5},
    {"wanted",       95, 1, false, true,  {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, SHOWN},    "01001200011101", 6},  // without stars; with them it is urgent
    {"weapon",       82, 1, false, false, {SHOWN, FAINT, FAINT, FAINT, FAINT, HIDDEN},   "00002200002200", 7},
    {"money",        35, 1, true,  true,  {SHOWN, FAINT, SHOWN, FAINT, FAINT, HIDDEN},   "00010100011101", 8},
    {"compass",      50, 1, true,  false, {SHOWN, FAINT, FAINT, SHOWN, SHOWN, SHOWN},    "00001210111212", 9},
    {"mirror",       70, 1, false, false, {SHOWN, SHOWN, SHOWN, HIDDEN, HIDDEN, HIDDEN},  "00022222222212", 10},
    {"guide card",  100, 2, false, false, {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, SHOWN},    "00000000022222"},
    {"talk hint",    10, 0, false, false, {SHOWN, HIDDEN, HIDDEN, HIDDEN, HIDDEN, HIDDEN}, "00000000020022"},
    {"mod display",  45, 1, false, false, {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, FAINT},    "00001111122212"},
    {"mod marks",    30, 0, false, false, {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, SHOWN},    "00001111122222"},
    {"mod guides",   55, 0, false, false, {SHOWN, SHOWN, HIDDEN, SHOWN, SHOWN, SHOWN},   "00011221222222"},
    {"mod threats",  75, 0, false, false, {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, SHOWN},    "00012211222222"},
    {"mod effects",  65, 0, false, false, {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, SHOWN},    "02212222222222"},
    {"mod warnings", 99, 0, false, false, {SHOWN, SHOWN, SHOWN, SHOWN, SHOWN, SHOWN},    "22222222222222"},
};
constexpr int kKindsMost = 40;
struct Kinds {
    std::array<Rule, kKindsMost> all{};
    int count = 0;
    Kinds() { for (const Rule& r : kRules) all[static_cast<size_t>(count++)] = r; }
};
inline Kinds& kinds() { static Kinds k; return k; }
inline int add(const Rule& r) {  // its number for level, strength and says; -1: no room, or the rule is not whole: then it is always shown
    Kinds& k = kinds();
    if (k.count >= kKindsMost || !r.key || !r.events || std::strlen(r.events) != static_cast<size_t>(kColumns)) return -1;
    k.all[static_cast<size_t>(k.count)] = r;
    return k.count++;
}
inline int kindOfWidget(int widget) {
    for (int i = 0; i < kinds().count; ++i) if (kinds().all[static_cast<size_t>(i)].widget == widget) return i;
    return -1;
}
inline uint64_t bit(int kind) { return kind >= 0 && kind < kKindsMost ? 1ull << kind : 0; }

// What a Lua mod draws needs a kind too, and the mod does not have to say one. PART: the part of a bundle or the folder of the mod. A name
// that is not in the list goes by what is drawn.
enum class Drawn { rect, text, mark, icon, arrow, arrow3d };
struct PartKind { std::string_view part; Kind kind; };
constexpr PartKind kParts[] = {{"enemy-bars", MOD_THREAT_}, {"threat-arrows", MOD_THREAT_}, {"route-arrows", MOD_GUIDE_}, {"street-race", MOD_GUIDE_}, {"map-markers", MOD_MARK_},
                               {"home", MOD_MARK_}, {"injuries", MOD_MARK_}, {"prison", MOD_MARK_}, {"body-feel", MOD_EFFECT_}, {"chaos", MOD_EFFECT_}, {"hardcore", MOD_WARNING_},
                               {"dashboard", SPEED_}, {"traffic-law", SPEED_}, {"status", STATUS_}, {"wanted", WANTED_}, {"weapon", WEAPON_}, {"weather", WEATHER_}};
// The words of vh.draw_as.
constexpr PartKind kDrawAs[] = {{"display", MOD_DISPLAY_}, {"marker", MOD_MARK_}, {"guide", MOD_GUIDE_}, {"threat", MOD_THREAT_}, {"effect", MOD_EFFECT_}, {"warning", MOD_WARNING_}};
inline int kindSaid(std::string_view word) {  // -1: no such word
    for (const PartKind& k : kDrawAs) if (k.part == word) return k.kind;
    return -1;
}
inline int kindDrawn(std::string_view part, Drawn what, float w, float h) {  // w, h: a rectangle's, for a text h is its size
    if (what == Drawn::text && h >= 0.06f) return MOD_WARNING_;  // so large is only a countdown: "3", "GO!"
    for (const PartKind& k : kParts) if (k.part == part) return k.kind;
    if (what == Drawn::arrow || what == Drawn::arrow3d) return MOD_GUIDE_;
    if (what == Drawn::icon) return MOD_MARK_;
    if (what == Drawn::mark) return MOD_THREAT_;
    if (what == Drawn::rect && ((w >= 0.9f && h >= 0.9f) || (h >= 0.9f && w <= 0.1f))) return MOD_EFFECT_;  // a tint, or a dark edge
    return MOD_DISPLAY_;
}

// ---- Who decides ------------------------------------------------------------------------------------------------------------------------
enum Mode { AS_BEFORE, CALM_MODE, LITTLE, EVERYTHING, kModes };       // the row "What is shown when"
enum When { BY_SITUATION, WHEN_NEEDED, ALWAYS, kWhens };              // a widget's own choice (Arrange)
constexpr int kRoom[kModes] = {0, 10, 6, 0};                          // how much stands at once: a shown display takes 2, a faint one 1. 0: no limit
constexpr float kLowerAfter = 1.f, kRaiseAfter = 0.6f;                // seconds: less has to be wanted for that long, more has to wait after a change
constexpr float kHoldsRoom = 3.f;                                     // a place that came free is given away only after that: no coming and going around it
constexpr int kNeedCounts = 30;                                       // what matters right now goes before what has so many ranks more
constexpr float kFadeIn = 0.24f, kFadeOut = 0.30f;

class Director {
public:
    int mode = CALM_MODE;
    bool still = false;                        // no movement: everything changes at once
    std::array<uint8_t, kKindsMost> when{};    // When, for each kind

    // Once a frame. FACTS may be older, they are read a few times a second.
    void tick(const Facts& f, float dt) {
        dt = std::clamp(dt, 0.f, 0.5f);
        clock_ += dt;
        const Event before = event_;
        const Way beforeWay = way_;
        findEvent(f, dt);
        if (event_ != TALK || before != TALK) findWay(f, dt);  // no change while a panel has the keys
        for (int i = 0; i < kinds().count; ++i) {
            const auto k = static_cast<size_t>(i);
            if (f.need & bit(i)) needAt_[k] = clock_;
            if (f.urgent & bit(i)) urgentAt_[k] = clock_;
        }
        changed_ = event_ != before || way_ != beforeWay || !ran_;
        // A change to one of these is no flicker, it is another picture: at once.
        const bool cut = !ran_ || (event_ != before && (event_ <= TALK || before < DEAD));
        const bool panel = event_ == TALK && before == TALK && ran_ && mode == mode_;
        const bool first = !ran_;
        ran_ = true, mode_ = mode;
        if (!panel || cut) wish(f);
        else for (int i = 0; i < kinds().count; ++i) if (urgent(i)) wish_[static_cast<size_t>(i)] = SHOWN;
        for (int i = 0; i < kinds().count; ++i) settle(i, dt, cut || still, first || still);
    }

    // Nobody asks any more ("As before", no display "when needed", no mod that listens) and no tick follows: all of it is there again, at
    // once and in full. A tick without time alone raises no strength, and no level that changed less than a moment ago.
    void allThere() {
        tick(Facts{}, 0.f);
        wish_ = level_ = all(SHOWN), strength_ = ones(), lower_ = {}, since_ = longSince();
    }

    Event event() const { return event_; }
    Way way() const { return way_; }
    // Calm and moving: how you move says more.
    const char* word() const { return event_ == CALM && way_ != FOOT ? kWayWords[way_] : kEventWords[event_]; }
    const char* wayWord() const { return kWayWords[way_]; }
    bool changed() const { return changed_; }  // in the last tick
    bool ruled() const { return mode == CALM_MODE || mode == LITTLE; }
    // News of little importance: afterwards. Results, warnings, jobs, prompts and questions do not ask.
    bool newsWait() const {
        if (!ruled()) return false;
        return event_ == DEAD || event_ == ARRESTED || event_ == DARK || event_ == TALK || event_ == FIGHT || event_ == WANTED || event_ == CALL || event_ == CONVERSATION ||
               (event_ == MISSION && mode == LITTLE);
    }
    Level level(int kind) const { return kind < 0 || kind >= kinds().count ? SHOWN : static_cast<Level>(level_[static_cast<size_t>(kind)]); }
    float strength(int kind) const { return kind < 0 || kind >= kinds().count ? 1.f : strength_[static_cast<size_t>(kind)]; }
    // The display asks: HAS, there is something to show. True: it may. One that has nothing takes nobody's room.
    bool says(int kind, bool has) {
        if (kind < 0 || kind >= kinds().count) return has;
        const auto k = static_cast<size_t>(kind);
        if (mode == EVERYTHING && kinds().all[k].bare && when[k] == BY_SITUATION) has = true;
        if (has) thereAt_[k] = clock_;
        return has && level_[k] != HIDDEN;
    }
    bool there(int kind) const { return kind >= 0 && kind < kinds().count && clock_ - thereAt_[static_cast<size_t>(kind)] < 0.5f; }
    int room() const {  // taken now by what is there
        int sum = 0;
        for (int i = 0; i < kinds().count; ++i) if (there(i)) sum += kinds().all[static_cast<size_t>(i)].cost * level_[static_cast<size_t>(i)];
        return sum;
    }

private:
    static constexpr float kLongAgo = -1000.f;
    static std::array<uint8_t, kKindsMost> all(Level l) { std::array<uint8_t, kKindsMost> a{}; a.fill(l); return a; }
    static std::array<float, kKindsMost> ones() { std::array<float, kKindsMost> a{}; a.fill(1.f); return a; }

    double clock_ = 0.0;
    bool ran_ = false, changed_ = false;
    int mode_ = -1;
    Event event_ = LOADING;
    Way way_ = FOOT, nextWay_ = FOOT;
    float wayFor_ = 0.f;
    std::array<float, kEvents> up_{}, down_{};  // how long it has been true, and not
    std::array<bool, kEvents> on_{};
    std::array<double, kKindsMost> needAt_ = times(), urgentAt_ = times(), thereAt_ = times();
    std::array<uint8_t, kKindsMost> wish_ = all(SHOWN), level_ = all(SHOWN);
    std::array<float, kKindsMost> strength_ = ones(), lower_{}, since_ = longSince();
    static std::array<double, kKindsMost> times() { std::array<double, kKindsMost> a{}; a.fill(kLongAgo); return a; }
    static std::array<float, kKindsMost> longSince() { std::array<float, kKindsMost> a{}; a.fill(1000.f); return a; }

    bool needed(int kind) const { return clock_ - needAt_[static_cast<size_t>(kind)] < kNeedStays; }
    bool urgent(int kind) const { return clock_ - urgentAt_[static_cast<size_t>(kind)] < kNeedStays; }

    void findEvent(const Facts& f, float dt) {
        const bool now[kEvents] = {f.loading, f.film, f.pause, f.shop, f.studio, f.menu, f.photo, f.dead, f.arrested, f.dark, f.talk, f.fight, f.stars > 0, f.call,
                                   f.phone, f.conversation, f.prison, f.mission, f.armed && !f.seated, f.still >= kIdleAfter, true};
        if (f.loading || f.dead)  // another life: what was before counts no more
            for (int e = TALK; e < CALM; ++e) on_[static_cast<size_t>(e)] = false, up_[static_cast<size_t>(e)] = 0.f;
        event_ = CALM;
        for (int i = kEvents - 1; i >= 0; --i) {
            const auto e = static_cast<size_t>(i);
            if (now[i]) up_[e] += dt, down_[e] = 0.f;
            else down_[e] += dt, up_[e] = 0.f;
            if (now[i] && (up_[e] >= kEventDelay[i].in || kEventDelay[i].in == 0.f)) on_[e] = true;
            if (!now[i] && down_[e] >= kEventDelay[i].out) on_[e] = false;
            if (on_[e]) event_ = static_cast<Event>(i);
        }
    }
    void findWay(const Facts& f, float dt) {
        const Way now = f.swims ? SWIM : f.air ? FLY : !f.seated ? FOOT : f.water ? BOAT : f.driver ? DRIVE : RIDE;
        if (now != nextWay_) nextWay_ = now, wayFor_ = 0.f;
        wayFor_ += dt;
        if (now != way_ && (wayFor_ >= (way_ == FLY ? std::max(kLanded, kWayIn[now]) : kWayIn[now]) || !ran_ || event_ < DEAD)) way_ = now;
    }
    Level table(const Rule& r) const {
        if (event_ < DEAD) return HIDDEN;
        const int byEvent = r.events[event_ - DEAD] - '0';
        return static_cast<Level>(std::clamp(std::min<int>(byEvent, r.way[static_cast<size_t>(way_)]), 0, 2));
    }
    void wish(const Facts& f) {
        if (mode == AS_BEFORE || mode == EVERYTHING) {
            for (int i = 0; i < kinds().count; ++i) {
                const auto k = static_cast<size_t>(i);
                wish_[k] = when[k] != WHEN_NEEDED || needed(i) || (event_ == MENU && i == WEATHER_) ? SHOWN : HIDDEN;
            }
            return;
        }
        const bool quiet = event_ == TALK || event_ == CONVERSATION || event_ == CALL || event_ == PHONE;      // only what is urgent
        const bool gone = event_ < DEAD || event_ == DEAD || event_ == ARRESTED || event_ == DARK;             // not even that
        for (int i = 0; i < kinds().count; ++i) {
            const auto k = static_cast<size_t>(i);
            const Rule& r = kinds().all[k];
            Level to = table(r);
            const bool raise = !gone && r.way[static_cast<size_t>(way_)] != HIDDEN && (urgent(i) || (needed(i) && !quiet));
            if (when[k] == ALWAYS) to = SHOWN;
            else if (raise) to = SHOWN;
            else if (when[k] == WHEN_NEEDED) to = HIDDEN;
            else if (mode == LITTLE && (to == FAINT || r.ambient)) to = HIDDEN;
            if (when[k] != ALWAYS && ((i == MIRROR_ && (f.inside || !f.driver)) || (i == WEAPON_ && !f.armed))) to = HIDDEN;  // from inside the car has its own; bare hands say nothing
            if (event_ == MENU && i == WEATHER_) to = SHOWN;  // its row may put it into the menu
            wish_[k] = to;
        }
        // Too much at once: some have to step back. A place that came free only a moment ago holds back who would like to come, not who matters
        // now, and sends nobody away.
        const auto now = trimmed(0.5f), held = trimmed(kHoldsRoom);
        for (int i = 0; i < kinds().count; ++i) {
            const auto k = static_cast<size_t>(i);
            wish_[k] = held[k] < now[k] && !needed(i) ? std::min(now[k], std::max(held[k], level_[k])) : now[k];
        }
    }
    // The wishes with as much of each as there is room, the highest ranks first. AGO: who had something to show within these seconds counts.
    // One that is always to be there takes its room before.
    std::array<uint8_t, kKindsMost> trimmed(float ago) const {
        std::array<uint8_t, kKindsMost> to = wish_;
        std::array<int, kKindsMost> queue{}, rank{};
        int waiting = 0, left = kRoom[mode];
        for (int i = 0; i < kinds().count; ++i) {
            const auto k = static_cast<size_t>(i);
            const Rule& r = kinds().all[k];
            if (!r.cost || clock_ - thereAt_[k] >= ago) continue;
            if (when[k] == ALWAYS) { left -= to[k] * r.cost; continue; }
            rank[k] = r.rank + (needed(i) || urgent(i) ? kNeedCounts : 0);
            int at = waiting++;
            for (; at > 0 && rank[static_cast<size_t>(queue[static_cast<size_t>(at - 1)])] < rank[k]; --at) queue[static_cast<size_t>(at)] = queue[static_cast<size_t>(at - 1)];
            queue[static_cast<size_t>(at)] = i;
        }
        for (int q = 0; q < waiting; ++q) {
            const int i = queue[static_cast<size_t>(q)];
            const auto k = static_cast<size_t>(i);
            const int cost = kinds().all[k].cost;
            if (!urgent(i)) to[k] = static_cast<uint8_t>(std::min<int>(to[k], std::max(0, left / cost)));
            if (mode == LITTLE && to[k] == FAINT) to[k] = HIDDEN;
            left -= to[k] * cost;
        }
        return to;
    }
    void settle(int i, float dt, bool atOnce, bool noFade) {
        const auto k = static_cast<size_t>(i);
        since_[k] += dt;
        const uint8_t to = wish_[k];
        lower_[k] = to < level_[k] ? lower_[k] + dt : 0.f;
        const bool go = to < level_[k] ? lower_[k] >= kLowerAfter : to > level_[k] && (since_[k] >= kRaiseAfter || urgent(i));
        if (to != level_[k] && (go || atOnce)) level_[k] = to, since_[k] = 0.f, lower_[k] = 0.f;
        const float goal = level_[k] == SHOWN ? 1.f : level_[k] == FAINT ? kFaint : 0.f;
        if (noFade) strength_[k] = goal;
        else strength_[k] = goal > strength_[k] ? std::min(goal, strength_[k] + dt / kFadeIn) : std::max(goal, strength_[k] - dt / kFadeOut);
    }
};

}  // namespace vhscene
