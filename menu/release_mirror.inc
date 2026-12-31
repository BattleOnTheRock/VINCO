// Release test, part "mirror" (2026-12-22): the rear-view widget "Real mirror", as a player has it. The word "mirrorwide" in
// VINCO_ReleaseTest.txt runs only the wide interior mirror, in under two minutes; "mirror" adds the hand mirror, the curved
// one and the reversing camera. What earlier runs of 2026-12-22 settled is no longer asked: the game's wall mirrors stay
// invisible outside their rooms, the three glasses of the list are drawn and reflect, the game's own mirror picture shows on none.
//   standing   a car comes and goes where the angles say that the glass must show it (hook/mirror_math.h). What counts is the
//              share that changes where its reflection has to be, against what changes there by itself. By day, by night with
//              its lights on, with the widget somewhere else, in the largest size and from inside the car
//   inside     from inside the car no glass may be there: the car has its own mirror
//   driving    along a road with the traffic there is, for a quarter of a minute: how long the glass hung, why it did not, and
//              how far its housing was off. The picture is taken when a car is where the glass shows it
//   turning    the same with the camera swung round meanwhile (not with "mirrorwide"): one line a second, four pictures
// Every try leaves a line "mirror: ..." and a picture, the end one line "mirror: VERDICT". Included by release_test.inc.
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "
namespace vhmirror = vhgs::vhmirror;
using P3 = vhmirror::V3;
constexpr uint64_t kProofCar = 0x1E4C5B339626C217ull;
Vehicle g_proof{};          // the car that has to show
Vehicle g_carHeld{};        // yours, while the road under it loads
float g_proofZ = 0.f, g_proofUp = 0.6f;  // where it stood, and its middle above the ground
struct { bool set = false, hidden = false, rest = false; vhgs::Place place; int size = 4; } g_mirrorWas;
std::string g_mirrorSaid;   // for the verdict
bool g_mirrorBad = false;

// ---- grabs of the glass, and how much of it is different
struct Grab { std::vector<BYTE> px; int wide = 0; };
Grab g_grab[10];  // 6 to 9: the further looks of the curved one
struct Part { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; } g_look;  // of the screen: what is grabbed
bool grabGlass(int i, float x, float y, float w, float h) {  // false: still busy
    if (g_shotBusy) return false;
    reapShot();
    g_grab[i].px.clear();
    if (rehearsal() || !gameInFront() || w <= 0.f || h <= 0.f) return true;
    const HWND win = GetForegroundWindow();
    g_shotBusy = true;
    g_shotThread = std::thread([=] {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        RECT r{};
        GetWindowRect(win, &r);
        const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        vhshot::Picture p = vhshot::sized(r, 1600);
        if (g_shotWay == 2 ? vhshot::viaDuplication(r, p) : vhshot::viaScreen(r, p) || vhshot::viaDuplication(r, p)) {
            const int x0 = std::clamp(static_cast<int>(x * p.w), 0, p.w), x1 = std::clamp(static_cast<int>((x + w) * p.w), 0, p.w);
            const int y0 = std::clamp(static_cast<int>(y * p.h), 0, p.h), y1 = std::clamp(static_cast<int>((y + h) * p.h), 0, p.h);
            g_grab[i].wide = x1 - x0;
            for (int row = y0; row < y1; ++row) g_grab[i].px.insert(g_grab[i].px.end(), p.px.begin() + row * p.stride + x0 * 3, p.px.begin() + row * p.stride + x1 * 3);
        }
        if (SUCCEEDED(co)) CoUninitialize();
        g_shotBusy = false;
    });
    return true;
}
double grabShare(int a, int b, const Part& of) {  // percent of the pixels in that part of the grab (0..1) in which one colour differs by more than 20 of 255; NAN: no picture
    const auto &p = g_grab[a], &q = g_grab[b];
    if (p.px.size() < 300 || p.px.size() != q.px.size() || p.wide != q.wide || p.wide < 8) return NAN;
    const int rows = static_cast<int>(p.px.size() / 3) / p.wide;
    const auto at = [](float v, int n) { return std::clamp(static_cast<int>(v * static_cast<float>(n)), 0, n); };
    size_t n = 0, all = 0;
    for (int y = at(of.y, rows); y < at(of.y + of.h, rows); ++y)
        for (int x = at(of.x, p.wide); x < at(of.x + of.w, p.wide); ++x, ++all) {
            const size_t i = 3 * (static_cast<size_t>(y) * static_cast<size_t>(p.wide) + static_cast<size_t>(x));
            int most = 0;
            for (size_t k = 0; k < 3; ++k) most = std::max(most, std::abs(static_cast<int>(p.px[i + k]) - static_cast<int>(q.px[i + k])));
            n += most > 20;
        }
    return all > 30 ? 100.0 * static_cast<double>(n) / static_cast<double>(all) : NAN;
}
// More than what changes by itself (leaves, clouds, noise): three times as much, and never less than LEAST percent.
bool clearly(double change, double calm, double least) { return std::isfinite(change) && std::isfinite(calm) && change > std::max(least, calm * 3.0 + 0.3); }

// ---- a step made of small acts: do something, let it settle, grab or take a picture
struct MirrorAct { std::function<void()> go; ULONGLONG settle = 700; int grab = -1; std::string pic; };
void series(const std::string& name, std::function<bool()> when, std::vector<MirrorAct> acts, std::function<void()> each, std::function<void()> verdict) {
    ULONGLONG most = 15000;
    for (const MirrorAct& a : acts) most += a.settle + (a.pic.empty() ? 1500 : 3000);
    add(name, most, [=](ULONGLONG t) {
        static size_t at = 0;
        static ULONGLONG from = 0;
        static int part = 0, step = 0;
        if (t == 0) {
            if (when && !when()) return true;
            at = 0, part = 0;
            for (Grab& g : g_grab) g.px.clear();
        }
        g_quiet = true;
        if (each) each();
        if (at >= acts.size()) {
            if (g_shotBusy) return false;
            verdict();
            return true;
        }
        const MirrorAct& a = acts[at];
        if (part == 0) { if (g_shotBusy) return false; if (a.go) a.go(); from = t, part = 1; return false; }
        if (part == 1) {
            if (t - from < a.settle) return false;
            if (a.grab >= 0) {
                if (!grabGlass(a.grab, g_look.x, g_look.y, g_look.w, g_look.h)) return false;
            }
            part = a.pic.empty() ? 3 : 2, step = 1, from = t;
            return false;
        }
        if (g_shotBusy && step == 1) return false;
        if (part == 2 && !snap(a.pic, t - from, step)) return false;
        ++at, part = 0;
        return false;
    });
}

