// Fast run and Run indoors. Included by menu.cpp before tickHeld().
//
// On foot the game moves you by the animation: a velocity is overwritten one frame later and the move rate stops at
// 1.15. What does carry a person along is a relative force of type 1 every frame; ACDevkit/Kerosene (MIT) measured
// about 0.8 m/s per unit of force on the ground. Same idea here: the force that holds the wanted speed is looked for
// while you run. Nothing is pushed in the air, in water, while climbing, down, or while something blocks the way.
struct RunPush {
    Ped ped;
    float extra = 0.f, ramp = 0.f, ground = 0.f, since = 99.f;
} g_runPush;
constexpr float kRunPerUnit = 0.8f, kRunMaxForce = 70.f;

float runSpeedOf(const Ped& p, Vector3* v) {
    *v = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, p, FALSE);  // GET_ENTITY_SPEED_VECTOR, world axes
    return std::sqrt(v->x * v->x + v->y * v->y);
}
// normal: the speed this pace has without help; target: the speed to hold.
void runPush(const Ped& p, float normal, float target, float dt) {
    RunPush& r = g_runPush;
    if (!(p == r.ped)) { r = RunPush{}; r.ped = p; }
    r.since += dt;
    Vector3 v{};
    const float speed = runSpeedOf(p, &v);
    const bool air = ENTITY::IS_ENTITY_IN_AIR(p) || PED::IS_PED_FALLING(p) || PED::IS_PED_JUMPING(p);
    if (air || !PED::IS_PED_ON_FOOT(p) || PED::IS_PED_RAGDOLL(p) || PED::IS_PED_SWIMMING(p) || PED::IS_PED_CLIMBING(p) ||
        PED::IS_PED_VAULTING(p) || PED::IS_PED_DIVING(p) || TASK::IS_PED_GETTING_UP(p) || S.noclip) {
        r.extra = r.ramp = 0.f;
        // Nothing brakes you in the air: take off what a last push added on the frame you left the ground.
        if (air && r.since < 0.6f && speed > r.ground + 0.5f) {
            const float k = r.ground / speed;
            ENTITY::SET_ENTITY_VELOCITY(p, vec(v.x * k, v.y * k, v.z));
        }
        return;
    }
    r.ground = std::min(speed, std::max(target, normal));
    if (normal <= 0.f || target <= normal || speed < normal * 0.5f) {  // standing, stopping or blocked
        r.extra = r.ramp = 0.f;
        return;
    }
    const float guess = (target - normal) / kRunPerUnit;
    // Corrected only once the first push had its effect, else it adds up while you still gain speed (x2.5 reached 24.9
    // instead of 17.5 m/s on 2026-12-17). Too fast: the push eases off at once.
    if (r.ramp >= 1.f) r.extra = std::clamp(r.extra + 1.5f * (target - speed) * dt / kRunPerUnit, -guess, kRunMaxForce);
    r.ramp = std::min(1.f, r.ramp + dt / 0.4f);
    const float ease = std::clamp(1.f - (speed - target) / (0.2f * target), 0.f, 1.f);
    const float force = std::clamp((guess + r.extra) * r.ramp * ease, 0.f, kRunMaxForce);
    if (force <= 0.f) return;
    const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(p);  // the way you move, seen from you: x right, y forward
    const float right = (v.x * f.y - v.y * f.x) / speed, ahead = (v.x * f.x + v.y * f.y) / speed;
    ENTITY::APPLY_FORCE_TO_ENTITY(p, 1, vec(right * force, ahead * force, 0.f), vec(0.f, 0.f, 0.f), 0, TRUE, TRUE, TRUE, FALSE, TRUE);
    r.since = 0.f;
}
float runPace(const Ped& p) {
    return TASK::IS_PED_SPRINTING(p) ? 7.0f : TASK::IS_PED_RUNNING(p) ? 4.5f : TASK::IS_PED_WALKING(p) ? 1.6f : 0.f;
}

