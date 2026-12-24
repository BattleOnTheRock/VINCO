// Release test, part "peds" (2026-12-22): one person of the street is told to raise their hands, cower, fight and run, each in every way
// that is possible by what was read in the game's file (ped_tasks_core.h). After each: the number the game gives the task, whether they
// fight or run, how fast and how far, how high the hands are beside the head, and a picture. One run of about four minutes tells which way
// works. "today" is how the menu and the mods did it until 2026-12-22. The rest of the menu is not needed for it and nothing stays behind.
// The word "hands" runs the raised hands alone (hands_probe.inc), about a minute and a half. peds.tsv has every way in one line.
// Part of the release test, which stays for good. Included by release_test.inc after custody_probe.inc.
namespace vhrt {
constexpr Hash kBoneHead = 0x34C53E77u, kBoneLeft = 0xA49BBD43u, kBoneRight = 0xB35ABA83u;  // skel_head, skel_l_hand, skel_r_hand
struct PedsRun {
    bool on = false, never = false;
    Ped who{};
    Hash weapon = 0;              // yours, back in your hands afterwards
    int bones = -1;               // which native tells where a hand is: 0 by its tag, 1 by its number, -1 neither
    ULONGLONG next = 0;
    int before = 7, status = 7;   // of the task: 0 waits, 1 runs, 7 none; status: the best one seen
    bool fights = false, runs = false, ragdoll = false;
    float fastest = 0.f, from = 0.f, left = -9.f, right = -9.f;  // the hands above the head, the highest seen
    float leftNow = -9.f, rightNow = -9.f;                       // and the last seen
    int looks = 0, up = 0;        // how often they were looked at, and how often both hands were up
    int game = 0, script = 0, held = 0;  // the value "HandsUp" from the side of the game and of the scripts, held at gunpoint: 1 now, 2 at some time
    std::vector<uint32_t> values; // set by hands_probe.inc for this way alone
    int asked = 0;                // names of kBodyStates
    ULONGLONG askNext = 0, zero = 0;  // zero: when this way began, later than its step when the map was open
    bool placed = false;
    int openCount = 0;            // how often the map or a menu of the game lay over it
    Vector3 start{};
    std::string table, works;
} g_peds;

bool pedsOn() { return g_peds.on && alivePed(g_peds.who); }
Vector3 pedsBone(int way, Hash bone) {
    const Ped& p = g_peds.who;
    if (way == 0) return PED::GET_PED_BONE_COORDS(p, static_cast<int>(bone), vec(0.f, 0.f, 0.f));
    const int i = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(bone));
    return i < 0 ? Vector3{} : ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, i);
}
bool pedsHands(int way, float& left, float& right, float& head) {  // metres above the head; false: these are no hands
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(g_peds.who, FALSE), h = pedsBone(way, kBoneHead), l = pedsBone(way, kBoneLeft), r = pedsBone(way, kBoneRight);
    left = l.z - h.z, right = r.z - h.z, head = h.z - at.z;
    return distanceBetween(h, at) < 2.f && distanceBetween(l, at) < 2.f && distanceBetween(r, at) < 2.f && distanceBetween(l, r) > 0.05f && distanceBetween(h, l) > 0.05f;
}
int pedsStatus(int number) { return TASK::GET_SCRIPT_TASK_STATUS(g_peds.who, static_cast<Hash>(number), TRUE); }
float pedsView() { return ENTITY::GET_ENTITY_HEADING(me()) + CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING(); }  // where the camera looks: a blow turns you, not the picture
Vector3 pedsSpot(float right, float ahead) {
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const float c = pedsView();
    return vec(at.x + std::cos(c) * right - std::sin(c) * ahead, at.y + std::sin(c) * right + std::cos(c) * ahead, at.z);
}
void pedsPlace() {  // before the camera, looking at you, with nothing left of the way before
    const Ped& p = g_peds.who;
    if (!alivePed(p)) return;
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);
    vhpeds::g_raised.drop(p, vhpeds::handsBack);
    for (const uint32_t v : g_peds.values) vhpeds::setValue(p, v, false);
    g_peds.values.clear();
    for (const int a : {7, 23, 43}) PED::SET_PED_COMBAT_ATTRIBUTES(p, a, FALSE);
    PED::SET_PED_FLEE_ATTRIBUTES(p, 2, FALSE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    PED::SET_PED_KEEP_TASK(p, TRUE);
    ENTITY::SET_ENTITY_COORDS(p, pedsSpot(0.9f, 3.f), FALSE, FALSE, FALSE, FALSE, -1.f);
    ENTITY::SET_ENTITY_HEADING(p, pedsView() + kHalfTurn);
}
bool pedsUp(float left, float right) { return left > -0.42f && right > -0.42f; }  // both hands at the shoulders or higher (seen: 0.33 and 0.23 m below the head); hanging they are 0.66 m below it
void pedsLook(int number, bool hands) {  // while a way runs
    PedsRun& r = g_peds;
    const ULONGLONG now = clockNow();
    if (now < r.next) return;
    r.next = now + 100;
    const int s = pedsStatus(number);
    if (s != 7 && (r.status == 7 || s == 1)) r.status = s;
    r.fights |= PED::IS_PED_IN_COMBAT(r.who, me()) != FALSE;
    r.runs |= PED::IS_PED_FLEEING(r.who) != FALSE;
    r.ragdoll |= PED::IS_PED_RAGDOLL(r.who) != FALSE;
    r.fastest = std::max(r.fastest, ENTITY::GET_ENTITY_SPEED(r.who));
    float left = 0.f, right = 0.f, head = 0.f;
    if (r.bones >= 0 && pedsHands(r.bones, left, right, head)) {
        r.left = std::max(r.left, left), r.right = std::max(r.right, right), r.leftNow = left, r.rightNow = right;
        ++r.looks, r.up += pedsUp(left, right) ? 1 : 0;
    }
    if (!hands) return;
    const auto keep = [](int& v, bool on) { v = on ? 1 : v ? 2 : 0; };
    keep(r.game, PED::_GET_PED_BLACKBOARD_BOOL(r.who, static_cast<int>(vhpeds::kHandsValue)) != FALSE);
    keep(r.script, PED::GET_PED_BLACKBOARD_SCRIPT_BOOL(r.who, static_cast<int>(vhpeds::kHandsValue)) != FALSE);
    keep(r.held, PED::_IS_PED_INTIMIDATED(r.who) != FALSE);
}
bool pedsRaised() { return g_peds.up > 0 && g_peds.up * 3 >= g_peds.looks; }  // and they stay there: a third of the time, the raising itself takes a moment
enum PedsWant { W_HANDS, W_COWER, W_FIGHT, W_RUN };
// One way: they are put before you, 0.8 s later ACT tells them, MS later it is written down. EACH runs every tick meanwhile. OURS: the
// menu does it this way now, so it has to work; the others are only compared. With the map or a menu of the game over it nothing counts:
// the way begins again when it is closed.
void addPedsWay(const std::string& name, PedsWant want, int number, std::function<void()> act, bool ours = false, std::function<void()> each = nullptr, ULONGLONG most = 0) {
    const ULONGLONG ms = most ? most : want == W_RUN ? 4500 : 3000;
    add("peds: " + name, ms + 15000, [=](ULONGLONG t) {
        PedsRun& r = g_peds;
        if (!pedsOn()) return true;
        if (t == 0) r.zero = 0, r.placed = false, r.openCount = 0;
        if (const char* const over = vhgs::screen()) {
            if (r.placed || !r.openCount) ++r.openCount;
            r.placed = false, g_phase = 0, r.zero = t;
            if (t < 10000) return false;
            r.table += name + "\tnot measured\n";
            return result(SKIP, "People: " + name, std::string("not measured, the game shows this over the world: ") + over), true;
        }
        if (!r.placed) return r.placed = true, r.zero = t, pedsPlace(), false;
        if (g_phase == 0) {
            if (t - r.zero < 800) return false;
            g_phase = static_cast<int>(t);
            r.before = pedsStatus(number), r.status = 7;
            r.fights = r.runs = r.ragdoll = false;
            r.fastest = 0.f, r.left = r.right = r.leftNow = r.rightNow = -9.f, r.next = 0;
            r.looks = r.up = r.game = r.script = r.held = 0;
            r.start = ENTITY::GET_ENTITY_COORDS(r.who, FALSE);
            act();
            return false;
        }
        if (each) each();
        pedsLook(number, want == W_HANDS);
        if (t < static_cast<ULONGLONG>(g_phase) + ms) return false;
        const float gap = distanceBetween(ENTITY::GET_ENTITY_COORDS(r.who, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE)), gone = distanceBetween(ENTITY::GET_ENTITY_COORDS(r.who, FALSE), r.start);
        const int now = pedsStatus(number), any = pedsStatus(0);
        const bool cowers = PED::_IS_PED_COWERING(r.who) != 0;
        const bool measured = r.bones >= 0 && r.left > -8.f;
        const bool good = want == W_HANDS ? (measured ? pedsRaised() : r.status == 1) : want == W_COWER ? cowers || r.status == 1 : want == W_FIGHT ? r.fights : r.fastest > 2.5f && gap > 7.f;
        std::string hands = measured ? fmt("hands %.2f and %.2f m above the head at best, %.2f and %.2f at the end, up in %d of %d looks", r.left, r.right, r.leftNow, r.rightNow, r.up, r.looks) : std::string("hands not measured");
        if (want == W_HANDS) hands += fmt("; value HandsUp: the game's %d, the scripts' %d, held at gunpoint %d (1 at the end, 2 only before, 0 never)", r.game, r.script, r.held);
        if (r.openCount) hands += fmt("; begun again %d times, the map or a menu was open", r.openCount);
        const std::string saw = fmt("task 0x%X: %d before, %d at best, %d now, any task %d; fights %d, runs away %d, cowers %d, fell %d; %.1f m/s now, %.1f at most, %.1f m from you, %.1f m gone; ", number, r.before, r.status, now, any, r.fights ? 1 : 0, r.runs ? 1 : 0, cowers ? 1 : 0,
                                    r.ragdoll ? 1 : 0, ENTITY::GET_ENTITY_SPEED(r.who), r.fastest, gap, gone) + hands;
        r.table += name + fmt("\t%d\t0x%X\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%.2f\t%.2f\t%.1f\t%.1f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%d\t%d\t%d\t%d\t%d\n", good ? 1 : 0, number, r.before, r.status, now, any, r.fights ? 1 : 0, r.runs ? 1 : 0, cowers ? 1 : 0, r.ragdoll ? 1 : 0, ENTITY::GET_ENTITY_SPEED(r.who), r.fastest, gap, gone,
                                          measured ? r.left : 0.f, measured ? r.right : 0.f, measured ? r.leftNow : 0.f, measured ? r.rightNow : 0.f, r.up, r.looks, r.game, r.script, r.held, r.openCount);
        writeFileAtomic(g_folder / L"peds.tsv", r.table);  // there even when the game ends in the middle
        if (good) r.works += (r.works.empty() ? "" : ", ") + name;
        // the bone natives are not proven: with them silent only the picture can tell raised hands from hanging ones
        result(good ? (want == W_HANDS && !measured ? LOOK : PASS) : ours ? FAIL : LOOK, "People: " + name, saw);
        return true;
    });
    shot("peds-" + name, pedsOn);
}
void addHandsWays();  // hands_probe.inc
void pedsEnd() {
    PedsRun& r = g_peds;
    if (!r.on) return;
    r.on = false;
    vhpeds::g_raised.drop(r.who, vhpeds::handsBack);
    if (r.who.valid()) clearAway(r.who);
    dropStars();
    g_wish.law.noStars = r.never;
    limitStars();
    if (r.weapon) WEAPON::SET_CURRENT_PED_WEAPON(me(), r.weapon, TRUE, 0, FALSE, FALSE, 0);
    r = PedsRun{};
}
void addPeds(bool handsOnly) {
    if (rehearsal()) { once("peds", [] { result(SKIP, "People: hands up, fight, run", "only in the game"); }); return; }
    quietPlace();     // nobody and nothing in the way
    openPlace(true);  // only when no quiet road was free
    add("peds: somebody of the street", 12000, [](ULONGLONG t) {
        PedsRun& r = g_peds;
        if (t == 0) {
            r = PedsRun{};
            r.on = true, r.never = g_wish.law.noStars;
            r.table = "way\tworks\ttask\tbefore\tbest\tnow\tany task\tfights\truns away\tcowers\tfell\tm/s\tm/s at most\tmetres from you\tmetres gone\tleft hand above the head at best\tright hand\tleft at the end\tright\tlooks with both up\tlooks\tvalue HandsUp of the game\tof the scripts\theld at gunpoint\tmap open\n";
            setMenuOpen(false);
            g_wish.law.noStars = true, PLAYER::SET_MAX_WANTED_LEVEL(0);  // a fight in the street is no crime of yours
            r.weapon = handNow();
            WEAPON::SET_CURRENT_PED_WEAPON(me(), 0x5595784Fu, TRUE, 0, FALSE, FALSE, 0);  // bare hands: people run from a gun
            if (g_pedRecords.empty() && g_catalogLogger) g_pedRecords = g_catalogLogger->Snapshot("ped");
            int tries = 0;
            for (const auto& rec : g_pedRecords) {
                if (r.who.valid() || tries == 8) break;  // each try loads a model
                if (rec.model_id_kind != "spawn_key64" || rec.model_name.rfind("a_", 0) != 0 || vhperson::ofStory(rec.model_name, rec.model_class)) continue;
                const uint64_t key = parseModelKey(rec.model_hash);
                if (!key || (++tries, false) || !spawnPed(key, pedsSpot(0.9f, 3.f), pedsView() + kHalfTurn, &r.who)) continue;
                if (r.who.valid()) rememberSpawn(r.who, "ped", key), line("peds: made " + rec.model_name);
            }
            return false;
        }
        if (t < 1500) return false;
        if (!pedsOn()) result(SKIP, "People: hands up, fight, run", "the game gave no person"), pedsEnd();
        return true;
    });
    add("peds: arms down, for comparison", 20000, [](ULONGLONG t) {  // which native knows where hands are, and is the way of asking for a task right
        PedsRun& r = g_peds;
        if (!pedsOn()) return true;
        if (t == 0) r.zero = 0, r.placed = false;
        if (vhgs::screen() && t < 14000) return r.placed = false, g_phase = 0, r.zero = t, false;  // everything stands still behind the map
        if (!r.placed) return r.placed = true, r.zero = t, pedsPlace(), false;
        if (g_phase == 0) return t - r.zero > 800 && (g_phase = 1, TASK::TASK_STAND_STILL(r.who, 20000), false);
        if (t - r.zero < 2600) return false;
        std::string say;
        for (const int way : {0, 1}) {
            float left = 0.f, right = 0.f, head = 0.f;
            const bool there = pedsHands(way, left, right, head);
            const bool sense = there && head > 0.3f && head < 1.9f && left < -0.4f && right < -0.4f && left > -1.4f && right > -1.4f;
            say += fmt("%s: head %.2f m above their place, hands %.2f and %.2f m from it, %s; ", way ? "by number" : "by tag", head, left, right, sense ? "as it should be" : there ? "makes no sense for hanging arms" : "no answer");
            if (sense && r.bones < 0) r.bones = way;
        }
        const int byNumber = pedsStatus(vhpeds::T_STAND_STILL), byName = TASK::GET_SCRIPT_TASK_STATUS(r.who, joaat("SCRIPT_TASK_STAND_STILL"), TRUE);
        result(r.bones >= 0 ? PASS : LOOK, "People: where the hands are", say);
        result(byNumber != 7 && byName == 7 ? PASS : byNumber != 7 ? LOOK : FAIL, "People: the number of a task is what the game wants", fmt("told to stand still: asked by its number %d, by the hash of its name %d (0 waits, 1 runs, 7 none)", byNumber, byName));
        return true;
    });
    shot("peds-arms-down", pedsOn);
    const auto who = [] { return g_peds.who; };
    addHandsWays();
    if (!handsOnly) {
        addPedsWay("cower", W_COWER, vhpeds::T_COWER, [who] { TASK::TASK_COWER(who(), 8000, me(), 0); });
        // a fight
        addPedsWay("fight, today", W_FIGHT, vhpeds::T_COMBAT, [who] { TASK::TASK_COMBAT_PED(who(), me(), 0, 0, 0, 0); });
        addPedsWay("fight, told to stand it", W_FIGHT, vhpeds::T_COMBAT, [who] { vhpeds::fight(who(), me()); }, true);
        addPedsWay("fight, somebody who always fights", W_FIGHT, vhpeds::T_COMBAT, [who] {
            TASK::TASK_COMBAT_PED(who(), me(), 0, 0, 0, 0);  // the task loads the person's own profile: the three switches after it, as for bodyguards
            for (const int a : {7, 23, 43}) PED::SET_PED_COMBAT_ATTRIBUTES(who(), a, TRUE);
            PED::SET_PED_COMBAT_ATTRIBUTES(who(), 8, FALSE);
        });
        addPedsWay("fight, never runs", W_FIGHT, vhpeds::T_COMBAT, [who] { PED::SET_PED_FLEE_ATTRIBUTES(who(), 2, TRUE); TASK::TASK_COMBAT_PED(who(), me(), 0, 0, 0, 0); });
        // running; the last two values of the flee natives stay 0, 0
        addPedsWay("run, today", W_RUN, vhpeds::T_FLEE, [who] { TASK::TASK_FLEE_PED(who(), me(), 0, 0); });
        addPedsWay("run, told to hurry", W_RUN, vhpeds::T_FLEE, [who] { vhpeds::flee(who(), me()); }, true);
        addPedsWay("run, from a place", W_RUN, vhpeds::T_FLEE, [who] { TASK::TASK_FLEE_COORD(who(), ENTITY::GET_ENTITY_COORDS(me(), FALSE), 0, 0); });
        addPedsWay("run, the game's own answer to a threat", W_RUN, vhpeds::T_COMBAT, [who] { TASK::TASK_COMBAT_PED(who(), me(), 0, 1, 0, 0); });  // 1: run, as 2: fight
        addPedsWay("run, to a spot 40 m away", W_RUN, 0x51, [who] { TASK::TASK_GO_TO_COORD_ANY_MEANS(who(), pedsSpot(0.9f, 43.f), 3.f, Entity{}, FALSE, 0, -1.f); });
    }
    once("peds: over", [] {
        PedsRun& r = g_peds;
        if (!r.on) return;
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        line("peds: works: " + (r.works.empty() ? std::string("nothing") : r.works));
        result(stars == 0 ? PASS : FAIL, "People: no star and no harm from it", fmt("wanted level %d, your health %d of %d", stars, ENTITY::GET_ENTITY_HEALTH(me()), ENTITY::GET_ENTITY_MAX_HEALTH(me(), FALSE)));
        pedsEnd();
    });
}
}  // namespace vhrt
#include "hands_probe.inc"