// ---- the things
void proofAt(const P3* at, float heading = 0.f) {  // null: away, far under the ground; an entity that is only hidden may still throw a shadow
    if (thereIs(g_proof) < 0.5) return;
    const Vector3 now = ENTITY::GET_ENTITY_COORDS(g_proof, FALSE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_proof, at ? vec(at->x, at->y, at->z) : vec(now.x, now.y, g_proofZ - 40.f), FALSE, FALSE, FALSE, 0.f);
    if (at) ENTITY::SET_ENTITY_ROTATION(g_proof, vec(0.f, 0.f, heading), 2, TRUE);  // upright, whatever it did when it was made
    ENTITY::SET_ENTITY_VISIBLE(g_proof, at ? TRUE : FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(g_proof, TRUE);
}
void youShown(bool shown) {
    if (!me().valid()) return;
    ENTITY::SET_ENTITY_VISIBLE(me(), shown && !g_wish.you.unseen ? TRUE : FALSE);
}
void mirrorEnd() {  // also after a stop in the middle
    if (!g_mirrorWas.set) return;
    if (g_proof.valid()) clearAway(g_proof);
    g_proof = Vehicle{};
    letGo();
    if (!g_wish.law.blindPeople) setIgnore(kIgnoreEveryone, me(), false);
    vhgs::g_rmForce = vhgs::g_mirrorBare = false;
    vhgs::g_widgetsHidden = g_mirrorWas.hidden, g_modsRest = g_mirrorWas.rest;
    vhgs::g_place[vhgs::W_MIRROR] = g_mirrorWas.place, vhgs::standsAgain(), vhgs::sizeOf(vhgs::W_MIRROR) = g_mirrorWas.size;
    g_mirrorWas.set = false;
}

// ---- where the glass must show something, by the same sums that hang it. All in the frame of your car
bool seenAt(const P3& p, float& x, float& y) {  // the reflection of P on the screen
    using namespace vhmirror;
    const View& v = vhgs::g_rm.view;
    const Pose& h = vhgs::g_rm.hung;
    const P3 d = sum(imageOf(p, h.middle, h.out), v.at, -1.f);
    const float z = dot(d, v.f);
    if (z < 0.1f || dot(sum(p, h.middle, -1.f), h.out) <= 0.f) return false;
    x = 0.5f + v.sx * dot(d, v.r) / (z * v.t), y = 0.5f - v.sy * dot(d, v.u) / (z * v.t);
    return true;
}
constexpr int kCurved = 2;
bool bulges() { return vhgs::g_rmGlass == kCurved; }  // the curved mirror: these sums are for a flat one
// So nobody can say where in it the car must show, and the whole of it holds the other lanes as well: on 2026-12-24 the car was in the
// picture and the verdict was FAIL. The car comes and goes three times, and only what follows it each time counts (release_rules.h).
constexpr int kCurvedLooks[vhrules::kLooks] = {1, 2, 3, 6, 7, 8, 9};
vhrules::Reflection curvedLooks() {
    std::array<vhrules::Glass, vhrules::kLooks> looks;
    for (size_t i = 0; i < looks.size(); ++i) looks[i] = {g_grab[kCurvedLooks[i]].px.data(), g_grab[kCurvedLooks[i]].px.size(), g_grab[kCurvedLooks[i]].wide};
    return vhrules::reflected(looks);
}
// ---- the place: your car upright on flat ground, with a free way behind it
struct { Vector3 at{}; float heading = 0.f, free = 0.f; } g_spot;  // on the ground; the way your car looks; metres free behind it
float freeWay(const Vector3& at, float way) {  // metres that are free and about flat from AT that way, 45 at most
    const float x = -std::sin(way), y = std::cos(way);
    float free = 45.f;
    for (const float side : {-0.9f, 0.9f})
        for (const float up : {0.6f, 1.2f}) {
            const Vector3 from = vec(at.x + y * side, at.y - x * side, at.z + up);
            if (const Hit h = ray(from, vec(from.x + x * 45.f, from.y + y * 45.f, from.z)); h.any) free = std::min(free, h.dist);
        }
    for (float d = 5.f; d < free; d += 5.f) {
        float z = 0.f;
        if (!groundUnder(vec(at.x + x * d, at.y + y * d, at.z + 1.5f), &z) || std::fabs(z - at.z) > 0.35f) free = d - 5.f;
    }
    return free;
}
struct ProofPlace { bool good = false; P3 at; float metres = 0.f, seen = 0.f; Part part; std::string note; };
// Where the reflection of the car at AT must be, as a part of what is grabbed; how much of it lies in the glass. W 0: nothing.
Part proofPart(const P3& at, float heading, float* seen) {
    *seen = 0.f;
    vhgs::CarFrame c;
    if (!vhgs::frameOf(myVehicle(), c)) return {};
    if (bulges()) return *seen = 1.f, Part{0.f, 0.f, 1.f, 1.f};  // anywhere in it
    alignas(16) float lo[4] = {}, hi[4] = {};
    vh::invoke<void>(0x2FAB58182347222Aull, kProofCar, lo, hi);  // GET_MODEL_DIMENSIONS
    if (!(hi[0] > lo[0])) lo[0] = -0.95f, lo[1] = -2.4f, lo[2] = -0.6f, hi[0] = 0.95f, hi[1] = 2.4f, hi[2] = 0.85f;
    float x0 = 99.f, x1 = -99.f, y0 = 99.f, y1 = -99.f;
    for (int i = 0; i < 8; ++i) {
        const float a = i & 1 ? hi[0] : lo[0], b = i & 2 ? hi[1] : lo[1], z = i & 4 ? hi[2] : lo[2];
        const P3 w = {at.x + a * std::cos(heading) - b * std::sin(heading), at.y + a * std::sin(heading) + b * std::cos(heading), at.z + z};
        float x = 0.f, y = 0.f;
        if (!seenAt(vhgs::inFrame(c, vhmirror::sum(w, c.at, -1.f)), x, y)) return {};
        x = (x - g_look.x) / g_look.w, y = (y - g_look.y) / g_look.h;
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    }
    const float all = std::max(1e-6f, (x1 - x0) * (y1 - y0));
    x0 = std::clamp(x0, 0.f, 1.f), x1 = std::clamp(x1, 0.f, 1.f), y0 = std::clamp(y0, 0.f, 1.f), y1 = std::clamp(y1, 0.f, 1.f);
    *seen = (x1 - x0) * (y1 - y0) / all;
    return {x0, y0, x1 - x0, y1 - y0};
}
// On the ground behind you: the distance at which its reflection is whole in the glass and as large as it can be there.
ProofPlace proofPlace(float heading) {
    using namespace vhmirror;
    ProofPlace best;
    vhgs::CarFrame c;
    if (!vhgs::g_rm.shown || !vhgs::frameOf(myVehicle(), c)) return best.note = "no glass to reckon with", best;
    const P3 q = vhgs::g_rm.hung.middle, to = bounce(vhgs::g_rm.view.at, q, vhgs::g_rm.hung.out);
    const Vector3 mine = ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE);
    const float most = rehearsal() ? 45.f : g_spot.free - 3.f;
    float worth = 0.f;
    for (float d = bulges() ? 10.f : 12.f; d <= most; d += bulges() ? 40.f : 1.5f) {
        const float k = (d + q.y) / std::max(0.2f, -to.y);  // so far along the look of the middle, until it is D behind you
        const P3 at = {q.x + to.x * k, -d, 0.f}, w = sum(sum(c.at, c.axis[0], at.x), c.axis[1], at.y);
        float z = 0.f, seen = 0.f;
        const P3 put = {w.x, w.y, groundUnder(vec(w.x, w.y, mine.z + 1.5f), &z) ? z + g_proofUp : g_proofZ};
        const Part part = proofPart(put, heading, &seen);
        const float is = seen > 0.97f ? 1.f + part.w * part.h : seen * seen * 0.9f;  // whole first, then large
        if (part.w > 0.f && is > worth) worth = is, best.good = seen > 0.6f, best.at = put, best.metres = d, best.seen = seen, best.part = part;
    }
    best.note = fmt("the car %.0f m behind yours (%.0f m are free there), %.0f %% of its reflection lie in the glass", best.metres, g_spot.free, best.seen * 100.f);
    return best;
}

