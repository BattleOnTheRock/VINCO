// Release test, part "scenes" (2026-12-24): what is shown when (menu/hud_scene.h). Brings about every situation it can by itself, waits
// until the picture has come to rest and writes for each what the menu took the moment for, what stood on the screen and how strongly;
// with a picture. Not by itself: a real mission (the menu is only told so), a conversation of the game, a shop, a flight, a boat, swimming, prison, a real arrest, a death.
// For those the menu's own line "VINCO: scene:" tells the same while somebody plays. Included by release_test.inc after the people.
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "
struct SceneRun {
    bool set = false, clean = false, never = false, hidden = false;
    int id = 0, cards = 0, show = 0;
    Ped who{};
} g_sceneRun;
struct SceneRow { const char* key; int to; };
constexpr SceneRow kSceneRows[] = {
    {"View" VH_IN "Speedometer", 1}, {"View" VH_IN "Rear-view widget", 1}, {"View" VH_IN "Status widget", 1}, {"View" VH_IN "Wanted widget", 2}, {"View" VH_IN "Weapon widget", 2},
    {"View" VH_IN "Money widget", 2}, {"View" VH_IN "Compass widget", 1}, {"View" VH_IN "Story meters widget", 2}, {"View" VH_IN "Mod meters widget", 1}, {"Time & weather" VH_IN "Weather widget", 1}, {"View" VH_IN "No value twice", 0}};
