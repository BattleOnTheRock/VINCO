// Release test, part "custody" (2026-12-22): the part Prison of Better Life in the game, by script, so that a release can say what
// works and what does not. Every point ends in a line of its own with what was measured, and all of them once more as a short table
// at the end of the log ("prison summary:"). Four courses: a try (station, the things to do, the yard twice, "Stop it"), a sentence with
// bail asked and paid, a sentence of one minute served to its end, a try with the part switched off inside, and a death in custody.
// What it costs: what the game takes after a death. The bail (paid out of the account, at most $5,000) is given back as soon as it was
// paid, also after a stop in the middle (bailKeep, bailBack; until 2026-12-26 it was gone). The game saves by itself after a death and
// after a booking; the test never saves and never touches a save point.
// The part "arrest" (its own word, and last in "all") is one REAL arrest: which of the game's answers tells it, the question, the station.
// Better Life runs with a copy of the player's settings meanwhile (lifeBegin); stopping the test takes the player home through the
// part's own way out. Included by release_test.inc after release_new.inc.
namespace vhrt {
constexpr float kStation[3] = {-2654.6f, -3530.5f, 10.4f}, kYard[3] = {-2789.4f, -2888.6f, 12.1f}, kSickbay[3] = {-2488.2f, -3411.6f, 9.9f}, kGate[3] = {-3276.3f, -2983.3f, 8.3f};
struct Task { const char* name; float at[3]; bool yard; };
constexpr Task kTasks[] = {{"Give your statement", {-2661.5f, -3526.5f, 10.4f}, false}, {"Mop the floor", {-2664.f, -3530.5f, 10.4f}, false}, {"Fill in the forms", {-2648.6f, -3530.5f, 10.4f}, false},
                           {"Pick up litter", {-2775.4f, -2875.2f, 12.1f}, true}, {"Work out", {-2748.4f, -2887.2f, 12.1f}, true}, {"Clean the benches", {-2802.4f, -2887.2f, 12.1f}, true}};
struct CustodyRun {
    bool ready = false, on = false;       // the part is there; the course of the moment goes on
    bool loose = false, mortal = false;   // the player may die or be taken away without an end of the test; god mode is off
    bool yard = false, quiet = false, out = false;  // in the yard; the first minute there stayed quiet; something took you out of there
    bool key = false;  // the arrest: W is down
    bool ignoring = false, police = false, everyone = false;  // the arrest: the player's own "ignore you" rows are off meanwhile
    bool never = false, ignore = false;
    bool bailAsked = false;  // "yes" was answered to the bail: what it took goes back, however the run ends
    Vector3 home{}, died{};
    float heading = 0.f;
    uint32_t weapon = 0;
    int64_t money = 0, after = 0, last = 0;
    int stars = 0, fighting = 0, before = 0, price = 0, clock = -1;  // clock: what was left when you turned up there
    float nearest = -1.f;
    double starAt = -1.0, fightAt = -1.0, deadFor = -1.0, run = -1.0, longest = 0.0;  // run: since when somebody fights you without a break
    ULONGLONG next = 0, look = 0, mark = 0;
    double seen[4] = {-1.0, -1.0, -1.0, -1.0};  // the arrest: when each of the game's four answers came
} g_custody;
struct CustodySaid { std::string what, value; int verdict = -1; bool arrest = false; };
std::vector<CustodySaid> g_custodyTable;  // what is meant to be tested, in this order; verdict -1: not reached

// The bail is the test's expense, not yours. estate_probe.inc gives it back, by the rules of menu/estate_core.h (never more than the
// price, the account asked once) and with the bookings of the mods; estateTick() does it, also when no run is on any more.
bool bailKeep(int64_t price);           // before "yes": the wallet and the account as they are now, written down (release_owes.inc); false: not written
void bailBack(int64_t most, ULONGLONG afterMs);  // from now on they go back to that, with at most MOST dollars; the first look after AFTERMS
int bailBackState(std::string* says);   // 0 on its way, 1 as before, -1 not all of it, 2 nothing was asked for; SAYS: in words
bool arrestKeep(), arrestKept();        // the same for what the game's own arrest takes ($15,000)
void arrestBack(ULONGLONG afterMs);
int arrestBackState(std::string* says);
bool moneyBackRuns();                   // the bail or the price of a home of an earlier run is still on its way back
bool custodyLoose() { return g_custody.loose; }
void custodySay(int verdict, const std::string& what, const std::string& value) {
    result(verdict, "Prison: " + what, value);
    for (CustodySaid& s : g_custodyTable) if (s.what == what && s.verdict < 0) { s.verdict = verdict, s.value = value; return; }
}
void custodyRest(bool arrest, const char* why) {
    for (size_t i = 0; i < g_custodyTable.size(); ++i) if (g_custodyTable[i].arrest == arrest && g_custodyTable[i].verdict < 0) custodySay(SKIP, std::string(g_custodyTable[i].what), why);
}
void custodySummary() {  // the last lines of the test, to be copied
    if (g_custodyTable.empty()) return;
    line("prison summary: what | result | value");
    for (const CustodySaid& s : g_custodyTable) line("prison summary: " + s.what + " | " + (s.verdict < 0 ? "SKIP" : kVerdict[s.verdict]) + " | " + (s.verdict < 0 ? "not reached, the test ended before" : s.value));
    g_custodyTable.clear();
}
int64_t moneyNow() {
    return vinco::ledger::cash() + vinco::ledger::accountAndSavings();
}
uint32_t handNow() {
    alignas(16) uint64_t cell[2] = {};
    WEAPON::GET_CURRENT_PED_WEAPON(me(), reinterpret_cast<Any>(cell), 0, FALSE);
    const uint32_t hand = static_cast<uint32_t>(cell[0]);
    return hand == 0xA2719263u || !hand ? 0x5595784Fu : hand;  // the empty hand has one name here
}
float custodyOff(const float (&p)[3]) {
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    return std::hypot(at.x - p[0], at.y - p[1]);
}
std::string custodyAt() {
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    return fmt("%.1f %.1f %.1f", at.x, at.y, at.z);
}
int custodyLeft() {  // seconds, from the part's own row "1:32 left, police station"; -1: no sentence. Read five times a second at most
    static ULONGLONG at = 0;
    static int left = -1;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 200) return left;
    at = now;
    int m = 0, s = 0;
    return left = sscanf_s(modSays("Prison", "Sentence").c_str(), "%d:%d left", &m, &s) == 2 ? m * 60 + s : -1;
}
// There, and the way is over: the time stands still until the part lets go of you, and until then it may put you down once more.
bool custodyThere(const float (&p)[3], ULONGLONG t) {
    CustodyRun& c = g_custody;
    const int left = custodyLeft();
    if (t == 0 || custodyOff(p) > 5.f || left < 0) return c.clock = -1, false;
    if (c.clock < 0) c.clock = left;
    return left < c.clock;
}
void custodySend(const std::string& what) { g_lua.event("custody_test", "{\"act\":" + what + "}"); }
void custodyPress(const char* label) {
    const ModRow r = modRow("Prison", label);
    if (r.it) g_lua.select(g_lua.generation(), r.mod, r.page, r.item);
}
void custodyFresh() { CustodyRun& c = g_custody; c.stars = c.fighting = 0, c.nearest = -1.f, c.starAt = c.fightAt = c.run = -1.0, c.longest = 0.0, c.next = c.look = 0; }
void custodyLook(const char* where, ULONGLONG t) {  // the stars every time, the people twice a second, a line every five
    CustodyRun& c = g_custody;
    const Ped p = me();
    const double s = static_cast<double>(t) / 1000.0;
    const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    if (stars && c.starAt < 0.0) c.starAt = s;
    c.stars = std::max(c.stars, stars);
    if (t < c.look) return;
    c.look = t + 500;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    int cops = 0, fighting = 0;
    float near_ = -1.f;
    const auto people = peopleNearby(60.f, 48, 8);
    for (const Ped& q : people) {
        if (!policePed(q)) continue;
        ++cops;
        if (!PED::IS_PED_IN_COMBAT(q, p)) continue;
        ++fighting;
        const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(q, FALSE), at);
        if (near_ < 0.f || d < near_) near_ = d;
    }
    if (fighting && c.fightAt < 0.0) c.fightAt = s;
    c.fighting = std::max(c.fighting, fighting);
    if (!fighting) c.run = -1.0;
    else if (c.run < 0.0) c.run = s;
    if (fighting) c.longest = std::max(c.longest, s - c.run);
    if (near_ >= 0.f && (c.nearest < 0.f || near_ < c.nearest)) c.nearest = near_;
    if (t < c.next) return;
    c.next = t + 5000;
    line(std::string("custody: ") + where + fmt(": %.0f s: %.1f %.1f %.1f, %d stars, %d people, %d police, %d fight you (nearest %.0f m), Never wanted %d, Police ignore you %d, in the hand %08X, ", s, at.x, at.y, at.z, stars,
         static_cast<int>(people.size()), cops, fighting, near_, g_wish.law.noStars, g_wish.law.blindPolice, handNow()) + modSays("Prison", "Sentence"));
}
std::string custodySeen() {
    const CustodyRun& c = g_custody;
    return (c.starAt < 0.0 ? std::string("no stars") : fmt("%d stars at most, the first after %.1f s", c.stars, c.starAt)) +
           (c.fightAt < 0.0 ? std::string(", nobody fought you") : fmt(", %d fought you, the first after %.1f s, the nearest at %.0f m, the longest for %.1f s", c.fighting, c.fightAt, c.nearest, c.longest));
}
LentGuard g_custodyGuard;
void custodyMortal(bool on) {  // god mode off for a death by the menu's own way, and everything back as it was
    CustodyRun& c = g_custody;
    if (on == c.mortal) return;
    c.mortal = on;
    if (on) g_custodyGuard.expose();
    else g_custodyGuard.giveBack();
}
Vector3 along(const Vector3& from, float h, float ahead_, float right, float up);  // release_topics.inc
void topicCam(const Vector3& eye, Vector3 look, float fov);
void topicCamOff();
// A picture through a camera of its own: the game's camera keeps the direction it had, and that was a dark wall or a door.
// What Prison asks: a window of its own since the questions of the mods became windows, a panel where that cannot come. On 2026-12-28 the window stood
// there for 38 s and the tests, which knew only the panel, saw no question. "": it asks nothing.
std::string custodyAsks() {
    if (vhscreens::g_screens.phase() == vhscreen::Screens::UP && vhscreens::g_screens.key().find(":prison.window") != std::string::npos) return "a window of Prison";
    const vhnote::Ask* q = vhpanels::g_notes.current();
    return q && q->kind == vhnote::DECIDE ? q->name + ", " + q->text : std::string();
}
void custodyShot(const char* name, std::function<bool()> when, std::function<void()> aim) {
    add("custody: the camera", 4000, [when, aim](ULONGLONG t) {
        if (!when()) return true;
        if (t == 0) aim();
        return t >= 2500;  // the picture gets used to the light
    });
    shot(name, when);
    once("custody: the camera goes", topicCamOff);
}
void custodyDesk() {  // from behind you to the desk, where the lamps are; to the south there is only the bright door
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    topicCam(along(p, 0.25f, -2.4f, 0.9f, 0.75f), along(p, 0.25f, 2.f, 0.3f, 0.35f), 55.f);
}
void custodyOpen() {  // over the open side of the yard
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    topicCam(along(p, -1.22f, -2.6f, 0.9f, 0.75f), along(p, -1.22f, 4.f, 0.f, 0.3f), 55.f);
}
void custodyEnd() {  // the part itself ends with lifeEnd (newestEnd), and that takes the player home
    topicCamOff();
    custodyMortal(false);
    if (g_custody.ignoring) g_wish.law.blindPolice = g_custody.police, g_wish.law.blindPeople = g_custody.everyone;  // the slow tick sets them again
    if (g_custody.ignoring && vhtour::g_watch.on && !g_watch) vhtour::setWatch(false);  // the arrest switched the watch on for itself
    if (g_custody.bailAsked) bailBack(std::clamp<int64_t>(g_custody.price, 0, 5000), 8000);  // stopped after the "yes": the game books a moment later
    if (g_custody.key) sendKey('W', false);
    if (arrestKept()) arrestBack(20000);  // stopped in the middle: the game takes its money some seconds after the cuffs
    g_custody = CustodyRun{};
}

