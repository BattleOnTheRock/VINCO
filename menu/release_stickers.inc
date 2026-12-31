// Release test, part "stickers" (2026-12-26): the stickers of the game's workshop on a car of the test, on a quiet road. The first car of four whose
// own list has places for them; at up to five places the next sticker goes on, a picture from the outside each time; then out and in again (are they
// still there?), the studio's live picture, one taken off, and all as before. The cars are the test's own: nothing goes into the garage or the save,
// so whether a car you own has them after a load is not asked here. Included by release_test.inc after release_drive.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kStickerPlace = "Workshop" VH_IN "Stickers" VH_IN "Stickers: place";
const char* const kStickerNext = "Workshop" VH_IN "Stickers" VH_IN "+";
const char* const kStickerLast = "Workshop" VH_IN "Stickers" VH_IN "-";
const char* const kStickerOff = "Workshop" VH_IN "Stickers" VH_IN "REMOVE";
const char* const kStickerUndo = "Workshop" VH_IN "Stickers" VH_IN "UNDO";
const char* const kStickerLook = "Workshop" VH_IN "Stickers: live picture";
constexpr int kStickerPlaces_ = 5;
struct StickerTest {
    bool on = false;
    std::vector<std::pair<uint32_t, uint32_t>> put;  // place, part: went on
    std::vector<uint32_t> before;                    // the car's parts, sorted
    int good = 0, bad = 0, places = 0, tried = 0;
} g_stickerTest;
void stickersEnd() {  // however the run ends; the car of the test goes with finish()
    if (!g_stickerTest.on) return;
    g_stickerTest.on = false;
    if (vstudio::g_open) vstudio::close();
    topicCamOff();
    putBack(kStickerPlace);
    putBack("Labs" VH_IN "Experimental features");
}
uint32_t stickerAt(uint32_t place) { return g_car.valid() ? vinco::stickers::onPlace(vhx::stickersOn(g_car), place) : 0; }
void stickerSays(const std::string& what, bool good, const std::string& detail) { ++(good ? g_stickerTest.good : g_stickerTest.bad), result(good ? PASS : FAIL, "Stickers: " + what, detail); }
void addStickerCar(const char* model) {  // another one, when the car so far has no place for them
    add(std::string("stickers: a car with places for them (") + model + ")", 25000, [name = std::string(model)](ULONGLONG t) {
        static bool anew = false;
        if (t == 0) {
            anew = g_car.valid() && vhx::g_stickers.read && vhx::g_stickers.car == g_car && vhx::g_stickers.shelf.empty();
            if (!anew) return g_car.valid();
            luaReadModels();
            uint64_t key = 0;
            for (const auto& [of, is] : g_luaModelByName) if (is.second == lh::VEHICLE && lowerCopy(of) == name) key = is.first;
            if (!key) return line("stickers: the menu has no key for " + name), true;
            TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
            clearAway(g_car);
            g_car = Vehicle{};
            Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 0.5f));
            float turn = ENTITY::GET_ENTITY_HEADING(me());
            groundForCar(&at, &turn);
            if (!spawnVehicle(key, at, turn, &g_car) || !g_car.valid()) return line("stickers: the game gave no " + name), true;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_car, TRUE, TRUE);
            vhdown::setDown(g_car, "vehicle", key, ENTITY::GET_ENTITY_COORDS(me(), FALSE));
        }
        if (!g_car.valid()) return true;
        if (t < 900) return false;
        if (!myVehicle().valid()) return PED::SET_PED_INTO_VEHICLE(me(), g_car, -1), t > 9000;
        return vhx::stickersRead(g_car) || t > 20000;
    });
}
void addStickerPut(int n) {
    static uint32_t place = 0, had = 0;
    add(fmt("stickers: place %d", n + 1), 14000, [n](ULONGLONG t) {
        static int presses = 0;
        static ULONGLONG since = 0;
        if (t == 0) {
            place = had = 0, presses = 0;
            if (!vhx::stickersRead(g_car) || n >= static_cast<int>(vhx::g_stickers.shelf.size())) return true;
            place = vhx::g_stickers.shelf[static_cast<size_t>(n)].place, had = stickerAt(place), ++g_stickerTest.tried;
            vhx::stickerRow();
        }
        if (presses && t - since < 1900) return false;
        const uint32_t has = stickerAt(place);
        if (presses && has && has != had) {
            g_stickerTest.put.emplace_back(place, has);
            stickerSays(vinco::carparts::placeName(place), true, wsVehiclePartName(has) + fmt(" is on after %d presses", presses));
            return true;
        }
        if (presses == 4) return result(LOOK, "Stickers: " + vinco::carparts::placeName(place), "none of four went on"), true;
        // the shelf may have lost a place whose stickers were all refused
        int at = -1;
        for (size_t i = 0; i < vhx::g_stickers.shelf.size(); ++i) if (vhx::g_stickers.shelf[i].place == place) at = static_cast<int>(i);
        if (at < 0) return result(LOOK, "Stickers: " + vinco::carparts::placeName(place), "every one was refused"), true;
        if (!press(kStickerPlace, at) || !press(kStickerNext)) return stickerSays("the rows", false, "a row was not found"), true;
        return ++presses, since = t, false;
    });
    const auto fresh = [] { return place && stickerAt(place) && stickerAt(place) != had; };
    once("stickers: the camera", [fresh] {
        if (!fresh() || !g_car.valid()) return;
        const std::string where = vinco::carparts::placeName(place);
        const bool behind = where.find("ear") != std::string::npos || where.find("poiler") != std::string::npos, side = where.find("ide") != std::string::npos;
        lookFrom(whereIs(g_car), ENTITY::GET_ENTITY_HEADING(g_car) + (behind ? 3.1415927f : side ? 1.5707963f : 0.6f), 5.f, 1.3f, 0.3f, 45.f, 2.6f);
    });
    wait(700, "stickers: the camera");
    shot(fmt("stickers-place-%d", n + 1), fresh);
    once("stickers: the camera goes", topicCamOff);
}
void stickersStillOn(const char* what) {
    int there = 0;
    for (const auto& [place, part] : g_stickerTest.put) there += stickerAt(place) == part;
    if (g_stickerTest.put.empty()) return result(SKIP, std::string("Stickers: ") + what, "none went on");
    stickerSays(what, there == static_cast<int>(g_stickerTest.put.size()), fmt("%d of %zu are on the car", there, g_stickerTest.put.size()));
}
void addStickers() {
    if (rehearsal()) return once("stickers", [] { result(SKIP, "Stickers", "only in the game"); });
    quietPlace();
    once("stickers: begin", [] { g_stickerTest = {}, g_stickerTest.on = true, setMenuOpen(false), press("Labs" VH_IN "Experimental features", 1); });
    takeCar("stickers: into a car", true);
    add("stickers: what this car's list has", 20000, [](ULONGLONG) { return !g_car.valid() || vhx::stickersRead(g_car); });
    for (const char* const model : {"futo", "vigero3", "banshee"}) addStickerCar(model);
    once("stickers: the places", [] {
        StickerTest& s = g_stickerTest;
        s.places = static_cast<int>(vhx::g_stickers.shelf.size());
        if (g_car.valid()) wsPartsOf(g_car, &s.before);
        for (const auto& p : vhx::g_stickers.shelf) line(fmt("stickers: %s (0x%08X): %zu to choose from, on it now 0x%08X", vinco::carparts::placeName(p.place).c_str(), p.place, p.parts.size(), stickerAt(p.place)));
        if (!s.places) result(SKIP, "Stickers", "none of the four cars has a place for them in its own list");
    });
    for (int n = 0; n < kStickerPlaces_; ++n) addStickerPut(n);
    leaveCar(false);
    wait(2500);
    takeCar("stickers: back in", true);
    wait(1000);
    once("stickers: still on", [] { stickersStillOn("still on when you get back in"); });
    once("stickers: the live picture", [] { if (!g_stickerTest.put.empty()) setMenuOpen(true), press(kStickerLook); });
    add("stickers: the studio", 20000, [](ULONGLONG t) { return t > 4000 && (!vstudio::g_open || !vstudio::g_openAt); });  // the first time it sorts the parts of the game
    wait(1200);
    shot("stickers-studio", [] { return vstudio::g_open; });
    once("stickers: the studio closes", [] {
        if (!g_stickerTest.put.empty()) stickerSays("the live picture", vstudio::g_open && !vstudio::g_openAt, "the studio is open with the list of this place");
        if (vstudio::g_open) vstudio::close();
        setMenuOpen(false);
    });
    wait(1000);
    once("stickers: one off", [] {
        if (g_stickerTest.put.empty()) return;
        const uint32_t place = g_stickerTest.put.back().first;
        for (size_t i = 0; i < vhx::g_stickers.shelf.size(); ++i) if (vhx::g_stickers.shelf[i].place == place) press(kStickerPlace, static_cast<int>(i));
        press(kStickerOff);
    });
    wait(1500);
    once("stickers: is it off", [] {
        if (g_stickerTest.put.empty()) return;
        const auto [place, part] = g_stickerTest.put.back();
        const uint32_t has = stickerAt(place);
        stickerSays("taken off", has != part, wsVehiclePartName(has) + " is there now");
        press(kStickerLast);  // the last one of the place, from the other end
    });
    wait(2200);
    once("stickers: the one before", [] {
        if (g_stickerTest.put.empty()) return;
        const uint32_t has = stickerAt(g_stickerTest.put.back().first);
        result(has ? PASS : LOOK, "Stickers: the button -", wsVehiclePartName(has) + " is there now");
        press(kStickerUndo);
    });
    wait(1800);
    once("stickers: end", [] {
        const StickerTest s = g_stickerTest;
        std::vector<uint32_t> now;
        if (!s.put.empty() && g_car.valid() && !s.before.empty()) {
            const bool read = wsPartsOf(g_car, &now);
            stickerSays("as before", read && now == s.before, fmt("%zu parts before, %zu now", s.before.size(), now.size()));
        }
        const StickerTest end = g_stickerTest;
        stickersEnd();
        const char* const answer = end.bad ? "no" : !end.put.empty() ? "yes" : "open";
        line(fmt("measure: M%d %s %d places on this car, %d tried, %zu stickers went on, %d steps right, %d not; the pictures stickers-place-1 to 5 show whether they can be seen", g_round.now ? g_round.now : 417, answer,
                 end.places, end.tried, end.put.size(), end.good, end.bad));
        g_menuHow = answer[0] == 'o' ? "skipped" : "answered";
    });
    leaveCar(true);
}
}  // namespace vhrt
#undef VH_IN
