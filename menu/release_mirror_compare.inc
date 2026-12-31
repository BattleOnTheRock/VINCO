// Release test, part "mirrorcompare" (2026-12-25): the two pictures of the real mirror (row "Real mirror: picture") against each other. A is
// the reflection, B the game's own mirror picture. By itself with the word "mirrorcompare" in VINCO_ReleaseTest.txt, and a question of round b
// (M83). It gets car, road, hour, weather and the car behind by itself; nobody is needed. What is measured and what follows from it stands
// in release_mirror_judge.h, without the game. The steps:
//   1 standing at noon under a clear sky      A, B, A    2 standing at 19:30 under clouds   A, B    (there the ground cannot be blown out)
//   3 driving straight on, as in 2            A, B       4 driving, the camera swung         A, B
//   5 B: the menu opens and closes, a look back and ahead again                             6 the reflection again
// The first three seconds after each change do not count for the time a picture takes. Of each A and B there are the whole picture and the
// glass alone, point for point as on the screen, first one and then the average of the series, side by side in the list by their names.
//   mirror-compare: STEP ...       the numbers of one look          mirror-compare: AGAINST ...   B against A
//   mirror-compare: VERDICT ...    whole glass, ground, sharper, cost, steady, and at the end: overall KEEP, REMOVE or LOOK, with why
// mirror-compare.tsv in the folder of the run has one line for every picture while a look is measured.
// Everything goes back as in the other parts: rows and Labs by rowsEnd, hour and weather by skyBack, the widget and the cars by mirrorEnd,
// the test ground here. The menu writes no settings while a test runs, so after a crash yours are read as they were. Nothing is saved or loaded.
// Without the game (VINCO_RT_SPEED) VINCO_RT_MIRROR=good|white|strip|washed|noisy|noframes|refused|nopictures gives made-up pictures.
// Included by release_test.inc after release_new.inc.
#include "release_mirror_judge.h"
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "
namespace cmp = vhcompare;
constexpr const char* kPictureRow = "View" VH_IN "Real mirror: picture";
constexpr int kNoon = 0, kLate = 1, kStraight = 2, kSwung = 3, kAgain = 4;
constexpr const char* kCompared[] = {"1 noon", "2 evening", "3 straight on", "4 camera swung", "5 menu and look back"};
struct Compared {              // one look at the glass: A, B or A again
    bool done = false, stayed = true;
    cmp::Look empty, car, after;  // without the car behind you, with it, without it again
    double road = NAN, roadWhite = NAN;
    std::vector<float> ms;
    int ticks = 0, shown = 0, state = 0;
    uint32_t counts[4] = {}, looks = 0;
    double gap = 0.0, gapMost = 0.0, jump = 0.0, tilt = 0.0;
};
struct MirrorCompare {
    bool set = false, ready = false, wantB = false, sample = false, gaveUp = false, homeSet = false, swings = false, looksBack = false, road = false;
    int step = 0, look = 0, places = 0, refusals = 0, tries = 0;
    uint32_t faults = 0, from[4] = {}, looksWas = 0;
    std::string refused;
    Vector3 homeAt{};
    float homeHeading = 0.f;
    bool homeGround = false;
    Part part;                 // where the car behind has to show, of what is grabbed
    P3 proof;
    float turn = 0.f;
    bool proofGood = false;
    std::string proofNote;
    Compared seen[5][3];
    cmp::Answer steady = cmp::Answer::open, back = cmp::Answer::open;
    std::string markWhy;
    bool markStays = false;
    LARGE_INTEGER last{};
    int frame = 0;
    ULONGLONG wanted = 0, lookedAt = 0;
    std::ofstream rows;
} g_cmp;

// ---- without the game: made-up pictures and numbers
int madeUp() {  // -1: the game is there, or nothing is made up
    static const int kind = [] {
        wchar_t v[24] = {};
        if (!rehearsal() || !GetEnvironmentVariableW(L"VINCO_RT_MIRROR", v, 24)) return -1;
        const wchar_t* const names[] = {L"good", L"white", L"strip", L"washed", L"noisy", L"noframes", L"refused", L"nopictures"};
        for (int i = 0; i < static_cast<int>(std::size(names)); ++i) if (!wcscmp(v, names[i])) return i;
        return -1;
    }();
    return kind;
}
enum { MADE_NOFRAMES = 5, MADE_REFUSED, MADE_NOPICTURES };
cmp::Image madePicture(bool b, bool evening, bool car, unsigned seed) {
    using namespace cmp::made;
    constexpr Kind kinds[] = {sharp, whiteGround, strip, washedOut, noisy, reflection, reflection, reflection};
    Scene s;
    s.kind = b ? kinds[madeUp()] : reflection, s.car = car, s.evening = evening, s.seed = seed;
    return madeUp() == MADE_NOPICTURES ? cmp::Image{} : picture(s);
}
struct GlassNow { bool shown = false, passing = false, marked = false; int state = 0; uint32_t counts[4] = {}, looks = 0; float gap = 0.f, jump = 0.f, tilt = 0.f; std::string why, back; };
GlassNow glassNow() {
    GlassNow n;
    if (madeUp() < 0) {
        const auto& m = vhgs::g_rm;
        n.shown = m.shown, n.passing = m.passing, n.marked = m.marked, n.state = m.state, n.looks = m.looks, n.gap = m.gap, n.jump = m.jump, n.tilt = m.tilt, n.why = m.why, n.back = m.back;
        std::copy(m.counts, m.counts + 4, n.counts);
        return n;
    }
    static uint32_t made = 0;
    n.shown = !g_open, n.passing = g_cmp.wantB && vhgs::g_rmPhase == 1, n.state = n.passing ? 2 : 0;
    if (n.passing && madeUp() == MADE_REFUSED && clockNow() - g_cmp.wanted > 800) vhgs::g_rmPhase = 0, n.passing = false, n.back = "the game did not take it";
    if (n.passing && madeUp() != MADE_NOFRAMES) ++made;
    n.counts[0] = n.counts[1] = made;
    if (vhgs::g_rmPhase != 1 && madeUp() == MADE_REFUSED) n.back = "the game did not take it";
    return n;
}