constexpr const char* kSceneRow = "View" VH_IN "What is shown when";
void sceneUndo() {  // what one situation needed; also after a stop in the middle
    if (g_sceneRun.id) vhpanels::close(std::exchange(g_sceneRun.id, 0));
    if (g_sceneRun.who.valid() && ENTITY::DOES_ENTITY_EXIST(g_sceneRun.who)) deletePerson(g_sceneRun.who);
    g_sceneRun.who = Ped{};
    liftLuaDim();
    g_cleanMode = g_sceneRun.clean, g_idleFree = false, vhports::wfix::g_missionTest = -2;
    dropStars();
}
void scenesEnd() {
    if (!g_sceneRun.set) return;
    sceneUndo();
    setMenuOpen(false);
    putBack(kSceneRow);
    for (const SceneRow& r : kSceneRows) putBack(r.key);
    g_wish.law.noStars = g_sceneRun.never, limitStars();
    vhgs::g_widgetsHidden = g_sceneRun.hidden;
    vhpanels::g_cards = g_sceneRun.cards, vhpanels::g_show = g_sceneRun.show;
    vhgs::g_sceneTest = false;
    g_sceneRun = SceneRun{};
}
// Every widget with how strongly it is drawn in this frame, by the widgets' own word, and the news that are up or wait.
std::string sceneSeen() {
    std::string s;
    for (int i = 0; i < vhgs::kWidgets; ++i) {
        const auto& p = vhgs::g_here[i];
        if (GetTickCount64() - p.at > 400 || p.v <= 0.f) continue;
        s += (s.empty() ? "" : ", ") + std::string(vhplaces::kKeys[i]) + fmt(" %.2f", vhgs::presenceOf(i) * p.rest);
    }
    int up = 0, waits = 0;
    for (const vhnote::Note& n : vhpanels::g_notes.notes()) (n.on ? up : waits) += 1;
    return (s.empty() ? std::string("no widget") : s) + fmt("; notes %d up, %d waiting", up, waits);
}
void addScene(const std::string& name, const char* word, std::function<void()> make, ULONGLONG most = 9000, std::function<std::string()> why = nullptr) {
    add("scene: " + name, most + 8000, [=](ULONGLONG t) {
        static ULONGLONG since = 0;
        if (t == 0) {
            since = 0;
            const std::string no = why ? why() : std::string();
            if (!no.empty()) return result(SKIP, "Shown when: " + name, no), true;
            make();
            return false;
        }
        const bool is = strcmp(vhgs::g_scene.word(), word) == 0;
        if (!is && t < most) return since = 0, false;
        if (is && !since) since = t;
        if (is && t - since < 2800) return false;  // everything has come and gone
        const std::string told = fmt("taken for \"%s\" (%s) after %.1f s; may stand: ", vhgs::g_scene.word(), vhgs::g_scene.wayWord(), static_cast<double>(is ? since : t) / 1000.0) + vhgs::sceneStands() +
                                 "; drawn: " + sceneSeen();
        const int room = vhgs::g_scene.room(), limit = vhscene::kRoom[vhgs::g_scene.mode];
        std::string wrong;
        for (int i = 0; i < vhgs::kWidgets; ++i) {
            const auto& p = vhgs::g_here[i];
            const bool drawn = GetTickCount64() - p.at < 400 && p.v > 0.f;
            if (drawn && vhgs::g_scene.level(vhscene::kindOfWidget(i)) == vhscene::HIDDEN) wrong += std::string("; still drawn: ") + vhplaces::kKeys[i];
        }
        if (!is) wrong += std::string("; expected \"") + word + "\"";
        if (limit && room > limit) wrong += fmt("; too much at once: %d of %d", room, limit);
        result(wrong.empty() ? PASS : is ? FAIL : LOOK, "Shown when: " + name, told + wrong);
        return true;
    });
    shot("scene-" + name);
}
void sceneAsk(int kind) {
    vhnote::Ask a;
    a.kind = kind, a.name = "Release test", a.text = "What stands on the screen now?", a.yes = "Yes", a.no = "No";
    if (kind == vhnote::DECIDE) a.options = {{"one", "This", "", "", false}, {"two", "That", "", "", false}};
    a.answer = [](const std::string&, const std::string&) { g_sceneRun.id = 0; };
    g_sceneRun.id = vhpanels::ask(std::move(a), Ped{});
}
std::string noCar() { return !g_car.valid() || !ENTITY::DOES_ENTITY_EXIST(g_car) ? "the test car is gone" : ""; }
void addScenes() {
    if (rehearsal()) { once("scenes", [] { result(SKIP, "Shown when", "only in the game"); }); return; }
    once("scenes: every widget on", [] {
        setMenuOpen(false);
        g_sceneRun = SceneRun{};
        g_sceneRun.set = true, g_sceneRun.clean = g_cleanMode, g_sceneRun.never = g_wish.law.noStars, g_sceneRun.hidden = vhgs::g_widgetsHidden;
        g_sceneRun.cards = vhpanels::g_cards, g_sceneRun.show = vhpanels::g_show;
        vhpanels::g_cards = vhpanels::g_show = 0, vhgs::g_widgetsHidden = false, g_cleanMode = false;
        for (const SceneRow& r : kSceneRows) if (!press(r.key, r.to)) line(std::string("scenes: no such row: ") + r.key);
        vhgs::g_sceneTest = true;
        press(kSceneRow, vhscene::CALM_MODE);
        g_wish.law.noStars = false, PLAYER::SET_MAX_WANTED_LEVEL(5), dropStars(), bareHands(), viewAhead();
    });
    wait(3500, "scenes: the widgets come");
    addScene("on foot, calm", "calm", [] { viewAhead(0.3f); });
    // The best weapon by the game's word may be a fishing rod: it said "not armed" three times (2026-12-24 to 26). A pistol is one.
    addScene("armed", "armed", testPistol);
    once("scenes: bare hands", bareHands);
    takePerson();
    addScene("a fight", "fight", [] {
        g_sceneRun.who = std::exchange(g_person, Ped{});
        g_peopleSel = g_sceneRun.who;
        press("Nearby" VH_IN "Commands" VH_IN "ATTACK ME");
    }, 9000, needPed);
    once("scenes: news while the fight goes on", [] {  // now the menu knows of it; told earlier they would be read at once
        if (!g_sceneRun.who.valid()) return;
        vhnote::Note n;
        n.kind = vhnote::INFO, n.text = "Release test: this can wait until the fight is over";
        vhpanels::g_notes.add(n);
    });
    wait(1200);
    once("scenes: the news of the fight", [] {
        if (!g_sceneRun.who.valid()) return;
        int waits = 0;
        for (const vhnote::Note& n : vhpanels::g_notes.notes()) waits += !n.on && n.text.rfind("Release test: this can wait", 0) == 0;
        result(waits == 1 ? PASS : FAIL, "Shown when: news wait during a fight", fmt("%d waiting", waits));
        sceneUndo();
    });
    add("scenes: the fight is over", 16000, [](ULONGLONG t) {
        int up = 0;
        for (const vhnote::Note& n : vhpanels::g_notes.notes()) up += n.on && n.text.rfind("Release test: this can wait", 0) == 0;
        if (!up && t < 14000) return false;
        result(up ? PASS : FAIL, "Shown when: the news come afterwards", fmt("after %.1f s", static_cast<double>(t) / 1000.0));
        return true;
    });
    shot("scene-news-afterwards");
    addScene("two stars", "wanted", [] { giveStars(2); });
    once("scenes: no stars", sceneUndo);
    addScene("as in a mission", "mission", [] { vhports::wfix::g_missionTest = 1; });
    once("scenes: no mission", sceneUndo);
    addScene("our question", "talk", [] { sceneAsk(vhnote::DECIDE); });
    once("scenes: the question goes", sceneUndo);
    wait(1500);
    addScene("our call", "call", [] { sceneAsk(vhnote::CALL); });
    once("scenes: the call goes", sceneUndo);
    wait(1500);
    addScene("a black screen", "dark", [] { g_luaGame.dim(0.8f, 300, ""); });
    once("scenes: light", sceneUndo);
    wait(1500);
    addScene("clean mode", "photo", [] { g_cleanMode = true; });
    once("scenes: clean mode off", sceneUndo);
    addScene("our menu", "menu", [] { setMenuOpen(true); });
    once("scenes: the menu goes", [] { setMenuOpen(false); });
    takeCar("scenes: a car", true);
    addScene("driving", "driving", [] { viewAhead(0.2f); }, 9000, needCar);
    addScene("chase", "wanted", [] { giveStars(2); }, 9000, needCar);
    once("scenes: no stars", sceneUndo);
    // Somebody has to drive: alone in the car the game took you back to the wheel (2026-12-24 and 25).
    leaveCar(false);
    takePerson();
    // One after the other: put in together in one frame, you were back at the wheel within a second (2026-12-26, 12:17).
    add("scenes: somebody drives, you beside them", 15000, [](ULONGLONG t) {
        static ULONGLONG tried = 0, beside = 0;
        if (t == 0) tried = beside = 0, g_sceneRun.who = std::exchange(g_person, Ped{});
        const Ped who = g_sceneRun.who;
        if (!noCar().empty() || !who.valid() || !ENTITY::DOES_ENTITY_EXIST(who)) return true;
        if (t == 0) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(who, TRUE);
        const bool drives = VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_car, -1) == who;
        if (!drives || !ridingAlong()) {
            beside = 0;
            if (t < 14000 && (!tried || t - tried > 1200)) {
                tried = std::max<ULONGLONG>(t, 1);
                if (!drives && VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_car, -1) == me()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
                else if (!drives) PED::SET_PED_INTO_VEHICLE(who, g_car, -1);
                else PED::SET_PED_INTO_VEHICLE(me(), g_car, 0);
            }
            return t >= 14000;
        }
        if (!beside) beside = t;
        return t - beside > 1500;
    });
    addScene("passenger", "passenger", [] { viewAhead(0.2f); }, 9000, [] {
        if (const std::string no = noCar(); !no.empty()) return no;
        if (ridingAlong()) return std::string();
        const Ped at = VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_car, -1);
        return fmt("nobody drives you: at the wheel %s, you sit in a car %d", !at.valid() ? "nobody" : at == me() ? "you" : at == g_sceneRun.who ? "the test person" : "somebody else", myVehicle().valid() ? 1 : 0);
    });
    once("scenes: the driver goes", sceneUndo);
    leaveCar(true);
    addScene("nothing happens", "idle", [] { g_idleFree = true; }, 34000);  // the game's own idle camera takes 50 s
    once("scenes: awake", sceneUndo);
    look(kSceneRow, -1, -1, 2500);
    once("scenes: as before", scenesEnd);
}
}  // namespace vhrt