// Run indoors: the cap is lifted every frame (a script may set it again every frame), and while Shift and a direction
// are held inside an interior the game is told that you go no slower than a sprint. Still walking after 0.6 s: pushed.
bool g_runMinSet = false;
ULONGLONG g_runInsideSince = 0;
int g_runInsideLogged = 0;  // the interior the result was logged for
// 2026-12-20, method Kerosene 0.14 (MIT, indoor_sprint.inl): ped config flag 535 makes the game use its Default
// movement profile, so the stick and the sprint key work indoors with the game's own run and sprint (no push). Set
// only while inside and only when the game had not set it itself; cleared again on leaving.
constexpr int kUseDefaultGait = 535;
Ped g_gaitHeld{};
int g_gaitReports = 0;
void gaitRelease() {
    const Ped p = g_gaitHeld;
    g_gaitHeld = Ped{};
    if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && PED::GET_PED_CONFIG_FLAG(p, kUseDefaultGait))
        PED::SET_PED_CONFIG_FLAG(p, kUseDefaultGait, FALSE);
}
void gaitApply(const Ped& p) {
    if (g_gaitHeld.valid() && g_gaitHeld != p) gaitRelease();
    if (g_gaitHeld.valid() || PED::GET_PED_CONFIG_FLAG(p, kUseDefaultGait)) return;  // the game's own flag stays the game's
    PED::SET_PED_CONFIG_FLAG(p, kUseDefaultGait, TRUE);
    const bool set = PED::GET_PED_CONFIG_FLAG(p, kUseDefaultGait) != FALSE;
    if (set) g_gaitHeld = p;
    if (g_gaitReports++ < 6)
        logLine(set ? "ViceMenu: run indoors: the game's default movement profile is on (flag 535)"
                    : "ViceMenu: run indoors: flag 535 not accepted - the push stays the method");
}
void runIndoorsRelease() {
    if (g_runMinSet && me().valid()) PED::_0xE15FC0E50D632A34(me());
    g_runMinSet = false;
    g_runInsideSince = 0;
    gaitRelease();
}
// True while it drives the speed itself (Fast run then leaves the push alone).
bool tickRunIndoors(const Ped& p, float dt) {
    const bool on = g_runIndoors && PED::IS_PED_ON_FOOT(p);
    const int inside = on ? INTERIOR::GET_INTERIOR_FROM_ENTITY(p) : 0;
    if (!inside || PED::IS_PED_DEAD_OR_DYING(p, TRUE) || PED::IS_PED_USING_ANY_SCENARIO(p, FALSE)) {
        if (g_runMinSet || g_gaitHeld.valid()) runIndoorsRelease();
        g_runInsideSince = 0;
        return false;
    }
    gaitApply(p);
    static const bool hasClearMax = nativeExists(0x213B0A1D34B279B2ull) != FALSE;
    static const bool hasMax = nativeExists(0xBD882D146BFE0D2Dull) != FALSE;
    static const bool hasMin = nativeExists(0x966C42A658E1B4E8ull) != FALSE && nativeExists(0xE15FC0E50D632A34ull) != FALSE;
    if (hasClearMax) PED::_0x213B0A1D34B279B2(p);
    if (hasMax) PED::SET_PED_MAX_MOVE_BLEND_RATIO(p, 3.0f);
    const bool held = keyDown(VK_SHIFT) && (keyDown('W') || keyDown('A') || keyDown('S') || keyDown('D')) &&
                      !PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX());
    if (!held) {
        if (g_runMinSet) PED::_0xE15FC0E50D632A34(p);
        g_runMinSet = false;
        g_runInsideSince = 0;
        return false;
    }
    if (hasMin) {
        PED::_0x966C42A658E1B4E8(p, 3.0f);
        g_runMinSet = true;
    }
    const ULONGLONG now = GetTickCount64();
    if (!g_runInsideSince) g_runInsideSince = now;
    Vector3 v{};
    const float speed = runSpeedOf(p, &v);
    static bool pushing = false;
    if (now - g_runInsideSince < 600) pushing = false;
    else if (!pushing && speed < 3.2f) pushing = true;
    if (now - g_runInsideSince > 2000 && inside != g_runInsideLogged) {
        g_runInsideLogged = inside;
        char b[160];
        snprintf(b, sizeof(b), "ViceMenu: run indoors: %.1f m/s in interior %d, %s (walk 1.6, run 4.5, sprint 7.0)", speed, inside,
                 pushing ? "pushed, the game kept walking" : "by the game's own running");
        logLine(b);
    }
    if (!pushing) return false;
    runPush(p, 1.6f, S.fastRun ? 4.5f * kRates[S.runRate] : 4.5f, dt);
    return true;
}
void tickRun(const Ped& p) {
    const float dt = std::clamp(MISC::GET_FRAME_TIME(), 0.f, 0.1f);
    if (tickRunIndoors(p, dt) || !S.fastRun) return;
    const float mult = kRates[S.runRate], pace = runPace(p);
    PED::SET_PED_MOVE_RATE_OVERRIDE(p, std::min(mult, 1.15f));
    runPush(p, pace, pace * mult, dt);
    // What it reaches, once per start of Fast run: the log answers "does it work".
    static float s_best = 0.f;
    static ULONGLONG s_since = 0;
    const ULONGLONG now = GetTickCount64();
    if (pace < 6.f) { s_since = 0; s_best = 0.f; return; }
    Vector3 v{};
    s_best = std::max(s_best, runSpeedOf(p, &v));
    if (!s_since) s_since = now;
    static int s_loggedRate = -1;
    if (now - s_since > 2500 && s_best > 5.f && s_loggedRate != S.runRate) {
        s_loggedRate = S.runRate;
        char b[128];
        snprintf(b, sizeof(b), "ViceMenu: fast run: sprint at x%.2f reaches %.1f m/s (normal 7.0)", mult, s_best);
        logLine(b);
    }
}