// ---- pictures of the glass, point for point as on the screen
std::string cutName(const std::string& name) {  // as snap() names its own
    std::string clean;
    for (const char c : fmt("%03d-", ++g_shotNo) + name) { if (isalnum(static_cast<unsigned char>(c)) || c == '-') clean += c; else if (!clean.empty() && clean.back() != '_') clean += '_'; }
    return clean.substr(0, vhfolders::kPicture - 4) + ".jpg";
}
vhshot::Picture sheetOf(const cmp::Image& p) {
    vhshot::Picture out;
    out.w = p.w, out.h = p.h, out.stride = (p.w * 3 + 3) & ~3;
    out.px.assign(static_cast<size_t>(out.stride) * static_cast<size_t>(p.h), 0);
    for (int y = 0; y < p.h; ++y) std::copy_n(p.px.begin() + static_cast<std::ptrdiff_t>(y) * p.w * 3, p.w * 3, out.px.begin() + static_cast<std::ptrdiff_t>(y) * out.stride);
    return out;
}
cmp::Image averaged(const cmp::Look& l) {
    cmp::Image p;
    p.w = l.w, p.h = l.h;
    for (size_t i = 0; i < l.one.size(); ++i) p.px.insert(p.px.end(), 3, static_cast<uint8_t>(std::clamp(l.at(i) + 0.5f, 0.f, 255.f)));
    return p;
}
// A series of the glass on the thread of the pictures: MANY of them, a fifth of a second apart, so that noise is another one in each. NAME: the
// first one and the average are kept as pictures. ROAD: once the plain view as well, for the brightness of the ground left and right of your car.
void grabSeries(cmp::Look* into, int many, bool car, const std::string& name, Compared* road = nullptr) {
    *into = {};
    if (g_shotBusy) return;  // series() waits for the one before
    reapShot();
    const HWND win = GetForegroundWindow();
    const bool fake = madeUp() >= 0, b = g_cmp.wantB && vhgs::g_rmPhase == 1, late = g_cmp.step >= kLate && g_cmp.step <= kSwung;
    if (!fake && (rehearsal() || !gameInFront() || !win || g_look.w <= 0.f || g_look.h <= 0.f)) return;
    std::string files[2];
    if (!name.empty() && !fake)
        for (int i = 0; i < 2; ++i) files[i] = cutName(name + (i ? " glass averaged" : " glass")), line("PICTURE " + files[i] + " - " + name + (i ? ", the average" : ", the glass")), g_stations.push_back({name + (i ? ", the average of the series" : ", the glass alone"), files[i]});
    static unsigned seed = 1;
    seed += 100;
    g_shotBusy = true;
    g_shotThread = std::thread([=, at = g_look, from = seed, folder = g_folder] {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        std::vector<cmp::Image> all;
        RECT r{};
        if (!fake) GetWindowRect(win, &r);
        const float w = static_cast<float>(r.right - r.left), h = static_cast<float>(r.bottom - r.top);
        const auto take = [](RECT of, int wide, cmp::Image& out) {
            if (of.right - of.left < 8 || of.bottom - of.top < 8) return false;
            vhshot::Picture p = vhshot::sized(of, wide);
            if (g_shotWay == 2 ? !vhshot::viaDuplication(of, p) : !vhshot::viaScreen(of, p) && !vhshot::viaDuplication(of, p)) return false;
            out.w = p.w, out.h = p.h, out.px.clear();
            for (int y = 0; y < p.h; ++y) out.px.insert(out.px.end(), p.px.begin() + static_cast<std::ptrdiff_t>(y) * p.stride, p.px.begin() + static_cast<std::ptrdiff_t>(y) * p.stride + p.w * 3);
            return true;
        };
        const RECT glass = {r.left + std::lround(at.x * w), r.top + std::lround(at.y * h), r.left + std::lround((at.x + at.w) * w), r.top + std::lround((at.y + at.h) * h)};
        for (int i = 0; i < many; ++i) {
            cmp::Image p;
            if (fake) p = madePicture(b, late, car, from + static_cast<unsigned>(i));
            else if (!take(glass, 8192, p)) p = {};
            if (!p.px.empty()) all.push_back(std::move(p));
            if (!fake) Sleep(180);
        }
        if (road && fake) road->road = late ? 70.0 : 150.0, road->roadWhite = 0.0;
        else if (road) {
            cmp::Image p;
            if (take(r, 640, p)) {
                constexpr cmp::Part kLeft = {0.04f, 0.62f, 0.18f, 0.10f}, kRight = {0.78f, 0.62f, 0.18f, 0.10f};
                road->road = 0.5 * (cmp::middle(p, kLeft) + cmp::middle(p, kRight)), road->roadWhite = 0.5 * (cmp::white(p, kLeft) + cmp::white(p, kRight));
            }
        }
        *into = cmp::look(all);
        if (!files[0].empty()) {
            const bool one = !all.empty() && vhshot::writeJpeg(sheetOf(all.front()), folder / files[0]), two = into->ok() && vhshot::writeJpeg(sheetOf(averaged(*into)), folder / files[1]);
            one ? ++g_shotGood : ++g_shotBad, two ? ++g_shotGood : ++g_shotBad;
        }
        if (SUCCEEDED(co)) CoUninitialize();
        g_shotBusy = false;
    });
}

