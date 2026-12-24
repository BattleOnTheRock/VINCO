// Release test, part "phone" (2026-12-22): the apps on the game's phone (menu/phone.inc) once in the game, with pictures. The test
// takes the phone out with the game's own key, writes down what the game says of it, opens our apps, goes through a page of the
// test's own, looks at every page of every app of the mods (phone_look.inc), and puts the phone away again. It calls nobody and buys nothing.
// Part of the release test, which stays for good. Included by release_test.inc.
bool g_phoneParts = false;  // the parts of Better Life were switched on for this test
void phoneEnd() {
    if (std::exchange(g_phoneParts, false)) partsOff();
    if (!g_phoneRun.set) return;
    if (g_phoneRun.held) phoneSend(g_phoneRun.held, true);
    vhphoneui::shut("the test is over");
    vhphoneui::g_phone.remove("test:app");
    vhphoneui::g_on = g_phoneRun.on;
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
        r.set = true, r.on = vhphoneui::g_on, vhphoneui::g_on = true;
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
            } else put(Item::TEXT, "The way back is Backspace.", "", -1, "");
            return true;
        };
        mine.press = [](int act, int dir) { if (act == 1) g_phoneRun.step += dir; else ++g_phoneRun.bought; };
        g_phone.add(mine);
        if (g_phoneKeys.empty()) readPhoneKeys();
        r.before = vhphoneui::state(me());
        line(fmt("phone: state native %s, state %d, phone task %d, %zu apps of the mods", nativeExists(0xA0567FFC02A30D36ull) ? "there" : "MISSING", r.before,
                 PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(me(), FALSE) ? 1 : 0, g_phone.apps().size() - 1));
    });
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
        if (t < 1500 || (vhphoneui::g_mode.load() != 1 && t < 15000)) return false;
        phoneHands("it is out");
        result(vhphoneui::g_hand.thin >= 0 ? PASS : FAIL, "Phone: the handset is found", fmt("from %s; ours stands %s", vhphoneui::g_hand.from, vhphoneui::g_spot.how == vhphone::Spot::OVER ? "over it" : vhphoneui::g_spot.how == vhphone::Spot::BESIDE ? "beside it" : "at the usual place"));
        result(vhphoneui::g_mode.load() == 1 ? PASS : FAIL, "Phone: out, our key is offered", fmt("state %d after %llu ms", vhphoneui::state(me()), static_cast<unsigned long long>(t)));
        return true;
    });
    const auto out = [] { return g_phoneRun.out; };
    shot("phone-game", out);
    once("phone: our key", [] { if (g_phoneRun.out) vhphoneui::onKey(vhphoneui::kKeys[static_cast<size_t>(std::clamp(vhphoneui::g_key, 0, static_cast<int>(vhphoneui::kKeys.size()) - 1))][0], false); });
    wait(500, "phone: our key");
    once("phone: our apps", [] { if (g_phoneRun.out) result(g_phone.isOpen() ? PASS : FAIL, "Phone: our key opens the apps", fmt("mode %d", vhphoneui::g_mode.load())); });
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
    once("phone: our key again", [] { if (g_phoneRun.out) vhphoneui::onKey(vhphoneui::kKeys[static_cast<size_t>(std::clamp(vhphoneui::g_key, 0, static_cast<int>(vhphoneui::kKeys.size()) - 1))][0], false); });
    wait(700, "phone: our key again");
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
