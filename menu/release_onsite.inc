// Release test, the studios at a place of the game (2026-12-27). Only when asked for by name.
//   ourwardrobe     in a clothes shop: does the hint come, does our wardrobe open there with the live picture, does a tried piece go on, does
//                   BACK TO WHAT I WORE bring everything back, does the game have camera and keys again. Nothing is kept.
//   ourworkshop     in a car of the test at a repair shop: the same, with one part fitted and NOT paid: does the car get its parts back.
//   ourbill         the same with paying: is the sum gone once, does the part stay, and is the money there again. It pays with your money and
//                   pays it back at the end, so it is asked by itself.
//   theirwindows    only looks on: you open the game's own wardrobe, or its workshop, and close it. Which parts of the screen come and go,
//                   where you stand and which way out you took is what "Instead of the game's" needs (menu/studio_place.inc, kTheirs).
// Included by release_test.inc after release_rows.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kOurWardrobe = "Look" VH_IN "Wardrobe at clothes shops";
const char* const kOurKey = "Look" VH_IN "Key for our wardrobe and workshop";
const char* const kOurWorkshop = "Workshop" VH_IN "Workshop at repair shops";
struct OnsiteTest {
    bool on = false, offered = false, opened = false, live = false, fitted = false, same = false, paid = false, back = false, freed = false;
    std::vector<uint32_t> before;
    std::vector<uint32_t> worn;
    std::string part;
    int64_t cash = -1, account = -1, sum = 0, price = 0;
    int purse = 0;
    std::set<std::string> parts, seen;
    int changes = 0;
    Vector3 from{};  // where you stood when the test began
} g_onsiteTest;
void onsiteEnd() {  // however the run ends
    OnsiteTest& o = g_onsiteTest;
    if (!o.on) return;
    if (vstudio::atPlace()) vstudio::close();
    setMenuOpen(false);
    for (const char* const row : {kOurWardrobe, kOurKey, kOurWorkshop}) putBack(row);
    if (o.sum && !o.back) {  // stopped between paying and paying back
        std::string why;
        o.back = vstudio::bookBack(o.sum, o.purse, &why);
        line("ourbill: " + onsite::dollars(o.sum) + (o.back ? " paid back" : " NOT paid back: " + why));
    }
    o.on = false;
}
void onsiteBegin(const char* word) {
    once(std::string(word) + ": begin", [] {
        g_onsiteTest = {};
        g_onsiteTest.on = true;
        g_onsiteTest.from = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const bool rows = press(kOurWardrobe, onsite::INSTEAD) && press(kOurWorkshop, onsite::INSTEAD) && press(kOurKey, 1);
        const bool locked = vhonsite::g_wardrobe == onsite::BESIDE && vhonsite::g_workshop == onsite::BESIDE;  // not proven: beside the game's
        result(!rows ? FAIL : locked && vhonsite::g_key == 1 ? PASS : LOOK, "Our wardrobe and workshop: the rows", !rows ? "a row was not found" : locked ? "Instead of the game's is locked, the key is K" : "Instead of the game's is open on this version");
        setMenuOpen(false);
    });
}
void onsiteOffer(int place, const char* name) {
    add(std::string(name) + ": the hint", 20000, [place, name](ULONGLONG t) {
        if (vhonsite::g_offered == place && !g_onsiteTest.offered) g_onsiteTest.offered = true;
        if (!g_onsiteTest.offered && t < 12000) return false;
        const char* const why = onsite::whyNot(place, vhonsite::worldNow(false), false);
        result(g_onsiteTest.offered ? PASS : FAIL, std::string(name) + ": the hint comes", g_onsiteTest.offered ? std::string("it stands there") : *why ? std::string(why) : fmt("no known shop close enough, interior %d", INTERIOR::GET_INTERIOR_FROM_ENTITY(me())));
        return true;
    });
    wait(700);
    shot(std::string(name) + "-hint", [] { return g_onsiteTest.offered; });
    add(std::string(name) + ": opens", 9000, [place, name](ULONGLONG t) {
        if (t == 0) g_onsiteTest.opened = vhonsite::open(place);
        const bool cam = place == onsite::WARDROBE ? wstudio::g_camOn : vstudio::g_camOn;
        if (g_onsiteTest.opened && !cam && t < 6000) return false;
        g_onsiteTest.live = cam;
        result(g_onsiteTest.opened ? PASS : FAIL, std::string(name) + ": opens at the place", cam ? "with the live picture" : "without the live picture");
        return true;
    });
    wait(2500);
    once(std::string(name) + ": still open", [name] {
        if (!g_onsiteTest.opened || vstudio::atPlace()) return;
        g_onsiteTest.opened = false;
        result(FAIL, std::string(name) + ": still open", "it has closed by itself, the log says why");
    });
    shot(std::string(name) + "-open", [] { return g_onsiteTest.opened; });
}
void onsiteFreed(const char* name) {
    add(std::string(name) + ": the game has its keys again", 7000, [name](ULONGLONG t) {
        if (t < 1500) return false;
        const bool studio = vstudio::atPlace() || g_open || wstudio::g_camOn || vstudio::g_camOn;
        if (studio && t < 5000) return false;
        g_onsiteTest.freed = !studio;
        result(studio ? FAIL : PASS, std::string(name) + ": gone, with camera and menu", studio ? "something of ours still stands" : "closed, the camera is the game's");
        return true;
    });
}
std::vector<uint32_t> wornNow() {
    std::vector<uint32_t> out;
    for (const vinco::dresser::Piece& x : wstudio::g_parts) out.push_back(x.goods);
    std::sort(out.begin(), out.end());
    return out;
}
void onsiteSays(int number, bool good, const std::string& text) {
    line(fmt("measure: M%d %s ", g_round.now ? g_round.now : number, good ? "yes" : "no") + text);
    g_menuHow = "answered";
}
void addOurWardrobe() {
    if (rehearsal()) return once("ourwardrobe", [] { result(SKIP, "Our wardrobe", "only in the game"), g_menuHow = "skipped"; });
    onsiteBegin("ourwardrobe");
    onsiteOffer(onsite::WARDROBE, "our wardrobe");
    add("our wardrobe: what is yours", 15000, [](ULONGLONG t) {
        if (!g_onsiteTest.opened) return true;
        if ((!wstudio::g_ownAsk.empty() || !wstudio::g_entryKnown) && t < 12000) return false;
        g_onsiteTest.worn = wornNow();
        const auto own = std::count_if(wstudio::g_owned.begin(), wstudio::g_owned.end(), [](const auto& x) { return x.second; });
        result(LOOK, "Our wardrobe: what is yours", fmt("%d of %d pieces, asked for %.1f s; you wear %d, %d shown in this place", static_cast<int>(own), static_cast<int>(wstudio::g_owned.size()), t / 1000.0,
                                                        static_cast<int>(g_onsiteTest.worn.size()), static_cast<int>(wstudio::g_items.size())));
        wstudio::setMine(false);
        return true;
    });
    wait(900);
    shot("our-wardrobe-all", [] { return g_onsiteTest.opened; });
    add("our wardrobe: a piece goes on", 14000, [](ULONGLONG t) {
        if (!g_onsiteTest.opened) return true;
        if (t == 0) for (size_t i = 0; i < wstudio::g_items.size(); ++i) {
            const auto& c = g_clothes[static_cast<size_t>(wstudio::g_items[i])];
            if (wstudio::isOn(c.hash)) continue;
            wstudio::g_sel = static_cast<int>(i), g_onsiteTest.part = c.base, wstudio::tryOn(static_cast<int>(i));
            break;
        }
        if ((wstudio::g_pending.kind || t < 2500) && t < 11000) return false;
        g_onsiteTest.fitted = wornNow() != g_onsiteTest.worn;
        result(g_onsiteTest.fitted ? PASS : FAIL, "Our wardrobe: a piece goes on", g_onsiteTest.part + ": " + wstudio::g_status);
        return true;
    });
    shot("our-wardrobe-tried", [] { return g_onsiteTest.fitted; });
    add("our wardrobe: back to what you wore", 16000, [](ULONGLONG t) {
        if (!g_onsiteTest.opened) return true;
        if (t == 0) wstudio::goBack();
        if ((wstudio::g_pending.kind || t < 3000) && t < 13000) return false;
        g_onsiteTest.same = wornNow() == g_onsiteTest.worn;
        result(g_onsiteTest.same ? PASS : FAIL, "Our wardrobe: back to what you wore", fmt("%d pieces before, %d now: ", static_cast<int>(g_onsiteTest.worn.size()), static_cast<int>(wornNow().size())) + wstudio::g_status);
        return true;
    });
    shot("our-wardrobe-back", [] { return g_onsiteTest.opened; });
    once("our wardrobe: leave", [] { vstudio::close(); });
    onsiteFreed("our wardrobe");
    once("ourwardrobe: end", [] {
        const OnsiteTest o = g_onsiteTest;
        onsiteEnd();
        onsiteSays(660, o.offered && o.opened && o.live && o.fitted && o.same && o.freed, fmt("hint %d, open %d, live picture %d, a piece on %d, back as before %d, closed cleanly %d", o.offered, o.opened, o.live, o.fitted, o.same, o.freed));
    });
}
void addWorkshopVisit(bool pays) {
    if (rehearsal()) return once("ourworkshop", [] { result(SKIP, "Our workshop", "only in the game"), g_menuHow = "skipped"; });
    onsiteBegin(pays ? "ourbill" : "ourworkshop");
    takeCar("our workshop: a car of the test", true);
    // On 2026-12-27 it fell for nine seconds and drove off at 138 mph: the workshop closed, as it should, and the test went on as if it were open.
    add("our workshop: the car stands", 25000, [](ULONGLONG t) {
        static ULONGLONG since = 0, moved = 0;
        static int tries = 0;
        if (t == 0) since = moved = 0, tries = 0;
        if (!g_car.valid()) return true;
        // On 2026-12-27 it stood on its tail between the canopy and a sign for the whole time: every 2.5 s it gets another place around you.
        if (!since && t - moved > 2500 && tries < 8) {
            const float turn = static_cast<float>(tries++) * 0.785f;
            Vector3 at = g_onsiteTest.from;
            at.x += 5.f * std::cos(turn), at.y += 5.f * std::sin(turn), at.z += 0.6f;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_car, at, FALSE, FALSE, FALSE, 0.f);
            ENTITY::SET_ENTITY_HEADING(g_car, turn);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
            moved = t;
            line(fmt("our workshop: the car did not stand, place %d of 8", tries));
        }
        if (!VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(g_car) || ENTITY::GET_ENTITY_SPEED(g_car) > 0.3f) since = 0;
        else if (!since) since = t + 1;
        if (since && t - since >= 1500) return true;
        return t > 22000 ? (line("our workshop: the car does not come to a stand"), true) : false;
    });
    onsiteOffer(onsite::WORKSHOP, "our workshop");
    add("our workshop: a part goes on", 60000, [](ULONGLONG t) {
        static int next = 0, tried = 0;
        OnsiteTest& o = g_onsiteTest;
        if (!o.opened) return true;
        if (t == 0) {
            next = tried = 0;
            wsPartsOf(g_car, &o.before);
            vstudio::setGroup(2);  // body parts: easy to see on the picture
        }
        // The game is asked once for the place of each of its parts: until then the lists are empty (2026-12-27: given up after 1.5 s).
        static ULONGLONG sorted = 0;
        if (t == 0) sorted = 0;
        if (!sorted && !g_wsParts.empty() && g_wsSorted >= g_wsParts.size() && !g_wsCategories.empty()) sorted = t + 1, vstudio::setGroup(2);
        if (!sorted && t < 45000) return false;
        if (t < 1500 || t < sorted + 900 || vstudio::g_try.active || vstudio::g_check.active) return false;
        if (!vstudio::g_visit.empty()) {
            o.fitted = true, o.part = vstudio::g_visit.back().name, o.price = vstudio::billSum();
            result(PASS, "Our workshop: a part goes on", o.part + ", on the bill " + onsite::dollars(o.price));
            return true;
        }
        if (tried >= 6 || static_cast<size_t>(next) >= vstudio::g_names.size() || t > 50000) return result(FAIL, "Our workshop: a part goes on", fmt("none of %d stayed on: ", tried) + vstudio::g_status), true;
        while (static_cast<size_t>(next) < vstudio::g_names.size() && vstudio::isFitted(vstudio::g_names[static_cast<size_t>(next)])) ++next;
        if (static_cast<size_t>(next) < vstudio::g_names.size()) ++tried, vstudio::fitName(next++);
        return false;
    });
    wait(900);
    shot("our-workshop-bill", [] { return g_onsiteTest.fitted; });
    if (pays) add("our workshop: paying", 14000, [](ULONGLONG t) {
        OnsiteTest& o = g_onsiteTest;
        if (!o.fitted) return true;
        if (t == 0) {
            o.cash = vinco::ledger::cash(), o.account = vinco::ledger::account(), o.purse = onsite::purseFor(o.price, o.cash, o.account);
            if (!o.purse) return result(SKIP, "Our workshop: paying", "not enough money for " + onsite::dollars(o.price)), true;
            vstudio::pay();
            o.paid = vstudio::g_visit.empty();
            if (o.paid) o.sum = o.price;
        }
        if (t < 4000) return false;  // the look after 1.5 s is over then
        const int64_t gone = o.purse == onsite::WALLET ? o.cash - vinco::ledger::cash() : o.account - vinco::ledger::account();
        std::vector<uint32_t> now;
        wsPartsOf(g_car, &now);
        const bool stays = now != o.before;
        if (o.paid && !stays && !gone) o.back = true;  // it came off, and the studio has paid it back by itself
        result(o.paid && (stays ? gone == o.sum : gone == 0) ? PASS : FAIL, "Our workshop: paying", vstudio::g_status + fmt("; gone: $%lld, the part is on the car: %d", static_cast<long long>(gone), stays));
        return true;
    });
    if (pays) shot("our-workshop-paid", [] { return g_onsiteTest.paid; });
    once("our workshop: leave", [] { vstudio::close(); });
    onsiteFreed("our workshop");
    add("our workshop: the car afterwards", 12000, [pays](ULONGLONG t) {
        OnsiteTest& o = g_onsiteTest;
        if (!o.opened) return true;
        if (t < 1500 || (vstudio::undoRuns() && t < 10000)) return false;
        std::vector<uint32_t> now;
        const bool readable = wsPartsOf(g_car, &now);
        o.same = readable && now == o.before;
        const bool kept = pays && o.paid && !o.back;
        result(!readable ? SKIP : o.same != kept ? PASS : FAIL, kept ? "Our workshop: what is paid stays on the car" : "Our workshop: not paid, the car is as it was", fmt("%d parts before, %d now", static_cast<int>(o.before.size()), static_cast<int>(now.size())));
        return true;
    });
    shot("our-workshop-afterwards", [] { return g_onsiteTest.opened; });
    once("ourworkshop: end", [pays] {
        onsiteEnd();  // pays back what the test paid
        const OnsiteTest& o = g_onsiteTest;
        if (pays) onsiteSays(662, o.paid && o.back && o.freed, fmt("paid %d, %s; the money is back %d; closed cleanly %d", o.paid, onsite::dollars(o.sum).c_str(), o.back, o.freed));
        else onsiteSays(661, o.offered && o.opened && o.live && o.fitted && o.same && o.freed, fmt("hint %d, open %d, live picture %d, a part on %d, back as before %d, closed cleanly %d", o.offered, o.opened, o.live, o.fitted, o.same, o.freed));
    });
}
void addOurWorkshop() { addWorkshopVisit(false); }
void addOurBill() { addWorkshopVisit(true); }
void addTheirWindows() {
    if (rehearsal()) return once("theirwindows", [] { result(SKIP, "The game's own wardrobe and workshop", "only in the game"), g_menuHow = "skipped"; });
    onsiteBegin("theirwindows");
    once("theirwindows: ours stays away", [] { press(kOurWardrobe, onsite::OFF), press(kOurWorkshop, onsite::OFF); });
    add("theirwindows: you open it", 100000, [](ULONGLONG t) {
        OnsiteTest& o = g_onsiteTest;
        std::vector<std::string> names;
        if (t == 0) notify("Open the game's own wardrobe or workshop here, look at something, and close it. 90 seconds.");
        if (!vhscreens::partsNow(&names)) return t > 5000 ? (result(SKIP, "The game's own wardrobe and workshop", "the parts of the screen cannot be read"), true) : false;
        const std::set<std::string> now(names.begin(), names.end());
        if (t == 0 || o.parts.empty()) return o.parts = now, false;
        if (now != o.parts) {
            std::string text;
            for (const std::string& n : now) if (!o.parts.count(n)) text += " +" + n, o.seen.insert(n);
            for (const std::string& n : o.parts) if (!now.count(n)) text += " -" + n;
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
            std::string keys;
            for (const int k : {VK_ESCAPE, VK_BACK, VK_RETURN, static_cast<int>('E'), VK_RBUTTON, VK_LBUTTON}) if (keyDownRaw(k)) keys += fmt(" %02X", k);
            if (o.changes++ < 60) line(fmt("theirwindows: %.1f s at %.2f, %.2f, %.2f, in a vehicle %d, interior %d, a scene %d, keys", t / 1000.0, at.x, at.y, at.z, myVehicle().valid(), INTERIOR::GET_INTERIOR_FROM_ENTITY(me()), vhgs::sceneRuns()) + (keys.empty() ? " none" : keys) + ":" + text);
            o.parts = now;
        }
        return t > 90000;
    });
    once("theirwindows: end", [] {
        std::string seen;
        for (const std::string& n : g_onsiteTest.seen) seen += (seen.empty() ? "" : ", ") + n;
        const int changes = g_onsiteTest.changes;
        onsiteEnd();
        line(fmt("measure: M%d ", g_round.now ? g_round.now : 663) + (seen.empty() ? "open nothing came up" : "seen " + seen));
        result(LOOK, "The game's own wardrobe and workshop", seen.empty() ? "nothing came up" : fmt("%d changes: ", changes) + seen);
        g_menuHow = seen.empty() ? "skipped" : "answered";
    });
}
}  // namespace vhrt
#undef VH_IN
