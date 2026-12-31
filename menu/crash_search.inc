// "Which mod crashes the game?" (SETTINGS > About): the menu's side of crash_search.h. In testing: not seen in the game yet. Pulled in
// behind mod_library.inc. Script thread only.
//
// Nothing of the player's is written over while it runs. The host of the Lua mods is told who has to stay off (Host::holdBack), and starts
// them all again without those; VINCO_LuaMods.ini and the stores stay as they are. The search has a file of its own, VINCO_CrashSearch.ini, with
// the player's choice in it as well: it is on the disk before each step, so a crash takes nothing with it. Without that file, or when nobody can
// read it, all mods run as the player has them.
namespace vhfind {
constexpr const char* kLife = "better-life";
constexpr ULONGLONG kMinute = 60000;
vhcrash::Search g_s;
struct Watch {
    ULONGLONG minuteAt = 0;  // when this run has got through its first minute
    ~Watch();                // the menu is left in the ordinary way
} g_watch;
bool g_ending = false, g_byYou = false;      // the parts get their switches back; a part was switched on by hand in the middle of a step
std::vector<std::string> g_leave;            // keys that stay off when it is over
ULONGLONG g_endUntil = 0;
std::string g_said;                          // the first line of the page: what the start found out by itself
std::filesystem::path file() { return menuFile(L"VINCO_CrashSearch.ini"); }
bool on() { return g_s.on(); }
bool write() {
    if (filecore::writeWhole(file(), vhcrash::writeSearch(g_s))) return true;
    logLine("VINCO: crash search: VINCO_CrashSearch.ini could not be written");
    return false;
}
Watch::~Watch() {
    if (!on() || g_s.run == vhcrash::Search::NONE) return;
    g_s.run = vhcrash::Search::LEFT;
    write();
}
std::string nowText() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char b[40];
    snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return b;
}
void holdNow() {
    const auto keys = g_s.heldBack();
    g_lua.holdBack({keys.begin(), keys.end()});
}
std::string namesOf(const std::vector<size_t>& units) {
    std::string out;
    for (const size_t i : units) out += (out.empty() ? "" : ", ") + g_s.units[i].name;
    return out;
}
void logStep() {
    const vhcrash::Plan p = g_s.plan();
    static constexpr const char* kWhat[] = {"try", "found", "found a pair", "none of ours", "no crash with all of them", "no clear answer"};
    std::string line = "VINCO: crash search: step " + std::to_string(p.step) + " of about " + std::to_string(p.about) + ", " + kWhat[p.what];
    if (!p.guilty.empty()) line += ": " + namesOf(p.guilty);
    std::string held;
    for (const std::string& key : g_s.heldBack()) held += " " + key;
    logLine((line + "; off:" + (held.empty() ? " nobody" : held)).c_str());
}

// ---- the parts of Better Life: their switches on its page, by the ids its main.lua has for them -----------------------------------------------
struct PartRow { std::string id, name; size_t row = 0; bool on = false; };
std::vector<PartRow> lifeParts() {
    std::vector<PartRow> out;
    const size_t at = modNumber(kLife);
    if (at == SIZE_MAX || !g_lua.mods()[at]->on) return out;
    lh::Mod& m = *g_lua.mods()[at];
    std::string text;
    if (filecore::readWhole(std::filesystem::path(m.dir) / L"main.lua", text) != filecore::Read::done) return out;
    const size_t from = text.find("local PARTS = {"), to = text.find("\n}", from);
    if (from == std::string::npos || to == std::string::npos) return out;
    for (const std::string& line : vhmods::lines(text.substr(from, to - from))) {
        PartRow p{vhmods::luaStringAfter(line, "id"), vhmods::luaStringAfter(line, "name")};
        if (p.id.empty() || p.name.empty()) continue;
        if (const lh::Item* it = vhmodlib::partRowOf(m, p.name, &p.row)) p.on = *it->on, out.push_back(std::move(p));
    }
    return out;
}
void setPart(const PartRow& p, bool to) {
    const size_t at = modNumber(kLife);
    lh::Item& it = g_lua.mods()[at]->pages[0].rows[p.row];
    *it.on = to;
    g_lua.select(g_lua.generation(), at, 0, p.row);  // its own switch: Better Life keeps it in its store by itself
}