// ---- the steps every course has
void custodyNote() {  // what it has to give back; and nothing of the course before may still run
    add("custody: ready for the next course", 25000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        c.on = false;
        if (!c.ready) return true;
        if (custodyLeft() >= 0 && t < 24000) {
            if (t == 0 || t > 11000 * static_cast<ULONGLONG>(g_phase)) ++g_phase, custodyPress("Stop it: back to where I was");
            return false;
        }
        if (PLAYER::GET_PLAYER_WANTED_LEVEL(me()) > 0) dropStars();  // with stars the part does not begin
        if (t < 1500) return false;
        c.on = custodyLeft() < 0;
        c.home = ENTITY::GET_ENTITY_COORDS(me(), FALSE), c.heading = ENTITY::GET_ENTITY_HEADING(me()), c.weapon = handNow(), c.money = moneyNow(), c.never = g_wish.law.noStars, c.ignore = g_wish.law.blindPolice;
        return true;
    });
}
void custodyInto(const char* say, const char* event, bool room = false) {
    add(say, 32000, [event, room](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        if (t == 0) custodyFresh(), c.mark = 0, custodySend(event);
        if (t < 3000 || ((custodyOff(kStation) > 5.f || custodyLeft() < 0) && t < 19000)) return false;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const uint32_t key = static_cast<uint32_t>(INTERIOR::GET_ROOM_KEY_FROM_ENTITY(me()));
        if (!c.mark) c.mark = t;  // there; the game may know the room some seconds later (2026-12-22: not yet after 1.5 s in three of five)
        if (room && key != 0x0159AFEFu && t < c.mark + 10000 && custodyLeft() >= 0) return false;
        const bool in = custodyOff(kStation) <= 5.f && std::fabs(at.z - kStation[2]) < 1.f && !ENTITY::IS_ENTITY_IN_AIR(me()) && custodyLeft() >= 0;
        const std::string value = custodyAt() + fmt(" after %.1f s, interior %d, room %08X (measured before: 0159AFEF), ", static_cast<double>(t) / 1000.0, INTERIOR::GET_INTERIOR_FROM_ENTITY(me()), key) + modSays("Prison", "Sentence");
        if (room) custodySay(in && INTERIOR::GET_INTERIOR_FROM_ENTITY(me()) && key == 0x0159AFEFu ? PASS : FAIL, "station: the right room", value);
        else line(std::string("custody: ") + (in ? "in the station: " : "NOT in the station: ") + value);
        if (!in) c.on = false;  // it did not begin: the notice in the log says why
        return true;
    });
}
void custodyHome(const char* say, const char* what) {
    add(say, 20000, [what](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        const Ped p = me();
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const float off = std::hypot(at.x - c.home.x, at.y - c.home.y);
        if (t < 5000 || (t < 19000 && (off > 3.f || std::fabs(at.z - c.home.z) > 1.5f))) return false;
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
        const uint32_t hand = handNow();
        const int64_t less = c.money - moneyNow();
        const bool good = off <= 3.f && std::fabs(at.z - c.home.z) <= 1.5f && g_wish.law.noStars == c.never && g_wish.law.blindPolice == c.ignore && !stars && hand == c.weapon && !less && !ENTITY::IS_ENTITY_IN_AIR(p);
        custodySay(good ? PASS : FAIL, what, fmt("%.1f m from where you were, height %+.1f m, heading %.2f of %.2f; Never wanted %d of %d, Police ignore you %d of %d, %d stars, in the hand %08X of %08X, money $%lld less", off, at.z - c.home.z,
                   ENTITY::GET_ENTITY_HEADING(p), c.heading, g_wish.law.noStars, c.never, g_wish.law.blindPolice, c.ignore, stars, hand, c.weapon, static_cast<long long>(less)));
        return true;
    });
}
void custodyTask(const Task& k) {
    const auto on = [k] { return g_custody.on && (!k.yard || g_custody.yard); };
    const std::string what = std::string("task: ") + k.name;
    add("custody: " + what, 5000, [k, on](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!on()) return true;
        if (t == 0) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), vec(k.at[0], k.at[1], k.at[2]), FALSE, FALSE, FALSE, 0.f);
        if (t < 1500) return false;
        c.before = custodyLeft(), c.mark = GetTickCount64();
        custodySend("\"job\"");
        return true;
    });
    if (std::string(k.name) == "Mop the floor" || std::string(k.name) == "Work out") shot(k.yard ? "custody-yard-task" : "custody-station-task", on);
    add("custody: " + what + ", until it is done", 20000, [k, on, what](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!on()) return true;
        custodyLook(k.yard ? "yard" : "station", t);
        if (k.yard && custodyOff(kYard) > 200.f) return c.yard = false, custodySay(FAIL, what, "the guards came before it was done: " + custodySeen()), true;
        const double s = static_cast<double>(GetTickCount64() - c.mark) / 1000.0;
        if (s < 14.0) return false;
        const int less = c.before - custodyLeft();
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const float off = std::hypot(at.x - k.at[0], at.y - k.at[1]);
        custodySay(std::fabs(static_cast<double>(less) - s - 20.0) <= 3.0 && off < 3.f ? PASS : FAIL, what, fmt("%d s less after %.1f s (20 for the work, the rest is time), %.1f m from its place, height %+.1f m", less, s, off, at.z - k.at[2]));
        return true;
    });
}
void custodyToYard(const char* say) {
    add(say, 25000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        c.yard = false;
        if (!c.on) return true;
        if (t == 0) custodySend("\"yard\"");
        const bool there_ = custodyThere(kYard, t);
        if (!there_ && (t < 1000 || custodyLeft() >= 0) && t < 24000) return false;
        c.yard = there_;
        custodyFresh();
        line("custody: " + std::string(c.yard ? "in the yard: " : "NOT in the yard: ") + custodyAt() + fmt(", Never wanted %d, Police ignore you %d, ", g_wish.law.noStars, g_wish.law.blindPolice) + modSays("Prison", "Sentence"));
        return true;
    });
}

