// Character height (2026-12-22, [Lab]). Included by menu.cpp inside its namespace; the row is on Player & Vitals.
//
// No native sets it: of the 6,829 handlers of build 1794606036 only _GET_PED_HEIGHT (0x8DEE048BE2B6E330) reads it, as
// the model's own height times a scale that every person carries. The game itself changes that scale (tags in its
// animations, some vehicles while you get in) through one function, which is what this row calls: the person's body
// component, the scale, and the seconds of the change. It also moves the collision shape and the camera's idea of the
// person along. The way there is the one the game's own handlers go: take the scripts' lock, turn the entity into the
// person, look the component up, call, give the lock back. The first bytes of every function are compared before the
// first call (game/first_bytes.h); a fault gives the lock back and switches the row off for the session. What it looks
// like in the game is still to be seen.
namespace vhheight {
constexpr uint64_t kRvaLock = 0x0AAD44E0;  // the lock itself, first argument of the two functions
constexpr uint32_t kRvaTake = 0x00004B40, kRvaGive = 0x04D9DAB0, kRvaPerson = 0x0526E340, kRvaBody = 0x04E726B0,
                   kRvaScaleNow = 0x0522CF70, kRvaSetScale = 0x02968BA0, kRvaApply = 0x02968910, kRvaClear = 0x02968D40;
constexpr uint64_t kPersonId = 0x9C;  // person -> the id its components are looked up with
constexpr uint32_t kFunctions[] = {kRvaTake, kRvaGive, kRvaPerson, kRvaBody, kRvaScaleNow, kRvaSetScale, kRvaApply, kRvaClear};
constexpr int kLowest = 80, kStep = 2, kSteps = 26, kOwn = 10;  // 80 to 130 % in steps of two; kOwn is 100 %, nothing changed
int percent(int pick) { return kLowest + kStep * std::clamp(pick, 0, kSteps - 1); }
std::vector<std::string> names() {
    std::vector<std::string> o;
    for (int i = 0; i < kSteps; ++i) o.push_back(i == kOwn ? "Your own" : std::to_string(percent(i)) + " %");
    return o;
}

int g_pick = kOwn;         // the row, and the slider of the character editor
bool g_faulted = false;
int g_code = -1;           // the bytes: not looked at yet, differ, as expected
Ped g_scaled{};            // whom the scale was given to
ULONGLONG g_next = 0;
int g_again = 0;           // given again after the game took it away

enum Result { kFault = -1, kNobody = 0, kDone = 1 };
// WANT: above 0 sets it, 0 gives the person's own back, below 0 only reads. No C++ objects in this frame.
int sehScale(uint64_t base, const Ped* who, float want, float* was, float* now) {
    const uint64_t lock = base + kRvaLock;
    int result = kNobody;
    bool held = false;
    DWORD code = 0;
    __try {
        reinterpret_cast<void (*)(uint64_t)>(base + kRvaTake)(lock);
        held = true;
        const uint64_t person = reinterpret_cast<uint64_t (*)(const Ped*)>(base + kRvaPerson)(who);
        const uint32_t id = person ? *reinterpret_cast<const uint32_t*>(person + kPersonId) : 0;
        // 0: no entry, a person who is being removed; the lookup would answer with somebody else's.
        const uint64_t body = id ? reinterpret_cast<uint64_t (*)(uint32_t)>(base + kRvaBody)(id) : 0;
        if (body) {
            const auto scaleNow = reinterpret_cast<float (*)(uint64_t)>(base + kRvaScaleNow);
            *was = scaleNow(body);
            if (want > 0.f) reinterpret_cast<void (*)(uint64_t, float, float)>(base + kRvaSetScale)(body, want, 0.f);
            else if (want == 0.f) reinterpret_cast<void (*)(uint64_t, float)>(base + kRvaClear)(body, 0.f);
            *now = scaleNow(body);
            result = kDone;
        }
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();  // or the next one would end the game without a word
        result = kFault;
    }
    if (held) {
        __try {
            reinterpret_cast<void (*)(uint64_t)>(base + kRvaGive)(lock);
        } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
            if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();
            result = kFault;
        }
    }
    return result;
}
bool ready() {
    if (g_faulted) return false;
    if (g_code < 0) {
        g_code = vinco::image::known() ? 1 : 0;
        for (const uint32_t function : kFunctions)
            if (g_code && !vinco::image::at(function)) {
                g_code = 0;
                char b[112];
                snprintf(b, sizeof(b), "VINCO: Character height: game code at RVA %08X differs - switched off", function);
                logLine(b);
            }
    }
    return g_code == 1;
}
int scale(const Ped& who, float want, float* was, float* now) {
    const int r = sehScale(reinterpret_cast<uintptr_t>(getGameBase()), &who, want, was, now);
    if (r == kFault) {
        g_faulted = true;
        g_pick = kOwn;
        ::vhfault::guard(::vhfault::Guard::characterHeight);
        logLine("VINCO: Character height: the game's function faulted, the lock was given back - off for this session");
        notify("Character height: switched off for this session after a fault (see the VINCOHook log)");
    }
    return r;
}
void giveBack() {  // the one who has it gets their own height again
    float was = 0.f, now = 0.f;
    if (g_scaled.valid() && ready() && ENTITY::DOES_ENTITY_EXIST(g_scaled)) scale(g_scaled, 0.f, &was, &now);
    g_scaled = {};
}
float g_target = 1.f;  // the scale you have now: a person's own is not always 1 (Jason: 1.03)
void give(const Ped& p, bool tell) {
    float was = 0.f, now = 0.f, own = 1.f;
    if (g_scaled.valid() && g_scaled != p) giveBack();
    const float before = PED::_GET_PED_HEIGHT(p);
    if (scale(p, 0.f, &was, &own) != kDone) return;  // their own first, then the share of it
    g_target = own * static_cast<float>(percent(g_pick)) / 100.f;
    if (scale(p, g_target, &now, &now) != kDone) return;
    g_scaled = p;
    const float after = PED::_GET_PED_HEIGHT(p);
    char b[176];
    snprintf(b, sizeof(b), "VINCO: Character height: scale %.3f -> %.3f, height %.3f -> %.3f m%s", was, now, before, after,
             tell ? "" : " (given again)");
    logLine(b);
    if (tell) {
        snprintf(b, sizeof(b), "Character height: %d %% of your own (%.2f m)", percent(g_pick), after);
        notify(b);
    }
}
void picked(int) {
    g_pick = std::clamp(g_pick, 0, kSteps - 1);
    g_again = 0;
    if (g_pick == kOwn) {
        if (!g_scaled.valid() && ready()) g_scaled = me();  // set before the menu was reloaded
        giveBack();
        return notify("Character height: your own");
    }
    if (!ready()) {
        g_pick = kOwn;
        return notify(g_faulted ? "Character height: off for this session after a fault" : "Character height: only for game build 1794606036");
    }
    const Ped p = me();
    if (!p.valid()) return;
    if (!PED::IS_PED_ON_FOOT(p)) return notify("Character height: comes as soon as you are on foot");
    give(p, true);
    g_next = GetTickCount64() + 3000;
}
// Every second: a load, the other character or one of the game's own animations may have put the height back. While you
// drive it is left alone, because the game changes it by itself then.
void tick() {
    if (g_pick == kOwn && !g_scaled.valid()) return;
    const ULONGLONG t = GetTickCount64();
    if (t < g_next) return;
    g_next = t + 1000;
    if (g_pick == kOwn || !g_labsEnabled) return giveBack();
    const Ped p = me();
    if (!p.valid() || !ready() || !PED::IS_PED_ON_FOOT(p) || CAM::IS_SCREEN_FADED_OUT() || ENTITY::IS_ENTITY_DEAD(p)) return;
    float was = 0.f, now = 0.f;
    if (scale(p, -1.f, &was, &now) != kDone || std::fabs(now - g_target) < 0.005f) return;
    if (g_scaled == p && ++g_again > 40) {  // the game wants its own height here: no tug of war
        logLine("VINCO: Character height: the game keeps putting it back - left alone until you choose again");
        g_pick = kOwn;
        return;
    }
    give(p, false);
    g_next = t + 5000;
}
}  // namespace vhheight
