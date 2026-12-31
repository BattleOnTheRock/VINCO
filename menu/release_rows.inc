// =====================================================================================================================
// Release test, part "rows" (2026-12-22, see release_test.h). Presses menu rows that no log and no tester has
// confirmed yet, the way a click does (the row's own callback), reads from the GAME what came of it, takes a picture, puts
// the row back and reads again. One log line a row:
//   release test: RESULT PASS row Vitals > Heal completely - health: 90 before, 200 after
// PASS only when the game's own answer says so. LOOK: only an eye can say (picture). tools/log_evidence.py collects these
// lines and lists the rows for menu/confirmed_rows.inc. Included by release_test.inc.
// =====================================================================================================================
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "

// ---------------------------------------------------------------------------------------------------- a row by its name
MenuRow* rowOf(const std::string& key) {  // "Vitals > God mode", as docs/FEATURES.md and confirmed_rows.inc write it
    const size_t cut = key.find(VH_IN);
    if (cut == std::string::npos) return nullptr;
    const std::string tab = key.substr(0, cut), row = key.substr(cut + sizeof(VH_IN) - 1);
    for (const RdTab& t : g_rdTabs) {
        if (t.name != tab || t.page < 0 || static_cast<size_t>(t.page) >= g_book.sheets.size()) continue;
        for (const MenuRow& it : g_book.sheets[static_cast<size_t>(t.page)].rows) {
            if (it.read.heading) continue;
            if (!it.stands.parts.empty()) {
                for (const RdPart& p : it.stands.parts)
                    if (p.kind != 3 && it.caption + VH_IN + (p.text.empty() ? p.label : p.text) == row) return rdPartTarget(p);
            } else if (it.stands.page >= 0 && vhui::stripLab(it.caption) == row) return rdRefTarget(it);
        }
    }
    return nullptr;
}
bool g_editSwitch = false;  // set while a row is put back
struct Kept { std::string key; int value; };
std::vector<Kept> g_kept;  // rows that stand differently now, with their own value; put back at the end, however it ends
// Turns a switch or a choice to `to`, runs an action. False: the row is not there, or cannot be used.
bool press(const std::string& key, int to = 1) {
    MenuRow* it = rowOf(key);
    if (!it || (it->held.locked && !it->held.lab)) return false;
    auto keep = [&](int now) {
        if (g_editSwitch) return;
        for (const Kept& k : g_kept) if (k.key == key) return;
        g_kept.push_back({key, now});
    };
    if (it->onOff.at) {
        const bool on = to != 0;
        keep(*it->onOff.at ? 1 : 0);
        if (*it->onOff.at == on) return true;
        *it->onOff.at = on;
        callRow(it->onOff.then, on);
        return true;
    }
    if (it->oneOf.at && !it->oneOf.texts.empty()) {
        keep(*it->oneOf.at);
        to = std::clamp(to, 0, static_cast<int>(it->oneOf.texts.size()) - 1);
        if (*it->oneOf.at == to) return true;
        *it->oneOf.at = to;
        callRow(it->oneOf.then, to);
        return true;
    }
    if (!it->button.run) return false;
    const auto run = it->button.run;  // a copy: the row may be built anew while it runs
    run();
    return true;
}
bool rowPressed(const std::string& key) { return press(key); }
int optionsOf(const std::string& key) { const MenuRow* it = rowOf(key); return it && it->oneOf.at ? static_cast<int>(it->oneOf.texts.size()) : 0; }
std::string optionOf(const std::string& key, int i) { const MenuRow* it = rowOf(key); return it && i >= 0 && static_cast<size_t>(i) < it->oneOf.texts.size() ? it->oneOf.texts[static_cast<size_t>(i)] : std::string("?"); }
int valueOf(const std::string& key) { const MenuRow* it = rowOf(key); return !it ? -1 : it->onOff.at ? *it->onOff.at : it->oneOf.at ? *it->oneOf.at : -1; }
void putBack(const std::string& key) {
    for (size_t i = 0; i < g_kept.size(); ++i)
        if (g_kept[i].key == key) {
            const Kept k = g_kept[i];
            g_kept.erase(g_kept.begin() + static_cast<std::ptrdiff_t>(i));
            g_editSwitch = true;
            press(k.key, k.value);
            g_editSwitch = false;
            return;
        }
}
// Types a name into the row that asks for one, then Enter: through the same buffer as the keyboard.
void typeName(const std::string& text) {
    if (!g_textEdit) return;
    { std::lock_guard<std::mutex> lock(g_textEditLock); g_textEditBuf = text; }
    g_textEditDone = true;
    g_textEdit = false;
}

// ---------------------------------------------------------------------------------------------------- one check
using Num = std::function<double()>;
using Same = std::function<bool(double before, double now)>;
struct Check {
    std::string key, what;                       // the row, and what is read
    Num read;
    Same good, back;                             // back: also read again after the row was put back
    std::function<void()> prep, act, then, undo; // act: instead of pressing; then: once, thenMs after it; undo: instead of putting back
    std::function<std::string()> why;            // not empty: cannot be tried now
    ULONGLONG prepMs = 0, thenMs = 300, most = 3000;
    int to = 1;
    bool hold = false;                           // must still be so at the end of `most` (else: as soon as it is)
    bool soft = false;                           // the answer's meaning is not certain in this build: LOOK instead of FAIL
    bool picture = true;
    Check(std::string k, std::string w, Num r, Same g) : key(std::move(k)), what(std::move(w)), read(std::move(r)), good(std::move(g)) {}
    Check& Prep(std::function<void()> f, ULONGLONG ms = 400) { prep = std::move(f), prepMs = ms; return *this; }
    Check& Act(std::function<void()> f) { act = std::move(f); return *this; }
    Check& Then(std::function<void()> f, ULONGLONG ms = 300) { then = std::move(f), thenMs = ms; return *this; }
    Check& Undo(std::function<void()> f) { undo = std::move(f); return *this; }
    Check& Back(Same f) { back = std::move(f); return *this; }
    Check& Why(std::function<std::string()> f) { why = std::move(f); return *this; }
    Check& Most(ULONGLONG ms) { most = ms; return *this; }
    Check& To(int v) { to = v; return *this; }
    Check& Hold() { hold = true; return *this; }
    Check& Soft() { soft = true; return *this; }
    Check& NoPicture() { picture = false; return *this; }
};
std::string num(double v) {
    if (!std::isfinite(v)) return "not readable";
    std::string s = fmt(std::fabs(v) >= 100.0 || v == std::floor(v) ? "%.0f" : "%.2f", v);
    return s;
}
void rowResult(int verdict, const std::string& key, const std::string& detail) { result(verdict, "row " + key, detail); }
void check(const Check& given) {
    struct Run { double before = NAN, after = NAN; bool ok = false, off = false, thenDone = false, prepped = false, already = false; ULONGLONG at = 0; };
    const auto c = std::make_shared<Check>(given);
    const auto r = std::make_shared<Run>();
    add(c->key, c->prepMs + c->most + 3000, [c, r](ULONGLONG t) {
        if (t == 0) {
            *r = {};
            std::string no = c->why ? c->why() : std::string();
            if (no.empty() && !rowOf(c->key)) no = "the menu has no such row";
            if (!no.empty()) { rowResult(SKIP, c->key, no); r->off = true; return true; }
            r->prepped = true;
            if (c->prep) c->prep();
        }
        if (!g_phase) {
            if (t < c->prepMs) return false;
            g_phase = 1;
            r->before = c->read();
            r->already = !c->hold && std::isfinite(r->before) && c->good(r->before, r->before);  // then a PASS proves nothing
            r->at = t;
            if (c->act) c->act();
            else if (!press(c->key, c->to)) { rowResult(SKIP, c->key, "the row cannot be used now"); r->off = true; return true; }
            return false;
        }
        const ULONGLONG since = t - r->at;
        if (c->then && !r->thenDone) {
            if (since < c->thenMs) return false;
            r->thenDone = true;
            c->then();
            return false;
        }
        r->after = c->read();
        r->ok = std::isfinite(r->after) && c->good(r->before, r->after);
        return c->hold ? since >= c->most : r->ok || since >= c->most;
    });
    if (c->picture) shot("row-" + c->key, [r] { return !r->off; });
    add(c->key + ": back", c->most + 3000, [c, r](ULONGLONG t) {
        if (r->off) { r->prepped && c->undo ? c->undo() : putBack(c->key); return true; }
        if (t == 0) c->undo ? c->undo() : putBack(c->key);
        if (t < 250) return false;
        const std::string said = c->what + ": " + num(r->before) + " before, " + num(r->after) + " after" + (r->already ? " (it was so before the press: no proof)" : "");
        const int good = r->already ? LOOK : PASS;
        if (!c->back) { rowResult(r->ok ? good : c->soft ? LOOK : FAIL, c->key, said); return true; }
        const double now = c->read();
        const bool home = std::isfinite(now) && c->back(r->before, now);
        if (!home && t < c->most) return false;
        rowResult(r->ok && home ? good : c->soft ? LOOK : FAIL, c->key, said + ", " + num(now) + (home ? " when put back" : " when put back, WHICH IS WRONG"));
        return true;
    });
}
// Rows only an eye can judge: every option (or ON) for a moment, one picture each.
void look(const std::string& key, int from = -1, int to = -1, ULONGLONG settle = 700, std::function<void()> each = nullptr) {
    const MenuRow* it = rowOf(key);
    if (!it) { once(key, [key] { rowResult(SKIP, key, "the menu has no such row"); }); return; }
    const bool flag = it->onOff.at != nullptr;
    const int last = flag ? 1 : it->oneOf.at ? static_cast<int>(it->oneOf.texts.size()) - 1 : 0;
    if (from < 0) from = flag ? 1 : 0;
    if (to < 0 || to > last) to = last;
    for (int v = from; v <= to; ++v) {
        once(key, [key, v, each] { press(key, v); if (each) each(); });
        wait(settle, key.c_str());
        shot("look-" + key + (flag ? "" : "-" + optionOf(key, v)));
    }
    once(key, [key, from, to] { putBack(key); rowResult(LOOK, key, fmt("%d picture(s)", to - from + 1)); });
}
Same rises(double by) { return [by](double b, double n) { return n > b + by; }; }
Same falls(double by) { return [by](double b, double n) { return n < b - by; }; }
Same is(double v, double off = 0.01) { return [v, off](double, double n) { return std::fabs(n - v) <= off; }; }
Same stays(double off) { return [off](double b, double n) { return std::fabs(n - b) <= off; }; }

// ---------------------------------------------------------------------------------------------------- what is needed
Ped g_person{};
Object g_block{};
std::vector<Entity> g_made;  // vehicles and people the rows spawned
size_t g_spawnMark = 0;
struct Before {
    bool set = false, never = false, labs = false, all = false;
    size_t positions = 0, cars = 0, mine = 0, people = 0;
    std::vector<vhgs::Place> places;
    // what single rows hold meanwhile, here so that rowsEnd() can give it back after a stop in the middle (they were statics of their steps)
    int clothesSet = -1, profile = -1;   // the free place of a set of clothes and of a settings profile the test filled; -1: none
    bool shown = false, turned = false;  // "Keep the place" as it stood, and whether the test turned it
    std::filesystem::path snapshot;      // the menu's newest settings snapshot before the row LOAD wrote its own
    size_t hired = 0;                    // bodyguards the test hired
    bool ride = true, rideSet = false;   // "Ride with me" as it stood
    // the vest the row "Body armour: FILL" put on: which, whether you wore it yourself, how many you own, what you wore before
    bool vestSet = false, vestWasOn = false;
    uint32_t vest = 0;
    int vestOwned = 0;
    std::vector<vinco::dresser::Piece> vestBefore;
} g_was;

// People are not all of size 1 in this game: Jason stands at 1.03 (log of 2026-12-22). Back means as before.
const Same same = [](double b, double n) { return std::fabs(n - b) < 0.015; };
const Same tenMore = [](double b, double n) { return std::fabs(n - b * 1.10) < 0.015; };
double sizeOf(const Ped& p) {  // character_height.inc: the scale the game holds for a person
    float was = 0.f, now = 0.f;
    return vhheight::ready() && vhheight::scale(p, -1.f, &was, &now) == vhheight::kDone ? static_cast<double>(now) : static_cast<double>(NAN);
}
Vector3 here() { return ENTITY::GET_ENTITY_COORDS(me(), FALSE); }
double health() { return ENTITY::GET_ENTITY_HEALTH(me()); }
void setHealth(float share) {
    const Ped p = me();
    setGod(false);
    ENTITY::SET_ENTITY_HEALTH(p, static_cast<int>(static_cast<float>(ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE)) * share), Entity{}, FALSE, FALSE);
}
// On 2026-12-28 the test's car had hit a lamp post, a passer-by pulled you out of it, and all 25 rows of cars after that were skipped. So you get in
// again while the car stands near and nobody sits at its wheel.
bool g_atWheel = false;  // the rows of now want you in the test's car
std::string needCar() {
    if (g_atWheel && !myVehicle().valid() && g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car) && distanceBetween(ENTITY::GET_ENTITY_COORDS(g_car, FALSE), here()) < 60.f &&
        VEHICLE::IS_VEHICLE_SEAT_FREE(g_car, -1)) {
        line("the test's car: you were out of it, back to the wheel");
        PED::SET_PED_INTO_VEHICLE(me(), g_car, -1);
    }
    return myVehicle().valid() ? "" : "no test car";
}
std::string needPed() { return g_person.valid() && ENTITY::DOES_ENTITY_EXIST(g_person) ? "" : "no test person"; }
double metresTo(const Entity& e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e) ? distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), here()) : NAN; }
double thereIs(const Entity& e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e) ? 1.0 : 0.0; }
double spawnedNow() {  // entities the menu made since the test began that stand in the world
    int n = 0;
    for (size_t i = std::min(g_spawnMark, g_spawned.size()); i < g_spawned.size(); ++i) n += ENTITY::DOES_ENTITY_EXIST(g_spawned[i].e) != FALSE;
    return n;
}
void clearSpawned() {  // all but the car you sit in and the test person
    for (size_t i = std::min(g_spawnMark, g_spawned.size()); i < g_spawned.size(); ++i) {
        Entity e = g_spawned[i].e;
        if (!e.valid() || e == g_person || e == g_block || (myVehicle().valid() && e == myVehicle()) || e == g_car) continue;
        if (ENTITY::DOES_ENTITY_EXIST(e)) clearAway(e);
    }
    g_spawned.resize(std::min(g_spawnMark, g_spawned.size()));
}
uint64_t smallProp() {
    for (const char* want : {"cone", "crate", "box", "chair"})
        for (const auto& r : g_objectRecords) {
            std::string n = displayName(r);
            for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (n.find(want) != std::string::npos) return std::strtoull(r.model_hash.c_str(), nullptr, 16);
        }
    return 0;
}
void takeCar(const char* why, bool sit) {
    static constexpr uint64_t kCar = 0x1E4C5B339626C217ull;
    add(why, 12000, [sit](ULONGLONG t) {
        const Ped p = me();
        if (t == 0 && (!g_car.valid() || !ENTITY::DOES_ENTITY_EXIST(g_car))) {
            float turn = ENTITY::GET_ENTITY_HEADING(p);
            Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0.f, 6.f, 0.5f));
            groundForCar(&at, &turn);
            g_car = Vehicle{};
            if (!spawnVehicle(kCar, at, turn, &g_car) || !g_car.valid()) { result(FAIL, "Rows: test car", "the game gave no car (log)"); return true; }
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_car, TRUE, TRUE);
            vhdown::setDown(g_car, "vehicle", kCar, ENTITY::GET_ENTITY_COORDS(p, FALSE));  // as for a car of the menu: it hung two metres up on the pictures of 417 and 419
        }
        if (t < 900) return false;
        if (sit && !myVehicle().valid() && t < 8000) { if (g_car.valid()) PED::SET_PED_INTO_VEHICLE(p, g_car, -1); return false; }
        g_atWheel = sit;
        return true;
    });
}
// Out of the vehicle, in three ways one after the other: on 2026-12-27 the first alone left you at the wheel (416, 419). True as soon as you are on foot;
// the line in the log says which way it was. T: how long this has been tried.
bool outOfTheCar(ULONGLONG t) {
    static int way = 0;
    if (t == 0) way = 0;
    const Vehicle in = myVehicle();
    if (!in.valid()) {
        if (way) line(fmt("out of the car: by the way %d of 3 after %llu ms", way, t));
        way = 0;
        return true;
    }
    if (const int now = t < 700 ? 1 : t < 3000 ? 2 : 3; now != way) {
        way = now;
        if (way == 1) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        else if (way == 2) TASK::TASK_LEAVE_ANY_VEHICLE(me(), 0, 0);
        else ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(in, vec(-2.4f, 0.f, 0.6f)), FALSE, FALSE, FALSE, 0.f);
    }
    return false;
}
void leaveCar(bool gone) {
    add("out of the car", 7000, [gone](ULONGLONG t) {
        g_atWheel = false;
        const bool out = outOfTheCar(t);
        if (t < 800 || (!gone && !out && t < 6000)) return false;
        if (!gone && !out) line("out of the car: none of the three ways did it");
        if (gone && g_car.valid()) clearAway(g_car);
        return true;
    });
}
// A measured pair: `measure` runs once as things are and once with the row; both numbers go into one verdict.
struct Pair { double a = NAN, b = NAN; };

