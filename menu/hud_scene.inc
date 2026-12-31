// What is shown when, the game's side (2026-12-24): reads the moment for hud_scene.h five times a second and tells the mods about a change.
// Included by menu.cpp after the panels and the phone. Only reads; every native in here was used by the menu before.
//   fight    you shoot or hit, or somebody within 40 m fights you. In a car with the police behind you only your own shots count: the
//            navigation and the mirror matter more there than the bar of an officer
//   flying   the vehicle has no ground under it for three seconds: the game has no word for a kind of vehicle that would be sure enough
//   idle     25 s without a step and without another view
// Nobody asks (the row says "As before", no widget has a choice of its own, no mod wants to know): nothing is read.
float luaDimNow();  // platform_pages.inc
namespace vhgs {
void sceneEvent(const std::string& json);  // platform_pages.inc
bool g_sceneHeard = false;     // a mod listens for the event "scene", or has asked vh.scene()
bool g_sceneTest = false;      // the release test's own case; every other one of its cases sees the screen as it was before
bool releaseTestRuns();        // release_test.inc
vhscene::Facts g_facts;
int missionRuns() {  // 1 in a mission, 0 not, -1 not known; looked up five times a second
    static ULONGLONG next = 0;
    static int is = -1;
    if (const ULONGLONG now = GetTickCount64(); now >= next) next = now + 200, is = vhports::wfix::missionNow();
    return is;
}

// A mission runs, or the game has not said for five seconds whether one does (it says nothing for a moment while it loads).
bool missionMayRun() {
    static ULONGLONG since = 0;
    const int is = missionRuns();
    if (is != -1 || DLC::GET_IS_LOADING_SCREEN_ACTIVE()) since = 0;
    else if (!since) since = GetTickCount64();
    return is == 1 || (since && GetTickCount64() - since > 5000);
}

// Which of the widgets matter right now. Their values are read by themselves; an old one of a widget that is off is not asked.
void moreNeeds(uint64_t& need, uint64_t& urgent);  // more_widgets.inc
void sceneNeeds(vhscene::Facts& f, ULONGLONG now) {
    using namespace vhscene;
    const auto need = [&f](int kind, bool yes, bool urgent = false) { if (yes) f.need |= bit(kind); if (yes && urgent) f.urgent |= bit(kind); };
    static std::string sky;
    static ULONGLONG skyAt = 0;
    if (g_wt.valid && g_wt.sky != sky) skyAt = sky.empty() ? 0 : now, sky = g_wt.sky;
    need(WEATHER_, skyAt && now - skyAt < 8000);
    const bool drives = f.driver && f.still < kIdleAfter;
    need(SPEED_, drives);
    need(MIRROR_, drives);
    need(kindOfWidget(W_TRIP), drives);
    need(NAV_, g_nav.on && (g_nav.offRoute || (g_nav.turnIn >= 0.f && g_nav.turnIn < 200.f) || now - g_nav.setAt < 8000));
    need(STORY_, g_mt.ok && g_mt.changedAt && now - g_mt.changedAt < 6000);
    bool low = false;
    for (const auto& m : vhmeter::all()) low = low || m.value < 0.25f;
    need(MOD_METERS_, low);
    static float health = 0.f;
    static ULONGLONG hurtAt = 0;
    if (g_status && g_st.ok) {
        if (g_st.health < health - 0.02f) hurtAt = now;
        health = g_st.health;
        need(STATUS_, low || g_st.health < 0.5f || (g_st.stamina && g_st.staminaV < 0.3f) || (hurtAt && now - hurtAt < 5000));
        need(STATUS_, g_st.health < 0.3f, true);
    }
    need(WANTED_, f.stars > 0, true);
    need(WANTED_, g_wa.witnesses || g_ps.held > 0.f || (g_knows.told() && g_knows.any()));  // what they know stands there without a star, too
    need(WEAPON_, g_wp.info && (g_wp.reloading || (g_wp.size > 0 && g_wp.clip >= 0 && g_wp.clip * 4 <= g_wp.size && f.armed)));
    need(MONEY_, now < g_mo.until);
    need(COMPASS_, g_street.changed && now - g_street.changed < 6500);
    moreNeeds(f.need, f.urgent);
}
void sceneRead(vhscene::Facts& f, ULONGLONG now) {
    f = vhscene::Facts{};
    const char* const s = screen();
    if (::g_open || ::g_arrange) f.menu = true, f.studio = vstudio::g_open || cstudio::g_open || wpstudio::g_open;
    else if (s) (strcmp(s, "shop menu") == 0 ? f.shop : strcmp(s, "front end") == 0 || strcmp(s, "no player yet") == 0 ? f.loading : f.pause) = true;
    else if (!playing()) (sceneRuns() ? f.film : f.loading) = true;
    const bool keeps = rideKeeps();
    f.photo = (g_freecam && !keeps) || g_cleanMode;
    static ULONGLONG foesAt = 0, movedAt = 0;
    static bool foes = false;
    static Vector3 from{}, view{};
    const Ped p = meNow();
    if (f.menu || f.shop || f.loading || f.pause || f.film || !p.valid()) return void((movedAt = now, foes = false));
    f.dead = ENTITY::IS_ENTITY_DEAD(p) != FALSE;
    f.arrested = PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) != FALSE;
    f.dark = ::luaDimNow() > 0.5f && !keeps;
    const int takes = vhpanels::g_notes.takes();
    f.talk = takes == 1, f.call = takes == 2;
    f.phone = vhphoneui::state(p) >= 0 || vhphoneui::g_phone.isOpen();
    f.conversation = conversationUp();
    for (const vhnote::TaskLine& t : vhpanels::g_notes.tasks()) f.prison = f.prison || t.key == "better-life:custody";
    f.mission = missionRuns() == 1;
    f.stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    f.seated = seatedNow();
    f.driver = f.seated && !ridingNow();
    const Vehicle v = carNow();
    f.air = ENTITY::IS_ENTITY_IN_AIR(f.seated && v.valid() ? Entity(v) : Entity(p)) != FALSE;
    f.water = f.seated && v.valid() && ENTITY::IS_ENTITY_IN_WATER(v);
    f.swims = !f.seated && PED::IS_PED_SWIMMING(p);
    f.inside = CAM::IS_FIRST_PERSON_CAMERA_ACTIVE(FALSE, FALSE, FALSE) != FALSE;
    f.armed = WEAPON::IS_PED_ARMED(p, 7) != FALSE;
    const bool acts = PED::IS_PED_SHOOTING(p) || PED::IS_PED_IN_MELEE_COMBAT(p);
    if (now - foesAt >= 700) {
        foesAt = now, foes = false;
        static std::vector<Entity> near_;
        if (!f.seated || !f.stars) nearbyPeopleShared(40.f, 24, &near_);
        else near_.clear();
        for (const Entity& e : near_) foes = foes || PED::IS_PED_IN_COMBAT(Ped(e), p);
        near_.clear();
    }
    f.fight = acts || foes;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE), look = CAM::GET_GAMEPLAY_CAM_ROT(2);
    if (std::fabs(at.x - from.x) + std::fabs(at.y - from.y) > 0.3f || std::fabs(look.x - view.x) + std::fabs(look.z - view.z) > 0.02f || acts || keeps) from = at, view = look, movedAt = now;
    f.still = movedAt ? static_cast<float>(now - movedAt) / 1000.f : 0.f;
    sceneNeeds(f, now);
    if (acts || (f.armed && PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX()))) f.need |= vhscene::bit(vhscene::WEAPON_);
}
// "status, weapon; faint compass; room 5 of 10": what has something to show and may. For the log and the release test.
std::string sceneStands() {
    std::string shown, faint;
    for (int i = 0; i < vhscene::kinds().count; ++i) {
        if (!g_scene.there(i) || !g_scene.level(i)) continue;
        std::string& to = g_scene.level(i) == vhscene::SHOWN ? shown : faint;
        to += (to.empty() ? "" : ", ") + std::string(vhscene::kinds().all[static_cast<size_t>(i)].key);
    }
    std::string s = shown.empty() ? "nothing" : shown;
    if (!faint.empty()) s += "; faint " + faint;
    if (const int most = vhscene::kRoom[g_scene.mode]) s += "; room " + std::to_string(g_scene.room()) + " of " + std::to_string(most);
    return s + (g_scene.newsWait() ? "; news wait" : "");
}
void sceneTick() {  // once a frame, before the displays ask
    static ULONGLONG readAt = 0, last = 0, tellAt = 0;
    static std::string word = "loading", way = "on_foot";
    static int logs = 0;
    const ULONGLONG now = GetTickCount64();
    g_scene.mode = releaseTestRuns() && !g_sceneTest ? vhscene::AS_BEFORE : g_sceneMode;
    g_scene.still = !g_motion;
    bool own = false;
    for (int i = 0; i < kWidgets; ++i) own = own || whenOf(i) == vhscene::WHEN_NEEDED;
    if (g_scene.mode == vhscene::AS_BEFORE && !own && !g_sceneHeard) {
        if (last) g_scene.allThere(), last = 0;  // everything is there again, in full
        return;
    }
    // The displays themselves still ask in every frame whether a menu, a shop or a scene is there: what is read here may be 0.2 s old.
    if (now - readAt >= 200) readAt = now, sceneRead(g_facts, now);
    g_scene.tick(g_facts, last ? static_cast<float>(now - last) / 1000.f : 0.f);
    last = now;
    if (g_scene.changed() && (word != g_scene.word() || way != g_scene.wayWord())) {
        sceneEvent("{\"now\":\"" + std::string(g_scene.word()) + "\",\"was\":\"" + word + "\",\"way\":\"" + g_scene.wayWord() + "\"}");
        word = g_scene.word(), way = g_scene.wayWord(), tellAt = now + 2500;
    }
    if (tellAt && now >= tellAt && logs < 200) {  // when the picture has come to rest
        static const char* const kModeWords[vhscene::kModes] = {"as before", "calm", "little", "everything"};
        tellAt = 0, ++logs;
        logLine(("VINCO: scene: " + word + " (" + way + ", " + kModeWords[g_scene.mode] + "): " + sceneStands()).c_str());
    }
}
}  // namespace vhgs
