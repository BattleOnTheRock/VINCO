// Release test, parts "carpictures", "paintkinds" and "carmirror" (2026-12-27). Included by release_test.inc after release_dualsense.inc.
//
// carpictures: does each car get its own picture, and the right one? Two cars of one model, one red and one blue; then the red one is painted
// green, the blue one black and then white; then a motorbike and a lorry. Each time you sit in it, get out and stand some metres away, and the
// menu does what it does for a player: car_pictures.inc finds the moment by itself. The pictures lie in the folder of the run under the names of
// the cars, for an eye; roughly the paint is looked at too, for on 2026-12-28 the parts were on the car and it stayed silver: its kind of paint
// hid them, so one that shows the colour goes on first. Counted: whose picture it is, whether an old one stays until there is a new one and counts as old meanwhile, how long it
// took, and the longest pause between two pictures of the game with the copy and without it. That number decides whether the row may be on from
// the start. No car of yours is asked about; the pictures of the test leave the list at the end.
//
// carmirror: a measurement for later, no function. Can the game's own mirror picture show a parked car from the front, with a camera beside it,
// while the view on the screen looks elsewhere? And does the game still draw it when the glass is tiny, or behind the camera? Only then a picture
// could be made without anybody seeing it. An own copy of a car and an own glass, both gone afterwards; by its name alone, for the mirror phase is
// not proven. Under two minutes.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
// ---- the pauses between two pictures of the game
struct Pauses {
    double most[2] = {}, sum[2] = {};  // ms: without, with
    int many[2] = {};
    long long last = 0;
    void look(bool with) {
        LARGE_INTEGER per;
        QueryPerformanceFrequency(&per);
        const long long now = fineClock();
        if (last) {
            const double ms = 1000.0 * static_cast<double>(now - last) / static_cast<double>(per.QuadPart);
            most[with] = std::max(most[with], ms), sum[with] += ms, ++many[with];
        }
        last = now;
    }
    void rest() { last = 0; }  // a step that waits for the game says nothing
    double mean(int with) const { return many[with] ? sum[with] / many[with] : 0.0; }
};

