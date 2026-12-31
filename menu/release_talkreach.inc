// Release test, part "talkreach" (2026-12-30): with whom can you talk (menu/talk_reach.h)? Needs no hand.
// One passer-by, made for the test, stands at known distances before you, higher up, behind a car; then in a shop of the game on the other side of its
// counter, behind a wall and behind a pane. For each: how far, how high, whether our lines and the game's own answer say "clear", whether the hint is
// there and whether it should be. Twice the right button is really clicked, near and far. talk-reach.tsv holds the numbers. The counter, the wall and the
// pane are looked for with lines in the shop; what is not found there is left out and says so. Included by release_test.inc after release_gametalk.inc.
namespace vhrt {
struct TalkReachRun {
    bool on = false;
    Ped who{};
    Vehicle car{};
    Vector3 staff{}, stand{}, face{};  // the shop: where somebody of it stands, where you do, where the one of the test does
    float floor = 0.f;
    int good = 0, all = 0, left = 0, step = 1;
    std::string table, wrong;
} g_reachRun;
const vhnote::Ask* chatAsk();  // talk_probe.inc
void chatShut();
uint64_t backroomModel(const char* name);
constexpr const char* kReachName = "Who can be talked to: ";
constexpr Vector3 kReachShop{-425.2f, 1630.2f, 3.9f, 0.f};  // behind the counter of a 24/7 (counters.txt of Shops)

void talkReachEnd() {  // however the run ends
    TalkReachRun& r = g_reachRun;
    if (!std::exchange(r.on, false)) return;
    handHolds(0);
    vhgs::talkClose("the release test"), chatShut();
    if (!r.table.empty()) writeFileAtomic(g_folder / L"talk-reach.tsv", r.table);
    clearAway(r.car), clearAway(r.who);
    if (g_held) letGo();
}
void reachFaces(const Vector3& at) {  // you look at that place, the camera behind you
    const Vector3 a = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    ENTITY::SET_ENTITY_HEADING(me(), std::atan2(-(at.x - a.x), at.y - a.y));
    CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH(0.f, 0.f);
}
Vector3 reachPlace(const Entity& e, const Vector3& at) {  // some calls put the feet there and not the middle: looked at and put right once
    placeAt(e, at);
    const float off = ENTITY::GET_ENTITY_COORDS(e, FALSE).z - at.z;
    return std::fabs(off) > 0.2f && std::fabs(off) < 1.6f ? vec(at.x, at.y, at.z - off) : at;
}
void reachStands(const Vector3& at) {  // the one of the test, held there whatever is under them
    const Ped p = g_reachRun.who;
    const Vector3 a = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    placeAt(p, reachPlace(p, at));
    ENTITY::SET_ENTITY_HEADING(p, std::atan2(-(a.x - at.x), a.y - at.y));
}
// WHERE: puts them (and what else it needs); false: there is no such place here. WANT: should the hint be there?
void addReach(const std::string& name, bool want, std::function<bool()> where, const std::string& picture = "") {
    add("talk reach: " + name, 10000, [=](ULONGLONG t) {
        TalkReachRun& r = g_reachRun;
        if (!r.on) return true;
        if (!alivePed(r.who)) return ++r.left, result(SKIP, kReachName + name, "the one of the test is gone"), true;
        if (t == 0) {
            setMenuOpen(false);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.who, TRUE);
            TASK::CLEAR_PED_TASKS(r.who, FALSE, FALSE);  // after a talk, a look or a fright they were on their way and could not be talked to (2026-12-31)
            TASK::TASK_STAND_STILL(r.who, 240000);
            if (!where()) return ++r.left, result(SKIP, kReachName + name, "no such place was found here"), true;
            reachFaces(ENTITY::GET_ENTITY_COORDS(r.who, FALSE));
            return false;
        }
        if (g_phase == 0 && t > 250) g_phase = 1, reachFaces(ENTITY::GET_ENTITY_COORDS(r.who, FALSE));  // the camera follows a moment later
        if (t < 1600 || (!vhgs::talkFits(r.who) && t < 7000)) return false;
        const Vector3 a = ENTITY::GET_ENTITY_COORDS(me(), FALSE), b = ENTITY::GET_ENTITY_COORDS(r.who, FALSE);
        const float flat = std::hypot(b.x - a.x, b.y - a.y), up = b.z - a.z;
        float x = 0.f, y = 0.f;
        const bool drawn = vhgs::talkHint(x, y), theirs = vhgs::g_tk.seen == r.who, hint = drawn && theirs;
        const bool line_ = vhgs::talkClear(r.who, flat), game = ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me(), r.who, TRUE, FALSE) != FALSE, fits = vhgs::talkFits(r.who);
        const auto on = vhgs::screenPlace(vec(b.x, b.y, b.z + 0.45f));
        const std::string all = fmt("%.1f m, %+.1f m high, our lines clear %d, the game says clear %d, can be talked to %d, on the screen at %.2f %.2f, hint %s, expected %s", flat, up, line_ ? 1 : 0, game ? 1 : 0, fits ? 1 : 0, on.x, on.y,
                                    hint ? "yes" : drawn ? "on somebody else" : "no", want ? "yes" : "no");
        if (r.table.empty()) r.table = "case\tmetres\thigher\tour lines clear\tthe game says clear\tcan be talked to\thint\texpected\n";
        r.table += name + fmt("\t%.2f\t%.2f\t%d\t%d\t%d\t%d\t%d\n", flat, up, line_ ? 1 : 0, game ? 1 : 0, fits ? 1 : 0, hint ? 1 : 0, want ? 1 : 0);
        const char* const no = fits ? "" : !vhgs::afoot(r.who) ? ", not on foot" : PED::IS_PED_RAGDOLL(r.who) ? ", lies" : vhgs::storyPerson(r.who) ? ", taken for the story's" : PED::IS_PED_FLEEING(r.who) ? ", flees" : ", another reason";
        if (!fits) return ++r.left, result(SKIP, kReachName + name, all + no + ": says nothing about the rule"), true;
        const bool unusable = want && !hint && (drawn || !vhgs::talkHandsFree() || !gameInFront() || vhgs::g_talk != 1);  // nothing of the rule
        if (unusable) return ++r.left, result(SKIP, kReachName + name, all + "; somebody else stands there, hands not free, the row is off, or they cannot be talked to just now"), true;
        ++r.all, r.good += hint == want;
        if (hint != want) r.wrong += (r.wrong.empty() ? "" : ", ") + name;
        result(hint == want ? PASS : FAIL, kReachName + name, all);
        return true;
    });
    if (!picture.empty()) shot(picture, [] { return g_reachRun.on; });
}
// A short click of the real right button: does the talk begin?
void addReachClick(const std::string& name, bool want) {
    add("talk reach: a click, " + name, 5000, [=](ULONGLONG t) {
        TalkReachRun& r = g_reachRun;
        if (!r.on || !alivePed(r.who)) return true;
        if (t == 0 && (!g_round.now || !gameInFront() || vhgs::g_talk != 1)) return result(SKIP, std::string(kReachName) + "a click, " + name, "only as a question of a round, with the game in front and the row on"), true;
        if (t < 120) return handHolds(2), false;
        if (g_phase == 0) return g_phase = 1, handHolds(0), false;
        if (t < 1300) return false;
        const bool open = vhgs::g_tk.open || chatAsk() != nullptr;
        result(open == want ? PASS : FAIL, std::string(kReachName) + "a click, " + name, open ? "the talk begins" : "nothing opens");
        vhgs::talkClose("the release test"), chatShut();
        return true;
    });
    wait(900, "talk reach: the talk is over");
}
// The shop: the counter before the one who stands there, a wall and a pane beside you. Heights over the floor.
bool reachHit(const Vector3& from, float angle, float high, float far_, float* metres, bool glass = false) {
    const Vector3 a = vec(from.x, from.y, g_reachRun.floor + high), b = vec(from.x - std::sin(angle) * far_, from.y + std::cos(angle) * far_, g_reachRun.floor + high);
    namespace viewing = vinco::viewing;
    const auto h = glass ? viewing::ray(a, b, me(), viewing::kWorld | viewing::kThings | viewing::kGlass, 6) : viewing::ray(a, b, me(), viewing::kWorld | viewing::kThings, 7);
    if (h.any && metres) *metres = h.distance;
    return h.any;
}
Vector3 reachAlong(const Vector3& from, float angle, float metres) { return vec(from.x - std::sin(angle) * metres, from.y + std::cos(angle) * metres, g_reachRun.floor + 1.f); }
bool reachCounter() {
    TalkReachRun& r = g_reachRun;
    const auto down = vinco::viewing::ray(vec(kReachShop.x, kReachShop.y, kReachShop.z + 0.9f), vec(kReachShop.x, kReachShop.y, kReachShop.z - 2.5f), me(), vinco::viewing::kWorld | vinco::viewing::kThings);
    if (!down.any) return false;
    r.floor = down.at.z, r.staff = vec(kReachShop.x, kReachShop.y, r.floor + 1.f);
    for (int i = 0; i < 24; ++i) {
        const float a = 0.2617994f * static_cast<float>(i);
        float to = 9.f, back = 9.f;
        if (!reachHit(r.staff, a, 0.8f, 2.f, &to) || reachHit(r.staff, a, 1.65f, 3.2f, nullptr)) continue;  // something low, and free over it
        const Vector3 beyond = reachAlong(r.staff, a, 3.6f);
        if (!reachHit(beyond, a + 3.1415927f, 0.8f, 3.5f, &back)) continue;
        const float edge = 3.6f - back;  // the side of the counter that is yours
        if (edge < to + 0.1f || edge > 3.f) continue;
        r.stand = reachAlong(r.staff, a, edge + 0.5f);
        return true;
    }
    return false;
}
bool reachBehind(bool glass) {  // one metre behind the nearest wall, or pane, beside you
    TalkReachRun& r = g_reachRun;
    const Vector3 first = r.stand;
    for (int i = 0; i < 24 * 9; ++i) {  // from there, then from two metres off to each of eight sides
        const float a = 0.2617994f * static_cast<float>(i % 24), side = 0.7853982f * static_cast<float>(i / 24);
        if (i / 24 && i % 24 == 0) r.stand = reachAlong(first, side, 2.f);
        if (i / 24 && (reachHit(first, side, 0.9f, 2.3f, nullptr) || reachHit(first, side, 1.5f, 2.3f, nullptr))) { i += 23 - i % 24; continue; }
        float high = 9.f, low = 9.f, left = 9.f, right = 9.f;
        const bool solid = reachHit(r.stand, a, 1.65f, 3.f, &high) && reachHit(r.stand, a, 1.2f, 3.f, &low) && reachHit(r.stand, a - 0.16f, 1.5f, 3.f, &left) && reachHit(r.stand, a + 0.16f, 1.5f, 3.f, &right);
        const bool pane = reachHit(r.stand, a, 1.65f, 3.f, &high, true) && reachHit(r.stand, a - 0.16f, 1.5f, 3.f, &left, true) && reachHit(r.stand, a + 0.16f, 1.5f, 3.f, &right, true);
        if (glass ? !pane || reachHit(r.stand, a, 1.65f, 4.f, nullptr) : !solid || std::fabs(high - low) > 0.2f) continue;
        if (high < 0.5f || high > 2.6f || std::fabs(left - right) > 0.6f) continue;
        r.face = reachAlong(r.stand, a, high + 0.8f);
        holdAt(reachPlace(me(), r.stand));
        line(fmt("talk reach: a %s %.1f m before you", glass ? "pane" : "wall", high));
        return true;
    }
    r.stand = first;
    return false;
}
bool reachMake() {  // the one of the test, two metres before you
    TalkReachRun& r = g_reachRun;
    if (g_pedRecords.empty() && g_catalogLogger) g_pedRecords = g_catalogLogger->Snapshot("ped");
    int tries = 0;
    for (const auto& rec : g_pedRecords) {
        if (r.who.valid() || tries == 8) break;  // each try loads a model
        if (rec.model_id_kind != "spawn_key64" || rec.model_name.rfind("a_", 0) != 0 || vhperson::ofStory(rec.model_name, rec.model_class)) continue;
        const uint64_t key = parseModelKey(rec.model_hash);
        if (!key || (++tries, false) || !spawnPed(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 2.f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + kHalfTurn, &r.who) || !r.who.valid()) continue;
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.who, TRUE);
        TASK::TASK_STAND_STILL(r.who, 240000);
        Entity ref = r.who;  // the game takes them for somebody of the street from now on, or they could not be talked to
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
        line("talk reach: made " + rec.model_name);
    }
    return r.who.valid();
}
void addTalkReach() {
    if (rehearsal()) return once("talk reach", [] { result(SKIP, "Who can be talked to", "only in the game"), g_menuHow = "skipped"; });
    quietPlace(), openPlace(true);
    add("talk reach: somebody for the test", 12000, [](ULONGLONG t) {
        TalkReachRun& r = g_reachRun;
        if (t == 0) {
            r = TalkReachRun{}, r.on = true;
            setMenuOpen(false);
            WEAPON::SET_CURRENT_PED_WEAPON(me(), 0x5595784Fu, TRUE, 0, FALSE, FALSE, 0);  // bare hands
            reachMake();
            return false;
        }
        if (t < 1500) return false;
        if (!alivePed(r.who)) result(SKIP, "Who can be talked to", "nobody could be made for the test"), talkReachEnd();
        return true;
    });
    const auto before = [](float metres, float up = 0.f) {
        return [metres, up] { return reachStands(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.25f, metres, up))), true; };
    };
    addReach("1.5 m before you", true, before(1.5f));
    addReach("3.6 m before you", true, before(3.6f), "talkreach-near");
    addReachClick("3.6 m", true);
    addReach("5.5 m before you", false, before(5.5f), "talkreach-far");
    addReachClick("5.5 m", false);
    addReach("8.5 m before you", false, before(8.5f));
    addReach("2.4 m higher, as on another floor", false, before(2.5f, 2.4f));
    addReach("behind a car", true, [] {
        TalkReachRun& r = g_reachRun;
        const uint64_t key = backroomModel("sultan");
        if (!key || !spawnVehicle(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 1.95f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + 1.5707963f, &r.car) || !r.car.valid()) return false;
        VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(r.car, TRUE, 0, FALSE);
        return reachStands(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.2f, 3.7f, 0.f))), true;
    }, "talkreach-car");
    once("talk reach: the car goes", [] { clearAway(g_reachRun.car); });
    goExact("a counter of a shop", vec(kReachShop.x, kReachShop.y, kReachShop.z + 1.f), 12000);
    // The way here is long: the one from the field was gone by then (2026-12-31), and nobody was left for the wall and the pane.
    add("talk reach: somebody for the shop", 12000, [](ULONGLONG t) {
        TalkReachRun& r = g_reachRun;
        if (!r.on) return true;
        if (t == 0) return clearAway(r.who), r.who = Ped{}, reachMake(), false;  // always anew: the one left in the field goes a moment later
        return t >= 1500;
    });
    addReach("on the other side of a counter", true, [] {
        TalkReachRun& r = g_reachRun;
        const bool found = reachCounter();
        line(fmt("talk reach: the counter %s, floor %.2f, you at %.1f %.1f, they at %.1f %.1f", found ? "found" : "not found", r.floor, r.stand.x, r.stand.y, r.staff.x, r.staff.y));
        if (!found) return r.stand = r.staff, holdAt(reachPlace(me(), r.stand)), false;  // the wall and the pane are looked for from here then
        return holdAt(reachPlace(me(), r.stand)), reachStands(r.staff), true;
    }, "talkreach-counter");
    addReach("behind a wall", false, [] {
        TalkReachRun& r = g_reachRun;
        if (!r.floor || !r.stand.x || !reachBehind(false)) return false;
        return reachStands(r.face), true;
    }, "talkreach-wall");
    addReach("behind a pane", false, [] {
        TalkReachRun& r = g_reachRun;
        if (!r.floor || !r.stand.x || !reachBehind(true)) return false;
        return reachStands(r.face), true;
    }, "talkreach-pane");
    once("talk reach: what came out", [] {
        TalkReachRun& r = g_reachRun;
        if (!r.on) return void(g_menuHow = "skipped");
        const std::string all = fmt("%d of %d cases as expected, %d left out", r.good, r.all, r.left) + (r.wrong.empty() ? "" : ". Not: " + r.wrong);
        line(fmt("measure: M%d ", g_round.now ? g_round.now : 932) + all);
        g_menuHow = r.all >= 6 ? "answered" : "unclear";
        talkReachEnd();
    });
}
}  // namespace vhrt
