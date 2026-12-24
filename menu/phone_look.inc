// Release test, part "phone": what it looks at (2026-12-22). The handset with every place where the game may keep it, and one app of the
// mods after the other: all of its pages, what they say beside the values of the game, the harmless buttons. Included by release_test.inc.
struct PhoneRun {
    bool set = false, on = true, out = false;
    int before = 0, bought = 0, step = 0, held = 0;  // held: the key this test holds down
    Entity hidden{};  // the game's handset while ours was open
} g_phoneRun;
void phoneSend(int vk, bool up) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk), in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
    in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0u) | ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0u);
    SendInput(1, &in, sizeof(in));
    g_phoneRun.held = up ? 0 : vk;
}
// The keys that are the pad's B, the way back in the game's phone, from the key file of the layer (see readPhoneKeys in menu.cpp). A key that
// this menu itself listens to is left out, so that no question or prompt of a mod is answered by accident.
std::vector<int> phoneBackKeys() {
    std::ifstream in(layerKeys().file);
    std::string text, keys;
    for (vhkeywords::Line one; std::getline(in, text);)
        if (vhkeywords::lineOf(text, one) && one.action == "b") keys = one.keys;
    using namespace vhpanels;
    const int ours[] = {keyOf(kUseKeys, g_use), keyOf(kYesKeys, g_yes), keyOf(kNoKeys, g_no), keyOf(vhphoneui::kKeys, vhphoneui::g_key), VK_XBUTTON1, VK_XBUTTON2, VK_MBUTTON};
    std::vector<int> out;
    for (const auto& key : vhkeywords::keysOf(keys)) if (std::find(std::begin(ours), std::end(ours), key.code) == std::end(ours)) out.push_back(key.code);
    std::string names;
    for (const int vk : out) names += fmt(" 0x%02X", vk);
    line("phone: the way back is B =" + (keys.empty() ? std::string(" (no such line in the key file)") : keys) + ", used:" + (out.empty() ? " Backspace" : names));
    if (out.empty()) out.push_back(VK_BACK);
    return out;
}
// Everything that is in a hand of yours, and what the game says of the phone.
void phoneHands(const char* when) {
    const Ped mine = me();
    if (!mine.valid()) return;
    const std::string w = std::string("phone: ") + when + ": ";
    line(w + "asking the states");  // before the first call of natives without a name
    const uint64_t model = vhphoneui::phoneModel(mine);
    const auto state = [&mine](uint64_t native) { return nativeExists(native) ? vh::invoke<int>(native, mine) : -99; };
    line(w + fmt("state %d, active %d, phone mode %d, phone task %d, in a conversation %d, any conversation %d, the phone's model 0x%016llX %s", vhphoneui::state(mine), state(0x7030AF245D52AA90ull) & 0xFF, state(0xEE08AEB317290C94ull),
                 PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(mine, FALSE) ? 1 : 0, nativeExists(0xEE263907AB4E780Eull) ? vh::invoke<BOOL>(0xEE263907AB4E780Eull, mine, TRUE) != 0 : -1,
                 nativeExists(0x0FE6A1905D353621ull) ? vh::invoke<BOOL>(0x0FE6A1905D353621ull, FALSE) != 0 : -1, static_cast<unsigned long long>(model), propName(model).c_str()));
    const auto things = vhphoneui::handsOf(mine);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(mine, FALSE);
    const auto tell = [&](const char* from, const Entity& e) {
        const uint64_t key = ENTITY::GET_ENTITY_MODEL(e);
        const auto s = vhphoneui::sizeOf(key);
        const Vector3 p = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        const auto on = vhgs::screenPlace(p);
        line(w + fmt("%s: 0x%016llX %s, %.3f x %.3f x %.3f m, off you %.2f %.2f %.2f, attached to you %d, on the screen %.3f %.3f", from, static_cast<unsigned long long>(key), propName(key).c_str(), s.size[0], s.size[1], s.size[2],
                     p.x - at.x, p.y - at.y, p.z - at.z, ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(e, mine) ? 1 : 0, on ? on.x : -1.f, on ? on.y : -1.f));
    };
    for (const auto& h : things) tell(h.from, h.thing);
    if (things.empty()) line(w + "nothing in either hand");
    vhphoneui::findSpot(mine, when);
    if (vhphoneui::g_hand.thin >= 0 || vhphoneui::state(mine) < 0) return;
    // Not found: rays from the camera through the space in front of you. What they hit within 1.5 m of you is written down.
    const Vector3 cam = CAM::GET_FINAL_RENDERED_CAM_COORD();
    std::vector<Entity> hit;
    for (int i = 0; i < 45; ++i) {
        const float up = -0.2f + 0.2f * static_cast<float>(i / 9), side = -0.4f + 0.1f * static_cast<float>(i % 9);
        const Vector3 through = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, vec(side, 0.35f, up));
        Entity e{};
        const Vector3 to = vec(cam.x + (through.x - cam.x) * 1.6f, cam.y + (through.y - cam.y) * 1.6f, cam.z + (through.z - cam.z) * 1.6f);
        if (!sweepHit(cam, to, &e) || e == mine || std::find(hit.begin(), hit.end(), e) != hit.end()) continue;
        hit.push_back(e);
        if (distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at) < 1.5f) tell("hit by a ray", e);
    }
    line(w + fmt("%zu things hit by 45 rays", hit.size()));
}

