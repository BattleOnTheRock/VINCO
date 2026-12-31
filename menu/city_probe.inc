// Release test, part "documents and city" (2026-12-22): the papers on the phone and the City services of Better Life once in the game,
// without taking the phone out: the test asks the apps for their pages and uses their buttons itself. Every paper is written to the
// log, one stop by rail from Downtown Metro Station and one ambulance are measured: place, ground, clock, health and money.
// It costs up to $13 for the ride and $220 (or a bill) for the ambulance, and the clock goes on: off at first.
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
struct CityRun {
    bool set = false, at = false, rode = false, called = false;
    int health = 0, minute = 0;
    int64_t cash = 0;
    Vector3 from{};
    ULONGLONG sat = 0, tried = 0, hint = 0, stood = 0;  // on a real bus since, tried to get on, the hint to get on was used, the bus stands there since
    bool bus = false;
} g_city;
const char* const kCityApp = "better-life:city-services.city";
const char* const kDocsApp = "better-life:phone.docs";
constexpr float kDowntown[2] = {-626.f, 353.3f}, kArts[2] = {-557.2f, 768.6f};  // two stations of GTA VI Landmarks Data (see NOTICE.md)

bool phonePage(const char* key, const std::string& path, vhphone::Page* out) {
    for (const auto& a : vhphoneui::g_phone.apps()) if (a.key == key) return *out = {}, a.fill(path, *out);
    return false;
}
// Uses the item of that page whose text has TEXT in it -> "" or why not.
std::string phoneUse(const char* key, const std::string& path, const char* text) {
    vhphone::Page p;
    if (!phonePage(key, path, &p)) return "no page";
    for (const auto& i : p.items)
        if (i.text.find(text) != std::string::npos) {
            if (!i.why.empty()) return i.why;
            for (const auto& a : vhphoneui::g_phone.apps()) if (a.key == key && i.act >= 0) return a.press(i.act, 0), "";
            return "it does nothing";
        }
    return "not on the page";
}
int minuteNow() { return CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES(); }
int64_t cashNow() { return vinco::ledger::cash(); }
void cityEnd() {
    if (!g_city.set) return;
    if (const Ped p = me(); p.valid() && !ENTITY::IS_ENTITY_DEAD(p) && ENTITY::GET_ENTITY_HEALTH(p) < g_city.health) ENTITY::SET_ENTITY_HEALTH(p, g_city.health, Entity{}, FALSE, FALSE);
    g_city = CityRun{};
    partsOff();
}
ULONGLONG cityWait(ULONGLONG ms) { return ms * static_cast<ULONGLONG>(std::max(1, rehearsal())); }  // the mods run in real time in the rehearsal as well
void addCity() {
    // ---- the papers
    once("documents: the list", [] {
        setMenuOpen(false);
        g_city = CityRun{};
        g_city.set = true, g_city.health = ENTITY::GET_ENTITY_HEALTH(me());
        const std::string why = partsOn({"Phone apps", "Map markers", "Economy & money balancer", "Home and sleep", "Injuries", "Police Supremacy", "City services"});
        if (!why.empty()) line("documents and city: " + why);
    });
    wait(cityWait(3000), "documents: the parts start");
    once("documents: the list, asked for", [] {
        vhphone::Page p;
        phonePage(kDocsApp, "", &p);  // the first look asks the parts, the answers come a moment later
    });
    wait(cityWait(3000), "documents: the parts answer");
    once("documents: each one", [] {
        vhphone::Page list;
        if (!phonePage(kDocsApp, "", &list)) return result(SKIP, "Documents", "switch on Better Life with Phone apps, Economy, Home, Injuries and Police Supremacy");
        int papers = 0, bad = 0;
        std::string groups;
        for (const auto& i : list.items) {
            if (i.kind == vhphone::Item::SECTION) groups += (groups.empty() ? "" : ", ") + i.text;
            if (i.open.empty()) continue;
            ++papers;
            vhphone::Page p;
            const bool good = phonePage(kDocsApp, i.open, &p) && p.items.size() > 1;
            bad += !good;
            std::string card;
            for (const auto& x : p.items) for (const auto& f : x.fields) card += "; " + f.first + " " + f.second;
            line("documents: " + i.text + " (" + i.sub + "), " + std::to_string(p.items.size()) + " items" + card);
        }
        result(papers && !bad ? PASS : papers ? FAIL : SKIP, "Documents: every paper opens", fmt("%d papers, %d without content; groups: %s", papers, bad, groups.c_str()));
    });
    // ---- one stop by rail
    add("city: to Downtown Metro Station", 16000, [](ULONGLONG t) {
        vhphone::Page p;
        if (t == 0) {
            if (!phonePage(kCityApp, "", &p)) { result(SKIP, "City services", "switch on Better Life with City services and Map markers"); return true; }
            g_city.at = true;
            beginTeleport(vec(kDowntown[0], kDowntown[1], 0.f), "Downtown Metro Station");
            std::string why;  // an empty wallet buys no ticket (2026-12-22, 17:09): ten dollars for the ride
            if (!rehearsal() && cashNow() < 3) line(g_luaGame.cashAdd(10, &why) ? "city: $10 for the ticket" : "city: no money for the ticket: " + why);
        }
        return t > 0 && g_tp.phase == 0;
    });
    const auto there = [] { return g_city.at; };
    once("city: the stations", [] { vhphone::Page p; if (g_city.at) phonePage(kCityApp, "rail", &p); });
    wait(cityWait(3000), "city: the stations");
    once("city: get on", [] {
        if (!g_city.at) return;
        vhphone::Page p;
        phonePage(kCityApp, "rail", &p);
        for (size_t i = 0; i < p.items.size() && i < 8; ++i) line("city: rail: " + p.items[i].text + " | " + p.items[i].sub + " | " + p.items[i].right);
        g_city.from = ENTITY::GET_ENTITY_COORDS(me(), FALSE), g_city.minute = minuteNow(), g_city.cash = cashNow();
        const std::string why = phoneUse(kCityApp, "rail", "Arts Center");
        if (rehearsal() && why.empty()) return result(SKIP, "City: a ride", "a ticket costs money and the rehearsal has no wallet: only in the game");
        g_city.rode = why.empty() && g_city.cash >= 3;
        if (why.empty() && !g_city.rode) result(SKIP, "City: a ride", fmt("the wallet has $%lld, a ticket costs up to $3", g_city.cash));
        if (!why.empty()) result(why == "not on the page" ? FAIL : SKIP, "City: a ride", why);
    });
    // Since 2026-12-24 a real bus comes for you: the test gets on when it stands there. Without one the picture goes dark and you are there.
    add("city: on the way", cityWait(335000), [](ULONGLONG ms) {
        const ULONGLONG t = ms / cityWait(1);
        if (!g_city.rode) return true;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const float off = std::hypot(at.x - kArts[0], at.y - kArts[1]);
        const int moved = (minuteNow() - g_city.minute + 1440) % 1440;
        const bool aboard = myVehicle().valid();
        if (aboard && !g_city.sat) g_city.sat = std::max<ULONGLONG>(t, 1), line(fmt("city: on the bus after %.0f s", static_cast<double>(t) / 1000.0));
        if (!aboard && !g_city.sat && t > g_city.tried + 1000) {
            g_city.tried = t;
            // As a player does it: with the mod's own hint. Only 20 s after that has brought nothing you are put onto a seat. The bus is looked for among what
            // Better Life has made: on 2026-12-28 it stood 12 m away for a minute, and the list of the cars nearby did not lead to it.
            for (const vhnote::Prompt& p : vhpanels::g_notes.prompts())
                if (!g_city.hint && p.near_ && p.use && p.text == "Get on the bus") {
                    g_city.hint = t, line(fmt("city: the hint \"Get on the bus\" is used, %.1f m", p.dist));
                    const auto use = p.use;
                    use();
                    break;
                }
            if (const size_t i = modNumber(kLifeFolder); i != SIZE_MAX)
                for (const Entity& e : g_lua.mods()[i]->spawned) {
                    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) continue;
                    const std::string model = vehicleModelName(ENTITY::GET_ENTITY_MODEL(e));
                    if (model != "bus2" && model != "airbus" && model != "rentalbus" && model != "coach") continue;
                    const float away = distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at);
                    if (away > 25.f || ENTITY::GET_ENTITY_SPEED(e) > 0.3f) break;
                    if (!std::exchange(g_city.bus, true)) g_city.stood = t, line(fmt("city: the bus stands %.1f m away", away));
                    if (t > std::max(g_city.hint, g_city.stood) + 20000) line("city: put onto a seat of the bus by the test"), PED::SET_PED_INTO_VEHICLE(me(), e, 1);
                    break;
                }
        }
        if (t < 6000 || (t < 333000 && (off > 150.f || aboard || (!g_city.sat && moved < 3)))) return false;
        g_z0 = at.z;  // a reward of another part on the way (a car thief, $105) is no fault: only more than the ticket is
        const int64_t paid = g_city.cash - cashNow();
        // The short way moves the clock by a few minutes. A real ride takes as long as it takes: about a minute of the clock every two seconds
        // (2026-12-28: 303 s, 146 minutes, and the test called it a fault).
        const int most = 25 + (g_city.sat ? static_cast<int>(t / 2000) : 0);
        result(off <= 150.f && !aboard && moved <= most && paid <= 3 ? PASS : FAIL, "City: a ride from Downtown to the Arts Center",
               fmt("%s, arrived %.0f m from the station at %.1f %.1f %.1f after %.1f s, the clock went on %d minutes, paid $%lld",
                   g_city.sat ? fmt("on a real bus after %.0f s", static_cast<double>(g_city.sat) / 1000.0).c_str() : g_city.bus ? "a bus came, but you did not get on" : "no bus came, the short way", off, at.x, at.y, at.z,
                   static_cast<double>(t) / 1000.0, moved, static_cast<long long>(paid)));
        return true;
    });
    shot("city-arrived", there);
    add("city: does the ground carry you?", 5000, [](ULONGLONG t) {
        if (!g_city.rode) return true;
        if (t < 3000) return false;
        const Ped p = me();
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const bool air = ENTITY::IS_ENTITY_IN_AIR(p) != FALSE, wet = ENTITY::IS_ENTITY_IN_WATER(p) != FALSE;
        float top = 0.f;
        const bool ground = groundZ(at, &top);
        result(!air && !wet && std::fabs(at.z - g_z0) < 1.6f ? PASS : FAIL, "City: the ground at the station",
               fmt("%.1f m in 3 s%s%s, topmost ground %s", at.z - g_z0, air ? ", falling" : "", wet ? ", in the water" : "", ground ? fmt("%.1f", top).c_str() : "not found"));
        return true;
    });
    // ---- the ambulance
    once("city: hurt, and an ambulance", [] {
        if (!g_city.at) return;
        const Ped p = me();
        ENTITY::SET_ENTITY_HEALTH(p, static_cast<int>(static_cast<float>(ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE)) * 0.4f), Entity{}, FALSE, FALSE);
        g_city.cash = cashNow();
        const std::string why = phoneUse(kCityApp, "emergency", "Call an ambulance");
        g_city.called = why.empty();
        line(fmt("city: health %d of %d", ENTITY::GET_ENTITY_HEALTH(p), ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE)));
        if (!why.empty()) result(SKIP, "City: an ambulance", why);
    });
    wait(cityWait(4000), "city: it is on its way");
    shot("city-ambulance-line", [] { return g_city.called; });
    add("city: the paramedics", cityWait(250000), [](ULONGLONG ms) {
        const ULONGLONG t = ms / cityWait(1);
        if (!g_city.called) return true;
        const Ped p = me();
        const int now = ENTITY::GET_ENTITY_HEALTH(p), max = std::max(1, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE));
        // The game heals you slowly by itself: in four minutes that alone reaches 55 %, and until 2026-12-26 it counted as the ambulance's
        // help. A jump of more than a twentieth from one tick to the next is somebody's help (the rule of rescue_probe.inc).
        static int last = 0;
        static bool jump = false;
        if (ms == 0) last = now, jump = false;
        jump = jump || now - last > max / 20, last = now;
        const bool better = now >= max * 55 / 100;
        if (!better && t < 248000) return false;  // a real ambulance needs its time
        result(!better ? FAIL : jump ? PASS : LOOK, "City: an ambulance helps",
               fmt("health %d of %d after %.0f s", now, max, static_cast<double>(t) / 1000.0) + (better && !jump ? ": it rose slowly, as the game's own healing does; the picture says whether paramedics came" : ""));
        return true;
    });
    wait(cityWait(3500), "city: it leaves");
    once("city: the bill", [] {
        if (!g_city.called) return;
        const int64_t paid = g_city.cash - cashNow();
        line(fmt("city: $%lld out of the wallet; the bill, if Economy is on:", static_cast<long long>(paid)));
        vhphone::Page p;
        if (phonePage("better-life:economy.bank", "bills", &p)) for (const auto& i : p.items) line("city: bills: " + i.text + " | " + i.sub + " | " + i.right);
        result(LOOK, "City: light again, and a receipt", "a picture is taken");
    });
    shot("city-after-the-ambulance", [] { return g_city.called; });
    once("city: done", cityEnd);
}
