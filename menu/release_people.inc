// Release test, part "people" (2026-12-22): what the first full run left open about the police, other people and the cold.
//   police sight    the officer at 5, 15, 30 and 60 m, turned away, behind you, to the side and behind a wall: first what the
//                   card says, then with a star up the game's own word beside it (LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW)
//   one star        a mod that asks for one star got three with an officer in view (three times of three): when, and does it
//                   help to hold the most possible at one for a moment
//   other person    height, fat and muscle one after the other on a test person, each read from the game and put back
//   the cold        a rainy night in light clothes, your own and a jacket until you catch a cold, a car that dries you, and
//                   whether the game's own word for cold weather ever changes
// Included by release_test.inc after release_new.inc, whose helpers it uses.
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "

// ---------------------------------------------------------------------------------------------------- places around you
Vector3 aroundYou(float metres, float turn) {  // turn: radians to the left of where you look; on the ground when it is about your height
    Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(-std::sin(turn) * metres, std::cos(turn) * metres, 0.f));
    float z = 0.f;
    const float mine = here().z;
    at.z = groundZ(at, &z) && std::fabs(z + 1.f - mine) < 6.f ? z + 1.f : mine;  // a roof or a canopy is no place to stand
    return at;
}
bool clearTo(const Vector3& at) {  // from you to the eyes of somebody who stands there
    return ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD(me(), vec(at.x, at.y, at.z + 0.6f), TRUE, FALSE) != FALSE;
}
struct Spot { bool found = false; float metres = 0.f, turn = 0.f; };
// Looks around you, a few directions a tick. want: a clear view or none.
bool findSpot(Spot* out, float metres, bool want, int* step) {
    constexpr int kWays = 24;
    for (int n = 0; n < 4 && *step < kWays; ++n, ++*step) {
        const float turn = static_cast<float>((*step + 1) / 2 * (*step % 2 ? 1 : -1)) * kHalfTurn * 2.f / static_cast<float>(kWays);  // straight ahead first
        if (clearTo(aroundYou(metres, turn)) != want) continue;
        *out = {true, metres, turn};
        return true;
    }
    return *step >= kWays;
}
// The officer there, looking at you, or turned by `off` radians from that.
void officerTo(const Spot& s, float off) {
    if (thereIs(g_officer) < 0.5) return;
    const Vector3 at = aroundYou(s.metres, s.turn), mine = here();
    ENTITY::FREEZE_ENTITY_POSITION(g_officer, FALSE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_officer, at, FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(g_officer, std::atan2(at.x - mine.x, mine.y - at.y) + off);  // forward is (-sin h, cos h)
    ENTITY::FREEZE_ENTITY_POSITION(g_officer, TRUE);
}
void viewAhead(float turn = 0.f) { CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH(turn, 0.f); }  // so that the picture shows them
void topicCam(const Vector3& eye, Vector3 look, float fov);  // release_topics.inc
void topicCamOff();
void bareHands() { WEAPON::SET_CURRENT_PED_WEAPON(me(), 0x5595784Fu, TRUE, 0, FALSE, FALSE, 0); }
// Better Life sleeps while the police are measured: its own stars came in between on 2026-12-22 ("blood on the clothes").
void lifeSleeps() { if (lifeBegin()) g_lua.setOn(modNumber(kLife), false); }

void capBack() { PLAYER::SET_MAX_WANTED_LEVEL(5); }

// ---------------------------------------------------------------------------------------------------- police sight
struct SightCase { const char* name; float metres, off; bool wall; int want; };  // want: 1 the card says "sees you", 0 it does not, 2 out of reach
constexpr SightCase kSight[] = {
    {"5 m, looks at you", 5.f, 0.f, false, 1},          {"15 m, looks at you", 15.f, 0.f, false, 1},
    {"30 m, looks at you", 30.f, 0.f, false, 1},        {"60 m, looks at you", 60.f, 0.f, false, 2},
    {"15 m, turned 60 degrees", 15.f, 1.047f, false, 1}, {"15 m, turned 100 degrees", 15.f, 1.745f, false, 0},
    {"15 m, back to you", 15.f, 3.1416f, false, 0},     {"5 m, back to you", 5.f, 3.1416f, false, 0},
    {"behind a wall, looks your way", 0.f, 0.f, true, 0}};
Spot g_sightSpot[std::size(kSight)];
std::string g_sightWith[std::size(kSight)];
Spot g_wall;
void findPlaces() {
    add("police sight: places around you", 30000, [](ULONGLONG t) {
        static int step = 0;
        static size_t i = 0;
        static const float kWalls[] = {15.f, 10.f, 20.f, 30.f, 40.f};
        if (t == 0) { step = 0, i = 0, g_wall = Spot{}; for (Spot& s : g_sightSpot) s = Spot{}; }
        if (i < std::size(kSight)) {
            if (kSight[i].wall || findSpot(&g_sightSpot[i], kSight[i].metres, true, &step)) step = 0, ++i;
            return false;
        }
        const size_t w = i - std::size(kSight);
        if (w < std::size(kWalls) && !g_wall.found) {
            if (findSpot(&g_wall, kWalls[w], false, &step)) step = 0, ++i;
            return false;
        }
        for (size_t k = 0; k < std::size(kSight); ++k) if (kSight[k].wall) g_sightSpot[k] = g_wall;
        std::string say;
        for (size_t k = 0; k < std::size(kSight); ++k) say += fmt("; %s: ", kSight[k].name) + (g_sightSpot[k].found ? fmt("%.0f m, %.0f degrees to the left", g_sightSpot[k].metres, g_sightSpot[k].turn * 57.2958f) : std::string("no such place"));
        line("sight: places" + say);
        return true;
    });
}
float lastSeen() { return vh::invoke<int>(0xC6083B9EAAA46238ull, me(), 0, FALSE) < 0 ? -1.f : LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW(me(), 0, FALSE); }
std::string sightNumbers() {
    const auto& p = vhgs::g_ps;
    return fmt("test officer %.1f m away, clear line %d; the card: %d near, %d see you, nearest %.0f m; the game: cached sight %X, seeing range %.1f m, faces you %d", metresTo(g_officer),
               ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(g_officer, me(), TRUE, FALSE) != FALSE, p.near_, p.seeing, p.metres, static_cast<uint32_t>(PED::CAN_PED_SEE_PED_CACHED(g_officer, me())),
               PED::_GET_PED_SEEING_RANGE(g_officer), PED::IS_PED_FACING_PED(g_officer, me(), 1.31f) != FALSE);
}
// The card reads only while its row is on and the menu is closed.
void sightOn() { setMenuOpen(false), bareHands(), press("View" VH_IN "Police sight", 1); }
void addSight() {
    once("police sight on", [] { lifeSleeps(); dropStars(); sightOn(); });
    findPlaces();
    for (size_t i = 0; i < std::size(kSight); ++i) {
        const std::string name = std::string("Police sight: ") + kSight[i].name;
        add(name, 9000, [i, name](ULONGLONG t) {
            const SightCase& c = kSight[i];
            if (!needOfficer().empty()) return result(SKIP, name, needOfficer()), true;
            if (!g_sightSpot[i].found) return result(SKIP, name, c.wall ? "no wall within 40 m" : "no clear view that far"), true;
            if (t == 0) officerTo(g_sightSpot[i], c.off), viewAhead(g_sightSpot[i].turn);
            if (t < 3500) return false;
            const auto& p = vhgs::g_ps;
            const bool line = ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(g_officer, me(), TRUE, FALSE) != FALSE;
            const bool ok = c.want == 2 ? p.near_ == 0 : p.near_ >= 1 && (p.seeing > 0) == (c.want == 1);
            const bool fair = p.near_ <= 1 && line != c.wall;  // another officer, or the place is not what it was looked for
            result(ok && fair ? PASS : fair ? FAIL : LOOK, name, sightNumbers());
            return true;
        });
        shot("sight-" + std::string(kSight[i].name), [i] { return needOfficer().empty() && g_sightSpot[i].found; });
    }
}
// The same places with a star up: then the game says itself whether an officer has you in view (0x336FF3B161B9577A: 1 or 0, right at all
// nine places on 2026-12-24). How long ago one last saw you is written beside it; it stays at 0 while a star is young. The star comes the way it does in "One
// star", where it came every time: the officer in place, a quiet moment, then one is asked for. On 2026-12-24 it was asked for in the tick
// that moved the officer and with the dispatch off, and all nine places had none. Nobody else comes once it is there; if it goes with that,
// the next one is measured with the dispatch on.
void addSightWanted() {
    static const char* const kDispatch = "Wanted" VH_IN "Police dispatch off";
    for (size_t i = 0; i < std::size(kSight); ++i) {
        const std::string name = std::string("Police sight with a star: ") + kSight[i].name;
        add(name, vhrules::StarWatch::kMost + 2000, [i, name](ULONGLONG t) {
            static float most = 0.f, least = 0.f;
            static int seeing = 0, inView = 0, told = 0;  // the card's own reckoning, the game's answer, how often it had one
            static vhrules::StarWatch watch;
            g_sightWith[i].clear();
            if (!needOfficer().empty()) return result(SKIP, name, needOfficer()), true;
            if (!g_sightSpot[i].found) return result(SKIP, name, "no such place here"), true;
            if (t == 0) {
                most = -1.f, least = 9999.f, seeing = inView = told = 0, watch = {};
                putBack(kDispatch), dropStars(), capBack(), bareHands();
                officerTo(g_sightSpot[i], kSight[i].off), viewAhead(g_sightSpot[i].turn);
            }
            const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
            const vhrules::Star now = watch.tick(t, stars);
            if (now == vhrules::Star::ask) {
                most = -1.f, least = 9999.f, seeing = inView = told = 0;
                putBack(kDispatch), dropStars(), capBack(), PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 1);
            } else if (stars && watch.asked() == 1) press(kDispatch, 1);
            if (now == vhrules::Star::read) {
                seeing += vhgs::g_ps.seeing > 0;
                told += vhgs::g_wa.inView >= 0, inView += vhgs::g_wa.inView == 1;
                const float s = lastSeen();
                most = std::max(most, s), least = std::min(least, s);
            }
            if (now == vhrules::Star::none)
                return result(SKIP, name, fmt("no star to measure with: asked %d times, %d stars now, score %d, most possible %d, Never wanted %d", watch.asked(), stars, LAW::GET_WANTED_SCORE(me()), PLAYER::GET_MAX_WANTED_LEVEL(), g_wish.law.noStars)), true;
            if (now != vhrules::Star::done) return false;
            const int reads = watch.reads();
            if (!told) return result(SKIP, name, fmt("%d stars, but the game does not say whether it sees you", stars)), true;
            const bool game = inView * 2 > told, card = seeing * 2 > reads;
            g_sightWith[i] = game == card ? "same" : game ? "only the game" : "only the card";
            // The card looks 55 m far on purpose; farther away the game may still see you.
            const bool ok = game == card || kSight[i].want == 2;
            result(vhgs::g_ps.near_ > 1 ? LOOK : ok ? PASS : FAIL, name, fmt("%d stars (asked for %d times), the game last saw you %.1f to %.1f s ago and says it %s you (%d of %d reads), the card alone says %s (%d of %d reads); ", stars, watch.asked(), least, most,
                   game ? "sees" : "does not see", inView, told, card ? "seen" : "not seen", seeing, reads) + sightNumbers());
            return true;
        });
    }
    once("police sight: the comparison", [] {
        std::string say;
        int agree = 0, all = 0;
        for (size_t i = 0; i < std::size(kSight); ++i) if (!g_sightWith[i].empty()) ++all, agree += g_sightWith[i] == "same", say += fmt("; %s: ", kSight[i].name) + g_sightWith[i];
        result(all ? LOOK : SKIP, "Police sight: the card and the game", fmt("the same at %d of %d places", agree, all) + say);
        dropStars(), putBack("Wanted" VH_IN "Police dispatch off");
    });
}