// ---------------------------------------------------------------------------------------------------- in the car, by the rows
void skyKeep();             // release_new.inc
void skyBack();
bool inFirstPerson() {
    return CAM::IS_CINEMATIC_FIRST_PERSON_VEHICLE_INTERIOR_CAM_RENDERING() != FALSE /* really the idle camera: no place for a mirror either */ || CAM::IS_FIRST_PERSON_CAMERA_ACTIVE(FALSE, FALSE, FALSE) != FALSE || vhgs::g_rm.inside;
}
void viewTo(bool first) {  // by the menu's own row; six taps of the key V changed nothing on 2026-12-22
    add(first ? "mirror: the view from inside" : "mirror: your view again", 8000, [first](ULONGLONG t) {
        if (!needCar().empty()) return true;
        if (t == 0) { if (first) press("View" VH_IN "First-person view", 1); else putBack("View" VH_IN "First-person view"); }
        if (t < 1500 || (inFirstPerson() != first && t < 5000)) return false;
        const Vector3 c = CAM::GET_FINAL_RENDERED_CAM_COORD(), m = ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE);
        line(fmt("mirror: view from inside: %d after %.1f s, the camera is %.1f m from the middle of your car", inFirstPerson(), static_cast<double>(t) / 1000.0, distanceBetween(c, m)));
        return true;
    });
}
// The picture's camera has to stand behind the car. On 2026-12-22 (17:49:46) it did and had swung round to the front five seconds
// later, so seven tries were judged without a glass. Now it is cut there, asked by its place, and asked again during every try.
float cameraOff() {  // radians between the way from the camera to your car and the way the car looks: 0 straight behind it
    const Vector3 c = CAM::GET_FINAL_RENDERED_CAM_COORD(), m = ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE), f = ENTITY::GET_ENTITY_FORWARD_VECTOR(myVehicle());
    const float x = m.x - c.x, y = m.y - c.y;
    return std::atan2(f.x * y - f.y * x, f.x * x + f.y * y);
}
void cameraBehind() { CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH(0.f, 0.f); }
void addBehind() {
    add("mirror: the camera behind the car", 14000, [](ULONGLONG t) {
        static float way = 1.f, before = 9.f;
        static ULONGLONG looked = 0, good = 0, cut = 0;
        static int cuts = 0;
        if (!needCar().empty()) return true;
        if (t == 0) way = 1.f, before = 9.f, looked = good = cut = 0, cuts = 0;
        g_quiet = true;
        const float off = cameraOff();
        if (std::fabs(off) < 0.3f) { if (!good) good = t; } else good = 0;
        const bool done = good && t - good > 1500;
        if (done || t > 12000 || inFirstPerson()) {
            line(fmt("mirror: the camera stands %.2f rad off the car's back after %.1f s, %d cuts%s", off, static_cast<double>(t) / 1000.0, cuts, t > 4000 ? ", turned by the look control" : ""));
            return true;
        }
        if (good) return false;
        if (t < 4000) { if (!cuts || t - cut > 600) ++cuts, cut = t, cameraBehind(); return false; }
        if (t - looked > 700) { if (std::fabs(off) > before + 0.02f) way = -way; before = std::fabs(off), looked = t; }  // the cut does nothing: by the game's own control
        PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_LOOK_LR"), way * (std::fabs(off) > 0.8f ? 0.8f : 0.35f));
        return false;
    });
}
// One glass while you stand. WHOLE: also with the widget off, which says whether the glass is drawn and whether it goes.
void addStanding(const std::string& name, std::function<void()> prep, bool whole = false, bool curved = false) {
    static bool shown = false, asked = false;
    static ProofPlace spot;
    static Part box;
    static Object was{};
    static float turn = 0.f, away = 0.f;
    static int left = 0, swung = 0, ticks = 0;
    static float cost[2] = {};
    static ULONGLONG clock = 0;
    addBehind();
    std::vector<MirrorAct> acts;
    acts.push_back({[prep] { shown = asked = false, spot = {}, left = swung = 0; proofAt(nullptr); prep(); }, 2600, -1, ""});
    acts.push_back({[] {
        const auto& m = vhgs::g_rm;
        shown = m.shown, asked = true, was = m.glass, away = m.hung.far_;
        box = {m.x, m.y, m.w, m.h};
        g_look = {m.x + m.w * 0.03f, m.y + m.h * 0.07f, m.w * 0.94f, m.h * 0.86f};  // without the housing
        turn = ENTITY::GET_ENTITY_HEADING(myVehicle());
        spot = proofPlace(turn);
    }, 100, 0, ""});
    if (whole) {
        acts.push_back({[] { ticks = 0, clock = GetTickCount64(); }, 2500, -1, ""});  // what a tick takes with the glass, no picture being written
        acts.push_back({[] { cost[0] = static_cast<float>(GetTickCount64() - clock) / static_cast<float>(std::max(1, ticks)); }, 50, 0, ""});
    }
    acts.push_back({nullptr, 700, 1, whole ? name + ", nothing behind you" : ""});
    acts.push_back({[] { if (spot.good) proofAt(&spot.at, turn); }, 1100, 2, name});
    acts.push_back({[] { proofAt(nullptr); }, 1100, 3, ""});
    for (const int with : {6, 8})
        if (curved) acts.push_back({[] { if (spot.good) proofAt(&spot.at, turn); }, 1100, with, ""}), acts.push_back({[] { proofAt(nullptr); }, 1100, with + 1, ""});
    if (whole) {
        acts.push_back({[] { asked = false; press("View" VH_IN "Rear-view widget", 0); }, 900, 4, ""});
        acts.push_back({[] { left = thereIs(was) > 0.5, ticks = 0, clock = GetTickCount64(); }, 2500, 5, ""});  // the same place without the glass: what a tick takes
        acts.push_back({[] { cost[1] = static_cast<float>(GetTickCount64() - clock) / static_cast<float>(std::max(1, ticks)); }, 50, -1, ""});
        acts.push_back({[] { press("View" VH_IN "Rear-view widget", 1); }, 100, -1, ""});
    }
    series(name, [name] {
        const std::string why = !needCar().empty() ? needCar() : thereIs(g_proof) < 0.5 ? "no car for the proof" : "";
        if (!why.empty()) result(SKIP, name, why), g_mirrorSaid += (g_mirrorSaid.empty() ? "" : "; ") + name + " not run";
        return why.empty();
    }, acts, [] {
        static ULONGLONG cut = 0;
        ++ticks;
        if (asked) shown = shown && vhgs::g_rm.shown;
        if (const ULONGLONG now = GetTickCount64(); std::fabs(cameraOff()) > 0.6f && now - cut > 500) cut = now, ++swung, cameraBehind();
    }, [name, whole, curved] {
        const auto& m = vhgs::g_rm;
        const Part all = {0.f, 0.f, 1.f, 1.f}, part = spot.part;
        const double calm = std::max(grabShare(0, 1, part), grabShare(1, 3, part)), car = std::min(grabShare(1, 2, part), grabShare(2, 3, part));
        const double calmAll = std::max(grabShare(0, 1, all), grabShare(1, 3, all)), carAll = std::min(grabShare(1, 2, all), grabShare(2, 3, all));
        const vhrules::Reflection many = curved ? curvedLooks() : vhrules::Reflection{};
        const double glass = whole ? grabShare(curved ? 9 : 3, 4, all) : 0.0, glassCalm = whole ? grabShare(4, 5, all) : 0.0;
        const bool place = spot.good, measured = shown && place && std::isfinite(calm) && std::isfinite(car);
        const bool undecided = curved && measured && many.seen == vhrules::Seen::unknown;
        const bool follows = measured && (curved ? many.seen == vhrules::Seen::yes : clearly(car, calm, 8.0)), drawn = !whole || (clearly(glass, glassCalm, 15.0) && !left);
        const std::string text = std::string(!shown ? "the glass did not hang all the time (" + std::string(*m.why ? m.why : "it does now") + ")" : !place ? "by its angles the glass cannot show the car here" : !measured ? "not measured" : undecided ? "it cannot be told whether the car behind you shows, look at the pictures" : follows ? "the car behind you SHOWS where it must" : "the car behind you does not show where it must") +
                                 fmt(": %.1f %% changes there with the car, %.1f %% without; in the whole glass %.2f %% and %.2f %%; ", car, calm, carAll, calmAll) +
                                 (curved ? fmt("the car came and went three times: %.2f %% of the glass followed it each time, at most %.2f %% changed that way by chance, %.1f %% moved without it; ", many.follows, many.chance, many.moved) : "") + spot.note +
                                 fmt("; its reflection must be at %.2f %.2f, %.2f x %.2f of the glass", part.x, part.y, part.w, part.h) +
                                 (whole ? fmt("; the glass itself against the plain view %.0f %% (%.0f), %d left after switching it off; %.1f ms a tick with it, %.1f without", glass, glassCalm, left, cost[0], cost[1]) : "") +
                                 fmt("; glass %.3f x %.3f at %.3f %.3f, %.2f m away, %.4f of the screen beside its place and %.1f degrees askew, your car upright %.2f, the camera swung away %d times, %.1f ms a tick (%.1f before the glass came)", box.w, box.h, box.x, box.y, away, m.gap, m.tilt, ENTITY::GET_ENTITY_UPRIGHT_VALUE(myVehicle()), swung, m.ms, m.before);
        // the picture moved by itself without the car (a lorry drove by, the light changed): that says nothing about the mirror
        const bool restless = shown && measured && !follows && !curved && calm > 20.0;
        const char* const word = undecided ? (left ? "cannot be told, and was not removed" : "cannot be told") : restless ? "not measured, the scene moved" : !shown ? "did not hang" : !measured ? "not measured" : follows && drawn ? "yes" : follows ? "shows the car, but was not drawn or not removed" : "NO";
        g_mirrorSaid += (g_mirrorSaid.empty() ? "" : "; ") + name + " " + word;
        g_mirrorBad |= !shown || (undecided && left) || (measured && !restless && !undecided && !(follows && drawn));
        line("mirror: " + name + ": " + text);
        result(!shown || (undecided && left) ? FAIL : !measured || restless || undecided ? LOOK : follows && drawn ? PASS : FAIL, name, text);
    });
}
// From inside the car: no glass, and above all no housing without one.
void addInside(const std::string& name) {
    add(name, 16000, [name](ULONGLONG t) {
        static int ticks = 0, seen = 0, step = 0;
        static ULONGLONG from = 0;
        const std::string why = !needCar().empty() ? needCar() : t == 0 && !inFirstPerson() ? "the game did not go to the view from inside" : "";
        if (!why.empty()) return result(SKIP, name, why), g_mirrorSaid += "; " + name + " not run", true;
        if (t == 0) ticks = seen = step = 0;
        g_quiet = true;
        ++ticks, seen += vhgs::g_rm.shown || vhgs::mirrorLook() >= 0;
        if (t < 2500) return false;
        if (!step) step = 1, from = t;
        if (!snap(name, t - from, step)) return false;
        const std::string text = fmt("a glass was there in %d of %d ticks; the camera inside the car %d; not seen because: ", seen, ticks, inFirstPerson()) + vhgs::g_rm.why;
        line("mirror: " + name + ": " + text);
        g_mirrorSaid += "; " + name + (seen ? " NOT away" : " away"), g_mirrorBad |= seen > 0;
        result(seen ? FAIL : PASS, name, text);
        return true;
    });
}
// Along the nearest road with what traffic there is.
bool nearRoad(float node[4], float way[4]) {
    const float h = g_home.heading;
    return PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(vec(g_home.at.x - std::sin(h) * 40.f, g_home.at.y + std::cos(h) * 40.f, g_home.at.z), reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) != FALSE &&
           std::isfinite(node[0]) && std::isfinite(way[0]) && distanceBetween(vec(node[0], node[1], node[2]), g_home.at) < 500.f;
}
std::string carLies(const Vehicle& v);  // release_topics.inc: empty when it stands on its wheels
void addDriving(const std::string& name) {
    static bool found = false;
    add("mirror: a road", 16000, [](ULONGLONG t) {
        if (!needCar().empty()) return true;
        if (t == 0) {
            proofAt(nullptr);
            alignas(16) float road[4] = {}, way[4] = {};
            if (!(found = nearRoad(road, way))) return true;
            line(fmt("mirror: road at %.1f %.1f %.1f, %.2f rad", road[0], road[1], road[2], way[0]));
            STREAMING::REQUEST_COLLISION_AT_COORD(vec(road[0], road[1], road[2]));
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(myVehicle(), vec(road[0], road[1], road[2] + 1.0f), FALSE, FALSE, FALSE, 0.f);
            ENTITY::SET_ENTITY_ROTATION(myVehicle(), vec(0.f, 0.f, way[0]), 2, TRUE);  // radians
            ENTITY::FREEZE_ENTITY_POSITION(g_carHeld = myVehicle(), TRUE);
        }
        if (t < 1500 || (t < 10000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(myVehicle()))) return false;
        ENTITY::FREEZE_ENTITY_POSITION(myVehicle(), FALSE);
        g_carHeld = Vehicle{};
        VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(myVehicle(), TRUE, 0, FALSE);
        VEHICLE::SET_VEHICLE_ENGINE_ON(myVehicle(), TRUE, TRUE, FALSE);
        return true;
    });
    addBehind();  // on 2026-12-22 (18:30:28) it was left out: the car had been turned and the camera had not, so nothing hung at first
    add(name, 40000, [name](ULONGLONG t) {
        static int ticks = 0, hung = 0, step = 0, frames = 0;
        static float back = 0.f, x = 0.f, y = 0.f, gapMost = 0.f, offMost = 0.f, fast = 0.f, tiltMost = 0.f;
        static double gaps = 0.0, tilts = 0.0;
        static ULONGLONG from = 0;
        static bool taken = false;
        static std::map<std::string, int> why_;
        const std::string why = !needCar().empty() ? needCar() : !found ? "no road near" : "";
        if (!why.empty()) return result(SKIP, name, why), true;
        const auto& m = vhgs::g_rm;
        if (t == 0) {
            ticks = hung = step = 0, back = gapMost = offMost = fast = tiltMost = 0.f, gaps = tilts = 0.0, from = 0, taken = false, why_.clear(), frames = MISC::GET_FRAME_COUNT();
            TASK::TASK_VEHICLE_DRIVE_WANDER(me(), myVehicle(), 11.f, 786603, FALSE);
        }
        g_quiet = true;
        ++ticks;
        if (m.shown) ++hung, gaps += m.gap, gapMost = std::max(gapMost, m.gap), tilts += m.tilt, tiltMost = std::max(tiltMost, m.tilt);
        else ++why_[m.why];
        offMost = std::max(offMost, std::fabs(cameraOff())), fast = std::max(fast, ENTITY::GET_ENTITY_SPEED(myVehicle()));
        if (!taken && !step && t > 4000) {  // a picture once a car is where the glass shows it, after 16 s in any case
            back = 0.f;
            for (const vhgs::Behind& c : vhgs::g_mi.cars) {
                float px = 0.f, py = 0.f;
                if (m.shown && c.back > 6.f && c.back < 70.f && seenAt({c.side, -c.back, 0.2f}, px, py) && px > m.x && px < m.x + m.w && py > m.y && py < m.y + m.h) back = c.back, x = px, y = py;
            }
            if (back > 0.f || t > 16000) step = 1, from = t;
        }
        if (step && !taken) taken = snap(name, t - from, step);
        if (!taken || t < 16000) return false;
        const double share = 100.0 * hung / std::max(1, ticks), gap = hung ? gaps / hung : 0.0, tilt = hung ? tilts / hung : 0.0;
        std::string text = (back > 0.f ? fmt("a car %.0f m behind you had to show at %.2f %.2f of the screen", back, x, y) : std::string("no car came where the glass shows it")) +
                           fmt("; the glass hung in %.0f %% of the time; %.4f of the screen's width beside its place on average, %.4f at most; %.2f degrees askew on average, %.2f at most; the camera taken %.0f ms old; up to %.1f m/s, the camera up to %.2f rad off the car's back, read %.1f frames late, %.1f frames a tick, %.1f ms a tick",
                               share, gap, gapMost, tilt, tiltMost, m.age, fast, offMost, m.follow.age, static_cast<double>(MISC::GET_FRAME_COUNT() - frames) / std::max(1, ticks), m.ms);
        for (const auto& w : why_) text += fmt("; not seen in %d of %d ticks: ", w.second, ticks) + (w.first.empty() ? std::string("just made") : w.first);
        line("mirror: " + name + ": " + text);
        const bool bad = share < 90.0 || gap > 0.006 || tilt > 1.0;  // the user's two photos of 2026-12-22: askew by about 4 degrees
        g_mirrorSaid += "; " + name + fmt(" hung %.0f %% of the time, %.4f beside its place, %.1f degrees askew", share, gap, tilt), g_mirrorBad |= bad;
        result(bad ? FAIL : LOOK, name, text);
        TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 0.f, FALSE);
        return true;
    });
}
// Driving and turning the camera at the same time (2026-12-24, reported: the glass is a little beside its place and shakes then). Every
// second one line: how far the glass was beside its place and how much that changed from picture to picture, on average and at worst, in
// widths of the screen. Measured on pictures that are done (vhmirror::Witness): the camera of then, the car of then, the pose of then.
// Four pictures: driving, while the camera swings to one side, to the other, and right after a sudden stop. 45 seconds at most.
void addTurning(const std::string& name) {
    addBehind();
    add(name, 60000, [name](ULONGLONG t) {
        struct Sum {
            int ticks = 0, hung = 0, n = 0, jumps = 0;
            double off = 0.0, jump = 0.0;
            float offMost = 0.f, jumpMost = 0.f, strayed = 0.f, turned = 0.f, fast = 0.f;
        };
        static Sum second, all;
        static ULONGLONG from = 0, looked = 0, rest = 0;
        static uint32_t looks = 0;
        static int seconds = 0, pics = 0, step = 0, frame = 0, fits = 0;
        static float way = 1.f, before = 0.f, off = 0.f, stepWas = 0.f;
        static double fitNow = 0.0, fitBefore = 0.0;
        static bool stopped = false;
        static Vector3 at{};
        static std::map<std::string, int> why_;
        if (const std::string why = needCar(); !why.empty()) return result(SKIP, name, why), true;
        const auto& m = vhgs::g_rm;
        if (t == 0) {
            second = all = Sum{}, from = looked = rest = 0, looks = m.looks, seconds = pics = step = fits = 0, frame = MISC::GET_FRAME_COUNT();
            way = 1.f, before = off = cameraOff(), stepWas = 0.f, fitNow = fitBefore = 0.0, stopped = false, why_.clear();
            at = ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE);
            TASK::TASK_VEHICLE_DRIVE_WANDER(me(), myVehicle(), 16.f, 786603, FALSE);
        }
        g_quiet = true;
        const float is = cameraOff(), speed = ENTITY::GET_ENTITY_SPEED(myVehicle()), took = MISC::GET_FRAME_TIME();
        const Vector3 now = ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE);
        // Which step moved the car since the last tick: the one the game named then, or the one it names now? The sums count on the first.
        const int count = MISC::GET_FRAME_COUNT();
        if (count - frame == 1 && speed > 5.f && took > 0.001f && stepWas > 0.001f) {
            const double moved = distanceBetween(now, at) / speed;
            ++fits, fitBefore += std::fabs(moved / stepWas - 1.0), fitNow += std::fabs(moved / took - 1.0);
        }
        frame = count, at = now, stepWas = took;
        for (Sum* s : {&second, &all}) {
            ++s->ticks, s->hung += m.shown, s->fast = std::max(s->fast, speed), s->turned = std::max(s->turned, std::fabs(std::remainder(is - off, 6.2831853f)) / std::max(0.002f, took));
            if (!m.shown || m.looks == looks) continue;
            ++s->n, s->off += m.gap, s->offMost = std::max(s->offMost, m.gap), s->strayed = std::max(s->strayed, m.strayed);
            if (m.looks > 1) ++s->jumps, s->jump += m.jump, s->jumpMost = std::max(s->jumpMost, m.jump);
        }
        if (!m.shown) ++why_[m.why];
        looks = m.looks, off = is;
        // From the fourth second on the camera swings: to about 0.7 rad off the car's back, a short rest, and the other way. The sign of the
        // control is found out as it goes.
        if (t > 4000 && !stopped && t >= rest) {
            if (t - looked > 250) {
                if (std::fabs(is) > 0.7f && std::fabs(is) > before) way = -way, rest = t + 400;
                before = std::fabs(is), looked = t;
            }
            if (t >= rest) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_LOOK_LR"), way * 0.7f);
        }
        if (!stopped && t > 24000 && pics >= 3 && !step) {
            stopped = true;
            TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
            VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 0.f, FALSE);
        }
        if (t - from >= 1000) {
            const Sum& s = second;
            line(fmt("mirror: turning: second %d: beside its place %.4f on average, %.4f at worst; from picture to picture %.4f and %.4f; %d pictures measured, hung in %d of %d ticks; the camera %.2f rad off, turned up to %.2f rad a second; up to %.1f m/s; the object up to %.3f m from where it was put; camera %.1f frames old%s, %d turns the other way",
                     ++seconds, s.n ? s.off / s.n : 0.0, s.offMost, s.jumps ? s.jump / s.jumps : 0.0, s.jumpMost, s.n, s.hung, s.ticks, is, s.turned, s.fast, s.strayed, m.follow.age, m.follow.young ? ", the younger one used" : "", m.follow.turns));
            second = Sum{}, from = t;
        }
        // The pictures: 1 driving, 2 and 3 while it swings one way and the other, 4 after the stop.
        static const char* const kWhat[4] = {"straight on", "the camera swings", "it swings back", "a sudden stop"};
        static ULONGLONG shot = 0;
        static float swung = 0.f;
        if (!step && pics < 4) {
            const bool swings = t > 5000 && t >= rest && std::fabs(is) < 0.5f && !stopped;
            const bool due = pics == 0 ? t > 3000 : pics == 1 ? swings || t > 14000 : pics == 2 ? (swings && way != swung) || t > 22000 : stopped;
            if (due) step = 1, shot = t, swung = way;
        }
        if (step && snap(name + ", " + kWhat[pics], t - shot, step)) step = 0, ++pics;
        if (pics < 4 && t < 45000) return false;
        const double gap = all.n ? all.off / all.n : 0.0, jump = all.jumps ? all.jump / all.jumps : 0.0, share = 100.0 * all.hung / std::max(1, all.ticks);
        std::string text = fmt("beside its place %.4f of the screen's width on average, %.4f at worst; from picture to picture %.4f and %.4f; the glass hung in %.0f %% of the time; the camera turned up to %.2f rad a second at up to %.1f m/s; the object up to %.3f m from where it was put; %.1f ms a tick",
                               gap, all.offMost, jump, all.jumpMost, share, all.turned, all.fast, all.strayed, m.ms);
        for (const auto& w : why_) text += fmt("; not seen in %d of %d ticks: ", w.second, all.ticks) + (w.first.empty() ? std::string("just made") : w.first);
        line("mirror: " + name + ": " + text);
        std::string ages;
        for (int i = 0; i < vhmirror::Follow::kAges; ++i) ages += fmt(" %.1f: %.3f", vhmirror::Follow::kStep * static_cast<float>(i), m.follow.told[i]);
        line(fmt("mirror: turning: the camera seems to jump by so many metres for each age in frames:%s (%d pictures judged, %.1f taken%s); the car's way fits the step named before to %.1f %%, the one named now to %.1f %% (%d pictures)",
                 ages.c_str(), m.follow.judged, m.follow.age, m.follow.young ? ", the younger camera is used" : "", fits ? 100.0 * fitBefore / fits : 0.0, fits ? 100.0 * fitNow / fits : 0.0, fits));
        const bool measured = all.n > 60 && all.fast > 5.f && all.turned > 0.3f, bad = measured && (gap > 0.008 || jump > 0.008);
        g_mirrorSaid += "; " + name + (measured ? fmt(" %.4f beside its place, %.4f from picture to picture", gap, jump) : std::string(" not measured")), g_mirrorBad |= bad;
        result(bad ? FAIL : LOOK, name, text);
        TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 0.f, FALSE);
        return true;
    });
}
// The best two of four spots and sixteen ways, the second for a car that does not stand on its wheels. On 2026-12-22 (18:29) it lay
// on its side: made where something had just been blown up, then turned without a look at how it stood.
void addYourCar() {
    add("mirror: a car on its wheels", 30000, [](ULONGLONG t) {
        struct Spot { Vector3 at{}; float heading = 0.f, free = -1.f; };
        static Spot best[2];
        static int look = 0, tries = 0;
        static ULONGLONG since = 0;
        g_quiet = true;
        if (t == 0) {
            proofAt(nullptr), letGo();
            best[0] = best[1] = Spot{}, look = tries = 0, since = 0;
            if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
            if (g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car)) clearAway(g_car);
            g_car = Vehicle{};
            MISC::CLEAR_AREA(g_home.at, 25.f, 0);
            vhgs::g_place[vhgs::W_MIRROR] = {}, vhgs::standsAgain(), vhgs::sizeOf(vhgs::W_MIRROR) = 4;  // top centre, 100 %; mirrorEnd brings yours back
            press("View" VH_IN "Rear-view widget", 1), press("View" VH_IN "Rear-view picture", 0), press("View" VH_IN "Real mirror: model", 0);
            return false;
        }
        if (look < 4) {  // one spot a tick
            const float h = g_home.heading, on = look == 1 ? 7.f : look == 2 ? -7.f : 0.f;
            Vector3 at = vec(g_home.at.x - std::sin(h) * on, g_home.at.y + std::cos(h) * on, g_home.at.z);
            alignas(16) float node[4] = {}, way[4] = {};
            const bool there_ = look < 3 || (nearRoad(node, way) && distanceBetween(vec(node[0], node[1], node[2]), g_home.at) < 60.f);  // further away its ground is not loaded
            if (look == 3) at = vec(node[0], node[1], node[2] + 1.f);
            ++look;
            float z = 0.f;
            if (!there_ || !groundUnder(at, &z)) return false;
            Spot s;
            s.at = vec(at.x, at.y, z);
            for (int k = 0; k < 16; ++k) {
                const float to = h + 0.3926991f * static_cast<float>(k), free = std::min(freeWay(s.at, to), freeWay(s.at, to + 3.1415927f) + 38.f);  // 7 m in front as well
                if (free > s.free + 0.5f) s.free = free, s.heading = std::remainder(to + 3.1415927f, 6.2831853f);
            }
            if (s.free > best[0].free) best[1] = best[0], best[0] = s;
            else if (s.free > best[1].free) best[1] = s;
            return false;
        }
        if (best[0].free < 0.f) best[0] = {vec(g_home.at.x, g_home.at.y, g_home.at.z - 1.f), std::remainder(g_home.heading + 3.1415927f, 6.2831853f), 0.f};
        if (best[1].free < 0.f) best[1] = best[0];
        if (!since) {
            const Spot& s = best[tries];
            g_spot = {s.at, s.heading, s.free};
            const Vector3 you = vec(s.at.x + std::cos(s.heading) * 4.f, s.at.y + std::sin(s.heading) * 4.f, s.at.z + 1.f);  // beside it
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), you, FALSE, FALSE, FALSE, 0.f);
            ++tries, since = t;
            if (!spawnVehicle(kProofCar, vec(s.at.x, s.at.y, s.at.z + 0.7f), s.heading, &g_car) || !g_car.valid()) return g_car = Vehicle{}, result(FAIL, "Mirror: your car", "the game gave no car (log)"), true;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_car, TRUE, TRUE);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
            // On 2026-12-25 a passer-by pulled the player out of the car in the middle of the pictures, and seven answers were lost
            setIgnore(kIgnoreEveryone, me(), true);
            return false;
        }
        const ULONGLONG on = t - since;
        if (on < 1500) return false;
        const std::string lies = carLies(g_car);
        if (!lies.empty() && on < 4500) return false;
        if (!lies.empty()) {
            line(fmt("mirror: try %d for a car: ", tries) + lies);
            if (g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car)) clearAway(g_car);
            g_car = Vehicle{}, since = 0;
            if (tries < 2) return false;
            result(FAIL, "Mirror: your car", "it did not stand on its wheels at either place: " + lies);
            return true;
        }
        if (!myVehicle().valid() && on < 9000) return PED::SET_PED_INTO_VEHICLE(me(), g_car, -1), false;
        VEHICLE::SET_VEHICLE_DOORS_LOCKED(g_car, 2);
        vhgs::g_widgetsHidden = false;
        line(fmt("mirror: your car stands: upright %.2f, try %d, %.0f m free behind it, at %.1f %.1f %.1f", ENTITY::GET_ENTITY_UPRIGHT_VALUE(g_car), tries, g_spot.free, g_spot.at.x, g_spot.at.y, g_spot.at.z));
        return true;
    });
}
void addReversing() {
    // the reversing camera: what a player gets when he chooses the small picture, then that picture itself
    for (const bool force : {false, true}) {
        const char* const name = force ? "Reversing camera: a small picture" : "Reversing camera: the whole view turns while no glass can show the small picture";
        if (force) addBehind();
        add(name, 12000, [name, force](ULONGLONG t) {
            static ULONGLONG pushed = 0;
            static bool tiny = false, whole = false;
            if (!needCar().empty()) return result(SKIP, name, needCar()), true;
            if (t == 0) pushed = 0, tiny = whole = false, vhgs::g_rmForce = force, press("View" VH_IN "Reversing camera", 1), press("View" VH_IN "Reversing camera: picture", 1);
            if (t > 1500 && t >= pushed) pushed = t + 60, VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), -2.5f, FALSE);
            tiny |= vhgs::g_rearPic && vhgs::g_rm.shown, whole |= vhgs::g_rearHandle >= 0;
            if (t < 6000) return false;
            const std::string text = fmt("while reversing: the whole view turned %d, a small picture hung %d, own camera %d, frames %u", whole, tiny, vhgs::g_rm.own, vhgs::g_rm.counts[0]);
            line(std::string("mirror: ") + name + ": " + text);
            result(force ? (tiny ? LOOK : FAIL) : whole && !tiny ? PASS : FAIL, name, text);
            return true;
        });
        shot(name, [] { return needCar().empty(); });
        add("mirror: the car stops", 4000, [](ULONGLONG t) {  // and goes back to where it stood
            if (!needCar().empty()) return true;
            if (t == 0) {
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 0.f, FALSE);
                ENTITY::SET_ENTITY_COORDS_NO_OFFSET(myVehicle(), vec(g_spot.at.x, g_spot.at.y, g_spot.at.z + 0.8f), FALSE, FALSE, FALSE, 0.f);
                ENTITY::SET_ENTITY_ROTATION(myVehicle(), vec(0.f, 0.f, g_spot.heading), 2, TRUE);
                VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(myVehicle(), TRUE, 0, FALSE);
            }
            return t > 2500;  // the reversing camera has gone by then
        });
    }
    once("reversing camera: as before", [] {
        vhgs::g_rmForce = false;
        for (const char* k : {"View" VH_IN "Reversing camera: picture", "View" VH_IN "Reversing camera"}) putBack(k);
    });
}