void addCustody() {
    if (rehearsal()) { once("custody", [] { result(SKIP, "Prison: station and yard", "only in the game"); }); return; }
    g_custodyTable = {};
    for (const char* what : {"station: the right room", "station: quiet for 30 s", "task: Give your statement", "task: Mop the floor", "task: Fill in the forms", "yard: quiet for 60 s", "yard: brought back in time",
                             "yard: a second time", "task: Pick up litter", "task: Work out", "task: Clean the benches", "Stop it: everything back", "bail: answered no", "bail: answered yes", "bail: the money is back", "sentence: served to the end",
                             "switched off inside: everything back", "death: the game's own way", "death: the infirmary", "death: how the infirmary looks", "death: the time in bed counts", "death: no second charge", "death: Stop it afterwards"})
        g_custodyTable.push_back({what, ""});
    once("custody: ready", [] {
        setMenuOpen(false);
        g_custody = CustodyRun{};
        g_wish.law.noStars = false, PLAYER::SET_MAX_WANTED_LEVEL(5), dropStars();  // finish() gives it back; the part has to do it itself
        g_custody.ready = lifeBegin() && modToggle("Better Life", "Prison", true);
        if (!g_custody.ready) line("custody: Better Life or its part Prison is not there");
        if (g_custody.ready && !modToggle("Better Life", "Injuries", true)) line("custody: Injuries is not there, so its hospital bill is not tested");
        g_custody.loose = g_custody.ready;
    });
    wait(4000, "custody: the part starts");
    const auto on = [] { return g_custody.on; };
    const auto yard = [] { return g_custody.on && g_custody.yard; };

    // 1 to 4: a try of nine minutes that goes on when the test says so
    custodyNote();
    custodyInto("custody: to the police station", "\"try\",\"minutes\":9,\"yard\":false", true);
    custodyShot("custody-station", on, custodyDesk);
    add("custody: does the station stay quiet?", 32000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        custodyLook("station", t);
        const bool gone = custodyLeft() < 0 || custodyOff(kStation) > 60.f;
        if (!gone && t < 30000) return false;
        // an officer who turns on you is stopped by the part: that may take a moment, and it is in the value and in the log ("calmed")
        custodySay(!gone && !c.stars && c.longest <= 1.5 ? PASS : FAIL, "station: quiet for 30 s", (gone ? fmt("out of there after %.0f s, ", static_cast<double>(t) / 1000.0) : std::string("30 s, ")) + custodySeen() + fmt(", in the hand %08X", handNow()));
        if (gone) c.on = false;
        return true;
    });
    for (const Task& k : kTasks) if (!k.yard) custodyTask(k);
    custodyToYard("custody: on to the yard");
    wait(1000);
    custodyShot("custody-yard", yard, custodyOpen);
    add("custody: does the yard stay quiet?", 62000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        if (!c.yard) return custodySay(FAIL, "yard: quiet for 60 s", "it never came there: " + modSays("Prison", "Sentence")), true;
        custodyLook("yard", t);
        const bool out = custodyOff(kYard) > 200.f || custodyLeft() < 0;  // the part took you back to the station, or you were arrested
        if (!out && t < 60000) return false;
        c.quiet = !out && !c.stars && c.longest <= 1.5;  // as in the station: a guard who turns on you is stopped by the part
        custodySay(c.quiet ? PASS : FAIL, "yard: quiet for 60 s", (out ? fmt("out of there after about %.0f s, ", static_cast<double>(t) / 1000.0) : std::string("60 s, ")) + custodySeen() + "; the part says: " + modSays("Prison", "The yard last time"));
        if (!out) custodySay(SKIP, "yard: brought back in time", "not needed, nobody came");
        c.yard = !out, c.out = out;
        return true;
    });
    custodyShot("custody-yard-later", yard, custodyOpen);
    add("custody: did the net hold?", 20000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on || !c.out) return true;
        const bool there = custodyOff(kStation) <= 25.f && custodyLeft() >= 0;
        if (t < 3000 || (!there && t < 15000)) return false;
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        custodySay(there && !stars ? PASS : FAIL, "yard: brought back in time", (there ? std::string("back in the station") : custodyLeft() < 0 ? "NOT in time, the sentence is over (an arrest?), at " + custodyAt() : "NOT in the station, at " + custodyAt()) +
                   fmt(", %d stars now, health %d, money $%lld less", stars, ENTITY::GET_ENTITY_HEALTH(me()), static_cast<long long>(c.money - moneyNow())));
        if (custodyLeft() < 0) c.on = false;
        return true;
    });
    add("custody: back to the station", 20000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on || !c.quiet) return true;
        if (t == 0) custodySend("\"station\"");
        return custodyThere(kStation, t);
    });
    wait(3000);
    add("custody: the yard a second time", 1000, [](ULONGLONG) {
        if (!g_custody.quiet) {
            for (const char* what : {"yard: a second time", "task: Pick up litter", "task: Work out", "task: Clean the benches"}) custodySay(SKIP, what, "the yard did not stay quiet the first time, so nobody goes there again");
            g_custody.yard = false;
        }
        return true;
    });
    add("custody: to the yard again", 25000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on || !c.quiet) return true;
        if (t == 0) custodySend("\"yard\"");
        const bool there_ = custodyThere(kYard, t);
        if (!there_ && (t < 1000 || custodyLeft() >= 0) && t < 24000) return false;
        c.yard = there_;
        custodyFresh();
        if (!c.yard) custodySay(FAIL, "yard: a second time", "it never came there: " + modSays("Prison", "Sentence"));
        return true;
    });
    for (const Task& k : kTasks) if (k.yard) custodyTask(k);
    once("custody: the second time in the yard", [] {
        CustodyRun& c = g_custody;
        if (c.on && c.quiet) custodySay(c.yard && !c.stars && c.longest <= 1.5 ? PASS : FAIL, "yard: a second time", (c.yard ? "still there after its three things to do, " : "out of there, ") + custodySeen());
    });
    once("custody: stop it", [] { if (g_custody.on) custodyPress("Stop it: back to where I was"); });
    custodyHome("custody: back", "Stop it: everything back");

    // 5: a real sentence of two minutes, and bail
    custodyNote();
    custodyInto("custody: a sentence, for the bail", "\"sentence\",\"minutes\":2,\"yard\":false");
    add("custody: the question about bail", 3000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        if (t == 0) c.money = moneyNow(), custodySend("\"bail\"");
        return t > 1200;
    });
    custodyShot("custody-bail", on, custodyDesk);
    add("custody: no", 6000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        if (t == 0) custodySend("\"answer\"");
        if (t < 4000) return false;
        const int64_t less = c.money - moneyNow();
        custodySay(!less && custodyLeft() >= 0 ? PASS : FAIL, "bail: answered no", fmt("money $%lld less, ", static_cast<long long>(less)) + modSays("Prison", "Sentence"));
        return true;
    });
    add("custody: yes", 30000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        if (t == 0) {
            c.price = 0, c.money = moneyNow();
            sscanf_s(modSays("Prison", "Bail right now").c_str(), "$%d", &c.price);
            if (moneyBackRuns()) return custodySay(SKIP, "bail: answered yes", "not run: the money of the last run is still on its way back"), true;
            if (!bailKeep(std::clamp<int64_t>(c.price, 0, 5000))) return custodySay(SKIP, "bail: answered yes", fmt("not run: the price of $%d cannot be read or paid, or what the test would owe you could not be written down first", c.price)), true;
            c.bailAsked = true;
            custodySend("\"bail\"");
            g_phase = 0;
        }
        if (t > 1000 && !g_phase) g_phase = 1, custodySend("\"answer\",\"value\":\"bank\"");
        if (t < 4000 || (t < 28000 && (custodyLeft() >= 0 || custodyOff(kGate) > 10.f))) return false;
        const int64_t less = c.money - moneyNow();
        const bool out = custodyLeft() < 0;
        custodySay(c.price > 0 && less == c.price && out && custodyOff(kGate) <= 10.f ? PASS : FAIL, "bail: answered yes",
                   fmt("price $%d, $%lld left the account, %s after %.0f s, %.1f m from the gate", c.price, static_cast<long long>(less), out ? "free" : "NOT free", static_cast<double>(t) / 1000.0, custodyOff(kGate)));
        if (!out) line("custody: the notices in the log say why bail did not work (too little in the account?)");
        return true;
    });
    add("custody: the bail goes back", 75000, [](ULONGLONG t) {  // here and not at the end: the next courses compare your money again
        CustodyRun& c = g_custody;
        if (!c.bailAsked) return true;
        if (t == 0) return bailBack(std::clamp<int64_t>(c.price, 0, 5000), 4500), false;
        std::string says;
        const int state = bailBackState(&says);
        if (!state) return false;
        c.bailAsked = false;
        custodySay(state == 2 ? SKIP : state > 0 ? PASS : FAIL, "bail: the money is back", state == 2 ? std::string("not run: nothing was asked for") : says);
        return true;
    });

    // 6: one minute, served
    custodyNote();
    custodyInto("custody: a sentence of one minute", "\"sentence\",\"minutes\":1,\"yard\":false");
    add("custody: serving it", 80000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        custodyLook("station", t);
        if (t < 78000 && (t < 5000 || custodyLeft() >= 0)) return false;
        const Ped p = me();
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
        const bool good = custodyLeft() < 0 && custodyOff(kGate) <= 10.f && std::fabs(at.z - kGate[2]) < 2.5f && !stars && !ENTITY::IS_ENTITY_IN_AIR(p) && t > 45000 && t < 75000;
        custodySay(good ? PASS : FAIL, "sentence: served to the end", fmt("%s after %.0f s of 60, %.1f m from the gate, height %+.1f m, %s, %d stars, money $%lld less", custodyLeft() < 0 ? "free" : "NOT free", static_cast<double>(t) / 1000.0, custodyOff(kGate),
                   at.z - kGate[2], ENTITY::IS_ENTITY_IN_AIR(p) ? "in the air" : "on the ground", stars, static_cast<long long>(c.money - moneyNow())) + (custodyLeft() < 0 && t < 45000 ? ", TOO EARLY: the line \"prison: over:\" says why; " + custodySeen() : std::string()));
        return true;
    });
    wait(3000);  // out of a dark room into the sun
    shot("custody-gate", on);

    // 7: the way out of an error: the part goes off in the middle, without a moment to wait; in the yard if that was quiet
    custodyNote();
    custodyInto("custody: a try, to be cut short", "\"try\",\"minutes\":3,\"yard\":false");
    once("custody: where it is cut short", [] { if (!g_custody.quiet) line("custody: in the station, the yard was not quiet"); });
    add("custody: to the yard once more", 25000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on || !c.quiet) return true;
        if (t == 0) custodySend("\"yard\"");
        return t > 5000 && (custodyOff(kYard) <= 5.f || custodyLeft() < 0);
    });
    once("custody: the part goes off", [] {
        if (!g_custody.on) return;
        line(fmt("custody: switched off at %s, Never wanted %d, Police ignore you %d", custodyAt().c_str(), g_wish.law.noStars, g_wish.law.blindPolice));
        modToggle("Better Life", "Prison", false);
    });
    custodyHome("custody: back at once", "switched off inside: everything back");
    once("custody: the part goes on again", [] { if (g_custody.ready) g_custody.ready = modToggle("Better Life", "Prison", true); });
    wait(4000, "custody: the part starts");

    // 8: death in custody
    custodyNote();
    custodyInto("custody: a try, for the death", "\"try\",\"minutes\":5,\"yard\":false");
    wait(4000, "custody: a moment in the station");
    add("custody: death in the station", 150000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        const Ped p = me();
        const double s = static_cast<double>(t) / 1000.0;
        if (t == 0) {
            c.before = custodyLeft(), c.money = moneyNow(), c.deadFor = -1.0, c.died = ENTITY::GET_ENTITY_COORDS(p, FALSE);
            custodyMortal(true);
            forceMissionFail();  // the menu's own way: god mode and the damage locks off, health 0
            return false;
        }
        const bool dead = ENTITY::IS_ENTITY_DEAD(p) != FALSE;
        if (!g_phase) {
            if (dead) g_phase = 1, line(fmt("custody: dead after %.1f s", s));
            else if (t > 8000) return custodyMortal(false), custodySay(FAIL, "death: the game's own way", "health 0 did not kill the player, no death to test"), c.on = false, true;
            return false;
        }
        const bool dark = CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT() || DLC::GET_IS_LOADING_SCREEN_ACTIVE();
        if (g_phase == 1) {
            if ((dead || dark) && t < 145000) return false;
            custodyMortal(false);
            c.deadFor = s, c.after = c.last = moneyNow();
            custodySay(!dead && !dark ? PASS : FAIL, "death: the game's own way", fmt("alive and light after %.1f s at %s, %.0f m away, health %d, the game took $%lld", s, custodyAt().c_str(), distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), c.died),
                       ENTITY::GET_ENTITY_HEALTH(p), static_cast<long long>(c.money - c.after)));
            if (dead || dark) c.on = false;
            return true;
        }
        return true;
    });
    add("custody: to the infirmary", 60000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        if (const int64_t now = moneyNow(); now != c.last) {
            line(fmt("custody: $%lld less, %.1f s after you were back", static_cast<long long>(c.last - now), static_cast<double>(t) / 1000.0));
            c.last = now;
            if (t < 3000) c.after = now;  // still the game's own charge: the mods' bill comes four seconds after waking up
        }
        // There is not the end of the way: the time runs again once the room is furnished and it is light (4 s later on 2026-12-22).
        const Ped p = me();
        if (!g_phase && t >= 3000 && custodyOff(kSickbay) <= 5.f && custodyLeft() > 0) g_phase = 1, c.price = custodyLeft();
        else if (g_phase == 1 && custodyLeft() < c.price) g_phase = 2, c.look = t, c.price = custodyLeft(), c.mark = GetTickCount64();
        if (t < 58000 && (g_phase < 2 || (!INTERIOR::GET_INTERIOR_FROM_ENTITY(p) && t < c.look + 10000))) return false;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const int left = custodyLeft(), health = ENTITY::GET_ENTITY_HEALTH(p), most = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
        const bool in = g_phase == 2 && custodyOff(kSickbay) <= 5.f && std::fabs(at.z - kSickbay[2]) < 0.5f && left > 0;  // on the floor, not on something
        custodySay(in && health >= most && INTERIOR::GET_INTERIOR_FROM_ENTITY(p) ? PASS : FAIL, "death: the infirmary", custodyAt() + fmt(" after %.1f s, interior %d, health %d of %d, %d s left (%d before the death), %d stars", static_cast<double>(t) / 1000.0,
                   INTERIOR::GET_INTERIOR_FROM_ENTITY(p), health, most, left, c.before, PLAYER::GET_PLAYER_WANTED_LEVEL(p)));
        if (!in) c.on = false;
        return true;
    });
    wait(1500);
    custodyShot("custody-infirmary", on, [] { topicCam(vec(-2484.f, -3414.6f, 10.7f), vec(-2486.2f, -3410.6f, 9.7f), 58.f); });  // bed, screen, trolley, monitor, medic and you
    add("custody: the time in bed", 45000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        if (!c.on) return true;
        if (t == 0) custodySay(LOOK, "death: how the infirmary looks", "picture custody-infirmary: bed, screen, trolley, monitor, one medic? The line \"prison: the infirmary:\" counts them");
        if (t < 44000 && (custodyOff(kStation) > 5.f || custodyLeft() < 0)) return false;
        const double s = static_cast<double>(GetTickCount64() - c.mark) / 1000.0;
        const int left = custodyLeft(), less = c.price - left;
        custodySay(custodyOff(kStation) <= 5.f && left > 0 && less >= 15 && less <= 25 ? PASS : FAIL, "death: the time in bed counts", fmt("%s %.1f s later, %d s less, %d s left", custodyOff(kStation) <= 5.f ? "in the station" : "NOT in the station", s, less, left));
        return true;
    });
    wait(3000);
    once("custody: what the death cost", [] {
        CustodyRun& c = g_custody;
        if (!c.on) return;
        const int64_t now = moneyNow();
        custodySay(now == c.after ? PASS : FAIL, "death: no second charge", fmt("the game took $%lld, afterwards $%lld more; Injuries: ", static_cast<long long>(c.money - c.after), static_cast<long long>(c.after - now)) + modSays("Injuries", "Bills"));
        c.money = now;
        custodyPress("Stop it: back to where I was");
    });
    custodyHome("custody: back after the death", "death: Stop it afterwards");
    once("custody: done", [] {
        custodyRest(false, g_custody.ready ? "not reached, its course ended before (see the lines above)" : "Better Life or its part Prison is not there");
        if (g_life.set) lifeEnd();
        custodyEnd();
    });
}

