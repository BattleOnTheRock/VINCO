// ---- Real mirror -----------------------------------------------------------------------------------------------------
// 2026-12-22, asked for: a mirror that shows the world and not a drawing of it, and in the shape of the one in a car. So a
// mirror object of the game is held in front of the camera, exactly where the rear-view widget sits, turned so that it
// reflects what is behind you. Its own rim is the frame: nothing drawn can slide beside it (reported 2026-12-22 with two photos).
//   the object   the game's standing bedroom mirror, laid on its side: a wide rounded rectangle, 2.8 times as wide as high. It
//                is held on to the car (it moves with it, so nothing trails behind) and put anew every tick for where the
//                camera is; no collision, removed as soon as it is not needed. The game has no function that scales an object,
//                so it hangs about five metres ahead of the camera, above your car, to look as small as a widget
//   the picture  the game's ordinary reflection of any shiny thing. It is ray traced, so it shows what is behind the camera
// Seen in the game on 2026-12-22 (pictures 250 to 264, 17:41 to 17:43): the wide mirror, the hand mirror and the curved one
// show the road behind, the wide one also a lorry and a parked car. The game's own mirror picture, which it draws in its
// bathrooms, broke the right quarter of the wide one, so it is off unless asked for (g_rmPhase, [Lab], 2026-12-25). That quarter:
// the test had passed the corners of the whole box, a plane square to the box, while the glass leans in it; the picture was there
// only where the glass was within about 0.1 m of that plane. The corners passed now lie on the glass itself. Open: below the horizon
// that quarter was plain white, so whether the road is in this picture is not known. The reversing camera's small picture asks for
// it too (mirrorGlass), and no glass has shown that one. The game's wall mirrors stay invisible outside their rooms: they are
// fixed parts of a room, these three are movable objects (its data: "fragment", flag 0x20000). Included by hud_widgets.inc.
// The cut down the middle (reported 2026-12-29): the wide glass has 54 points and an edge right across it at z 0.8628 of its height, which is its
// middle when it lies on its side, and in a film the cut goes along with the glass. Both pieces have the same normals, the same way round of
// the picture on them and lie in one plane to 0.02 degrees, so the object's shape alone does not explain it. Open.
int g_rmGlass = 0;
int g_rmPhase = 0;       // [Lab] 1: the wide glass shows the game's own mirror picture, 0: the reflection. Goes back to 0 by itself
int g_rmHold = 0;        // [Lab] 1: VINCOHook puts the glass once more in every picture, for the camera of that very picture (mirror_math.h, Held);
                         // 0: only as it is reckoned ahead here. Goes back to 0 by itself
bool g_rmForce = false;  // the release test: also what is known to show nothing
bool g_rmMeasure = false;  // the release test: while g_rmHold is 0, VINCOHook still measures in every picture how far the glass is beside its place
struct GlassModel {
    const char* name;
    uint64_t key;
    int out;                 // the axis through the glass
    float lo[3], hi[3];      // the glass within the box of the object, which also holds a handle, a pole or a stand
    float lean = 0.f;        // vhmirror::Glass
    vhmirror::Housing housing{};
};
constexpr GlassModel kGlasses[] = {
    {"Wide interior mirror", 0x87C4BCAA4E0674F2ull, 1, {-0.2955f, -0.0726f, 0.030f}, {0.2955f, -0.0725f, 1.682f}, 0.175f},  // pictures 260 and 264, lying on its side
    {"Hand mirror", 0xB9E0DBFE336EB713ull, 2, {-0.098f, -0.290f, 0.f}, {0.098f, -0.112f, 0.f}, 0.f, {0.1125f, 0.1020f, 0.0980f, 0.0860f, 0.212f, 0.0165f, 0.f, 0.f, 3.8f}},  // hangs from its handle; picture 250
    {"Curved mirror", 0x9B345D1CC4EEA01Bull, 1, {-0.3445f, -0.031f, -0.337f}, {0.3595f, -0.029f, 0.367f}, 0.f, {0.385f, 0.385f, 0.352f, 0.352f, 0.480f, 0.020f, 0.f, 0.f, 2.f}}};  // its rim in pictures 255 to 258
