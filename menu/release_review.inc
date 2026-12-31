// Release test, part "review" (2026-12-25): two rows that the code review found dead or let go while Labs is OFF: "Silent footsteps" and
// "Vignette and screen effects off". Labs goes off for these seconds. Each is first shown to be readable with the row off, then the game's own
// value is put back behind the row's back: the row has to take it away again by itself.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
struct Review { bool on = false, labs = false, loudBefore = false, quietAfter = false, filterBefore = false, clearAfter = false, rows = true; } g_review;
const char* const kReviewSteps = "Moves" VH_IN "Silent footsteps";
const char* const kReviewFilter = "View" VH_IN "Vignette and screen effects off";
// However the run ends (finish() calls it): Labs as it was and both rows as they were. Until 2026-12-26 only the last step did that:
// a stop in these eight seconds left Labs switched off and two rows of yours switched.
void reviewEnd() {
    if (!g_review.on) return;
    g_review.on = false;
    putBack(kReviewSteps), putBack(kReviewFilter);
    GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    g_labsEnabled = g_review.labs;
}
void addReview() {
    static constexpr int kLoud = 61;  // the flag of the row: TRUE = the game's own footsteps
    auto loud = [] { return PED::GET_PED_CONFIG_FLAG(me(), kLoud) != FALSE; };
    auto filter = [] { moreSetVision(1), g_visionMode = 0; };
    const auto wait = [](ULONGLONG ms) { return [ms](ULONGLONG t) { return t >= ms; }; };
    once("review: Labs off, both rows off", [filter] {
        g_review = {}, g_review.on = true, g_review.labs = g_labsEnabled, g_labsEnabled = false;
        g_review.rows = press(kReviewSteps, 0) && press(kReviewFilter, 0);
        PED::SET_PED_CONFIG_FLAG(me(), kLoud, TRUE), filter();
    });
    add("review: the game's own values stay", 3000, wait(1500));
    once("review: both rows on", [loud] {
        g_review.loudBefore = loud(), g_review.filterBefore = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX() >= 0;
        g_review.rows = press(kReviewSteps, 1) && press(kReviewFilter, 1) && g_review.rows;
    });
    add("review: the rows had their turn", 3000, wait(1200));
    once("review: the game's own values again", [filter] { PED::SET_PED_CONFIG_FLAG(me(), kLoud, TRUE), filter(); });
    add("review: the rows take them away", 3000, wait(1700));
    once("review: end", [loud] {
        Review& r = g_review;
        r.quietAfter = !loud(), r.clearAfter = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX() < 0;
        const bool stillOff = !g_labsEnabled;
        reviewEnd();
        const bool readable = r.rows && stillOff && r.loudBefore && r.filterBefore;
        const char* const answer = !readable ? "open" : r.quietAfter && r.clearAfter ? "yes" : "no";
        line(fmt("measure: M%d %s with Labs off: footsteps loud before %d, silent after %d; screen filter there before %d, gone after %d; rows found %d", g_round.now ? g_round.now : 380, answer, r.loudBefore, r.quietAfter, r.filterBefore,
                 r.clearAfter, r.rows));
        result(!readable ? LOOK : r.quietAfter ? PASS : FAIL, "Silent footsteps hold while Labs is OFF", r.quietAfter ? "silent again by itself" : "the game's own footsteps stayed");
        result(!readable ? LOOK : r.clearAfter ? PASS : FAIL, "Vignette and screen effects off holds while Labs is OFF", r.clearAfter ? "the filter went by itself" : "the filter stayed");
    });
}
}  // namespace vhrt
#undef VH_IN
