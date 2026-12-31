// Stickers on the car (VEHICLE > Workshop): the stickers and designs of the game's workshop that this vehicle's own list offers, place by place.
// Rules: stickers_core.h. Included by extra_rows.inc, inside vhx. They go on by the way of the Workshop page (wsFitVehiclePart: read back, put
// back when it throws something off), so they are parts of the car: they go where it goes, and the game keeps those of a car you own with its
// garage and its save. "Saved cars" keeps those of any other.
//
// Read in the game's program, not used (build 1.0.2.1): the crests of GTA V are gone, REMOVE_VEHICLE_CREW_EMBLEM 0x80843699C4B400F2 does nothing.
// 0xDB107A3FA834D989 throws a picture of the game's decal list into the world at a place, a direction and a size, and is given no car: which
// number is which picture is not known, nor whether it would stay on a car that drives off. REMOVE_DECALS_FROM_VEHICLE takes them all, the game's
// own bullet marks too. No function was found that takes a picture of the player's.
constexpr uint32_t kStickerPlaces[] = {
    vinco::goods::joaat("stickers"), vinco::goods::joaat("sticker"), 0xD1588A4Au, vinco::goods::joaat("stickers_windows_side"), vinco::goods::joaat("stickers_windscreen_front"),
    vinco::goods::joaat("stickers_windscreen_sunstrip"), vinco::goods::joaat("stickers_windscreen_rear"), 0x12E67559u, 0x9D8534A4u, 0x90F3C780u, 0x24976C6Bu, 0x9128A436u,
    vinco::goods::joaat("stickers_headlight"), vinco::goods::joaat("stickers_truckback"), vinco::goods::joaat("stickers_outboard"), vinco::goods::joaat("stickers_warning"),
    vinco::goods::joaat("spoiler_stickers"), vinco::goods::joaat("badges_sticker"), vinco::goods::joaat("aerocovers_sticker"), vinco::goods::joaat("livery"),
    vinco::goods::joaat("livery_layer_2"), vinco::goods::joaat("livery_roof"), vinco::goods::joaat("livery_bumper_f"), vinco::goods::joaat("livery_bumper_r")};
int g_stickerPlace = 0;
struct {
    Vehicle car;
    uint64_t model = 0;
    unsigned list = 0;                 // the version of the game's list the shelf was made from
    bool read = false;
    vinco::stickers::Shelf shelf;
    vinco::stickers::Before before;    // of this car
    std::unordered_set<uint32_t> not_;  // what this car did not take
    uint32_t place = 0, want = 0;      // under way: what this place is to have, looked at when `due` has come
    bool taken = false;                // ... because it was taken off here
    ULONGLONG due = 0, next = 0;
} g_stickers;
const char* const kStickerPlaceHelp =
    "The places of this vehicle for the stickers and designs of the game's own workshop: windows, windscreen, headlights, spoiler, the whole car. Not every "
    "car has them. Place, size and lie come with the sticker.";