// ---- one app of the mods
struct PhoneLook {
    std::vector<std::string> todo, seen;  // paths of its pages
    int pages = 0, steps = 0, asks = 0, bad = 0;
    ULONGLONG next = 0;
    bool asked = false;
    int64_t cash = 0, bank = 0;
} g_phoneLook;
std::string dollars(int64_t v) {  // as the apps write it: $1,234
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
    return (v < 0 ? "-$" : "$") + s;
}
std::string phoneWords(const vhphone::Page& p) {
    std::string out = p.title;
    for (const auto& i : p.items) {
        out += "; " + i.text + (i.right.empty() ? "" : " | " + i.right) + (i.sub.empty() ? "" : " | " + i.sub);
        for (const auto& f : i.fields) out += " | " + f.first + " " + f.second;
    }
    return out;
}
// What the first page has to say, beside what the game itself says -> "" or what is wrong; TOLD: what was compared.
std::string phoneCompare(const std::string& key, const vhphone::Page& p, std::string* told) {
    const std::string words = phoneWords(p);
    const auto has = [&words](const std::string& s) { return words.find(s) != std::string::npos; };
    if (key == "better-life:economy.bank") {
        const std::string cash = dollars(vinco::ledger::cash()), bank = dollars(vinco::ledger::accountAndSavings());
        *told = "wallet " + cash + ", account " + bank;
        return !has("Wallet " + cash) ? "the wallet is not " + cash : !has("Account | " + bank) ? "?the account is not " + bank + ": right only if a transfer or a frozen sum is on its way" : "";
    }
    if (key == "better-life:city-services.city") {
        const int now = CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES();
        for (int back = 0; back < 4; ++back) {
            const int m = (now - back + 1440) % 1440;
            if (has("City services | " + fmt("%02d:%02d", m / 60, m % 60))) return *told = "the clock", "";
        }
        return fmt("the clock is not %02d:%02d", now / 60, now % 60);
    }
    if (key == "better-life:phone.mail") {
        int fresh = 0, badge = -1;
        for (const auto& i : p.items) fresh += i.right == "new";
        for (const auto& a : vhphoneui::g_phone.apps()) if (a.key == key) badge = a.badge;
        *told = fmt("%d new, %d on its sign", fresh, badge);
        return fresh == badge ? "" : "the number on its sign is another one";
    }
    return *told = "no value of the game to compare", "";
}
void addPhoneLook(const std::string& key) {
    using vhphoneui::g_phone;
    using vhphone::Item;
    once("phone: " + key, [key] {
        if (!g_phoneRun.out) return;
        if (!g_phone.isOpen()) g_phone.open();  // an app may have closed the phone by one of its own buttons
        if (!g_phone.openApp(key)) result(FAIL, "Phone: " + key, "did not open");
    });
    wait(1400, "phone: an app");  // the second look has the answers of the other mods
    std::string name = key;
    for (char& c : name) if (!isalnum(static_cast<unsigned char>(c))) c = '-';
    shot("phone-" + name, [] { return g_phoneRun.out; });
    once("phone: " + key, [key] {
        if (!g_phoneRun.out) return;
        if (!g_phone.isOpen() || g_phone.app() != key) return result(FAIL, "Phone: " + key, "it closed by itself");
        std::string told;
        const std::string wrong = phoneCompare(key, g_phone.page(), &told);
        line("phone: " + key + ": " + phoneWords(g_phone.page()).substr(0, 900));
        result(wrong.empty() ? PASS : wrong[0] == '?' ? LOOK : FAIL, "Phone: " + key + " opens and says what the game says", wrong.empty() ? told : wrong);
        g_phoneLook = PhoneLook{};
        g_phoneLook.todo = {""}, g_phoneLook.seen = {""};
    });
    // Its pages, at most 14, each the way a finger would open it. On each one: is everything there and nothing cut off; left and right on
    // a choice and back again; and Enter on the first thing that asks: the question has to come and Backspace has to leave all as it was.
    add("phone: the pages of " + key, 40000, [key](ULONGLONG t) {
        PhoneLook& l = g_phoneLook;
        if (!g_phoneRun.out || l.seen.empty()) return true;
        const vhphone::Box& glass = vhphoneui::g_spot.glass;
        const auto press = [&glass](int k) { vhphone::Input in; in.keys = {k}; g_phone.tick(0.f, in, glass); };
        const auto wrong = [&l, &key](const std::string& what) { ++l.bad; line("phone: " + key + " /" + g_phone.path() + ": FAULT: " + what); };
        const bool gone = !g_phone.isOpen() || g_phone.app() != key;
        const auto over = [&](const char* why) {
            result(l.bad || gone ? FAIL : PASS, "Phone: the pages of " + key, fmt("%d pages, %d choices to the side and back, %d questions asked and refused, %d faults (lines FAULT in the log)%s", l.pages, l.steps, l.asks, l.bad, why));
            l = PhoneLook{};
            return true;
        };
        if (gone) return over(", it closed or turned to another app");
        if (t < l.next) return false;
        if (l.asked) {  // the question is on the screen: refuse it
            l.asked = false;
            press(vhphone::K_BACK);
            const int64_t cash = vinco::ledger::cash(), bank = vinco::ledger::accountAndSavings();
            if (g_phone.asking()) wrong("the question stays after Backspace");
            if (cash != l.cash || bank != l.bank) wrong(fmt("money moved without a yes: wallet %lld, account %lld", static_cast<long long>(cash - l.cash), static_cast<long long>(bank - l.bank)));
            l.next = t + 350;
            return false;
        }
        if (l.pages && !l.todo.empty() && l.todo.front() == "\n") l.todo.erase(l.todo.begin());  // the page on the screen is done
        else if (!l.todo.empty()) {
            const vhphone::Page p = g_phone.page();
            const std::string path = l.todo.front();
            if (path != g_phone.path()) { g_phone.openApp(key, path), l.next = t + 700; return false; }
            ++l.pages, l.todo.front() = "\n";
            if (l.pages > 1) line("phone: " + key + " /" + path + ": " + phoneWords(p).substr(0, 500));
            for (const std::string& f : vhphone::pageFaults(p)) if (f.rfind("costs money", 0) != 0) wrong(f); else line("phone: " + key + " /" + path + ": " + f);  // or it only leads there: known from the tests outside the game
            for (const std::string& c : vhphone::cutTexts(p)) wrong("cut off: " + c);
            for (const auto& i : p.items)
                if (!i.open.empty() && i.why.empty() && i.confirm.empty() && i.act < 0 && l.seen.size() < 14 && std::find(l.seen.begin(), l.seen.end(), i.open) == l.seen.end()) l.seen.push_back(i.open), l.todo.push_back(i.open);
            const auto reach = [&](size_t n, int kind) {  // the focus goes down to item N as with the keys
                for (int k = 0; k < 120 && g_phone.focus() != static_cast<int>(n); ++k) press(vhphone::K_DOWN);
                const auto& now = g_phone.page().items;
                return g_phone.isOpen() && g_phone.path() == path && g_phone.focus() == static_cast<int>(n) && n < now.size() && now[n].kind == kind && now[n].text == p.items[n].text;
            };
            for (size_t n = 0; n < p.items.size(); ++n) {
                if (p.items[n].kind != Item::STEP || !p.items[n].why.empty()) continue;
                if (!reach(n, Item::STEP)) { line("phone: " + key + " /" + path + ": not reached: " + p.items[n].text); continue; }
                const auto right = [n] { const auto& now = g_phone.page().items; return n < now.size() ? now[n].right : std::string(); };
                const std::string was = right();
                press(vhphone::K_RIGHT);
                const std::string to = right();
                press(vhphone::K_LEFT);
                std::string back = right();
                if (to == was && back != was) press(vhphone::K_RIGHT), back = right();  // it stood at its end already
                ++l.steps;
                line("phone: " + key + " /" + path + ": " + p.items[n].text + ": " + was + " > " + to + " > " + back);
                if (back != was) wrong("not back where it was: " + p.items[n].text);
            }
            for (size_t n = 0; n < p.items.size(); ++n) {
                const Item& i = p.items[n];
                if (i.confirm.empty() || !i.why.empty() || i.kind == Item::STEP) continue;
                if (!reach(n, i.kind) || g_phone.page().items[n].confirm.empty() || !g_phone.page().items[n].why.empty()) break;  // it changed meanwhile: not pressed
                l.cash = vinco::ledger::cash(), l.bank = vinco::ledger::accountAndSavings();
                press(vhphone::K_ENTER);
                if (!g_phone.asking()) press(vhphone::K_ENTER);  // the first one may only have brought it into view
                if (g_phone.asking()) ++l.asks, l.asked = true, line("phone: " + key + " /" + path + ": asks: " + i.confirm);
                else wrong("does not ask: " + i.text);
                break;
            }
            l.next = t + 500;
            return false;
        }
        return l.todo.empty() ? over("") : false;
    });
}
