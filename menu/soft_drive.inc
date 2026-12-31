// Smooth driving with the keyboard: rules in soft_drive_core.h. Included by extra_rows.inc, inside vhx. In testing. What is known:
//   W, S, A, D   the real keys reach the car: the release test drives with them
//   keep a key   the hook hides it where the game asks Windows for keys, as it does with all of them while the menu is open. It hides it from
//                everybody in this process who asks Windows, ours too: whoever wants to know the real key asks keyDownRaw
//   give a value SET_CONTROL_VALUE_NEXT_FRAME arrives at the pedals and at the wheel (question 782, 2026-12-28: 474 of 515 looks) and counts for one
//                frame. A tick is all we have, and some frames pass without one; more often than that needs a function of the hook
//   the names    are in the game's table of names. Which of them a key moves the game says itself (Proof)
// Every tick asks anew: without a tick the keys are the game's again after half a second at most, whatever happens to us.
namespace pedals = vinco::softdrive;
int g_softDrive = 0;
bool g_softInMissions = false;
struct SoftDrive {
    pedals::Smooth smooth;
    Vehicle car;
    bool road = false, told = false;          // the car is one for the road; it was said that too many frames are missing
    float before[pedals::kControls] = {}, given[pedals::kControls] = {};  // in the tick before, and now (release test)
    ULONGLONG at = 0;
    int frame = 0;
} g_soft;
const int kSoftKeys[pedals::kKeys] = {'W', 'S', 'A', 'D'};
const Hash kSoftControls[pedals::kControls] = {joaat("INPUT_VEH_ACCELERATE"), joaat("INPUT_VEH_CAR_ACCELERATE"), joaat("INPUT_VEH_BRAKE"),
                                               joaat("INPUT_VEH_MOVE_LR"),    joaat("INPUT_VEH_MOVE_LEFT_ONLY"), joaat("INPUT_VEH_MOVE_RIGHT_ONLY")};
bool softSteers() { return g_soft.smooth.steers(); }  // A or D is down but kept from everybody who asks Windows
// Why the keys are the game's own now; null: they are ours.
const char* softRests() {
    if (g_open || !gameInFront() || !vhgs::playing() || vhgs::worldStands()) return "you do not play";
    if (!vinco::has(&VincoHook::blockKey)) return "the hook cannot keep a key";
    if (g_soft.smooth.watch().gaveUp()) return "the game does not take it";
    const Vehicle v = vhgs::wheelNow();
    if (!vhgs::cruiseDrives(v)) return "not at the wheel";
    if (!(v == g_soft.car)) g_soft.car = v, g_soft.road = roadVehicle(ENTITY::GET_ENTITY_MODEL(v));
    if (!g_soft.road) return "not a car or a motorbike";
    if (vhgs::g_cruise.on || vinco::autodrive::way() != vinco::autodrive::Way::none || vinco::autodrive::held().you.valid()) return "something else drives";
    if (g_noclipHeld.valid() || vhphoneui::g_phone.isOpen()) return "the keys have another job";
    if (vhpad::inUse()) return "you play with the pad";
    if (!g_softInMissions && vhgs::missionRuns() != 0) return "a mission";  // also when the game does not say
    return nullptr;
}
void softForget() { g_soft.smooth.changed(g_softDrive), g_soft.told = false; }  // the row was changed
void softTick() {
    SoftDrive& s = g_soft;
    pedals::In in;
    in.strength = g_softDrive, in.rests = g_softDrive <= 0 || softRests() != nullptr;
    if (in.rests) s.at = 0;
    else {
        const ULONGLONG now = GetTickCount64();
        const int frame = MISC::GET_FRAME_COUNT();
        in.seconds = s.at ? static_cast<float>(now - s.at) / 1000.f : 0.f, in.frames = s.at ? frame - s.frame : 1;
        s.at = now, s.frame = frame;
        for (int k = 0; k < pedals::kKeys; ++k) in.hands.down[k] = keyDownRaw(kSoftKeys[k]);
        for (int c = 0; c < pedals::kControls; ++c) in.reads[c] = PAD::GET_CONTROL_NORMAL(0, kSoftControls[c]);
        in.forward = vhgs::cruiseForward(s.car), in.speed = ENTITY::GET_ENTITY_SPEED(s.car);
    }
    const pedals::Out out = s.smooth.step(in);
    for (int k = 0; k < pedals::kKeys; ++k) if (out.keep[k]) vinco::hook->blockKey(kSoftKeys[k]);
    for (int c = 0; c < pedals::kControls; ++c) {
        s.before[c] = std::exchange(s.given[c], out.value[c]);
        if (out.give[c]) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, kSoftControls[c], out.value[c]);  // also a 0: it takes back what was given
    }
    if (out.said == pedals::kNotTaken || out.said == pedals::kGaveUp) logLine(("VINCO: smooth driving: the game does not take what it is given (try " + std::to_string(s.smooth.watch().failed()) + "), the keys count again").c_str());
    if (out.said == pedals::kGaveUp) notify("Smooth driving: the game does not take it here, the keys work as always");
    if (out.said == pedals::kTooManyGaps) {
        logLine(("VINCO: smooth driving: " + std::to_string(static_cast<int>(s.smooth.gaps().share() * 100.f)) + " % of the ticks come after a frame without one, the keys count until that is better").c_str());
        if (!std::exchange(s.told, true)) notify("Smooth driving: the menu misses too many frames of the game, so the keys work as always for now");
    }
}
const bool g_softForgets = vinco::forgetAtLoad([] { g_soft.car = {}, g_soft.smooth.loaded(); });