// ---- one step after the other ------------------------------------------------------------------------------------------------------------------
void rebuildPage();
void apply() {
    write(), holdNow(), logStep();
    g_byYou = false, g_luaReload = true;
    rebuildPage();
}
void start(bool trial) {
    if (on()) return;
    if (!g_luaLoaded || g_luaChoicesUnread) return notify("Not now: the mods are not loaded yet, or another program holds their list");
    if (vhrt::running() && !trial) return notify("Not now: a test is running");
    vhcrash::Search s;
    std::vector<vhcrash::Mod> mods;
    const std::vector<PartRow> parts = lifeParts();
    for (const auto& m : g_lua.mods()) {
        s.mods[m->folder] = !m->switchedOff;
        if (!m->on || m->outside) continue;
        vhcrash::Mod one{m->folder, m->name, m->links.id, {}, {}};
        for (const vhmods::Need& need : m->links.needs) one.needs.push_back(need.id);
        if (m->folder == kLife)
            for (const PartRow& p : parts) if (p.on) one.parts.emplace_back(p.id, p.name);
        mods.push_back(std::move(one));
    }
    for (const PartRow& p : parts) s.parts[std::string(kLife) + "/" + p.id] = p.on;
    s.units = vhcrash::unitsOf(mods), s.trial = trial;
    if (!s.on()) return notify("None of our mods is switched on: there is nobody to suspect");
    s.named = vhcrash::namedIn(s.units, vhdiag::lastCrash());
    g_s = std::move(s), g_said.clear();
    if (!write()) return g_s = {}, notify("The search could not write its file, so it does not begin");
    apply();
    notify("The search has begun. Play as long as the crash usually takes, then come back to this page");
}
void answer(bool crashed) {
    if (!on() || g_ending) return;
    g_said.clear();
    g_s.answer(crashed);
    apply();
}
void back() {
    if (!on() || g_ending) return;
    g_said.clear();
    if (g_s.back()) apply();
    else notify("This is the first step");
}
// It is over: who is in LEAVE stays off for good, everything else is as it was before the first step.
void finish(std::vector<std::string> leave) {
    if (!on() || g_ending) return;
    std::map<std::string, bool> choices = g_lua.choices();
    for (const auto& m : g_lua.mods())
        if (const auto was = g_s.mods.find(m->folder); was != g_s.mods.end() && was->second == m->switchedOff) choices[m->folder] = was->second;
    for (const std::string& key : leave) if (key.find('/') == std::string::npos) choices[key] = false;
    g_lua.setChoices(std::move(choices));
    writeLuaChoices();
    g_lua.holdBack({leave.begin(), leave.end()});  // until their own switches are off
    g_leave = std::move(leave), g_ending = true, g_endUntil = GetTickCount64() + 20000, g_luaReload = true;
    rebuildPage();
}
void tickEnd() {
    const auto wanted = [](const PartRow& p) {
        const std::string key = std::string(kLife) + "/" + p.id;
        if (std::find(g_leave.begin(), g_leave.end(), key) != g_leave.end()) return false;
        const auto was = g_s.parts.find(key);
        return was == g_s.parts.end() ? p.on : was->second;
    };
    const size_t life = modNumber(kLife);
    const bool waits = !g_s.parts.empty() && life != SIZE_MAX && !g_lua.mods()[life]->switchedOff && !g_lua.mods()[life]->on;
    if (waits && GetTickCount64() < g_endUntil) return;
    std::vector<std::string> names;  // each switch builds the page of Better Life anew: the rows are looked for again each time
    for (const PartRow& p : lifeParts()) names.push_back(p.id);
    int changed = 0;
    for (const std::string& id : names)
        for (const PartRow& p : lifeParts()) {
            if (p.id != id) continue;
            const bool left = !wanted(p) && std::find(g_leave.begin(), g_leave.end(), std::string(kLife) + "/" + p.id) != g_leave.end();
            if (p.on != wanted(p) || left) setPart(p, wanted(p)), ++changed;
            break;
        }
    g_lua.holdBack({});
    std::error_code ec;
    filecore::settle(file());
    std::filesystem::remove(file(), ec);
    filecore::forget(file());
    logLine(("VINCO: crash search: over, your mods are as they were; left off: " + std::to_string(g_leave.size()) + ", parts switched: " + std::to_string(changed) + (ec ? "; its file could not be deleted" : "")).c_str());
    notify(g_leave.empty() ? "The search is over. Your mods are as they were" : "The search is over. What was found stays off, everything else is as it was");
    if (ec) g_s.trial = true, g_s.facts.clear(), write();  // a file that stays must not begin again at the next start
    g_s = {}, g_leave.clear(), g_ending = false, g_said.clear();
    rebuildLuaModsPage();
    rebuildPage();
}