// ---------------------------------------------------------------------------------------------------- ME
#include "release_training.inc"
void addMe() {
    check(Check("Vitals" VH_IN "Heal completely", "health", health, [](double, double n) { return n >= ENTITY::GET_ENTITY_MAX_HEALTH(me(), FALSE) - 1; })
              .Prep([] { setHealth(0.6f); }).Undo([] { setGod(true); }));
    check(Check("Vitals" VH_IN "Put me right", "the game shows you (1 yes)", [] { return ENTITY::IS_ENTITY_VISIBLE(me()) ? 1.0 : 0.0; }, is(1))
              .Prep([] { ENTITY::SET_ENTITY_VISIBLE(me(), FALSE), PLAYER::SET_MAX_WANTED_LEVEL(0); }).Undo([] { setGod(true); }));
    check(Check("Vitals" VH_IN "Fast health regeneration", "health after 5 s", health, rises(12))
              .Prep([] { setHealth(0.55f); }).Most(5000).Hold().Undo([] { putBack("Vitals" VH_IN "Fast health regeneration"); makeWhole(); setGod(true); }));
    check(Check("Moves" VH_IN "Invisible", "the game shows you (1 yes)", [] { return ENTITY::IS_ENTITY_VISIBLE(me()) ? 1.0 : 0.0; }, is(0)).Back(is(1)));
    // a person on foot hardly takes a push (0.17 m): lifted a metre instead, frozen you hang there, free you fall
    static float ground = 0.f;
    check(Check("Moves" VH_IN "Hold your position", "metres above the ground 2 s after being lifted 1 m", [] { return static_cast<double>(here().z - ground); }, [](double, double n) { return n > 0.7; })
              .Prep([] { ground = here().z; }).Then([] { ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), vec(here().x, here().y, ground + 1.f), FALSE, FALSE, FALSE, 0.f); }).Most(2000).Hold()
              .Undo([] { putBack("Moves" VH_IN "Hold your position"); ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE); })
              .Back([](double, double n) { return n < 0.4; }));
    auto inScenario = [] {
        for (int i = 0; i < kEmoteCount; ++i) if (PED::IS_PED_USING_SCENARIO_HASH(me(), kEmotes[i].hash)) return static_cast<double>(i);
        return -1.0;
    };
    for (int e : {1, 2})
        check(Check("Moves" VH_IN "Emote" VH_IN "Emote", "emote the game plays (-1 none)", inScenario, is(e)).To(e)
                  .Act([e] { press("Moves" VH_IN "Emote" VH_IN "Emote", e); emotePlay(); }).Most(7000).Undo([] { putBack("Moves" VH_IN "Emote" VH_IN "Emote"); }));
    check(Check("Moves" VH_IN "Emote" VH_IN "STOP", "emote the game plays (-1 none)", inScenario, is(-1)).Prep([] { emotePlay(); }, 3000).Most(5000)
              .Why([] { return std::string(kEmoteCount < 3 ? "no emotes" : ""); }));
    // dances: the one that belongs to style, strength and body runs. Whether one sees it say the pictures
    auto inDance = [] {
        for (const Dance* d = kDances; d->scenario; ++d) if (PED::IS_PED_USING_SCENARIO_HASH(me(), d->hash)) return static_cast<double>(d->style * 10 + d->strength);
        return -1.0;
    };
    auto wanted = [](double, double n) { const Dance* const d = danceFor(g_danceStyle, g_danceStrength + 1, !PED::IS_PED_MALE(me())); return d && n == d->style * 10 + d->strength; };
    auto stopped = [] { TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE); g_dance = nullptr; };
    for (int s : {1, 3})
        check(Check("Moves" VH_IN "Dance" VH_IN "Style", "dance the game plays: style * 10 + strength (-1 none)", inDance, wanted).To(s)
                  .Act([s] { press("Moves" VH_IN "Dance" VH_IN "Style", s); dancePlay(); }).Most(9000).Undo([stopped] { stopped(); putBack("Moves" VH_IN "Dance" VH_IN "Style"); }));
    check(Check("Moves" VH_IN "Dance" VH_IN "Strength", "dance the game plays: style * 10 + strength (-1 none)", inDance, wanted).To(2)
              .Act([] { press("Moves" VH_IN "Dance" VH_IN "Strength", 2); dancePlay(); }).Most(9000).Undo([stopped] { stopped(); putBack("Moves" VH_IN "Dance" VH_IN "Strength"); }));
    check(Check("Moves" VH_IN "Dance" VH_IN "DANCE", "dance the game plays: style * 10 + strength (-1 none)", inDance, wanted).Most(9000).Undo(stopped));
    // body parts: what the body controls hold in the game
    static const char* const kPart[] = {"Look" VH_IN "Body parts" VH_IN "Chest", "Look" VH_IN "Body parts" VH_IN "Belly", "Look" VH_IN "Body parts" VH_IN "Hips",
                                        "Look" VH_IN "Body parts" VH_IN "Legs", "Look" VH_IN "Body parts" VH_IN "Arms", "Look" VH_IN "Body parts" VH_IN "Back"};  // whole keys: the coverage check reads them here
    for (int i = 0; i < 6; ++i)
        check(Check(kPart[i], "size the game holds for it", [i] {
                  cstudio::readBody();
                  const auto& r = cstudio::g_read;
                  return !r.ok ? static_cast<double>(NAN) : static_cast<double>(r.part[i][0] + r.part[i][1]);
              }, rises(0.02)).To(6).Most(4000).Back(stays(0.04)));
    check(Check("Look" VH_IN "Character height", "size of your body", [] { return sizeOf(me()); }, tenMore).To(15).Most(6000).Back(same));
    addTraining();
}
std::unordered_set<uint32_t> g_wornBefore;
double wornDiffer() {
    wstudio::refreshWorn();
    if (!wstudio::g_canRead) return NAN;
    int n = 0;
    for (uint32_t i : wstudio::g_on) n += !g_wornBefore.count(i);
    for (uint32_t i : g_wornBefore) n += !wstudio::g_on.count(i);
    return n;
}
void uniformStep(const char* key, const char* what, Same good, std::function<void()> prep = [] {}) {
    check(Check(key, what, wornDiffer, [good](double b, double n) { return !vhuni::g_job.kind && good(b, n); }).Prep(std::move(prep), 700).Most(14000).Undo([] {}));
}
int uniformAt(int which, const char* part = "") {  // the place of a uniform for your kind of body in the row "Uniform look"; -1: there is none
    const auto& all = vinco::dresser::uniforms();
    const bool woman = !PED::IS_PED_MALE(me());
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].woman == woman && all[i].name.find(part) != std::string::npos && which-- == 0) return static_cast<int>(i);
    return -1;
}
void pickUniform(int which) {
    press("Look" VH_IN "Uniform goes on as", 0);
    press("Look" VH_IN "Uniform look" VH_IN "Uniform look", uniformAt(which));
    press("Look" VH_IN "Uniform look" VH_IN "No.", 0);
}
void vestBack() {  // the vest of the test comes off again; also after a stop in the middle (rowsTrim), where it stayed on until 2026-12-26
    Before& w = g_was;
    if (!std::exchange(w.vestSet, false)) return;
    const int more = wardrobeCount(w.vest) - w.vestOwned;
    line(fmt("vest: %s before, %s", w.vestWasOn ? "on" : "not on", more > 0 ? "went on through the wardrobe: one more is yours now, unless you load" : "nothing was added to the wardrobe"));
    if (w.vestWasOn) return;
    vinco::dresser::takeOff(w.vest);  // notes what is worn as your own clothes, and that is with the vest: the look of before counts
    if (!w.vestBefore.empty()) vinco::dresser::rememberOwn(static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(me())), w.vestBefore);
}
void addVest() {  // armour is there only with a vest: without one the row has to put one on
    check(Check("Vitals" VH_IN "Body armour" VH_IN "FILL", "the game gives you armour and all of it is there (1 yes)", [] { return vinco::armour::full() ? 1.0 : 0.0; },
                [](double, double n) { return n > 0.5 && !vinco::armour::busy(); })
              .Prep([] {
                  Before& w = g_was;
                  w.vest = vinco::armour::kVest[PED::IS_PED_MALE(me()) ? 0 : 1];
                  const auto worn = vinco::dresser::worn(me());
                  w.vestWasOn = worn && vinco::dresser::isIn(*worn, w.vest);
                  w.vestBefore = worn.value_or(std::vector<vinco::dresser::Piece>{});
                  w.vestOwned = wardrobeCount(w.vest);
                  w.vestSet = true;
              })
              .Most(24000)
              .Undo([] {}));  // the vest stays on for the next step
    // The Status widget stands in for the game's own HUD, so it shows the armour while a vest is worn (the audit of 2026-12-26 added the
    // bar; nobody had seen it in the game). Here the vest is on and the armour full: the bar has to be there, and a picture shows it.
    add("status widget: the armour bar", 6000, [](ULONGLONG t) {
        if (t == 0) press("View" VH_IN "Status widget", 1), press("View" VH_IN "Status widget: hide full values", 0), press("View" VH_IN "No value twice", 0);
        if (t < 1700) return false;  // the widget reads twice a second
        const bool full = vinco::armour::full();
        result(!full ? SKIP : vhgs::g_st.armour && vhgs::g_st.armourV > 0.9f ? PASS : FAIL, "Status widget: the armour bar while a vest is worn",
               !full ? std::string("not run: the row before gave no armour") : fmt("the widget %s armour, %.0f %% of it", vhgs::g_st.armour ? "reads" : "reads NO", static_cast<double>(vhgs::g_st.armourV) * 100.0));
        return true;
    });
    shot("status-widget-armour", [] { return vinco::armour::full(); });
    once("vest: as before", [] { putBack("View" VH_IN "Status widget: hide full values"), putBack("View" VH_IN "Status widget"), putBack("View" VH_IN "No value twice"); vestBack(); });
}
void addClothes() {
    once("clothes: what you wear", [] { wstudio::refreshWorn(); g_wornBefore = wstudio::g_on; });
    uniformStep("Look" VH_IN "Uniform look" VH_IN "WEAR", "pieces that differ from your own", rises(0.5), [] { pickUniform(1); });
    uniformStep("Look" VH_IN "Uniform: undo" VH_IN "OWN LOOK", "pieces that differ from your own", is(0));
    check(Check("Look" VH_IN "Uniform piece" VH_IN "Uniform pieces", "pieces of this look for your body", [] { return static_cast<double>(vhuni::g_list.size()); },
                [](double, double n) { return n > 0.5 && !vhuni::g_job.kind; })
              .Prep([] { pickUniform(2); press("Look" VH_IN "Uniform piece" VH_IN "Uniform pieces", 0); }, 700).Act([] { vhuni::refreshPieces(); }).Most(14000).Undo([] {}).NoPicture());
    uniformStep("Look" VH_IN "Uniform piece" VH_IN "PUT ON", "pieces that differ from your own", rises(0.5),
                [] { press("Look" VH_IN "Uniform piece" VH_IN "Uniform piece", 0); });
    uniformStep("Look" VH_IN "Uniform: undo" VH_IN "PIECES OFF", "pieces that differ from your own", [](double b, double n) { return n < b; });
    once("clothes: your own again", [] { if (wornDiffer() > 0.5 && !vhuni::g_job.kind) vhuni::ownLook(); });
    add("clothes: your own again", 15000, [](ULONGLONG t) { return t > 1500 && !vhuni::g_job.kind; });
    addVest();
    // a set: saved in a free place, a piece changed, the set put on, the place emptied
    static int& free = g_was.clothesSet;
    auto needFree = [] { return std::string(free < 0 ? "all five places hold a set of yours" : ""); };
    once("clothes: a free place for a set", [] {
        vhx::setsRead();
        free = -1;
        for (int i = 0; i < vhx::kSets; ++i) if (!vhx::g_sets[i].model) free = i;
    });
    check(Check("Look" VH_IN "Set of clothes and weapons" VH_IN "SAVE", "clothes in the set", [] { return free < 0 ? 0.0 : static_cast<double>(vhx::g_sets[free].clothes.size()); }, rises(0.5))
              .Why(needFree).Prep([] { press("Look" VH_IN "Set of clothes and weapons" VH_IN "Set", free); wstudio::refreshWorn(); g_wornBefore = wstudio::g_on; }).Undo([] {}).NoPicture());
    once("clothes: a piece over the set", [] { if (free >= 0) press("Look" VH_IN "Uniform piece" VH_IN "PUT ON"); });
    add("clothes: a piece over the set", 12000, [](ULONGLONG t) { return free < 0 || (t > 1000 && !vhuni::g_job.kind); });
    check(Check("Look" VH_IN "Set of clothes and weapons" VH_IN "PUT ON", "pieces that differ from the set", wornDiffer, [](double, double n) { return !vhuni::g_job.kind && n < 0.5; })
              .Why(needFree).Most(14000).Undo([] {}));
    once("clothes: the place is free again", [] {
        if (free >= 0) vhx::g_sets[free] = {}, vhx::setsWrite(), free = -1;
        for (const char* k : {"Look" VH_IN "Set of clothes and weapons" VH_IN "Set", "Look" VH_IN "Uniform piece" VH_IN "Uniform piece", "Look" VH_IN "Uniform piece" VH_IN "Uniform pieces",
                              "Look" VH_IN "Uniform look" VH_IN "No.", "Look" VH_IN "Uniform look" VH_IN "Uniform look", "Look" VH_IN "Uniform goes on as"}) putBack(k);
        if (wornDiffer() > 0.5 && !vhuni::g_job.kind) vhuni::ownLook();
    });
    add("clothes: your own again", 15000, [](ULONGLONG t) { return t > 1500 && !vhuni::g_job.kind; });
}
// How the police come to two stars, first as it is and then with the row on, in the same street. Three runs had nobody at all in twenty seconds, with the
// stars there (3 of them, the score 1000): at two quiet places, and downtown the first officer took 6 to 34 s on twelve recordings.
void wholeTo(const char* say, Vector3 at, const char* name);  // release_wholescene.inc
struct Dispatch {
    std::vector<Ped> known;     // officers who were there before the stars
    std::vector<Ped> came;
    ULONGLONG next = 0, stars = 0, first = 0, told = 0;
    double nearest = 1e9;
    int most = 0, again = 0, held = 0;  // held: seconds with the two stars
};
Dispatch g_sent[2];             // 0: the row off, 1: on
void addDispatch() {
    static const std::string k = "Wanted" VH_IN "Police dispatch off";
    if (rehearsal()) return once(k, [] { rowResult(SKIP, k, "only in the game"); });
    static constexpr ULONGLONG kFills = 8000, kLongest = 75000, kAtLeast = 45000, kAfterFirst = 6000;  // ms; an officer who reaches you arrests you after some 20 s, and that costs money
    wholeTo("police: a street in the town", vec(kDowntown[0], kDowntown[1], 0.f), "Downtown Metro Station");
    wait(9000, "police: the street fills");
    for (int pass = 0; pass < 2; ++pass)
        add(k + (pass ? ": on" : ": off"), kFills + kLongest + 5000, [pass](ULONGLONG t) {
            Dispatch& d = g_sent[pass];
            if (t == 0) {
                d = {};
                dropStars();
                if (pass && !g_sent[0].most) {  // nothing to compare with
                    putBack(k);
                    rowResult(SKIP, k, fmt("nobody came to 2 stars in %.0f s even with the row off (lines \"police dispatch\")", static_cast<double>(kLongest) / 1000.0));
                    return true;
                }
                MISC::CLEAR_AREA(here(), 200.f, 0);
                press(k, pass);
            }
            if (t < kFills) return false;  // the street fills again, and those already on their way are gone
            const auto officers = [] {
                std::vector<Ped> all;
                for (const Ped& q : peopleNearby(150.f, 64, 8)) if (policePed(q)) all.push_back(q);
                return all;
            };
            const auto in = [](const std::vector<Ped>& all, const Ped& q) { return std::find(all.begin(), all.end(), q) != all.end(); };
            if (!d.stars) d.stars = t, d.known = officers(), giveStars(2);
            const ULONGLONG since = t - d.stars;
            if (since >= 1000 && t >= d.next) {
                d.next = t + 1000;
                const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
                if (stars < 2) ++d.again, giveStars(2);
                else ++d.held;
                int now = 0;
                double nearest = 1e9;
                for (const Ped& q : officers()) {
                    if (in(d.known, q)) continue;
                    ++now, nearest = std::min(nearest, metresTo(q));
                    if (!in(d.came, q)) d.came.push_back(q);
                    if (!d.first) d.first = since;
                }
                d.most = std::max(d.most, now), d.nearest = std::min(d.nearest, nearest);
                if (since >= d.told) {
                    d.told = since + 5000;
                    line(fmt("police dispatch: row %s, %.0f s: stars %d, score %d, officers new %d (nearest %.0f m), there before %zu, last seen %.1f s ago", pass ? "on" : "off", static_cast<double>(since) / 1000.0, stars,
                             LAW::GET_WANTED_SCORE(me()), now, now ? nearest : -1.0, d.known.size(), static_cast<double>(LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW(me(), 0, FALSE))));
                }
            }
            // As it is: until a moment after the first. With the row: at least as long, and never less than three quarters of a minute.
            const ULONGLONG until = pass ? std::max(kAtLeast, g_sent[0].first + kAfterFirst) : d.first ? d.first + kAfterFirst : kLongest;
            // The row keeps the stars themselves away (2026-12-28: 44 times given, none came). Then there is no number of officers to compare.
            const bool noStars = pass && !d.held && d.again >= 10 && g_sent[0].held >= 5;
            if (!noStars && since < std::min(until, kLongest) && d.nearest > 15.0) return false;
            line(fmt("police dispatch: row %s: over after %.0f s, %d new officers at once, %zu in all, the first after %.0f s, the stars given again %d times, No police patrols %d, Police ignore you %d, at %.0f %.0f", pass ? "on" : "off",
                     static_cast<double>(since) / 1000.0, d.most, d.came.size(), d.first ? static_cast<double>(d.first) / 1000.0 : -1.0, d.again, g_wish.law.noPatrols, g_wish.law.blindPolice, here().x, here().y));
            dropStars();
            if (!pass) return true;
            putBack(k);
            MISC::CLEAR_AREA(here(), 200.f, 0);
            const Dispatch& off = g_sent[0];
            if (noStars) return rowResult(PASS, k, fmt("no stars while it is on: %d times given, none came; without it they stayed for %d s", d.again, off.held)), true;
            rowResult(!d.most ? PASS : d.most * 2 >= off.most ? FAIL : LOOK, k,
                      fmt("new police at 2 stars: %d with the row off, the first after %.0f s; %d with it on, in %.0f s", off.most, static_cast<double>(off.first) / 1000.0, d.most, static_cast<double>(since) / 1000.0));
            return true;
        });
    addReturn();
}
void addPolice() {
    auto stars = [] { return static_cast<double>(PLAYER::GET_PLAYER_WANTED_LEVEL(me())); };
    once("police: wanted levels are allowed", [] { g_wish.law.noStars = false; PLAYER::SET_MAX_WANTED_LEVEL(5); dropStars(); });
    wait(800);
    // Two rows set the most stars possible: switched into each other, once this way round and once the other
    check(Check("Wanted" VH_IN "Allow six stars", "stars possible, Never wanted on before it and off after it", [] { return static_cast<double>(PLAYER::GET_MAX_WANTED_LEVEL()); }, is(6))
              .Act([] { press("Wanted" VH_IN "Never wanted", 1); press("Wanted" VH_IN "Allow six stars", 1); }).Then([] { press("Wanted" VH_IN "Never wanted", 0); }, 1200)
              .Undo([] { press("Wanted" VH_IN "Never wanted", 1); press("Wanted" VH_IN "Allow six stars", 0); press("Wanted" VH_IN "Never wanted", 0); }).Back(is(5)).NoPicture());
    for (int n : {1, 3})
        check(Check("Wanted" VH_IN "Wanted level" VH_IN "Number of stars", "stars", stars, is(n))
                  .Act([n] { press("Wanted" VH_IN "Wanted level" VH_IN "Number of stars", n); press("Wanted" VH_IN "Wanted level" VH_IN "SET"); })
                  .Most(4000).Undo([] { putBack("Wanted" VH_IN "Wanted level" VH_IN "Number of stars"); dropStars(); }).Back(is(0)));
    check(Check("Wanted" VH_IN "Lock wanted level", "stars after they were cleared", stars, [](double b, double n) { return b >= 1 && n >= b; }).Prep([] { giveStars(2); }, 1500)
              .Then([] { dropStars(); }, 800).Most(5000).Hold().Undo([] { putBack("Wanted" VH_IN "Lock wanted level"); dropStars(); }).Back(is(0)));
    addDispatch();
    once("police: as before", [] { dropStars(); g_wish.law.noStars = true; });
}
void lookWidgets() {
    once("widgets: menu closed", [] { setMenuOpen(false); press("View" VH_IN "No value twice", 0); });  // else ours stay away: the game's own HUD is up
    for (const char* k : {"View" VH_IN "Crosshair", "View" VH_IN "Money widget", "View" VH_IN "Compass widget", "View" VH_IN "Story meters widget", "View" VH_IN "Mod meters widget"}) look(k);
    once("widgets: crosshair on", [] { press("View" VH_IN "Crosshair", 1); });
    look("View" VH_IN "Crosshair look");
    look("View" VH_IN "Crosshair size");
    once("widgets: status on", [] { putBack("View" VH_IN "Crosshair"); press("View" VH_IN "Status widget", 1); });
    for (const char* k : {"View" VH_IN "Status widget layout", "View" VH_IN "Status widget: hide full values", "View" VH_IN "Status widget: story values"}) look(k);
    once("widgets: status", [] { putBack("View" VH_IN "Status widget"); rowResult(LOOK, "View" VH_IN "Status widget", "on in the pictures of its layouts"); });
    look("View" VH_IN "Weapon widget");
    // Each has a part of its own that tries it in depth (phone, radio, talk, map names, mirror); here only the row itself, through all its texts.
    for (const char* k : {"View" VH_IN "Street names", "View" VH_IN "Radio widget", "Nearby" VH_IN "Talk menu", "Nearby" VH_IN "The game's own talk comes first", "View" VH_IN "Names on the world map", "View" VH_IN "Places on the world map", "View" VH_IN "Phone apps",
                          "View" VH_IN "Game prompts with the HUD hidden", "View" VH_IN "Pickup hint in our look", "View" VH_IN "Reversing camera: parking lines"}) look(k);
    look("View" VH_IN "Notification place", -1, -1, 900, [] { notify("Release test: this is where notes appear"); });
    for (const char* k : {"View" VH_IN "Notification style", "View" VH_IN "Panel text size"}) look(k, -1, -1, 900);
    once("widgets: one star", [] { g_wish.law.noStars = false; PLAYER::SET_MAX_WANTED_LEVEL(5); giveStars(2); });
    look("View" VH_IN "Wanted widget", -1, -1, 1200);
    look("View" VH_IN "Police sight", 1, 1, 3000);
    once("widgets: no stars", [] { dropStars(); g_wish.law.noStars = true; putBack("View" VH_IN "No value twice"); });
    for (const char* k : {"View" VH_IN "Hide the game's HUD", "View" VH_IN "Hide the game's minimap", "View" VH_IN "Clean recording mode"}) look(k, 0, 1, 1200);
    static vhgs::Place own{};
    check(Check("View" VH_IN "Put all widgets back", "the weather widget has a place of its own (1 yes)", [] { return vhgs::placed(0) ? 1.0 : 0.0; }, is(0))
              .Prep([] { g_was.places.assign(std::begin(vhgs::g_place), std::end(vhgs::g_place)); own = vhgs::g_place[0]; vhgs::g_place[0].x = 0.3f, vhgs::g_place[0].y = 0.3f, vhgs::standsAgain(); })
              .Undo([] { for (size_t i = 0; i < g_was.places.size(); ++i) vhgs::g_place[i] = g_was.places[i]; g_was.places.clear(); vhgs::standsAgain(), vhgs::savePlaces(); }).NoPicture());
}
void addView() {
    auto lens = [] { return static_cast<double>(CAM::GET_FINAL_RENDERED_CAM_FOV()); };
    check(Check("View" VH_IN "Wide field of view", "the camera's angle", lens, [](double b, double n) { return n > b * 1.08; }).To(3).Most(3000).Back(stays(2.0)));
    check(Check("View" VH_IN "No idle camera", "the game may start its idle camera (1 yes)", [] { return static_cast<double>(vhgame::idleCamera()); }, is(0))
              .Why([] { return vhgame::idleCamera() < 0 ? std::string("the bridge cannot hold it off in this game") : std::string(); })
              .Prep([] { g_idleFree = true, vhgame::g_idleTest = -1; }).Back(is(1)).NoPicture());
    once("rows: the test holds the idle camera off again", [] { g_idleFree = false; });
    check(Check("View" VH_IN "Stop camera shake", "the game says the camera shakes (1 yes)", [] { return CAM::IS_GAMEPLAY_CAM_SHAKING() ? 1.0 : 0.0; }, [](double b, double n) { return b > 0.5 && n < 0.5; })
              .Prep([] { CAM::SHAKE_GAMEPLAY_CAM(static_cast<int>(joaat("HAND_SHAKE")), 1.f); }, 300).Soft().NoPicture());
    auto filter = [] { return static_cast<double>(GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX()); };
    auto put = [] { moreSetVision(1); g_visionMode = 0; };
    check(Check("View" VH_IN "Remove the screen filter", "number of the screen filter (-1 none)", filter, [](double b, double n) { return b >= 0 && n < 0; }).Prep(put, 700).Soft());
    check(Check("View" VH_IN "Vignette and screen effects off", "number of the screen filter (-1 none)", filter, [](double b, double n) { return b >= 0 && n < 0; }).Prep(put, 700).Soft());
    check(Check("View" VH_IN "Night vision", "number of the screen look (-1 none)", filter, [](double b, double n) { return b < 0 && n >= 0; }).Prep([] { GRAPHICS::CLEAR_TIMECYCLE_MODIFIER(); }, 300).Most(2000).Back(is(-1)));
    lookWidgets();
}