// ---------------------------------------------------------------------------------------------------- one real arrest
// In the police station, unarmed, hands up, one star. The player can't be hurt meanwhile, and that does not keep an arrest away.
// It costs what an arrest costs, and the game saves by itself afterwards.
void addCustodyArrest() {
    if (rehearsal()) { once("arrest", [] { result(SKIP, "Prison: one real arrest", "only in the game"); }); return; }
    for (const char* what : {"arrest: seen", "arrest: which answer of the game", "arrest: what it costs", "arrest: the question", "arrest: yes, the station", "arrest: Stop it afterwards"}) g_custodyTable.push_back({what, "", -1, true});
    once("arrest: ready", [] {
        setMenuOpen(false);
        g_custody = CustodyRun{};
        g_wish.law.noStars = false, PLAYER::SET_MAX_WANTED_LEVEL(5), dropStars();
        g_custody.ignoring = true, g_custody.police = g_wish.law.blindPolice, g_custody.everyone = g_wish.law.blindPeople;
        if (g_wish.law.blindPolice) g_wish.law.blindPolice = false, setIgnore(kIgnorePolice, me(), false);
        if (g_wish.law.blindPeople) g_wish.law.blindPeople = false, setIgnore(kIgnoreEveryone, me(), false);
        g_custody.ready = lifeBegin() && modToggle("Better Life", "Prison", true);
        g_custody.loose = true;
        if (!g_custody.ready) line("arrest: Better Life or its part Prison is not there, so there will be no question");
    });
    add("arrest: to the officers", 20000, [](ULONGLONG t) {
        const Vector3 at = vec(kStation[0], kStation[1], kStation[2]);
        holdAt(at);
        if (t < 4000 || (t < 18000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        if (g_custody.ready) modToggle("Prison", "Ask after an arrest", true);
        modToggle("Police Supremacy", "Stand still to give up", false);  // else, with that part on, you gave up after five seconds and the game never arrested you
        return true;
    });
    wait(3000, "arrest: a quiet moment first");
    add("arrest: stars, hands up, wait", 240000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        const Ped p = me();
        const double s = static_cast<double>(t) / 1000.0;
        if (t == 0) {
            if (moneyBackRuns() || !arrestKeep()) return custodySay(SKIP, "arrest: seen", "not run: what the game's arrest costs could not be written down first"), c.ready = false, true;
            c.money = moneyNow(), c.died = ENTITY::GET_ENTITY_COORDS(p, FALSE), c.look = 0, c.starAt = -1.0;
            vhtour::setWatch(true);
            WEAPON::SET_CURRENT_PED_WEAPON(p, 0x5595784Fu, TRUE, 0, FALSE, FALSE, 0);
            giveStars(1);
        }
        const bool answers[4] = {PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) != FALSE, PLAYER::IS_PLAYER_BEING_ARRESTED_C7F3() != FALSE, vh::invoke<int>(0xBA0129776F5F60C5ull, p) != 0, TASK::IS_PED_CUFFED(p) != FALSE};
        for (int i = 0; i < 4; ++i) if (answers[i] && c.seen[i] < 0.0) c.seen[i] = s;
        const bool dark = CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT();
        const bool any = answers[0] || answers[1] || answers[2] || answers[3];
        if (vhtour::g_watch.began && c.starAt < 0.0) c.starAt = s;           // the scene begins
        if (c.starAt < 0.0) {
            if (t > 150000) {
                vhtour::setWatch(false);
                dropStars();
                TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
                custodySay(FAIL, "arrest: seen", fmt("no arrest in 150 s, wanted level %d", PLAYER::GET_PLAYER_WANTED_LEVEL(p)));
                c.ready = false;
                return true;
            }
            if (t >= c.look) {
                c.look = t + 8000;
                const int want = t > 70000 ? 2 : 1;
                if (PLAYER::GET_PLAYER_WANTED_LEVEL(p) < want) giveStars(want);
                vhpeds::handsUp(p, 9000);
            }
            return false;
        }
        if (dark) c.deadFor = c.deadFor < 0.0 ? s : c.deadFor, c.look = t;
        if (any) c.look = t;
        if (s - c.starAt < 90.0 && (c.deadFor < 0.0 || t < c.look + 3000)) return false;  // the scene, the dark, and three light seconds
        const float away = distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), c.died);
        custodySay(c.deadFor >= 0.0 && away > 50.f ? PASS : FAIL, "arrest: seen", fmt("begins after %.1f s, dark %.1f s later, set down at %s, %.0f m away, %d stars", c.starAt, c.deadFor < 0.0 ? -1.0 : c.deadFor - c.starAt, custodyAt().c_str(), away, PLAYER::GET_PLAYER_WANTED_LEVEL(p)));
        static const char* const kName[] = {"IS_PLAYER_BEING_ARRESTED", "IS_PLAYER_BEING_ARRESTED_C7F3", "IS_PED_BEING_ARRESTED", "IS_PED_CUFFED"};
        std::string told;
        for (int i = 0; i < 4; ++i) told += std::string(i ? ", " : "") + kName[i] + (c.seen[i] < 0.0 ? " never" : fmt(" at %.1f s", c.seen[i]));
        custodySay(c.seen[0] >= 0.0 || c.seen[1] >= 0.0 || c.seen[2] >= 0.0 || c.seen[3] >= 0.0 ? PASS : FAIL, "arrest: which answer of the game", told);
        return true;
    });
    add("arrest: the question", 90000, [](ULONGLONG t) {  // twelve quiet seconds after the arrest, and the game's camera has to go first
        CustodyRun& c = g_custody;
        if (!c.ready) return true;
        // The game films you until you move. That nothing is asked meanwhile is looked at for 25 s; then one way after the other is tried.
        static bool filmed = false;
        static const char* tried = "nothing";
        if (t == 0) filmed = !CAM::IS_GAMEPLAY_CAM_RENDERING(), tried = "nothing";
        if (filmed && CAM::IS_GAMEPLAY_CAM_RENDERING()) filmed = false, line(fmt("arrest: the game's camera is gone %.1f s after the way out, last tried: ", static_cast<double>(t) / 1000.0 + 3.0) + tried);
        if (filmed && t > 25000 && t < 32000) tried = "a look by the game's own control", PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_LOOK_LR"), (t / 250) % 2 ? 0.4f : -0.4f);
        if (const bool down = filmed && t > 32000 && t % 3000 < 400 && gameInFront(); down != c.key) c.key = down, sendKey('W', down), tried = "a step (W)";
        const std::string asks = custodyAsks();
        const bool asked = !asks.empty();
        if (!asked && t < 88000) return false;
        custodySay(asked ? PASS : FAIL, "arrest: the question", asked ? fmt("asked %.0f s after the way out: ", static_cast<double>(t) / 1000.0 + 3.0) + asks : "no question in a minute and a half; the line \"prison: the arrest is over\" says why");
        c.on = asked;
        c.after = moneyNow();
        custodySay(LOOK, "arrest: what it costs", fmt("wallet and account together $%lld less", static_cast<long long>(c.money - c.after)));
        c.home = ENTITY::GET_ENTITY_COORDS(me(), FALSE), c.heading = ENTITY::GET_ENTITY_HEADING(me()), c.weapon = handNow(), c.money = c.after, c.never = g_wish.law.noStars, c.ignore = g_wish.law.blindPolice;
        return true;
    });
    const auto on = [] { return g_custody.on; };
    shot("custody-question", on);
    add("arrest: yes", 62000, [](ULONGLONG t) {
        CustodyRun& c = g_custody;
        static ULONGLONG next = 0;
        static int talked = 0;
        if (!c.on) return true;
        if (t == 0) custodySend("\"answer\",\"value\":\"go\""), next = 5000, talked = 0;
        // First the officer upstairs writes you down, three questions; the time begins when they are answered (2026-12-28: nobody did, "3:00 left").
        if (t >= next && vhscreens::g_screens.phase() == vhscreen::Screens::UP && vhscreens::g_screens.key().find(":prison.window") != std::string::npos)
            next = t + 2500, ++talked, line(fmt("arrest: the officer asks, answer %d with Enter: %s", talked, vhscreens::onKey(VK_RETURN, false) ? "taken" : "NOT taken"));
        if (t < 3000 || (t < 60000 && (custodyOff(kStation) > 5.f || custodyLeft() < 0))) return false;
        const bool in = custodyOff(kStation) <= 5.f && custodyLeft() >= 0;
        custodySay(in ? PASS : FAIL, "arrest: yes, the station", custodyAt() + fmt(" after %.1f s, ", static_cast<double>(t) / 1000.0) + modSays("Prison", "Sentence"));
        c.on = in;
        return true;
    });
    wait(1000);
    shot("custody-after-arrest", on);
    once("arrest: stop it", [] { if (g_custody.on) custodyPress("Stop it: back to where I was"); });
    custodyHome("arrest: back", "arrest: Stop it afterwards");
    add("arrest: the money goes back", 130000, [](ULONGLONG t) {  // its own minute stands still while you are not playing
        // On 2026-12-28 09:47 an officer who was still there arrested you again two seconds after the money was back: another $15,050.
        if (PLAYER::GET_PLAYER_WANTED_LEVEL(me()) > 0) dropStars();
        if (t == 0) {
            if (!arrestKept()) return true;
            return arrestBack(0), g_phase = 1, false;
        }
        std::string says;
        const int state = arrestBackState(&says);
        if (!state) return false;
        result(state > 0 ? PASS : FAIL, "Prison: arrest: the money the game took is back", says);
        return true;
    });
    once("arrest: done", [] {
        custodyRest(true, "not reached, see the lines above");
        vhtour::setWatch(false);
        dropStars();
        if (g_life.set) lifeEnd();
        custodyEnd();
    });
}
}  // namespace vhrt