// ---- the end, also after a stop in the middle (finish). Rows, Labs, hour, widget and cars are put back by the ends of the other parts
void mirrorCompareEnd() {
    if (!g_cmp.set) return;
    g_cmp.set = g_cmp.sample = g_cmp.wantB = g_cmp.swings = g_cmp.looksBack = false;
    g_cmp.rows.close();
    if (myVehicle().valid() && me().valid()) TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
    if (g_carHeld.valid() && ENTITY::DOES_ENTITY_EXIST(g_carHeld)) ENTITY::FREEZE_ENTITY_POSITION(g_carHeld, FALSE);
    g_carHeld = Vehicle{};
    if (g_open) setMenuOpen(false);
    putBack(kPictureRow);
    if (g_cmp.homeSet) g_home.at = g_cmp.homeAt, g_home.heading = g_cmp.homeHeading, g_home.ground = g_cmp.homeGround, g_cmp.homeSet = false;
}
void insertNext(const std::function<void()>& more) {  // steps that come right after the one that runs now
    const size_t before = g_steps.size();
    more();
    const size_t n = g_steps.size() - before;
    std::rotate(g_steps.begin() + 1, g_steps.begin() + static_cast<std::ptrdiff_t>(before), g_steps.end());
    g_total += n;
}
constexpr uint32_t kCloudy = 0xBB898D2Du;  // "overcast", weather_names.inc
void compareSky(bool late) {  // the same hour for each look: the light must not go between A and B
    skyKeep();
    CLOCK::SET_CLOCK_TIME(late ? 19 : 12, late ? 30 : 0, 0, FALSE);
    if (late) g_wish.nature.skyStays = false, vinco::weather::set(kCloudy, GetTickCount64());
    else g_wish.nature.skyStays = true, g_wish.nature.sky = 1, setWeather(1);
}
void wantPicture(bool b) {
    g_cmp.wantB = b, g_cmp.gaveUp = false, g_cmp.wanted = clockNow();
    if (b) ++g_cmp.tries;
    press(kPictureRow, b);
}
void compareTick() {  // every tick of a step
    g_quiet = true;
    const GlassNow now = glassNow();
    if (g_cmp.looksBack && std::fabs(cameraOff()) < 2.5f && clockNow() - g_cmp.lookedAt > 600) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_LOOK_LR"), 0.8f);  // the cut did not turn it
    if (g_cmp.step >= kLate && g_cmp.step <= kSwung) vinco::weather::keep(kCloudy, GetTickCount64());
    if (g_cmp.wantB && !g_cmp.gaveUp && vhgs::g_rmPhase != 1) {
        g_cmp.gaveUp = true, ++g_cmp.refusals, g_cmp.refused = now.back.empty() ? "no reason was given" : now.back;
        line("mirror-compare: B went back to the reflection by itself: " + g_cmp.refused);
    }
    Compared& c = g_cmp.seen[g_cmp.step][g_cmp.look];
    if (g_cmp.gaveUp) c.stayed = false;
    LARGE_INTEGER at, hz;
    QueryPerformanceCounter(&at), QueryPerformanceFrequency(&hz);
    const int frame = MISC::GET_FRAME_COUNT(), went = frame - g_cmp.frame;
    float ms = went > 0 && g_cmp.last.QuadPart ? static_cast<float>(1000.0 * static_cast<double>(at.QuadPart - g_cmp.last.QuadPart) / static_cast<double>(hz.QuadPart)) / static_cast<float>(went) : 0.f;
    if (madeUp() >= 0) ms = (g_cmp.wantB ? 10.6f : 10.f) + 0.1f * static_cast<float>(c.ticks % 5);
    g_cmp.last = at, g_cmp.frame = frame;
    if (!g_cmp.sample) return;
    ++c.ticks, c.shown += now.shown, c.state = now.state;
    if (ms > 0.f) c.ms.insert(c.ms.end(), madeUp() >= 0 ? 5 : 1, ms);  // the rehearsal has a tenth of the ticks
    if (now.looks != g_cmp.looksWas && now.shown) ++c.looks, c.gap += now.gap, c.gapMost = std::max(c.gapMost, static_cast<double>(now.gap)), c.jump += now.jump, c.tilt += now.tilt;
    g_cmp.looksWas = now.looks;
    if (g_cmp.rows.is_open())
        g_cmp.rows << kCompared[g_cmp.step] << '\t' << (g_cmp.wantB ? 'B' : 'A') << g_cmp.look << '\t' << clockNow() - g_began << fmt("\t%.2f\t%d\t%d\t%u\t%u\t%u\t%u\t%.4f\t%.4f\t%.2f\t%.1f\t%.2f\t", ms, now.shown, now.state, now.counts[0], now.counts[1], now.counts[2],
                                                                                                                                     now.counts[3], now.gap, now.jump, now.tilt, ENTITY::GET_ENTITY_SPEED(myVehicle()), cameraOff()) << now.why << '\n';
}
void sampleOn() {
    const GlassNow now = glassNow();
    std::copy(now.counts, now.counts + 4, g_cmp.from), g_cmp.sample = true, g_cmp.last = {}, g_cmp.looksWas = now.looks;
}
void sampleOff() {
    const GlassNow now = glassNow();
    Compared& c = g_cmp.seen[g_cmp.step][g_cmp.look];
    g_cmp.sample = false, c.done = true;
    for (int i = 0; i < 4; ++i) c.counts[i] = now.counts[i] - g_cmp.from[i];
    if (g_cmp.wantB) g_cmp.faults += c.counts[3];
}
void lookAtGlass() {  // what is grabbed: the glass without its housing. Once for a step in which you stand: pictures of different sizes cannot be compared
    const auto& m = vhgs::g_rm;
    g_look = {m.x + m.w * 0.03f, m.y + m.h * 0.07f, m.w * 0.94f, m.h * 0.86f};
}
std::string lookName(int step, int look) { return std::string("mirror-compare ") + kCompared[step] + (look == 1 ? " B" : look ? " A again" : " A"); }
void sayLook(int step, int look) {
    const Compared& c = g_cmp.seen[step][look];
    if (!c.done) return;
    const cmp::Pace p = cmp::paceOf(c.ms);
    const double n = std::max(1u, c.looks);
    line(std::string("mirror-compare: STEP ") + kCompared[step] + (look == 1 ? " B" : look ? " A again" : " A") +
         fmt(": shown in %d of %d ticks, state %d, frames %u, drawn %u, the game's own %u, faults %u; %.2f ms a picture, the worst of a hundred %.2f; ", c.shown, c.ticks, c.state, c.counts[0], c.counts[1], c.counts[2], c.counts[3], p.middle, p.worst) +
         fmt("below the horizon %.1f %% white, brightness %.0f, unevenness %.1f; noise %.1f, %d pictures of %d x %d, moved by %d; ", c.empty.white, c.empty.light, c.empty.flat, c.empty.noise, c.empty.pictures, c.empty.w, c.empty.h, c.empty.moved) +
         fmt("the ground in the plain view: brightness %.0f, %.1f %% white; beside its place %.4f, at worst %.4f, from picture to picture %.4f, askew %.2f", c.road, c.roadWhite, c.gap / n, c.gapMost, c.jump / n, c.tilt / n) + (c.stayed ? "" : "; IT WENT BACK TO THE REFLECTION"));
}
bool usable(const Compared& c) { return c.done && c.stayed && c.ticks > 0 && c.shown * 10 >= c.ticks * 9; }
double carShare(const Compared& c, bool with) {  // what changes where the car has to show, with it and by itself
    const cmp::Part p = {g_cmp.part.x, g_cmp.part.y, g_cmp.part.w, g_cmp.part.h};
    return g_cmp.proofGood ? cmp::changed(c.empty, with ? c.car : c.after, p) : static_cast<double>(NAN);
}
cmp::Ground groundIn(int step) {
    const Compared &a = g_cmp.seen[step][0], &b = g_cmp.seen[step][1];
    if (!usable(a) || !usable(b)) return cmp::Ground::unknown;
    return cmp::groundOf({b.empty.white, a.empty.white, b.empty.flat, b.road, carShare(b, true), carShare(b, false)});
}
std::string noGlass() { return !g_cmp.ready ? "no place was found where the glass hangs" : needCar(); }
bool canRun(const std::string& name) {
    const std::string why = noGlass();
    if (!why.empty()) result(SKIP, name, why);
    return why.empty();
}

