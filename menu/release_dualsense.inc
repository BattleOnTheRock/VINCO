// Release test, part "dualsense" (2026-12-26): the light bar and the triggers of a DualSense, each state for three seconds: your colour, wanted (only
// pretended, no police come), badly hurt (pretended too), at the wheel, with a gun, with an empty one, and off again. What the hook says of the pad is
// written down; whether it shines and pushes back only somebody with the pad in the hand can say. Without a DualSense it is over after ten seconds.
// It could end the game: with the first use the hook puts its ears on seven functions of the layer's SDL3 and of Windows, which nothing else does.
// Included by release_test.inc after release_crash_search.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kPadLabs = "Labs" VH_IN "Experimental features";
const char* const kPadLight = "System" VH_IN "Light bar of the pad";
const char* const kPadTriggers = "System" VH_IN "Triggers of the pad";
const struct { const char* row; int to; } kPadRows[] = {  // pressed as you would, and put back at the end
    {"System" VH_IN "Light bar: your colour", 0}, {"System" VH_IN "Light bar: brightness", 2}, {"System" VH_IN "Light bar: red and blue while wanted", 1},
    {"System" VH_IN "Light bar: red when badly hurt", 1}, {"System" VH_IN "Triggers: brake and accelerator", 3}, {"System" VH_IN "Triggers: click of a gun", 3},
    {"System" VH_IN "Triggers: soft when empty", 1}};
struct PadTest {
    bool on = false, there = false, given = false;
    int good = 0, bad = 0;
} g_padTest;
void dualSenseEnd() {  // however the run ends
    PadTest& p = g_padTest;
    if (!std::exchange(p.on, false)) return;
    for (const auto& r : kPadRows) putBack(r.row);
    putBack(kPadLight), putBack(kPadTriggers), putBack(kPadLabs);
    if (!vhx::g_padLight && !vhx::g_padTriggers && vinco::has(&VincoHook::padFeel)) vinco::hook->padFeel(nullptr, 0, nullptr);
    if (std::exchange(p.given, false) && me().valid()) bareHands(), line("dualsense: the gun of the test goes: " + bagTake(kFireGun, 1));
}
std::string padStateText() {
    const VincoPadState& s = vhx::g_padSays;
    return fmt("DualSense by cable %d, by Bluetooth %d, others %d; light %d, triggers %d, vibrations of the game %d, sent %u", s.wired, s.wireless, s.others, s.light, s.triggers, s.vibrations, s.sent);
}
// One state for three seconds. Pretended ones go to the hook by themselves, faster than the row does it.
void addPadState(const char* say, vinco::padfeel::Now now, bool real, std::function<bool()> right = nullptr) {
    add(std::string("dualsense: ") + say, 5000, [name = std::string("DualSense: ") + say, now, real, right](ULONGLONG t) {
        PadTest& p = g_padTest;
        if (!p.there) return true;
        if (!real) {
            const VincoPadFeel feel = choose(vhx::padWish(), now, GetTickCount64());
            vinco::hook->padFeel(&feel, 1500, &vhx::g_padSays);
        }
        if (t < 3000) return false;
        const VincoPadState& s = vhx::g_padSays;
        const bool good = s.light == VINCO_PAD_WORKS && (s.triggers == VINCO_PAD_WORKS || s.triggers == VINCO_PAD_WAITS) && (!right || right());
        ++(good ? p.good : p.bad);
        result(good ? LOOK : FAIL, name, padStateText());
        return true;
    });
}
void addDualSense() {
    if (rehearsal()) return once("dualsense", [] { result(SKIP, "DualSense", "only in the game"); });
    quietPlace();
    once("dualsense: begin", [] {
        g_padTest = {};
        PadTest& p = g_padTest;
        p.on = true;
        std::string missed;
        press(kPadLabs, 1);
        for (const auto& r : kPadRows) if (!press(r.row, r.to)) missed += std::string(missed.empty() ? "" : ", ") + r.row;
        for (const char* row : {kPadLight, kPadTriggers}) if (!press(row, 1)) missed += std::string(missed.empty() ? "" : ", ") + row;
        result(missed.empty() ? PASS : FAIL, "DualSense: its nine rows", missed.empty() ? "all of them took what was pressed" : "not taken: " + missed);
        setMenuOpen(false);
    });
    add("dualsense: which pad", 9000, [](ULONGLONG t) {
        if (t < 6000) return false;
        const VincoPadState& s = vhx::g_padSays;
        g_padTest.there = s.wired + s.wireless > 0;
        result(g_padTest.there ? LOOK : SKIP, "DualSense: which pad", padStateText() + "; the row says: " + *vhx::g_padText);
        return true;
    });
    once("dualsense: the row", [] { setMenuOpen(true), selectMenuPage(SET_SYSTEM_P); });
    wait(700);
    shot("dualsense-rows");
    once("dualsense: menu closed", [] { setMenuOpen(false); });
    vinco::padfeel::Now calm, hunted, hurt, empty;
    hunted.stars = 3, hurt.health = 0.1f, empty.armed = true, empty.rounds = 0;
    addPadState("your colour, mint", calm, true);
    addPadState("wanted, red and blue", hunted, false);
    addPadState("badly hurt, red", hurt, false);
    takeCar("dualsense: into a car", true);
    wait(1000);
    addPadState("at the wheel, brake and accelerator push back", calm, true, [] { return vhx::padNow().driving; });
    leaveCar(true);
    once("dualsense: a gun", [] {
        if (!g_padTest.there) return;
        if (!playerHasWeapon(me(), kFireGun)) g_padTest.given = giveWeaponTo(me(), kFireGun);
        WEAPON::SET_CURRENT_PED_WEAPON(me(), kFireGun, TRUE, 0, FALSE, FALSE, 0);
    });
    wait(2500);
    addPadState("with a gun, the right trigger clicks", calm, true, [] { return vhx::padNow().armed; });
    addPadState("an empty magazine, soft", empty, false);
    once("dualsense: off", [] { press(kPadLight, 0), press(kPadTriggers, 0); });
    wait(1500);
    once("dualsense: end", [] {
        PadTest& p = g_padTest;
        VincoPadState s = {};
        if (vinco::has(&VincoHook::padFeel)) vinco::hook->padFeel(nullptr, 0, &s);
        const bool free = !p.there || (s.light == VINCO_PAD_IDLE && s.triggers == VINCO_PAD_IDLE);
        result(free ? PASS : FAIL, "DualSense: off again", padStateText());
        line(fmt("measure: M%d %s ", g_round.now ? g_round.now : 415, !p.there ? "open" : p.bad || !free ? "no" : "yes") + fmt("%d states went to the pad, %d did not; off again %d; ", p.good, p.bad, free) + padStateText());
        g_menuHow = p.there ? "answered" : "skipped";
        dualSenseEnd();
    });
}
}  // namespace vhrt
#undef VH_IN