// ---- carpictures
constexpr uint64_t kPicSaloon = 0x17E47FD641C94862ull, kPicBike = 0x10D323D555AC74DBull, kPicLorry = 0x2E5F37F8732E594Full;  // sultan, sanchez, mule
struct PaintWish { const char* name; int r, g, b; uint32_t part; double off; };
struct CarPicTest {
    bool on = false, rest = false, ownKind = false;  // ownKind: the saloon keeps the kind of paint it came with, and no picture is judged
    Vehicle cars[2];
    Vector3 from{};  // the middle of the free ground, between the two cars
    PaintWish paints[5] = {{"red", 170, 15, 15, 0, 1e9}, {"blue", 15, 40, 160, 0, 1e9}, {"green", 15, 110, 35, 0, 1e9}, {"black", 6, 6, 6, 0, 1e9}, {"white", 245, 245, 245, 0, 1e9}};
    int wears[2] = {-1, -1};  // which of the paints each of the two has to show
    size_t looked = 0;
    int asked = 0, good = 0, bad = 0;
    unsigned slowest = 0;
    Pauses pauses;
} g_carPic;
const char* const kCarPicRow = "Garage" VH_IN "Pictures of your cars";
const char* const kCarPicHud = "View" VH_IN "Hide the game's HUD";
vinco::carpics::Owner carPicOwner(int car) { return vinco::carpics::modCar("release test", std::to_string(car + 1)); }  // 0 and 1 the saloons, 2 the motorbike, 3 the lorry
// The parts in the places for paint, with the names and colours the game has for them.
std::vector<uint32_t> paintsOn(const Vehicle& v) {
    vinco::carcare::Parts all;
    std::vector<uint32_t> out;
    if (vinco::carcare::partsOf(v, all))
        for (const uint32_t part : all) if (vinco::carparts::groupOf(vinco::carcare::placeOf(part)) == vinco::carparts::Group::paint) out.push_back(part);
    return out;
}
std::string paintWord(uint32_t part) {
    const uint32_t rgb = wsPaintOf(part);
    return fmt("place 0x%08X: 0x%08X \"", vinco::carcare::placeOf(part), part) + vinco::carparts::name(part) + "\"" + (rgb ? fmt(" #%06X", rgb & 0xFFFFFFu) : std::string());
}
void paintLine(const Vehicle& v, const std::string& when) {
    std::string all;
    for (const uint32_t part : paintsOn(v)) all += (all.empty() ? "" : "; ") + paintWord(part);
    line("car pictures: paint " + when + ": " + (all.empty() ? "no part in a place for paint" : all));
}
bool carPicCar(const Entity& e) { return e.valid() && (e == g_carPic.cars[0] || e == g_carPic.cars[1]); }
void carPicEnd() {  // however the run ends
    CarPicTest& c = g_carPic;
    if (!c.on) return;
    c.on = false;
    vhcarpics::g_testShoots = false;
    putBack(kCarPicHud);
    for (int i = 0; i < 4; ++i) vhcarpics::forgotten(carPicOwner(i));
    if (me().valid() && carPicCar(myVehicle())) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
    for (Vehicle& v : c.cars) clearAway(v);
    g_modsRest = c.rest;
    putBack(kCarPicRow);
    putBack("Labs" VH_IN "Experimental features");
}
void addPicCar(int slot, uint64_t model, const char* name) {
    add(std::string("car pictures: ") + name, 15000, [=](ULONGLONG t) {
        static bool looked = false;
        Vehicle& v = g_carPic.cars[slot];
        if (!g_carPic.on) return true;
        if (t == 0) {
            looked = false;
            clearAway(v);
            Vector3 at{};
            float turn = 0.f;
            if (!groundForCar(&at, &turn)) return line("car pictures: no free ground"), true;
            g_carPic.from = vec(at.x + std::sin(turn) * 7.f, at.y - std::cos(turn) * 7.f, at.z);
            if (slot) at = vec(at.x + std::sin(turn) * 14.f, at.y - std::cos(turn) * 14.f, at.z);  // the second one on the other side of you
            if (!spawnVehicle(model, at, turn + (slot ? -0.7f : 2.4f), &v) || !v.valid()) return v = Vehicle{}, line(std::string("car pictures: the game gave no ") + name), true;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE);
        }
        if (t <= 2000) return false;
        g_carPic.wears[slot] = -1;
        if (!g_carPic.cars[slot].valid()) return true;
        if (!std::exchange(looked, true)) {  // the saloon comes with a kind of paint that may hide every colour (2026-12-28): one that shows it first, or the pictures prove nothing
            paintLine(g_carPic.cars[slot], std::string("of ") + name + " as it came");
            if (model == kPicSaloon && !g_carPic.ownKind) vinco::carcare::put(g_carPic.cars[slot], paintkinds::kClear);
        }
        if (t <= 2600) return false;
        vinco::carcare::Parts on;
        if (model == kPicSaloon) line(fmt("car pictures: the kind of paint that shows the colour is on: %s", vinco::carcare::partsOf(g_carPic.cars[slot], on) && vinco::carcare::holds(on, paintkinds::kClear) ? "yes" : "NO"));
        return true;
    });
}
// Only the car of the picture is there. You stand up to 21 m from it, and that is where the other one waits: the camera stood against it.
void onlyPicCar(int slot) {
    for (int i = 0; i < 2; ++i) {
        const Vehicle v = g_carPic.cars[i];
        if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
        const BOOL shown = i == slot;
        if (!shown) ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
        ENTITY::SET_ENTITY_VISIBLE(v, shown), ENTITY::SET_ENTITY_COLLISION(v, shown, shown, FALSE);
        if (shown) ENTITY::FREEZE_ENTITY_POSITION(v, FALSE);
    }
}
// PAINT: one of the five, -1 as it came. CAR: whose picture it is. BACK: first you go 60 m away, where the menu gives up, and then come back to it.
void addPicOf(int slot, int car, int paint, const std::string& name, bool back = false) {
    static ULONGLONG from = 0;
    static vinco::carpics::Stand stand;
    static uint32_t before = 0;
    static int taken = 0, tries = 0;
    static bool ready = false, wasOld = false, looks = false, seen = false;
    const std::string title = "Pictures of your cars: " + name;
    add("car pictures: in " + name, 9000, [=](ULONGLONG t) {
        const Vehicle v = g_carPic.cars[slot];
        if (t == 0) {
            ready = false;
            if (!g_carPic.on || !v.valid()) return true;
            onlyPicCar(slot);
            if (back) vhcarpics::forgotten(carPicOwner(car));
            const auto* was = vhcarpics::g_book.find(carPicOwner(car));
            before = was ? was->number : 0;
            taken = vhcarpics::g_taken, wasOld = false;  // from here on: the door may be shut and the picture made while you still stand beside it
            vhcarpics::link(v, carPicOwner(car), 0);
            if (paint >= 0 && g_carPic.paints[paint].part) vinco::carcare::put(v, g_carPic.paints[paint].part), g_carPic.wears[slot] = paint;
        }
        if (!(myVehicle() == v) && t < 7000) return PED::SET_PED_INTO_VEHICLE(me(), v, -1), false;
        if (t < 2500) return false;  // the paint shows one picture later, and the menu notes that you sit in it
        ready = myVehicle() == v;
        vinco::carcare::Parts parts;
        if (paint >= 0 && (!vinco::carcare::partsOf(v, parts) || !vinco::carcare::holds(parts, g_carPic.paints[paint].part))) line("car pictures: the paint did not go on: " + name);
        if (paint >= 0) paintLine(v, "on " + name + fmt(" (%s was put on)", g_carPic.paints[paint].name));
        return true;
    });
    // As a player gets out: with the task, and you stay until the door is shut. Without that, on 2026-12-28, you were gone and it stood open.
    add("car pictures: out of " + name, 22000, [=](ULONGLONG t) {
        static ULONGLONG outAt = 0, openAt = 0;
        if (t == 0) outAt = openAt = 0;
        const Vehicle v = g_carPic.cars[slot];
        if (!ready || !v.valid()) return true;
        if (t == 0) return TASK::TASK_LEAVE_ANY_VEHICLE(me(), 0, 0), false;
        if (t < 8000 ? myVehicle().valid() : !outOfTheCar(t - 8000)) return false;
        if (!outAt) outAt = t;
        wasOld |= vhcarpics::newLook(carPicOwner(car), ENTITY::GET_ENTITY_MODEL(v));
        const bool open = vhcarpics::doorOpen(v);
        if (open) openAt = t;
        if (t - outAt < (open ? 7000u : 1500u) || (!open && openAt && t - openAt < 700)) return false;
        line(fmt("car pictures: out of it after %.1f s%s; ", static_cast<double>(outAt) / 1000.0, outAt < 8000 ? "" : ", not by the task") +
             (open ? std::string("a door still stands open 7 s later") : openAt ? fmt("the door was shut %.1f s later", static_cast<double>(openAt - outAt) / 1000.0) : std::string("no door was seen open")));
        return true;
    });
    add("car pictures: " + name, 40000, [=](ULONGLONG t) {
        CarPicTest& c = g_carPic;
        const Vehicle v = c.cars[slot];
        if (!ready || !v.valid()) return result(SKIP, title, "no car, or you did not get in"), true;
        if (t == 0) from = 0, tries = 0, looks = seen = false, ++c.asked, c.pauses.rest();
        g_quiet = true;
        if (back && t < 4000) {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
            const float dx = c.from.x - at.x, dy = c.from.y - at.y, far_ = std::max(1.f, std::sqrt(dx * dx + dy * dy));
            Vector3 to = vec(at.x + dx / far_ * 60.f, at.y + dy / far_ * 60.f, c.from.z);
            if (float z = 0.f; groundZ(to, &z) && std::fabs(z + 1.f - c.from.z) < 8.f) to.z = z + 1.f;
            if (t == 0) placeAt(me(), to);
            return false;
        }
        c.pauses.look(vhcarpics::g_shot.on);
        wasOld |= vhcarpics::newLook(carPicOwner(car), ENTITY::GET_ENTITY_MODEL(v));
        if (vhcarpics::g_taken > taken) {
            const auto* now = vhcarpics::g_book.find(carPicOwner(car));
            const auto* other = vhcarpics::g_book.find(carPicOwner(car == 0 ? 1 : 0));
            const bool own = now && now->number != before && !now->old && !(other && other->number == now->number), look = !(own && other && car < 2 && other->look == now->look);
            const bool stale = !before || wasOld;
            std::string file = "car-" + name + ".jpg";
            std::replace(file.begin(), file.end(), ' ', '-');
            std::error_code ec;
            if (now) std::filesystem::copy_file(vhcarpics::pathOf(now->number), g_folder / file, std::filesystem::copy_options::overwrite_existing, ec);
            line("PICTURE " + file + " - the picture of " + name), g_stations.push_back({"car picture: " + name, file});
            const auto& s = vhcarpics::g_shot;
            c.slowest = std::max(c.slowest, s.doneAfter);
            const int wears = car < 2 ? c.wears[slot] : -1;
            const bool shows = wears < 0 || c.ownKind || vinco::carpics::looksLike(s.doors, static_cast<vinco::carpics::Paint>(wears));
            const bool good = own && look && stale && shows;
            ++(good ? c.good : c.bad);
            result(good ? PASS : FAIL, title, fmt("after %.1f s, try %d; %s%s%s; the old one counted as old %d; light %d to %d", static_cast<double>(t) / 1000.0, tries, own ? "a picture of its own" : "not its own",
                   look ? "" : ", the same look as the other car", before ? ", there was one before" : "", wasOld, s.lit.low, s.lit.high) +
                   (wears < 0 ? std::string() : fmt("; its doors are %d %d %d: %s%s", s.doors.r, s.doors.g, s.doors.b, shows ? "" : "NOT ", c.paints[wears].name)));
            return true;
        }
        if (t > 34000) {
            ++c.bad;
            result(FAIL, title, fmt("none after 34 s; it waits for: %s; the last line: ", *vhcarpics::g_auto.last ? vhcarpics::g_auto.last : "nothing said") + vhcarpics::g_said);
            return true;
        }
        // The camera takes its new direction only some 60 ms after you were turned (measured, question 350). Asked for in the same moment it looked where
        // the try before had looked: the car stood to the right of you when the test wanted it on the left.
        if (tries && !looks && t - from >= 300) viewAhead(), looks = true, c.pauses.rest();
        if (vhcarpics::g_shot.on) return false;
        if (tries && t - from < 1500) return false;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
        const vhcarpics::Frame f = vhcarpics::frameOf(ENTITY::GET_ENTITY_MODEL(v));
        if (tries && !seen) {  // does the car lie free from here? If not, the next stand follows from where it lies
            const auto piece = vhcarpics::pieceOf(v, f, true);
            RECT r{};
            GetClientRect(GetForegroundWindow(), &r);
            seen = piece.cut == vinco::carpics::Cut::ok;
            line(fmt("car pictures: try %d: %s%s%s; the car at %.0f, %.0f wide, of %ld", tries, vinco::carpics::wordOf(piece.cut), piece.cut == vinco::carpics::Cut::covered ? ": " : "",
                     piece.cut == vinco::carpics::Cut::covered ? vhcarpics::g_over.name.c_str() : "", piece.car.x, piece.car.w, r.right));
            if (!seen) stand = vinco::carpics::standAfter(stand, piece, static_cast<float>(r.right), tries);
        }
        if (seen && t - from < 6000) return false;  // it does: the menu has time for its picture
        if (!tries) stand = vinco::carpics::standFor(f.ok ? f.hi.y - f.lo.y : 4.6f);
        else if (seen) {  // free, and still none: nearer. Further away the lorry of 2026-12-28 only became too small
            line(fmt("car pictures: try %d: free, and no picture all the same; the menu waits for: %s", tries, *vhcarpics::g_auto.last ? vhcarpics::g_auto.last : "nothing said"));
            stand.metres = vinco::carpics::nearer(stand.metres, f.ok ? f.hi.y - f.lo.y : 4.6f);
        }
        from = t;
        // Over the free ground, on its height. It was the height of the round's own ground before, two metres above this one: you came down crouching.
        const float dx = c.from.x - at.x, dy = c.from.y - at.y, far_ = std::max(1.f, std::sqrt(dx * dx + dy * dy));
        Vector3 to = vec(at.x + dx / far_ * stand.metres, at.y + dy / far_ * stand.metres, c.from.z);
        if (float z = 0.f; groundZ(to, &z) && std::fabs(z + 1.f - c.from.z) < 4.f) to.z = z + 1.f;
        placeAt(me(), to);
        ENTITY::SET_ENTITY_HEADING(me(), std::atan2(dx, -dy) + stand.aside);  // towards the car, and a little aside
        line(fmt("car pictures: try %d: %.1f m from it, %.2f past it, the ground %.1f above the middle", tries + 1, stand.metres, stand.aside, to.z - c.from.z));
        looks = seen = false, ++tries, c.pauses.rest();
        return false;
    });
}
// Question 754: which kinds of paint let the colour be seen? You still stand before the green car. All kinds of its own list go on one after the other
// and the doors are looked at; every twentieth time the known one, so that a change of the light is seen. Of each kind the bytes the game has for
// it are written down: perhaps one of them says the same. The answers go into paint_kinds.h.
std::string bytesOf(uint32_t part) {
    const auto& memory = vinco::goods::memory();
    uint8_t inside[0x60] = {};
    uint64_t info = 0;
    const uint64_t record = vinco::carparts::record(part);
    if (!record || !memory.copy(record + 0x10, &info, sizeof info) || !info || !memory.copy(info, inside, sizeof inside)) return "cannot be read";
    std::string out;
    for (size_t i = 0; i < sizeof inside; ++i) out += fmt(i && i % 4 == 0 ? " %02X" : "%02X", inside[i]);
    return out;
}
void addKindTrials() {
    static std::vector<uint32_t> kinds;
    static size_t at = 0;
    static int part = 0, control = 0, wrong = 0, asked = 0;
    static ULONGLONG from = 0;
    static std::string seen, hidden, falls, refused;
    add("paint kinds: one after the other", 320000, [](ULONGLONG t) {
        CarPicTest& c = g_carPic;
        const Vehicle v = c.cars[0];
        const uint32_t green = c.paints[2].part;
        const char* const title = "Which kinds of paint let the colour be seen";
        if (t == 0) kinds.clear(), at = 0, part = control = wrong = asked = 0, from = 0, seen.clear(), hidden.clear(), falls.clear(), refused.clear();
        if (!c.on || !v.valid() || c.wears[0] != 2 || !green) return result(SKIP, title, "the green car is not there"), g_menuHow = "skipped", true;
        g_quiet = true;
        if (kinds.empty()) {
            const auto own = vinco::carparts::fitting(vinco::carcare::goodsOf(v).number);
            if (own.empty() && t < 8000) return false;  // it is read in the next ticks
            for (const uint32_t p : own) {
                if (vinco::carcare::placeOf(p) != paintkinds::kKindPlace) continue;
                if (kinds.size() % 20 == 0) kinds.push_back(paintkinds::kClear);
                kinds.push_back(p);
            }
            // Those that hid it on 2026-12-28 at 07:42 once more, now that the car was painted anew: do they still?
            for (const paintkinds::Kind& k : paintkinds::kMeasured) if (k.colour == paintkinds::Colour::sometimes && std::find(own.begin(), own.end(), k.part) != own.end()) kinds.push_back(k.part);
            kinds.push_back(paintkinds::kClear);
            line(fmt("paint kinds: %zu trials", kinds.size()));
        }
        const bool over = at >= kinds.size();
        if (over || (t > 310000 && part == 0)) {
            line("paint kinds: seen:" + seen), line("paint kinds: hidden:" + hidden), line("paint kinds: the colour falls off:" + falls), line("paint kinds: did not go on:" + refused);
            const bool good = over && control && !wrong;
            const std::string all = fmt("%d of %zu trials; the known one was green in %d of %d looks", asked, kinds.size(), control - wrong, control);
            result(good ? PASS : LOOK, title, all);
            line(fmt("measure: M%d %s ", g_round.now, good ? "yes" : "open") + all);
            g_menuHow = good ? "answered" : "unclear";
            return true;
        }
        const uint32_t kind = kinds[at];
        if (part == 0) {
            if (g_shotBusy || vhcarpics::g_shot.on) return false;
            vinco::carcare::put(v, kind);
            return from = t, part = 1, false;
        }
        if (part == 1) {
            if (t - from < 1500 || vhcarpics::g_shot.on) return false;
            const auto piece = vhcarpics::pieceOf(v, vhcarpics::frameOf(ENTITY::GET_ENTITY_MODEL(v)), true);
            RECT r{};
            GetClientRect(GetForegroundWindow(), &r);
            if (piece.cut == vinco::carpics::Cut::away || r.right < 1 || r.bottom < 1) return result(SKIP, title, "the car is not in the picture"), g_menuHow = "skipped", true;
            const auto doors = vinco::carpics::doorsOf(piece.car);
            const float w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
            if (!grabGlass(0, doors.x / w, doors.y / h, doors.w / w, doors.h / h)) return false;
            return part = 2, false;
        }
        if (g_shotBusy) return false;
        const Grab& grab = g_grab[0];
        const auto is = grab.wide > 0 ? vinco::carpics::middleOf(grab.px.data(), grab.wide, static_cast<int>(grab.px.size() / 3) / grab.wide, grab.wide * 3, {0.f, 0.f, 1.f, 1.f}) : vinco::carpics::Rgb{};
        vinco::carcare::Parts now;
        const bool read = vinco::carcare::partsOf(v, now) && is.r >= 0, on = read && vinco::carcare::holds(now, kind), kept = read && vinco::carcare::holds(now, green);
        const bool shows = vinco::carpics::looksLike(is, vinco::carpics::Paint::green);
        ++asked;
        const char* const word = !read ? "not read" : !on ? "did not go on" : !kept ? "the colour falls off" : shows ? "seen" : "hidden";
        if (kind == paintkinds::kClear) ++control, wrong += !(on && kept && shows);
        else if (read) (!on ? refused : !kept ? falls : shows ? seen : hidden) += fmt(" 0x%08X", kind);
        line(fmt("paint kind 0x%08X \"", kind) + vinco::carparts::name(kind) + fmt("\": %s; the doors are %d %d %d; its bytes: ", word, is.r, is.g, is.b) + bytesOf(kind));
        if (!kept) paintLine(v, "after the colour fell off"), vinco::carcare::put(v, paintkinds::kClear), vinco::carcare::put(v, green);
        return ++at, part = 0, false;
    });
}
// "paintorder": when does the kind 0x11682522 hide a colour? It is no matter of order alone (question 755, 2026-12-28, 14:10): on a saloon with a light
// second and third colour green stayed hidden, also taken off and put on again. But at 12:57 the same kind showed green over light ones, after the
// colour had fallen off and gone on again under the known kind. So one car gets this kind, first with light, then with dark second and third colours, and at
// last the colour goes on anew under the known kind. The doors are looked at 1.8 s after each step. A measurement: nothing here can fail.
void addPaintOrder(int round) {
    struct Act { uint32_t part; bool off; };
    struct Step { const char* text; std::vector<Act> acts; };
    static constexpr uint32_t kHides = 0x11682522, kLight2 = 0xC10BA4AC, kLight3 = 0x5D9DBD0B, kDark2 = 0x7D72166D, kDark3 = 0x82B443E2, kDrops = 0x06A10A40;  // #B2B2B7 and #0D0D0D
    static std::vector<Step> steps;
    static size_t at = 0, act = 0;
    static int part = 0, shown = 0;
    static ULONGLONG from = 0;
    add(fmt("paint order: round %d", round), 60000, [round](ULONGLONG t) {
        CarPicTest& c = g_carPic;
        const Vehicle v = c.cars[0];
        const uint32_t green = c.paints[2].part;
        const std::string title = fmt("When a kind of paint hides a colour, round %d", round);
        const auto away = [&title](const char* why) { return result(SKIP, title, why), g_menuHow = "skipped", true; };
        if (t == 0) {
            at = act = 0, part = shown = 0, from = 0;
            steps = {{"light second and third colour", {{kHides, false}, {kLight2, false}, {kLight3, false}, {green, false}}},
                     {"the second one dark", {{kDark2, false}}},
                     {"the third one dark as well", {{kDark3, false}}},
                     {"both light again", {{kLight2, false}, {kLight3, false}}},
                     {"the colour off and on under the known kind, then this kind", {{paintkinds::kClear, false}, {green, true}, {green, false}, {kHides, false}}},
                     {"it fell off, then the same", {{kDrops, false}, {paintkinds::kClear, false}, {green, false}, {kHides, false}}}};
        }
        if (!c.on || !v.valid() || c.wears[0] != 2 || !green) return away("the green car is not there");
        g_quiet = true;
        if (at >= steps.size()) {
            result(LOOK, title, fmt("a measurement: green was seen after %d of %zu steps, the steps are in the log", shown, steps.size()));
            line(fmt("measure: M%d yes round %d: seen after %d of %zu steps", g_round.now, round, shown, steps.size()));
            g_menuHow = "answered";
            return true;
        }
        const Step& step = steps[at];
        if (part == 0) {  // one part after the other, with a moment between them, so that the game sees each
            if (g_shotBusy || vhcarpics::g_shot.on || (act && t - from < 400)) return false;
            const Act& one = step.acts[act];
            one.off ? vinco::carcare::take(v, one.part) : vinco::carcare::put(v, one.part);
            from = t;
            if (++act >= step.acts.size()) act = 0, part = 1;
            return false;
        }
        if (part == 1) {
            if (t - from < 1800 || vhcarpics::g_shot.on) return false;
            const auto piece = vhcarpics::pieceOf(v, vhcarpics::frameOf(ENTITY::GET_ENTITY_MODEL(v)), true);
            RECT r{};
            GetClientRect(GetForegroundWindow(), &r);
            if (piece.cut == vinco::carpics::Cut::away || r.right < 1 || r.bottom < 1) return away("the car is not in the picture");
            const auto doors = vinco::carpics::doorsOf(piece.car);
            const float w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
            if (grabGlass(0, doors.x / w, doors.y / h, doors.w / w, doors.h / h)) part = 2;
            return false;
        }
        if (g_shotBusy) return false;
        const Grab& grab = g_grab[0];
        const auto is = grab.wide > 0 ? vinco::carpics::middleOf(grab.px.data(), grab.wide, static_cast<int>(grab.px.size() / 3) / grab.wide, grab.wide * 3, {0.f, 0.f, 1.f, 1.f}) : vinco::carpics::Rgb{};
        const bool shows = vinco::carpics::looksLike(is, vinco::carpics::Paint::green);
        shown += shows;
        paintLine(v, fmt("order, round %d, %zu, %s: the doors are %d %d %d: %s", round, at + 1, step.text, is.r, is.g, is.b, is.r < 0 ? "no picture" : shows ? "seen" : "NOT seen"));
        return ++at, part = 0, false;
    });
}
// The workshop with a car whose kind may hide the colour: does it say so, and does its button bring the colour out? Nothing is paid here.
void addHiddenColour() {
    static const char* const title = "Vehicle workshop: a colour that its kind of paint may hide";
    static bool told = false;
    static uint32_t hides = 0;
    add("paint kinds: into the car", 9000, [](ULONGLONG t) {
        const Vehicle v = g_carPic.cars[0];
        if (t == 0) told = false, hides = 0;
        if (!g_carPic.on || !v.valid()) return true;
        if (!(myVehicle() == v)) return t < 7000 ? (PED::SET_PED_INTO_VEHICLE(me(), v, -1), false) : true;
        if (t < 1000) return false;
        hides = 0x11682522u;  // the one it came with in question 551
        vinco::carcare::put(v, g_carPic.paints[0].part), vinco::carcare::put(v, hides);
        setMenuOpen(true), vstudio::open();
        return true;
    });
    add("paint kinds: the workshop says it", 60000, [](ULONGLONG t) {
        static ULONGLONG sorted = 0;
        static bool pressed = false;
        const Vehicle v = g_carPic.cars[0];
        if (t == 0) sorted = 0, pressed = false;
        if (!g_carPic.on || !v.valid() || !(myVehicle() == v) || !vstudio::g_open) return result(SKIP, title, "you do not sit in the car, or the workshop is not open"), true;
        if (!sorted && !g_wsParts.empty() && g_wsSorted >= g_wsParts.size() && !g_wsCategories.empty()) sorted = t + 1;
        if (!sorted ? t < 45000 : t < sorted + 1500) return false;
        if (vstudio::g_try.active || vstudio::g_check.active) return false;
        if (!pressed) {
            pressed = true;
            const uint32_t green = g_carPic.paints[2].part;
            if (vstudio::openPlace(paintkinds::kColourPlace))
                for (size_t i = 0; i < vstudio::g_names.size(); ++i) {
                    const auto& items = vstudio::g_names[i].items;
                    if (std::find(items.begin(), items.end(), green) != items.end()) return vstudio::fitName(static_cast<int>(i)), false;
                }
            return result(FAIL, title, "the colour is not on the shelf"), true;
        }
        told = vstudio::g_hider == hides && vstudio::g_shower != 0;
        result(told ? PASS : FAIL, title, fmt("it knows that 0x%08X may hide it and suggests 0x%08X; it says: ", vstudio::g_hider, vstudio::g_shower) + vstudio::g_status);
        return true;
    });
    shot("workshop-colour-hidden", [] { return told; });
    add("paint kinds: its button", 12000, [](ULONGLONG t) {
        if (!told || !vstudio::g_open) return true;
        if (t == 0) return vstudio::fitShower(), false;
        if (t < 1500 || vstudio::g_try.active || vstudio::g_check.active) return false;
        vinco::carcare::Parts now;
        const bool read = vinco::carcare::partsOf(g_carPic.cars[0], now), kind = read && vinco::carcare::holds(now, paintkinds::kClear), green = read && vinco::carcare::holds(now, g_carPic.paints[2].part);
        result(kind && green && !vstudio::g_hider ? PASS : FAIL, "Vehicle workshop: its button fits a kind that shows the colour", fmt("the kind is on %d, the colour is on %d; it says: ", kind, green) + vstudio::g_status);
        return true;
    });
    shot("workshop-colour-shown", [] { return told; });
    once("paint kinds: the workshop closes", [] {
        if (vstudio::g_open) vstudio::undoAll(), vstudio::close();
        setMenuOpen(false);
    });
}
// An airfield: no bushes and no grass as high as a car, unlike the quiet road of the other parts (picture 049 of 2026-12-27, 23:44). You stand
// where the longest free way leads in both directions.
void openField() {
    add("an open field", 25000, [](ULONGLONG t) {
        const Vector3 at = vec(-816.f, 4358.4f, 20.f);
        if (rehearsal()) return true;
        float z = 0.f;
        if (holdAt(at); t < 3000 || (t < 20000 && (!ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()) || !groundZ(at, &z)))) return false;
        if (!groundZ(at, &z)) z = at.z - 1.f;
        const Vector3 spot = vec(at.x, at.y, z + 1.f);
        float most = -1.f, turn = 0.f;
        for (int i = 0; i < 12; ++i) {
            const float h = 0.2617994f * static_cast<float>(i), dx = -std::sin(h), dy = std::cos(h);
            float room = 30.f;
            for (const float way : {1.f, -1.f})
                for (const float up : {0.6f, 1.5f})
                    if (const Hit w = ray(vec(at.x, at.y, z + up), vec(at.x + dx * way * 30.f, at.y + dy * way * 30.f, z + up)); w.any) room = std::min(room, w.dist);
            if (room > most) most = room, turn = h;
        }
        placeAt(me(), spot), letGo();
        ENTITY::SET_ENTITY_HEADING(me(), turn);
        g_quietSpot = {true, spot, turn};
        line(fmt("open field: at %.1f %.1f %.1f, %.0f m free ahead and behind", spot.x, spot.y, spot.z, most));
        return true;
    });
}
void carPicBegins() {
    openField();
    once("car pictures: begin", [] {
        CarPicTest& c = g_carPic = {};
        c.on = true, c.rest = std::exchange(g_modsRest, true);
        setMenuOpen(false), skyKeep(), CLOCK::SET_CLOCK_TIME(11, 0, 0, FALSE);
        press("Labs" VH_IN "Experimental features", 1);
        if (!press(kCarPicRow, 1)) result(FAIL, "Pictures of your cars: the row", "it was not found");
        // The mods rest, so what they offered here before stays in the picture. At this airfield it is a house for sale (2026-12-28, 00:51).
        std::vector<int> old;
        for (const auto& p : vhpanels::g_notes.prompts()) old.push_back(p.id), line("car pictures: the hint \"" + p.text + "\" is taken away for the test");
        for (const int id : old) vhpanels::close(id);
        vhcarpics::g_testShoots = true;
    });
    add("car pictures: the game's paints", 40000, [](ULONGLONG t) {  // the nearest one to each colour, by what the game says of it
        CarPicTest& c = g_carPic;
        if (!vhcarpics::listsThere()) return t > 35000;
        const auto all = vinco::carparts::inPlace(joaat("paint1_colour"));
        size_t at = 0;
        for (const vinco::carparts::Part& p : all) {
            if (at++ < c.looked) continue;
            if (at > c.looked + 40) break;
            if (const uint32_t rgb = wsPaintOf(p.id))
                for (PaintWish& w : c.paints) {
                    const double r = static_cast<double>((rgb >> 16) & 0xFF) - w.r, g = static_cast<double>((rgb >> 8) & 0xFF) - w.g, b = static_cast<double>(rgb & 0xFF) - w.b, off = r * r + g * g + b * b;
                    if (off < w.off) w.off = off, w.part = p.id;
                }
        }
        c.looked += 40;
        if (at > c.looked) return false;
        for (const PaintWish& w : c.paints) line(fmt("car pictures: %s is 0x%08X, #%06X", w.name, w.part, w.part ? wsPaintOf(w.part) & 0xFFFFFFu : 0u));
        return true;
    });
}
void addPaintKinds() {
    if (rehearsal()) return once("paint kinds", [] { result(SKIP, "Which kinds of paint let the colour be seen", "only in the game"), g_menuHow = "skipped"; });
    carPicBegins();
    addPicCar(0, kPicSaloon, "a saloon"), addPicOf(0, 0, 2, "the green saloon");
    addKindTrials(), addHiddenColour();
    once("paint kinds: end", [] { carPicEnd(), skyBack(); });
}
void addPaintOrders() {
    if (rehearsal()) return once("paint order", [] { result(SKIP, "When a kind of paint hides a colour", "only in the game"), g_menuHow = "skipped"; });
    carPicBegins();
    once("paint order: its own kind stays", [] { g_carPic.ownKind = true; });
    for (int round = 1; round <= 2; ++round) addPicCar(0, kPicSaloon, "a saloon"), addPicOf(0, 0, 2, fmt("the saloon as painted, round %d", round)), addPaintOrder(round);  // a fresh one each time
    once("paint order: end", [] { carPicEnd(), skyBack(); });
}
void addCarPictures() {
    if (rehearsal()) return once("car pictures", [] { result(SKIP, "Pictures of your cars", "only in the game"); });
    carPicBegins();
    addPicCar(0, kPicSaloon, "a saloon"), addPicCar(1, kPicSaloon, "a second one of the same model");
    addPicOf(0, 0, 0, "the red saloon");
    addPicOf(1, 1, 1, "the blue saloon");
    addPicOf(0, 0, 2, "the red one painted green");
    addPicOf(1, 1, 3, "the blue one painted black");
    addPicOf(1, 1, 4, "the black one painted white");
    addPicOf(0, 0, -1, "the green one you come back to", true);
    shot("car-pictures-place", [] { return g_carPic.on; });
    addPicCar(0, kPicBike, "a motorbike"), addPicOf(0, 2, -1, "the motorbike");
    // Whose is the small motorbike over it? Seen, then gone without the game's HUD: the game draws it there.
    shot("car-sign-with-the-hud", [] { return g_carPic.on; });
    once("car pictures: the game's HUD away", [] { if (g_carPic.on) press(kCarPicHud, 1); });
    shot("car-sign-without-the-hud", [] { return g_carPic.on; });
    once("car pictures: the game's HUD back", [] { if (g_carPic.on) putBack(kCarPicHud); });
    addPicCar(0, kPicLorry, "a lorry"), addPicOf(0, 3, -1, "the lorry");
    once("car pictures: end", [] {
        const CarPicTest c = g_carPic;
        carPicEnd(), skyBack();
        // The pause that a copy adds: under a fiftieth of a second nobody sees it.
        const double more = c.pauses.most[1] - c.pauses.most[0];
        const std::string cost = fmt("longest pause %.1f ms with the copy, %.1f ms without; on average %.2f and %.2f ms; %d and %d looks; the slowest was in the list after %u ms", c.pauses.most[1], c.pauses.most[0], c.pauses.mean(1),
                                     c.pauses.mean(0), c.pauses.many[1], c.pauses.many[0], c.slowest);
        result(c.pauses.many[1] ? LOOK : SKIP, "Pictures of your cars: what the copy costs", cost);
        line(fmt("measure: M%d %s %d of %d cars have their own picture; ", g_round.now ? g_round.now : 0, c.good && c.good == c.asked ? "yes" : c.bad ? "no" : "open", c.good, c.asked) + cost +
             (c.pauses.many[1] && more < 20.0 ? "; no pause anybody sees" : ""));
        g_menuHow = c.good && c.good == c.asked ? "answered" : c.asked ? "unclear" : "skipped";
    });
}