// ---------------------------------------------------------------------------------------------------- VEHICLE
std::unordered_set<uint32_t> g_partsBefore;
double partsDiffer() {
    std::unordered_set<uint32_t> now;
    if (!myVehicle().valid() || !vstudio::partsOn(myVehicle(), now)) return NAN;
    int n = 0;
    for (uint32_t i : now) n += !g_partsBefore.count(i);
    for (uint32_t i : g_partsBefore) n += !now.count(i);
    return n;
}
void notePartsNow() { g_partsBefore.clear(); if (myVehicle().valid()) vstudio::partsOn(myVehicle(), g_partsBefore); }
double carSpeed() { return myVehicle().valid() ? static_cast<double>(ENTITY::GET_ENTITY_SPEED(myVehicle())) : NAN; }
// Also alone, by the word "gravity" in the file: the two rows that were never measured again after their repair (2026-12-22).
void addWeight() {
    // The way to the mass is known only after weightUsable(): without that question there was nothing "before" (2026-12-24). And the game writes
    // its own mass again within a frame, so the menu writes once more right before it is read; what stood there until then goes into the log.
    static double left = NAN;
    check(Check("Handling" VH_IN "Vehicle weight", "kilograms, right after the menu has written them", [] {
              const Vehicle v = myVehicle();
              const float* m = v.valid() ? vhgs::massOfGuarded(&v) : nullptr;
              if (!m) return static_cast<double>(NAN);
              if (vhgs::g_weightPick) left = *m, vhgs::tickWeight();
              return static_cast<double>(*m);
          }, [](double b, double n) { return n > b * 1.4; })
              .Why([] {
                  left = NAN;
                  return !myVehicle().valid() ? needCar() : vhgs::weightUsable() ? std::string() : std::string("the way to a vehicle's mass is not known in this version of the game");
              })
              .To(2).Back(stays(60)).NoPicture()
              .Undo([] {
                  line("vehicle weight: a frame after the menu wrote it the game had " + num(left) + " kg there");
                  putBack("Handling" VH_IN "Vehicle weight");
              }));
}
// A car that stands still sleeps: lifted it stays in the air, and its springs keep their height. This wakes it, with a push down in metres a second.
void wakeCar(const Vehicle& v, float down) {
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    ENTITY::SET_ENTITY_DYNAMIC(v, TRUE), PHYSICS::ACTIVATE_PHYSICS(v), ENTITY::SET_ENTITY_VELOCITY(v, vec(0.f, 0.f, -down));
}
void addFalls() {
    // gravity: the same fall, four times, in a car: on foot you fall as always on this build (1.00 and 0.98 s, 2026-12-22)
    takeCar("gravity: a car for the fall", true);
    wait(1500);
    static double fall[4] = {}, plain = 0.0;
    // The fall as it is comes twice and the shorter one counts: on 2026-12-28 it took 2.75 s instead of 1.1, beside a leaning mast.
    for (const int k : {0, 0, 1, 2, 3}) {
        add(k == 0 ? "gravity: a fall as it is" : k == 1 ? "gravity: the same fall, low" : k == 2 ? "gravity: low only for the world" : "gravity: low only for you", 12000, [k](ULONGLONG t) {
            static float z0 = 0.f;
            static ULONGLONG from = 0;
            if (t == 0) {
                if (k) press("City" VH_IN "Gravity", 1), press("City" VH_IN "Gravity for", k == 1 ? 0 : k == 2 ? 2 : 1), press("City" VH_IN "Change gravity", 1);
                if (!k) plain = fall[0];
                fall[k] = 0.0;
            }
            if (t < 700) return false;
            if (!myVehicle().valid()) return fall[k] = 0.0, true;
            const Vector3 now = ENTITY::GET_ENTITY_COORDS(mover(), FALSE);
            if (!g_phase) g_phase = 1, z0 = now.z, from = t, ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover(), vec(now.x, now.y, z0 + 7.f), FALSE, FALSE, FALSE, 0.f), ENTITY::SET_ENTITY_VELOCITY(mover(), vec(0.f, 0.f, -0.1f));
            else if (g_phase == 1 && now.z < z0 + 1.f) g_phase = 2, fall[k] = static_cast<double>(t - from) / 1000.0;
            if (g_phase != 2 && t < 9000) return false;
            if (g_phase != 2) fall[k] = 9.0;
            if (!k && plain > 0.4) fall[0] = std::min(fall[0], plain);
            if (k) putBack("City" VH_IN "Change gravity"), putBack("City" VH_IN "Gravity for"), putBack("City" VH_IN "Gravity");
            return true;
        });
        wait(2500);
    }
    once("gravity: adding up", [] {
        const std::string s = fmt("seconds for a fall of 6 m in a car: %.2f normal, %.2f low for all, %.2f only the world, %.2f only you", fall[0], fall[1], fall[2], fall[3]);
        const bool sane = fall[0] > 0.4 && fall[0] < 1.8, all = sane && fall[1] > fall[0] * 1.25;
        rowResult(!sane ? SKIP : all ? PASS : FAIL, "City" VH_IN "Change gravity", s);
        rowResult(!sane ? SKIP : all ? PASS : FAIL, "City" VH_IN "Gravity", s);
        rowResult(!sane ? SKIP : all && fall[2] < fall[0] * 1.2 && fall[3] > fall[0] * 1.2 ? PASS : FAIL, "City" VH_IN "Gravity for", s);
    });
    leaveCar(false);
    once("gravity: beside the empty car", [] {  // until 2026-12-23 you still sat in it here, and nothing is held up then
        if (g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car)) ENTITY::SET_ENTITY_COORDS(me(), ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_car, vec(-9.f, 0.f, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f);
    });
    wait(700);
    // the same car without you: what the world gets
    static double empty[2] = {};
    struct EmptyFall { int frames = 0, inAir = 0, listed = 0, held = 0, nearest = 0; float fastest = 0.f, away = 0.f; };
    static EmptyFall seen[2];
    for (int k = 0; k < 2; ++k) {
        add(k ? "gravity: an empty car, low only for the world" : "gravity: an empty car as it is", 12000, [k](ULONGLONG t) {
            static Vector3 ground;  // of the first fall: the second begins at the same spot, also when the car still hangs up there
            static ULONGLONG lifted = 0, woken = 0, from = 0;
            static float z0 = 0.f, high = 0.f, top = 0.f;
            static int tries = 0;
            if (t == 0) {
                empty[k] = 0.0, seen[k] = {}, lifted = woken = from = 0, tries = 0;
                if (k) press("City" VH_IN "Gravity", 1), press("City" VH_IN "Gravity for", 2), press("City" VH_IN "Change gravity", 1);
            }
            if (!g_car.valid() || !ENTITY::DOES_ENTITY_EXIST(g_car)) return true;
            if (t < 900) return false;  // the list of the vehicles near you is half a second old at most
            const Vector3 now = ENTITY::GET_ENTITY_COORDS(g_car, FALSE);
            if (!g_phase) {
                if (!k) ground = now;
                g_phase = 1, z0 = ground.z, lifted = t;
                ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_car, vec(ground.x, ground.y, z0 + 7.f), FALSE, FALSE, FALSE, 0.f);
                return false;  // woken a tick later, once it is up there: in the same tick it slept on (five runs, 0.0 m/s)
            }
            if (g_phase == 1 && !from) {
                if (!tries) high = now.z;
                if (tries && now.z < high - 0.05f) from = t, top = now.z;  // the clock starts with the first way down, not with the lifting
                else if (!tries || (tries == 1 && t - woken >= 2000)) {
                    if (tries) line(fmt("gravity: the empty car, %s: has not moved %.1f s after it was woken: asleep %d, in the air %d, %.2f m up; woken once more", k ? "low" : "as it is", static_cast<double>(t - woken) / 1000.0,
                                        ENTITY::IS_ENTITY_STATIC(g_car) != FALSE, ENTITY::IS_ENTITY_IN_AIR(g_car) != 0, now.z - z0));
                    ++tries, woken = t;
                    ENTITY::FREEZE_ENTITY_POSITION(g_car, FALSE);
                    wakeCar(g_car, 0.5f);
                    ENTITY::APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(g_car, 1, vec(0.f, 0.f, -0.5f), FALSE, TRUE, TRUE, FALSE);  // a push, as the workshop gives one for the springs
                }
            }
            if (g_phase == 1 && from && now.z < z0 + 1.f) g_phase = 2, empty[k] = static_cast<double>(t - from) / 1000.0;
            if (g_phase == 1) {  // what the menu sees of it meanwhile
                EmptyFall& s = seen[k];
                std::vector<Entity> cars;
                gravityCars(&cars);
                ++s.frames, s.inAir += ENTITY::IS_ENTITY_IN_AIR(g_car) != 0, s.listed += std::find(cars.begin(), cars.end(), g_car) != cars.end(), s.held += g_gravityHeld > 0;
                s.nearest = static_cast<int>(cars.size());
                s.fastest = std::min(s.fastest, vh::invoke<Vector3>(0x95BE623A0D24F67Eull, g_car, FALSE).z), s.away = static_cast<float>(metresTo(g_car));
            }
            if (g_phase != 2 && t < 11000 && (from || tries < 2 || t - woken < 2500)) return false;
            if (g_phase != 2) empty[k] = 9.0;
            line(fmt("gravity: the empty car, %s: woken %d times, moved %.2f s after it was lifted, %.2f m to fall from there", k ? "low" : "as it is", tries, from ? static_cast<double>(from - lifted) / 1000.0 : -1.0, from ? top - z0 - 1.f : 0.f));
            line(fmt("gravity: the empty car, %s: %d frames, in the air %d, in the list of the vehicles near you %d (%d in it), something held up %d, %.1f m/s at most, %.1f m from you", k ? "low" : "as it is",
                     seen[k].frames, seen[k].inAir, seen[k].listed, seen[k].nearest, seen[k].held, seen[k].fastest, seen[k].away));
            if (k) putBack("City" VH_IN "Change gravity"), putBack("City" VH_IN "Gravity for"), putBack("City" VH_IN "Gravity");
            return true;
        });
        wait(2500);
    }
    once("gravity: an empty car, adding up", [] {
        const std::string s = fmt("seconds for a fall of 6 m of an empty car: %.2f normal, %.2f low for the world", empty[0], empty[1]);
        const bool stuck = empty[0] >= 9.0 || empty[1] >= 9.0;  // one that hangs proves nothing about the row
        result(stuck || empty[0] < 0.4 || empty[0] > 3.0 ? SKIP : empty[1] > empty[0] * 1.25 ? PASS : FAIL, "gravity for the world", stuck ? s + "; 9.00: it stayed up there though it was woken twice" : s);
        if (g_car.valid()) clearAway(g_car);
    });
    // the same on foot: there the menu holds you up by itself (foot_gravity.inc)
    static double walk[4] = {};
    for (int k = 0; k < 4; ++k) {
        add(k == 0 ? "gravity on foot: a fall as it is" : k == 1 ? "gravity on foot: low for all" : k == 2 ? "gravity on foot: low only for the world" : "gravity on foot: low only for you", 12000, [k](ULONGLONG t) {
            static float z0 = 0.f;
            static ULONGLONG from = 0;
            if (t == 0) {
                if (k) press("City" VH_IN "Gravity", 1), press("City" VH_IN "Gravity for", k == 1 ? 0 : k == 2 ? 2 : 1), press("City" VH_IN "Change gravity", 1);
                walk[k] = 0.0;
            }
            if (t < 700) return false;
            const Vector3 now = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
            if (!g_phase) g_phase = 1, z0 = now.z, from = t, ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), vec(now.x, now.y, z0 + 4.f), FALSE, FALSE, FALSE, 0.f);
            else if (g_phase == 1 && now.z < z0 + 0.6f) g_phase = 2, walk[k] = static_cast<double>(t - from) / 1000.0;
            if (g_phase != 2 && t < 9000) return false;
            if (g_phase != 2) walk[k] = 9.0;
            if (k) putBack("City" VH_IN "Change gravity"), putBack("City" VH_IN "Gravity for"), putBack("City" VH_IN "Gravity");
            return true;
        });
        wait(2500);
    }
    once("gravity on foot: adding up", [] {
        const std::string s = fmt("seconds for a fall of 3.4 m on foot: %.2f normal, %.2f low for all, %.2f only the world, %.2f only you (lines \"gravity: on foot\" say speed and force)", walk[0], walk[1], walk[2], walk[3]);
        const bool sane = walk[0] > 0.3 && walk[0] < 2.5;
        result(!sane ? SKIP : walk[1] > walk[0] * 1.15 && walk[3] > walk[0] * 1.15 && walk[2] < walk[0] * 1.12 ? PASS : FAIL, "gravity on foot", s);
    });
}
// "Police car to keep": the game's own police version of a Stanier, trackers and all, and the row that makes a normal car of yours of it.
struct {
    Vehicle police, mine;
    Vector3 at{}, nose{};
    float high = NAN;  // its middle over the ground
    uint32_t preset = 0;
    std::unordered_set<uint32_t> plain, parts;  // of the normal car, and of the police car it became
    bool ready = false, list = false;
    size_t listed = 0;
    int pick = 0;
} g_keep;
constexpr uint64_t kKeepModel = 0xBF0A70C52349C98Full;  // stanierg2
void keepListBack() {  // the row registers the car, and that puts its model on your list "My vehicles"
    if (!std::exchange(g_keep.list, false) || g_myVehicles.size() <= g_keep.listed) return;
    while (g_myVehicles.size() > g_keep.listed && g_myVehicles.back().key == kKeepModel) g_myVehicles.pop_back();
    g_myVehIndex = g_keep.pick;
    myVehiclesSave(), myVehiclesRefreshRow();
}
void keepEnd() {  // out of the car first: that also ends a change that is still under way
    if (g_keep.police.valid() && myVehicle().valid() && (myVehicle() == g_keep.police || myVehicle() == g_keep.mine || vinco::fleet::busy())) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
    keepListBack();
    g_keep = {};
}
void addPoliceCarToKeep() {
    static const std::string kRow = "Garage" VH_IN "Police car to keep (the one you sit in)";
    add("police car to keep: a police car", 20000, [](ULONGLONG t) {
        if (t == 0) {
            g_keep = {};
            for (const auto& version : svc::kVersions)
                if (!g_keep.preset && version.key == kKeepModel && version.kind == vinco::fleet::Kind::police && !version.presets.empty()) g_keep.preset = version.presets.front();
            if (!g_keep.preset) return rowResult(SKIP, kRow, "the game's lists have no police version of the test car"), true;
            Vehicle v{};
            if (!spawnVehicle(kKeepModel, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 0.5f)), ENTITY::GET_ENTITY_HEADING(me()), &v) || !v.valid()) return rowResult(FAIL, kRow, "the game gave no car (log)"), true;
            rememberSpawn(v, "vehicle", kKeepModel);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE);
            PED::SET_PED_INTO_VEHICLE(me(), v, -1);
            g_keep.police = v;
            return false;
        }
        if (t < 1500) return false;
        // Put down when it was made, the game did not know its body yet: on 2026-12-28 it hung 1.1 m over the grass and was compared with that.
        if (!g_phase) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_keep.police, TRUE, 0, FALSE), VEHICLE::SET_VEHICLE_FORWARD_SPEED(g_keep.police, 0.3f, FALSE);
        if (!g_phase) return g_phase = 1, vstudio::partsOn(g_keep.police, g_keep.plain), _UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH(g_keep.police, static_cast<int>(g_keep.preset)), false;
        if (t < 4500) return false;
        const auto more = vstudio::partsOn(g_keep.police, g_keep.parts) ? std::count_if(g_keep.parts.begin(), g_keep.parts.end(), [](uint32_t part) { return !g_keep.plain.count(part); }) : 0;
        g_keep.ready = more > 3 && myVehicle() == g_keep.police;
        if (!g_keep.ready) rowResult(SKIP, kRow, fmt("no police car to begin with: %d parts of one, you sit in it %d", static_cast<int>(more), myVehicle() == g_keep.police));
        line(fmt("police car to keep: %d police parts, %d trackers", static_cast<int>(more), svc::trackerCount(g_keep.police)));
        return true;
    });
    shot("police-car-to-keep-before", [] { return g_keep.ready; });
    add("police car to keep: the change", 60000, [](ULONGLONG t) {
        if (!g_keep.ready) return true;
        if (t == 0) {
            g_keep.at = ENTITY::GET_ENTITY_COORDS(g_keep.police, FALSE), g_keep.nose = ENTITY::GET_ENTITY_FORWARD_VECTOR(g_keep.police);
            g_keep.high = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(g_keep.police, FALSE);
            g_keep.list = true, g_keep.listed = g_myVehicles.size(), g_keep.pick = g_myVehIndex;
            if (!press(kRow)) return g_keep.ready = false, rowResult(SKIP, kRow, "the row cannot be used now"), true;
            return false;
        }
        const Vehicle now = myVehicle();
        const bool changed = now.valid() && !(now == g_keep.police), seen = changed && ENTITY::IS_ENTITY_VISIBLE(now);
        if (seen && !g_keep.mine.valid()) g_keep.mine = now, rememberSpawn(now, "vehicle", kKeepModel);  // it goes with the test's other cars, also after a stop
        if (vinco::fleet::busy() && t < 45000) return false;
        if (!g_phase) g_phase = static_cast<int>(t) + 1500;  // it comes to rest
        if (static_cast<int>(t) < g_phase) return false;
        std::unordered_set<uint32_t> parts;
        const bool read = changed && vstudio::partsOn(now, parts);
        int wanted = 0, on = 0;
        for (const uint32_t part : g_keep.parts)
            if (!g_keep.plain.count(part) && !svc::isTracker(part)) ++wanted, on += parts.count(part) != 0;
        const int trackers = read ? svc::trackerCount(now) : -1;
        const bool gone = !ENTITY::DOES_ENTITY_EXIST(g_keep.police), twin = changed && ENTITY::GET_ENTITY_MODEL(now) == kKeepModel;
        const double away = changed ? static_cast<double>(distanceBetween(ENTITY::GET_ENTITY_COORDS(now, FALSE), g_keep.at)) : static_cast<double>(NAN);
        // It stands on its wheels where the police car stood, and looks the same way: on 2026-12-24 it hung a metre up in the air.
        const float high = changed ? ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(now, FALSE) : static_cast<float>(NAN);
        const Vector3 nose = changed ? ENTITY::GET_ENTITY_FORWARD_VECTOR(now) : Vector3{};
        const bool stands = std::fabs(high - g_keep.high) < 0.25f, sameWay = nose.x * g_keep.nose.x + nose.y * g_keep.nose.y > 0.95f;
        const bool good = read && twin && seen && gone && !trackers && on > 3 && away < 1.0 && stands && sameWay;
        rowResult(good ? PASS : FAIL, kRow, fmt("you sit in another car %d, of the same model %d, to be seen %d, the police car is gone %d, %s m from its place, over the ground %.2f m before and %.2f m now, the same way round %d, "
                  "%d of %d police parts on, %d trackers", changed, twin, seen, gone, num(away).c_str(), g_keep.high, high, sameWay, on, wanted, trackers));
        g_keep.ready = changed;
        return true;
    });
    shot("police-car-to-keep-after", [] { return g_keep.ready; });
    leaveCar(false);
    shot("police-car-to-keep-from-outside", [] { return g_keep.ready; });
    once("police car to keep: the cars go", [] { keepEnd(), clearSpawned(); });
}
#define VH_CAR(tab, row) tab VH_IN row
// The game has sets for every kind of car, and refuses most of them on this one. So up to five that the car's own list of parts has, spread
// over the names; the first that goes on counts.
void addTyreSet() {
    struct Try { int option; vinco::carcare::Tyres set; };
    static std::vector<Try> tries;
    static size_t at = 0;
    static bool on = false;
    add("tyres: a set this car can take", 40000, [](ULONGLONG t) {
        const char* const row = VH_CAR("Workshop", "Tyres" VH_IN "FIT");
        static size_t offered = 0;
        static ULONGLONG since = 0;
        if (t == 0) tries.clear(), at = 0, on = false, offered = 0;
        if (!myVehicle().valid()) return rowResult(SKIP, row, needCar()), true;
        if (!g_phase) {
            const std::vector<uint32_t> own = vinco::carparts::fitting(wsKitOf(myVehicle()));  // the first question only orders the list
            if (own.empty() && t < 12000) return false;
            std::unordered_set<uint32_t> has;
            vstudio::partsOn(myVehicle(), has);
            std::vector<Try> all;
            for (size_t i = 0; i < vhx::g_tyreSets.size(); ++i)
                if (const auto& set = vhx::g_tyreSets[i]; std::binary_search(own.begin(), own.end(), set.part) && !has.count(set.part)) all.push_back({static_cast<int>(i), set});
            offered = all.size();
            const size_t most = std::min<size_t>(5, offered);
            for (size_t i = 0; i < most; ++i) tries.push_back(all[i * offered / most]);
            line(fmt("tyres: %zu sets in the game, %zu of them in this car's own list of %zu parts", vhx::g_tyreSets.size(), offered, own.size()));
            if (tries.empty()) return rowResult(SKIP, row, own.empty() ? "this car's own list of parts is not there" : "this car's own list has none of the game's tyre sets"), true;
            g_phase = 1;
        }
        if (g_phase == 1) {  // the next one
            press("Workshop" VH_IN "Tyres" VH_IN "Tyre set", tries[at].option), vhx::fitTyres();
            return g_phase = 2, since = t, false;
        }
        if (t - since < 700 || vinco::carcare::busy()) return false;
        const auto& set = tries[at].set;
        std::unordered_set<uint32_t> now;
        vstudio::partsOn(myVehicle(), now);
        const int fresh = static_cast<int>(std::count_if(now.begin(), now.end(), [](uint32_t part) { return !g_partsBefore.count(part); }));
        on = fresh > 0;  // a set that is refused leaves nothing new
        line(fmt("tyres: %s (0x%08X): %d new part(s) on the car, itself among them %d", set.name.c_str(), set.part, fresh, static_cast<int>(now.count(set.part))));
        if (!on && at + 1 < tries.size()) return ++at, g_phase = 1, false;
        rowResult(on ? PASS : LOOK, row, on ? fmt("%s (0x%08X) is on, %d new part(s); set %zu of %zu tried, the car's own list has %zu", set.name.c_str(), set.part, fresh, at + 1, tries.size(), offered)
                                           : fmt("the car's own list has %zu sets, the game put none of the %zu that were tried on it", offered, tries.size()));
        return true;
    });
    shot("row-tyre-set", [] { return on; });
    add("tyres: as before", 6000, [](ULONGLONG t) {
        if (t == 0 && on) vhx::stanceBack();
        if (t == 0) putBack("Workshop" VH_IN "Tyres" VH_IN "Tyre set");
        if (t < 700 || vinco::carcare::busy()) return false;
        const double differ = partsDiffer();
        if (on) result(differ < 0.5 ? PASS : FAIL, "Tyres: the old ones back", num(differ) + " parts of the car differ from before");
        return true;
    });
}
void addVehicleRows() {
    takeCar("rows: a car for the test", true);
    check(Check(VH_CAR("This vehicle", "Fix tyres"), "flat tyres", [] {
              int n = 0;
              for (int i = 0; i < 8; ++i) n += VEHICLE::IS_VEHICLE_TYRE_BURST(myVehicle(), i, FALSE) != FALSE;
              return static_cast<double>(n);
          }, [](double b, double n) { return b > 0.5 && n < 0.5; }).Why(needCar).Prep([] { for (int i : {0, 1}) VEHICLE::SET_VEHICLE_TYRE_BURST(myVehicle(), i, TRUE, 1000.f); }, 900));
    check(Check(VH_CAR("This vehicle", "Invisible vehicle"), "the game shows the car (1 yes)", [] { return ENTITY::IS_ENTITY_VISIBLE(myVehicle()) ? 1.0 : 0.0; }, is(0)).Why(needCar).Back(is(1)));
    auto lock = [] { return static_cast<double>(VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(myVehicle())); };
    check(Check(VH_CAR("This vehicle", "Locks" VH_IN "LOCK"), "lock state", lock, [](double b, double n) { return n != b && n >= 2; }).Why(needCar).NoPicture());
    check(Check(VH_CAR("This vehicle", "Locks" VH_IN "UNLOCK"), "lock state", lock, [](double b, double n) { return n != b && n <= 1; }).Why(needCar).NoPicture());
    auto doors = [] {
        int n = 0;
        for (int i = 0; i < 6; ++i) n += VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN(myVehicle(), i) != FALSE;
        return static_cast<double>(n);
    };
    check(Check(VH_CAR("This vehicle", "Doors" VH_IN "OPEN"), "doors open", doors, rises(0.5)).Why(needCar).Most(5000));
    check(Check(VH_CAR("This vehicle", "Doors" VH_IN "CLOSE"), "doors open", doors, [](double b, double n) { return b > 0.5 && n < 0.5; }).Why(needCar).Prep([] { press(VH_CAR("This vehicle", "Doors" VH_IN "OPEN")); }, 3000).Most(5000));
    check(Check(VH_CAR("This vehicle", "Car alarms off"), "the alarm sounds (1 yes)", [] { return VEHICLE::IS_VEHICLE_ALARM_ACTIVATED(myVehicle()) ? 1.0 : 0.0; }, is(0)).Why(needCar)
              .Prep([] { VEHICLE::SET_VEHICLE_ALARM(myVehicle(), TRUE); }, 400).Most(4000).Soft().NoPicture());
    for (const char* k : {VH_CAR("This vehicle", "Lights" VH_IN "ON"), VH_CAR("This vehicle", "Lights" VH_IN "NORMAL"), VH_CAR("This vehicle", "Blinkers" VH_IN "LEFT"),
                          VH_CAR("This vehicle", "Blinkers" VH_IN "RIGHT"), VH_CAR("This vehicle", "Blinkers" VH_IN "HAZARDS")}) look(k, 0, 0, 900);
    once("blinkers off", [] { vhx::blinkers(3); });
    check(Check(VH_CAR("Handling", "Jump"), "highest point", [] { return static_cast<double>(ENTITY::GET_ENTITY_COORDS(mover(), FALSE).z); }, rises(0.8)).Why(needCar).Most(2500));
    wait(2500);
    check(Check(VH_CAR("Handling", "Speed boost"), "metres a second", carSpeed, rises(8)).Why(needCar).Most(1500).Undo([] { boost(0.f); }));
    check(Check(VH_CAR("Handling", "Stop"), "metres a second", carSpeed, [](double b, double n) { return b > 3 && n < 1; }).Why(needCar).Prep([] { boost(12.f); }, 350).Most(1500).NoPicture());
    addWeight();
    // parts: tyres and stance, read back from the car's own part list
    once("the car's parts", notePartsNow);
    addTyreSet();
    // One press is one step to the next height, never a jump to the lowest: - from standard, then + twice. UNDO brings the tyres back, too.
    auto step = [] {
        vinco::carcare::Parts parts;
        if (!myVehicle().valid() || !vinco::carcare::partsOf(myVehicle(), parts)) return static_cast<double>(NAN);
        const auto steps = vinco::carcare::stepsOf(vinco::carcare::Row::height, vinco::carcare::Where::front, vinco::carcare::Kind::car);
        const auto* const on = vinco::carcare::onCar(steps, parts);
        return on ? static_cast<double>(on->step) : 0.0;
    };
    for (const int by : {-1, 1, 1})
        check(Check(by < 0 ? VH_CAR("Workshop", "Stance" VH_IN "-") : VH_CAR("Workshop", "Stance" VH_IN "+"), "step of the ride height", step, [by](double b, double n) { return n == b + by; }).Why(needCar)
                  .Prep([] { press("Workshop" VH_IN "Stance" VH_IN "Stance", 0); }).Most(4000).Undo([] { putBack("Workshop" VH_IN "Stance" VH_IN "Stance"); }));
    check(Check(VH_CAR("Workshop", "Stance" VH_IN "UNDO"), "parts that differ", partsDiffer, [](double b, double n) { return b > 0.5 && n < 0.5; }).Why(needCar).Most(4000));
    static double alone[5] = {}, high[5] = {};  // as the row leaves the car, and after a push of ours
    for (int n = 0; n < 5; ++n) {
        add("stance: the height of the body", 15000, [n](ULONGLONG t) {
            static constexpr int kSteps[] = {-10, -1, 0, 1, 10};
            static int at = 0;
            static ULONGLONG since = 0;
            const auto metres = [] { return myVehicle().valid() ? static_cast<double>(ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(myVehicle(), FALSE)) : static_cast<double>(NAN); };
            if (t == 0 && !n) at = 0, press("Workshop" VH_IN "Stance" VH_IN "Stance", 0);
            if (t == 0) alone[n] = high[n] = NAN;
            if (at != kSteps[n]) return vhx::stanceStep(at < kSteps[n] ? 1 : -1), at += at < kSteps[n] ? 1 : -1, false;  // one in each tick
            if (!g_phase) return g_phase = 1, since = t, false;
            if (g_phase == 1) {
                if (vinco::carcare::busy()) return since = t, false;
                if (t - since < 1500) return false;
                alone[n] = metres(), wakeCar(myVehicle(), 0.5f), g_phase = 2, since = t;
            }
            if (t - since < 2500) return false;  // the springs come to rest
            high[n] = metres();
            line(fmt("stance: ride height %+d: the middle is %.3f m over the ground as the row left it, %.3f m after a push", kSteps[n], alone[n], high[n]));
            return true;
        });
        if (n == 0 || n == 4) shot(n ? "stance-10-higher" : "stance-10-lower");
    }
    once("stance: adding up", [] {
        const bool rises = high[0] < high[1] && high[1] < high[2] && high[2] < high[3] && high[3] < high[4], known = std::all_of(std::begin(high), std::end(high), [](double h) { return std::isfinite(h); });
        const bool ends = high[0] < high[2] - 0.01 && high[4] > high[2] + 0.01;  // one step may be less than the springs are exact
        const bool byItself = alone[0] < alone[2] - 0.01 && alone[4] > alone[2] + 0.01;
        result(!known ? SKIP : !ends || !byItself ? FAIL : rises ? PASS : LOOK, "Stance: each step of the ride height is higher than the last",
               fmt("metres over the ground at -10, -1, 0, +1, +10: %.3f %.3f %.3f %.3f %.3f after a push, %.3f %.3f %.3f %.3f %.3f as the row left it", high[0], high[1], high[2], high[3], high[4], alone[0], alone[1],
                   alone[2], alone[3], alone[4]));
        vhx::stanceBack(), putBack("Workshop" VH_IN "Stance" VH_IN "Stance");
    });
    wait(1200);
    check(Check("Workshop" VH_IN "Stance: where", "step of the ride height in front, less the one behind", [] {
              vinco::carcare::Parts parts;
              if (!myVehicle().valid() || !vinco::carcare::partsOf(myVehicle(), parts)) return static_cast<double>(NAN);
              const auto at = [&](vinco::carcare::Where end) {
                  const auto steps = vinco::carcare::stepsOf(vinco::carcare::Row::height, end, vinco::carcare::Kind::car);
                  const auto* const on = vinco::carcare::onCar(steps, parts);
                  return on ? on->step : 0;
              };
              return static_cast<double>(at(vinco::carcare::Where::front) - at(vinco::carcare::Where::rear));
          }, [](double b, double n) { return n == b - 1; }).Why(needCar).Most(4000)
              .Act([] { press("Workshop" VH_IN "Stance" VH_IN "Stance", 0); press("Workshop" VH_IN "Stance: where", 1); vhx::stanceStep(-1); })
              .Undo([] { putBack("Workshop" VH_IN "Stance: where"); putBack("Workshop" VH_IN "Stance" VH_IN "Stance"); vhx::stanceBack(); }));
    wait(1200);
    for (int v = 1; v < 3; ++v) look("Workshop" VH_IN "Kind of tyre", v, v, 1200);
    once("the tyres as before", [] { vhx::stanceBack(); });
    wait(1200);
    look(VH_CAR("Workshop", "Interior colour"), 1, 2, 900);
    wait(2500);  // its part comes back a moment later and was counted as the siren's
    once("the car's parts", notePartsNow);
    check(Check(VH_CAR("This vehicle", "Police siren on / off"), "parts that differ", partsDiffer, rises(2.5)).Why(needCar).Most(5000).Undo([] { siren::toggleOnMyVehicle(); }).Back(is(0)));
    // widgets that need a car
    once("widgets of the car", [] { press("View" VH_IN "Speedometer", 1); });
    for (const char* k : {"View" VH_IN "Speedometer look", "View" VH_IN "Speed limit sign", "View" VH_IN "Warning lights in the speedometer", "View" VH_IN "Rear-view widget", "Handling" VH_IN "Trip computer (NUM 3)"}) look(k);
    look("Handling" VH_IN "Trip computer widget");
    once("widgets of the car", [] { press("View" VH_IN "Rear-view widget", 1); });
    look("View" VH_IN "Rear-view picture", -1, -1, 1800);
    look("View" VH_IN "Skin for all widgets", -1, -1, 900);
    once("widgets of the car", [] { putBack("View" VH_IN "Rear-view widget"); putBack("View" VH_IN "Speedometer"); });
    // the reversing camera: the car is pushed back, and the game must show our camera
    static ULONGLONG pushed = 0;
    // On 2026-12-28 a tanker stood right behind the car and it could not go back: the road is made free first. The test's own car stays.
    // Clearing was not enough: at 13:11 it was pushed off the test ground and stood across the traffic, with another car behind it. So each look
    // begins at the free end of the test ground, seven metres and more of it behind the car.
    static const auto freeRoad = [] {
        Vector3 at{};
        float turn = 0.f;
        if (const Vehicle v = myVehicle(); v.valid() && groundForCar(&at, &turn)) {
            ENTITY::SET_ENTITY_COORDS(v, vec(at.x, at.y, at.z + 0.3f), FALSE, FALSE, FALSE, FALSE, 0.f);
            ENTITY::SET_ENTITY_HEADING(v, turn);
        } else line("reversing camera: no free test ground near, the car stays where it is");
        MISC::CLEAR_AREA(here(), 60.f, 0), boost(0.f);
    };
    // The camera begins only from a standing car, and only sees it stand while its row is on. Until 2026-12-28 the look before the press pushed the car
    // already, so the first row never saw its camera: the push waits until the row has been on for 0.7 s.
    auto reversing = [] {
        static ULONGLONG onSince = 0, asked = 0;
        if (!vhgs::g_rearCam || clockNow() - asked > 1000) onSince = 0;
        asked = clockNow();
        if (!vhgs::g_rearCam) return 0.0;
        if (!onSince) onSince = clockNow();
        if (clockNow() - onSince > 700 && clockNow() - pushed > 60 && myVehicle().valid()) pushed = clockNow(), VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), -4.f, FALSE);
        if (vhgs::g_rearHandle < 0 || !CAM::IS_CAM_RENDERING(vhgs::g_rearHandle)) return 0.0;
        // Being on is not enough: on 2026-12-22 it was on and looked at the bonnet. The picture must look against the car's nose.
        const Vector3 look = dirFromRot(CAM::GET_FINAL_RENDERED_CAM_ROT(2), g_rotUnits == 1), nose = ENTITY::GET_ENTITY_FORWARD_VECTOR(myVehicle());
        return look.x * nose.x + look.y * nose.y < -0.5f ? 1.0 : 0.0;
    };
    check(Check("View" VH_IN "Reversing camera", "the camera is on and looks back (1 yes)", reversing, is(1)).Why(needCar).Prep([] { freeRoad(); }, 700).Most(5000)
              .Undo([] { putBack("View" VH_IN "Reversing camera"); boost(0.f); }));
    for (int v = 1; v < optionsOf("View" VH_IN "Reversing camera: view"); ++v)
        check(Check("View" VH_IN "Reversing camera: view", "the camera is on and looks back (1 yes)", reversing, is(1)).Why(needCar)
                  .Prep([] { freeRoad(); press("View" VH_IN "Reversing camera", 1); }, 1500).To(v).Most(5000)
                  .Undo([] { putBack("View" VH_IN "Reversing camera: view"); putBack("View" VH_IN "Reversing camera"); boost(0.f); }));
    // the list of my vehicles, a saved car, a copy: rows that make a car
    auto mine = [] { return static_cast<double>(g_myVehicles.size()); };
    check(Check(VH_CAR("Garage", "Spawn a copy of my vehicle"), "cars made", spawnedNow, rises(0.5)).Why(needCar).Most(6000).Undo(clearSpawned));
    check(Check(VH_CAR("Garage", "Add the vehicle I sit in"), "cars on the list", mine, rises(0.5)).NoPicture().Undo([] {})
              .Why([] { for (const auto& m : g_myVehicles) if (myVehicle().valid() && m.key == ENTITY::GET_ENTITY_MODEL(myVehicle())) return std::string("this model is on your list already"); return needCar(); }));
    leaveCar(true);
    auto listed = [] { return std::string(g_myVehicles.size() > g_was.mine ? "" : "the test car is not on the list"); };
    check(Check(VH_CAR("Garage", "My vehicle" VH_IN "SPAWN"), "cars made", spawnedNow, rises(0.5)).Why(listed).Prep([] { g_myVehIndex = static_cast<int>(g_myVehicles.size()) - 1; }).Most(6000).Undo(clearSpawned));
    check(Check(VH_CAR("Garage", "My vehicle" VH_IN "+ GET IN"), "you sit in it (1 yes)", [] { return myVehicle().valid() ? 1.0 : 0.0; }, is(1)).Why(listed).Prep([] { g_myVehIndex = static_cast<int>(g_myVehicles.size()) - 1; }).Most(7000).Undo([] {}));
    check(Check(VH_CAR("Garage", "My vehicle" VH_IN "REMOVE"), "cars on the list", mine, falls(0.5)).Why(listed).Prep([] { g_myVehIndex = static_cast<int>(g_myVehicles.size()) - 1; }).NoPicture());
    auto cars = [] { return static_cast<double>(savedCarCount()); };
    check(Check(VH_CAR("Garage", "Save this car with its parts"), "saved cars", cars, rises(0.5)).Why(needCar).Then([] { typeName("VINCO release test"); }).Undo([] {}).NoPicture());
    auto saved = [] { return std::string(savedCarCount() > g_was.cars && savedCarName(savedCarCount() - 1) == "VINCO release test" ? "" : "the test car was not saved"); };
    leaveCar(false);
    once("the cars go", clearSpawned);
    check(Check(VH_CAR("Garage", "Saved car" VH_IN "SPAWN + GET IN"), "you sit in it (1 yes)", [] { return myVehicle().valid() ? 1.0 : 0.0; }, is(1)).Why(saved).Prep([] { g_carPick = static_cast<int>(savedCarCount()) - 1; }).Most(9000).Undo([] {}));
    check(Check(VH_CAR("Garage", "Saved car" VH_IN "UPDATE"), "parts of the saved car, one taken off before", [] { return savedCarCount() ? static_cast<double>(savedCarParts(savedCarCount() - 1)) : 0.0; }, falls(0.5))
              .Why([saved] { return !saved().empty() ? saved() : myVehicle().valid() && ENTITY::GET_ENTITY_MODEL(myVehicle()) == savedCarModel(savedCarCount() - 1) ? std::string() : std::string("you do not sit in the saved car"); })
              .Prep([] {
                  g_carPick = static_cast<int>(savedCarCount()) - 1;
                  std::vector<uint32_t> has(4096);
                  const int n = std::min(4096, getVehicleParts(myVehicle(), has.data(), static_cast<int>(has.size())));
                  for (int k = n; k-- > 0;) if (removeVehiclePart(myVehicle(), has[static_cast<size_t>(k)])) return;
              }).Undo([] {}).NoPicture());
    check(Check(VH_CAR("Garage", "Forget a saved car" VH_IN "FORGET"), "saved cars", cars, falls(0.5)).Why(saved).Prep([] { g_carForget = static_cast<int>(savedCarCount()) - 1; }).NoPicture());
    leaveCar(false);
    once("the cars go", clearSpawned);
    for (int i : {0, 5})
        check(Check(VH_CAR("Garage", "Standout vehicle" VH_IN "SPAWN"), "cars made", spawnedNow, rises(0.5)).Prep([i] { press("Garage" VH_IN "Standout vehicle" VH_IN "Standout vehicle", i); }, 300).Most(9000)
                  .Then([] {}, 2500).Undo([] { putBack("Garage" VH_IN "Standout vehicle" VH_IN "Standout vehicle"); clearSpawned(); }));
    for (int i : {0, 3})
        check(Check(VH_CAR("Garage", "Police and service version" VH_IN "SPAWN"), "cars made", spawnedNow, rises(0.5)).Prep([i] { press("Garage" VH_IN "Police and service version" VH_IN "Police & service version", i); }, 1500).Most(9000)
                  .Then([] {}, 2500).Undo([] { putBack("Garage" VH_IN "Police and service version" VH_IN "Police & service version"); clearSpawned(); }));
    // the look of a patrol car on a normal one: its parts come off a hidden copy, which has to be gone afterwards
    add("police look: a normal car", 25000, [](ULONGLONG t) {
        static constexpr uint64_t kStanier = 0xBF0A70C52349C98Full;
        const char* const what = "Police look on a normal car";
        if (t == 0) {
            Vehicle v{};
            if (!spawnVehicle(kStanier, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 0.5f)), ENTITY::GET_ENTITY_HEADING(me()), &v) || !v.valid()) return result(FAIL, what, "the game gave no car (log)"), true;
            rememberSpawn(v, "vehicle", kStanier);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE);
            PED::SET_PED_INTO_VEHICLE(me(), v, -1);
            return false;
        }
        if (t < 1500) return false;
        if (!g_phase) return notePartsNow(), svc::policeLookOnMyCar(), g_phase = 1, false;
        if (vinco::fleet::busy() && t < 20000) return false;
        const double more = partsDiffer();
        const int trackers = myVehicle().valid() ? svc::trackerCount(myVehicle()) : -1;
        result(more > 3 && !trackers ? PASS : FAIL, what, fmt("%.0f parts differ, %d trackers", more, trackers));
        return true;
    });
    wait(1200);
    shot("police-look");
    wait(600);
    leaveCar(false);
    once("the cars go", clearSpawned);
    addPoliceCarToKeep();
