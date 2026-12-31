// People on command (2026-12-22): hands up, a fight and a run, for the menu and, through vh.native, for every Lua mod. What the game needs
// for it and where that was read: ped_tasks_core.h. The parts "hands" and "peds" of the release test measure it. Included by menu.cpp
// before guards.inc.
namespace vhpeds {
using namespace ::vhpeds;  // ped_tasks_core.h; this file stands inside the unnamed namespace of menu.cpp
constexpr uint64_t kFleeCoordNative = 0x40B49B1BA7BD7DB7ull;             // TASK_FLEE_COORD
constexpr uint64_t kHandsUpNative = 0x865806EF0D154CE6ull;  // TASK_HANDS_UP
Raised<Entity> g_raised;
Runners<Entity> g_runners;
Boarders<Entity> g_boarders;
constexpr uint64_t kEnterNative = 0xB92F63573DF1AF55ull;  // TASK_ENTER_VEHICLE

bool taskRuns(const Entity& w, TaskNumber t) { return TASK::GET_SCRIPT_TASK_STATUS(w, static_cast<Hash>(t), TRUE) == 1; }
void setValue(const Entity& w, uint32_t value, bool on) {  // of the person's animation graph, from the side of the scripts
    if (on) PED::_SET_PED_BLACKBOARD_BOOL(w, static_cast<int>(value), TRUE, kValueFlags);
    else PED::_REMOVE_PED_BLACKBOARD_BOOL(w, static_cast<int>(value));
}
void handsBack(const Raised<Entity>::One& o) {  // what is left of a way when it is over
    if (o.way == HANDS_VALUE && o.who.valid() && ENTITY::DOES_ENTITY_EXIST(o.who)) setValue(o.who, kHandsValue, false), setValue(o.who, kSurrenderValue, false);
}
void handsOver(const Raised<Entity>::One& o) {  // the clock ran out or the task ended by itself
    handsBack(o);
    if (o.way == HANDS_VALUE && alivePed(o.who) && taskRuns(o.who, T_HANDS_UP)) TASK::CLEAR_PED_TASKS(o.who, FALSE, FALSE);
    if (o.way != HANDS_INTIMIDATED || !alivePed(o.who)) return;
    const int left = o.left(GetTickCount64());
    if (!o.ran && left > 0) TASK::TASK_HANDS_UP(o.who, left, o.towards, -1, 0);  // the game did not start it
    else if (taskRuns(o.who, T_INTIMIDATED)) TASK::CLEAR_PED_TASKS(o.who, FALSE, FALSE);
}
// Somebody raises their hands, for MS, or -1 for good. WAY: ped_tasks_core.h; everybody but the release test leaves it alone.
void handsUp(const Ped& p, int ms, const Entity& towards = Entity{}, int faceMs = -1, int flags = 0, HandsWay way = kHandsWay, int kind = kHandsKind) {
    if (!p.valid()) return;
    g_raised.drop(p, handsBack), g_runners.drop(p);
    if (way == HANDS_INTIMIDATED && (!towards.valid() || !TASK::_TASK_INTIMIDATED_2(p, towards, kind, FALSE, FALSE, FALSE, FALSE, FALSE))) way = HANDS_TASK;
    if (way != HANDS_INTIMIDATED) TASK::TASK_HANDS_UP(p, ms > Raised<Entity>::kGame && way == HANDS_VALUE ? -1 : ms, towards, faceMs, flags);
    if (way == HANDS_VALUE) setValue(p, kSurrenderValue, true), setValue(p, kHandsValue, true);
    if (way != HANDS_TASK) g_raised.add(p, way, towards, ms, GetTickCount64(), handsBack);
}
// TASK_HANDS_UP of a Lua mod, the cells as the native gets them: person, ms, towards, ms, flags. An entity is two cells.
bool handsFromCells(uint64_t id, const uint64_t* c, int n) {
    if (id != kHandsUpNative || n != 7) return false;
    Entity who, to;
    who.a = c[0], who.b = c[1], to.a = c[3], to.b = c[4];
    handsUp(who, static_cast<int>(static_cast<uint32_t>(c[2])), to, static_cast<int>(static_cast<uint32_t>(c[5])), static_cast<int>(static_cast<uint32_t>(c[6])));
    return true;
}
// A later word counts: whoever is told something else is neither held with their hands up nor kept at a run any more.
void otherTask(uint64_t id, const uint64_t* c, int n) {
    if (n < 2 || (!g_raised.count() && !g_runners.count() && !g_boarders.count())) return;
    static constexpr uint64_t kOther[] = {
        0xE9500D321E10C3EDull,  // CLEAR_PED_TASKS
        0x834CDF67555CB075ull,  // CLEAR_PED_TASKS_IMMEDIATELY
        0x126CE6A66E641EC1ull,  // TASK_STAND_STILL
        0xD8B095E444631F88ull,  // TASK_WANDER_STANDARD
        0x9202831602BAE8A5ull,  // TASK_FLEE_PED
        0xF8453B7B0E991B7Bull,  // TASK_COMBAT_PED
        0xE87A8D4E0C465875ull,  // TASK_ARREST_PED
        0x14F2E77D95F8EDBAull,  // TASK_GO_TO_ENTITY
        0xCA847381CFB51BD1ull,  // TASK_FOLLOW_TO_OFFSET_OF_ENTITY
        0xB92F63573DF1AF55ull,  // TASK_ENTER_VEHICLE
        0xEDD6EAB0ADB4ABC9ull,  // TASK_START_SCENARIO_IN_PLACE_HASH
        0x716F71EAC14E0161ull,  // TASK_COWER
        0x69182E8B867EFC85ull,  // CUFF_PED
    };
    if (std::find(std::begin(kOther), std::end(kOther), id) == std::end(kOther)) return;
    Entity who;
    who.a = c[0], who.b = c[1];
    g_raised.drop(who, handsBack), g_runners.drop(who);
    if (id != kEnterNative) g_boarders.drop(who);
}
// TASK_ENTER_VEHICLE of a Lua mod: person, vehicle, ms, seat, pace, flags. The native is called as it is, tick() sees to it that they get in.
// Never you: your own way into a car is yours, and the mods watch it themselves.
void boardsFromCells(uint64_t id, const uint64_t* c, int n) {
    if (id != kEnterNative || n != 8) return;
    Entity who, car;
    who.a = c[0], who.b = c[1], car.a = c[2], car.b = c[3];
    const int seat = static_cast<int>(static_cast<uint32_t>(c[5]));
    if (who.valid() && car.valid() && seat >= -1 && !(who == Entity(me()))) g_boarders.add(who, car, seat, GetTickCount64());
}
Boarders<Entity>::Seen lookAtBoarder(const Boarders<Entity>::One& o) {
    Boarders<Entity>::Seen s;
    s.there = alivePed(o.who) && ENTITY::DOES_ENTITY_EXIST(o.car);
    if (!s.there) return s;
    s.in = PED::IS_PED_IN_ANY_VEHICLE(o.who, FALSE, FALSE, FALSE);
    if (s.in) return s;
    s.entering = PED::IS_PED_GETTING_INTO_A_VEHICLE(o.who) || PED::IS_PED_RAGDOLL(o.who);
    s.free = VEHICLE::IS_VEHICLE_SEAT_FREE(o.car, o.seat);
    s.stands = ENTITY::GET_ENTITY_SPEED(o.car) < 1.f;
    const Vector3 a = ENTITY::GET_ENTITY_COORDS(o.who, TRUE), b = ENTITY::GET_ENTITY_COORDS(o.car, TRUE);
    s.x = a.x, s.y = a.y;
    s.away = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    return s;
}
// TASK_FLEE_PED and TASK_FLEE_COORD of a Lua mod: the native itself is called as it is, the pace comes from tick().
void fleeFromCells(uint64_t id, const uint64_t* c, int n) {
    if ((id != 0x9202831602BAE8A5ull && id != kFleeCoordNative) || n < 2) return;
    Entity who;
    who.a = c[0], who.b = c[1];
    if (who.valid()) g_runners.add(who, GetTickCount64());
}
// Somebody runs away from the other one. The last two values of the native are always 0, 0.
void flee(const Ped& p, const Entity& from) {
    if (!p.valid()) return;
    g_raised.drop(p, handsBack);
    TASK::TASK_FLEE_PED(p, from, 0, 0);
    g_runners.add(p, GetTickCount64());
}
// Somebody goes for the target, with their fists when they have nothing else. Without kStandFight an unarmed person runs instead.
void fight(const Ped& p, const Entity& target) {
    g_raised.drop(p, handsBack), g_runners.drop(p);
    TASK::TASK_COMBAT_PED(p, target, 0, kStandFight, 0, 0);
}
void tick() {  // each frame
    if (g_runners.count())
        g_runners.tick(GetTickCount64(), [](const Entity& w) { return alivePed(w) && TASK::GET_SCRIPT_TASK_STATUS(w, static_cast<Hash>(T_FLEE), TRUE) == 1; },
                       [](const Entity& w) { if (!PED::IS_PED_IN_ANY_VEHICLE(w, FALSE, FALSE, FALSE)) TASK::SET_PED_DESIRED_MOVE_BLEND_RATIO(w, 3.f); });
    if (static uint64_t next = 0; g_boarders.count() && GetTickCount64() >= next) {  // four times a second is enough
        next = GetTickCount64() + 250;
        g_boarders.tick(next - 250, lookAtBoarder,
                        [](const Boarders<Entity>::One& o) { logLine("getting in: they stood still, now they walk up to it"), TASK::TASK_GO_TO_ENTITY(o.who, o.car, -1, 2.5f, 1.5f); },
                        [](const Boarders<Entity>::One& o) { logLine(("getting in: they stood beside it, now they sit on seat " + std::to_string(o.seat)).c_str()), PED::SET_PED_INTO_VEHICLE(o.who, o.car, o.seat); });
    }
    if (g_raised.count())
        g_raised.tick(GetTickCount64(), [](const Raised<Entity>::One& o) { return alivePed(o.who) && taskRuns(o.who, o.way == HANDS_INTIMIDATED ? T_INTIMIDATED : T_HANDS_UP); }, handsOver,
                      [](const Raised<Entity>::One& o) { TASK::TASK_HANDS_UP(o.who, -1, o.towards, -1, 0); });
}
}  // namespace vhpeds
