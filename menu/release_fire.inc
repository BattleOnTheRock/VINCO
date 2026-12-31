// Release test, part "fire" (2026-12-26): do the fire modes give one and three shots a pull? A submachine gun (Vom Feuer VF5) is put into your hand on
// a quiet road and fired with the real mouse button, since the game does not shoot at a control that a native sets. The rounds that go out of the
// magazine are counted, not the shots the hook has seen; those stand beside them. Each case waits for a full magazine. "slow frames": every tick of
// the menu waits 90 ms, so the game's frames get at least that long. A gun the test has given goes again. Included by release_test.inc last.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
struct FireTest { bool on = false, given = false; vinco::firemode::Mode own = vinco::firemode::Mode::automatic; int good = 0, bad = 0, open = 0; std::string bads, locks; uint32_t ammoKind = 0; int ammo = -1; } g_fireTest;
constexpr uint32_t kFireGun = 0x9B877501;  // Vom Feuer VF5
const char* const kFireRow = "Weapons" VH_IN "Fire modes";
const char* const kFireNext = "Weapons" VH_IN "Next fire mode";
const char* const kFireMission = "Weapons" VH_IN "Fire modes in missions too";
const char* const kFireAmmo = "Weapons" VH_IN "Infinite reserve ammo";
const char* const kCrossRow = "View" VH_IN "Crosshair";
const char* const kCrossLook = "View" VH_IN "Crosshair look";
const char* const kCrossSize = "View" VH_IN "Crosshair size";
void fireEnd() {  // however the run ends
    if (!g_fireTest.on) return;
    g_fireTest.on = false;
    blockGameInputFor(0, 0);
    handHolds(0), freeKey('R');
    vhx::g_fireMemory.set(kFireGun, g_fireTest.own);  // the file was never written with the test's
    for (const char* row : {kFireRow, kFireMission, kFireAmmo, kCrossRow, kCrossLook, kCrossSize}) putBack(row);
    if (!me().valid()) return;
    if (g_fireTest.ammo >= 0) WEAPON::SET_PED_AMMO_BY_TYPE(me(), g_fireTest.ammoKind, std::exchange(g_fireTest.ammo, -1), 0xBC9403C8u);
    bareHands();
    if (std::exchange(g_fireTest.given, false)) line("fire modes: the gun of the test goes: " + bagTake(kFireGun, 1));
}
int roundsIn() { return vhgs::g_wp.at = 0, vhgs::weaponRead(), vhgs::g_wp.key == kFireGun && !vhgs::g_wp.reloading ? vhgs::g_wp.clip : -1; }
// The magazine as it is, also while the gun is reloaded: every step down is a round that went out.
struct RoundsOut {
    int last = -1, out = 0, signs = 0;  // signs: ticks in which the game says that you shoot
    float least = 1e6f;                 // the shortest time since the last shot that it gave
    void look() {
        vhgs::g_wp.at = 0, vhgs::weaponRead();
        const int clip = vhgs::g_wp.key == kFireGun ? vhgs::g_wp.clip : -1;
        if (clip >= 0 && last > clip) out += last - clip;
        if (clip >= 0) last = clip;
        signs += PED::IS_PED_SHOOTING(me()) != FALSE;
        least = std::min(least, PED::TIME_SINCE_PED_LAST_SHOT(me()));
    }
};
// The task alone did not reload on 2026-12-27: three ways in turn, and the one that worked comes first from then on.
int g_reloadWay = 0;
void askReload(int turn) {
    const int way = (g_reloadWay + turn) % 3;
    if (way == 0) TASK::TASK_RELOAD_WEAPON(me(), TRUE);
    else if (way == 1) WEAPON::MAKE_PED_RELOAD(me());
    else tapKey('R');
    line(fmt("fire modes: reload asked, way %d (0 task, 1 the game's own call, 2 the key R)", way));
}
// Pulls the trigger so many times for so long each, with a rest in between. least, most: rounds that may go out in all of them.
void addPulls(const char* name, vinco::firemode::Mode mode, int pulls, int holdMs, int restMs, int least, int most, bool slow = false) {
    static ULONGLONG from = 0, asked = 0, ready = 0;
    static int turns = 0;               // asked: when the last reload was asked for; ready: since when enough is in the magazine
    static RoundsOut seen;
    static int full = -1;
    const ULONGLONG ms = static_cast<ULONGLONG>(pulls) * static_cast<ULONGLONG>(holdMs + restMs);
    add(std::string("fire modes: ") + name, 15000 + ms, [=](ULONGLONG t) {
        if (t == 0) from = asked = ready = 0, turns = 0, full = -1, vhx::g_fireMemory.set(kFireGun, mode);
        const std::string row = std::string("Fire modes: ") + name;
        if (!from) {  // the gun in the hand, aimed, and enough in it
            full = roundsIn();
            const bool enough = full >= 20;
            handHolds(enough ? 2 : 0);  // who aims does not reload: on 2026-12-27 it stayed at 17 rounds for all the tests after the first
            if (asked && t > asked + 150) freeKey('R');
            if (t > 12000) return handHolds(0), ++g_fireTest.open, result(SKIP, row, fmt("the gun was not ready: %d in the magazine, weapon %08X", full, vhgs::g_wp.key)), true;
            if (!enough) ready = 0;
            else if (!ready) {
                ready = t + 1;
                if (turns) g_reloadWay = (g_reloadWay + turns - 1) % 3, turns = 0;
            }
            if (t < 1500 || !enough || t - ready < 800) {
                if (!enough && full >= 0 && (!asked || t - asked > 3000)) askReload(turns++), asked = t + 1;
                return false;
            }
            from = t + 1, seen = {}, seen.last = full;
        }
        const ULONGLONG on = t + 1 - from, one = static_cast<ULONGLONG>(holdMs + restMs);
        if (slow) Sleep(90);
        seen.look();
        handHolds(on < ms && on % one < static_cast<ULONGLONG>(holdMs) ? 3 : 2);
        if (on < ms + 900) return false;
        handHolds(0);
        const VincoShots s = vhx::fireLimit(0);
        const int out = seen.last < 0 ? -1 : seen.out;
        const std::string says = fmt("; the game says shooting in %d ticks, shortest time since a shot %.3f", seen.signs, static_cast<double>(seen.least));
        const bool good = out >= least && out <= most;
        ++(out < 0 ? g_fireTest.open : good ? g_fireTest.good : g_fireTest.bad);
        if (out >= 0 && !good) g_fireTest.bads += (g_fireTest.bads.empty() ? "" : ", ") + std::string(name) + fmt(" %d", out);
        result(out < 0 ? LOOK : good ? PASS : FAIL, row, fmt("%d pulls of %d ms: %d rounds out, expected %d to %d; the hook has seen %u pulls so far and %u shots in the last one", pulls, holdMs, out, least, most, s.pulls, s.shots) + says);
        return true;
    });
}
// The trigger stays pressed the whole time, and the lock begins in the middle of it, as a fire mode needs it. DISABLE_PLAYER_FIRING did nothing on
// 2026-12-28. Read in the game: it shuts only the first of these three controls and the one for vehicles, and the game has a second one it may fire by.
constexpr uint32_t kFireControls[] = {0x07CE1E61, 0xF40AB198, 0xFEFAB9B4};
void shut(uint32_t control, bool related) { vh::invoke<void>(0xF863094301664992ull, 0, control, related ? TRUE : FALSE); }  // DISABLE_CONTROL_ACTION
void addLock(const char* name, void (*lock)(), bool locks = true) {
    constexpr ULONGLONG kFree = 500, kFalls = 150, kShut = 1000;  // ms before the lock; for a round that is on its way; with it
    static ULONGLONG from = 0, asked = 0, ready = 0;
    static int turns = 0, before = 0, ticks[2] = {}, aimed[2] = {}, pressed[2][3] = {};
    static bool begun = false;
    static RoundsOut seen;
    add(std::string("fire lock: ") + name, 17000, [=](ULONGLONG t) {
        if (t == 0) from = asked = ready = 0, turns = 0, vhx::g_fireMemory.set(kFireGun, vinco::firemode::Mode::automatic);
        const std::string row = std::string("Fire lock: ") + name;
        if (!from) {  // the same start as for the pulls
            const int full = roundsIn();
            const bool enough = full >= 20;
            handHolds(enough ? 2 : 0);
            if (asked && t > asked + 150) freeKey('R');
            if (t > 12000) return handHolds(0), result(SKIP, row, fmt("the gun was not ready: %d in the magazine, weapon %08X", full, vhgs::g_wp.key)), true;
            if (!enough) ready = 0;
            else if (!ready) {
                ready = t + 1;
                if (turns) g_reloadWay = (g_reloadWay + turns - 1) % 3, turns = 0;
            }
            if (t < 1500 || !enough || t - ready < 800) {
                if (!enough && full >= 0 && (!asked || t - asked > 3000)) askReload(turns++), asked = t + 1;
                return false;
            }
            from = t + 1, seen = {}, seen.last = full, before = 0, begun = false;
            for (int i = 0; i < 2; ++i) { ticks[i] = aimed[i] = 0; for (int& p : pressed[i]) p = 0; }
        }
        const ULONGLONG on = t + 1 - from, end = kFree + kFalls + kShut;
        seen.look();
        if (on < end) {
            const int part = on < kFree ? 0 : 1;
            if (on < kFree + kFalls) before = seen.out;
            ++ticks[part], aimed[part] += vh::invoke<BOOL>(0xB41E31626C906982ull, vh::invoke<int>(0x26A8372BB81C7A4Full)) != FALSE;  // IS_PLAYER_FREE_AIMING
            for (int i = 0; i < 3; ++i) pressed[part][i] += vh::invoke<BOOL>(0x6A8DA5B50C5DE432ull, 0, kFireControls[i]) != FALSE;  // IS_CONTROL_PRESSED
            if (part) lock(), begun = true;
            handHolds(3);
            return false;
        }
        if (std::exchange(begun, false)) blockGameInputFor(0, 0);
        handHolds(0);
        if (on < end + 700) return false;
        const int after = seen.out - before;
        const bool sure = before >= 2 && seen.last >= 0;
        if (locks && sure && after <= 1) g_fireTest.locks += (g_fireTest.locks.empty() ? "" : ", ") + std::string(name);
        result(LOOK, row, fmt("%d rounds before the lock, %d in %d ms with it", before, after, static_cast<int>(kShut)) + (!sure ? ": says nothing, too few before it" : !locks ? " (nothing asked)" : after <= 1 ? ": it locks" : ": it does not lock") +
            fmt("; free, then locked: ticks %d, %d; aiming %d, %d; pressed 07CE1E61 %d, %d; F40AB198 %d, %d; FEFAB9B4 %d, %d", ticks[0], ticks[1], aimed[0], aimed[1], pressed[0][0], pressed[1][0], pressed[0][1], pressed[1][1], pressed[0][2], pressed[1][2]));
        return true;
    });
}
// The menu's own crosshair is drawn only while you aim, so the pictures of its rows never showed it: here the gun is in the hand. The first picture
// waits until the game says that you aim; without that no other is taken. The game draws its own at the same place, as the picture "off" shows.
void addCrosshair() {
    static bool aims = false;
    static int good = 0, pictures = 0;
    once("crosshair: begin", [] { aims = true, good = pictures = 0; });
    struct View { const char* name; int row, look, size; };
    for (const View v : {View{"dot", 2, 0, 1}, View{"cross", 2, 1, 1}, View{"cross and dot", 2, 2, 1}, View{"circle and dot", 2, 3, 1}, View{"cross and dot, small", 2, 2, 0}, View{"cross and dot, large", 2, 2, 2}, View{"off", 0, 2, 1}}) {
        add(std::string("crosshair: ") + v.name, 8000, [v](ULONGLONG t) {
            static ULONGLONG since = 0;
            static int step = 1;
            static bool set = false, all = false;
            if (!aims) return true;
            handHolds(2);
            if (t == 0) since = 0, step = 1, all = true, set = press(kCrossRow, v.row) && press(kCrossLook, v.look) && press(kCrossSize, v.size);
            if (!set) return aims = false, result(FAIL, "Crosshair while you aim", "one of its three rows is not there"), true;
            const bool now = PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX()) != FALSE;
            if (!since) {
                if (now) since = t + 1;
                else if (t > 3500) return aims = false, result(SKIP, "Crosshair while you aim", fmt("the game does not say that you aim, after 3.5 s with the right mouse button held; weapon %08X, %d pictures before", (vhgs::g_wp.at = 0, vhgs::weaponRead(), vhgs::g_wp.key), pictures)), true;
                return false;
            }
            const ULONGLONG on = t + 1 - since;
            if (on < 350) return false;  // the camera goes to the shoulder
            all = all && now;
            if (!snap(std::string("crosshair-") + v.name, on - 350, step)) return false;
            ++pictures, good += all;
            if (!all) line(std::string("crosshair: ") + v.name + ": you did not aim all the time, the picture may show nothing");
            return true;
        });
    }
    once("crosshair: end", [] {
        handHolds(0);
        for (const char* row : {kCrossRow, kCrossLook, kCrossSize}) putBack(row);
        if (aims) result(LOOK, "Crosshair while you aim", fmt("%d pictures crosshair-..., %d of them aiming all the time: four looks, small and large in the middle of the screen, and none of ours on \"off\"", pictures, good));
    });
}
void addFire() {
    if (rehearsal() || !roundOn()) return once("fire modes", [] { result(SKIP, "Fire modes", "only as a question of a round: the mouse has to be pressed"); });
    quietPlace();
    once("fire modes: begin", [] {
        g_fireTest = {}, g_fireTest.on = true, setMenuOpen(false);
        vhx::fireRead();
        g_fireTest.own = vhx::g_fireMemory.of(kFireGun);
        if (!playerHasWeapon(me(), kFireGun)) g_fireTest.given = giveWeaponTo(me(), kFireGun);
        press(kFireRow, 1), press(kFireMission, 1), press(kFireAmmo, 1);  // about 40 rounds go out, and the magazine must still empty
    });
    wait(1500);
    once("fire modes: the gun", [] {
        WEAPON::SET_CURRENT_PED_WEAPON(me(), kFireGun, TRUE, 0, FALSE, FALSE, 0);
        const auto kind = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(me(), kFireGun);  // rounds to reload with, given back at the end
        const int has = kind ? WEAPON::GET_PED_AMMO_BY_TYPE(me(), kind) : -1;
        if (has >= 0 && has < 240) g_fireTest.ammoKind = kind, g_fireTest.ammo = has, WEAPON::SET_PED_AMMO_BY_TYPE(me(), kind, 240, 0xBC9403C8u);
        line(fmt("fire modes: rounds of this kind before the test: %d", has));
    });
    wait(2500);
    once("fire modes: which guns", [] {
        const int clip = roundsIn();
        result(vhx::firesOn(kFireGun) && !vhx::firesOn(kTestPistol) ? PASS : FAIL, "Fire modes: which guns have them", fmt("submachine gun %d, pistol %d; %d in the magazine; hook %d", vhx::firesOn(kFireGun), vhx::firesOn(kTestPistol), clip, vhx::fireCan()));
        for (int i = 0; i < 3; ++i) press(kFireNext);  // once round: it stands as before
        result(vhx::g_fireMemory.of(kFireGun) == g_fireTest.own ? PASS : FAIL, "Fire modes: the row goes round", "three times");
    });
    wait(400);
    shot("fire-mode-notice");
    using M = vinco::firemode::Mode;
    addPulls("automatic, held", M::automatic, 1, 1000, 300, 5, 40);
    addPulls("single, held", M::single, 2, 1200, 400, 2, 2);
    addPulls("single, clicked", M::single, 6, 80, 220, 6, 6);
    addPulls("burst, held", M::burst, 2, 1200, 400, 6, 6);
    addPulls("single, slow frames", M::single, 2, 1500, 600, 2, 2, true);
    addPulls("burst, slow frames", M::burst, 2, 1500, 600, 6, 6, true);
    // Which lock really stops a trigger that stays pressed: the controls one by one, together, and the mouse button kept from the game.
    addLock("nothing asked", [] {}, false);
    addLock("attack and what belongs to it", [] { shut(kFireControls[0], true); });
    addLock("the second fire control", [] { shut(kFireControls[1], false); });
    addLock("the third fire control", [] { shut(kFireControls[2], false); });
    addLock("all three", [] { for (const uint32_t c : kFireControls) shut(c, false); });
    addLock("all three and what belongs to them", [] { for (const uint32_t c : kFireControls) shut(c, true); });
    addLock("the mouse button kept from the game", [] { blockGameInputFor(VH_BLOCK_LEFT_CLICK, 200); });
    addLock("nothing asked, at the end", [] {}, false);
    shot("fire-mode-gun");
    addCrosshair();
    once("fire modes: end", [] {
        const FireTest f = g_fireTest;
        fireEnd();
        line(fmt("measure: M%d %s %d cases as expected, %d not, %d not measured", g_round.now ? g_round.now : 398, f.bad ? "no" : f.good >= 5 ? "yes" : "open", f.good, f.bad, f.open) + (f.bads.empty() ? "" : "; rounds out: " + f.bads) + "; locks that work: " + (f.locks.empty() ? "none" : f.locks));
        g_menuHow = f.bad || f.good >= 5 ? "answered" : f.good ? "unclear" : "skipped";
    });
}
}  // namespace vhrt
#undef VH_IN
