// Pictures of your own cars: rules in car_pictures_core.h, what others call in car_pictures_state.inc. Included by menu.cpp before
// library_pictures.inc. In testing: nothing of it has been seen in the game yet.
//
//   by itself   You get out of a car of yours and walk away. As soon as it stands still, whole and uncovered in the picture, with nothing of
//               the menu or the game's display over it, that piece of the screen is copied. The camera is never touched. Going away you mostly
//               have the car behind the camera: so the wish stays, also over an end of the game, and it is tried again when you come back.
//   the button  "Take its picture" in the vehicle workshop, in front of the camera the studio has anyway. It counts more than one of the first kind.
//
// Everything lies beside the menu: VINCO_CarPictures.tsv (numbers only) and the folder car-pictures. Nothing of the save is read but the list
// of your cars, and nothing is written there. The copy itself is made on a thread of its own by release_shot.h, which knows a screen in HDR.
#include "release_shot.h"
#if VINCO_RELEASE_TEST
namespace vhrt { extern std::atomic<bool> g_shotBusy; bool running(); }
#endif
namespace vhcarpics {
// By name: a word of the menu that is written the same would hide one of a whole namespace.
using vinco::carpics::Book; using vinco::carpics::Box; using vinco::carpics::Candidate; using vinco::carpics::Crop; using vinco::carpics::Cut; using vinco::carpics::Light;
using vinco::carpics::Lit; using vinco::carpics::Record; using vinco::carpics::Spot; using vinco::carpics::cropOf; using vinco::carpics::fileOf; using vinco::carpics::garageCar;
using vinco::carpics::kMostPictures; using vinco::carpics::kTries; using vinco::carpics::listCar; using vinco::carpics::litOf; using vinco::carpics::lookOf; using vinco::carpics::numberOf;
using vinco::carpics::savedCar; using vinco::carpics::still; using vinco::carpics::waitAfter; using vinco::carpics::whichOf; using vinco::carpics::wordFor; using vinco::carpics::wordOf;
constexpr int kWide = 384, kHigh = 216;
constexpr float kFarthest = 40.f;             // metres you may walk away
constexpr float kNearby = 30.f;               // as near you are back
constexpr ULONGLONG kLongest = 180'000;       // ms in which a picture is looked for after you got out
Book g_book;
KeptFile g_file;
bool g_loaded = false, g_dirty = false;
vhthumbs::PageCache g_pages{createTexture, unloadTexture, 24};
ULONGLONG g_drawnAt = 0;
bool g_testShoots = false;                    // the release test asks for them itself
int g_taken = 0, g_refused = 0;               // for the release test
std::string g_said;                           // the last line of the log, likewise

struct Link { Vehicle v; uint64_t model = 0; Owner owner = 0; uint64_t look = 0; };
std::vector<Link> g_links;
std::vector<Owner> g_garages;                 // as they were read last

std::filesystem::path folder() { return menuFile(L"car-pictures"); }
std::filesystem::path pathOf(uint32_t number) { return vhfolders::inside(folder(), fileOf(number)); }
uint64_t secondsNow() { return static_cast<uint64_t>(_time64(nullptr)); }
void logSaid(const std::string& s) { g_said = s, logLine(("VINCO: pictures of your cars: " + s).c_str()); }

// ---- the list and its files ---------------------------------------------------------------------------------------------
void files() {  // what nobody needs any more
    std::error_code ec;
    for (const uint32_t n : g_book.takeGone()) std::filesystem::remove(pathOf(n), ec);
}
bool load() {  // false: another program holds the list. Then nothing is known, nothing written and no file taken away
    if (g_loaded) return true;
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next || folder().empty()) return false;
    next = now + 5000;
    if (!g_file.read(menuFile(L"VINCO_CarPictures.tsv"), [](std::string_view line) { g_book.line(line); })) return false;
    g_loaded = true;
    if (g_book.oldWishesGo(secondsNow())) g_dirty = true;
    // A record without its file would keep a new picture away; a file without its record is one of a run that ended in the middle.
    std::error_code ec;
    std::vector<uint32_t> lie;
    for (std::filesystem::directory_iterator it(folder(), ec), end; !ec && it != end; it.increment(ec))
        if (const uint32_t n = numberOf(it->path().filename().u8string())) lie.push_back(n);
    if (ec && ec != std::errc::no_such_file_or_directory) return true;  // the folder cannot be listed: everything stays
    for (const uint32_t n : lie) if (std::error_code one; !g_book.used(n)) std::filesystem::remove(pathOf(n), one);
    if (g_book.dropUnless([&lie](const Record& r) { return std::find(lie.begin(), lie.end(), r.number) != lie.end(); })) g_dirty = true;
    g_book.takeGone();
    return true;
}
void save() {
    if (!g_loaded || !g_dirty) return;
    g_dirty = false;
    if (!g_file.write(menuFile(L"VINCO_CarPictures.tsv"), g_book.text())) logSaid("the list could not be written, the old file stays");
}
bool inLists(Owner owner) {
    if (std::find(g_garages.begin(), g_garages.end(), owner) != g_garages.end()) return true;
    for (const auto& m : g_myVehicles) if (listCar(m.key, m.added) == owner) return true;
    for (const auto& c : g_cars) if (savedCar(c.model, c.parts) == owner) return true;
    return false;
}
void tidyUp() {
    if (g_book.pictures() <= kMostPictures) return;
    // Whether a car of another save or of a mod still exists nobody can say: seen within two weeks counts as there.
    const uint64_t now = secondsNow();
    if (const size_t n = g_book.tidy(kMostPictures, [now](const Record& r) { return r.seen + 14 * 86'400ull > now || inLists(r.owner); })) logSaid(std::to_string(n) + " old ones taken away, the limit is " + std::to_string(kMostPictures));
}
void deleteAll() {
    if (!load()) return notify("Pictures of your cars: another program holds the list. Close it and try again");
    const size_t n = g_book.pictures();
    g_pages.ReleaseAll();
    g_book.clear(), files(), g_dirty = true, save();
    notify(n ? "Pictures of your cars: " + std::to_string(n) + " deleted" : std::string("Pictures of your cars: there are none"));
}

// ---- showing them ---------------------------------------------------------------------------------------------------------
bool draw(Owner owner, uint64_t model, float x, float y, float w, float h, float from, float to) {
    if (!g_want || !owner || !load()) return false;
    const Record* r = model ? g_book.find(owner, model) : g_book.find(owner);
    if (!r) return false;
    const int texture = g_pages.Acquire(utf8Path(pathOf(r->number)));
    if (texture < 0) return false;
    g_drawnAt = GetTickCount64();
    const vhthumbs::SourceRect part = vhthumbs::partOf({0, 0, kWide, kHigh - 1}, from, to);  // a piece of 16:9 may come out one line lower
    vinco::draw::image(texture, {x, y, w, h}, {part.x, part.y, part.w, part.h});
    return true;
}
// A small picture a mod keeps in its own folder: "@mod/name" is scripts\\mod\\pictures\\name.png, 384 x 216 as these are. Letters, digits, - and _
// only, so the word never leads out of that folder. The pages, and when they go, are those of the cars.
bool drawOf(const std::string& what, float x, float y, float w, float h, float from, float to) {
    const size_t cut = what.find('/');
    if (what.size() < 4 || what.size() > 60 || what[0] != '@' || cut == std::string::npos || cut < 2 || cut + 1 == what.size()) return false;
    for (size_t i = 1; i < what.size(); ++i)
        if (i != cut && !(what[i] >= '0' && what[i] <= '9') && !(what[i] >= 'a' && what[i] <= 'z') && !(what[i] >= 'A' && what[i] <= 'Z') && what[i] != '-' && what[i] != '_') return false;
    const std::filesystem::path file = scriptsFolder() / std::filesystem::u8path(what.substr(1, cut - 1)) / L"pictures" / std::filesystem::u8path(what.substr(cut + 1) + ".png");
    const int texture = g_pages.Acquire(utf8Path(file));
    if (texture < 0) return false;
    g_drawnAt = GetTickCount64();
    const vhthumbs::SourceRect part = vhthumbs::partOf({0, 0, kWide, kHigh}, from, to);
    vinco::draw::image(texture, {x, y, w, h}, {part.x, part.y, part.w, part.h});
    return true;
}
bool there(Owner owner) { return g_want && load() && g_book.find(owner) != nullptr; }
bool newLook(Owner owner, uint64_t model) {
    const Record* r = g_want && load() ? g_book.find(owner, model) : nullptr;
    return r && r->old;
}

// ---- which car ----------------------------------------------------------------------------------------------------------------
bool shows(uint32_t part) {
    using vinco::carparts::Group;
    if (svc::isTracker(part)) return false;
    const vinco::carparts::Part* p = vinco::carparts::find(part);
    if (!p) return true;
    return p->group != Group::performance && p->group != Group::plate && p->group != Group::hidden;
}
bool listsThere() { return vinco::carparts::state() == vinco::carparts::State::ready; }
uint64_t savedLook(uint64_t model, const std::vector<uint32_t>& parts) { return listsThere() && !parts.empty() ? lookOf(model, parts, shows) : 0; }
uint64_t garageModel(uint32_t hash) {  // vehiclespec_<code>_base_spec_item, as carName() has it
    static std::map<uint32_t, uint64_t> models;
    if (models.empty() && g_catalogLogger)
        for (const auto& [key, name] : g_catalogLogger->DictionaryEntries("vehicle", "spawn_key64")) {
            const auto open = name.rfind(" ("), close = name.rfind(')');
            if (open == std::string::npos || close == std::string::npos || close < open + 2) continue;
            models[vhgarage::joaat("vehiclespec_" + lowerCopy(name.substr(open + 2, close - open - 2)) + "_base_spec_item")] = key;
        }
    const auto it = models.find(hash);
    return it == models.end() ? 0 : it->second;
}
Owner garageOwner(uint64_t item, uint32_t hash) {
    uint32_t serial = 0;  // the number in the car's record that tells it from another one (garage_moves.h, parkedCopy)
    if (!item || !vhgaragegame::sehCopyBytes(item + vhgarage::kCarRecordAt + 0x0C, &serial, sizeof serial)) return 0;
    return garageCar(hash, serial);
}
void garagesRead(const std::vector<Owner>& cars) {
    g_garages = cars;
    if (!g_want || !load()) return;
    for (const Owner o : cars) if (g_book.touch(o, secondsNow())) g_dirty = true;
}
// The car of the game's garages that stands there: by its model and by the parts the game's own list names for it. A car of the menu, of a mod or
// a stolen one is never asked about. Reads the whole list of what you own, so only once when you get out, and for the button.
Owner garageCarOf(const Vehicle& v, uint64_t model, std::vector<uint32_t> has) {
    if (g_testShoots) return 0;  // a car of the test must not pass for one of yours
    if (host::modOwns(v) || std::any_of(g_spawned.begin(), g_spawned.end(), [&](const SpawnedEntity& s) { return s.e == v; }) || VEHICLE::IS_VEHICLE_STOLEN(v)) return 0;
    uint64_t base = 0, inventory = 0;
    if (!localInventory("Garage", base, inventory).empty()) return 0;
    const auto all = vhgaragegame::items(inventory);
    std::vector<Candidate> cars;
    std::vector<Owner> seen;
    for (const auto& item : all) {
        if (!item.hash || garageModel(item.hash) != model) continue;
        Candidate c{garageOwner(item.ptr, item.hash), {}};
        for (const vhgarage::CarPart& p : vhgarage::partsOf(all, item.ptr))
            if (const vinco::goods::Good* good = vinco::goods::find(p.hash); good && vinco::carparts::find(good->linked)) c.parts.push_back(good->linked);
        if (std::find(seen.begin(), seen.end(), c.owner) != seen.end()) continue;  // one car can lie in two lists of the game
        seen.push_back(c.owner), cars.push_back(std::move(c));
    }
    std::sort(has.begin(), has.end());
    const Owner found = whichOf(cars, has);
    std::string text = std::to_string(cars.size()) + " cars of this model among what you own, with";
    for (const Candidate& c : cars) text += " " + std::to_string(c.parts.size());
    logSaid(text + (cars.empty() ? " nothing" : " known parts") + (found ? ": this one is known" : ": it cannot be told which"));
    return found;
}
void link(const Vehicle& v, Owner owner, uint64_t look) {
    if (!v.valid() || !owner) return;
    g_links.erase(std::remove_if(g_links.begin(), g_links.end(), [&](const Link& l) { return l.owner == owner || !ENTITY::DOES_ENTITY_EXIST(l.v); }), g_links.end());
    if (g_links.size() >= 48) g_links.erase(g_links.begin());
    g_links.push_back({v, ENTITY::GET_ENTITY_MODEL(v), owner, look});
}
void changed(Owner from, Owner to, uint64_t model, uint64_t look) {
    if (load() && g_book.move(from, to, model, look)) g_dirty = true, files();
}
void forgotten(Owner owner) {
    g_links.erase(std::remove_if(g_links.begin(), g_links.end(), [&](const Link& l) { return l.owner == owner; }), g_links.end());
    if (!owner || inLists(owner) || !load()) return;  // a second saved car that is the same needs it as well
    if (g_book.unwish(owner)) g_dirty = true;
    if (g_book.drop(owner)) g_dirty = true, files();
}
bool modCar(const Entity& car, const std::string& folder, const std::string& id, std::string* why) {
    if (!car.valid() || !ENTITY::DOES_ENTITY_EXIST(car) || !ENTITY::IS_ENTITY_A_VEHICLE(car)) return *why = "that is no vehicle", false;
    if (id.empty() || id.size() > 60) return *why = "the name of the car: 1 to 60 characters", false;
    link(Vehicle(car), vinco::carpics::modCar(folder, id));
    return *why = g_want ? "" : "the player has switched the pictures off", true;
}
std::string modPicture(const std::string& folder, const std::string& id) {
    const Owner o = vinco::carpics::modCar(folder, id);
    return there(o) ? wordFor(o) : std::string();
}

// ---- where it is in the picture --------------------------------------------------------------------------------------------------
struct Frame { Vector3 lo{}, hi{}; bool ok = false; };
Frame frameOf(uint64_t model) {
    alignas(16) float lo[4] = {}, hi[4] = {};
    if (model) vh::invoke<void>(0x2FAB58182347222Aull, model, lo, hi);  // GET_MODEL_DIMENSIONS
    Frame f{vec(lo[0], lo[1], lo[2]), vec(hi[0], hi[1], hi[2]), false};
    f.ok = vinco::finite(f.lo) && vinco::finite(f.hi) && hi[0] - lo[0] > 0.3f && hi[1] - lo[1] > 0.8f && hi[2] - lo[2] > 0.3f && hi[1] - lo[1] < 40.f;
    return f;
}
Vector3 onIt(const Vehicle& v, const Frame& f, float x, float y, float z) {  // 0 to 1 of its box
    return ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v, vec(f.lo.x + (f.hi.x - f.lo.x) * x, f.lo.y + (f.hi.y - f.lo.y) * y, f.lo.z + (f.hi.z - f.lo.z) * z));
}
std::vector<Box> g_lies;  // what lay over the game at the last look, in pixels
struct Over { std::string name; Box box; } g_over;  // what lay over the piece the last time it was covered, for the log
struct Display { vhpanels::Box box; std::string name; };
std::vector<Display> displays() {  // what is drawn over the game at this moment, and nothing else
    std::vector<Display> all;
    if (vhgs::gameMapShown()) all.push_back({{24.f, 838.f, 306.f, 206.f}, "the game's minimap"});
    for (int i = 0; i < vhgs::kWidgets; ++i)
        if (vhgs::widgetChosen(i) && vhgs::drawnNow(i)) all.push_back({vhpanels::widgetRoom(i), vhgs::kWidgetNames[i]});
    if (vhguide::cardOn()) all.push_back({vhguide::cardBox(), "the guide's card"});
    // Hints, messages and jobs count where they stand, as every display. Until 2026-12-28 any of them held the picture up: a house for sale
    // beside the car was enough, "View and buy" (51 s and more without a picture, question 551).
    for (const auto& l : vhpanels::g_notes.lying()) all.push_back({l.at, std::string(l.what) + " \"" + l.text.substr(0, 48) + "\""});
    return all;
}
Crop pieceOf(const Vehicle& v, const Frame& f, bool walks) {
    RECT r{};
    const HWND window = GetForegroundWindow();
    if (!f.ok || !window || !GetClientRect(window, &r) || r.right < 1 || r.bottom < 1) return {};
    const float w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
    std::array<Spot, 8> corners;
    for (size_t i = 0; i < 8; ++i) {
        const auto at = vhgs::screenPlace(onIt(v, f, i & 1 ? 1.f : 0.f, i & 2 ? 1.f : 0.f, i & 4 ? 1.f : 0.f));
        corners[i] = {at.x, at.y, at.seen};
    }
    // The menu reckons its displays on 1920 x 1080.
    std::vector<Box> lies;
    const auto add = [&](float x, float y, float bw, float bh) { if (bw > 0.f && bh > 0.f) lies.push_back({x * w / 1920.f, y * h / 1080.f, bw * w / 1920.f, bh * h / 1080.f}); };
    std::vector<Display> shown;
    if (walks) {
        for (const Display& d : displays()) if (d.box.w > 0.f && d.box.h > 0.f) add(d.box.x, d.box.y, d.box.w, d.box.h), shown.push_back(d);
        vhpanels::Box you;
        if (const Ped p = me(); vhpanels::personBox(p, &you)) {
            const bool armed = WEAPON::IS_PED_ARMED(p, 7) || PED::IS_PED_IN_MELEE_COMBAT(p);
            const Box all = vinco::carpics::figureOf({you.x, you.y, you.w, you.h}, armed);
            add(all.x, all.y, all.w, all.h);
        }
    } else if (!g_hideGameRadar) add(24.f, 838.f, 306.f, 206.f);
    const Crop c = cropOf(corners, w, h, lies);
    g_lies = lies;
    if (c.cut == Cut::covered) {
        const size_t by = static_cast<size_t>(c.by);
        g_over = {by < shown.size() ? shown[by].name : walks ? "you" : "the game's minimap", lies[by]};
    }
    return c;
}
// The piece without the game's sign over the car, when there is air between that and the car. How high the car really is nobody says, and its box
// has room to spare: so rays go down on it, from high enough to find a load as well. Once for each picture. Not for two wheels, whose handlebar is too
// thin for them (2026-12-28: cut off), nor for lorries, whose load reaches over the box.
constexpr float kThin = 1.3f, kLong = 6.f;  // m
Crop signless(const Vehicle& v, const Frame& f, const Crop& c) {
    RECT r{};
    const HWND window = GetForegroundWindow();
    if (!window || !GetClientRect(window, &r) || r.right < 1 || r.bottom < 1) return c;
    const float w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
    const auto sign = vhgs::screenPlace(onIt(v, f, 0.5f, 0.5f, 1.f));
    if (!sign.seen) return c;
    const bool other = f.hi.x - f.lo.x < kThin || f.hi.y - f.lo.y > kLong;
    const float high = 1.f + 2.f / std::max(0.3f, f.hi.z - f.lo.z);  // 2 m over it
    float top = NAN;
    if (!other) for (const float x : {0.02f, 0.25f, 0.5f, 0.75f, 0.98f})
        for (int i = 0; i < 9; ++i) {
            const float y = 0.04f + 0.115f * static_cast<float>(i);
            const Vector3 over = onIt(v, f, x, y, high);
            const auto hit = vinco::viewing::ray(over, onIt(v, f, x, y, 0.1f), me());
            if (!hit.any) continue;
            if (const auto at = vhgs::screenPlace(hit.at); at.seen && !(at.y * h >= top)) top = at.y * h;
        }
    bool out = false;
    const Crop got = vinco::carpics::withoutSign(c, sign.y * h, top, w, h, g_lies, &out);
    if (g_testShoots) {
        char b[200];
        snprintf(b, sizeof b, "the game's sign at %.0f %.0f, the car's top at %.0f, the piece from %.0f to %.0f: %s", sign.x * w, sign.y * h, top, got.take.y, got.take.bottom(), out ? "the sign is left out" : other ? "two wheels or a lorry, the sign stays in" : "no room, the sign stays in");
        logSaid(b);
    }
    return got;
}
bool doorOpen(const Vehicle& v) {
    for (int i = 0; i < 6; ++i) if (VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN(v, i) && !VEHICLE::_IS_VEHICLE_DOOR_BROKEN(v, i)) return true;
    return false;
}
std::string g_before;  // what stood before it the last time, for the log
bool uncovered(const Vehicle& v, const Frame& f) {  // from the camera to five points of it; the first thing in the way is the car itself
    const Vector3 eye = CAM::GET_FINAL_RENDERED_CAM_COORD();
    constexpr float kAt[5][3] = {{0.5f, 0.5f, 0.55f}, {0.2f, 0.12f, 0.45f}, {0.8f, 0.12f, 0.45f}, {0.2f, 0.88f, 0.45f}, {0.8f, 0.88f, 0.45f}};
    for (const auto& at : kAt) {
        const Vector3 point = onIt(v, f, at[0], at[1], at[2]);
        const auto hit = vinco::viewing::ray(eye, point, me());
        if (!hit.any || hit.thing == v) continue;
        const Vector3 own = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(v, hit.at);
        if (vinco::carpics::inItsBox({own.x, own.y, own.z}, {f.lo.x, f.lo.y, f.lo.z}, {f.hi.x, f.hi.y, f.hi.z})) continue;
        const bool thing = hit.thing.valid() && ENTITY::DOES_ENTITY_EXIST(hit.thing);
        char b[200];
        snprintf(b, sizeof b, "%s 0x%llX, %.1f m from the camera on the way to its point %.0f %% across and %.0f %% along, %.1f m away; seen from the car at %.1f %.1f %.1f",
                 !thing ? "a house, a plant or the ground," : ENTITY::IS_ENTITY_A_VEHICLE(hit.thing) ? "a vehicle, model" : "a thing or a person, model", thing ? static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(hit.thing)) : 0ull,
                 hit.distance, at[0] * 100.f, at[1] * 100.f, distanceBetween(eye, point), own.x, own.y, own.z);
        return g_before = b, false;
    }
    return true;
}

// ---- the copy ------------------------------------------------------------------------------------------------------------------------
struct Goal { Vehicle v; uint64_t model = 0, look = 0; std::vector<Owner> owners; bool studio = false; };
struct Shot {  // the thread writes what stands before "done", the script reads it afterwards
    std::thread& thread = *new std::thread;  // never destroyed: the game may end while a picture is written
    std::atomic<bool> busy{false};
    bool on = false, caught = false, moved = false;
    std::string over;  // what came over it as it was caught
    Goal goal;
    Crop piece;
    uint32_t number = 0;
    int way = 0;
    bool wrote = false;
    Lit lit;
    vinco::carpics::Rgb doors;  // only in the release test
    ULONGLONG asked = 0;
    unsigned caughtAfter = 0, doneAfter = 0;  // ms
} g_shot;
bool othersShoot() {
#if VINCO_RELEASE_TEST
    if (vhrt::g_shotBusy) return true;  // two copies at a time: the second one gets nothing
    if (vhrt::running() && !g_testShoots) return true;
#endif
    return false;
}
bool shoot(Goal goal, const Crop& piece) {
    if (g_shot.on || othersShoot()) return false;
    const HWND window = GetForegroundWindow();
    RECT r{};
    if (!window || !GetClientRect(window, &r) || r.right < 1 || r.bottom < 1) return false;
    std::error_code ec;
    std::filesystem::create_directories(folder(), ec);
    if (g_shot.thread.joinable()) g_shot.thread.join();
    g_shot.on = true, g_shot.caught = g_shot.moved = g_shot.wrote = false, g_shot.way = 0, g_shot.lit = {}, g_shot.doors = {};
    g_shot.goal = std::move(goal), g_shot.piece = piece, g_shot.number = g_book.nextNumber(), g_shot.asked = GetTickCount64(), g_shot.caughtAfter = g_shot.doneAfter = 0;
    const float w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
    const Box part{piece.take.x / w, piece.take.y / h, piece.take.w / w, piece.take.h / h};
    const Box side = vinco::carpics::doorsOf(piece.car), doors{(side.x - piece.take.x) / piece.take.w, (side.y - piece.take.y) / piece.take.h, side.w / piece.take.w, side.h / piece.take.h};
    g_shot.busy = true, vhshot::taken = false;
    try {
        g_shot.thread = std::thread([window, part, doors, path = pathOf(g_shot.number)] {
            SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // real pixels
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            RECT all{};
            POINT corner{};
            if (GetClientRect(window, &all) && ClientToScreen(window, &corner)) {
                const auto px = [](float v, LONG of) { return static_cast<LONG>(std::lround(v * static_cast<float>(of))); };
                const RECT cut{corner.x + px(part.x, all.right), corner.y + px(part.y, all.bottom), corner.x + px(part.right(), all.right), corner.y + px(part.bottom(), all.bottom)};
                vhshot::Picture p;
                g_shot.way = vhshot::grab(cut, kWide, p);
                if (g_shot.way && !p.px.empty()) {
                    g_shot.lit = litOf(p.px.data(), p.w, p.h, p.stride);
                    if (VINCO_RELEASE_TEST) g_shot.doors = vinco::carpics::middleOf(p.px.data(), p.w, p.h, p.stride, doors);
                    g_shot.wrote = g_shot.lit.light == Light::ok && vhshot::writeJpeg(p, path);
                }
            }
            if (SUCCEEDED(co)) CoUninitialize();
            g_shot.busy = false;
        });
    } catch (const std::system_error&) {  // Windows gives no thread
        return g_shot.busy = g_shot.on = false;
    }
    return true;
}
enum class End { none, good, bad };
End reap(std::string* why) {
    Shot& s = g_shot;
    if (!s.on) return End::none;
    const ULONGLONG now = GetTickCount64();
    if (!s.caught && (vhshot::taken || !s.busy)) {  // where is it now, as the moment is caught? You may have turned away
        s.caught = true, s.caughtAfter = static_cast<unsigned>(now - s.asked);
        const Crop then = pieceOf(s.goal.v, frameOf(s.goal.model), !s.goal.studio);
        s.over = !s.goal.studio && then.cut == Cut::covered ? g_over.name : std::string();  // a message can come in that very moment
        s.moved = !ENTITY::DOES_ENTITY_EXIST(s.goal.v) || !still(s.piece, then) || !s.over.empty() || (!s.goal.studio && g_open);
    }
    if (s.busy) return End::none;
    if (s.thread.joinable()) s.thread.join();
    s.on = false, s.doneAfter = static_cast<unsigned>(now - s.asked);
    const bool good = s.wrote && !s.moved;
    *why = good ? "" : !s.over.empty() ? "in that moment there lay over it: " + s.over : s.moved ? "it moved in the picture" : s.lit.light != Light::ok ? wordOf(s.lit.light) : "the file could not be written";
    char b[260];
    snprintf(b, sizeof b, "%s: %s, by way %d, caught after %u ms, done after %u ms; %.0f x %.0f of the window; light %d to %d, white %d %%, for %zu lists", s.goal.studio ? "with the button" : "by itself",
             good ? "taken" : why->c_str(), s.way, s.caughtAfter, s.doneAfter, s.piece.take.w, s.piece.take.h, s.lit.low, s.lit.high, s.lit.glare, s.goal.owners.size());
    logSaid(b);
    std::error_code ec;
    if (!good || !load()) return ++g_refused, std::filesystem::remove(pathOf(s.number), ec), End::bad;
    for (const Owner o : s.goal.owners) g_book.put(o, s.goal.model, s.goal.look, s.number, s.goal.studio, secondsNow());
    ++g_taken, g_dirty = true;
    tidyUp(), files(), save();
    return End::good;
}

// Whose is it, and what does it look like? No owner: none of your cars, or nobody can tell which.
Goal goalFor(const Vehicle& v) {
    Goal g;
    g.v = v, g.model = ENTITY::GET_ENTITY_MODEL(v);
    vinco::carcare::Parts parts;
    if (!g.model || !listsThere() || !vinco::carcare::partsOf(v, parts)) return g;
    g.look = lookOf(g.model, parts, shows);
    for (const Link& l : g_links) if (l.v == v && l.model == g.model && (!l.look || l.look == g.look)) g.owners.push_back(l.owner);
    if (const Owner o = garageCarOf(v, g.model, parts)) g.owners.push_back(o);
    return g;
}

// ---- by itself ---------------------------------------------------------------------------------------------------------------------------
struct Auto { Goal goal; ULONGLONG since = 0, next = 0; int bad = 0; bool asked = false, back = false; Frame frame; const char* last = ""; std::string told; int tells = 0; ULONGLONG toldAt = 0; vinco::carpics::Door door; } g_auto;
Vehicle g_sat;  // the one you sit in
struct Rest { Vehicle v; ULONGLONG until = 0; };
std::vector<Rest> g_rest;  // cars that are left alone for a while when you come back to them
void autoEnds(ULONGLONG ms) {  // for this time; the wish stays until there is a picture
    const ULONGLONG now = GetTickCount64();
    g_rest.erase(std::remove_if(g_rest.begin(), g_rest.end(), [&](const Rest& r) { return now >= r.until || r.v == g_auto.goal.v; }), g_rest.end());
    if (g_rest.size() >= 32) g_rest.erase(g_rest.begin());
    if (g_auto.goal.v.valid()) g_rest.push_back({g_auto.goal.v, now + ms});
    g_auto = {};
}
// Why it waits: for a player each new reason once and eight at the most, in the test every four seconds.
bool newReason(const std::string& name, ULONGLONG now) {
    Auto& a = g_auto;
    if (g_testShoots ? name == a.told && now - a.toldAt < 4000 : name == a.told || a.tells >= 8) return false;
    return a.told = name, a.toldAt = now, ++a.tells, true;
}
// There is no piece to take: which display lies where, and how large the car is.
void tellCut(const Crop& c, ULONGLONG now) {
    const std::string name = c.cut == Cut::covered ? g_over.name : wordOf(c.cut);
    if (!newReason(name, now)) return;
    char b[300], over[120] = "";
    if (c.cut == Cut::covered) snprintf(over, sizeof over, " lies over it at %.0f %.0f, %.0f x %.0f", g_over.box.x, g_over.box.y, g_over.box.w, g_over.box.h);
    snprintf(b, sizeof b, "waits: %s%s; the car at %.0f %.0f, %.0f x %.0f, its piece at %.0f %.0f, %.0f x %.0f", name.c_str(), over, c.car.x, c.car.y, c.car.w, c.car.h, c.take.x, c.take.y, c.take.w, c.take.h);
    logSaid(b);
}
const char* notNow() {
    if (!host::playing() || g_open || !gameInFront() || !CAM::IS_SCREEN_FADED_IN()) return "you do not play";
    if (vhgs::missionRuns() != 0) return "a mission";
    static char why[120];
    if (vhphoneui::onScreen().w > 0.f) return "the phone";
    if (vhscreens::up()) return "a window of a mod";
    if (vhgs::promptsShown() > 0) {  // the game does not say where its hints stand, so any of them holds it up
        const auto* const list = vhgs::gameHints();
        return snprintf(why, sizeof why, "a hint of the game: %.80s", list && !list->empty() ? list->front().text.c_str() : ""), why;
    }
    if (const auto* const ask = vhpanels::g_notes.current())  // a talk or a question: you are busy, wherever it stands
        return snprintf(why, sizeof why, "a talk or a question: %.80s", (ask->name.empty() ? ask->text : ask->name).c_str()), why;
    if (host::cameraTaken() || g_camMode != CAM_OFF) return "another camera";
    if (INTERIOR::GET_INTERIOR_FROM_ENTITY(me()) != 0) return "inside a building";
    return nullptr;
}
// Which cars of yours is it, and which of them want a picture? Those are remembered. False: none, or nobody can tell.
bool askWhose(Auto& a) {
    a.goal = goalFor(a.goal.v), a.frame = frameOf(a.goal.model);
    if (!a.goal.look) return false;
    const uint64_t at = secondsNow();
    for (const Owner o : a.goal.owners) if (g_book.looks(o, a.goal.model, a.goal.look, at)) g_dirty = true;
    auto& w = a.goal.owners;
    w.erase(std::remove_if(w.begin(), w.end(), [&](Owner o) {
        if (g_book.wants(o, a.goal.model, a.goal.look)) return g_dirty |= g_book.wish(o, a.goal.model, at), false;
        return g_dirty |= g_book.unwish(o), true;
    }), w.end());
    files(), save();
    return !w.empty();
}
// You are on foot, and a car still wants its picture: is one of that model near? One look a second at the list of the cars that others keep
// anyway, and whose car it is, which costs more, is asked for one car at most and then not again for ten minutes.
void lookBack(ULONGLONG now) {
    if (!g_book.wishes() || !listsThere() || othersShoot() || notNow()) return;
    static std::vector<Entity> cars;
    vhgs::nearbyCarsShared(kNearby, 24, &cars);
    for (const Entity& e : cars) {
        const Vehicle v(e);
        if (!ENTITY::DOES_ENTITY_EXIST(v) || !g_book.wished(ENTITY::GET_ENTITY_MODEL(v)) || ENTITY::IS_ENTITY_DEAD(v)) continue;
        if (std::any_of(g_rest.begin(), g_rest.end(), [&](const Rest& r) { return r.v == v && now < r.until; })) continue;
        g_auto = {}, g_auto.goal.v = v;
        if (!askWhose(g_auto)) return autoEnds(g_auto.goal.look ? 600'000 : 10'000);  // no look: the game does not say yet what is on it
        g_auto.since = now, g_auto.next = now, g_auto.asked = g_auto.back = true;
        return logSaid("you are back at a car that has no picture yet");
    }
}
void autoStep(ULONGLONG now) {
    static ULONGLONG due = 0;
    if (now < due) return;
    due = now + 250;
    const Vehicle in = myVehicle();
    if (in.valid()) return g_auto = {}, g_rest.clear(), g_sat = in, void();
    if (g_sat.valid()) g_auto = {}, g_auto.goal.v = std::exchange(g_sat, Vehicle{}), g_auto.since = now, g_auto.next = now + 1500;
    Auto& a = g_auto;
    if (!a.goal.v.valid() || a.back) due = now + 1000;  // coming back: one look a second is enough
    if (!a.goal.v.valid()) return lookBack(now);
    if (now < a.next || g_shot.on) return;
    if (now - a.since > kLongest || !ENTITY::DOES_ENTITY_EXIST(a.goal.v) || ENTITY::IS_ENTITY_DEAD(a.goal.v)) return autoEnds(60'000);
    if (!a.asked) {  // once for each time you get out
        a.asked = true;
        const bool any = askWhose(a);
        if (!a.goal.look && now - a.since < 30'000) return a.asked = false, a.next = now + 5000, void();  // the game's list of parts is still being read
        if (!any) return autoEnds(600'000);
    }
    const auto wait = [&](const char* why, ULONGLONG ms) { a.last = why, a.next = now + ms; };
    const auto waits = [&](const char* why, ULONGLONG ms, const std::string& more = {}) {  // and a line of it
        if (newReason(why, now)) logSaid(std::string("waits: ") + why + (more.empty() ? "" : ": " + more));
        wait(why, ms);
    };
    if (const char* why = notNow()) return g_testShoots ? waits(why, 500) : wait(why, 500);
    const float far_ = distanceBetween(ENTITY::GET_ENTITY_COORDS(a.goal.v, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE));
    if (far_ > kFarthest) return autoEnds(3000);
    if (ENTITY::GET_ENTITY_SPEED(a.goal.v) > 0.2f) return waits("it moves", 500);
    if (vinco::carpics::doorWaits(a.door, doorOpen(a.goal.v), now)) return waits("a door is open", 250);
    const Crop piece = pieceOf(a.goal.v, a.frame, true);
    if (piece.cut != Cut::ok) return tellCut(piece, now), wait(wordOf(piece.cut), 250);
    if (!uncovered(a.goal.v, a.frame)) return waits("something stands before it", 750, g_before);
    if (!shoot(a.goal, signless(a.goal.v, a.frame, piece))) waits("another picture is being taken", 1000);
}

// ---- the button of the vehicle workshop ------------------------------------------------------------------------------------------------------
struct Studio { int step = 0; ULONGLONG at = 0; Goal goal; int view = 0; bool picked = false, live = false; vs3d::Orbit orbit; } g_studio;
bool studioWorks() { return g_studio.step != 0; }
bool studioClear() { return g_studio.step == 2 || g_studio.step == 3; }
void studioBack() {
    if (!g_studio.step) return;
    vstudio::g_view = g_studio.view, vstudio::g_viewPicked = g_studio.picked, vstudio::g_orbit = g_studio.orbit, vstudio::g_orbit.held = false;
    if (!g_studio.live) vstudio::g_live = false;
    g_studio = {};
}
void studioPress() {
    if (g_studio.step || g_shot.on) return;
    if (!g_want) return vstudio::say("Switch on Pictures of your cars first: VEHICLE, Garage.", 3);
    if (!g_labsEnabled) return vstudio::say("LIVE is a Lab: switch Labs on in Settings first.", 3);
    const Vehicle v = myVehicle();
    if (!v.valid()) return vstudio::say("Get into a vehicle first.", 3);
    if (!load()) return vstudio::say("Another program holds the list of the pictures.", 3);
    Goal goal = goalFor(v);
    if (!goal.look) return vstudio::say("The game's list of parts is not there yet. Try again in a moment.", 3);
    if (goal.owners.empty()) return vstudio::say("Nobody can tell which car of yours this is. Save it, or add it to My vehicles, then try again.", 3);
    goal.studio = true;
    const Frame f = frameOf(goal.model);
    g_studio = {1, GetTickCount64(), std::move(goal), vstudio::g_view, vstudio::g_viewPicked, vstudio::g_live, vstudio::g_orbit};
    if (!vstudio::g_live) vstudio::toggleLive();
    vstudio::setView(vstudio::V_FRONT, false);
    // The camera of the studio stands 6.2 m away for a car. A lorry needs more, a motorbike less.
    const float longest = f.ok ? std::max(f.hi.y - f.lo.y, (f.hi.z - f.lo.z) * 1.6f) : 4.8f;
    vstudio::g_orbit.zoom = std::clamp(vstudio::kBaseZoom * 4.8f / std::max(1.f, longest), 0.6f, 3.f);
    vstudio::say("Taking its picture ...", 1);
}
void studioStep(ULONGLONG now) {
    Studio& s = g_studio;
    if (!s.step) return;
    if (!g_open || !vstudio::g_open || !(myVehicle() == s.goal.v)) return studioBack();
    const auto no = [&](const std::string& why) { studioBack(), vstudio::say("Its picture: " + why + ".", 3); };
    if (s.step == 1) {  // the camera glides there
        if (!vstudio::g_camOn) return now - s.at > 2500 ? no("the game gave no camera") : void();
        if (now - s.at > 1800 && (vhpanels::g_notes.notes().empty() || now - s.at > 9000)) s.step = 2, s.at = now;  // no notice of ours in the picture
    } else if (s.step == 2) {  // the cards are away for two pictures at least
        if (now - s.at < 160) return;
        const Frame f = frameOf(s.goal.model);
        const Crop piece = pieceOf(s.goal.v, f, false);
        if (piece.cut != Cut::ok) return no(wordOf(piece.cut));
        if (!uncovered(s.goal.v, f)) return no("something stands before it");
        if (!shoot(s.goal, piece)) return now - s.at > 3000 ? no("another picture is being taken") : void();
        s.step = 3;
    } else if (s.step == 3 && (vhshot::taken || !g_shot.on)) s.step = 4;  // the cards may come back; tick() says how it went
}

void tick() {
    const ULONGLONG now = GetTickCount64();
    // Not from draw(): the garage page, the phone and a screen of a mod may show them in the same frame.
    if (g_drawnAt && now - g_drawnAt > 2000) g_pages.ReleaseAll(), g_drawnAt = 0;
    else if (g_drawnAt) g_pages.BeginFrame();
    std::string why;
    const bool studio = g_shot.on && g_shot.goal.studio;
    const End end = reap(&why);
    if (end != End::none && studio && g_studio.step) {
        studioBack();
        vstudio::say(end == End::good ? std::string("Its picture is taken.") : "Its picture: " + why + ".", end == End::good ? 2 : 3);
    } else if (end == End::good) g_auto = {};
    else if (end == End::bad && g_auto.goal.v.valid()) {
        if (++g_auto.bad > kTries) autoEnds(600'000);
        else g_auto.next = now + waitAfter(g_auto.bad);
    }
    studioStep(now);
    if (!g_want) { g_auto = {}, g_sat = Vehicle{}; return; }
    if (load()) autoStep(now);
    static ULONGLONG kept = 0;
    if (g_dirty && now - kept > 10'000) kept = now, save();
}
void shutdown() {
    g_testShoots = false;
    if (g_shot.thread.joinable()) g_shot.thread.join();
    if (g_shot.on) {  // it was caught and nobody has looked at it: away, the list does not know it
        std::error_code ec;
        std::filesystem::remove(pathOf(g_shot.number), ec), g_shot.on = false;
    }
    save();
}
const bool g_forgets = vinco::forgetAtLoad([] { g_links.clear(), g_rest.clear(), g_auto = {}, g_sat = Vehicle{}, g_studio = {}; });  // the numbers of before name other things now
}  // namespace vhcarpics
