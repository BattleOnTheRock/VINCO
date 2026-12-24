// Release test, part "showcase" (2026-12-22): the pictures for the gallery, taken in the game without the test's banner. Good
// light, open sky, a tidy screen, nobody gets hurt. It checks nothing but whether each scene stood when its picture was taken.
// The files are called NNN-showcase-<slug>.jpg; tools/make_gallery.py --game-shots finds them by the slug and puts them into the
// gallery in place of older pictures. The studios are in release_studio_pics.inc (word studiopics), the topics in release_topics.inc. Everything it changes is put back: sky, clock, widgets, clothes, cars, people.
// Included by release_test.inc after release_new.inc, whose helpers it uses.
namespace vhrt {
#define VH_IN " \xE2\x80\xBA "

// A paved, open car park with the skyline behind it. Four test runs began here on 2026-12-22: solid ground, no roof.
constexpr float kShowX = -662.4f, kShowY = 315.7f, kShowZ = 3.0f;
struct Showcase { bool set = false, body = false, frozen = false, rest = false; int ask = 0, note = 0, look = 0, tab = 0; } g_show;

void showSky(int hour, int minute, int weather) {  // 0 sunny, 1 clear, 3 mixed
    g_wish.nature.skyStays = true, g_wish.nature.sky = weather, setWeather(weather);
    CLOCK::SET_CLOCK_TIME(hour, minute, 0, FALSE);
    CLOCK::PAUSE_CLOCK(TRUE, FALSE);
}
void showBody() {
    if (!g_show.body) return;
    g_show.body = false;
    for (int i = 0; i < cstudio::kBodyRows; ++i) cstudio::setBody(i, g_bodyWas[i]);
}
void topicsEnd();
void studioPicsEnd();
void showcaseEnd() {  // also after a stop in the middle: finish() calls it before rowsEnd
    topicsEnd();
    studioPicsEnd();
    if (!g_show.set) return;
    g_show.set = false;
    if (g_show.ask) vhpanels::close(g_show.ask);
    if (::g_arrange) arrangeEnd(false);
    showBody();
    closeStudios();
    istudio::g_live = false;
    boost(0.f);
    vhpanels::g_cards = g_show.note, vhpanels::g_show = g_show.look, g_miniTab = g_show.tab;
    setPanelStyle(g_home.panel);
    setMenuOpen(false);
    g_wish.clock.stands = g_show.frozen;
    CLOCK::PAUSE_CLOCK(g_show.frozen ? TRUE : FALSE, FALSE);
    skyBack();
    g_modsRest = g_show.rest;
}
// One picture, once the notes of what was just done have gone. fine: what must be so, else the scene is left out.
void showShot(const std::string& slug, std::function<bool()> fine = nullptr, bool notesGo = true) {
    // all in one step: between two steps the banner is back for a moment, and it stood in seven pictures of 2026-12-22
    add("showcase: " + slug, 22000, [slug, fine, notesGo](ULONGLONG t) {
        static ULONGLONG from = 0;
        static int step = 1, shots = 0;
        g_quiet = true;
        if (t == 0) from = 0, step = 1;
        if (!from) {
            if (t < 700 || (notesGo && t < 11000 && !vhpanels::g_notes.idle())) return false;
            if (fine && !fine()) return t > 5000 && (result(SKIP, "Showcase: " + slug, "the scene did not stand, no picture"), true);
            from = t, shots = g_shotNo;
        }
        if (!snap("showcase-" + slug, t - from, step)) return false;
        result(g_shotNo > shots ? LOOK : SKIP, "Showcase: " + slug, g_shotNo > shots ? "a picture was taken" : "no picture: the game was not in front");
        return true;
    });
}
#include "release_topics.inc"
bool carGood() { return myVehicle().valid() && carLies(myVehicle()).empty(); }
// The car from behind at an angle, from the side the light falls on: at 16:40 the camera looked into the sun and the picture was
// far too bright (2026-12-22).
void carLook() {
    if (!myVehicle().valid()) return;
    const float h = ENTITY::GET_ENTITY_HEADING(myVehicle());
    const auto off = [h](float turn) { return std::fabs(std::remainder(h + turn - g_topic.sun, 6.2831853f)); };
    viewAhead(off(0.9f) > off(-0.9f) ? 0.9f : -0.9f);
}
void showWidgets() {  // you sit in the test car
    once("showcase: widgets", [] {
        showSky(17, 30, 1);
        carLook();
        press("View" VH_IN "Speedometer", 1), press("View" VH_IN "Status widget", 1), press("View" VH_IN "Compass widget", 1), press("View" VH_IN "Weather widget", 1);
        press("View" VH_IN "Money widget", 0), press("View" VH_IN "Rear-view widget", 0), press("View" VH_IN "Weapon widget", 0);  // no balance of yours in a public picture
        press("View" VH_IN "Skin for all widgets", 1);
    });
    wait(3000, "showcase: the light changes");
    showShot("widgets-city", carGood);
    // the Police Brigade from the garage page, in front of the car
    add("showcase: a service vehicle", 9000, [](ULONGLONG t) {
        const char* const list = "Garage" VH_IN "Police and service version" VH_IN "Police & service version";
        if (t == 0) {
            press("View" VH_IN "Skin for all widgets", 0);
            for (int i = 0; i < optionsOf(list); ++i) if (optionOf(list, i).find("Brigade") != std::string::npos) press(list, i);
        }
        if (t < 1500) return false;
        if (!g_phase) g_phase = 1, press("Garage" VH_IN "Police and service version" VH_IN "SPAWN");
        return t > 6500;
    });
    showShot("spawned-vehicle", [] { return spawnedNow() > 0.5 && carGood(); });
    once("showcase: it goes", [] { putBack("Garage" VH_IN "Police and service version" VH_IN "Police & service version"); clearSpawned(); });
    // the evening
    once("showcase: evening", [] { showSky(19, 10, 1); press("View" VH_IN "Skin for all widgets", 5); });
    wait(4000, "showcase: the light changes");
    showShot("evening", carGood);
    once("showcase: afternoon", [] { showSky(17, 30, 1); press("View" VH_IN "Skin for all widgets", 0); });
    wait(3000, "showcase: the light changes");
    // reversing camera: the picture has to be taken while the car rolls back
    add("showcase: reversing camera", 14000, [](ULONGLONG t) {
        static ULONGLONG pushed = 0, shotAt = 0;
        static int step = 0, shots = 0;
        g_quiet = true;
        if (t == 0) {
            pushed = shotAt = 0, step = 0;
            if (const std::string why = carLies(myVehicle()); !why.empty()) return result(SKIP, "Showcase: reversing-camera", "the test car: " + why), true;
            const Vector3 c = ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE), n = ENTITY::GET_ENTITY_FORWARD_VECTOR(myVehicle());
            if (ray(vec(c.x - n.x * 3.2f, c.y - n.y * 3.2f, c.z), vec(c.x - n.x * 12.f, c.y - n.y * 12.f, c.z)).any)  // something behind: the other way round
                ENTITY::SET_ENTITY_HEADING(myVehicle(), ENTITY::GET_ENTITY_HEADING(myVehicle()) + kHalfTurn);
            press("View" VH_IN "Reversing camera", 1);
        }
        if (t < 800) return false;
        if (t >= pushed) pushed = t + 60, VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), -1.6f, FALSE);
        if (!step) {
            const bool on = vhgs::g_rearHandle >= 0 && CAM::IS_CAM_RENDERING(vhgs::g_rearHandle);
            if (!on && t < 5000) return false;
            if (!on) return result(SKIP, "Showcase: reversing-camera", "the camera did not come"), true;
            if (t < 2600) return false;
            step = 1, shotAt = t, shots = g_shotNo;
        }
        if (!snap("showcase-reversing-camera", t - shotAt, step)) return false;
        result(g_shotNo > shots ? LOOK : SKIP, "Showcase: reversing-camera", g_shotNo > shots ? "a picture was taken" : "no picture: the game was not in front");
        return true;
    });
    once("showcase: reversing camera", [] { boost(0.f); putBack("View" VH_IN "Reversing camera"); carLook(); });
    wait(1200);
    // arranging: the widgets with their frames
    once("showcase: arranging", [] { setMenuOpen(true); arrangeStart(); });
    wait(1200);
    showShot("arrange", [] { return ::g_arrange; });
    once("showcase: arranging", [] { arrangeEnd(false); setMenuOpen(false); });
    wait(600);
    // the full menu, the mod library, then the mini bar on its page for the car
    once("showcase: the menu", [] { setPanelStyle(0); setMenuOpen(true); selectMenuPage(ME_VIEW_P); });
    wait(1200);
    showShot("menu-open", []() -> bool { return g_open; });
    once("showcase: mod library", [] { selectMenuPage(MODS_LIBRARY_P); });
    wait(1500);
    showShot("mod-library", []() -> bool { return g_open; });
    once("showcase: mini bar", [] { setMenuOpen(false); setPanelStyle(1); g_miniTab = 2; setMenuOpen(true); });
    wait(1200);
    showShot("mini-bar", [] { return g_open && carGood(); });
    once("showcase: mini bar", [] { setMenuOpen(false); setPanelStyle(g_home.panel); });
    leaveCar(true);
}
void talkPlaces() {  // you and the stranger, six metres beside the place where the car stood
    if (!needPed().empty()) return;
    const float h = g_topic.sun + kHalfTurn;  // you look away from the light, it falls on the other's face
    const Vector3 at = along(g_topic.at, g_topic.sun, 6.f);
    standAt(me(), at, h);
    viewAhead();
    ENTITY::SET_ENTITY_INVINCIBLE(g_person, TRUE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_person, TRUE);
    standAt(g_person, along(at, h, 2.4f, 0.6f), h + kHalfTurn);
}
void askHungry() {
    if (!needPed().empty()) return;
    if (g_show.ask) vhpanels::close(g_show.ask);
    vhnote::Ask a;
    a.kind = vhnote::TALK, a.name = "Hungry stranger", a.text = "\"Could you spare something to eat?\"", a.level = 3;
    a.options = {{"yes", "Buy a meal", "$15", "", false}, {"rob", "Take their money", "", "", true}, {"no", "Not today", "", "", false}};
    g_show.ask = vhpanels::ask(std::move(a), g_person);
}
// Does the question stand? If not, the log says what is in its way, and everybody goes back to their places and it is asked again.
// On 2026-12-22 the deleted test car came back between the two and pushed them apart: a question ends when the other is 14 m away.
bool talkStands() {
    static ULONGLONG next = 0;
    if (needPed().empty() && vhpanels::g_notes.current() != nullptr) return true;
    const ULONGLONG now = clockNow();
    if (now < next) return false;
    next = now + 1600;
    const bool there_ = needPed().empty();
    line(fmt("showcase: no question: person there %d, dead %d, %.1f m away; menu %d, arranging %d, clean %d, a game screen %d, playing %d, you sit in a car %d, waiting %d", there_,
             there_ && ENTITY::IS_ENTITY_DEAD(g_person), metresTo(g_person), ::g_open.load(), ::g_arrange, g_cleanMode, vhgs::screen() != 0, vhgs::playing(), myVehicle().valid(), vhpanels::g_notes.nextWaiting()));
    if (there_ && !ENTITY::IS_ENTITY_DEAD(g_person)) talkPlaces(), askHungry();
    return false;
}
void showPanels() {
    takePerson();
    once("showcase: somebody to talk to", talkPlaces);
    wait(2500);
    once("showcase: feet on the ground", [] { if (needPed().empty()) feetDown(g_person, g_topic.sun), feetDown(me(), g_topic.sun + kHalfTurn); });
    wait(1000);
    once("showcase: a question", askHungry);
    wait(1200);
    showShot("talk", talkStands, false);
    once("showcase: a call", [] {
        if (g_show.ask) vhpanels::close(g_show.ask);
        vhnote::Ask a;
        a.kind = vhnote::CALL, a.name = "Kim", a.text = "Do you have time? We could meet.", a.yes = "Let's meet", a.no = "Not today", a.seconds = 12.f;
        g_show.ask = vhpanels::ask(std::move(a), Ped{});
    });
    wait(1500);
    showShot("call", [] { return vhpanels::g_notes.current() != nullptr; }, false);
    once("showcase: notifications", [] {
        if (g_show.ask) vhpanels::close(g_show.ask), g_show.ask = 0;
        vhnote::Note n;
        n.title = "Wages", n.text = "Your shift is over", n.amount = "+ $250";
        vhpanels::push(n);
        n = {};
        n.kind = vhnote::ALARM, n.title = "Your body", n.text = "You are thirsty: drink something";
        vhpanels::push(n);
    });
    add("showcase: a job line", 2500, [](ULONGLONG t) {
        vhnote::TaskLine l;
        l.key = "show:line", l.left = "Parcel 1 of 3", l.mid = "1:24", l.right = "$120", l.progress = 0.6f;
        vhpanels::g_notes.task(l);
        return t > 900;
    });
    showShot("notifications", [] { return !vhpanels::g_notes.idle(); }, false);
}
#include "release_studio_pics.inc"
void addShowcase() {  // the studios, at most seven minutes; 11 scenes, about three; the topics, at most twelve
    if (rehearsal()) line("showcase: a rehearsal, no pictures");
    once("showcase: begin", [] {
        setMenuOpen(false);
        rowsBegin();
        skyKeep();
        keepDesigns(false);
        g_show = {true, false, g_wish.clock.stands, g_modsRest, 0, vhpanels::g_cards, vhpanels::g_show, g_miniTab};
        g_modsRest = true;  // the mods stand still: none of their lines and people in the pictures
        vhpanels::g_cards = 0, vhpanels::g_show = 0;
        dropStars();
        showSky(16, 40, 1);
        press("View" VH_IN "Money widget", 0);
    });
    const bool all = !g_onlyTopics;
    if (all || g_alsoStudios) addStudioPics();
    if (all) {
        openCar();  // the studios' car; a new one when that scene was left out
        showWidgets();
        showPanels();
    } else if (g_alsoStudios) leaveCar(true);
    if (all || !g_noTopics) addTopics();
    once("showcase: end", [] { showcaseEnd(); rowsEnd(); keepDesigns(true); });
}
#undef VH_IN
}  // namespace vhrt