// ---------------------------------------------------------------------------------------------------- one star
// With an officer in view one star became three (score 1000) within a third of a second, three times of three on
// 2026-12-22; with nobody near it stayed one (score 100). Police Supremacy now holds the most possible at one for a moment.
void addOneStar() {
    struct Case { const char* name; float metres, off; bool gun, held; };
    static const Case kCases[] = {{"nobody sees you", 40.f, 3.1416f, false, false}, {"an officer looks, empty hands", 12.f, 0.f, false, false}, {"an officer looks, a gun in your hand", 12.f, 0.f, true, false},
                                  {"an officer with the back to you", 12.f, 3.1416f, false, false}, {"an officer looks, held at one", 12.f, 0.f, false, true}, {"an officer looks, a gun, held at one", 12.f, 0.f, true, true}};
    for (const Case& c : kCases) {
        const std::string name = std::string("One star: ") + c.name;
        add(name, 16000, [c, name](ULONGLONG t) {
            static Spot spot;
            static int step = 0, first = 0, atRelease = 0;
            static ULONGLONG from = 0;
            if (!needOfficer().empty()) return result(SKIP, name, needOfficer()), true;
            if (t == 0) {
                spot = Spot{}, step = first = atRelease = 0, from = 0;
                dropStars(), capBack();
                if (c.gun) WEAPON::SET_CURRENT_PED_WEAPON(me(), kTestPistol, TRUE, 0, FALSE, FALSE, 0); else bareHands();
            }
            if (!g_phase) {
                if (!spot.found && !findSpot(&spot, c.metres, true, &step)) return false;
                if (!spot.found) return result(SKIP, name, "no clear view that far"), true;
                officerTo(spot, c.off), g_phase = 1, from = t;
                return false;
            }
            const ULONGLONG on = t - from;
            const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
            if (g_phase == 1) {
                if (on < 2500) return false;
                if (stars) return result(LOOK, name, fmt("%d stars before one was asked for", stars)), true;
                if (c.held) PLAYER::SET_MAX_WANTED_LEVEL(1);
                PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 1), g_phase = 2, from = t;
                return false;
            }
            if (!first && stars) first = stars, line(name + fmt(": %d stars after %.2f s, score %d", stars, static_cast<double>(on) / 1000.0, LAW::GET_WANTED_SCORE(me())));
            if (g_phase == 2 && on >= 2500) atRelease = stars, g_phase = 3, capBack();
            if (on < 6500) return false;
            const bool one = first == 1 && atRelease == 1 && stars == 1;
            result(one ? PASS : c.held ? FAIL : LOOK, name, fmt("asked for 1: %d at first, %d after 2.5 s, %d after 6.5 s, score %d, most possible %d, weapon %08X", first, atRelease, stars, LAW::GET_WANTED_SCORE(me()),
                   PLAYER::GET_MAX_WANTED_LEVEL(), static_cast<uint32_t>(WEAPON::GET_BEST_PED_WEAPON(me(), FALSE, FALSE))));
            dropStars();
            return true;
        });
    }
    once("one star: over", [] { capBack(), dropStars(), bareHands(); });
}