constexpr int kGlassCount = static_cast<int>(sizeof(kGlasses) / sizeof(kGlasses[0]));
// The reversing camera's small picture is one of the mirror phase, and no glass has shown such a picture yet: pictures 371 and
// 372 hold the parking lines over the plain view. Until one does, the whole view turns.
// A plain reflection cannot take its place: a flat mirror covers only the few degrees that it covers on the screen, so it
// cannot show the ground from the bumper to four metres behind it.
constexpr bool kPictureGlass = false;
int rearHow() { return kPictureGlass || g_rmForce ? g_rearHow : 0; }
struct RealMirror {
    Object glass{};
    uint64_t key = 0, failed = 0;
    vhmirror::Glass box;
    vhmirror::View view;           // what the housing is drawn from
    vhmirror::Pose hung;
    float wide = 0.f, tall = 0.f;
    bool inside = false;           // you look out of the car: nothing hangs then
    const char* why = "";          // it is not seen just now
    vhmirror::Follow follow;       // where the camera will be when the next picture is made; VIEW comes from it
    vhmirror::Follow::Cam cam;     // the camera as the last picture had it
    vhmirror::Witness witness;
    Vehicle car;                   // the one FOLLOW knows
    int frame = 0, lenses = 0;     // the game's count of pictures; how often the lens was measured
    vhmirror::V3 stillAt, stillF;
    float gap = 0.f;               // how far beside its place the glass was in the last picture whose camera is known, in widths of the screen
    float tilt = 0.f;              // and how far from level its long side was there, in degrees
    float offX = 0.f, offY = 0.f, jump = 0.f;  // the same as two numbers, and how much they changed since the picture before
    uint32_t looks = 0;            // pictures measured that way
    float strayed = 0.f;           // metres between where the object is and where it was put
    float askedX = 0.f, askedY = 0.f;
    float age = 0.f;               // how old the camera was that was read, in milliseconds
    int ray = 0;
    uint32_t hits = 0;             // of the last three rays from the camera to the glass
    int order = 2, wrong = 0, orders = 0;  // rotation order, checked against how the object really stands
    vhmirror::V3 want[3];
    bool wanted = false, blocked = false, shown = false, passing = false, told = false, marked = false;
    ULONGLONG freeSince = 0;
    float sx = 0.5f * 9.f / 16.f, sy = 0.5f;  // screen per tangent of the view
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;  // where the glass is on the screen
    ULONGLONG since = 0, retry = 0, tick = 0;
    float ms = 0.f, before = 0.f;  // a tick's length, now and before the mirror came
    int state = 0;
    bool pic = false;              // it shows the reversing camera and no reflection (rear_picture.inc)
    bool covered = false;          // your own car stands between the camera and the glass
    ULONGLONG coveredFor = 0;
    float carLo[4] = {}, carHi[4] = {};
    uint64_t carModel = 0;
    int own = 0;                   // and what VINCOHook says to that
    uint32_t views = 0;
    ULONGLONG proved[2] = {};      // how long the mirror and the camera have run in this session
    uint32_t counts[4] = {}, first[4] = {};
    vhmirror::Trial trial;         // of the game's own mirror picture in the wide glass
    const char* back = "";         // why it went back to the reflection in this session
    bool holdAsked = false;        // VINCOHook is asked to put the glass in every picture (g_rmHold)
    int hold = 0;                  // and what it says: -1 not possible, 0 no object, 1 waiting for a picture, 2 held
    VincoMirrorHeld held{}, heldFirst{};  // its count: now, and when it was first asked
    ULONGLONG holdSince = 0;       // the last tick at which a picture had it held, or it was first asked
    std::string holdBack;          // why it went back to reckoning ahead in this session
} g_rm;
const vhmirror::Housing& rmHousing() { return kGlasses[std::clamp(g_rmGlass, 0, kGlassCount - 1)].housing; }
bool rmWide() { return g_rmGlass <= 0 && !g_rearPic; }
bool realMirrorPhase() { return g_rmPhase == 1 && ::g_labsEnabled && rmWide(); }
bool realMirrorHolds() { return g_rmHold == 1 && ::g_labsEnabled && vinco::has(&VincoHook::mirrorHold); }
// VINCOHook lets go of the glass: before it is hidden or removed, and when the row is switched off. Costs nothing while it was not asked.
void realMirrorHoldOff() {
    if (!g_rm.holdAsked) return;
    g_rm.holdAsked = false, g_rm.hold = 0;
    if (vinco::has(&VincoHook::mirrorHold)) vinco::hook->mirrorHold(nullptr, nullptr, nullptr, nullptr);
}
bool realMirrorFailed() { return g_rm.failed != 0 && g_rm.failed == kGlasses[std::clamp(g_rmGlass, 0, kGlassCount - 1)].key; }
bool realMirrorReady() { return g_rm.shown && !g_rm.pic && g_rm.glass.valid(); }
// The height against the width on the screen (0: not known yet): of the glass with its rim.
float realMirrorShape() {
    return rmHousing().outY / rmHousing().outX * g_rm.sy / g_rm.sx;
}