// ---- 1 and 2: standing
void addCompareStanding(int step, bool again = false) {
    addBehind();
    std::vector<MirrorAct> acts;
    acts.push_back({[step] {
        for (Compared& c : g_cmp.seen[step]) c = {};
        g_cmp.step = step, g_cmp.look = 0, g_cmp.proofGood = false;
        proofAt(nullptr), wantPicture(false), compareSky(step == kLate);
    }, 5000});
    acts.push_back({[] {
        lookAtGlass();
        g_cmp.turn = ENTITY::GET_ENTITY_HEADING(myVehicle());
        const ProofPlace spot = proofPlace(g_cmp.turn);
        g_cmp.proofGood = spot.good && thereIs(g_proof) > 0.5, g_cmp.proof = spot.at, g_cmp.part = spot.part, g_cmp.proofNote = thereIs(g_proof) > 0.5 ? spot.note : "no car for the proof";
        if (madeUp() >= 0) g_cmp.proofGood = true, g_cmp.part = {cmp::made::kCar.x, cmp::made::kCar.y, cmp::made::kCar.w, cmp::made::kCar.h};
    }, 100});
    for (int look = 0; look < (step == kNoon ? 3 : 2); ++look) {
        const std::string name = lookName(step, look);
        const auto here = [step, look]() -> Compared& { return g_cmp.seen[step][look]; };
        acts.push_back({[step, look] { g_cmp.look = look, wantPicture(look == 1), compareSky(step == kLate); }, 3500});
        acts.push_back({sampleOn, 4500});
        acts.push_back({[=] { sampleOff(), grabSeries(&here().empty, 8, false, name, &here()); }, 1700});
        acts.push_back({nullptr, 50, -1, name});
        acts.push_back({[] { if (g_cmp.proofGood) proofAt(&g_cmp.proof, g_cmp.turn); }, 1500});
        acts.push_back({[=] { grabSeries(&here().car, 4, true, name + " car behind"); }, 900});
        acts.push_back({[] { proofAt(nullptr); }, 1500});
        acts.push_back({[=] { grabSeries(&here().after, 4, false, ""); }, 900});
    }
    const std::string name = std::string("Mirror comparison: ") + kCompared[step];
    series(name, [name] { return canRun(name); }, acts, compareTick, [name, step, again] {
        const Compared &a = g_cmp.seen[step][0], &b = g_cmp.seen[step][1], &a2 = g_cmp.seen[step][2];
        for (int i = 0; i < 3; ++i) sayLook(step, i);
        const auto t = cmp::thirds(a.empty, b.empty), calm = cmp::thirds(a.empty, step == kNoon ? a2.empty : a.after);
        const cmp::Sharp s = cmp::sharpness(a.empty, b.empty);
        const std::string text = fmt("changed left %.1f, middle %.1f, right %.1f %%, by itself %.1f, %.1f, %.1f; edges %.3f against %.3f in %d places, %.2f times; ", t[0], t[1], t[2], calm[0], calm[1], calm[2], s.b, s.a, s.places, s.gain()) +
                                 fmt("where the car behind has to show %.1f %% change with it and %.1f without, in the reflection %.1f and %.1f; the ground: ", carShare(b, true), carShare(b, false), carShare(a, true), carShare(a, false)) + cmp::kGround[static_cast<int>(groundIn(step))] + "; " + g_cmp.proofNote;
        line(std::string("mirror-compare: AGAINST ") + kCompared[step] + ": " + text);
        const bool shown = usable(a) && (usable(b) || !b.stayed);
        if (!shown && !again) return line("mirror-compare: the glass did not hang all the time, once more"), insertNext([step] { addCompareStanding(step, true); });
        result(shown ? LOOK : SKIP, name, !b.stayed ? "B went back to the reflection: " + g_cmp.refused : shown ? text : "the glass did not hang all the time: " + glassNow().why);
    });
}