// ---------------------------------------------------------------------------------------------------- another person's body
struct OtherBody { double size = NAN; float metres = 0.f; std::map<uint32_t, float> controls; };
OtherBody otherBody() {
    OtherBody b;
    if (!needPed().empty()) return b;
    b.size = sizeOf(g_person), b.metres = PED::_GET_PED_HEIGHT(g_person);
    bodyControls(g_person, b.controls);
    return b;
}
OtherBody g_otherOwn;
int g_otherRows[4] = {-1};
void otherRowsBack() {
    if (g_otherRows[0] < 0) return;
    vhother::g_who = g_otherRows[0], vhother::g_height = g_otherRows[1], vhother::g_fat = g_otherRows[2], vhother::g_muscle = g_otherRows[3];
    g_otherRows[0] = -1;
}
// The two side by side before the camera of the test. On 2026-12-24 the camera was the game's own, behind you: in all seven pictures you
// stood in front of the person who was measured (release_rules.h has the places, and says what is wrong with a picture).
struct { bool set = false; vhrules::Point you; vhrules::Pair pair; } g_pairPlace;
vhrules::Point pointOf(const Vector3& v) { return {v.x, v.y, v.z}; }
Vector3 placeOf(const vhrules::Point& p) { return vec(p.x, p.y, p.z); }
void findPairPlace() {  // from where you stand: a way that is free as far as the camera, and room beside you
    constexpr int kWays = 24;
    const Vector3 mine = here();
    const float h = ENTITY::GET_ENTITY_HEADING(me());
    g_pairPlace = {true, pointOf(mine), vhrules::sideBySide(pointOf(mine), h, 1)};
    for (int step = 0; step < kWays; ++step)
        for (const int side : {1, -1}) {
            const float turn = static_cast<float>((step + 1) / 2 * (step % 2 ? 1 : -1)) * kHalfTurn * 2.f / static_cast<float>(kWays);
            const vhrules::Pair p = vhrules::sideBySide(pointOf(mine), h + turn, side);
            const Vector3 other = placeOf(p.other), eye = placeOf(p.view.eye);
            float z = 0.f;
            if (!groundUnder(vec(other.x, other.y, other.z + 0.5f), &z) || std::fabs(z + 1.f - mine.z) > 0.4f) continue;
            if (!clearTo(vec(eye.x, eye.y, eye.z - 0.6f)) || ray(vec(other.x, other.y, other.z + 0.6f), eye).any || ray(vec(other.x, other.y, other.z - 0.5f), eye).any || ray(vec(mine.x, mine.y, mine.z + 0.3f), vec(other.x, other.y, other.z + 0.3f)).any) continue;
            g_pairPlace.pair = p;
            return;
        }
    line("other person: no free place for a camera before you, the pictures may not show both");
}
std::string pairFault() { return needPed().empty() ? vhrules::pictureFault(g_pairPlace.pair.view, pointOf(here()), pointOf(ENTITY::GET_ENTITY_COORDS(g_person, FALSE))) : needPed(); }
void pairStands() {  // both in their places, and the camera there
    if (!g_pairPlace.set || !needPed().empty()) return;
    if (!pairFault().empty()) {
        const float h = g_pairPlace.pair.heading;
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), placeOf(g_pairPlace.you), FALSE, FALSE, FALSE, 0.f), ENTITY::SET_ENTITY_HEADING(me(), h);
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_person, placeOf(g_pairPlace.pair.other), FALSE, FALSE, FALSE, 0.f), ENTITY::SET_ENTITY_HEADING(g_person, h);
    }
    const vhrules::View& v = g_pairPlace.pair.view;
    topicCam(placeOf(v.eye), placeOf(v.look), v.fov);
}
std::string pairSays() { const std::string wrong = pairFault(); return "; in the picture: " + (wrong.empty() ? std::string("both whole and side by side") : wrong); }
void addOtherPerson() {
    takePerson();
    add("other person: as they are", 6000, [](ULONGLONG t) {
        if (!needPed().empty()) return true;
        if (t == 0) {
            g_otherRows[0] = vhother::g_who, g_otherRows[1] = vhother::g_height, g_otherRows[2] = vhother::g_fat, g_otherRows[3] = vhother::g_muscle;
            findPairPlace();
            TASK::CLEAR_PED_TASKS_IMMEDIATELY(g_person, FALSE, FALSE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_person, TRUE);
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_person, placeOf(g_pairPlace.pair.other), FALSE, FALSE, FALSE, 0.f);
            ENTITY::SET_ENTITY_HEADING(g_person, g_pairPlace.pair.heading), ENTITY::SET_ENTITY_HEADING(me(), g_pairPlace.pair.heading);
            pairStands();
        }
        if (t < 2000) return false;
        g_otherOwn = otherBody();
        line(fmt("other person: size %.3f, %.3f m, %zu body controls", g_otherOwn.size, g_otherOwn.metres, g_otherOwn.controls.size()) + pairSays());
        return true;
    });
    shot("other-own", [] { return needPed().empty(); });
    struct Case { const char* name; int height, fat, muscle; };  // the places in the rows: 5 = their own height, 2 = their own body
    static const Case kCases[] = {{"110 % tall", 10, 2, 2}, {"90 % tall", 0, 2, 2}, {"fat +100 %", 5, 6, 2}, {"fat -50 %", 5, 0, 2}, {"muscle +100 %", 5, 2, 6}, {"their own again", 5, 2, 2}};
    for (const Case& c : kCases) {
        const std::string name = std::string("Other person: ") + c.name;
        add(name, 9000, [c, name](ULONGLONG t) {
            const bool own = c.height == 5 && c.fat == 2 && c.muscle == 2;
            if (!needPed().empty()) return result(SKIP, name, needPed()), true;
            if (t == 0) {
                pairStands();
                if (own) press("Look" VH_IN "Other people: back to their own");
                else g_peopleSel = g_person, vhother::g_who = 1, vhother::g_height = c.height, vhother::g_fat = c.fat, vhother::g_muscle = c.muscle, press("Look" VH_IN "Other person: change them now");
            }
            if (t < 4500) return false;  // long enough for the game to put its own values back, if it wants to
            const OtherBody now = otherBody();
            const double want = vhother::percent(c.height) / 100.0, is = now.size / g_otherOwn.size;
            int all = 0, right = 0;
            float moved = 0.f;
            std::string wrong;
            for (int i = 0; i < kBodyControlCount; ++i) {
                const BodyControl& b = kBodyControls[i];
                if (!g_otherOwn.controls.count(b.more) || !now.controls.count(b.more)) continue;
                const float pct = static_cast<float>(b.kind == 1 ? kBodyStepPct[c.fat] : b.kind == 2 ? kBodyStepPct[c.muscle] : 0) / 100.f;
                const bool pair = b.less && g_otherOwn.controls.count(b.less);
                const float a = g_otherOwn.controls[b.more], z = now.controls.at(b.more), should = std::clamp(a + (pair ? std::max(pct, 0.f) : pct), kBodyMin, kBodyMax);
                ++all, moved += std::fabs(z - a);
                if (std::fabs(z - should) < 0.05f) ++right;
                else if (wrong.size() < 160) wrong += std::string(wrong.empty() ? "; wrong: " : ", ") + kBodyControlName[i] + fmt(" %.2f, wanted %.2f", z, should);
            }
            const bool tall = std::fabs(is - want) < 0.015;
            result(!std::isfinite(is) ? SKIP : tall && all && right == all ? PASS : tall && !all ? LOOK : FAIL, name,
                   fmt("size %.3f = %.0f %% of their own (wanted %.0f), %.3f m instead of %.3f; %d of %d body controls as wanted, moved by %.2f together", now.size, is * 100.0, want * 100.0, now.metres, g_otherOwn.metres, right, all, moved) + wrong + pairSays());
            return true;
        });
        shot("other-" + std::string(c.name), [] { return needPed().empty(); });
    }
    once("other person: over", [] {
        topicCamOff(), g_pairPlace = {};
        otherRowsBack();
        if (thereIs(g_person) > 0.5) deletePerson(g_person);
        g_person = Ped{};
    });
}

