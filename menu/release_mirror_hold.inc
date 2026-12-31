// Release test, part "mirrorhold" (2026-12-31): the real mirror while you drive, measured from what the screen shows. The owner's three
// complaints, through many repairs: it shakes, its picture is poor, and its rim does not sit flush. By itself with the word "mirrorhold" in
// VINCO_ReleaseTest.txt, and question 954 of round b. It gets car, road, hour and weather by itself; nobody is needed.
// A is the glass as the menu reckons its place ahead, B the row "Real mirror: steadying" at "Set in every picture" (VINCOHook puts it once
// more for the camera of each picture). Both on the same roads, one after the other:
//   1 noon, clear   2 evening, cloudy   3 evening, the camera swung   4 night   5 evening, faster
// In each: sixty pictures of the rim, point for point as on the screen, some 50 ms apart. What is measured in them stands in
// release_mirror_rim.h, without the game: where the rim sits against the widget, how far it is from its own middle place (the shaking),
// each edge by itself, its width, how askew it is; how fine the picture in the glass is against the plain view beside your car, the cut
// down its middle, and its colours against the plain view. Beside that, picture by picture and without a look at the screen: VINCOHook's
// own count of how far the place reckoned ahead was from where the picture's camera needed it (in A it only measures), and what a
// picture costs.
//   mirror-hold: STEP ...      the numbers of one look            mirror-hold: AGAINST ...   B against A on one road
//   mirror-hold: VERDICT ...   steadier, picture, cost, and overall KEEP (B is the better way), REMOVE or LOOK, with why
// mirror-hold.tsv in the folder of the run has a line for every tick while a look is measured. The first picture of each series is kept.
// A yes needs the rim found: where it does not stand out from the sky (at night), the look says so and counts for nothing.
// Place, road, the car behind and the way back are those of the comparison (release_mirror_compare.inc). Nothing is saved or loaded.
// Included by release_test.inc after release_mirror_compare.inc.
#include "release_mirror_rim.h"
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "
namespace rim = vhrim;
constexpr const char* kSteadyRow = "View" VH_IN "Real mirror: steadying";
enum { kHoldNoon, kHoldEvening, kHoldSwung, kHoldNight, kHoldFast, kHoldSteps };
constexpr const char* kHeldStep[kHoldSteps] = {"1 noon", "2 evening", "3 evening, camera swung", "4 night", "5 evening, faster"};
struct HeldLook {              // one way on one road
    bool done = false, stayed = true, grabbed = false;
    rim::Moves moves;
    int spacing = 0, wide = 0;       // milliseconds from one picture of the series to the next; points across the whole screen
    double detail = NAN, plain = NAN, seam = NAN;  // how fine the picture in the glass is, and the plain view; the cut down the middle
    rim::Tint glass, view;
    std::vector<float> ms;
    int ticks = 0, shown = 0, state = 0;
    uint32_t looks = 0;
    double speed = 0.0, gap = 0.0, gapMost = 0.0;  // metres a second, summed; the menu's own measure of "beside its place", in widths of the screen
    VincoMirrorHeld from{}, to{};    // VINCOHook's count when the look began and at its last tick
};
struct MirrorSteady {
    bool set = false, sample = false, wantB = false, gaveUp = false, swings = false;
    int step = 0, look = 0, refusals = 0, rowWas = 0;
    std::string refused;
    HeldLook seen[kHoldSteps][2];
    LARGE_INTEGER last{};
    int frame = 0;
    uint32_t looksWas = 0;
    std::ofstream rows;
} g_steady;