#undef VH_CAR
    // SPAWN in the libraries: asked for without waiting (2026-12-22), so the menu goes on while the game loads the model
    for (const int page : {VEHICLE_HANGAR_P, PROP_LIBRARY_P}) {
        const char* const what = page == VEHICLE_HANGAR_P ? "a vehicle" : "a thing";
        add(std::string("library: ") + what, 25000, [page, what](ULONGLONG t) {
            static ULONGLONG asked = 0, last = 0, longest = 0;
            static double before = 0.0;
            const std::string name = std::string("SPAWN in a library: ") + what + ", the menu goes on";
            const ULONGLONG now = GetTickCount64();
            if (t == 0) {
                auto& records = libraryRecords(page);
                const char* const kind = page == VEHICLE_HANGAR_P ? "vehicle" : "object";
                if (records.empty() && g_catalogLogger) records = g_catalogLogger->Snapshot(kind);
                const uint64_t want = page == VEHICLE_HANGAR_P ? 0x1E4C5B339626C217ull : smallProp();  // the test car
                int pick = -1;
                for (size_t i = 0; i < records.size() && pick < 0; ++i) if (records[i].model_id_kind == "spawn_key64" && parseModelKey(records[i].model_hash) == want) pick = static_cast<int>(i);
                if (pick < 0) return result(SKIP, name, "the library does not have the model"), true;
                before = spawnedNow(), longest = 0;
                spawnLibraryRecord(page, pick);
                asked = GetTickCount64() - now, last = GetTickCount64();
                return false;
            }
            longest = std::max(longest, now - last), last = now;
            if (!g_libraryPeds.empty() && t < 22000) return false;
            const bool there = spawnedNow() > before;
            result(there && asked < 100 ? PASS : FAIL, name, fmt("%s after %llu ms; pressing the row took %llu ms, longest gap between two menu ticks %llu ms", there ? "there" : "NOT there", t, asked, longest));
            clearSpawned();
            return true;
        });
    }
}