// ---------------------------------------------------------------------------------------------------- the cold
bool modPress(const std::string& page, const std::string& label) {
    const ModRow r = modRow(page, label);
    if (!r.it || r.it->kind != lh::Item::ACTION) return false;
    g_lua.select(g_lua.generation(), r.mod, r.page, r.item);
    return true;
}
constexpr const char* kDress[] = {"your own clothes", "light clothes", "a jacket"};
struct Night { int soaked = -1, freezing = -1, cold = -1; float warm = -1.f; bool jacket = false; } g_night[3];
void addDress(int kind) {
    ownClothes("cold: your own clothes");
    if (!kind) return;
    for (const char* cat : {kind == 1 ? "T-Shirts" : "Jackets", kind == 1 ? "Shorts" : ""})
        if (*cat) add(std::string("cold: put on ") + cat, 14000, [cat](ULONGLONG t) {
            if (t == 0 && !vhuni::g_job.kind && !wearKind(cat)) return line(std::string("cold: no ") + cat + " in the list for this body"), true;
            return wearJob(t);
        });
}
// A night in the rain from midnight on, ten minutes of the clock each second, until the cold is there.
void addNight(int kind) {
    const std::string name = std::string("Needs: a night in the rain, ") + kDress[kind];
    add(name, 120000, [kind, name](ULONGLONG t) {
        static ULONGLONG next = 0;
        static int minutes = 0;
        static float rain = 0.f;
        Night& g = g_night[kind];
        if (t == 0) {
            g = Night{}, next = 0, minutes = 0, rain = 0.f;
            lh::Game::Outfit o;
            if (!g_luaGame.outfit(me(), &o)) return result(SKIP, name, "the clothes cannot be read"), true;
            if (kind == 1 && o.warm >= 0.25f) return result(SKIP, name, "not light: " + wearText(o)), true;
            if (kind == 2 && !o.jacket) return result(SKIP, name, "no jacket on: " + wearText(o)), true;
            g.warm = o.warm, g.jacket = o.jacket;
            dropStars();
            if (!(g_life.set ? lifeFresh() : lifeBegin()) || !modToggle("Better Life", "Needs", true)) return result(SKIP, name, "Needs does not run"), true;
            skyKeep();
            CLOCK::SET_CLOCK_TIME(0, 0, 0, FALSE);
            g_wish.nature.skyStays = true, g_wish.nature.sky = 6, setWeather(6);
        }
        if (!g_phase) {
            if (t < 1500) return false;
            const bool a = modToggle("Needs", "Rain and cold make me ill", true), b = modToggle("Needs", "My clothes count (in testing)", true), c = modToggle("Needs", "Ask the game about cold weather (in testing)", false);
            if (!a || !b || !c || !modPress("Needs", "Fill everything")) return result(FAIL, name, "the rows of Needs are not there"), true;  // hungry or tired people catch it sooner
            rain = MISC::GET_RAIN_LEVEL();
            if (rain < 0.7f && t < 30000) return false;
            if (rain < 0.15f) return result(SKIP, name, fmt("no rain came: %.2f", rain)), true;
            if (modSays("Needs", "Cold").find("hours left") != std::string::npos) return result(SKIP, name, "you had a cold already"), true;
            g_phase = 1;
        }
        if (t < next) return false;
        next = t + 1000;
        const std::string wet = modSays("Needs", "Clothes"), cold = modSays("Needs", "Cold");
        if (g.soaked < 0 && wet.rfind("soaked", 0) == 0) g.soaked = minutes;
        if (g.freezing < 0 && cold.find("freezing") != std::string::npos) g.freezing = minutes;
        if (g.cold < 0 && cold.find("hours left") != std::string::npos) g.cold = minutes;
        if (minutes % 30 == 0 || g.cold >= 0) line(name + fmt(": %d minutes, rain %.2f, ", minutes, MISC::GET_RAIN_LEVEL()) + wet + "; cold: " + cold);
        if (g.cold < 0 && minutes < 390) return minutes += 10, CLOCK::SET_CLOCK_TIME(minutes / 60, minutes % 60, 0, FALSE), false;
        // the plan (needs/main.lua): wet enough to chill at 0.4, then 180 minutes, at night 1.5 times and by the clothes 0.5 to 1.4 times as fast
        const float wetting = std::min(1.f, rain + 0.3f) / (g.jacket ? 75.f : 45.f), plan = 0.4f / wetting + 120.f / std::clamp(1.4f - g.warm, 0.5f, 1.4f);
        result(g.cold >= 0 && std::fabs(static_cast<float>(g.cold) - plan) <= 30.f ? PASS : FAIL, name, fmt("warm %.2f%s: soaked after %d, freezing after %d, a cold after %d minutes (-1 never), planned %.0f; rain %.2f, interior %d", g.warm,
               g.jacket ? " with a jacket" : "", g.soaked, g.freezing, g.cold, plan, rain, INTERIOR::GET_INTERIOR_FROM_ENTITY(me())));
        return true;
    });
    shot(std::string("night-") + kDress[kind], [kind] { return g_night[kind].cold >= 0; });
}
struct ColdSky { int weather, hour; bool found; } g_coldSky{};
void addGameCold() {  // MISC::_0x40221393C9671267 and _0x95870E1A0ED5FA36: nobody has seen them change yet
    add("Needs: the game's word for cold", 40000, [](ULONGLONG t) {
        static const int kSky[] = {0, 1, 5, 6, 9}, kHour[] = {4, 15};
        static int at = 0, cold = 0, warm = 0;
        static ULONGLONG next = 0;
        constexpr int kAll = static_cast<int>(std::size(kSky) * std::size(kHour));
        const auto set = [] { CLOCK::SET_CLOCK_TIME(kHour[at % 2], 0, 0, FALSE); g_wish.nature.skyStays = true, g_wish.nature.sky = kSky[at / 2], setWeather(g_wish.nature.sky); };
        if (t == 0) return at = cold = warm = 0, g_coldSky = {}, skyKeep(), set(), next = 3000, false;
        if (t < next) return false;
        const bool c = MISC::_0x40221393C9671267() != FALSE, w = MISC::_0x95870E1A0ED5FA36() != FALSE;
        cold += c, warm += w;
        if (c && !w && !g_coldSky.found) g_coldSky = {kSky[at / 2], kHour[at % 2], true};
        line(fmt("needs: the game's word at %d o'clock, %s: cold %d, warm %d", kHour[at % 2], kWeatherNames[kSky[at / 2]], c, w));
        if (++at < kAll) return set(), next = t + 3000, false;
        result(cold && cold < kAll ? PASS : LOOK, "Needs: the game's word for cold", fmt("cold in %d and warm in %d of %d weathers and hours", cold, warm, kAll) + (cold || warm ? "" : ": it never says either, the row does nothing here"));
        return true;
    });
}
void addDryCold() {
    add("Needs: a cold day in light clothes", 60000, [](ULONGLONG t) {
        const char* const name = "Needs: a cold day in light clothes";
        static ULONGLONG next = 0;
        static int minutes = 0;
        lh::Game::Outfit o;
        if (t == 0) {
            next = 0, minutes = 0;
            if (!g_coldSky.found) return result(SKIP, name, "the game called no weather cold"), true;
            if (!g_luaGame.outfit(me(), &o) || o.warm >= 0.25f) return result(SKIP, name, "no light clothes on"), true;
            if (!(g_life.set ? lifeFresh() : lifeBegin()) || !modToggle("Better Life", "Needs", true)) return result(SKIP, name, "Needs does not run"), true;
            g_wish.nature.skyStays = true, g_wish.nature.sky = g_coldSky.weather, setWeather(g_wish.nature.sky);
        }
        if (!g_phase) {
            if (t < 3000) return false;
            g_phase = 1;
            if (MISC::GET_RAIN_LEVEL() > 0.15f) return result(SKIP, name, "it rains in the only cold weather"), true;
            if (!modToggle("Needs", "Ask the game about cold weather (in testing)", true)) return result(FAIL, name, "the row is not there"), true;
        }
        if (t < next) return false;
        next = t + 1000;
        const std::string cold = modSays("Needs", "Cold");
        const bool freezing = cold.find("freezing") != std::string::npos;
        if (!freezing && minutes < 300) return minutes += 10, CLOCK::SET_CLOCK_TIME((g_coldSky.hour + minutes / 60) % 24, minutes % 60, 0, FALSE), false;
        result(freezing ? PASS : FAIL, name, fmt("freezing after %d minutes, planned 180; ", minutes) + modSays("Needs", "Clothes") + "; cold: " + cold);
        return true;
    });
}
void addCarDries() {
    add("Needs: a car dries you", 60000, [](ULONGLONG t) {
        const char* const name = "Needs: a car dries you";
        static ULONGLONG next = 0;
        static int minutes = 0;
        static std::string before;
        if (t == 0) {
            next = 0, minutes = 0, before = g_life.set ? modSays("Needs", "Clothes") : "";
            if (!needCar().empty() || before.rfind("soaked", 0) != 0) return result(SKIP, name, !needCar().empty() ? needCar() : "you were not soaked: " + before), true;
        }
        if (t < next) return false;
        next = t + 1000;
        const std::string wet = modSays("Needs", "Clothes");
        if (wet.rfind("dry", 0) != 0 && minutes < 90) return minutes += 10, CLOCK::SET_CLOCK_TIME(8 + minutes / 60, minutes % 60, 0, FALSE), false;
        result(wet.rfind("dry", 0) == 0 && minutes <= 50 ? PASS : FAIL, name, fmt("rain %.2f, dry after %d minutes in the car, planned at most 40; ", MISC::GET_RAIN_LEVEL(), minutes) + wet);
        return true;
    });
}
void addCold() {
    addGameCold();
    addDress(1);
    addDryCold();
    addNight(1);
    addDress(0);
    addNight(0);
    addDress(2);
    addNight(2);
    takeCar("cold: a car as a roof", true);
    addCarDries();
    leaveCar(true);
    ownClothes("cold: your own clothes again");
    once("Needs: the cold and the clothes", [] {
        const Night &own = g_night[0], &light = g_night[1], &thick = g_night[2];
        const int n = (own.cold >= 0) + (light.cold >= 0) + (thick.cold >= 0);
        const bool ok = (light.cold < 0 || own.cold < 0 || light.cold <= own.cold) && (own.cold < 0 || thick.cold < 0 || own.cold < thick.cold) && (light.cold < 0 || thick.cold < 0 || light.cold < thick.cold);
        result(n < 2 ? SKIP : ok ? PASS : FAIL, "Needs: warm clothes keep a cold off for longer", fmt("a cold after %d minutes in light clothes (warm %.2f), %d in your own (%.2f), %d in a jacket (%.2f); -1 not measured", light.cold, light.warm, own.cold, own.warm, thick.cold, thick.warm));
        skyBack(), lifeEnd();
    });
}
void peopleEnd() {
    if (g_pairPlace.set) topicCamOff(), g_pairPlace = {};
    putBack("Wanted" VH_IN "Police dispatch off");
    otherRowsBack();
    if (PLAYER::GET_MAX_WANTED_LEVEL() == 1) capBack();
}  // also after a stop in the middle, from newestEnd
#undef VH_IN
}  // namespace vhrt