// ---- carmirror
struct CarMirrorTest {
    bool on = false, hidden = false, rest = false, ready = false, shown = true, runs = false;
    Vehicle car;
    Object glass;
    vhmirror::Glass box;
    Vector3 lo{}, hi{};
    float cx = 0.5f, cy = 0.42f, wide = 0.6f;  // where the glass is asked for
    bool behind = false;                       // behind the camera
    vhmirror::Pose pose;
    int state = 0, own = 0;
    uint32_t counts[4] = {}, from[4] = {}, views = 0;
    Pauses pauses;
    double calm = NAN, change = NAN, blank = NAN;
    std::string note;
} g_carMir;
bool carMirrorThing(const Entity& e) { return e.valid() && e == g_carMir.car; }
void carMirrorEnd() {  // however the run ends
    CarMirrorTest& c = g_carMir;
    if (!c.on) return;
    c.on = false;
    ::mirrorView(Entity{}, nullptr, nullptr);
    ::mirrorOff();
    topicCamOff();
    if (c.glass.valid()) removeEntity(c.glass);
    c.glass = Object{};
    clearAway(c.car);
    vhgs::g_widgetsHidden = c.hidden, g_modsRest = c.rest;
}
// Each tick: the glass where it is asked for, square to the camera, and the second camera before the car, from its left front and a little above.
void carMirrorHold() {
    CarMirrorTest& c = g_carMir;
    if (!c.on || !c.ready || thereIs(c.car) < 0.5 || !ENTITY::DOES_ENTITY_EXIST(c.glass)) return;
    vhgs::CarFrame car;
    const Vector3 at = CAM::GET_FINAL_RENDERED_CAM_COORD(), rot = CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    const float fov = CAM::GET_FINAL_RENDERED_CAM_FOV();
    if (!vhgs::frameOf(c.car, car) || !vinco::finite(at) || !vinco::finite(rot) || !(fov > 5.f && fov < 140.f)) return;
    const auto cam = vhgs::cameraOf(at, rot);
    vhmirror::View v;
    v.at = vhgs::inFrame(car, vhmirror::sum(cam.at, car.at, -1.f)), v.f = vhgs::inFrame(car, cam.f);
    v.r = vhmirror::unit(vhmirror::cross(v.f, vhgs::inFrame(car, cam.u))), v.u = vhmirror::cross(v.r, v.f);
    v.t = std::tan(fov * 0.5f * 0.0174533f), v.sx = vhgs::g_rm.sx, v.sy = vhgs::g_rm.sy;
    if (!vhmirror::face(v, c.box, c.cx, c.cy, c.wide, c.pose)) return;
    vhmirror::V3 off = c.pose.offset;
    if (c.behind) off = vhmirror::sum(off, v.f, -2.f * c.pose.far_);
    ENTITY::ATTACH_ENTITY_TO_ENTITY(c.glass, c.car, -1, vhgs::rmV(off), vhgs::rmV(c.pose.turn), FALSE, FALSE, FALSE, FALSE, vhgs::g_rm.order);
    if (!c.runs) return;
    // As far away that the car's length fits into the width of the glass.
    const float length = c.hi.y - c.lo.y, aspect = vhmirror::longSide(c.box) / std::max(0.05f, c.box.hi[c.box.up] - c.box.lo[c.box.up]), tx = 0.60f, ty = std::max(0.06f, tx / aspect), away = length * 0.75f / tx;
    const float mid = (c.lo.z + c.hi.z) / 2.f;
    const vhmirror::V3 eye = {-0.64f * away, 0.74f * away, mid + 0.22f * away}, f = vhmirror::unit(vhmirror::V3{-eye.x, -eye.y, mid - eye.z});
    const vhmirror::V3 u = vhmirror::unit(vhmirror::sum(vhmirror::V3{0.f, 0.f, 1.f}, f, -f.z));
    const float view[11] = {eye.x, eye.y, eye.z, f.x, f.y, f.z, u.x, u.y, u.z, tx, ty};
    c.own = ::mirrorView(c.car, view, &c.views);
    c.state = ::mirrorGlass(c.glass, &c.pose.corner[0][0], c.counts);
}
void addMirrorHeld(const std::string& name, ULONGLONG ms, std::function<void()> begin) {
    add("car mirror: " + name, ms + 2000, [=](ULONGLONG t) {
        CarMirrorTest& c = g_carMir;
        if (!c.on || !c.ready) return true;
        if (t == 0) begin(), c.pauses.rest();
        g_quiet = true, carMirrorHold();
        if (t < 900) return std::copy(c.counts, c.counts + 4, c.from), false;  // it settles first
        c.pauses.look(c.runs);
        if (t < ms) return false;
        line(fmt("car mirror: %s: state %d, own camera %d, in %.1f s frames %u, drawn %u, the game's own %u, faults %u; on the screen %.3f %.3f, %.3f x %.3f", name.c_str(), c.state, c.own, static_cast<double>(ms - 900) / 1000.0,
                 c.counts[0] - c.from[0], c.counts[1] - c.from[1], c.counts[2] - c.from[2], c.counts[3] - c.from[3], c.pose.x, c.pose.y, c.pose.w, c.pose.h));
        return true;
    });
}
void addMirrorGrab(int i) {
    add("car mirror: a look at the glass", 6000, [i](ULONGLONG t) {
        static bool asked = false;
        if (t == 0) asked = false;
        const CarMirrorTest& c = g_carMir;
        if (!c.on || !c.ready) return true;
        g_quiet = true, carMirrorHold();
        if (!asked) return asked = grabGlass(i, c.pose.x + 0.04f * c.pose.w, c.pose.y + 0.06f * c.pose.h, 0.92f * c.pose.w, 0.88f * c.pose.h), false;
        return !g_shotBusy;
    });
}
void addMirrorShot(const std::string& name) {
    add("picture: " + name, 13000, [name](ULONGLONG t) {
        if (!g_carMir.on || !g_carMir.ready) return true;
        carMirrorHold();
        if (!g_phase) g_phase = 1;
        return snap(name, t, g_phase);
    });
}
void addCarMirror() {
    if (rehearsal()) return once("car mirror", [] { result(SKIP, "Car mirror", "only in the game"); });
    quietPlace();
    add("car mirror: the car and the glass", 25000, [](ULONGLONG t) {
        CarMirrorTest& c = g_carMir;
        if (t == 0) {
            c = {};
            c.on = true, c.hidden = std::exchange(vhgs::g_widgetsHidden, true), c.rest = std::exchange(g_modsRest, true);
            setMenuOpen(false), skyKeep(), CLOCK::SET_CLOCK_TIME(11, 0, 0, FALSE);
            Vector3 at{};
            float turn = 0.f;
            const auto& glass = vhgs::kGlasses[0];
            if (!groundForCar(&at, &turn) || !spawnVehicle(kPicSaloon, at, turn, &c.car) || !c.car.valid()) return c.car = Vehicle{}, c.note = "the game gave no car", true;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(c.car, TRUE, TRUE);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(c.car, TRUE, 0, FALSE);
            if (!spawnObject(glass.key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(c.car, vec(0.f, 0.f, 5.f)), &c.glass) || !c.glass.valid()) return c.glass = Object{}, c.note = "the game gave no glass", true;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(c.glass, TRUE, TRUE);
            ENTITY::SET_ENTITY_COLLISION(c.glass, FALSE, FALSE, FALSE);
            alignas(16) float lo[4] = {}, hi[4] = {};
            vh::invoke<void>(0x2FAB58182347222Aull, glass.key, lo, hi);  // GET_MODEL_DIMENSIONS
            const vhcarpics::Frame f = vhcarpics::frameOf(kPicSaloon);
            if (!vhgs::glassBox(glass, lo, hi, c.box) || !f.ok) return c.note = "no size of the glass or the car", true;
            c.lo = f.lo, c.hi = f.hi;
        }
        if (t < 2000) return false;
        ENTITY::FREEZE_ENTITY_POSITION(c.car, TRUE);
        // The view looks along the car from two metres beside it and past it: the car is neither before the camera nor behind it, so what the glass shows
        // of a car is no reflection.
        const Vector3 eye = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(c.car, vec(3.2f, 0.f, 0.9f)), look = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(c.car, vec(9.f, 10.f, 0.9f));
        topicCam(eye, look, 45.f);
        return c.ready = true;
    });
    addMirrorHeld("the glass alone", 4000, [] {});
    addMirrorShot("car-mirror-glass-alone");
    addMirrorHeld("the car before the second camera", 5000, [] { g_carMir.runs = true; });
    addMirrorGrab(0), addMirrorGrab(1);
    addMirrorShot("car-mirror-with-the-car");
    addMirrorHeld("the car unseen", 3000, [] { ENTITY::SET_ENTITY_VISIBLE(g_carMir.car, FALSE); });
    addMirrorGrab(2);
    addMirrorShot("car-mirror-without-the-car");
    static uint32_t tiny = 0, behind = 0, whole = 0;
    once("car mirror: seen", [] { ENTITY::SET_ENTITY_VISIBLE(g_carMir.car, TRUE); });
    addMirrorHeld("the car again", 3000, [] {});
    once("car mirror: counted", [] { whole = g_carMir.counts[1] - g_carMir.from[1]; });
    addMirrorHeld("a tiny glass in the corner", 4000, [] { g_carMir.wide = 0.05f, g_carMir.cx = 0.95f, g_carMir.cy = 0.1f; });
    once("car mirror: counted", [] { tiny = g_carMir.counts[1] - g_carMir.from[1]; });
    addMirrorShot("car-mirror-tiny");
    addMirrorHeld("the glass behind the camera", 4000, [] { g_carMir.behind = true; });
    once("car mirror: end", [] {
        CarMirrorTest& c = g_carMir;
        behind = c.ready ? c.counts[1] - c.from[1] : 0;
        const Part all{0.f, 0.f, 1.f, 1.f};
        c.calm = grabShare(0, 1, all), c.change = grabShare(0, 2, all);
        const bool measured = c.ready && std::isfinite(c.calm) && std::isfinite(c.change), shows = measured && clearly(c.change, c.calm, 4.0);
        const std::string text = !c.ready ? c.note : fmt("the glass changes by %.1f %% with the car and without it, %.1f %% by itself; drawn: large %u, tiny %u, behind the camera %u times; longest pause %.1f ms with it, %.1f ms without, on average %.2f and %.2f ms; "
                                                       "state %d, own camera %d", c.change, c.calm, whole, tiny, behind, c.pauses.most[1], c.pauses.most[0], c.pauses.mean(1), c.pauses.mean(0), c.state, c.own);
        result(measured ? LOOK : SKIP, "Car mirror: a second camera before the car", text);
        line(fmt("measure: M%d %s ", g_round.now ? g_round.now : 0, !measured ? "open" : shows ? "yes" : "no") + text);
        g_menuHow = measured ? "answered" : c.on ? "unclear" : "skipped";
        carMirrorEnd(), skyBack();
    });
}
}  // namespace vhrt
#undef VH_IN