// ---------------------------------------------------------------------------------------------------- PEOPLE
void takePerson() {
    add("a person for the test", 9000, [](ULONGLONG t) {
        if (t == 0) {
            g_person = Ped{};
            // the list is only filled once the people's library was open (2026-12-22, 08:16: no person, twenty rows left out)
            if (g_pedRecords.empty() && g_catalogLogger) g_pedRecords = g_catalogLogger->Snapshot("ped");
            std::vector<uint64_t> keys;
            for (const auto& r : g_pedRecords) if (r.model_id_kind == "spawn_key64" && keys.size() < 8) if (const uint64_t k = parseModelKey(r.model_hash)) keys.push_back(k);
            const size_t listed = keys.size();
            for (const auto& u : vinco::dresser::uniforms()) if (u.job != vinco::dresser::Job::police && keys.size() < listed + 4) keys.push_back(u.key);  // people of the menu's own list
            size_t tries = 0;
            for (const uint64_t key : keys) {
                ++tries;
                if (!spawnPed(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(1.f, 5.f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + kHalfTurn, &g_person)) continue;
                if (g_person.valid()) { rememberSpawn(g_person, "ped", key); break; }
            }
            line(fmt("test person: %zu in the library, %zu models tried, made %d", g_pedRecords.size(), tries, g_person.valid()));
            if (!g_person.valid()) { result(SKIP, "Rows: test person", "the game gave no person"); return true; }
        }
        if (t < 1500) return false;
        g_peopleSel = g_person;
        g_was.all = g_peopleSelectAll;
        g_peopleSelectAll = false;
        return true;
    });
}
void addPeople() {
    takePerson();
    // the game wants the number of a task (ped_tasks_core.h); until 2026-12-22 the hash of its name was asked for, and the answer was always 7
    auto task = [](int number) { return [number] { return static_cast<double>(TASK::GET_SCRIPT_TASK_STATUS(g_person, static_cast<Hash>(number), TRUE)); }; };
    const Same runs = [](double, double n) { return n == 0 || n == 1; };
#define VH_PED(row) "Nearby" VH_IN row
    check(Check(VH_PED("Select person" VH_IN "SCAN"), "people found", [] { return static_cast<double>(g_peopleList.size()); }, [](double, double n) { return n >= 1; })
              .Why(needPed).Prep([] { g_peopleList.clear(); }, 100));
    auto who = [] { int i = -1; for (size_t k = 0; k < g_peopleList.size(); ++k) if (g_peopleList[k] == g_peopleSel) i = static_cast<int>(k); return static_cast<double>(i); };
    auto two = [] { return std::string(g_peopleList.size() < 2 ? "only one person near" : ""); };
    check(Check(VH_PED("Select person" VH_IN "NEXT"), "number of the selected person", who, [](double b, double n) { return n >= 0 && n != b; }).Why(two).NoPicture());
    check(Check(VH_PED("Select person" VH_IN "PREV"), "number of the selected person", who, [](double b, double n) { return n >= 0 && n != b; }).Why(two).NoPicture());
    once("the test person again", [] { g_peopleSel = g_person; });
    auto still = [] { return metresTo(g_person); };
    check(Check(VH_PED("Commands" VH_IN "BRING"), "metres to you", still, [](double, double n) { return n < 3.5; }).Why(needPed).Prep([] { ENTITY::SET_ENTITY_COORDS(g_person, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 9.f, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f); }));
    static Vector3 pushedFrom{};
    auto moved = [] { return static_cast<double>(distanceBetween(ENTITY::GET_ENTITY_COORDS(g_person, FALSE), pushedFrom)); };
    // SET_ENTITY_VELOCITY moves nobody who stands on their own feet (0.00 m on 2026-12-22): they are told to run instead
    auto push = [] { pushedFrom = ENTITY::GET_ENTITY_COORDS(g_person, FALSE); vhpeds::flee(g_person, me()); };
    static bool pushWorks = false;
    auto near4 = [] {
        if (!needPed().empty()) return;
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(g_person, FALSE, FALSE);
        ENTITY::SET_ENTITY_COORDS(g_person, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 4.f, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f);
    };
    add("people: does the person run when told to", 6000, [push, moved](ULONGLONG t) {
        if (!needPed().empty()) return true;
        if (t == 0) pushWorks = false, push();
        pushWorks |= moved() > 1.0;
        return pushWorks || t > 4500;
    });
    once("people: the test person comes back", near4);
    wait(1200);
    const Same held = [](double, double n) { return pushWorks && n < 0.15; };
    check(Check(VH_PED("Freeze" VH_IN "FREEZE"), "metres the person runs when told to", moved, held).Why(needPed)
              .Prep([] { pushedFrom = ENTITY::GET_ENTITY_COORDS(g_person, FALSE); }).Then(push).Most(3500).Hold());
    check(Check(VH_PED("Freeze" VH_IN "UNFREEZE"), "metres the person runs when told to", moved, [](double, double n) { return n > 0.3; }).Why(needPed)
              .Prep([] { pushedFrom = ENTITY::GET_ENTITY_COORDS(g_person, FALSE); }).Then(push).Most(4500).NoPicture());
    once("people: the test person comes back", near4);
    check(Check(VH_PED("Commands" VH_IN "ARM"), "the person holds a weapon (1 yes)", [] { return WEAPON::IS_PED_ARMED(g_person, 7) ? 1.0 : 0.0; }, is(1)).Why(needPed).Most(5000).Undo([] {}));
    check(Check(VH_PED("Commands" VH_IN "HANDS UP"), "state of the task (0, 1 running, 7 none)", task(vhpeds::T_HANDS_UP), runs).Why(needPed).Then([] {}, 1500));
    check(Check(VH_PED("Commands" VH_IN "COWER"), "state of the task (0, 1 running, 7 none)", task(vhpeds::T_COWER), runs).Why(needPed).Soft().Then([] {}, 1500));
    check(Check(VH_PED("Commands" VH_IN "CLEAR"), "state of the task (0, 1 running, 7 none)", task(vhpeds::T_COWER), [](double b, double n) { return b != n && n > 1; }).Why(needPed).Soft());
    check(Check(VH_PED("Commands" VH_IN "ATTACK ME"), "the person fights you (1 yes)", [] { return PED::IS_PED_IN_COMBAT(g_person, me()) ? 1.0 : 0.0; }, is(1)).Why(needPed).Most(4000).Undo([] {
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(g_person, FALSE, FALSE); }));
    check(Check(VH_PED("Commands" VH_IN "FLEE"), "metres to you", still, rises(6)).Why(needPed).Most(7000).Undo([] {}));
    check(Check(VH_PED("Commands" VH_IN "GO TO"), "metres to the person", still, [](double, double n) { return n < 4; }).Why(needPed).Undo([] {}));
    // saved people: save by name, spawn, forget
    static int other[4];
    check(Check("Look" VH_IN "Other person: change them now", "size of the test person", [] { return sizeOf(g_person); }, tenMore).Why(needPed).Most(5000)
              .Prep([] { other[0] = vhother::g_who, other[1] = vhother::g_height, other[2] = vhother::g_fat, other[3] = vhother::g_muscle;
                         g_peopleSel = g_person;
                         press("Look" VH_IN "Other person: who", 1); press("Look" VH_IN "Other person: height", 10); press("Look" VH_IN "Other person: fat", 5); press("Look" VH_IN "Other person: muscle", 4); })
              .Undo([] { press("Look" VH_IN "Other people: back to their own"); vhother::g_who = other[0], vhother::g_height = other[1], vhother::g_fat = other[2], vhother::g_muscle = other[3]; }).Back(same));
    auto kept = [] { return static_cast<double>(g_savedPeople.size()); };
    check(Check(VH_PED("Save the selected person"), "saved people", kept, rises(0.5)).Why(needPed).Prep([] { readSavedPeople(); TASK::CLEAR_PED_TASKS(g_person, FALSE, FALSE); g_peopleSel = g_person; g_was.people = g_savedPeople.size(); })
              .Then([] { typeName("VINCO release test"); }).Undo([] {}).NoPicture());
    auto savedOne = [] { return std::string(!g_savedPeople.empty() && g_savedPeople.back().name == "VINCO release test" ? "" : "the test person was not saved"); };
    check(Check(VH_PED("Saved person" VH_IN "SPAWN"), "people and things made", spawnedNow, rises(0.5)).Why(savedOne).Prep([] { g_savedPersonIndex = static_cast<int>(g_savedPeople.size()) - 1; }).Most(9000).Undo(clearSpawned));
    check(Check(VH_PED("Saved person" VH_IN "FORGET"), "saved people", kept, falls(0.5)).Why(savedOne).Prep([] { g_savedPersonIndex = static_cast<int>(g_savedPeople.size()) - 1; }).NoPicture());
    // everyone near: the test person is one of them
    check(Check("Crowd" VH_IN "Everyone" VH_IN "FREEZE", "metres the person runs when told to", moved, held).Why(needPed)
              .Prep([] { ENTITY::SET_ENTITY_COORDS(g_person, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 4.f, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f); pushedFrom = ENTITY::GET_ENTITY_COORDS(g_person, FALSE); }, 1200).Then(push).Most(3500).Hold());
    check(Check("Crowd" VH_IN "Everyone" VH_IN "CALM", "metres the person runs when told to", moved, [](double, double n) { return n > 0.3; }).Why(needPed)
              .Prep([] { pushedFrom = ENTITY::GET_ENTITY_COORDS(g_person, FALSE); }).Then(push).Most(4500).NoPicture());
    once("people: the test person comes back", near4);
    check(Check("Crowd" VH_IN "Everyone" VH_IN "HANDS UP", "state of the task (0, 1 running, 7 none)", task(vhpeds::T_HANDS_UP), runs).Why(needPed).Then([] {}, 1500));
    check(Check("Crowd" VH_IN "Everyone" VH_IN "FLEE", "metres to you", still, rises(5)).Why(needPed).Most(7000).Undo([] { press("Crowd" VH_IN "Everyone" VH_IN "CALM"); }));
    check(Check(VH_PED("Delete"), "the person is in the world (1 yes)", [] { return thereIs(g_person); }, is(0)).Why(needPed).Prep([] { g_peopleSel = g_person; }).NoPicture());
    // bodyguards, only when you have none of your own
    static size_t& hired = g_was.hired;
    auto none = [] { return std::string(g_guards.size() && !hired ? "you have bodyguards of your own" : ""); };
    auto some = [] { return std::string(hired && !g_guards.empty() ? "" : "no bodyguards were hired"); };
    check(Check("Bodyguards" VH_IN "Hire guards" VH_IN "Guards", "bodyguards", [] { return static_cast<double>(g_guards.size()); }, is(2)).Why([none] { hired = 0; return none(); })
              .Act([] { hired = 2; press("Bodyguards" VH_IN "Hire guards" VH_IN "Guards", 1); press("Bodyguards" VH_IN "Hire guards" VH_IN "HIRE"); }).Most(15000).Undo([] { putBack("Bodyguards" VH_IN "Hire guards" VH_IN "Guards"); }));
    check(Check("Bodyguards" VH_IN "Guard health", "most health of the first guard", [] { return g_guards.empty() ? static_cast<double>(NAN) : static_cast<double>(ENTITY::GET_ENTITY_MAX_HEALTH(g_guards.front(), FALSE)); }, is(vinco::people::guards::kHealth[2].points, 5)).Why(some).To(2).NoPicture());
    takeCar("rows: a car for the guards", true);
    static bool& rideWas = g_was.ride;
    check(Check("Bodyguards" VH_IN "Ride with me", "guards in your car", [] {
              int n = 0;
              for (const Ped& g : g_guards) n += g.valid() && ENTITY::DOES_ENTITY_EXIST(g) && myVehicle().valid() && PED::IS_PED_IN_VEHICLE(g, myVehicle(), FALSE, FALSE, FALSE);
              return static_cast<double>(n);
          }, rises(0.5)).Why(some).Prep([] { rideWas = g_guardsRide, g_was.rideSet = true, g_guardsRide = false; for (const Ped& g : g_guards) if (g.valid() && ENTITY::DOES_ENTITY_EXIST(g)) ENTITY::SET_ENTITY_COORDS(g, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mover(), vec(-5.f, -4.f, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f); }, 700)  // off first: with the row on they sat in the car before the count (2026-12-22)
              .Act([] { g_guardsRide = true; }).Undo([] { g_guardsRide = rideWas, g_was.rideSet = false; }).Most(22000));
    once("the guards go", [] {
        if (!hired) return;
        const std::vector<Ped> gone = g_guards;
        dismissGuards();
        for (const Ped& g : gone) deletePerson(g);
        hired = 0;
    });
    leaveCar(true);
    once("people: done", [] { g_peopleSelectAll = g_was.all; g_peopleSel = Ped{}; if (g_person.valid() && ENTITY::DOES_ENTITY_EXIST(g_person)) deletePerson(g_person); g_person = Ped{}; clearSpawned(); });
#undef VH_PED
}

// ---------------------------------------------------------------------------------------------------- WORLD
void addWorld() {
    once("to the beach", [] { beginTeleport(travelGoal<travelGoalAt("Ocean Beach")>(), "the beach"); });
    wait(9000, "to the beach");
    // the game's clock against the PC's: the measured speed of the game
    static int gameAt = 0;
    static ULONGLONG pcAt = 0;
    auto speed = [] {
        const ULONGLONG pc = GetTickCount64() - pcAt;
        return pc < 400 ? static_cast<double>(NAN) : static_cast<double>(MISC::GET_GAME_TIMER() - gameAt) / static_cast<double>(pc);
    };
    auto from = [] { gameAt = MISC::GET_GAME_TIMER(), pcAt = GetTickCount64(); };
    check(Check("Time & weather" VH_IN "Game speed", "speed of the game's clock", speed, [](double, double n) { return n > 0.4 && n < 0.6; }).Prep(from, 1200).To(2).Then(from, 500).Most(2500).Hold().Undo([from] {
        putBack("Time & weather" VH_IN "Game speed"); MISC::SET_TIME_SCALE(kScales[std::clamp(g_wish.clock.pace, 0, 3)]); from(); }).Back([](double, double n) { return n > 0.9; }));
#define VH_SKY(row) "Time & weather" VH_IN row
    static Hash wanted = 0;
    auto weather = [] { 
        const Hash was = MISC::GET_PREV_WEATHER_TYPE_HASH_NAME(), next = MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME();
        const auto one = [&](Hash h) { return h && (was == h || next == h); };  // the game makes heavy fog of "fog": what it holds counts
        return one(wanted) || one(static_cast<Hash>(g_weatherForced)) ? 1.0 : 0.0;
    };
    for (int w : {4, 6})
        check(Check(VH_SKY("Weather" VH_IN "APPLY"), "the game has the chosen weather (1 yes)", weather, is(1))
                  .Prep([w] { wanted = joaat(kWeathers[w]); press("Time & weather" VH_IN "Weather" VH_IN "Weather", w); }, 200).Then([] {}, 2500).Most(6000).Undo([] {}));
    check(Check(VH_SKY("Weather stays like this"), "the game still has it after another one was set (1 yes)", weather, is(1)).Then([] { MISC::SET_WEATHER_TYPE(joaat("sunny"), TRUE, FALSE, TRUE, 0.f, FALSE, FALSE); }, 500).Most(6000).Hold().NoPicture()
              .Undo([] { putBack("Time & weather" VH_IN "Weather stays like this"); MISC::SET_WEATHER_TYPE(joaat("sunny"), TRUE, FALSE, TRUE, 0.f, FALSE, FALSE); }).Back(is(0)).Soft());
    check(Check(VH_SKY("Weather" VH_IN "NORMAL"), "the game still has the weather the menu held (1 yes)", weather, is(0)).Most(12000).Undo([] { putBack("Time & weather" VH_IN "Weather" VH_IN "Weather"); }).Soft().NoPicture());
    check(Check(VH_SKY("Rain"), "number of the rain look (-1 none; the picture shows whether it rains)", [] { return static_cast<double>(GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX()); }, [](double b, double n) { return b < 0 && n >= 0; })
              .Prep([] { GRAPHICS::CLEAR_TIMECYCLE_MODIFIER(); }, 300).To(5).Most(9000).Then([] {}, 5000).Back(is(-1)));
    check(Check(VH_SKY("Wind speed"), "wind the game has, m/s", [] { return static_cast<double>(MISC::GET_WIND_SPEED()); }, [](double, double n) { return n > 9; }).To(4).Most(12000).Soft().Back([](double, double n) { return n < 9; }));
    look(VH_SKY("Wet roads"), 4, 4, 2500);
    look(VH_SKY("Snow on the ground"), 2, 2, 6000);
    look(VH_SKY("Falling snow"), 3, 3, 4000);
    if (vhx::rowOffered("Tracks in the snow")) look(VH_SKY("Tracks in the snow"), 1, 1, 4000);
    // the water: a point of water within 250 m, and its height
    static Vector3 sea{};
    static bool seaOk = false;
    auto level = [] { float h = 0.f; return seaOk && waterAbove(sea.x, sea.y, sea.z - 30.f, &h) ? static_cast<double>(h) : static_cast<double>(NAN); };
    once("water near you?", [] {
        seaOk = false;
        const Vector3 at = here();
        for (int ring = 1; ring <= 6 && !seaOk; ++ring)
            for (int i = 0; i < 16 && !seaOk; ++i) {
                const float a = 6.2831853f * static_cast<float>(i) / 16.f, d = 40.f * static_cast<float>(ring);
                float h = 0.f;
                if (waterAbove(at.x + std::cos(a) * d, at.y + std::sin(a) * d, -25.f, &h) && std::fabs(h) < 1.8f) sea = vec(at.x + std::cos(a) * d, at.y + std::sin(a) * d, h), seaOk = true;
            }
    });
    check(Check(VH_SKY("Water level"), "height of the water", level, [](double b, double n) { return n > b + 0.7 && n < b + 1.3; }).Why([] { return std::string(seaOk ? "" : "the sea is not within 240 m of you"); }).To(3).Most(4000).Back(stays(0.3)));
    look(VH_SKY("Ocean waves"), 7, 7, 3000);
    check(Check(VH_SKY("Season"), "season the game has", [] { const int season = vinco::weather::seasonNow(); return season < 0 ? static_cast<double>(NAN) : static_cast<double>(season); }, [](double b, double n) { return n != b; })
              .Prep([] { press("Time & weather" VH_IN "Fix game weather", 1); }, 800).To(5).Most(8000).Soft().Undo([] { putBack("Time & weather" VH_IN "Season"); }).Back(stays(0.1)));
    once("weather: as before", [] { putBack("Time & weather" VH_IN "Fix game weather"); });
    addFalls();
    // the crowd: downtown is filled anew each time you arrive, once with nobody, once with the game's own number
    static double folk[2] = {}, cars[2] = {};
    for (int k = 0; k < 2; ++k) {
        once("city: away first", [k] {
            if (!k) press("City" VH_IN "Traffic", 0), press("City" VH_IN "Pedestrians", 0);
            else putBack("City" VH_IN "Traffic"), putBack("City" VH_IN "Pedestrians");
            beginTeleport(travelGoal<travelGoalAt("Key Lento")>(), "far away");
        });
        wait(9000, "city: away first");
        once("city: downtown", [] { beginTeleport(travelGoal<travelGoalAt("Downtown")>(), "downtown"); });
        add(k ? "city: people and traffic as usual" : "city: no people, no traffic", 26000, [k](ULONGLONG t) {
            if (t < 20000) return false;
            std::vector<Entity> raw;
            nearbyListOf(me(), raw, false);
            int moving = 0;
            for (const Entity& e : raw) moving += e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_A_VEHICLE(e) && ENTITY::GET_ENTITY_SPEED(e) > 1.f;
            folk[k] = static_cast<double>(peopleNearby(120.f, 64, 8).size()), cars[k] = moving;
            return true;
        });
        shot(k ? "row-City-as-usual" : "row-City-nobody");
    }
    once("city: adding up", [] {
        for (int i = 0; i < 2; ++i) {
            const double* v = i ? cars : folk;
            rowResult(v[1] < 3 ? SKIP : v[0] <= v[1] * 0.4 ? PASS : FAIL, i ? "City" VH_IN "Traffic" : "City" VH_IN "Pedestrians", fmt("%s 20 s after arriving: %.0f at x0, %.0f at the usual number", i ? "cars driving near you" : "people within 120 m", v[0], v[1]));
        }
    });
#undef VH_SKY
}
// Every goal of the row "Place" once: where did it set you down? The heights of the list come from a map and are rounded, so nobody knows before.
void addGoals() {
    struct Stood { float off = 0.f, up = 0.f; bool wet = false, here = false, roof = false, street = false; };
    static std::array<Stood, std::size(kTravelGoals)> stood;
    once("goals: begin", [] { stood = {}; });
    for (size_t i = 0; i < std::size(kTravelGoals); ++i)
        add(std::string("goals: ") + kTravelGoals[i].name, 30000, [i](ULONGLONG t) {
            static ULONGLONG down = 0;
            const TravelGoal& g = kTravelGoals[i];
            if (t == 0) {
                down = 0;
                beginGoal(g);
                return false;
            }
            if (g_tp.phase != 0 && t < 26000) return false;
            if (!down) down = t;
            if (t < down + 2500) return false;  // the fall
            const Vector3 at = here();
            Stood& s = stood[i];
            s = {std::hypot(at.x - g.x, at.y - g.y), at.z - g.z, ENTITY::IS_ENTITY_IN_WATER(me()) != FALSE, true, vinco::moving::lastLanding().roof, vinco::moving::lastLanding().street};
            line(fmt("goal %s: %.1f, %.1f, %.1f stood after %.1f s, %.1f m off on the map, %.1f m above its height%s%s%s%s", g.name, at.x, at.y, at.z, static_cast<double>(t) / 1000.0, s.off, s.up,
                     s.wet ? ", IN WATER" : "", ENTITY::IS_ENTITY_IN_AIR(me()) ? ", still in the air" : "", s.street ? ", on the next street" : "", s.roof ? ", ON A ROOF" : ""));
            return true;
        });
    once("goals: adding up", [] {
        std::string bad;
        int went = 0;
        for (size_t i = 0; i < stood.size(); ++i) {
            const Stood& s = stood[i];
            went += s.here;
            if (s.here && s.up > -4.f && !s.roof && !s.wet) continue;  // a street or a shore beside the goal is right as well
            bad += (bad.empty() ? "" : "; ") + std::string(kTravelGoals[i].name) + (!s.here ? " (no answer)" : fmt(" (%.0f m off, %.0f m up%s)", s.off, s.up, s.wet ? ", water" : s.roof ? ", a roof" : ""));
        }
        result(bad.empty() ? PASS : LOOK, "Go to" VH_IN "Place: all goals", fmt("%d of %zu visited", went, stood.size()) + (bad.empty() ? ", each on firm ground" : "; to look at: " + bad.substr(0, 420)));
    });
}
void addTravel() {
    static Vector3 was{};
    auto away = [] { return static_cast<double>(distanceBetween(here(), was)); };
    check(Check("Go to" VH_IN "Undo last teleport", "metres to where you were", away, [](double b, double n) { return b > 8 && n < 2.5; })
              .Prep([] { was = here(); teleport(mover(), ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 12.f, 1.f))); }, 700).NoPicture());
    check(Check("Places" VH_IN "Save this position" VH_IN "QUICK", "saved positions", [] { return static_cast<double>(g_positions.size()); }, rises(0.5)).Prep([] { if (!g_positionsRead) readPositions(); }, 100).NoPicture());
    check(Check("Places" VH_IN "Save this position" VH_IN "WITH A NAME", "saved positions", [] { return static_cast<double>(g_positions.size()); }, rises(0.5)).Then([] { typeName("VINCO release test"); }).NoPicture());
    for (int i = 0; i < 2; ++i)
        check(Check("Places" VH_IN "Forget a position" VH_IN "FORGET", "saved positions", [] { return static_cast<double>(g_positions.size()); }, falls(0.5)).NoPicture()
                  .Why([] { return std::string(g_positions.size() > g_was.positions ? "" : "nothing of the test is saved"); }).Prep([] { g_positionForget = static_cast<int>(g_positions.size()) - 1; }, 100));
    for (const char* name : {"Port Gellhorn", "Downtown"}) {  // the height of a goal is rounded, and the teleport looks for the ground first: metres on the map
        const int p = travelGoalAt(name);
        check(Check("Go to" VH_IN "Place" VH_IN "Place", "metres on the map to the chosen place", [p] { return std::hypot(here().x - kTravelGoals[p].x, here().y - kTravelGoals[p].y); }, [](double, double n) { return n < (vinco::moving::lastLanding().street ? 180 : 6); })
                  .Act([p] { press("Go to" VH_IN "Place" VH_IN "Place", p); moreTeleportPreset(); }).Then([] {}, 4000).Most(20000).Undo([] { putBack("Go to" VH_IN "Place" VH_IN "Place"); }));
    }
    addGoals();
    check(Check("Go to" VH_IN "Visit the other character", "metres to the other character", [] { return metresTo(otherCharacter()); }, [](double, double n) { return n < 6; }).Then([] {}, 1500).Most(6000)
              .Why([] {
                  const Ped o = otherCharacter();
                  if (thereIs(o) < 0.5) return std::string("the other character is not in the world now");
                  const Vector3 p = ENTITY::GET_ENTITY_COORDS(o, FALSE);
                  return p.z > 700.f || p.z < -100.f || ENTITY::IS_ENTITY_IN_AIR(o) ? fmt("the game keeps the other character off the map (%.0f %.0f %.0f)", p.x, p.y, p.z) : std::string();
              }));
    addReturn();
    check(Check("Go to" VH_IN "Teleport to where I look", "metres moved", away, rises(1.5)).Prep([] { was = here(); }, 100).Most(4000).Soft());
    addReturn();
}
void addProps() {
    static uint64_t model = 0;
    add("a prop for the test", 6000, [](ULONGLONG t) {
        if (t == 0) {
            model = smallProp();
            g_block = Object{};
            if (!model || !spawnObject(model, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 4.f, 0.5f)), &g_block) || !g_block.valid()) { result(SKIP, "Rows: test prop", "the game gave no prop"); return true; }
            rememberSpawn(g_block, "object", model);
            ENTITY::FREEZE_ENTITY_POSITION(g_block, TRUE);
        }
        return t > 900;
    });
    auto need = [] { return std::string(thereIs(g_block) > 0.5 ? "" : "no test prop"); };
