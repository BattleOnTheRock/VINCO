// Release test, part "softdrive" (2026-12-28): "Smooth driving with the keyboard" on a quiet road, with real keys. The same drive each time, from a car
// that stands: W for 2.5 s, S for 0.8 s, then A for 0.8 s. First once to warm up and once with the row off, then W, S, A and D are tapped for the
// menu to learn them, then Medium and Strong. The menu is opened, and the row switched off, while a pedal and the wheel are on their way. Then once
// more with the row off. In every tick the game is asked how far each control is pushed. Wanted: the accelerator and the wheel take their time, the
// whole brake is there as quickly as without the row, the wheel is straight at once, and nothing is pushed any more half a second after the last key
// was let go, whatever ended it.
// The first time (782) this part let go of a key only when Windows said it was down. Windows says no for a key the menu keeps from the game, so W and
// A stayed down for the runs after it. Here the hook is asked for the real key.
// Included by release_test.inc after release_drive.inc, whose road and start it uses.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kSoftRow = "Handling" VH_IN "Smooth driving with the keyboard";
const char* const kSoftMission = "Handling" VH_IN "Smooth driving in missions too";
struct SoftTime {        // from the key to the control
    double ms = -1;      // -1: never
    int ticks = 0;       // one or two are as quick as it gets, however long the game stood in between
    void look(double now, bool there) { if (ms < 0) ++ticks, ms = there ? now : ms; }
};
struct SoftRun {
    SoftTime gas, wheel, straight, brake;  // to 95 %; straight: from letting go to below 10 %
    double fast = NAN, slowed = NAN;       // m/s after 2.5 s of W; how much less after 0.8 s of S
    int ticks = 0, holes = 0;              // ticks with W down after it had arrived, and those in which nothing was pushed
    bool stood = false;                    // the car stood, and nothing was pushed, before it began
    double left = NAN;                     // the most of all controls half a second after the last key was let go
};
enum SoftRuns { kSoftWarm, kSoftPlain, kSoftMedium, kSoftStrong, kSoftAgain, kSoftRuns };
struct SoftTest {
    bool on = false;
    SoftRun runs[kSoftRuns];
    double leftOff = NAN, leftMenu = NAN, leftOut = NAN;  // as `left`: the row switched off, the menu opened, out of the car
} g_softTest;
void softUp(BYTE vk) { if (keyDownRaw(vk)) putKey(vk, KEYEVENTF_KEYUP); }
void softAllUp() { for (const BYTE vk : {'W', 'S', 'A', 'D'}) softUp(vk); }
double softPushed(int control) { return std::fabs(static_cast<double>(PAD::GET_CONTROL_NORMAL(0, vhx::kSoftControls[control]))); }
double softMost() {
    double most = 0;
    for (int c = 0; c < vinco::softdrive::kControls; ++c) most = std::max(most, softPushed(c));
    return most;
}
std::string softProven() {
    std::string s;
    for (int k = 0; k < vinco::softdrive::kKeys; ++k) s += std::string(k ? " " : "") + "WSAD"[k] + (vhx::g_soft.smooth.proven(k) ? " 1" : " 0");
    return s;
}
void softDriveEnd() {  // however the run ends
    if (!g_softTest.on) return;
    g_softTest.on = false;
    softAllUp();
    putBack(kSoftRow), putBack(kSoftMission);
}
// Every 100 ms what the game reads and what it was given for that frame, in hundredths: accelerator, brake, wheel (left is below 0), and m/s.
class SoftStory {
public:
    void begin(const char* who) { who_ = who, text_.clear(), next_ = 0; }
    void look(ULONGLONG t) {
        namespace sd = vinco::softdrive;
        if (t < next_) return;
        next_ = t + 100;
        const auto pair = [](int c) { return fmt("%.0f/%.0f", 100.0 * static_cast<double>(PAD::GET_CONTROL_NORMAL(0, vhx::kSoftControls[c])), 100.0 * static_cast<double>(vhx::g_soft.before[c])); };
        text_ += fmt(" %llu:", t) + pair(sd::kAccelerate) + "," + pair(sd::kBrakes) + "," + pair(sd::kMoveLr) + fmt(",%.1f", static_cast<double>(vhgs::cruiseForward(g_car)));
        if (text_.size() > 480) tell();
    }
    void tell() {
        if (!text_.empty()) line("softdrive: " + who_ + ": ms:accelerator,brake,wheel read/given,m/s:" + text_);
        text_.clear();
    }

private:
    std::string who_, text_;
    ULONGLONG next_ = 0;
} g_softStory;
bool softInCar(const char* what) {
    if (g_car.valid() && myVehicle() == g_car) return true;
    softAllUp();
    result(SKIP, std::string("Smooth driving: ") + what, "not in the test's car");
    return false;
}
// True: it stands and nothing is pushed, for 300 ms. Rolls it still after two seconds, it is put back once more.
bool softStands(ULONGLONG t) {
    static ULONGLONG quiet = 0;
    static bool again = false;
    if (t == 0) quiet = 0, again = false, softAllUp(), driveToStart();
    if (t >= 2000 && !again) again = true, driveToStart();
    const bool still = t >= 800 && ENTITY::GET_ENTITY_SPEED(g_car) < 0.4f && softMost() < 0.05;
    if (!still) return quiet = 0, false;
    if (!quiet) quiet = t;
    return t - quiet >= 300;
}
void addSoftRun(int n, int strength, const char* what) {
    add(std::string("softdrive: ") + what, 16000, [n, strength, what](ULONGLONG t) {
        namespace sd = vinco::softdrive;
        static ULONGLONG since = 0;
        static bool came = false;
        static double before = 0;
        SoftRun& r = g_softTest.runs[n];
        if (!softInCar(what)) return true;
        if (t == 0) r = {}, g_phase = 0, came = false, setMenuOpen(false), press(kSoftRow, strength), g_softStory.begin(what);
        if (!g_phase) {
            r.stood = softStands(t);
            if (!r.stood && t < 4500) return false;
            return tapKey('W'), g_phase = 1, since = t, false;
        }
        const double ms = static_cast<double>(t - since);
        g_softStory.look(t);
        switch (g_phase) {
            case 1: {
                const double gas = softPushed(sd::kAccelerate);
                came = came || gas > 0.2;
                if (came) ++r.ticks, r.holes += gas < 0.1;
                r.gas.look(ms, gas >= 0.95);
                if (ms < 2500) return false;
                r.fast = static_cast<double>(ENTITY::GET_ENTITY_SPEED(g_car)), before = static_cast<double>(vhgs::cruiseForward(g_car));
                return softUp('W'), tapKey('S'), g_phase = 2, since = t, false;
            }
            case 2:
                r.brake.look(ms, softPushed(sd::kBrakes) >= 0.95);
                if (ms < 800) return false;
                r.slowed = before - static_cast<double>(vhgs::cruiseForward(g_car));
                return softUp('S'), g_phase = 3, since = t, false;
            case 3:
                if (ms < 500) return false;
                return tapKey('A'), g_phase = 4, since = t, false;
            case 4:
                r.wheel.look(ms, softPushed(sd::kMoveLr) >= 0.95);
                if (ms < 800) return false;
                return softUp('A'), g_phase = 5, since = t, false;
            default:
                r.straight.look(ms, softPushed(sd::kMoveLr) < 0.1);
                if (ms < 500) return false;
        }
        r.left = softMost();
        g_softStory.tell();
        const sd::Looks& l = vhx::g_soft.smooth.looks();
        line(fmt("softdrive: %s: the accelerator is down after %.0f ms (%d ticks), the brake after %.0f (%d), the wheel turned after %.0f (%d), straight again after %.0f (%d); %.1f m/s after 2.5 s, %.1f less after 0.8 s of braking; "
                 "%d of %d ticks without the accelerator; %s before it began; without a key %.2f is left",
                 what, r.gas.ms, r.gas.ticks, r.brake.ms, r.brake.ticks, r.wheel.ms, r.wheel.ticks, r.straight.ms, r.straight.ticks, r.fast, r.slowed, r.holes, r.ticks, r.stood ? "it stood" : "it did NOT stand", r.left));
        line(fmt("softdrive: %s: proven %s, given up %d, not found %u of %u in the next frame; behind a frame without a tick still there %u of %u; %.0f %% of the ticks behind such a frame", what, softProven().c_str(),
                 vhx::g_soft.smooth.watch().failed(), l.late, l.looked, l.stood, l.afterGap, 100.0 * static_cast<double>(vhx::g_soft.smooth.gaps().share())));
        driveToStart();
        return true;
    });
}
// Each key 300 ms down and 400 up, from standing: the menu sees what it does. What is not known then is tapped once more.
void addSoftLearn() {
    add("softdrive: the keys, once each", 14000, [](ULONGLONG t) {
        static int key = 0, round = 0;
        static ULONGLONG since = 0;
        static bool down = false;
        if (!softInCar("the keys")) return true;
        if (t == 0) g_phase = 0, key = round = 0, down = false, press(kSoftRow, 2);
        if (!g_phase) {
            if (!softStands(t) && t < 4500) return false;
            return g_phase = 1, since = t, false;
        }
        if (down) {
            if (t - since < 300) return false;
            return softUp("WSAD"[key]), down = false, ++key, since = t, false;
        }
        if (t - since < 400) return false;
        while (key < vinco::softdrive::kKeys && round && vhx::g_soft.smooth.proven(key)) ++key;
        if (key < vinco::softdrive::kKeys) return tapKey("WSAD"[key]), down = true, since = t, false;
        if (!round++) return key = 0, false;
        line("softdrive: the keys: proven " + softProven());
        return true;
    });
}
// What is left when a pedal and the wheel are on their way and something else ends it. 0: the row is switched off, 1: the menu is opened.
void addSoftStop(int how, const char* what) {
    add(std::string("softdrive: ") + what, 9000, [how, what](ULONGLONG t) {
        static ULONGLONG since = 0;
        double& left = how ? g_softTest.leftMenu : g_softTest.leftOff;
        if (!softInCar(what)) return true;
        if (t == 0) left = NAN, g_phase = 0, press(kSoftRow, 3), g_softStory.begin(what);
        if (!g_phase) {
            if (!softStands(t) && t < 4500) return false;
            return tapKey('W'), tapKey('A'), g_phase = 1, since = t, false;
        }
        g_softStory.look(t);
        if (g_phase == 1) {
            if (t - since < 350) return false;
            if (how) setMenuOpen(true);
            else press(kSoftRow, 0);
            return g_phase = 2, since = t, false;
        }
        if (g_phase == 2) {  // with the menu open the keys may stay down: the game gets none of them
            if (how ? t - since < 400 : t - since < 100) return false;
            if (how) left = softMost();
            return softUp('W'), softUp('A'), g_phase = 3, since = t, false;
        }
        if (t - since < 400) return false;
        left = std::isfinite(left) ? std::max(left, softMost()) : softMost();
        if (how) setMenuOpen(false);
        g_softStory.tell();
        driveToStart();
        return true;
    });
}
void addSoftDrive() {
    if (rehearsal()) return once("softdrive", [] { result(SKIP, "Smooth driving", "only in the game"), g_menuHow = "skipped"; });
    quietPlace();
    takeCar("softdrive: into a car", true);
    wait(1500);
    once("softdrive: begin", [] { g_softTest = {}, g_softTest.on = true, setMenuOpen(false), press(kSoftMission, 1), driveFindRoad("softdrive"); });
    addSoftRun(kSoftWarm, 0, "off, to warm up");  // the first start after getting in is slow (release_drive.inc)
    addSoftRun(kSoftPlain, 0, "off");
    addSoftLearn();
    addSoftRun(kSoftMedium, 2, "Medium");
    addSoftRun(kSoftStrong, 3, "Strong");
    addSoftStop(1, "the menu opened on the way");
    addSoftStop(0, "switched off on the way");
    addSoftRun(kSoftAgain, 0, "off again");
    leaveCar(false);
    once("softdrive: out of the car", [] { g_softTest.leftOut = softMost(); });
    leaveCar(true);
    once("softdrive: end", [] {
        const SoftTest d = g_softTest;
        const int failed = vhx::g_soft.smooth.watch().failed();
        softDriveEnd();
        const SoftRun &plain = d.runs[kSoftPlain], &medium = d.runs[kSoftMedium], &strong = d.runs[kSoftStrong], &again = d.runs[kSoftAgain];
        const bool known = plain.gas.ms >= 0 && plain.brake.ms >= 0 && plain.stood && medium.stood && strong.stood && std::isfinite(plain.fast) && plain.fast > 2.0;
        const auto quick = [](const SoftTime& now, const SoftTime& was) { return now.ms >= 0 && (now.ms < was.ms + 60 || now.ticks <= 2); };  // two ticks: the game stood, not the key
        const bool grows = medium.gas.ms > plain.gas.ms + 300 && strong.gas.ms > medium.gas.ms + 200 && medium.wheel.ms > plain.wheel.ms + 100 && strong.wheel.ms > medium.wheel.ms;
        const bool brakes = quick(medium.brake, plain.brake) && quick(strong.brake, plain.brake);
        const bool direct = quick(medium.straight, plain.straight) && quick(strong.straight, plain.straight);
        const bool drives = medium.fast > plain.fast * 0.5 && strong.fast > plain.fast * 0.4, back = quick(again.gas, plain.gas);
        double left = 0;
        bool all = true;
        std::string where;
        const auto stays = [&](const char* what, double v) {
            all = all && std::isfinite(v);
            if (std::isfinite(v)) left = std::max(left, v);
            where += std::string(where.empty() ? "" : ", ") + what + fmt(" %.2f", v);
        };
        stays("off", plain.left), stays("Medium", medium.left), stays("Strong", strong.left), stays("off again", again.left);
        stays("switched off", d.leftOff), stays("menu open", d.leftMenu), stays("out of the car", d.leftOut);
        const bool clean = left < 0.05;
        result(!clean ? FAIL : all ? PASS : LOOK, "Smooth driving: without a key nothing stays pushed", where);
        if (known) {
            result(grows ? PASS : FAIL, "Smooth driving: pedal and wheel take their time", fmt("accelerator %.0f, %.0f, %.0f ms; wheel %.0f, %.0f, %.0f ms (off, Medium, Strong)", plain.gas.ms, medium.gas.ms, strong.gas.ms, plain.wheel.ms, medium.wheel.ms, strong.wheel.ms));
            result(brakes ? PASS : FAIL, "Smooth driving: the whole brake is never late", fmt("%.0f, %.0f, %.0f ms in %d, %d, %d ticks", plain.brake.ms, medium.brake.ms, strong.brake.ms, plain.brake.ticks, medium.brake.ticks, strong.brake.ticks));
            result(direct ? PASS : FAIL, "Smooth driving: the wheel is let go at once", fmt("%.0f, %.0f, %.0f ms", plain.straight.ms, medium.straight.ms, strong.straight.ms));
            result(drives && !failed ? PASS : FAIL, "Smooth driving: the car drives", fmt("%.1f, %.1f, %.1f m/s, braked by %.1f, %.1f, %.1f; the game did not take it %d times", plain.fast, medium.fast, strong.fast, plain.slowed, medium.slowed, strong.slowed, failed));
            result(medium.holes * 20 <= medium.ticks ? PASS : LOOK, "Smooth driving: without gaps", fmt("%d of %d ticks, Strong %d of %d", medium.holes, medium.ticks, strong.holes, strong.ticks));
            result(back ? PASS : FAIL, "Smooth driving: off, all is as before", fmt("%.0f ms in %d ticks", again.gas.ms, again.gas.ticks));
        } else line("softdrive: nothing to compare: the car did not stand at the beginning, or did not drive with the row off");
        line(fmt("measure: M%d %s accelerator ms %.0f/%.0f/%.0f, wheel %.0f/%.0f/%.0f, brake %.0f/%.0f/%.0f (off/Medium/Strong), gaps %d of %d, not taken %d times, left without a key %.2f", g_round.now ? g_round.now : 782,
                 !clean ? "no" : !known || !all ? "open" : grows && brakes && direct && drives && back && !failed ? "yes" : "no", plain.gas.ms, medium.gas.ms, strong.gas.ms, plain.wheel.ms, medium.wheel.ms, strong.wheel.ms, plain.brake.ms,
                 medium.brake.ms, strong.brake.ms, medium.holes, medium.ticks, failed, left));
        g_menuHow = known ? "answered" : "skipped";
    });
}
}  // namespace vhrt
#undef VH_IN