// ---- the start of the game ----------------------------------------------------------------------------------------------------------------
void beforeLoad() {  // before any mod runs
    std::string text;
    const filecore::Read got = readPatiently(file(), text);
    if (got == filecore::Read::held) logLine("VINCO: crash search: another program holds VINCO_CrashSearch.ini: your mods run as you have them");
    if (got != filecore::Read::done || !vhcrash::readSearch(text, &g_s)) return;
    std::error_code ec;
    if (g_s.trial) {  // of the release test: nobody asked for it
        g_s = {};
        std::filesystem::remove(file(), ec);
        return logLine("VINCO: crash search: one of the release test was left behind and is gone");
    }
    const std::string report = vhdiag::lastCrash();
    const vhcrash::Last last = vhcrash::judge(g_s, vhcrash::timeOfReport(report));
    if (last == vhcrash::Last::CRASHED) {
        const auto named = vhcrash::namedIn(g_s.units, report);
        if (vhcrash::timeOfReport(report) >= g_s.loaded && !named.empty()) g_s.named = named;
        g_s.answer(true);
        g_said = "The last run counts as a crash. If that is wrong: ONE STEP BACK";
    } else if (last == vhcrash::Last::ASK) g_said = "How was the last run? Answer below";
    g_s.run = vhcrash::Search::NONE, g_s.loaded.clear();
    write(), holdNow(), logStep();
}
void afterLoad() {
    if (on() && !g_ending) {
        g_s.run = vhcrash::Search::LOADED, g_s.loaded = nowText();
        g_watch.minuteAt = GetTickCount64() + kMinute;
        write();  // on the disk before the first frame of a mod
        const vhcrash::Plan p = g_s.plan();
        static bool first = true;
        if (std::exchange(first, false) && !g_said.empty())
            notify(p.what == vhcrash::Plan::TRY ? "Crash search, step " + std::to_string(p.step) + " of about " + std::to_string(p.about) + ": " + g_said
                                               : std::string("Crash search: there is a result. SETTINGS > About > Which mod crashes the game?"));
    }
    rebuildPage();
}
void tick() {
    if (!on() || g_luaReload) return;
    if (g_ending) return tickEnd();
    const ULONGLONG now = GetTickCount64();
    if (g_s.run == vhcrash::Search::LOADED && now >= g_watch.minuteAt) g_s.run = vhcrash::Search::MINUTE, write();
    static ULONGLONG next = 0;
    if (now < next) return;
    next = now + 2000;
    if (g_s.plan().what != vhcrash::Plan::TRY) return;
    // A part that the player, or another part, has switched on in the middle of a step: it goes off again, or the answer would say nothing.
    bool bad = false;
    for (const PartRow& p : lifeParts()) bad = bad || (p.on && g_lua.heldBack().count(std::string(kLife) + "/" + p.id));
    if (!bad) return;
    logLine("VINCO: crash search: a part that has to stay off was switched on, the step begins again");
    if (!std::exchange(g_byYou, true)) notify("The search keeps this part off for now. It comes back when the search is over");
    g_luaReload = true;
}

