// Release test, part "hands" (2026-12-22): only the raised hands, each way for three seconds, held at gunpoint in each of its twelve kinds
// for two. How high the hands stay beside the head decides, not what the task says of itself. What was read about each way and what is
// open: ped_tasks_core.h. Runs by itself with the word "hands" and as one piece of the part "peds". Included by peds_probe.inc.
namespace vhrt {
constexpr Hash kArmsLow = 0xBC467459u, kCheer = 0x739EC644u;  // stand_dance_techno_handsinair_low, stand_cheer: arms up for sure, but no surrender
// Asked one after the other: the game answers whether the person's body has a state of that name. The first one is only for comparison.
const char* const kBodyStates[] = {"motionstate_actionmode_idle", "motionstate_handsup", "motionstate_hands_up", "motionstate_surrender", "motionstate_surrendered", "motionstate_cower", "handsup", "surrender", "surrendered"};

void handsValue(uint32_t value) {  // pedsPlace() takes it back before the next way
    vhpeds::setValue(g_peds.who, value, true);
    g_peds.values.push_back(value);
}
void handsScenario(Hash h) { TASK::TASK_START_SCENARIO_IN_PLACE_HASH(g_peds.who, h, 0, TRUE, 0, -1.0f, FALSE); }
void addHandsWays() {
    using namespace vhpeds;
    const auto who = [] { return g_peds.who; };
    addPedsWay("hands up", W_HANDS, T_HANDS_UP, [who] { handsUp(who(), 8000, me()); }, true);  // as the menu and the mods do it now
    addPedsWay("hands up, the second value too", W_HANDS, T_HANDS_UP, [who] { handsUp(who(), 8000, me(), -1, 1, HANDS_TASK); });
    addPedsWay("hands up, nobody holds them", W_HANDS, T_HANDS_UP, [who] {
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(who(), FALSE);
        PED::SET_PED_KEEP_TASK(who(), FALSE);
        handsUp(who(), 8000, me(), -1, 0, HANDS_TASK);
    });
    addPedsWay("hands up, the task alone", W_HANDS, T_HANDS_UP, [who] { handsUp(who(), 8000, me(), -1, 0, HANDS_TASK); });
    addPedsWay("hands up, the value alone", W_HANDS, T_HANDS_UP, [] { handsValue(kHandsValue); });
    addPedsWay("hands up, surrender allowed only", W_HANDS, T_HANDS_UP, [who] {
        handsUp(who(), 8000, me(), -1, 0, HANDS_TASK);
        handsValue(kSurrenderValue);
    });
    addPedsWay("arms up as in a dance", W_HANDS, T_SCENARIO, [] { handsScenario(kArmsLow); });
    addPedsWay("arms up as in a cheer", W_HANDS, T_SCENARIO, [] { handsScenario(kCheer); });
    addPedsWay("a state of the body", W_HANDS, T_HANDS_UP, [] { g_peds.asked = 0, g_peds.askNext = 0; }, false, [] {
        PedsRun& r = g_peds;
        const ULONGLONG now = clockNow();
        if (now < r.askNext || r.asked >= static_cast<int>(std::size(kBodyStates))) return;
        r.askNext = now + 280;
        const char* const name = kBodyStates[r.asked++];
        line(fmt("hands: a state of the body named %s: %s", name, PED::FORCE_PED_MOTION_STATE(r.who, joaat(name), FALSE, 0, FALSE) ? "the game takes it" : "no"));
    });
    for (int kind = 0; kind < kKinds; ++kind)
        addPedsWay(fmt("held at gunpoint, kind %d", kind), W_HANDS, T_INTIMIDATED, [who, kind] {
            const BOOL took = TASK::_TASK_INTIMIDATED_2(who(), me(), kind, FALSE, FALSE, FALSE, FALSE, FALSE);
            if (!took) line(fmt("hands: held at gunpoint, kind %d: the game refuses it", kind));
        }, false, nullptr, 2000);
}
}  // namespace vhrt