// ---------------------------------------------------------------------------------------------------- the part
void addMirrors() {
    add("mirror: a car for the proof", 14000, [](ULONGLONG t) {
        if (t == 0) {
            setMenuOpen(false);
            g_mirrorSaid.clear(), g_mirrorBad = false;
            g_mirrorWas = {true, vhgs::g_widgetsHidden, g_modsRest, vhgs::g_place[vhgs::W_MIRROR], vhgs::sizeOf(vhgs::W_MIRROR)};
            vhgs::g_widgetsHidden = true, g_modsRest = true, vhgs::g_mirrorBare = true;
            g_proof = Vehicle{};
            Vector3 at{};
            float turn = 0.f;
            if (!groundForCar(&at, &turn)) line("mirror: no free test ground, the angles may lead into something"), at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 7.f, 0.5f)), turn = ENTITY::GET_ENTITY_HEADING(me());
            if (!spawnVehicle(kProofCar, at, turn, &g_proof) || !g_proof.valid()) {
                g_proof = Vehicle{};
                result(FAIL, "Mirror: a car for the proof", "the game gave no car (log)");
                return true;
            }
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_proof, TRUE, TRUE);
        }
        if (t < 2500) return false;  // it comes to rest first
        g_proofZ = ENTITY::GET_ENTITY_COORDS(g_proof, FALSE).z;
        const float up = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(g_proof, FALSE);
        const float straight = ENTITY::GET_ENTITY_UPRIGHT_VALUE(g_proof);
        g_proofUp = straight > 0.96f && up > 0.1f && up < 1.2f ? up : 0.6f;
        line(fmt("mirror: the car for the proof: upright %.2f, its middle %.2f m over the ground", straight, up));
        ENTITY::FREEZE_ENTITY_POSITION(g_proof, TRUE);
        return true;
    });
    addYourCar();
    addStanding("Real mirror: the wide one, by day", [] { skyKeep(), CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE); }, true);
    addStanding("Real mirror: the wide one, at another place", [] { vhgs::g_place[vhgs::W_MIRROR] = {0.06f, 0.22f}, vhgs::standsAgain(); });
    addStanding("Real mirror: the wide one, the largest size", [] { vhgs::g_place[vhgs::W_MIRROR] = {}, vhgs::standsAgain(), vhgs::sizeOf(vhgs::W_MIRROR) = 10; });
    addStanding("Real mirror: the wide one, by night, a car with its lights on", [] {
        vhgs::sizeOf(vhgs::W_MIRROR) = 4;
        CLOCK::SET_CLOCK_TIME(23, 0, 0, FALSE);
        if (thereIs(g_proof) > 0.5) VEHICLE::SET_VEHICLE_ENGINE_ON(g_proof, TRUE, TRUE, FALSE), VEHICLE::SET_VEHICLE_LIGHTS(g_proof, 3);
    });
    once("mirror: day again", [] { CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE); });
    viewTo(true);
    addInside("Real mirror: none from inside the car");
    viewTo(false);
    if (!g_onlyWide) {
        for (int i = 1; i < vhgs::kGlassCount; ++i) addStanding(std::string("Real mirror: ") + vhgs::kGlasses[i].name, [i] { press("View" VH_IN "Real mirror: model", i); }, true, i == kCurved);
        once("mirror: the wide one again", [] { press("View" VH_IN "Real mirror: model", 0); });
        addReversing();
    }
    addDriving("Real mirror: the wide one, driving with traffic behind");
    if (!g_onlyWide) addTurning("Real mirror: the wide one, the camera turned while driving");
    leaveCar(true);
    once("mirror: the verdict", [] {
        line("mirror: VERDICT " + (g_mirrorSaid.empty() ? std::string("nothing was run") : std::string(g_mirrorBad ? "FAULTS: " : "") + g_mirrorSaid));
        for (const char* k : {"View" VH_IN "Real mirror: model", "View" VH_IN "Rear-view picture", "View" VH_IN "Rear-view widget"}) putBack(k);
        skyBack();
        mirrorEnd();
    });
}
#undef VH_IN
}  // namespace vhrt