// ---- 3 and 4: on the road
void addCompareRoad() {
    add("mirrorcompare: a road", 16000, [](ULONGLONG t) {
        if (!noGlass().empty()) return true;
        if (t == 0) {
            proofAt(nullptr);
            alignas(16) float road[4] = {}, way[4] = {};
            if (!(g_cmp.road = nearRoad(road, way))) return true;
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
}
void swingCamera() {  // to about 0.7 rad off the car's back and the other way; the sign of the control is found out as it goes
    static float way = 1.f, before = 0.f;
    static ULONGLONG looked = 0, rest = 0;
    const ULONGLONG now = clockNow();
    const float is = std::fabs(cameraOff());
    if (now - looked > 250) { if (is > 0.7f && is > before) way = -way, rest = now + 1200; before = is, looked = now; }
    if (now >= rest) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_LOOK_LR"), way * 0.7f);
}
void stopCar() {
    if (!myVehicle().valid()) return;
    TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
    VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 0.f, FALSE);
}
void addCompareDriving(int step) {
    addBehind();
    std::vector<MirrorAct> acts;
    acts.push_back({[step] {
        for (Compared& c : g_cmp.seen[step]) c = {};
        g_cmp.step = step, g_cmp.look = 0, g_cmp.swings = step == kSwung;
        wantPicture(false), compareSky(true);
        TASK::TASK_VEHICLE_DRIVE_WANDER(me(), myVehicle(), 16.7f, 786603, FALSE);
    }, 4000});
    for (int look = 0; look < 2; ++look) {
        const std::string name = lookName(step, look);
        const auto here = [step, look]() -> Compared& { return g_cmp.seen[step][look]; };
        acts.push_back({[look] { g_cmp.look = look, wantPicture(look == 1), compareSky(true); }, 3500});
        acts.push_back({sampleOn, 6000});
        acts.push_back({[=] { sampleOff(), lookAtGlass(), grabSeries(&here().empty, 2, false, name, &here()); }, 500});
        acts.push_back({nullptr, 50, -1, name});
    }
    acts.push_back({[] { g_cmp.swings = false, stopCar(); }, 1500});
    const std::string name = std::string("Mirror comparison: ") + kCompared[step];
    series(name, [name] { return canRun(name) && (g_cmp.road || (result(SKIP, name, "no road near"), false)); }, acts, [] { if (g_cmp.swings) swingCamera(); compareTick(); }, [name, step] {
        const Compared &a = g_cmp.seen[step][0], &b = g_cmp.seen[step][1];
        sayLook(step, 0), sayLook(step, 1);
        const cmp::Pace pa = cmp::paceOf(a.ms), pb = cmp::paceOf(b.ms);
        result(a.shown && b.shown ? LOOK : SKIP, name, !b.stayed ? "B went back to the reflection: " + g_cmp.refused : fmt("hung in %d of %d and %d of %d ticks; %.2f ms a picture with A, %.2f with B; below the horizon %.1f and %.1f %% white; beside its place %.4f and %.4f", a.shown, a.ticks, b.shown, b.ticks,
                                                                                                                        pa.middle, pb.middle, a.empty.white, b.empty.white, a.gap / std::max(1u, a.looks), b.gap / std::max(1u, b.looks)));
    });
}

// ---- 5 and 6: the menu, a look back, and the reflection again
void addCompareAgain() {
    static bool menu = false, away = false, turned = false, behind = false, gone = false, hung = false, first = false;
    addBehind();
    const auto runs = [] { const GlassNow n = glassNow(); return n.shown && n.passing && n.state == 2; };
    const auto here = [](int i) -> Compared& { return g_cmp.seen[kAgain][i]; };
    std::vector<MirrorAct> acts;
    acts.push_back({[] {
        for (Compared& c : g_cmp.seen[kAgain]) c = {};
        g_cmp.step = kAgain, g_cmp.look = 0, menu = away = turned = behind = gone = hung = first = false;
        wantPicture(false), compareSky(false);
    }, 3500});
    acts.push_back({[=] { lookAtGlass(), grabSeries(&here(0).empty, 4, false, lookName(kAgain, 0)); }, 900});
    acts.push_back({[=] { grabSeries(&here(0).after, 4, false, ""); }, 900});
    acts.push_back({[] { g_cmp.look = 1, wantPicture(true); }, 3500});
    acts.push_back({[=] { first = runs(), grabSeries(&here(1).empty, 4, false, lookName(kAgain, 1)); }, 900});
    acts.push_back({[] { setMenuOpen(true); }, 1200});
    acts.push_back({[] { away = !glassNow().shown; }, 50, -1, "mirror-compare 5 B menu open"});
    acts.push_back({[] { setMenuOpen(false); }, 3500});
    acts.push_back({[=] { menu = runs(), grabSeries(&here(1).car, 4, false, lookName(kAgain, 1) + " after the menu"); }, 900});
    acts.push_back({[] { g_cmp.looksBack = true, g_cmp.lookedAt = clockNow(), CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH(3.1415927f, 0.f); }, 3500});
    acts.push_back({[] { g_cmp.looksBack = false, turned = std::fabs(cameraOff()) > 2.f || madeUp() >= 0; }, 50, -1, "mirror-compare 5 B looking back"});
    acts.push_back({cameraBehind, 3500});
    acts.push_back({[=] { behind = runs(), grabSeries(&here(1).after, 4, false, lookName(kAgain, 1) + " after the look back"); }, 900});
    acts.push_back({[] { g_cmp.markStays = vhgs::g_rm.proved[0] > 20000 && glassNow().marked, g_cmp.markWhy = vhgs::g_rm.proved[0] <= 20000 ? "it ran for less than twenty seconds" : glassNow().marked ? "THE CRASH MARK IS STILL THERE" : "the crash mark went after twenty seconds"; }, 50});
    acts.push_back({[] { g_cmp.look = 2, wantPicture(false); }, 3500});
    acts.push_back({[=] { const GlassNow n = glassNow(); gone = !n.passing && n.state == 0, hung = n.shown, grabSeries(&here(2).empty, 4, false, "mirror-compare 6 A the reflection again"); }, 900});
    acts.push_back({[] {}, 50, -1, "mirror-compare 6 A the reflection again"});
    const std::string name = std::string("Mirror comparison: ") + kCompared[kAgain];
    series(name, [name] { return canRun(name); }, acts, compareTick, [=] {
        const double left = cmp::changed(here(0).empty, here(2).empty, {}), other = cmp::changed(here(0).empty, here(1).empty, {}), calm = cmp::changed(here(0).empty, here(0).after, {});
        const bool tried = first && here(1).stayed;
        g_cmp.steady = !tried ? cmp::Answer::open : !menu || !behind ? cmp::Answer::no : away && turned && !g_cmp.markStays ? cmp::Answer::yes : cmp::Answer::open;  // without the menu or the look back nothing was tried
        // The picture has to be the one of before, too; when the scene moved more than A and B differ, the state alone does not decide
        const bool picture = std::isfinite(left) && std::isfinite(other) && std::isfinite(calm), returned = picture && (left <= calm * 3.0 + 5.0 || left < other * 0.5);
        g_cmp.back = !tried ? cmp::Answer::open : !gone || !hung ? cmp::Answer::no : returned ? cmp::Answer::yes : cmp::Answer::open;
        const std::string text = fmt("B ran before %d, away while the menu was open %d, back after it %d; the camera looked back %d, B ran again ahead %d; the reflection: B off %d, the glass hangs %d, %.1f %% of the glass differ from before (B: %.1f, by itself %.1f); ", first, away, menu, turned, behind, gone, hung, left, other, calm) + g_cmp.markWhy;
        line("mirror-compare: STEP 5 and 6: " + text);
        result(!tried ? SKIP : g_cmp.steady == cmp::Answer::no || g_cmp.back == cmp::Answer::no ? FAIL : g_cmp.back == cmp::Answer::yes && g_cmp.steady == cmp::Answer::yes ? PASS : LOOK, name, here(1).stayed ? text : "B went back to the reflection: " + g_cmp.refused);
    });
}

// ---- the place: tried where you are, then on a quiet road in the country
void addComparePlace() {
    addYourCar();
    addBehind();
    add("mirrorcompare: does the glass hang here", 16000, [](ULONGLONG t) {
        static ULONGLONG since = 0;
        if (t == 0) since = 0, setMenuOpen(false), wantPicture(false), compareSky(false);
        g_quiet = true;
        const GlassNow now = glassNow();
        if (!now.shown || !needCar().empty()) since = 0;
        else if (!since) since = t;
        const bool good = since && t - since > 1500 && ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(myVehicle());
        const bool room = madeUp() >= 0 || g_spot.free >= 16.f;  // the car behind has to have its place
        if (good && (room || g_cmp.places)) return g_cmp.ready = true, line(fmt("mirror-compare: the glass hangs, place %d, %.0f m free behind your car", g_cmp.places + 1, g_spot.free)), true;
        if (t < 10000 && !(good && !room)) return false;
        const std::string why = !needCar().empty() ? needCar() : good ? fmt("only %.0f m free behind your car", g_spot.free) : now.shown ? std::string("the ground did not load") : "the glass did not hang: " + now.why;
        line(fmt("mirror-compare: place %d: ", g_cmp.places + 1) + why);
        if (g_cmp.places++) return result(SKIP, "Mirror comparison: a place", why), true;
        insertNext([] {
            once("mirrorcompare: out of the car", [] {
                if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
                if (g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car)) clearAway(g_car);
                g_car = Vehicle{};
            });
            wait(800);
            quietPlace();
            once("mirrorcompare: another place", [] {
                if (!g_cmp.homeSet) g_cmp.homeSet = true, g_cmp.homeAt = g_home.at, g_cmp.homeHeading = g_home.heading, g_cmp.homeGround = g_home.ground;
                g_home.at = ENTITY::GET_ENTITY_COORDS(me(), FALSE), g_home.heading = ENTITY::GET_ENTITY_HEADING(me());
            });
            addComparePlace();
        });
        return true;
    });
}
void addCompareProof() {
    add("mirrorcompare: a car for the proof", 9000, [](ULONGLONG t) {
        if (!noGlass().empty()) return true;
        if (t == 0) {
            const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(myVehicle(), vec(0.f, -std::clamp(g_spot.free - 4.f, 9.f, 22.f), 0.5f));
            if (!spawnVehicle(kProofCar, at, ENTITY::GET_ENTITY_HEADING(myVehicle()), &g_proof) || !g_proof.valid()) return g_proof = Vehicle{}, line("mirror-compare: the game gave no car for the proof: the ground is judged without it"), true;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_proof, TRUE, TRUE);
        }
        if (t < 2500) return false;  // it comes to rest first
        g_proofZ = ENTITY::GET_ENTITY_COORDS(g_proof, FALSE).z;
        const float up = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(g_proof, FALSE), straight = ENTITY::GET_ENTITY_UPRIGHT_VALUE(g_proof);
        g_proofUp = straight > 0.96f && up > 0.1f && up < 1.2f ? up : 0.6f;
        proofAt(nullptr);
        return true;
    });
}