#define VH_BUILD(row) "Build" VH_IN row
    check(Check(VH_BUILD("Selected prop" VH_IN "REFRESH"), "props on the list", [] { return static_cast<double>(g_propIndex.size()); }, [](double, double n) { return n >= 1; }).Why(need).Prep([] { g_propIndex.clear(); }, 50).NoPicture());
    once("the test prop is the selected one", [] {
        for (size_t i = 0; i < g_propIndex.size(); ++i) if (g_propIndex[i] < g_spawned.size() && g_spawned[g_propIndex[i]].e == g_block) g_propPick = static_cast<int>(i);
        press("Build" VH_IN "Move (map axes)" VH_IN "Step", 2);
    });
    struct Way { const char* row; int axis; float by; bool turn; };
    // whole keys: the coverage check reads them here
    static const Way kWays[] = {{VH_BUILD("Move (map axes)" VH_IN "+X"), 0, 1.f, false}, {VH_BUILD("Move (map axes)" VH_IN "\xE2\x88\x92X"), 0, -1.f, false}, {VH_BUILD("Move (map axes)" VH_IN "+Y"), 1, 1.f, false},
                                {VH_BUILD("Move (map axes)" VH_IN "\xE2\x88\x92Y"), 1, -1.f, false}, {VH_BUILD("Move (map axes)" VH_IN "UP"), 2, 1.f, false}, {VH_BUILD("Move (map axes)" VH_IN "DOWN"), 2, -1.f, false},
                                {VH_BUILD("Turn" VH_IN "LEFT"), 2, 15.f, true}, {VH_BUILD("Turn" VH_IN "RIGHT"), 2, -15.f, true}, {VH_BUILD("Turn" VH_IN "TILT FWD"), 0, 15.f, true},
                                {VH_BUILD("Turn" VH_IN "TILT BACK"), 0, -15.f, true}, {VH_BUILD("Turn" VH_IN "ROLL L"), 1, -15.f, true}, {VH_BUILD("Turn" VH_IN "ROLL R"), 1, 15.f, true}};
    for (const Way& w : kWays)
        check(Check(w.row, w.turn ? "degrees" : "metres on that axis", [w] {
                  const Vector3 v = w.turn ? ENTITY::GET_ENTITY_ROTATION(g_block, 2) : ENTITY::GET_ENTITY_COORDS(g_block, FALSE);
                  return static_cast<double>(w.axis == 0 ? v.x : w.axis == 1 ? v.y : v.z) * (w.turn ? 57.29578 : 1.0);
              }, [w](double b, double n) { const double d = std::remainder(n - b - w.by, w.turn ? 360.0 : 1e9); return std::fabs(d) < (w.turn ? 1.5 : 0.1); }).Why(need).Most(1200).NoPicture());
    shot("row-Build-props");
    check(Check(VH_BUILD("Turn" VH_IN "LEVEL"), "degrees out of level", [] { const Vector3 r = ENTITY::GET_ENTITY_ROTATION(g_block, 2); return (std::fabs(r.x) + std::fabs(r.y)) * 57.29578; }, is(0, 1.0)).Why(need).Prep([] { propTurn(1, 1, 0); }).NoPicture());
    static const char* const kSet = "VINCO release test";
    auto file = [] { return propSetFolder() / (std::string(kSet) + ".txt"); };
    auto free = [need, file] { std::error_code ec; return std::filesystem::exists(file(), ec) && !need().empty() ? std::string("no test prop") : need(); };
    check(Check(VH_BUILD("Prop sets" VH_IN "SAVE ALL"), "the set is on the disk (1 yes)", [file] { std::error_code ec; return std::filesystem::exists(file(), ec) ? 1.0 : 0.0; }, is(1)).Why(free).Then([] { typeName(kSet); }).NoPicture());
    check(Check(VH_BUILD("Delete" VH_IN "THIS PROP"), "the prop is in the world (1 yes)", [] { return thereIs(g_block); }, is(0)).Why(need).Prep([] {
        for (size_t i = 0; i < g_propIndex.size(); ++i) if (g_propIndex[i] < g_spawned.size() && g_spawned[g_propIndex[i]].e == g_block) g_propPick = static_cast<int>(i); }).NoPicture());
    check(Check(VH_BUILD("Prop sets" VH_IN "LOAD"), "props made", spawnedNow, rises(0.5)).Why([file] { std::error_code ec; return std::string(std::filesystem::exists(file(), ec) ? "" : "the set was not saved"); })
              .Prep([] { for (size_t i = 0; i < g_propSetNames.size(); ++i) if (g_propSetNames[i] == kSet) g_propSetPick = static_cast<int>(i); }).Most(6000));
    once("props: as before", [file] {
        g_block = Object{};
        clearSpawned();
        std::error_code ec;
        std::filesystem::remove(file(), ec);  // the set this test made
        putBack("Build" VH_IN "Move (map axes)" VH_IN "Step");
        rebuildPropEditorPage();
    });