std::filesystem::path realMirrorMark() { return menuFile(L"VINCO_RealMirror.try"); }
// The mark says which of the two had started: the reversing camera's picture or the one in the rear-view mirror.
constexpr const char* kMarkMirror = "the rear-view mirror's picture was just started";
void realMirrorMarkOn() {  // until it has run for twenty seconds, and only while it is seen: a game that ends otherwise leaves no mark
    if (g_rm.marked || g_rm.proved[g_rm.pic] > 20000) return;
    std::ofstream(realMirrorMark(), std::ios::binary) << (g_rm.pic ? "the mirror phase was just started" : kMarkMirror) << '\n';
    g_rm.marked = true;
}
void realMirrorMarkOff() {
    if (!g_rm.marked) return;
    std::error_code ec;
    std::filesystem::remove(realMirrorMark(), ec);
    g_rm.marked = false;
}
void realMirrorPassOff() {
    if (!g_rm.passing) return;
    g_rm.passing = false, g_rm.state = 0;
    mirrorOff();
    realMirrorMarkOff();
}
// Back to the reflection, for good until it is chosen again.
void realMirrorBack(const char* why) {
    g_rmPhase = 0, g_rm.back = why;
    realMirrorPassOff();
    logLine((std::string("VINCO: real mirror: the game's own mirror picture: back to the reflection (") + why + ")").c_str());
    notify("Real mirror: the game's own mirror picture did not work here, so the glass shows the reflection again");
}
// Back to the place that is reckoned ahead, for good until the row is chosen again.
void realMirrorHoldBack(const std::string& why) {
    g_rmHold = 0, g_rm.holdBack = why;
    realMirrorHoldOff();
    logLine(("VINCO: real mirror: set in every picture: back to the place reckoned ahead (" + why + ")").c_str());
    notify("Real mirror: the glass cannot be set in every picture here, so its place is reckoned ahead again");
}
void realMirrorHide(const char* why) {
    g_rm.why = why;
    realMirrorHoldOff();
    if (!g_rm.shown) return;
    g_rm.shown = g_rm.wanted = false;  // it is put in its place first when it comes back, and shown a tick later
    g_rm.gap = g_rm.tilt = g_rm.jump = 0.f, g_rm.looks = 0;
    realMirrorMarkOff();
    if (g_rm.glass.valid() && ENTITY::DOES_ENTITY_EXIST(g_rm.glass)) ENTITY::SET_ENTITY_VISIBLE(g_rm.glass, FALSE);
}
void realMirrorGone(const char* why) {
    realMirrorPassOff();
    realMirrorHoldOff();  // before the object goes: VINCOHook must not write into what is not ours any more
    if (!g_rm.glass.valid()) return;
    removeEntity(g_rm.glass);
    g_rm.glass = Object{};
    g_rm.why = why, g_rm.gap = g_rm.tilt = g_rm.jump = 0.f, g_rm.looks = 0, g_rm.hits = 0;
    g_rm.shown = g_rm.wanted = g_rm.blocked = g_rm.inside = false;
    static int logs = 0;
    if (logs++ < 30) logLine((std::string("VINCO: real mirror: gone (") + why + ")").c_str());
}
vhmirror::V3 rmV(const Vector3& a) { return {a.x, a.y, a.z}; }
Vector3 rmV(const vhmirror::V3& a) { return vec(a.x, a.y, a.z); }
void rearPicBox(float& x, float& y, float& w, float& h);  // rear_picture.inc
void rearEyeSet(float aspect);
// Which axis of the object goes through the glass and which are its sides, from its box and what the list knows about it.
bool glassBox(const GlassModel& model, const float* lo, const float* hi, vhmirror::Glass& g) {
    float size[3];
    for (int i = 0; i < 3; ++i) {
        const bool own = model.hi[i] > model.lo[i];
        g.lo[i] = own ? model.lo[i] : lo[i], g.hi[i] = own ? model.hi[i] : hi[i], size[i] = g.hi[i] - g.lo[i];
        if (!std::isfinite(size[i]) || size[i] < 0.f || size[i] >= 12.f) return false;
    }
    g.out = model.out, g.lean = model.lean, g.flip = false;
    g.along = (g.out + 1) % 3, g.up = (g.out + 2) % 3;
    if (size[g.up] > size[g.along]) std::swap(g.along, g.up);
    return size[g.up] >= 0.03f;
}
bool realMirrorMake(const Vehicle& mine) {
    const GlassModel& model = kGlasses[std::clamp(g_rmGlass, 0, kGlassCount - 1)];
    const ULONGLONG now = GetTickCount64();
    if (g_rm.failed == model.key || now < g_rm.retry) return false;
    g_rm.retry = now + 3000;
    char b[260];
    Object made{};
    if (!spawnObject(model.key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, vec(0.f, 0.f, 4.f)), &made) || !made.valid()) {
        g_rm.failed = model.key;
        snprintf(b, sizeof(b), "VINCO: real mirror: %s (0x%016llX) could not be made", model.name, static_cast<unsigned long long>(model.key));
        logLine(b);
        notify(std::string("Real mirror: the game did not make this glass (") + model.name + ") - choose another one");
        return false;
    }
    g_rm.glass = made, g_rm.key = model.key;
    g_rm.shown = g_rm.wanted = g_rm.told = false;
    g_rm.wrong = g_rm.orders = 0;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(made, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(made, FALSE);
    ENTITY::SET_ENTITY_COLLISION(made, FALSE, FALSE, FALSE);
    ENTITY::SET_ENTITY_INVINCIBLE(made, TRUE);
    // Its size: the native takes the model's 64-bit key (read in the game file: the whole cell goes to the lookup).
    alignas(16) float lo[4] = {}, hi[4] = {};
    vh::invoke<void>(0x2FAB58182347222Aull, model.key, lo, hi);  // GET_MODEL_DIMENSIONS
    const bool good = glassBox(model, lo, hi, g_rm.box);
    snprintf(b, sizeof(b), "VINCO: real mirror: %s 0x%016llX, box %.3f %.3f %.3f to %.3f %.3f %.3f, thin along %c, long along %c", model.name,
             static_cast<unsigned long long>(model.key), lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], "xyz"[g_rm.box.out], "xyz"[g_rm.box.along]);
    logLine(b);
    if (!good) {
        g_rm.failed = model.key;
        realMirrorGone("no usable size");
        notify(std::string("Real mirror: this glass has no usable size (") + model.name + ") - choose another one");
        return false;
    }
    g_rm.wide = vhmirror::longSide(g_rm.box), g_rm.tall = g_rm.box.hi[g_rm.box.up] - g_rm.box.lo[g_rm.box.up];
    return false;  // it stands next tick: the call above waited some frames, so what the caller read is old
}
// Where the car and the camera are, as the last frame showed them; everything below is reckoned in the car's own frame.
struct CarFrame { vhmirror::V3 at, axis[3]; };
bool frameOf(const Entity& e, CarFrame& c) {
    const Vector3 step[3] = {vec(1.f, 0.f, 0.f), vec(0.f, 1.f, 0.f), vec(0.f, 0.f, 1.f)};
    c.at = rmV(ENTITY::GET_ENTITY_COORDS(e, FALSE));
    for (int i = 0; i < 3; ++i) c.axis[i] = vhmirror::unit(vhmirror::sum(rmV(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(e, step[i])), c.at, -1.f));
    return std::isfinite(c.at.x) && std::isfinite(c.axis[0].x);
}
vhmirror::V3 inFrame(const CarFrame& c, const vhmirror::V3& a) { return {vhmirror::dot(a, c.axis[0]), vhmirror::dot(a, c.axis[1]), vhmirror::dot(a, c.axis[2])}; }
// A camera from the place and the three angles that the game gives for it.
vhmirror::Follow::Cam cameraOf(const Vector3& at, const Vector3& rot) {
    using namespace vhmirror;
    const float k = g_rotUnits == 1 ? 0.0174533f : 1.f, p = rot.x * k, l = rot.y * k, y = rot.z * k;
    const V3 f = {-std::sin(y) * std::cos(p), std::cos(y) * std::cos(p), std::sin(p)}, flat = {std::cos(y), std::sin(y), 0.f}, top = cross(flat, f);
    return {rmV(at), f, sum(sum({}, top, std::cos(l)), flat, std::sin(l))};  // with its roll
}
// The camera of the next picture, in the frame of the car as it will stand there. The one that can be read belongs to a picture that is
// already done; how old it is and how it goes on is reckoned by vhmirror::Follow (mirror_math.h). Until 2026-12-24 that was done here by
// the clock on the wall and in the frame of the bumping car: the glass hung beside its place, the more the faster you drove, and shook.
bool realMirrorView(const Vehicle& mine, const CarFrame& car, vhmirror::View& v) {
    using namespace vhmirror;
    const Vector3 at = CAM::GET_FINAL_RENDERED_CAM_COORD(), rot = CAM::GET_FINAL_RENDERED_CAM_ROT(2), at2 = CAM::GET_GAMEPLAY_CAM_COORD(), rot2 = CAM::GET_GAMEPLAY_CAM_ROT(2);
    const float fov = CAM::GET_FINAL_RENDERED_CAM_FOV();
    if (!vinco::finite(at) || !vinco::finite(rot) || !(fov > 5.f && fov < 140.f)) return false;
    const Follow::Cam cam = cameraOf(at, rot), young = cameraOf(at2, rot2);
    v.t = std::tan(fov * 0.5f * 0.0174533f);
    // One point through the game's own projection says how wide a tangent is on this screen. That projection may belong to another picture
    // than the camera that is read, so it is measured while the camera stands still, and otherwise only until there is a first number.
    const V3 went = sum(cam.at, g_rm.stillAt, -1.f), swung = sum(cam.f, g_rm.stillF, -1.f);
    const bool still = dot(went, went) < 4e-6f && dot(swung, swung) < 1e-7f;
    g_rm.stillAt = cam.at, g_rm.stillF = cam.f;
    if (still || g_rm.lenses < 20) {
        const V3 r = unit(cross(cam.f, cam.u)), u = cross(r, cam.f);
        if (const auto on = screenPlace(rmV(sum(sum(sum(cam.at, cam.f, 10.f), r, 5.f * v.t * 16.f / 9.f), u, 5.f * v.t)))) {
            const float kx = (on.x - 0.5f) / (0.5f * 16.f / 9.f), ky = (0.5f - on.y) / 0.5f;
            if (kx > 0.12f && kx < 0.9f && ky > 0.2f && ky < 1.5f) g_rm.sx += (kx - g_rm.sx) * 0.3f, g_rm.sy += (ky - g_rm.sy) * 0.3f, ++g_rm.lenses;
        }
    }
    v.sx = g_rm.sx, v.sy = g_rm.sy;
    g_rm.frame = MISC::GET_FRAME_COUNT();
    if (!(g_rm.car == mine)) g_rm.car = mine, g_rm.follow.forget();
    Follow::Car stands;
    stands.at = car.at, std::copy(car.axis, car.axis + 3, stands.axis);
    g_rm.witness.stood(g_rm.frame, stands);
    g_rm.cam = cam;
    const float step = MISC::GET_FRAME_TIME();
    g_rm.age = g_rm.follow.age * 1000.f * std::clamp(step, 0.f, 0.2f);
    Follow::Cam next;
    g_rm.follow.next(g_rm.frame, step, stands, cam, vinco::finite(at2) && vinco::finite(rot2) ? &young : nullptr, next);
    v.at = next.at, v.f = next.f, v.top = g_rm.follow.up;
    v.r = unit(cross(next.f, next.u)), v.u = cross(v.r, v.f);
    return std::isfinite(v.at.x) && std::isfinite(v.f.x) && std::isfinite(v.r.x);
}
// Your own car between the camera and the glass (seen 2026-12-22: the frame lay over the roof, the glass was behind it), or the
// road: low on the screen the glass would hang under it.
bool realMirrorCovered(const Vehicle& mine, const vhmirror::V3& eye, const vhmirror::V3& glass) {
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(mine);
    if (model != g_rm.carModel) {
        g_rm.carModel = model;
        alignas(16) float lo[4] = {}, hi[4] = {};
        vh::invoke<void>(0x2FAB58182347222Aull, model, lo, hi);  // GET_MODEL_DIMENSIONS
        memcpy(g_rm.carLo, lo, sizeof(lo)), memcpy(g_rm.carHi, hi, sizeof(hi));
    }
    if (glass.z - 0.3f * g_rm.tall < g_rm.carLo[2]) return true;
    const float a[3] = {eye.x, eye.y, eye.z}, b[3] = {glass.x, glass.y, glass.z};
    float in = 0.f, out = 1.f;
    bool inside = true;
    for (int i = 0; i < 3; ++i) {
        const float lo = g_rm.carLo[i] * 0.85f, hi = g_rm.carHi[i] * 0.85f, d = b[i] - a[i];
        if (!(hi > lo) || hi - lo > 40.f) return false;
        inside = inside && a[i] > lo && a[i] < hi;
        if (std::fabs(d) < 1e-4f) { if (a[i] < lo || a[i] > hi) return false; continue; }
        const float p = (lo - a[i]) / d, q = (hi - a[i]) / d;
        in = std::max(in, std::min(p, q)), out = std::min(out, std::max(p, q));
    }
    return !inside && in < out;  // from inside the car nothing of it is in the way
}
// Something of the world between the eye and the glass. One ray a tick, in turn to the middle of the glass and to its left and right;
// two of the last three have to be stopped, so that a post that flies by does not switch the picture off. Leaves do not count.
bool realMirrorBlocked(const Vehicle& mine, const CarFrame& car, const vhmirror::Pose& p) {
    using namespace vinco::viewing;
    using vhmirror::sum;
    constexpr float kBeside[3] = {0.f, -0.4f, 0.4f};  // in widths of the glass
    const auto world = [&car](const vhmirror::V3& a) { return rmV(sum(sum(sum(car.at, car.axis[0], a.x), car.axis[1], a.y), car.axis[2], a.z)); };
    g_rm.ray = (g_rm.ray + 1) % 3;
    const auto hit = ray(rmV(g_rm.cam.at), world(sum(p.middle, p.along, kBeside[g_rm.ray] * g_rm.wide)), mine, kWorld | kVehicles | kThings);
    const uint32_t bit = 1u << g_rm.ray;
    g_rm.hits = (g_rm.hits & 7u & ~bit) | (hit.any && hit.thing != g_rm.glass ? bit : 0u);  // the glass itself is what we look at
    // Once away it stays away until all three have been free for a third of a second: under a row of trees it went on and off (2026-12-24).
    const ULONGLONG now = GetTickCount64();
    if (g_rm.hits == 7u || g_rm.hits == 3u || g_rm.hits == 5u || g_rm.hits == 6u) g_rm.blocked = true;
    if (g_rm.hits || !g_rm.freeSince) g_rm.freeSince = now;
    if (g_rm.blocked && now - g_rm.freeSince > 330) g_rm.blocked = false;
    return g_rm.blocked;
}
// How the object really stands against how it was asked to: the order of the three angles is an assumption until then.
void realMirrorCheck(const CarFrame& car) {
    if (!g_rm.wanted || g_rm.orders > 5) return;
    CarFrame is;
    if (!frameOf(g_rm.glass, is)) return;
    const vhmirror::V3 stray = vhmirror::sum(inFrame(car, vhmirror::sum(is.at, car.at, -1.f)), g_rm.hung.offset, -1.f);
    g_rm.strayed = std::sqrt(vhmirror::dot(stray, stray));  // above a few centimetres while driving: the game holds it to the car of another moment
    float off = 0.f;
    if (g_rm.hold == 2 && realMirrorHolds()) return;  // VINCOHook put it for the picture's camera: it does not stand as it was asked to here, and is not meant to
    for (int i = 0; i < 3; ++i) off = std::max(off, 1.f - vhmirror::dot(inFrame(car, is.axis[i]), g_rm.want[i]));
    if (off < 0.02f) { g_rm.wrong = 0; return; }
    if (++g_rm.wrong < 8) return;
    g_rm.wrong = 0;
    char b[140];
    ++g_rm.orders;
    if (g_rm.orders > 5) snprintf(b, sizeof(b), "VINCO: real mirror: the glass does not turn as asked, off by %.2f, no angle order left", off);
    else {
        g_rm.order = (g_rm.order + 1) % 6;
        snprintf(b, sizeof(b), "VINCO: real mirror: the glass stood wrong by %.2f, now angle order %d", off, g_rm.order);
    }
    logLine(b);
}
void realMirrorTick() {
    // A mark left from the last run: the game ended in the first seconds of the mirror phase with our glass.
    static bool looked = false;
    if (!looked) {
        looked = true;
        std::error_code ec;
        if (std::filesystem::exists(realMirrorMark(), ec)) {
            std::string mark;
            { std::ifstream in(realMirrorMark(), std::ios::binary); std::getline(in, mark); }
            std::filesystem::remove(realMirrorMark(), ec);
            if (mark == kMarkMirror) realMirrorBack("the game ended right after it started last time");
            else {
                g_rearHow = 0;
                logLine("VINCO: real mirror: the last run ended just after the game's own mirror picture started - reversing camera back to the whole view");
                notify("Reversing camera: the game ended right after the small picture started last time, so the whole view turns again");
            }
        }
    }
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG passed = g_rm.tick && now - g_rm.tick < 400 ? now - g_rm.tick : 0;
    if (passed) g_rm.ms += (static_cast<float>(passed) - g_rm.ms) * 0.02f;
    g_rm.tick = now;
    const bool pic = g_rearPic, ready = g_rearCam && rearHow() > 0;  // ready: the glass waits, unseen, for the car to roll back
    const bool show = pic || (g_mirrorWidget && g_mirrorLook == 0), on = show || ready;
    if (!on && !g_rm.glass.valid() && !g_rm.passing) return;
    Vehicle mine = on ? roadVehicle() : Vehicle{};
    if (!on || !mine.valid() || !playing()) return realMirrorGone(!on ? "switched off" : !mine.valid() ? "not at the wheel" : "a scene or a load");
    if (g_rm.glass.valid() && !ENTITY::DOES_ENTITY_EXIST(g_rm.glass)) realMirrorGone("the game took it away");
    if (g_rm.glass.valid() && g_rm.key != kGlasses[std::clamp(g_rmGlass, 0, kGlassCount - 1)].key) realMirrorGone("another glass was chosen"), g_rm.retry = 0;
    // Hidden for a moment: the hooks stay, a quarter of a second without a call ends our mirror (switching them stops every thread).
    if (screen() || g_widgetsHidden || g_rearHandle >= 0 || g_freecam || ::g_arrange || vstudio::g_open) return realMirrorHide("a menu, a scene or another camera");
    if (!pic && g_scene.level(vhscene::MIRROR_) == vhscene::HIDDEN) return realMirrorHide("not now (what is shown when)");
    if (!g_rm.glass.valid()) { realMirrorMake(mine); return; }
    if (!show) return realMirrorHide("not asked for");
    if (pic != g_rm.pic) {  // from a mirror to the camera or back: away for a moment, so nobody sees it move
        realMirrorHide("from the mirror to the camera or back");
        g_rm.pic = pic, g_rm.wanted = false, g_rm.told = false, g_rm.since = now, g_rm.own = 0;
        memcpy(g_rm.first, g_rm.counts, sizeof(g_rm.first));
        if (!pic) ::mirrorView(Entity{}, nullptr, nullptr);
    }
    CarFrame car;
    vhmirror::View v;
    if (!frameOf(mine, car) || !realMirrorView(mine, car, v)) return realMirrorHide("the game gave no camera");
    realMirrorCheck(car);
    g_rm.inside = CAM::IS_CINEMATIC_FIRST_PERSON_VEHICLE_INTERIOR_CAM_RENDERING() != FALSE /* really the idle camera: no place for a mirror either */ || CAM::IS_FIRST_PERSON_CAMERA_ACTIVE(FALSE, FALSE, FALSE) != FALSE ||
                  (std::fabs(v.at.x) < 0.8f * g_rm.carHi[0] && v.at.y > 0.8f * g_rm.carLo[1] && v.at.y < 0.8f * g_rm.carHi[1] && v.at.z > g_rm.carLo[2] && v.at.z < g_rm.carHi[2]);  // the game's own words said no on 2026-12-22
    // From inside there is nothing to hang: the glass is 1.75 m wide and cannot be made smaller, so it would have to be out in
    // front, behind the roof lining (picture 055 of 2026-12-22, 18:30: only the housing was left). The car has its own mirror there.
    if (g_rm.inside && !pic) return realMirrorHide("the view from inside");
    // Where the glass was in the picture whose camera is known now, against where it was meant to be, and whether it was level there.
    if (g_rm.shown && !pic) {
        float aside = 0.f, down = 0.f, tilt = 0.f;
        if (g_rm.witness.look(g_rm.frame, g_rm.follow.age, g_rm.cam, v, g_rm.wide, aside, down, tilt)) {
            g_rm.jump = g_rm.looks ? std::hypot(aside - g_rm.offX, down - g_rm.offY) : 0.f;
            g_rm.offX = aside, g_rm.offY = down, g_rm.gap = std::hypot(aside, down), g_rm.tilt = tilt, ++g_rm.looks;
        }
    }
    // Through the middle of the widget, turned so that it looks back along the car (mirror_math.h).
    float x, y, w, h;
    if (pic) rearPicBox(x, y, w, h);
    else mirrorBox(x, y, w, h);
    const float cx = x + w / 2, cy = y + h / 2;
    const float glassW = w * g_rm.wide / (2.f * rmHousing().outX);
    vhmirror::Pose p;
    if (!(pic ? vhmirror::face(v, g_rm.box, cx, cy, glassW, p) : vhmirror::hang(v, g_rm.box, cx, cy, glassW, p))) return realMirrorHide("the camera looks back or stands beside the car");
    if (rmWide()) {  // its stand is behind one end; looked at from that side it would show, so it goes to the other end
        const float aside = vhmirror::dot(vhmirror::sum(v.at, p.middle, -1.f), p.along) / p.far_;
        if (aside > 0.10f) g_rm.box.flip = true;
        else if (aside < 0.03f) g_rm.box.flip = false;
    }
    g_rm.x = p.x, g_rm.y = p.y, g_rm.w = p.w, g_rm.h = p.h, g_rm.view = v, g_rm.hung = p;
    vhmirror::onScreen(v, p, 0.f, 0.f, g_rm.askedX, g_rm.askedY);
    g_rm.covered = realMirrorCovered(mine, v.at, p.middle);
    g_rm.coveredFor = g_rm.covered ? g_rm.coveredFor + passed : 0;
    if (!pic && !g_mirrorLifted && placed(W_MIRROR) && g_rm.coveredFor > 1000) {
        g_mirrorLifted = true, g_mirrorLiftedFrom = g_place[W_MIRROR];
        logLine("VINCO: real mirror: your own car or the road hides the glass at this place, it hangs at the top centre");
        notify("Real mirror: your car or the road would hide the glass there, so it hangs at the top centre. Arrange widgets gives it another place");
    }
    if (!pic && (g_rm.coveredFor > 150 || realMirrorBlocked(mine, car, p))) return realMirrorHide(g_rm.covered ? "your own car or the road is in the way" : "something is in the way");
    ENTITY::ATTACH_ENTITY_TO_ENTITY(g_rm.glass, mine, -1, rmV(p.offset), rmV(p.turn), FALSE, FALSE, FALSE, FALSE, g_rm.order);
    g_rm.witness.hung(g_rm.frame, p, g_rm.askedX, g_rm.askedY);
    for (int i = 0; i < 3; ++i) g_rm.want[i] = p.axis[i];
    if (!g_rm.wanted) { g_rm.wanted = true; return; }  // shown once it stands in its place
    if (!g_rm.shown) {
        ENTITY::SET_ENTITY_VISIBLE(g_rm.glass, TRUE);
        g_rm.shown = true, g_rm.why = "", g_rm.since = now, g_rm.before = g_rm.ms;
    }
    // Once more in every picture, for the camera of that picture (g_rmHold). The place above stays what VINCOHook starts from and the way
    // back: when it says no, or no picture has had the glass held for three seconds, the row goes back by itself.
    if (!pic && (realMirrorHolds() || (g_rmMeasure && vinco::has(&VincoHook::mirrorHold)))) {
        VincoMirrorHold how{};
        for (int i = 0; i < 3; ++i) how.lo[i] = g_rm.box.lo[i], how.hi[i] = g_rm.box.hi[i];
        how.out = g_rm.box.out, how.along = g_rm.box.along, how.up = g_rm.box.up, how.turned = g_rm.box.turned, how.flip = g_rm.box.flip, how.lean = g_rm.box.lean;
        how.cx = cx, how.cy = cy, how.width = glassW;
        const vhmirror::V3 top = g_rm.follow.upright();
        how.top[0] = top.x, how.top[1] = top.y, how.top[2] = top.z;
        how.lensX = v.sx / v.t, how.lensY = v.sy / v.t, how.measure = !realMirrorHolds();
        const VincoRef glass = vinco::detail::ref(g_rm.glass), carRef = vinco::detail::ref(mine);
        g_rm.hold = vinco::hook->mirrorHold(&glass, &carRef, &how, &g_rm.held);
        if (!g_rm.holdAsked) {
            static int lines = 0;  // the log line with its numbers: for the first times in a run, it is asked anew after every menu
            g_rm.holdAsked = true, g_rm.holdSince = now, g_rm.heldFirst = g_rm.held;
            if (lines++ < 8) g_rm.told = false, g_rm.since = now;
        }
        if (g_rm.hold == 2) g_rm.holdSince = now;
        if (how.measure) {  // nothing depends on it: when it cannot be measured, it is not
            if (g_rm.hold < 0) g_rmMeasure = false, realMirrorHoldOff();
        } else if (g_rm.hold < 0) realMirrorHoldBack("VINCOHook cannot do it in this run, see its log");
        else if (now - g_rm.holdSince > 3000) {
            const VincoMirrorHeld &a = g_rm.heldFirst, &b = g_rm.held;
            char why[420];
            snprintf(why, sizeof(why), "no picture had it held for three seconds: %u pictures went by, no camera in %u, another lens in %u (the picture's %.4f x %.4f, measured here %.4f x %.4f), no place in %u, too far from its place in %u, faults %u",
                     b.left - a.left, b.why[0] - a.why[0], b.why[1] - a.why[1], b.lensX, b.lensY, how.lensX, how.lensY, b.why[2] - a.why[2], b.why[3] - a.why[3], b.faults);
            realMirrorHoldBack(why);
        }
    } else realMirrorHoldOff();

    if (pic) {
        rearEyeSet((p.w / v.sx) / std::max(1e-4f, p.h / v.sy));
        const vhmirror::Rear& e = g_rearEye;
        const float eye[11] = {e.at.x, e.at.y, e.at.z, e.f.x, e.f.y, e.f.z, e.u.x, e.u.y, e.u.z, e.tx, e.ty};
        g_rm.own = ::mirrorView(mine, eye, &g_rm.views);
        if (g_rm.own < 0) {
            g_rearHow = 0;
            rearCamOff("no second camera");
            notify("Reversing camera: a small picture cannot be shown here (see the VINCOHook log) - now the whole view turns");
            return realMirrorHide("no second camera");
        }
    }
    if (pic || realMirrorPhase()) {
        realMirrorMarkOn();
        if (!g_rm.passing) {
            g_rm.passing = true, g_rm.told = false, g_rm.since = now;
            if (!pic) g_rm.before = g_rm.ms, g_rm.back = "";  // what it costs: a tick's length against the reflection's
            uint32_t start[4] = {};
            g_rm.state = ::mirrorGlass(g_rm.glass, &p.corner[0][0], start);
            memcpy(g_rm.first, start, sizeof(start)), memcpy(g_rm.counts, start, sizeof(start));
            g_rm.trial.begin(start);
        } else g_rm.state = ::mirrorGlass(g_rm.glass, &p.corner[0][0], g_rm.counts);
        if (!pic) {
            constexpr const char* kWhy[] = {"", "VINCOHook refused it", "a fault", "the game did not take it", "the game did not draw it"};
            const vhmirror::Trial::Verdict is = g_rm.trial.look(g_rm.state, g_rm.counts, static_cast<float>(passed));
            if (is != vhmirror::Trial::GOES_ON) realMirrorBack(kWhy[is]);
        } else if (g_rm.state < 0) {
            g_rearHow = 0;
            realMirrorPassOff();
            notify("Reversing camera: a small picture cannot be shown here (see the VINCOHook log) - now the whole view turns");
        }
        if (g_rm.state == 2) g_rm.proved[pic] += passed;
        if (g_rm.marked && g_rm.proved[pic] > 20000) realMirrorMarkOff();
    } else if (g_rm.passing) {
        realMirrorPassOff();
        g_rm.told = false, g_rm.since = now, g_rm.before = g_rm.ms;  // the log line once more, now for the reflection
    }

    if (!g_rm.told && now - g_rm.since > 5000) {
        g_rm.told = true;
        CarFrame is;
        float gx = -1.f, gy = -1.f;  // where the middle of the glass really is on the screen
        if (frameOf(g_rm.glass, is))
            if (const auto seen = screenPlace(rmV(vhmirror::sum(vhmirror::sum(vhmirror::sum(is.at, is.axis[0], p.centre.x), is.axis[1], p.centre.y), is.axis[2], p.centre.z)))) gx = seen.x, gy = seen.y;
        vhmirror::V3 lands;
        float metres = 0.f;  // the middle of the glass meets the road that far behind it
        vhmirror::looksAt(v.at, p.middle, p.out, g_rm.carLo[2], lands, metres);
        char b[700];
        snprintf(b, sizeof(b), "VINCO: real mirror: %s, %s: %.2f m away, on screen %.3f %.3f (asked %.3f %.3f), size %.3f x %.3f, "
                 "it looks at the road %.0f m behind it, the camera is read %.1f frames late%s, %.4f of the screen beside its place, state %d, frames %u, drawn %u, the game's own %u, faults %u, own camera %d (%u pictures), tick %.1f ms (%.1f before)",
                 kGlasses[std::clamp(g_rmGlass, 0, kGlassCount - 1)].name, pic ? "the reversing camera" : g_rm.passing ? "a mirror with the game's own mirror picture" : "a mirror", p.far_, gx, gy, cx, cy,
                 g_rm.w, g_rm.h, metres, g_rm.follow.age, g_rm.follow.young ? " and a younger one is used" : "", g_rm.gap, g_rm.state, g_rm.counts[0] - g_rm.first[0], g_rm.counts[1] - g_rm.first[1], g_rm.counts[2] - g_rm.first[2], g_rm.counts[3], g_rm.own, g_rm.views, g_rm.ms, g_rm.before);
        logLine(b);
        if (g_rm.holdAsked) {  // what VINCOHook counted since it was asked: its own measure of how far reckoning ahead was wrong, picture by picture
            const VincoMirrorHeld &a = g_rm.heldFirst, &n = g_rm.held;
            snprintf(b, sizeof(b), "VINCO: real mirror: set in every picture: state %d, held in %u pictures, left alone in %u (no camera %u, another lens %u, no place %u, too far %u), faults %u; "
                     "reckoned ahead it was %.4f of the screen beside its place on average and %.4f at most, and up to %.1f %% too near or too far; %.4f ms a picture, %.3f at most; lens %.4f x %.4f, measured here %.4f x %.4f",
                     g_rm.hold, n.held - a.held, n.left - a.left, n.why[0] - a.why[0], n.why[1] - a.why[1], n.why[2] - a.why[2], n.why[3] - a.why[3], n.faults, n.mean, n.most, 100.f * n.deepMost,
                     n.ms / static_cast<float>(std::max(1u, n.held + n.left)), n.msMost, n.lensX, n.lensY, v.sx / v.t, v.sy / v.t);
            logLine(b);
        }
    }
}
// For Arrange, where no glass hangs: a slim black housing with a small mount. AT says where a point of the glass (metres from its middle) is on the screen. Solid at every opacity of
// the widget: a see-through one would show the grey rim.
template <class At> void drawHousing(uint32_t rim, At at) {
    if (!widgetPoly()) return;
    const auto draw = [&](float* xy, int n, uint32_t c) {
        for (int i = 0; i < n; ++i) { float x = 0.f, y = 0.f; if (!at(xy[2 * i], xy[2 * i + 1], x, y)) return; xy[2 * i] = x, xy[2 * i + 1] = y; }
        widgetPoly()(xy, n, c | 0xFF);
    };
    float mount[12], part[4 * vhmirror::kQuarter];
    vhmirror::mountOf(rmHousing(), mount), draw(mount, 6, 0x0B0F15FF);  // the mount stays dark: only the rim lights up
    for (int q = 0; q < 4; ++q) vhmirror::housing(rmHousing(), q, part), draw(part, 2 * vhmirror::kQuarter, rim);
}
// Into the widget's box, for the picture in Arrange, where nothing hangs. X, Y, W, H become its opening; RIM 0: only that.
void housingIn(float& x, float& y, float& w, float& h, uint32_t rim) {
    const vhmirror::Housing& k = rmHousing();
    const float bx = x, by = y, bw = w, bh = h;
    if (rim) drawHousing(rim, [&](float mx, float my, float& sx, float& sy) { return sx = xfX(bx + bw * (0.5f + 0.5f * mx / k.outX)), sy = xfY(by + bh * (0.5f - 0.5f * my / k.outY)), true; });
    w = bw * k.inX / k.outX, h = bh * k.inY / k.outY, x = bx + (bw - w) / 2, y = by + (bh - h) / 2;
}
// Under the glass while a siren is behind you: a small light in a fixed place on the screen. It touches nothing, so it cannot slide.
constexpr float kUnderGlass = 0.0100f;  // clear of the rim, also when the glass is a little beside its place
void realMirrorSiren(bool blue, float middle, float under) {
    const float w = 0.0280f;
    wRound(middle - w / 2 + (blue ? -0.55f : 0.55f) * w, under + kUnderGlass, w, 0.0060f, 0.0030f, blue ? 0x2A56D8FF : 0xC22A2AFF);
}
// And at its left end how far away the nearest one behind you is.
void realMirrorDistance(float metres, float left, float under) {
    wRound(left + 0.0080f, under + kUnderGlass - 0.0030f, 0.0270f, 0.0150f, 0.004f, 0x080B1190);
    wText(mirrorMetres(metres).c_str(), left + 0.0325f, under + kUnderGlass - 0.0020f, 0.0115f, nearColour(metres, 0xF2F5F8FF), 2);
}
