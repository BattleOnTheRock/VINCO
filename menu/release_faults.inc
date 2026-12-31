// Release test, part "faults" (2026-12-26): what a fault report would say. The menu is opened, a page and a row are used like a player would,
// into a car and out of it, and after each the trail in the hook has to have the step. Then the situation is held against what the game says at
// that moment. Nothing is sent, no fault is made up, and no file is written: it only reads. Included by release_test.inc after release_hazards.inc.
// The word "lifeerror" (2026-12-27): a mod of ours fails once for real (probe/test.lua), and that has to become a fault with its place.
namespace vhrt {
struct FaultTest { bool on = false; int good = 0, bad = 0, sent = 0; } g_faultTest;
void faultsEnd() {  // however the run ends
    if (!std::exchange(g_faultTest.on, false)) return;
    if (g_open) setMenuOpen(false);
}
void faultSays(bool good, const std::string& name, const std::string& detail) {
    ++(good ? g_faultTest.good : g_faultTest.bad);
    result(good ? PASS : FAIL, "Fault report: " + name, detail);
}
std::string trailText() {
    char text[8192];
    const uint32_t size = ::getSteps(text, sizeof text);
    return std::string(text, std::min<size_t>(size, sizeof text - 1));
}
// Does something, and waits until the last steps have the one that belongs to it.
void addStepOf(const std::string& say, const std::string& wanted, std::function<bool()> doIt, ULONGLONG most = 6000) {
    const auto fresh = [wanted] {
        const auto trail = vhfault::trailOf(trailText());
        return std::any_of(trail.begin(), trail.end(), [&](const vhfault::Stepped& s) { return s.step == wanted && s.ago == "5s"; });
    };
    add("faults: " + say, most + 3000, [=](ULONGLONG t) {
        if (t == 0 && !doIt()) return faultSays(false, say, "it could not be done, so there is no step to look for"), true;
        if (t < 300) return false;
        if (fresh()) return faultSays(true, say, wanted + fmt(" in the trail after %llu ms", t)), true;
        if (t < most) return false;
        const auto trail = vhfault::trailOf(trailText());
        std::string last;
        for (size_t i = trail.size() > 6 ? trail.size() - 6 : 0; i < trail.size(); ++i) last += " " + trail[i].step;
        return faultSays(false, say, wanted + " is not in the trail. The last ones:" + last), true;
    });
}
bool pressBlinker() {  // through the tab, as a player does it: only that way it leaves a step
    for (const RdTab& t : g_rdTabs) {
        if (t.name != "This vehicle") continue;
        const auto& rows = g_book.sheets[static_cast<size_t>(t.page)].rows;
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].caption == "Blinkers" && !rows[i].stands.parts.empty()) return rdActivatePart(t.page, static_cast<int>(i), 0, 0, false), true;
    }
    return false;
}
void situationAgrees(const char* when) {
    const vhfault::Situation& h = vhfaults::g_f.how;
    const Ped p = me();
    if (!p.valid()) return result(SKIP, "Fault report: the situation", "nobody to look at");
    const bool sits = PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE;
    const int hour = CLOCK::GET_CLOCK_HOURS(), stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    std::string wrong;
    const auto is = [&](int which, const std::string& wanted) {
        if (h.state[which] != wanted) wrong += std::string(" ") + vhfault::stateFields()[static_cast<size_t>(which)].name + " says " + h.state[which] + ", the game " + wanted + ";";
    };
    is(vhfault::ON, sits ? "car" : "foot"), is(vhfault::DAY, hour < 6 || hour >= 20 ? "night" : "day"), is(vhfault::STARS, vhfault::starsOf(stars)), is(vhfault::MENU, g_open ? "open" : "closed");
    is(vhfault::SCREEN, "play");
    if (const int mission = vhgs::missionRuns(); mission >= 0) is(vhfault::MISSION, mission ? "yes" : "no");
    std::vector<std::string> on;
    for (const auto& m : g_lua.mods()) if (m->on && !m->outside) on.push_back(m->folder);
    if (vhfault::ownModsOf(on) != h.mods) wrong += fmt(" %zu mods of ours are on, it names %zu;", vhfault::ownModsOf(on).size(), h.mods.size());
    if (!::vhfault::fits(h)) wrong += " it does not fit the format;";
    faultSays(wrong.empty(), std::string("the situation agrees with the game, ") + when, wrong.empty() ? vhfault::lineOf(h) : wrong.substr(1));
}
void addFaults() {
    if (rehearsal()) return once("faults", [] { result(SKIP, "Fault report", "only in the game"); });
    quietPlace();
    once("faults: the hook has a trail", [] {
        g_faultTest = {}, g_faultTest.on = true;
        g_faultTest.sent = vhreports::g_reports.offered() ? vhreports::g_reports.seen().sent : 0;
        setMenuOpen(false);
        const auto trail = vhfault::trailOf(trailText());
        faultSays(!trail.empty() && trail.size() <= vhfault::kTrailMost, "the hook has a trail", fmt("%zu steps", trail.size()));
    });
    wait(5500);  // closing the menu just now left a step itself: it must be older than the five seconds that count below
    addStepOf("the menu opens", "menu-open", [] { return setMenuOpen(true), true; });
    addStepOf("a page", "page:world-time-weather", [] {
        for (const RdTab& t : g_rdTabs)
            if (vhfaults::pageStep(t.page) == "page:world-time-weather") return selectMenuPage(MAIN), selectMenuPage(t.page), true;
        return false;
    });
    addStepOf("the menu closes", "menu-closed", [] { return setMenuOpen(false), true; });
    takeCar("faults: into a car", true);
    addStepOf("into the car", "enter-car", [] { return myVehicle().valid(); });
    wait(2500, "faults: the situation is read every two seconds");
    once("faults: at the wheel", [] { situationAgrees("at the wheel"); });
    const std::string blinker = vhfault::rowStep("Blinkers: left", true);
    addStepOf("a row", blinker, pressBlinker);
    wait(2300);
    once("faults: the blinker off again", [] { pressBlinker(); });
    addStepOf("a row that shows a name says nothing of it", "row-own", [] { return vhfaults::noteRow(SAVED_CARS_P, "My red car"), trailText().find("My red car") == std::string::npos; });
    leaveCar(true);
    addStepOf("out of the car", "leave-vehicle", [] { return !myVehicle().valid(); });
    wait(2500);
    once("faults: on foot", [] { situationAgrees("on foot"); });
    once("faults: nothing went out", [] {
        const bool offered = vhreports::g_reports.offered();
        const int sent = offered ? vhreports::g_reports.seen().sent : 0;
        faultSays(sent == g_faultTest.sent, "nothing was sent", offered ? fmt("%d reports before, %d now", g_faultTest.sent, sent) : std::string("this version has no address for reports"));
        line("faults: the trail as a crash report would show it:\n" + trailText());
    });
    once("faults: end", [] {
        const FaultTest f = g_faultTest;
        faultsEnd();
        g_menuHow = f.bad ? "unclear" : "answered";
        line(fmt("measure: faults %s: %d looks as expected, %d not", f.bad ? "no" : "yes", f.good, f.bad));
    });
}
void addLifeError() {
    if (rehearsal()) return once("lifeerror", [] { result(SKIP, "Fault report: an error of a mod of ours", "only in the game"); });
    static uint32_t before;
    static bool ours;
    once("lifeerror: only the mod Game probe", [] {
        modsBegin(), before = vhfaults::g_f.errors, vhfaults::g_f.lastError.clear();
        const size_t at = modNumber("probe");
        ours = at < g_lua.mods().size() && vhfaults::ours(*g_lua.mods()[at]);
    });
    addModTest({"probe", "", "Game probe"}, "", 60000, vhround::only(vhround::modAsk("mod:probe/an error in this part is caught and logged")));
    once("lifeerror: end", [] {
        const uint32_t n = vhfaults::g_f.errors - before;
        const std::string last = vhfaults::g_f.lastError;
        modsEnd();
        // Changed files make it a mod from others, and of those no report speaks: then there is nothing to see here.
        const bool good = n == 1 && last.compare(0, 10, "nil probe/") == 0;
        const std::string what = !ours ? "Game probe is not as this build brought it, so it counts as a mod from others" : fmt("%u noted", n) + (last.empty() ? "" : ", the last one " + last);
        result(!ours ? SKIP : good ? PASS : FAIL, "Fault report: an error of a mod of ours", what);
        line(std::string("measure: M640 ") + (!ours ? "open " : good ? "yes " : "no ") + what);
        g_menuHow = !ours ? "skipped" : good ? "answered" : "unclear";
    });
}
}  // namespace vhrt