#undef VH_BUILD
}
void addMenuRows() {
    check(Check("Explorer" VH_IN "Weather reads" VH_IN "WEATHERS", "weathers read from the game", [] { return static_cast<double>(g_gameWeathers.size()); }, [](double, double n) { return n > 5; }).Prep([] { g_gameWeathers.clear(); }, 50).Most(6000).NoPicture());
    // a settings profile: saved in a free place, one switch turned, loaded: the switch is back; and undone
    static int& slot = g_was.profile;
    auto file = [] { return filecore::settle(), menuFile((L"VINCO_Profile_" + std::to_wstring(slot + 1) + L".ini").c_str()); };
    auto need = [] { return std::string(slot < 0 ? "all three profiles are in use" : ""); };
    once("settings: a free profile", [] {
        slot = -1;
        for (int i = 2; i >= 0; --i) {
            std::error_code ec;
            if (!std::filesystem::exists(menuFile((L"VINCO_Profile_" + std::to_wstring(i + 1) + L".ini").c_str()), ec)) slot = i;
        }
        if (slot >= 0) press("System" VH_IN "Settings profile" VH_IN "Settings profile", slot);
    });
    check(Check("System" VH_IN "Settings profile" VH_IN "SAVE", "the profile is on the disk (1 yes)", [file] { std::error_code ec; return slot >= 0 && std::filesystem::exists(file(), ec) ? 1.0 : 0.0; }, is(1)).Why(need).NoPicture());
    static bool& shown = g_was.shown;
    auto show = [] { return g_wish.screen.place == shown ? 1.0 : 0.0; };
    check(Check("System" VH_IN "Settings profile" VH_IN "LOAD", "a switch stands as it was saved (1 yes)", show, is(1)).Why(need).Prep([] { shown = g_wish.screen.place; g_was.turned = true; g_was.snapshot = g_lastSnapshot; g_wish.screen.place = !shown; }, 200).Most(6000).NoPicture());
    check(Check("System" VH_IN "Undo the last settings change", "the switch stands as it was saved (1 yes)", show, is(0)).Why(need).Most(6000).NoPicture());
    once("settings: as before", [file] {
        if (slot < 0) return;
        if (std::exchange(g_was.turned, false)) g_wish.screen.place = shown;
        std::error_code ec;
        std::filesystem::remove(file(), ec);  // the profile this test made
        putBack("System" VH_IN "Settings profile" VH_IN "Settings profile");
        slot = -1;
    });
    once("menu looks", [] { setMenuOpen(true); selectMenuPage(ME_VITALS_P); });
    for (const char* k : {"Menu" VH_IN "Language", "Menu" VH_IN "Menu look", "Menu" VH_IN "Menu skin"}) look(k, -1, -1, 900);
    once("menu looks: done", [] { setMenuOpen(false); });
}
// Nine bodyguards against five who are after you, a minute at most: do they stay and shoot? Until 1.0 they ran and got their order again,
// 512 times in one fight. The menu's own line of it is "guards: fight over after ...".
// Twice: with the settings every guard gets, which is the row's result, and with the longer list as well (kBodyguardLonger in
// features/people.rules.h). The line "Guards: the longer list" puts both side by side.
struct GuardFight { bool fought = false; int beaten = 0, foes = 0, left = 0, fled = 0; double seconds = 0; };
GuardFight g_guardFights[2];
void addGuardFight(bool longer) {
    struct Fight { std::vector<Ped> foes; std::map<uint64_t, bool> flees; int flights = 0, made = 0; ULONGLONG at = 0, began = 0; bool ours = false; };
    static Fight f;
    static constexpr int kGuards = 9, kFoes = 5;
    const char* const key = "Bodyguards" VH_IN "Defend me";
    const char* const longerName = "Guards: the longer list";
    // Only the first run speaks for the row.
    auto say = [key, longer, longerName](int verdict, const std::string& what) { longer ? result(verdict, longerName, what) : rowResult(verdict, key, what); };
    const std::string with = longer ? " (longer list)" : "";
    auto down = [] { return static_cast<int>(std::count_if(f.foes.begin(), f.foes.end(), [](const Ped& p) { return !alivePed(p); })); };
    auto watch = [] {  // how often one of them begins to run
        for (const Ped& g : g_guards) {
            const bool now = alivePed(g) && PED::IS_PED_FLEEING(g);
            bool& was = f.flees[g.b];
            f.flights += now && !was, was = now;
        }
    };
    add("bodyguards: nine of them" + with, 75000, [key, say, longer](ULONGLONG t) {
        if (t == 0) {
            f = {};
            g_guardFights[longer] = {};
            if (!g_guards.empty()) return say(SKIP, "you have bodyguards of your own"), true;
            f.ours = true;
            vinco::people::useLongerList(longer);
            press(key, 1), press("Bodyguards" VH_IN "Stand your ground (no fleeing)", 1);
            g_guardsToHire = kGuards;
        }
        return g_guards.size() >= kGuards || t >= 60000;
    });
    add("bodyguards: five against them" + with, 15000, [say, watch](ULONGLONG t) {
        if (!f.ours) return true;
        const int guards = static_cast<int>(g_guards.size());
        if (t == 0 && guards < kGuards) f.made = -1, say(SKIP, fmt("the game made only %d of %d guards", guards, kGuards));
        if (f.made < 0) return true;
        if (f.made < kFoes) {  // one after the other: each takes the game a moment
            if (t < 500u * static_cast<ULONGLONG>(f.made)) return false;
            const auto& model = vhguard::kGuardModels[static_cast<std::size_t>(f.made) % std::size(vhguard::kGuardModels)];
            Ped foe;
            if (spawnPed(model.key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(static_cast<float>(f.made * 3 - 6), 26.f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + kHalfTurn, &foe) && foe.valid()) {
                rememberSpawn(foe, "ped", model.key);
                queueArm(foe, 0, true);
                f.foes.push_back(foe);
            }
            if (++f.made == kFoes) f.at = t;
            return false;
        }
        if (f.foes.empty()) return say(SKIP, "the game made nobody to fight against"), true;
        if (!g_phase) {
            if (t < f.at + 2500) return false;  // their guns
            g_phase = 1, f.at = t, f.began = clockNow();
            for (const Ped& p : f.foes) if (alivePed(p)) vinco::people::fight(p, me());
        }
        watch();
        return t >= f.at + 1500;  // in the middle of it: the picture
    });
    shot(longer ? "row-Bodyguards-Fight-longer-list" : "row-Bodyguards-Fight", [] { return f.began != 0; });
    add("bodyguards: nine against five" + with, 70000, [say, down, watch, longer](ULONGLONG) {
        if (!f.began) return true;
        watch();
        const ULONGLONG lasted = clockNow() - f.began;
        const int guards = static_cast<int>(g_guards.size());
        if (down() < static_cast<int>(f.foes.size()) && lasted < 60000) return false;
        const int beaten = down(), all = static_cast<int>(f.foes.size());
        // Each of them once is worth a look, more is the old fault.
        const double seconds = static_cast<double>(lasted) / 1000.0;
        g_guardFights[longer] = {true, beaten, all, guards, f.flights, seconds};
        const std::string what = fmt("%d of %d foes down after %.0f s, %d of %d guards left, they ran away %d times (0 is right)", beaten, all, seconds, guards, kGuards, f.flights);
        if (!longer) return say(beaten < all || guards < kGuards / 2 || f.flights > kGuards ? FAIL : f.flights ? LOOK : PASS, what), true;
        const GuardFight& usual = g_guardFights[0];  // chance has a part in one fight: whoever reads it decides, after several runs
        say(LOOK, what + (usual.fought ? fmt("; with the usual one %d of %d after %.0f s, %d left, ran away %d times", usual.beaten, usual.foes, usual.seconds, usual.left, usual.fled)
                                       : std::string("; no fight with the usual one to compare")));
        return true;
    });
    wait(1500, "the menu's own line about the fight");  // it comes with the round after the last one is down
    once("bodyguards: the fight is over" + with, [key] {
        vinco::people::useLongerList(false);
        for (const Ped& p : f.foes) if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p)) deletePerson(p);
        if (f.ours) {
            const std::vector<Ped> gone = g_guards;
            dismissGuards();
            for (const Ped& g : gone) deletePerson(g);
            putBack(key), putBack("Bodyguards" VH_IN "Stand your ground (no fleeing)");
        }
        makeWhole();  // the next fight begins as this one did
        f = {};
    });
}
// Loud things last: they may hurt bystanders, and a crash here costs the least.
void addRough() {
    takeCar("rows: a car to push", false);
    static Vector3 stood{};
    auto moved = [] { return g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car) ? static_cast<double>(distanceBetween(ENTITY::GET_ENTITY_COORDS(g_car, FALSE), stood)) : static_cast<double>(NAN); };
    auto put = [] {
        if (g_car.valid()) ENTITY::SET_ENTITY_COORDS(g_car, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 9.f, 0.3f)), FALSE, FALSE, FALSE, FALSE, -1.f);
    };
    static double weak = 0.0;
    for (int k = 0; k < 3; ++k)  // 6 m: the car 9 m away stays; 12 m: it flies; and stronger flies further
        add(k == 0 ? "shockwave: out of reach" : k == 1 ? "shockwave: in reach" : "shockwave: stronger", 9000, [k, put, moved](ULONGLONG t) {
            static double most = 0.0;
            if (t == 0) { most = 0.0; put(); press("Moves" VH_IN "Shockwave" VH_IN "Radius", k ? 1 : 0); press("Moves" VH_IN "Shockwave" VH_IN "Strength", k == 2 ? 3 : 0); }
            if (t < 1500) return false;
            if (!g_phase) { g_phase = 1; stood = ENTITY::GET_ENTITY_COORDS(g_car, FALSE); shockwaveNow(); }
            most = std::max(most, moved());
            if (t < 4500) return false;
            static double still = 0.0;
            if (k == 0) still = most;
            if (k == 1) weak = most, rowResult(still < 1.0 && most > 2.0 ? PASS : FAIL, "Moves" VH_IN "Shockwave" VH_IN "Radius", fmt("a car 9 m away moves %.1f m at 6 m reach, %.1f m at 12 m", still, most));
            if (k == 2) rowResult(most > weak * 1.3 && most > 2.0 ? PASS : FAIL, "Moves" VH_IN "Shockwave" VH_IN "Strength", fmt("the car moves %.1f m at x1, %.1f m at x3", weak, most));
            return true;
        });
    shot("row-Moves-Shockwave");
    once("shockwave: as before", [] { putBack("Moves" VH_IN "Shockwave" VH_IN "Radius"); putBack("Moves" VH_IN "Shockwave" VH_IN "Strength"); });
    auto body = [] { return g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car) ? static_cast<double>(VEHICLE::GET_VEHICLE_BODY_HEALTH(g_car)) : static_cast<double>(NAN); };
    check(Check("City" VH_IN "Explosion ahead", "body of a car 12 m ahead (1 = whole)", body, falls(0.02)).Why([] { return std::string(thereIs(g_car) > 0.5 ? "" : "no test car"); }).Prep([] {
        Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 12.f, 0.3f));
        ENTITY::SET_ENTITY_COORDS(g_car, at, FALSE, FALSE, FALSE, FALSE, -1.f); }, 1500).Most(2500));
    leaveCar(true);
    check(Check("City" VH_IN "Clear the area (50 m)", "people within 50 m", [] { return static_cast<double>(peopleNearby(50.f, 64, 8).size()); }, [](double b, double n) { return n <= b / 2; })
              .Why([] { return std::string(peopleNearby(50.f, 64, 8).empty() ? "nobody within 50 m" : ""); }).Most(2000));
    takeCar("rows: a car to blow up", true);
    check(Check("This vehicle" VH_IN "Explode", "engine of the car (1 = whole)", [] { return g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car) ? (ENTITY::IS_ENTITY_DEAD(g_car) ? -1.0 : static_cast<double>(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(g_car))) : -1.0; }, [](double, double n) { return n <= 0; }).Why(needCar).Most(3000));
    leaveCar(true);
    addGuardFight(false), addGuardFight(true);
    once("rough: you are whole", [] { makeWhole(); dropStars(); });
}