void mirrorSteadyEnd() {  // also after a stop in the middle (finish), before mirrorCompareEnd
    if (!g_steady.set) return;
    g_steady.set = g_steady.sample = g_steady.wantB = g_steady.swings = false;
    g_steady.rows.close();
    vhgs::g_rmMeasure = false;
    putBack(kSteadyRow);
}
void steadySky(int step) {  // the same light for A and B
    if (step == kHoldNoon) return compareSky(false);
    if (step != kHoldNight) return compareSky(true);
    skyKeep();
    CLOCK::SET_CLOCK_TIME(23, 30, 0, FALSE);
    g_wish.nature.skyStays = true, g_wish.nature.sky = 1, setWeather(1);
}
void wantSteady(bool b) {
    g_steady.wantB = b, g_steady.gaveUp = false;
    vhgs::g_rmMeasure = !b;  // A: VINCOHook writes nothing and counts how far the glass is beside its place
    press(kSteadyRow, b);
}
void steadyTick() {  // every tick of a step
    MirrorSteady& s = g_steady;
    g_quiet = true;
    const auto& m = vhgs::g_rm;
    if (s.step != kHoldNoon && s.step != kHoldNight) vinco::weather::keep(kCloudy, GetTickCount64());
    if (s.swings) swingCamera();
    if (s.wantB && !s.gaveUp && vhgs::g_rmHold != 1) {
        s.gaveUp = true, ++s.refusals, s.refused = m.holdBack.empty() ? "no reason was given" : m.holdBack;
        line("mirror-hold: B went back to the place reckoned ahead by itself: " + s.refused);
    }
    HeldLook& c = s.seen[s.step][s.look];
    if (s.gaveUp) c.stayed = false;
    LARGE_INTEGER at, hz;
    QueryPerformanceCounter(&at), QueryPerformanceFrequency(&hz);
    const int frame = MISC::GET_FRAME_COUNT(), went = frame - s.frame;
    const float ms = went > 0 && s.last.QuadPart ? static_cast<float>(1000.0 * static_cast<double>(at.QuadPart - s.last.QuadPart) / static_cast<double>(hz.QuadPart)) / static_cast<float>(went) : 0.f;
    s.last = at, s.frame = frame;
    if (!s.sample) return;
    const float speed = myVehicle().valid() ? ENTITY::GET_ENTITY_SPEED(myVehicle()) : 0.f;
    ++c.ticks, c.shown += m.shown, c.state = m.hold, c.to = m.held, c.speed += speed;
    if (ms > 0.f) c.ms.push_back(ms);
    if (m.looks != s.looksWas && m.shown) ++c.looks, c.gap += m.gap, c.gapMost = std::max(c.gapMost, static_cast<double>(m.gap));
    s.looksWas = m.looks;
    if (s.rows.is_open())
        s.rows << kHeldStep[s.step] << '\t' << (s.wantB ? 'B' : 'A') << '\t' << clockNow() - g_began
               << fmt("\t%.2f\t%d\t%d\t%u\t%u\t%.5f\t%.5f\t%.5f\t%.1f\t%.2f\t", ms, m.shown, m.hold, m.held.held, m.held.left, m.held.aside, m.held.down, m.gap, speed, cameraOff()) << m.why << '\n';
}
void steadyOn() {
    MirrorSteady& s = g_steady;
    s.seen[s.step][s.look].from = s.seen[s.step][s.look].to = vhgs::g_rm.held;
    s.sample = true, s.last = {}, s.looksWas = vhgs::g_rm.looks;
}
void steadyOff() { g_steady.sample = false, g_steady.seen[g_steady.step][g_steady.look].done = true; }
bool takePart(RECT of, cmp::Image& out) {  // point for point as on the screen
    if (of.right - of.left < 8 || of.bottom - of.top < 8) return false;
    vhshot::Picture p = vhshot::sized(of, 8192);
    if (g_shotWay == 2 ? !vhshot::viaDuplication(of, p) : !vhshot::viaScreen(of, p) && !vhshot::viaDuplication(of, p)) return false;
    out.w = p.w, out.h = p.h, out.px.clear();
    for (int y = 0; y < p.h; ++y) out.px.insert(out.px.end(), p.px.begin() + static_cast<std::ptrdiff_t>(y) * p.stride, p.px.begin() + static_cast<std::ptrdiff_t>(y) * p.stride + p.w * 3);
    return true;
}
// MANY pictures of the rim with some room around it, on the thread of the pictures, and the numbers of release_mirror_rim.h from them. The
// glass is where the menu says it is, which is where the widget is; the rim's band lies a little outside it (in the film by 1.3 % of the
// glass's width on each side).
void grabRim(HeldLook* into, int many, const std::string& name) {
    if (g_shotBusy) return;  // series() waits for the one before
    reapShot();
    const HWND win = GetForegroundWindow();
    const auto& m = vhgs::g_rm;
    if (rehearsal() || !gameInFront() || !win || m.w <= 0.f || m.h <= 0.f) return;
    const Part glass = {m.x, m.y, m.w, m.h};
    const std::string file = cutName(name + " rim");
    line("PICTURE " + file + " - " + name + ", the rim and what is around it, the first of the series");
    g_stations.push_back({name + ", the rim", file});
    g_shotBusy = true;
    g_shotThread = std::thread([=, folder = g_folder] {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        RECT r{};
        GetWindowRect(win, &r);
        const double w = r.right - r.left, h = r.bottom - r.top;
        const long gw = std::lround(glass.w * w), gh = std::lround(glass.h * h), gl = r.left + std::lround(glass.x * w), gt = r.top + std::lround(glass.y * h);
        const long room = std::max(24L, std::lround(0.12 * gw));
        const RECT crop = {std::max(r.left, gl - room), std::max(r.top, gt - room), std::min(r.right, gl + gw + room), std::min(r.bottom, gt + gh + room)};
        const double out = 0.013 * gw, x0 = gl - crop.left, y0 = gt - crop.top;
        std::vector<rim::Rim> rims;
        cmp::Image first;
        double detail = 0, seam = 0;
        int details = 0, seams = 0;
        rim::Box where{};
        const ULONGLONG began = GetTickCount64();
        for (int i = 0; i < many; ++i) {
            cmp::Image p;
            if (!takePart(crop, p)) { rims.push_back({}); Sleep(40); continue; }
            const double k = static_cast<double>(p.w) / static_cast<double>(crop.right - crop.left);  // 1 unless the screen is wider than a picture may be
            where = {(x0 - out) * k, (y0 - out) * k, (x0 + gw + out) * k, (y0 + gh + out) * k};
            const rim::Box inside = {(x0 + 0.06 * gw) * k, (y0 + 0.14 * gh) * k, (x0 + 0.94 * gw) * k, (y0 + 0.86 * gh) * k};
            const rim::Picture pic{p.w, p.h, p.px.data()};
            rims.push_back(rim::find(pic, where, static_cast<int>(0.08 * gw * k)));
            if (i % 10 == 0) {
                if (const double d = rim::detail(pic, inside); std::isfinite(d)) detail += d, ++details;
                if (const double c = rim::seam(pic, inside); std::isfinite(c)) seam += c, ++seams;
                if (i == 0) into->glass = rim::tint(pic, inside);
            }
            if (first.px.empty()) first = std::move(p);
            Sleep(40);
        }
        into->spacing = static_cast<int>((GetTickCount64() - began) / static_cast<ULONGLONG>(std::max(1, many)));
        into->moves = rim::movesOf(rims, where), into->wide = static_cast<int>(w);
        if (details) into->detail = detail / details;
        if (seams) into->seam = seam / seams;
        // the plain view left and right of your car, as the yardstick for how fine a picture of this game is, and for its colours
        double plain = 0;
        int plains = 0;
        for (const float left : {0.04f, 0.78f}) {
            cmp::Image p;
            const RECT part = {r.left + std::lround(left * w), r.top + std::lround(0.62 * h), r.left + std::lround((left + 0.18f) * w), r.top + std::lround(0.72 * h)};
            if (!takePart(part, p)) continue;
            const rim::Picture pic{p.w, p.h, p.px.data()};
            const rim::Box all = {0, 0, static_cast<double>(p.w - 1), static_cast<double>(p.h - 1)};
            if (const double d = rim::detail(pic, all); std::isfinite(d)) plain += d, ++plains;
            if (!std::isfinite(into->view.light)) into->view = rim::tint(pic, all);
        }
        if (plains) into->plain = plain / plains;
        into->grabbed = true;
        !first.px.empty() && vhshot::writeJpeg(sheetOf(first), folder / file) ? ++g_shotGood : ++g_shotBad;
        if (SUCCEEDED(co)) CoUninitialize();
        g_shotBusy = false;
    });
}
// VINCOHook's own count within a look: pictures, and how far the place reckoned ahead was from the picture's on average.
struct HookSaw { uint32_t pictures = 0, left = 0; double mean = NAN; };
HookSaw hookSaw(const HeldLook& c) {
    HookSaw s;
    s.pictures = c.to.held - c.from.held, s.left = c.to.left - c.from.left;
    if (s.pictures) s.mean = (static_cast<double>(c.to.mean) * c.to.held - static_cast<double>(c.from.mean) * c.from.held) / s.pictures;
    return s;
}
double speedOf(const HeldLook& c) { return c.ticks ? c.speed / c.ticks : 0.0; }
std::string steadyName(int step, int look) { return std::string("mirror-hold ") + kHeldStep[step] + (look ? " B" : " A"); }
void sayHeld(int step, int look) {
    const HeldLook& c = g_steady.seen[step][look];
    if (!c.done) return;
    const rim::Moves& v = c.moves;
    const cmp::Pace p = cmp::paceOf(c.ms);
    const HookSaw saw = hookSaw(c);
    const double wide = std::max(1, c.wide);
    line(std::string("mirror-hold: STEP ") + kHeldStep[step] + (look ? " B" : " A") +
         fmt(": shown in %d of %d ticks, %.1f m/s; the rim found in %d of %d pictures %d ms apart; it sits %.1f across and %.1f down from the widget; ", c.shown, c.ticks, speedOf(c), v.found, v.grabs, c.spacing, v.offX, v.offY) +
         fmt("from its own middle place %.2f points on average, %.2f in nine of ten, %.2f at most (%.5f of the screen's width on average); from picture to picture %.2f, at most %.2f; ", v.shake, v.shake90, v.shakeMost, v.shake / wide, v.step, v.stepMost) +
         fmt("left %.2f, top %.2f, right %.2f, bottom %.2f; %.1f points wide, changing by %.2f %%, at most %.2f %%; askew %.2f degrees, at most %.2f; ", v.edge[0], v.edge[1], v.edge[2], v.edge[3], v.width, v.widthChange, v.widthMost, v.tilt, v.tiltMost) +
         fmt("the picture: fine detail %.3f against %.3f in the plain view, the cut down the middle %.2f; brightness %.0f against %.0f, red %.2f against %.2f, blue %.2f against %.2f, white %.1f %% against %.1f %%; ", c.detail, c.plain, c.seam, c.glass.light,
             c.view.light, c.glass.red, c.view.red, c.glass.blue, c.view.blue, c.glass.white, c.view.white) +
         fmt("%.2f ms a picture, the worst of a hundred %.2f; VINCOHook: state %d, %u pictures, %u left alone, reckoned ahead it was %.5f of the screen beside its place on average, %.4f ms a picture; the menu's own measure %.5f, at worst %.5f", p.middle, p.worst,
             c.state, saw.pictures, saw.left, saw.mean, (c.to.ms - c.from.ms) / static_cast<float>(std::max(1u, saw.pictures + saw.left)), c.gap / std::max(1u, c.looks), c.gapMost) +
         (c.stayed ? "" : "; IT WENT BACK TO THE PLACE RECKONED AHEAD"));
}
constexpr double kSlow = 8.0;  // metres a second: under that nothing shakes, so nothing is proved (a red light)
bool steadyUsable(const HeldLook& c) { return c.done && c.stayed && c.grabbed && c.ticks > 0 && c.shown * 10 >= c.ticks * 8 && speedOf(c) >= kSlow; }
rim::Said steadySaid(int step) {
    const HeldLook &a = g_steady.seen[step][0], &b = g_steady.seen[step][1];
    return steadyUsable(a) && steadyUsable(b) ? rim::steadier(a.moves, b.moves) : rim::Said{};
}
void addSteadyDriving(int step) {
    addBehind();
    std::vector<MirrorAct> acts;
    acts.push_back({[step] {
        for (HeldLook& c : g_steady.seen[step]) c = {};
        g_steady.step = step, g_steady.look = 0, g_steady.swings = step == kHoldSwung;
        wantSteady(false), steadySky(step);
        TASK::TASK_VEHICLE_DRIVE_WANDER(me(), myVehicle(), step == kHoldFast ? 27.f : 16.7f, 786603, FALSE);
    }, 5000});
    for (int look = 0; look < 2; ++look) {
        const std::string name = steadyName(step, look);
        acts.push_back({[step, look] { g_steady.look = look, wantSteady(look == 1), steadySky(step); }, 3500});
        acts.push_back({steadyOn, 2000});
        acts.push_back({[=] { grabRim(&g_steady.seen[step][look], 60, name); }, 500});  // the ticks go on being counted while the pictures are taken
        acts.push_back({steadyOff, 50, -1, name});                                       // waits for the pictures, then the whole screen once
    }
    acts.push_back({[] { g_steady.swings = false, stopCar(); }, 1500});
    const std::string name = std::string("Mirror steadying: ") + kHeldStep[step];
    series(name, [name] { return canRun(name) && (g_cmp.road || (result(SKIP, name, "no road near"), false)); }, acts, steadyTick, [name, step] {
        const HeldLook &a = g_steady.seen[step][0], &b = g_steady.seen[step][1];
        sayHeld(step, 0), sayHeld(step, 1);
        const rim::Said s = steadySaid(step);
        const HookSaw sa = hookSaw(a), sb = hookSaw(b);
        const cmp::Pace pa = cmp::paceOf(a.ms), pb = cmp::paceOf(b.ms);
        const std::string why = !b.stayed ? "B went back to the place reckoned ahead: " + g_steady.refused : !a.grabbed || !b.grabbed ? "no pictures of the rim" : speedOf(a) < kSlow || speedOf(b) < kSlow ? fmt("too slow to shake: %.1f and %.1f m/s", speedOf(a), speedOf(b))
                              : !a.moves.ok() || !b.moves.ok() ? fmt("the rim did not stand out: found in %d of %d and %d of %d pictures", a.moves.found, a.moves.grabs, b.moves.found, b.moves.grabs) : "";
        const std::string text = fmt("from its own middle place %.2f points with A and %.2f with B, at most %.2f and %.2f; from picture to picture %.2f and %.2f; width changing by %.2f and %.2f %%; askew %.2f and %.2f degrees; ", a.moves.shake, b.moves.shake, a.moves.shakeMost,
                                     b.moves.shakeMost, a.moves.step, b.moves.step, a.moves.widthChange, b.moves.widthChange, a.moves.tilt, b.moves.tilt) +
                                 fmt("VINCOHook counted the place reckoned ahead %.5f of the screen off in A (%u pictures) and %.5f in B (%u), B left alone in %u; %.2f and %.2f ms a picture; steadier: ", sa.mean, sa.pictures, sb.mean, sb.pictures, sb.left, pa.middle, pb.middle) +
                                 (s.is == rim::Answer::yes ? "yes" : s.is == rim::Answer::no ? "no" : "open") + (why.empty() ? "" : " (" + why + ")");
        line(std::string("mirror-hold: AGAINST ") + kHeldStep[step] + ": " + text);
        result(!why.empty() ? SKIP : s.is == rim::Answer::no ? FAIL : s.is == rim::Answer::yes ? PASS : LOOK, name, text);
    });
}
void addSteady() {
    once("mirrorhold: rows", [] { g_stood = standsNow(), g_steady.rowWas = vhgs::g_rmHold, rowsBegin(); });
    add("mirrorhold: begin", 6000, [](ULONGLONG) {
        if (g_shotBusy) return false;  // a picture that is still written uses what is cleared here
        reapShot();
        const int was = g_steady.rowWas;
        g_cmp = {}, g_steady = {};
        g_cmp.set = g_steady.set = true, g_steady.rowWas = was;  // place, road and the way back are the comparison's
        g_mirrorWas = {true, vhgs::g_widgetsHidden, g_modsRest, vhgs::g_place[vhgs::W_MIRROR], vhgs::sizeOf(vhgs::W_MIRROR)};
        g_modsRest = true, vhgs::g_mirrorBare = true, g_proof = Vehicle{};
        g_steady.rows.open(g_folder / L"mirror-hold.tsv", std::ios::binary);
        g_steady.rows << "step\tway\tms\tms a picture\tshown\tVINCOHook says\tpictures held or measured\tleft alone\tacross\tdown\tthe menu's own measure\tspeed\tcamera off\twhy not\n";
        return true;
    });
    addComparePlace();
    addCompareRoad();
    for (int step = 0; step < kHoldSteps; ++step) addSteadyDriving(step);
    leaveCar(true);
    once("mirrorhold: the verdict", [] {
        int yes = 0, no = 0, open = 0;
        std::string steady, picture, cost;
        std::vector<double> paceA, paceB;
        for (int step = 0; step < kHoldSteps; ++step) {
            const HeldLook &a = g_steady.seen[step][0], &b = g_steady.seen[step][1];
            const rim::Said s = steadySaid(step);
            s.is == rim::Answer::yes ? ++yes : s.is == rim::Answer::no ? ++no : ++open;
            steady += fmt("%s%s %.2f > %.2f", steady.empty() ? "" : ", ", kHeldStep[step], s.a, s.b);
            const HeldLook& best = b.grabbed && b.stayed ? b : a;
            if (best.grabbed) picture += fmt("%s%s fine detail %.2f of the plain view's, cut %.2f, %.0f %% as bright, red %+.2f, blue %+.2f", picture.empty() ? "" : "; ", kHeldStep[step], best.detail / best.plain, best.seam, 100.0 * best.glass.light / best.view.light,
                                             best.glass.red - best.view.red, best.glass.blue - best.view.blue);
            const cmp::Pace pa = cmp::paceOf(a.ms), pb = cmp::paceOf(b.ms);
            if (a.done && b.done && b.stayed && std::isfinite(pa.middle) && std::isfinite(pb.middle)) paceA.push_back(pa.middle), paceB.push_back(pb.middle);
        }
        double more = NAN;
        if (!paceA.empty()) {
            more = 0;
            for (size_t i = 0; i < paceA.size(); ++i) more += (paceB[i] - paceA[i]) / static_cast<double>(paceA.size());
        }
        const bool ran = g_cmp.ready && yes + no > 0;
        const bool keep = yes >= 2 && no == 0 && g_steady.refusals == 0 && !(more > 0.5), remove = no > 0 && yes == 0;
        const char* word = keep ? "KEEP" : remove ? "REMOVE" : "LOOK";
        const std::string why = g_steady.refusals ? fmt("B went back by itself %d times: ", g_steady.refusals) + g_steady.refused
                              : keep ? "B hangs still where A shakes" : remove ? "B shakes as much as A: the game does not take the place VINCOHook writes" : yes + no == 0 ? "nothing could be judged: " + (noGlass().empty() ? std::string("no road, too slow, or the rim did not stand out") : noGlass())
                              : "not clear on every road, see the pictures";
        line(fmt("mirror-hold: VERDICT steadier %s: yes on %d roads, no on %d, open on %d; points from its own middle place, A > B: ", yes && !no ? "yes" : no ? "no" : "open", yes, no, open) + steady);
        line("mirror-hold: VERDICT picture open: " + (picture.empty() ? std::string("no pictures") : picture) + " (for the eye: the pictures of the rim)");
        line(fmt("mirror-hold: VERDICT cost %s: B takes %.2f ms more a picture than A, over %d roads", !std::isfinite(more) ? "open" : more > 0.5 ? "no" : "yes", more, static_cast<int>(paceA.size())));
        line(std::string("mirror-hold: VERDICT overall ") + word + ": " + why);
        g_menuHow = keep || remove ? "answered" : ran ? "unclear" : "skipped";
        line(fmt("measure: M%d %s ", g_round.now ? g_round.now : 954, keep ? "yes" : remove ? "no" : "open") + word + ": " + why);
        result(keep ? PASS : remove ? FAIL : ran ? LOOK : SKIP, "Mirror steadying: set in every picture", std::string(word) + ": " + why);
        mirrorSteadyEnd();
        mirrorCompareEnd();
        newestEnd();
        rowsEnd();
    });
    once("mirrorhold: as before", [] {
        sayStood();
        result(vhgs::g_rmHold == g_steady.rowWas ? PASS : FAIL, "Mirror steadying: the row as before", fmt("Real mirror: steadying was %d and is %d", g_steady.rowWas, vhgs::g_rmHold));
    });
}
#undef VH_IN
}  // namespace vhrt
