// Release test, part "phone" (2026-12-22): the apps on the game's phone (menu/phone.inc) once in the game, with pictures. The test
// takes the phone out with the game's own key, writes down what the game says of it, opens our apps, goes through a page of the
// test's own (writing, a call, a question that waits, a message), looks at every page of every app of the mods (phone_look.inc), and puts the phone away again. It calls nobody and buys nothing.
// Part of the release test, which stays for good. Included by release_test.inc.
bool g_phoneParts = false;  // the parts of Better Life were switched on for this test
void phoneEnd() {
    if (std::exchange(g_phoneParts, false)) partsOff();
    if (!g_phoneRun.set) return;
    if (g_phoneRun.held) phoneSend(g_phoneRun.held, true);
    vhphoneui::shut("the test is over");
    vhphoneui::g_phone.remove("test:app");
    vhphoneui::g_on = g_phoneRun.on, vhphoneui::g_look = g_phoneRun.look;
    g_phoneRun = PhoneRun{};
}
// Holds a key of the game for a moment. Only while the game is the window in front.
void addPhoneKey(const char* say, std::function<int()> key) {
    add(std::string("phone: ") + say, 2500, [key](ULONGLONG t) {
        if (t == 0) {
            const int vk = key();
            if (!vk || !gameInFront()) return true;
            phoneSend(vk, false);
        }
        if (t < 140) return false;
        if (g_phoneRun.held) phoneSend(g_phoneRun.held, true);
        return true;
    });
}
void addPhonePress(int vk) {
    once("phone: a key", [vk] { if (g_phoneRun.out && !vhphoneui::onKey(vk, false)) line("phone: the key was NOT taken"); });
    wait(300, "phone: a key");
}
// Our key, whether the game's phone is still out or in the pocket again: since 2026-12-28 it goes back there with ours.
void addPhoneOurs(const char* say) {
    once(say, [] {
        if (!g_phoneRun.out || vhphoneui::g_phone.isOpen()) return;
        const int vk = vhphoneui::kKeys[static_cast<size_t>(std::clamp(vhphoneui::g_key, 0, static_cast<int>(vhphoneui::kKeys.size()) - 1))][0];
        if (vhphoneui::g_mode.load() == 1) vhphoneui::onKey(vk, false);
        else phoneSend(vk, false);
    });
    wait(120, say);
    once(say, [] { if (g_phoneRun.held) phoneSend(g_phoneRun.held, true); });
    add(say, 4000, [](ULONGLONG t) { return t > 3500 || (t > 700 && (!g_phoneRun.out || vhphoneui::g_phone.isOpen())); });
}
// The larger glass, writing, a call, a question that waits and what an app says, all on the page of the test's own (2026-12-26).
void addPhoneGlass() {
    using vhphoneui::g_phone;
    const auto open = [] { return g_phoneRun.out && g_phone.isOpen(); };
    once("phone: the larger one", [] {
        if (!g_phoneRun.out) return;
        const auto& g = vhphoneui::g_spot.glass;
        const bool inside = g.x >= 0 && g.y >= 0 && g.x + g.w <= vhnote::kW && g.y + g.h <= vhnote::kH;
        result(g.h > 800.f && inside ? PASS : FAIL, "Phone: the larger one", fmt("glass %.0f x %.0f at %.0f %.0f", g.w, g.h, g.x, g.y));
        g_phoneRun.high = g.h;   // "As before" is as high as the game's own phone stands there: lower or higher than this one
        vhphoneui::g_look = 1;
    });
    wait(700, "phone: as before");
    once("phone: as before", [] { if (g_phoneRun.out) result(g_phone.isOpen() && std::abs(vhphoneui::g_spot.glass.h - g_phoneRun.high) > 4.f ? PASS : FAIL, "Phone: Phone size changes it at once", fmt("glass %.0f x %.0f, %.0f high before", vhphoneui::g_spot.glass.w, vhphoneui::g_spot.glass.h, g_phoneRun.high)); });
    shot("phone-as-before", open);
    once("phone: larger again", [] { if (g_phoneRun.out) vhphoneui::g_look = 2; });  // each app by itself: this part looks at them one by one
    wait(500, "phone: larger again");
    once("phone: the page again", [] { if (g_phoneRun.out) g_phone.openApp("test:app"); });  // another size begins on the home screen
    wait(500, "phone: the page again");
    for (const int vk : {VK_DOWN, VK_DOWN, VK_DOWN, VK_RETURN}) addPhonePress(vk);  // past the step and the button to the field
    once("phone: writing", [] { if (g_phoneRun.out) result(g_phone.writing() ? PASS : FAIL, "Phone: Enter on a field: writing begins", g_phone.path()); });
    for (const int vk : {static_cast<int>('K'), static_cast<int>('B'), static_cast<int>('4')}) addPhonePress(vk);  // K is the key of the apps: here it is a letter
    shot("phone-writing", open);
    once("phone: written", [] { if (g_phoneRun.out) result(g_phone.isOpen() && g_phone.written().size() == 3 && g_phone.written()[2] == '4' ? PASS : FAIL, "Phone: letters are written, the key of the apps too", g_phone.written()); });
    addPhonePress(VK_RETURN);
    once("phone: the app has it", [] { if (g_phoneRun.out) result(g_phoneRun.wrote.size() == 3 && !g_phone.writing() ? PASS : FAIL, "Phone: what was written reaches the app", g_phoneRun.wrote); });
    once("phone: somebody rings on the glass", [] {
        if (!g_phoneRun.out) return;
        vhnote::Ask a;
        a.kind = vhnote::CALL, a.name = "Release test", a.text = "A call on the glass, with two answers.", a.seconds = 20.f;
        a.options.resize(2);
        a.options[0].id = "1", a.options[0].text = "The first answer", a.options[1].id = "2", a.options[1].text = "The second answer";
        a.answer = [](const std::string& id, const std::string&) { g_phoneRun.rang = id == "2" ? 2 : 1; };
        result(g_phone.ring(std::move(a), vhphone::I_CALL, true) ? PASS : FAIL, "Phone: a call is taken on the glass", g_phone.isOpen() ? "open" : "closed");
    });
    wait(900, "phone: somebody rings on the glass");
    shot("phone-call", open);
    for (const int vk : {VK_DOWN, VK_RETURN}) addPhonePress(vk);
    once("phone: the answer of the call", [] { if (g_phoneRun.out) result(g_phoneRun.rang == 2 && g_phone.isOpen() && !g_phone.call() ? PASS : FAIL, "Phone: the second answer, and the page is back", fmt("answer %d", g_phoneRun.rang)); });
    once("phone: a question that can wait", [] {
        if (!g_phoneRun.out || !g_phone.isOpen()) return;
        vhnote::Ask a;
        a.kind = vhnote::DECIDE, a.name = "Release test", a.text = "This question waited until the phone was away.", a.seconds = 3.f;
        a.answer = [](const std::string&, const std::string& why) { g_phoneRun.late = why == "timeout" ? 1 : 2; };
        const int id = vhphoneui::askedNow(a, Entity{});
        result(id && g_phone.isOpen() ? PASS : FAIL, "Phone: a question that can wait does not close the apps", fmt("%zu waiting", vhphoneui::g_held.size()));
    });
    wait(500, "phone: a question that can wait");
    once("phone: what an app says", [] {
        if (!g_phoneRun.out || !g_phone.isOpen()) return;
        vhnote::Note n;
        n.kind = vhnote::RECEIPT, n.title = "Release test", n.text = "This stands inside the phone.";
        result(vhphoneui::told("test", std::move(n)) && !g_phone.strips().empty() ? PASS : FAIL, "Phone: what an app says stands on the glass", fmt("%zu", g_phone.strips().size()));
    });
    wait(500, "phone: what an app says");
    shot("phone-strip", open);
    once("phone: ours goes, the question comes", [] { if (g_phoneRun.out) vhphoneui::shut("the test wants the question"); });
    add("phone: the question that waited", 9000, [](ULONGLONG t) {
        if (!g_phoneRun.out) return true;
        if (!g_phoneRun.late && t < 8500) return false;
        result(g_phoneRun.late == 1 && t > 2500 ? PASS : FAIL, "Phone: the question comes once the phone is away, with all its time", fmt("%s after %.1f s", g_phoneRun.late == 1 ? "it ran out" : g_phoneRun.late ? "it was closed" : "it did not come", static_cast<double>(t) / 1000.0));
        return true;
    });
    wait(700, "phone: the question goes");
    addPhoneOurs("phone: our key after the question");
}
// The look with tabs (2026-12-30), a part of its own: from the pocket to the home screen, Q and E, every app with a picture, and away again.
void addPhoneHouses() {
    if (rehearsal()) { once("phone houses", [] { result(SKIP, "Phone: fifteen apps", "only in the game"); }); return; }
    using vhphoneui::g_phone;
    static int seen = 0, empty = 0;
    static const auto key = [] { return vhphoneui::kKeys[static_cast<size_t>(std::clamp(vhphoneui::g_key, 0, static_cast<int>(vhphoneui::kKeys.size()) - 1))][0]; };
    once("phone houses: the parts of Better Life", [] {
        const std::string why = partsOn({"Phone apps", "Home and sleep", "Economy & money balancer", "Backroom", "Rides", "City services", "Licence and wallet", "Market apps"});
        g_phoneParts = true, seen = empty = 0;
        if (!why.empty()) line("phone houses: " + why);
        modToggle("Better Life", "Street life", false);
    });
    wait(3000, "phone houses: the apps of the mods come");
    once("phone houses: our key", [] {
        setMenuOpen(false);
        g_phoneRun = PhoneRun{};
        g_phoneRun.set = true, g_phoneRun.on = vhphoneui::g_on, g_phoneRun.look = vhphoneui::g_look, vhphoneui::g_on = true, vhphoneui::g_look = 0;
        g_phoneRun.before = vhphoneui::state(me());
        if (g_phoneRun.before < 0) phoneSend(key(), false);
        else vhphoneui::onKey(key(), false);
    });
    wait(120, "phone houses: our key");
    once("phone houses: our key", [] { if (g_phoneRun.held) phoneSend(g_phoneRun.held, true); });
    add("phone houses: the home screen", 7000, [](ULONGLONG t) {
        if (!g_phone.isOpen() && t < 6000) return false;
        if (g_phone.isOpen() && t < 1800) return false;
        g_phoneRun.out = g_phone.isOpen();
        std::string names;
        for (const auto& one : g_phone.tiles()) names += (names.empty() ? "" : ", ") + one.name + (one.badge ? fmt(" %d", one.badge) : std::string());
        result(g_phoneRun.out && g_phone.tiles().size() >= 8 ? PASS : FAIL, "Phone: the home screen with its apps", names);
        const auto a = vhphoneui::around();
        result(!a.date.empty() ? LOOK : FAIL, "Phone: date, weather and place are those of the game", a.date + " | " + a.weather + " | " + a.place);
        return true;
    });
    const auto open = [] { return g_phoneRun.out && g_phone.isOpen(); };
    shot("phone-houses-home", open);
    once("phone houses: Money", [open] { if (open()) g_phone.openHouse("money"); });
    wait(700, "phone houses: Money");  // a key in the first quarter of a second of a page is not meant for it
    once("phone houses: E and Q", [open] {
        if (!open()) return;
        vhphoneui::g_tabKeys = g_phone.tabs().size() > 1;
        const std::string first = g_phone.tab();
        const bool took = vhphoneui::g_tabKeys && vhphoneui::onKey(vhphoneui::kTabNext, false);  // without tabs the key would put the phone away
        result(took ? PASS : FAIL, "Phone: E is a key of the tabs", first);
    });
    wait(500, "phone houses: E and Q");
    once("phone houses: E and Q", [open] { if (open()) result(g_phone.tabs().size() > 1 && g_phone.tab() == g_phone.tabs()[1] ? PASS : FAIL, "Phone: E turns to the next tab, the phone stays", g_phone.tab()); });
    for (const auto& h : vhphone::houses()) {
        const std::string id = h.id;
        once("phone houses: " + id, [open, id] { if (open() && !g_phone.openHouse(id)) line("phone houses: " + id + " is not there"); });
        wait(1300, "phone houses: " + id);  // the pages ask the parts first
        once("phone houses: " + id, [open, id] {
            if (!open() || g_phone.house() != id) return;
            ++seen;
            std::string tabs;
            for (const auto& t : g_phone.tabs()) tabs += (tabs.empty() ? "" : ", ") + t;
            if (g_phone.page().items.empty()) ++empty;
            line(fmt("phone houses: %s: %zu items; ", id.c_str(), g_phone.page().items.size()) + tabs);
        });
        shot("phone-houses-" + id, [open, id] { return open() && g_phone.house() == id; });
    }
    once("phone houses: all", [] { if (g_phoneRun.out) result(seen >= 8 && !empty ? PASS : FAIL, "Phone: every app opens with a page", fmt("%d apps, %d without a page", seen, empty)); });
    once("phone houses: past notes", [open] { if (open()) result(g_phone.openApp("vinco:notes") && !g_phone.page().items.empty() ? PASS : FAIL, "Phone: past notes can be read again", fmt("%zu", vhphoneui::g_past.size())); });
    wait(400, "phone houses: past notes");
    shot("phone-houses-notes", open);
    once("phone houses: away", [] { if (g_phone.isOpen()) vhphoneui::onKey(VK_ESCAPE, false); });
    add("phone houses: away", 9000, [](ULONGLONG t) {
        const int s = vhphoneui::state(me());
        if (g_phoneRun.before < 0 && s >= 0 && t < 8500) return false;
        result(!g_phone.isOpen() && (g_phoneRun.before >= 0 || s < 0) ? PASS : FAIL, "Phone: away again", fmt("state %d after %llu ms", s, static_cast<unsigned long long>(t)));
        phoneEnd();
        return true;
    });
}
void addPhone() {
    if (rehearsal()) { once("phone", [] { result(SKIP, "Phone apps", "only in the game"); }); return; }
    using vhphoneui::g_phone;
    once("phone: the parts of Better Life", [] {
        const std::string why = partsOn({"Phone apps", "Home and sleep", "Economy & money balancer", "Backroom", "Rides", "City services"});
        g_phoneParts = true;
        if (!why.empty()) line("phone: " + why);
        modToggle("Better Life", "Street life", false);  // on 2026-12-22 a mugger shut five apps
    });
    wait(2500, "phone: the apps of the mods come");
    once("phone: ready", [] {
        PhoneRun& r = g_phoneRun;
        setMenuOpen(false);
        r = PhoneRun{};
        r.set = true, r.on = vhphoneui::g_on, r.look = vhphoneui::g_look, vhphoneui::g_on = true, vhphoneui::g_look = 2;
        vhphone::App mine;
        mine.key = "test:app", mine.name = "Release test", mine.icon = vhphone::I_GEAR, mine.colour = 0x5A5F9E;
        mine.fill = [](const std::string& path, vhphone::Page& p) {
            using vhphone::Item;
            const auto put = [&p](int kind, const char* text, const char* right, int act, const char* open) {
                Item i;
                i.kind = kind, i.text = text, i.right = right, i.act = act, i.open = open;
                p.items.push_back(i);
            };
            p.title = path.empty() ? "Release test" : "Second page";
            if (path.empty()) {
                put(Item::ROW, "Second page", "", -1, "two");
                put(Item::STEP, "Step", std::to_string(g_phoneRun.step).c_str(), 1, "");
                put(Item::BUTTON, "Confirm this", "", 2, "");
                p.items.back().confirm = "Release test: nothing is bought here.";
                put(Item::INPUT, "Write something", "", 3, "");
                p.items.back().typed = g_phoneRun.wrote;
            } else put(Item::TEXT, "The way back is Backspace.", "", -1, "");
            return true;
        };
        mine.press = [](int act, int dir) { if (act == 1) g_phoneRun.step += dir; else ++g_phoneRun.bought; };
        mine.type = [](int, const std::string& text) { g_phoneRun.wrote = text; };
        g_phone.add(mine);
        if (g_phoneKeys.empty()) readPhoneKeys();
        r.before = vhphoneui::state(me());
        line(fmt("phone: state native %s, state %d, phone task %d, %zu apps of the mods", nativeExists(0xA0567FFC02A30D36ull) ? "there" : "MISSING", r.before,
                 PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(me(), FALSE) ? 1 : 0, g_phone.apps().size() - 1));
    });
    // from the pocket (2026-12-26): one tap on our key, and the game's own phone is never seen
    once("phone: our key, the phone in the pocket", [] {
        PhoneRun& r = g_phoneRun;
        if (r.before < 0) phoneSend(vhphoneui::kKeys[static_cast<size_t>(std::clamp(vhphoneui::g_key, 0, static_cast<int>(vhphoneui::kKeys.size()) - 1))][0], false);
    });
    wait(120, "phone: our key, the phone in the pocket");
    once("phone: our key, the phone in the pocket", [] { if (g_phoneRun.held) phoneSend(g_phoneRun.held, true); });
    add("phone: from the pocket", 6000, [](ULONGLONG t) {
        if (g_phoneRun.before >= 0) return result(SKIP, "Phone: from the pocket", "it was out before the test"), true;
        if (!g_phone.isOpen() && t < 4500) return false;
        if (g_phone.isOpen() && GetTickCount64() - vhphoneui::g_way.opened < 1200) return false;  // the hand is up by then
        const auto& w = vhphoneui::g_way;
        result(g_phone.isOpen() ? PASS : FAIL, "Phone: from the pocket", g_phone.isOpen() ? fmt("ours was there %llu ms after the tap", static_cast<unsigned long long>(w.opened - w.asked)) : std::string("ours did not open"));
        if (g_phone.isOpen()) result(w.looks > 10 && w.glimpses == 0 ? PASS : FAIL, "Phone: from the pocket, the game's own is not seen", fmt("in sight in %d of %d looks, its object %lld ms after the tap", w.glimpses, w.looks, static_cast<long long>(w.found - w.asked)));
        return true;
    });
    shot("phone-from-the-pocket", [] { return g_phone.isOpen(); });
    once("phone: Esc", [] { if (g_phone.isOpen()) vhphoneui::onKey(VK_ESCAPE, false); });
    add("phone: back into the pocket", 8000, [](ULONGLONG t) {
        if (g_phoneRun.before >= 0 || !vhphoneui::g_way.opened) return true;
        const int s = vhphoneui::state(me());
        if ((s >= 0 || vhphoneui::g_fetch.hides() || vhphoneui::g_stow) && t < 7500) return false;
        const auto& w = vhphoneui::g_way;
        result(s < 0 && w.glimpses == 0 && w.after == 0 && w.stowed < 2900 ? PASS : FAIL, "Phone: back into the pocket", fmt("state %d after %llu ms, the game's own in sight in %d of %d looks and %d times on its way down, out of the hand %d ms after the game's word", s, static_cast<unsigned long long>(t), w.glimpses, w.looks, w.after, w.stowed));
        return true;
    });
    wait(900, "phone: the hands are free");
    addPhoneKey("the game's phone key", [] { return g_phoneRun.before >= 0 || g_phoneKeys.empty() ? 0 : g_phoneKeys.front(); });
    // once is not always enough: on 2026-12-22 18:12 it stayed in the pocket (the game was still walking, or not in front)
    for (int again = 0; again < 2; ++again) {
        add("phone: does it come", 3500, [](ULONGLONG t) { return vhphoneui::state(me()) >= 0 || t > 3000; });
        addPhoneKey("the game's phone key again", [] { return vhphoneui::state(me()) >= 0 || g_phoneKeys.empty() ? 0 : g_phoneKeys.front(); });
    }
    add("phone: TAKE YOUR PHONE OUT if it does not come by itself", 16000, [](ULONGLONG t) {
        PhoneRun& r = g_phoneRun;
        r.out = vhphoneui::state(me()) >= 0;
        if (!r.out && t < 15000) return false;
        if (!r.out) { result(SKIP, "Phone: out", "the phone did not come out; the rest of this part is left out"); return true; }
        if (t < 1500 || (vhphoneui::g_mode.load() != 1 && !(r.before < 0 && g_phone.isOpen()) && t < 15000)) return false;
        phoneHands("it is out");
        result(vhphoneui::g_hand.thin >= 0 ? PASS : FAIL, "Phone: the handset is found", fmt("from %s; ours stands %s", vhphoneui::g_hand.from, vhphoneui::g_spot.how == vhphone::Spot::OVER ? "over it" : vhphoneui::g_spot.how == vhphone::Spot::BESIDE ? "beside it" : "at the usual place"));
        // Since 2026-12-28 the game's own key brings our apps at once; with the phone out before the test our key is only offered.
        result(r.before < 0 ? g_phone.isOpen() ? PASS : FAIL : vhphoneui::g_mode.load() == 1 ? PASS : FAIL, r.before < 0 ? "Phone: the game's key brings our apps" : "Phone: out, our key is offered", fmt("state %d after %llu ms", vhphoneui::state(me()), static_cast<unsigned long long>(t)));
        return true;
    });
    const auto out = [] { return g_phoneRun.out; };
    shot("phone-game", out);
    once("phone: our key", [] { if (g_phoneRun.out && !g_phone.isOpen()) vhphoneui::onKey(vhphoneui::kKeys[static_cast<size_t>(std::clamp(vhphoneui::g_key, 0, static_cast<int>(vhphoneui::kKeys.size()) - 1))][0], false); });
    wait(500, "phone: our key");
    once("phone: our apps", [] { if (g_phoneRun.out) result(g_phone.isOpen() ? PASS : FAIL, "Phone: our apps are open", fmt("mode %d", vhphoneui::g_mode.load())); });
    once("phone: one phone at a time", [] {
        if (!g_phoneRun.out || !g_phone.isOpen()) return;
        const bool known = vhphoneui::g_hidden.valid() && ENTITY::DOES_ENTITY_EXIST(vhphoneui::g_hidden), gone = known && !ENTITY::IS_ENTITY_VISIBLE(vhphoneui::g_hidden);
        g_phoneRun.hidden = vhphoneui::g_hidden;
        result(gone ? PASS : FAIL, "Phone: one phone at a time", !known ? "the game's handset is not known, so it cannot be put out of sight" : gone ? "the game's handset is out of sight while ours is open" : "the game shows its handset again");
    });
    shot("phone-apps", out);
    once("phone: a page", [] { if (g_phoneRun.out) g_phone.openApp("test:app"); });
    wait(500, "phone: a page");
    for (const int vk : {VK_DOWN, VK_RIGHT, VK_RIGHT, VK_DOWN, VK_RETURN}) addPhonePress(vk);
    once("phone: a question first", [] { if (g_phoneRun.out) result(g_phone.asking() && !g_phoneRun.bought ? PASS : FAIL, "Phone: a button that costs something asks first", fmt("asking %d, done %d", g_phone.asking(), g_phoneRun.bought)); });
    shot("phone-question", out);
    addPhonePress(VK_RETURN);
    once("phone: the answer", [] {
        if (g_phoneRun.out) result(g_phoneRun.bought == 1 && g_phoneRun.step == 2 ? PASS : FAIL, "Phone: keys on a page", fmt("the step went to %d (2), confirmed %d time(s)", g_phoneRun.step, g_phoneRun.bought));
    });
    addPhoneGlass();
    // each app of the mods: its first page with a picture, what it says beside what the game says, its other pages, its harmless buttons
    std::vector<std::string> apps;
    for (const auto& a : g_phone.apps()) apps.push_back(a.key);
    // the list is made before the parts above are switched on: what they bring is named here
    const auto know = [&apps](const std::string& key) { if (std::find(apps.begin(), apps.end(), key) == apps.end()) apps.push_back(key); };
    for (const char* own : {"home.estate", "economy.bank", "economy.invest", "economy.taxes", "economy.papers", "phone.mail", "phone.contacts", "phone.web", "phone.docs", "rides.app", "backroom.market", "city-services.city"})
        know(std::string("better-life:") + own);
    for (const std::string& key : apps) addPhoneLook(key);
    once("phone: the handset once more", [] { if (g_phoneRun.out) phoneHands("after the apps"); });
    once("phone: the menu opens over the apps", [] { if (g_phoneRun.out) setMenuOpen(true); });
    wait(500, "phone: the menu opens over the apps");
    once("phone: the menu opens over the apps", [] {
        if (g_phoneRun.out) result(!g_phone.isOpen() ? PASS : FAIL, "Phone: opening the menu closes the apps", g_phone.isOpen() ? "still open" : "closed");
        setMenuOpen(false);
    });
    wait(900, "phone: the menu goes");
    addPhoneOurs("phone: our key again");
    once("phone: our key again", [] { if (g_phoneRun.out) result(g_phone.isOpen() ? PASS : FAIL, "Phone: the apps open again after the menu", fmt("mode %d", vhphoneui::g_mode.load())); });
    if (apps.empty()) once("phone: no app of a mod", [] { result(SKIP, "Phone: apps of the mods", "switch on Better Life with Phone apps and Economy"); });
    once("phone: a mod asks something", [] {
        if (!g_phoneRun.out) return;
        vhnote::Ask a;
        a.kind = vhnote::CALL, a.name = "Release test", a.text = "The apps have to make room now.", a.yes = "Yes", a.no = "No", a.seconds = 2.f;
        vhpanels::ask(std::move(a), Ped{});
    });
    wait(700, "phone: a mod asks something");
    once("phone: a mod asks something", [] {
        if (!g_phoneRun.out) return;
        result(!g_phone.isOpen() ? PASS : FAIL, "Phone: a call or a question closes the apps", g_phone.isOpen() ? "still open" : "closed");
        if (g_phoneRun.hidden.valid() && ENTITY::DOES_ENTITY_EXIST(g_phoneRun.hidden))
            result(ENTITY::IS_ENTITY_VISIBLE(g_phoneRun.hidden) ? PASS : FAIL, "Phone: ours shut, the game's phone is back", ENTITY::IS_ENTITY_VISIBLE(g_phoneRun.hidden) ? "it is seen again" : "it is still out of sight");
    });
    wait(2500, "phone: the question goes");
    add("phone: away", 30000, [](ULONGLONG t) {
        PhoneRun& r = g_phoneRun;
        if (!r.out) return phoneEnd(), true;
        // The game puts its phone away with the pad's B, one page back at a time. Which key that is stands in the key file of VODKA
        // or Larp: on 2026-12-22 Backspace was pressed, it was no key of the game, and the phone stayed in the hand.
        static ULONGLONG next = 0, down = 0;
        static int presses = 0;
        static std::vector<int> keys;
        if (t == 0) next = 600, down = 0, presses = 0, keys = phoneBackKeys();
        const int s = vhphoneui::state(me());
        if (r.held && (s < 0 || t - down > 140)) phoneSend(r.held, true);  // let go at once when it is away: now the key is the game's own again
        if (r.before < 0 && s >= 0 && t < 28000) {
            // Pressed only while the phone is out (the phone gets it then, not your fists or your gun), on foot, with the game in front.
            const bool safe = gameInFront() && !g_open && vhgs::playing() && !vhgs::screen() && !myVehicle().valid();
            if (!r.held && t >= next && safe && presses < 8) {
                const int vk = keys[static_cast<size_t>(presses) % keys.size()];
                line(fmt("phone: state %d, still out: press %d, key 0x%02X", s, ++presses, vk));
                phoneSend(vk, false), down = t, next = t + 1500;
            }
            return false;
        }
        if (r.held || t < 400) return false;
        const int mode = vhphoneui::g_mode.load();
        if (s < 0 && mode && t < 29000) return false;  // our line goes with the next look at the phone
        phoneHands("at the end");
        result(r.before >= 0 ? LOOK : s < 0 && !mode ? PASS : FAIL, "Phone: away, every key is the game's again",
               fmt("state %d, mode %d, %d key(s) pressed, %.1f s%s", s, mode, presses, static_cast<double>(t) / 1000.0, r.before >= 0 ? ", it was out before the test and stays out" : s >= 0 ? ". PLEASE PUT IT AWAY YOURSELF" : ""));
        phoneEnd();
        return true;
    });
}