vinco::stickers::On stickersOn(const Vehicle& v, bool* readable = nullptr) {
    vinco::stickers::On on;
    care::Parts parts;
    const bool ok = care::partsOf(v, parts);
    if (readable) *readable = ok;
    if (ok) for (const uint32_t part : parts) on.emplace_back(part, care::placeOf(part));
    return on;
}
void stickersOfNobody() {
    g_stickers.car = Vehicle{}, g_stickers.model = 0, g_stickers.read = false, g_stickers.shelf.clear(), g_stickers.before.clear(), g_stickers.not_.clear();
    g_stickers.place = g_stickers.want = 0, g_stickers.due = 0;
}
bool stickersRead(const Vehicle& v) {  // false: the game's lists are not there yet
    if (!v.valid()) return false;
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(v);
    if (v != g_stickers.car || model != g_stickers.model) stickersOfNobody(), g_stickers.car = v, g_stickers.model = model;
    if (vinco::carparts::state() != vinco::carparts::State::ready) return false;
    if (g_stickers.read && g_stickers.list == vinco::carparts::version()) return true;
    const uint32_t kit = wsKitOf(v);
    const std::vector<uint32_t> offered = vinco::carparts::fitting(kit);  // the first question only orders it
    if (kit && !vinco::carparts::offerOf(kit).read) return false;
    g_stickers.shelf = vinco::stickers::shelfOf(offered, kStickerPlaces, std::size(kStickerPlaces), care::placeOf, [model](uint32_t part, uint32_t place) {
        return !g_stickers.not_.count(part) && !wsMemory().holds(model, part) && !care::neverOn(model, part, place);
    });
    g_stickers.list = vinco::carparts::version();
    if (!std::exchange(g_stickers.read, true)) {
        std::size_t all = 0;
        for (const auto& p : g_stickers.shelf) all += p.parts.size();
        logLine(("VINCO: stickers: " + vehicleModelName(model) + " has " + std::to_string(g_stickers.shelf.size()) + " places for them and " + std::to_string(all) + " to choose from").c_str());
    }
    return true;
}
const vinco::stickers::Place* stickerPlace() {
    return g_stickers.shelf.empty() ? nullptr : &g_stickers.shelf[static_cast<std::size_t>(std::clamp(g_stickerPlace, 0, static_cast<int>(g_stickers.shelf.size()) - 1))];
}
void stickerRow() {  // the row says which places there are, what is on them and how many are free
    MenuRow* const row = pageRow(DRIVING_P, "Stickers: place");
    if (!row) return;
    std::vector<std::string> texts;
    std::string help = kStickerPlaceHelp;
    if (g_stickers.read) {
        const vinco::stickers::On on = stickersOn(g_stickers.car);
        for (const auto& p : g_stickers.shelf)
            texts.push_back(vinco::carparts::placeName(p.place) + ": " + (vinco::stickers::onPlace(on, p.place) ? "one is on" : "free") + ", " + std::to_string(p.parts.size()) + " to choose from");
        help += " On this vehicle " + std::to_string(g_stickers.shelf.size() - vinco::stickers::usedOf(g_stickers.shelf, on)) + " of " + std::to_string(g_stickers.shelf.size()) + " places are free.";
    }
    if (texts.empty()) texts.push_back(g_stickers.read ? "(none on this vehicle)" : "(get into a vehicle)");
    row->oneOf.texts = std::move(texts);
    row->help = help + " In testing.";
    g_stickerPlace = std::clamp(g_stickerPlace, 0, static_cast<int>(row->oneOf.texts.size()) - 1);
}
void stickersTick() {
    const ULONGLONG now = GetTickCount64();
    if (now < g_stickers.next || (!g_open && !g_stickers.due)) return;  // only while somebody can see the row, or a sticker is under way
    g_stickers.next = now + 500;
    const Vehicle v = myVehicle();
    if (g_stickers.due && v != g_stickers.car) g_stickers.due = 0, g_stickers.place = g_stickers.want = 0;
    if (g_stickers.due && now >= g_stickers.due) {
        bool readable = false;
        const uint32_t has = vinco::stickers::onPlace(stickersOn(v, &readable), g_stickers.place), want = g_stickers.want;
        if (readable && want && has != want) g_stickers.not_.insert(want), g_stickers.read = false;  // the Workshop's own look has said so
        if (g_stickers.taken) notify(!readable ? "Stickers: the parts of this vehicle cannot be read" : has ? "Stickers: the game did not take it off" : "Stickers: off");
        logLine(("VINCO: stickers: " + vinco::carparts::placeName(g_stickers.place) + " now has " + wsVehiclePartName(has) + (readable && has == want ? ", as asked" : ", asked for " + wsVehiclePartName(want))).c_str());
        g_stickers.due = 0, g_stickers.place = g_stickers.want = 0;
    }
    if (!v.valid()) {
        if (g_stickers.car.valid()) stickersOfNobody(), stickerRow();
        return;
    }
    stickersRead(v);
    if (g_open) stickerRow();
}
void stickerAsk(uint32_t place, uint32_t want, bool taken) { g_stickers.place = place, g_stickers.want = want, g_stickers.taken = taken, g_stickers.due = GetTickCount64() + (taken ? care::kFitShows : 2 * care::kFitShows); }
// The vehicle and the place the buttons are for; null: said why.
const vinco::stickers::Place* stickerReady(Vehicle* v) {
    *v = myVehicle();
    if (!v->valid()) return notify("Stickers: get into a vehicle first"), nullptr;
    if (!stickersRead(*v)) return notify(vinco::carparts::state() == vinco::carparts::State::ready ? std::string("Stickers: this vehicle's list is being read, press again in a moment") : care::noListYet()), nullptr;
    const vinco::stickers::Place* const p = stickerPlace();
    if (!p) notify("Stickers: this vehicle has no place for them");
    return p;
}
void stickerOff(const Vehicle& v, uint32_t place, uint32_t has) {
    wsForgetPending(v, place);
    wsKeepBefore(v);
    if (has) wsTake(v, has);
    stickerAsk(place, 0, true);
}
void stickerStep(int way) {
    Vehicle v;
    const vinco::stickers::Place* const p = stickerReady(&v);
    if (!p) return;
    const uint32_t on = vinco::stickers::onPlace(stickersOn(v), p->place);
    const uint32_t from = g_stickers.due && g_stickers.place == p->place ? g_stickers.want : on;  // pressed again before the last one has shown
    const uint32_t to = vinco::stickers::step(*p, from, way), place = p->place;
    g_stickers.before.note(place, on);
    if (!to) return stickerOff(v, place, on);
    wsFitVehiclePart(to, vinco::carparts::name(to));
    stickerAsk(place, to, false);
}
void stickerTake() {
    Vehicle v;
    const vinco::stickers::Place* const p = stickerReady(&v);
    if (!p) return;
    const uint32_t on = vinco::stickers::onPlace(stickersOn(v), p->place), place = p->place;
    if (!on && !(g_stickers.due && g_stickers.place == place)) return notify("Stickers: nothing sits there");
    g_stickers.before.note(place, on);
    stickerOff(v, place, on);
}
void stickersBefore() {  // every place as it was before the first change here
    Vehicle v;
    if (!stickerReady(&v)) return;
    if (g_stickers.before.empty()) return notify("Stickers: nothing changed on this vehicle");
    const vinco::stickers::On on = stickersOn(v);
    for (const auto& [place, had] : g_stickers.before.all()) {
        wsForgetPending(v, place);
        if (const uint32_t has = vinco::stickers::onPlace(on, place); had && has != had) wsPut(v, had);
        else if (!had && has) wsTake(v, has);
    }
    g_stickers.before.clear(), g_stickers.due = 0, g_stickers.place = g_stickers.want = 0;
    logLine("VINCO: stickers: every place as it was before the first change here");
    notify("Stickers: as they were");
}
void stickersLook() {
    Vehicle v;
    if (const vinco::stickers::Place* const p = stickerReady(&v)) vstudio::openAt(p->place);
}
const bool g_stickersForget = vinco::forgetAtLoad(&stickersOfNobody);