// ---------------------------------------------------------------------------------------------------- begin and end
// ---------------------------------------------------------------------------------------------------- rows nothing in the game answers for
// A switch or a choice whose effect cannot be asked of the game: a key, a size, a place on the screen, what a button will use. It is
// pressed and put back within one frame, so nothing in the game ever sees the other value. What that proves: the row is there under
// the name the documents give it and can be used, the value behind it follows the press, the menu would keep it under that name (its
// line of the settings, or its key in VINCO_Launch.ini, stands otherwise and nothing else does), and all of it is as before afterwards.
// What it does not prove is what the row does: that is a picture, or a hand's work (the lists in tests/release_coverage_test.py).
void quiet(const std::string& key) {
    once(key, [key] {
        const MenuRow* it = rowOf(key);
        if (!it) return rowResult(SKIP, key, "not run: the menu has no such row now");
        if (it->held.locked && !it->held.lab) return rowResult(SKIP, key, "not run: the row is locked");
        const bool flag = it->onOff.at != nullptr, own = vhlaunch::ownRow(*it);
        const int options = flag ? 2 : it->oneOf.at ? static_cast<int>(it->oneOf.texts.size()) : 0;
        if (options < 2) return rowResult(SKIP, key, options ? "not run: the row has only one choice now" : "not run: neither a switch nor a choice");
        const std::string name = VH_IN + it->caption + ": was ", line = '\t' + it->caption + '\t';  // as vhrules::rowsLeftChanged and the settings write a row; IT may be gone after the press
        const auto file = [own] { return own ? (filecore::settle(), vhlaunch::readIni()) : vhlaunch::Ini{}; };
        size_t rows = 0;
        const int was = valueOf(key), to = flag ? !was : was == 0 ? 1 : 0;  // a choice: between its first two (a last one may ask for a text)
        const std::string before = settingsText(rows);
        const bool saved = !own && before.find(line) != std::string::npos;  // some pages are never saved (money, people, research): then nothing may change there
        const vhlaunch::Ini iniBefore = file();
        const bool pressed = press(key, to);
        const int mid = valueOf(key);
        const std::vector<std::string> moved = vhrules::rowsLeftChanged(before, settingsText(rows));
        const vhlaunch::Ini iniMid = file();
        putBack(key);
        const int after = valueOf(key);
        const std::vector<std::string> left = vhrules::rowsLeftChanged(before, settingsText(rows));
        const vhlaunch::Ini iniAfter = file();
        int keys = 0, fresh = 0;  // a key the file did not have before stays, with what the row stood at: only told
        bool home = true;
        for (const auto& [k, v] : iniMid) keys += !iniBefore.count(k) || iniBefore.at(k) != v;
        for (const auto& [k, v] : iniBefore) home = home && iniAfter.count(k) && iniAfter.at(k) == v;
        for (const auto& [k, v] : iniAfter) fresh += !iniBefore.count(k);
        const bool follows = pressed && mid == to && after == was;
        const bool itsOwn = !moved.empty() && std::all_of(moved.begin(), moved.end(), [&name](const std::string& l) { return l.find(name) != std::string::npos; });
        const bool kept = own ? keys == 1 && home : saved ? itsOwn && left.empty() : moved.empty() && left.empty();
        std::string said = fmt("%d before, %d pressed, %d put back; ", was, mid, after);
        said += own ? fmt("kept in VINCO_Launch.ini: %d key changed, every line the file had is %s afterwards", keys, home ? "as before" : "NOT as before") + (fresh ? fmt(", %d key is new in it", fresh) : std::string())
                : saved ? fmt("kept in the settings: %d line(s) changed", static_cast<int>(moved.size())) + (moved.empty() ? std::string() : " (" + moved[0] + ")")
                : moved.empty() ? std::string("not kept in the settings, as its page or its kind is meant to be: nothing changed there") : "it has no line in the settings, and yet one changed: " + moved[0];
        if (!left.empty()) said += "; LEFT CHANGED " + left[0];
        rowResult(follows && kept ? PASS : FAIL, key, said);
    });
}
// The rows of quiet(), by the part of the rows they run with.
struct QuietRow { int part; const char* key; };
const QuietRow kQuietRows[] = {
    {1, "Vitals" VH_IN "No ragdoll"}, {1, "Vitals" VH_IN "Focus" VH_IN "Slot"}, {1, "Moves" VH_IN "Fast run" VH_IN "Speed"}, {1, "Wanted" VH_IN "No police patrols"},
    {1, "Look" VH_IN "Block the phone while borrowed"}, {1, "Look" VH_IN "Return on arrest or death"}, {1, "Look" VH_IN "Keep after loads"},
    {1, "View" VH_IN "Clean recording key"}, {1, "View" VH_IN "World map: what is named"}, {1, "View" VH_IN "World map: names pack"}, {1, "View" VH_IN "Widget motion"}, {1, "View" VH_IN "Talk and message windows"}, {1, "View" VH_IN "Tips of the game"}, {1, "View" VH_IN "Hints of VINCO and its mods"}, {1, "View" VH_IN "Training results"}, {1, "View" VH_IN "How solid small windows are"},
    {1, "Designs" VH_IN "Speedometer look"}, {1, "Designs" VH_IN "Navigation look"}, {1, "Designs" VH_IN "Crosshair look"}, {1, "Designs" VH_IN "Pickup hint in our look"},
    {1, "Designs" VH_IN "Notification style"}, {1, "Designs" VH_IN "Talk and message windows"}, {1, "Designs" VH_IN "Menu look"}, {1, "Designs" VH_IN "Menu skin"}, {1, "Designs" VH_IN "Panel colours"},
    {1, "Designs" VH_IN "Panel style"}, {1, "Designs" VH_IN "Look of the pause page"},
    {1, "Menu" VH_IN "Look of the pause page"}, {1, "Menu" VH_IN "How solid the pause page is"},
    {1, "View" VH_IN "Widgets step back when idle"}, {1, "View" VH_IN "Panel time"}, {1, "View" VH_IN "Amount of messages"}, {1, "View" VH_IN "Answer key: yes"}, {1, "View" VH_IN "Answer key: no"},
    {1, "View" VH_IN "Use key at a prompt"}, {1, "View" VH_IN "Phone apps key"}, {1, "View" VH_IN "Phone size"}, {1, "View" VH_IN "Phone apps size"}, {1, "View" VH_IN "Widget magnet"},
    {1, "View" VH_IN "Minimap: closer on foot"}, {1, "View" VH_IN "Minimap: wider in the air"}, {1, "View" VH_IN "Reversing camera: place"}, {1, "View" VH_IN "Reversing camera: size"},
    {1, "View" VH_IN "Reversing camera: starts"}, {1, "View" VH_IN "Reversing camera: stays"}, {1, "View" VH_IN "Reversing camera: not while"}, {1, "View" VH_IN "Reversing camera: soft change"},
    {1, "Weapons" VH_IN "Weapon set" VH_IN "Weapon set"}, {1, "Items & money" VH_IN "Cash" VH_IN "Cash amount"}, {1, "Items & money" VH_IN "Bank" VH_IN "Bank amount"},
    {1, "Items & money" VH_IN "Item category"}, {1, "Items & money" VH_IN "Item amount"},
    {1, "Handling" VH_IN "Speedometer"}, {1, "Handling" VH_IN "Speedometer look"}, {1, "Handling" VH_IN "Speedometer position"}, {1, "Handling" VH_IN "Navigation look"}, {1, "Handling" VH_IN "Hide all widgets"},
    {2, "Handling" VH_IN "Left click does not accelerate"}, {2, "Handling" VH_IN "Engine power"}, {2, "Garage" VH_IN "My vehicle" VH_IN "My vehicle"},
    {2, "Garage" VH_IN "No key needed for spawned vehicles"}, {2, "Garage" VH_IN "Garage copy" VH_IN "Car"}, {2, "Garage" VH_IN "Garage copy" VH_IN "Into"},
    {2, "Garage" VH_IN "Saved car" VH_IN "Saved car"}, {2, "Garage" VH_IN "Forget a saved car" VH_IN "Car to forget"},
    {4, "Nearby" VH_IN "Select everyone nearby"}, {4, "Nearby" VH_IN "Scan radius"}, {4, "Nearby" VH_IN "Mark the selected person on the map"}, {4, "Nearby" VH_IN "Saved person" VH_IN "Saved person"},
    {4, "Crowd" VH_IN "People run away"}, {4, "Crowd" VH_IN "Freeze world AI" VH_IN "Radius"}, {4, "Bodyguards" VH_IN "Mark bodyguards on the map"},
    {4, "City" VH_IN "Riot" VH_IN "Intensity"}, {4, "City" VH_IN "Crowd (riot and war)"}, {4, "City" VH_IN "Fighters may attack me"},
    {8, "Go to" VH_IN "Show the whole map (fog hidden)"}, {8, "Places" VH_IN "Forget a position" VH_IN "Position to forget"}, {8, "Time & weather" VH_IN "Widget position"},
    {8, "City" VH_IN "Rails without trains"}, {8, "City" VH_IN "Water without boats"},
    {8, "Build" VH_IN "Selected prop" VH_IN "Prop"}, {8, "Build" VH_IN "Prop sets" VH_IN "Prop set"},
    {16, "Story" VH_IN "Relationship" VH_IN "Relationship target"}, {16, "Story" VH_IN "Jason's criminal status" VH_IN "Jason target"}, {16, "Story" VH_IN "Lucia's criminal status" VH_IN "Lucia target"},
    {16, "Time & weather" VH_IN "Game weather list" VH_IN "Game weather list"},  // after the row WEATHERS of this part has read the list
    {16, "Explorer" VH_IN "Raw native diagnostics"}, {16, "Explorer" VH_IN "Nearby buffer layout"}, {16, "Signals" VH_IN "Trace" VH_IN "Trace target"}, {16, "Signals" VH_IN "Trace" VH_IN "For"},
    {16, "Menu" VH_IN "Launch screen at start"}, {16, "System" VH_IN "Keep switches and choices by themselves"}, {16, "System" VH_IN "Check for updates at start"},
    {16, "System" VH_IN "Beta channel (pre-releases)"}};
// The button that puts waves, water level and wet roads back: one of the three is set otherwise, the button pressed, all three read.
void addWaterBack() {
    once("Time & weather" VH_IN "Water and roads: back to normal", [] {
        const std::string key = "Time & weather" VH_IN "Water and roads: back to normal";
        static const char* const kThree[] = {"Time & weather" VH_IN "Ocean waves", "Time & weather" VH_IN "Water level", "Time & weather" VH_IN "Wet roads"};
        for (const char* k : kThree) if (!rowOf(k)) return rowResult(SKIP, key, std::string("not run: the menu has no row ") + k);
        for (const char* k : kThree) press(k, valueOf(k));  // noted as they stand: putBack gives each of them back
        const bool set = press(kThree[0], 2) && valueOf(kThree[0]) == 2;
        const bool pressed = set && press(key);
        const int now[3] = {valueOf(kThree[0]), valueOf(kThree[1]), valueOf(kThree[2])};
        for (const char* k : kThree) putBack(k);
        rowResult(!pressed ? SKIP : now[0] == 0 && now[1] == 0 && now[2] == 0 ? PASS : FAIL, key,
                  pressed ? fmt("waves set to 2, then the button: waves %d, water level %d, wet roads %d (0 is the game's own); your three choices are back", now[0], now[1], now[2]) : std::string("not run: the rows cannot be used now"));
    });
}
// SETTINGS > Designs: every design by its card, a picture of the page with each, and the button that gives your own looks back.
void addDesigns() {
    static std::array<int, vhgs::kWidgets> looks{};
    static int skin = 0, followed = 0;
    const auto looksNow = [] { std::array<int, vhgs::kWidgets> out{}; for (int i = 0; i < vhgs::kWidgets; ++i) out[static_cast<size_t>(i)] = vhgs::designOf(i); return out; };
    once("designs: the page", [looksNow] { looks = looksNow(), skin = vhtheme::skin(), followed = 0; setMenuOpen(true), selectMenuPage(SET_DESIGNS_P); });
    wait(1500, "designs: the page");
    shot("designs-yours");
    for (int d = 0; d < vhwlook::kLooks; ++d) {
        once(std::string("designs: ") + vhwlook::kAll[d].name, [d] {
            rdDesignClick(d);
            bool all = true;
            for (int i = 0; i < vhgs::kWidgets; ++i) all = all && (!vhwlook::offered(i, d) || vhgs::designOf(i) == d);
            followed += all && valueOf("Designs" VH_IN "Skin for all widgets") == d;
        });
        wait(900, std::string("designs: ") + vhwlook::kAll[d].name);
        shot("designs-" + std::string(vhwlook::kAll[d].key));
    }
    once("Designs" VH_IN "Skin for all widgets", [] { rowResult(followed == vhwlook::kLooks ? PASS : FAIL, "Designs" VH_IN "Skin for all widgets", fmt("%d of %d designs: every widget that has it took it, and the row says so", followed, vhwlook::kLooks)); });
    once("Designs" VH_IN "Back to the designs I had", [looksNow] {
        const std::string key = "Designs" VH_IN "Back to the designs I had";
        const bool pressed = press(key), home = looksNow() == looks && vhtheme::skin() == skin;
        for (int i = 0; i < vhgs::kWidgets; ++i) vhgs::setDesign(i, looks[static_cast<size_t>(i)]);  // whatever the button did
        vhtheme::skin() = skin, saveTheme(), vhgs::savePlaces();
        rowResult(!pressed ? SKIP : home ? PASS : FAIL, key, !pressed ? "not run: the row cannot be used now" : home ? "every widget and the menu have the look from before" : "something kept another look; the test has put it back");
        setMenuOpen(false);
    });
}
// Two buttons of the settings that write a file: what they wrote is read, and the file is as before afterwards.
void addFileButtons() {
    once("Menu" VH_IN "Run the setup assistant at the next start", [] {
        const std::string key = "Menu" VH_IN "Run the setup assistant at the next start";
        filecore::settle();
        const vhlaunch::Ini before = vhlaunch::readIni();
        if (!before.count("setup") || !before.count("show")) return rowResult(SKIP, key, "not run: VINCO_Launch.ini has no lines setup= and show= that could be put back afterwards");
        const bool show = vhlaunch::g_showRow;
        if (!press(key)) return rowResult(SKIP, key, "not run: the row cannot be used now");
        filecore::settle();
        vhlaunch::Ini mid = vhlaunch::readIni();
        vhlaunch::changeIni({{"setup", before.at("setup")}, {"show", before.at("show")}});
        vhlaunch::g_showRow = show;
        filecore::settle();
        const bool home = vhlaunch::readIni() == before;
        rowResult(mid["setup"] == "0" && mid["show"] == "1" && home ? PASS : FAIL, key, "the file said setup=" + mid["setup"] + " show=" + mid["show"] + " after the press; " + (home ? "it is as before again" : "it is NOT as before again"));
    });
    once("Menu" VH_IN "Write the list of untranslated texts", [] {
        const std::string key = "Menu" VH_IN "Write the list of untranslated texts";
        const std::filesystem::path list = menuFile(L"VINCO_Untranslated.txt");
        std::error_code ec;
        filecore::settle();
        if (list.empty() || std::filesystem::exists(list, ec)) return rowResult(SKIP, key, "not run: you have such a list beside the menu, the test would write over it");
        if (!press(key)) return rowResult(SKIP, key, "not run: the row cannot be used now");
        filecore::settle();
        std::string text;
        const bool there = filecore::readWhole(list, text) == filecore::Read::done;
        filecore::forget(list);
        std::filesystem::remove(list, ec);  // the list this test asked for
        rowResult(there && !std::filesystem::exists(list, ec) ? PASS : FAIL, key, there ? fmt("%d bytes written; the test's list is removed again", static_cast<int>(text.size())) : std::string("no file VINCO_Untranslated.txt after the press"));
    });
}
void addQuiet(int part) {
    for (const QuietRow& q : kQuietRows) if (q.part == part) quiet(q.key);
    if (part == 8) addWaterBack();
    if (part == 16) addFileButtons();
}
void rowsBegin() {
    setMenuOpen(false);  // the studios leave it open, and ten pictures of rows showed only the menu (2026-12-28)
    g_kept.clear();
    g_was = {};
    g_was.set = true;
    g_was.never = g_wish.law.noStars;
    g_was.labs = g_labsEnabled;
    if (!g_positionsRead) readPositions();
    g_was.positions = g_positions.size();
    g_was.cars = savedCarCount();
    g_was.mine = g_myVehicles.size();
    g_was.all = g_peopleSelectAll;
    g_spawnMark = g_spawned.size();
    g_wish.law.noStars = true;
    if (!g_labsEnabled) press("Labs" VH_IN "Experimental features", 1);
}
// What the rows put on your own lists and files and did not get to take away again: a stop in the middle (Backspace, your death, a
// mission) left a position, a car and a person called "VINCO release test", a set of clothes, a prop set, a settings profile and
// hired guards behind until 2026-12-26. The rows that forget them in a whole run forget them here.
void rowsTrim() {
    Before& w = g_was;
    for (int i = 0; i < 2 && g_positionsRead && g_positions.size() > w.positions; ++i) {
        g_positionForget = static_cast<int>(g_positions.size()) - 1;
        if (!press("Places" VH_IN "Forget a position" VH_IN "FORGET")) break;
    }
    if (g_myVehicles.size() > w.mine) g_myVehIndex = static_cast<int>(g_myVehicles.size()) - 1, press("Garage" VH_IN "My vehicle" VH_IN "REMOVE");
    if (savedCarCount() > w.cars && savedCarName(savedCarCount() - 1) == "VINCO release test") g_carForget = static_cast<int>(savedCarCount()) - 1, press("Garage" VH_IN "Forget a saved car" VH_IN "FORGET");
    if (!g_savedPeople.empty() && g_savedPeople.size() > w.people && g_savedPeople.back().name == "VINCO release test")
        g_savedPersonIndex = static_cast<int>(g_savedPeople.size()) - 1, press("Nearby" VH_IN "Saved person" VH_IN "FORGET");
    if (w.clothesSet >= 0 && w.clothesSet < vhx::kSets) vhx::g_sets[w.clothesSet] = {}, vhx::setsWrite();
    std::error_code ec;
    std::filesystem::remove(propSetFolder() / "VINCO release test.txt", ec);
    if (w.profile >= 0) {
        // The row LOAD made the menu write a snapshot with the switch the test had turned. After a stop before the undo step it was the
        // one "Undo the last settings change" took next: it is set aside as an undone one, the way the undo step leaves it.
        if (w.turned && !g_lastSnapshot.empty() && g_lastSnapshot != w.snapshot && g_lastSnapshot.filename().u8string().find("_before-profile") != std::string::npos) {
            filecore::settle(g_lastSnapshot);
            std::filesystem::rename(g_lastSnapshot, std::filesystem::path(g_lastSnapshot).concat(L".undone"), ec);
        }
        if (w.turned) g_wish.screen.place = w.shown;
        std::filesystem::remove(menuFile((L"VINCO_Profile_" + std::to_wstring(w.profile + 1) + L".ini").c_str()), ec);
    }
    if (w.hired) {
        const std::vector<Ped> gone = g_guards;
        dismissGuards();
        for (const Ped& g : gone) deletePerson(g);
    }
    if (w.rideSet) g_guardsRide = w.ride;
    vestBack();
    g_peopleSelectAll = w.all;
    w.clothesSet = w.profile = -1, w.turned = w.rideSet = false, w.hired = 0;
}
void rowsEnd() {  // also after a stop in the middle
    if (!g_was.set) return;
    vinco::people::useLongerList(false);
    if (g_textEdit) g_textEditCancel = true, g_textEdit = false;
    g_editSwitch = true;
    for (size_t i = g_kept.size(); i-- > 0;) press(g_kept[i].key, g_kept[i].value);
    g_editSwitch = false;
    g_kept.clear();
    rowsTrim();
    trainedBack();
    for (size_t i = 0; i < g_was.places.size(); ++i) vhgs::g_place[i] = g_was.places[i];
    if (!g_was.places.empty()) vhgs::standsAgain(), vhgs::savePlaces();
    if (g_person.valid() && ENTITY::DOES_ENTITY_EXIST(g_person)) deletePerson(g_person);
    g_person = Ped{};
    g_block = Object{};
    keepEnd();
    clearSpawned();
    g_wish.law.noStars = g_was.never;
    dropStars();
    limitStars();
    g_was.set = false;
}
// What the menu takes for granted about the game's numbers. A wrong one here breaks many functions at once.
void addFacts() {
    add("facts: the unit of a heading", 9000, [](ULONGLONG t) {
        static const float turn[4] = {0.5f, 2.0f, 3.6f, 5.5f};
        static float worst = 0.f, was = 0.f;
        static std::string seen;
        const Entity e = mover();
        if (t == 0) worst = 0.f, seen.clear(), was = ENTITY::GET_ENTITY_HEADING(e), g_phase = 0;
        if (g_phase == 0) return ENTITY::SET_ENTITY_HEADING(e, turn[0]), g_phase = 1, false;
        if (t < static_cast<ULONGLONG>(g_phase) * 600) return false;
        const float h = ENTITY::GET_ENTITY_HEADING(e);
        const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
        worst = std::max(worst, std::hypot(f.x + std::sin(h), f.y - std::cos(h)));
        seen += fmt(" set %.2f read %.3f forward %.2f %.2f;", turn[g_phase - 1], h, f.x, f.y);
        if (g_phase < 4) return ENTITY::SET_ENTITY_HEADING(e, turn[g_phase]), ++g_phase, false;
        ENTITY::SET_ENTITY_HEADING(e, was);
        result(worst < 0.15f ? PASS : FAIL, "Fact: headings are radians", fmt("largest gap to (-sin, cos) %.2f;", worst) + seen);
        return true;
    });
    once("facts: the unit of a road's heading", [] {
        std::string seen;
        float most = 0.f;
        int n = 0;
        for (int i = 0; i < 8; ++i) {
            alignas(16) float pos[8] = {}, way[8] = {};
            const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mover(), vec(std::sin(i * 0.785f) * 90.f, std::cos(i * 0.785f) * 90.f, 0.f));
            if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, reinterpret_cast<Any>(pos), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) || !std::isfinite(way[0])) continue;
            ++n, most = std::max(most, std::fabs(way[0])), seen += fmt(" %.2f", way[0]);
        }
        result(n < 3 ? SKIP : LOOK, "Fact: a road's heading", fmt("%d roads, largest %.2f (over 6.29: degrees, else radians):", n, most) + seen);
    });
}
void addRows() {
    once("rows: begin", rowsBegin);
    once("rows: the Lua mods stand still", [] { g_modsRest = true; });  // a car thief of a mod took the test car on 2026-12-22
    once("rows: the libraries", [] { refreshCatalogPages(); });
    addFacts();
    if (g_rows & 1) addMe(), addClothes(), addView(), addDesigns(), addQuiet(1);
    if (g_rows & 2) addVehicleRows(), addQuiet(2);
    if (g_rows & 4) addPeople(), addQuiet(4);
    if (g_rows & 8) addTravel(), addWorld(), addProps(), addQuiet(8);
    if (g_rows & 16) addMenuRows(), addQuiet(16);
    if (g_rows & 64) takeCar("weight: a car for it", true), addWeight(), leaveCar(true), addFalls();
    if (g_rows & 32) addPolice(), addRough();
    once("rows: end", rowsEnd);
    once("rows: the Lua mods go on", [] { g_modsRest = false; });
}
#undef VH_IN
}  // namespace vhrt