// ---- the verdict
cmp::Verdict compareVerdict() {
    cmp::Measured m;
    m.refused = g_cmp.refused, m.refusals = g_cmp.refusals, m.tries = g_cmp.tries, m.faults = g_cmp.faults, m.steady = g_cmp.steady, m.back = g_cmp.back;
    uint32_t frames = 0, drawn = 0;
    int ticks = 0;
    for (int step = kNoon; step <= kSwung; ++step) {
        const Compared& b = g_cmp.seen[step][1];
        if (b.done && b.stayed) frames += b.counts[0], drawn += b.counts[1], ticks += b.ticks;
    }
    if (ticks) m.drawn = frames ? 100.0 * drawn / frames : 0.0;
    for (int step : {kStraight, kSwung}) {
        const Compared &a = g_cmp.seen[step][0], &b = g_cmp.seen[step][1];
        if (!b.done || !b.stayed || !std::isfinite(a.empty.white) || !std::isfinite(b.empty.white)) continue;
        if (!(b.empty.white <= m.drivingWhite)) m.drivingWhite = b.empty.white, m.drivingWhiteA = a.empty.white;
    }
    for (int step : {kNoon, kLate}) {
        const auto i = static_cast<size_t>(step);
        const Compared &a = g_cmp.seen[step][0], &b = g_cmp.seen[step][1], &a2 = g_cmp.seen[step][2];
        m.ground[i] = groundIn(step), m.road[i] = b.road;
        if (!usable(a) || !usable(b)) continue;
        m.compared[i] = true, m.third[i] = cmp::thirds(a.empty, b.empty), m.calm[i] = cmp::thirds(a.empty, usable(a2) ? a2.empty : a.after), m.sharp[i] = cmp::sharpness(a.empty, b.empty);
        const cmp::Pace p = cmp::paceOf(a.ms), q = cmp::paceOf(b.ms), again = cmp::paceOf(a2.ms);
        if (std::isfinite(p.middle) && std::isfinite(q.middle)) m.paceA.push_back(std::isfinite(again.middle) ? 0.5 * (p.middle + again.middle) : p.middle), m.paceB.push_back(q.middle);
        if (usable(a2)) if (const cmp::Sharp s = cmp::sharpness(a.empty, a2.empty); s.ok()) m.sway = std::fabs(s.gain() - 1.0);
    }
    return cmp::judge(m);
}
void addCompareSteps() {
    add("mirrorcompare: begin", 6000, [](ULONGLONG) {
        if (g_shotBusy) return false;  // a picture that is still written uses what is cleared here
        reapShot();
        g_cmp = {};
        g_cmp.set = true;
        g_mirrorWas = {true, vhgs::g_widgetsHidden, g_modsRest, vhgs::g_place[vhgs::W_MIRROR], vhgs::sizeOf(vhgs::W_MIRROR)};
        g_modsRest = true, vhgs::g_mirrorBare = true, g_proof = Vehicle{};
        g_cmp.rows.open(g_folder / L"mirror-compare.tsv", std::ios::binary);
        g_cmp.rows << "step\tlook\tms\tms a picture\tshown\tstate\tframes\tdrawn\tthe game's own\tfaults\tbeside its place\tfrom picture to picture\taskew\tspeed\tcamera off\twhy not\n";
        if (madeUp() >= 0) line("mirror-compare: MADE-UP pictures, this is a rehearsal and says nothing about the game");
        return true;
    });
    addComparePlace();
}
void addCompareRest() {
    addCompareProof();
    addCompareStanding(kNoon);
    addCompareStanding(kLate);
    addCompareRoad();
    addCompareDriving(kStraight);
    addCompareDriving(kSwung);
    addCompareAgain();
    leaveCar(true);
    once("mirrorcompare: the verdict", [] {
        const cmp::Verdict v = compareVerdict();
        const struct { const char* what; const cmp::Said& said; } all[] = {{"whole glass", v.filled}, {"ground", v.ground}, {"sharper", v.sharper}, {"cost", v.cost}, {"steady", v.steady}};
        for (const auto& a : all) line(std::string("mirror-compare: VERDICT ") + a.what + " " + cmp::wordOf(a.said.is) + ": " + a.said.why);
        line("mirror-compare: VERDICT overall " + v.word + ": " + v.why);
        const bool ran = g_cmp.ready && (g_cmp.seen[kNoon][0].done || g_cmp.seen[kLate][0].done);
        const bool keep = v.word == "KEEP", remove = v.word == "REMOVE";
        g_menuHow = keep || remove ? "answered" : ran ? "unclear" : "skipped";
        line(fmt("measure: M%d %s ", g_round.now ? g_round.now : 83, keep ? "yes" : remove ? "no" : "open") + v.word + ": " + v.why);
        result(keep ? PASS : remove ? FAIL : ran ? LOOK : SKIP, "Mirror comparison: the game's mirror picture", v.word + ": " + v.why);
        mirrorCompareEnd();
        newestEnd();
        rowsEnd();
    });
}
// How everything stood before, and whether it does again. The hour may have gone on by a few minutes.
struct StoodBefore { int picture = 0, glass = 0, look = 0, size = 0, minute = 0; bool labs = false, widget = false, hidden = false, modsRest = false, skyStays = false, menu = false; float x = 0.f, y = 0.f; } g_stood;
StoodBefore standsNow() {
    const auto& at = vhgs::g_place[vhgs::W_MIRROR];
    return {vhgs::g_rmPhase, vhgs::g_rmGlass, vhgs::g_mirrorLook, vhgs::sizeOf(vhgs::W_MIRROR), CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES(), g_labsEnabled, vhgs::g_mirrorWidget != 0, vhgs::g_widgetsHidden, g_modsRest, g_wish.nature.skyStays, g_open, at.x, at.y};
}
void sayStood() {
    const StoodBefore a = g_stood, b = standsNow();
    std::string off;
    const auto is = [&off](const char* what, bool equal) { if (!equal) off += (off.empty() ? "" : ", ") + std::string(what); };
    is("Real mirror: picture", a.picture == b.picture), is("Real mirror: model", a.glass == b.glass), is("Rear-view picture", a.look == b.look), is("Rear-view widget", a.widget == b.widget), is("Labs", a.labs == b.labs);
    is("place and size of the widget", a.size == b.size && a.x == b.x && a.y == b.y), is("widgets hidden", a.hidden == b.hidden), is("mods at rest", a.modsRest == b.modsRest), is("weather held", a.skyStays == b.skyStays), is("menu open", a.menu == b.menu);
    is("the hour", std::abs(a.minute - b.minute) < 6 || std::abs(a.minute - b.minute) > 1434);
    result(off.empty() ? PASS : FAIL, "Mirror comparison: everything as before", off.empty() ? "rows, Labs, widget, weather and hour are back" : "NOT back: " + off);
}
void addCompare() {
    once("mirrorcompare: rows", [] { g_stood = standsNow(), rowsBegin(); });
    addCompareSteps();
    addCompareRest();
    once("mirrorcompare: as before", sayStood);
}
#undef VH_IN
}  // namespace vhrt