// ---- the page ---------------------------------------------------------------------------------------------------------------------------
void namesInto(std::vector<MenuRow>& rows, const std::vector<std::string>& names) {
    for (size_t i = 0; i < names.size() && i < 60; ++i) rows.push_back(captioned(names[i]));
}
void rebuildPage() {
    std::vector<MenuRow> rows;
    const vhcrash::Plan p = g_s.plan();
    using W = vhcrash::Plan::What;
    if (g_ending) rows.push_back(headline("Your mods come back"));
    else if (!on()) {
        rows.push_back(headline("Which mod crashes the game?"));
        rows.push_back(luaNote("The search switches half of our mods off, you play, and say whether it crashed. Then half of the rest, until one is left, or two that only crash together."));
        rows.push_back(luaNote("Your own choice of mods is kept and comes back exactly: at the end, when you stop, and after a crash. Settings are never touched."));
        rows.push_back(confirmed(buttonFor("Start the search", [] { start(false); }), "Start the search? All mods are loaded again, half of them stay off for now.").explain(
            "In testing. It looks through our own mods that are switched on, and the parts of Better Life. With 25 of them it takes about 6 steps. Whoever the last crash report names comes first."));
    } else if (p.what == W::TRY) {
        MenuRow step = captioned("Step");
        step.read.live = std::make_shared<std::string>(std::to_string(p.step) + " of about " + std::to_string(p.about));
        rows.push_back(headline("The search is on"));
        rows.push_back(std::move(step));
        if (!g_said.empty()) rows.push_back(luaNote(g_said));
        if (p.doubted) rows.push_back(luaNote("One answer does not fit any more: it was fine once, but crashed later with fewer mods. The crash counts."));
        rows.push_back(luaNote("Play now as long as the crash usually takes. You can also restart the game. Then say how it was:"));
        rows.push_back(buttonFor("It crashed", [] { answer(true); }).explain("The culprit is among the mods that run now. After a crash report, or an end within the first minute, the menu says this by itself at the next start."));
        rows.push_back(buttonFor("It was fine", [] { answer(false); }).explain("The culprit is among those that are off now. Only say this when you have played long enough: a crash that just has not come yet leads the search astray."));
        rows.push_back(buttonFor("One step back", [] { back(); }).explain("Takes the last answer back and tries that step again."));
    } else {
        rows.push_back(headline(p.what == W::CULPRIT ? "Found" : p.what == W::PAIR ? "Found: two that only crash together" : "The search is over"));
        for (const size_t i : p.guilty) {
            rows.push_back(captioned(g_s.units[i].name));
            const std::vector<std::string> keys = g_s.units[i].keys;
            rows.push_back(buttonFor(p.what == W::CULPRIT ? "Leave it off, bring the others back" : i == p.guilty[0] ? "Leave the first one off, bring the others back" : "Leave the second one off, bring the others back",
                                     [keys] { finish(keys); }).explain("Only its switch goes off. Its settings and what you reached in it are kept, and you can switch it on again in MODS > Library."));
        }
        if (p.what == W::NOT_OURS) rows.push_back(luaNote("It also crashes with all of our mods off. So it is none of them: look at the mods of others below, at the layer, or at the game itself."));
        if (p.what == W::NOTHING) rows.push_back(luaNote("With all of them on it did not crash. Maybe it needs more time, or something you did not do this time."));
        if (p.what == W::UNCLEAR) rows.push_back(luaNote("The answers do not lead to one mod or two. Maybe it takes three together, or a crash did not come in time once. Go one step back, or start again and play longer each time."));
        rows.push_back(buttonFor("One step back", [] { back(); }).explain("Takes the last answer back and tries that step again."));
    }
    if (on() && !g_ending) {
        rows.push_back(confirmed(buttonFor(p.what == W::TRY ? "Stop, and bring all my mods back" : "Bring all my mods back", [] { finish({}); }), "End the search? Your mods are as before then.").explain(
            "Every mod and every part is switched as it was before the first step."));
        if (p.what == W::TRY) {
            std::vector<std::string> suspects, off;
            for (const size_t i : p.suspects) suspects.push_back(g_s.units[i].name);
            for (size_t i = 0; i < g_s.units.size(); ++i) if (!p.on[i]) off.push_back(g_s.units[i].name);
            rows.push_back(headline("Still suspected"));
            namesInto(rows, suspects);
            rows.push_back(headline("Off for this step"));
            if (off.empty()) rows.push_back(captioned("Nobody: this time all of them run"));
            namesInto(rows, off);
        }
    }
    if (!g_ending) {
        std::vector<std::string> others;
        for (const auto& m : g_lua.mods()) if (m->on && m->outside) others.push_back(m->name);
        for (const vhforeign::Row& r : vhforeign::list()) if (r.on) others.push_back(r.name);
        if (!others.empty()) {
            rows.push_back(headline("Mods of others that run"));
            rows.push_back(luaNote("The search does not touch these. When it is none of ours, switch them off one by one in MODS > Library."));
            namesInto(rows, others);
        }
    }
    replacePageItems(CRASH_FIND_P, std::move(rows));
    g_book.sheets[CRASH_FIND_P].heading = "Which mod crashes the game?";
}
}  // namespace vhfind
namespace vhmodlib {
bool searchHolds(const std::string& folder, const std::string& part) {
    if (g_lua.heldBack().empty()) return false;
    for (const vhcrash::Unit& u : vhfind::g_s.units)
        if (u.host >= 0 && u.name == part && u.keys[0].rfind(folder + "/", 0) == 0) return g_lua.heldBack().count(u.keys[0]) > 0;
    return false;
}
}  // namespace vhmodlib
