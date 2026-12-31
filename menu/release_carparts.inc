// Release test, the words "partsplain", "partson", "partsoff", "partsboth", "partslater" and "partsonce" (2026-12-27): which step of making a copy
// of a car can bring the game down? On 2026-12-27, 11:43:24 it closed while a scene was being staged again, at game+0x4DA10B9: there it looks
// up a bone of something that is put together from many parts, and the number it looks for is higher than all the bones the parts have. Nobody had
// been made or given anything to do by then, so that is out; what had been changed were the parts of cars. Each word makes cars over and over in ONE
// way for four minutes, and the crash report says under "Last action" which car it was at. Only when asked for by name, one word for each question:
// they may close the game. One crash in about 27 scenes is rare: a single word that goes through says little by itself, the number of cars counts.
namespace vhrt {
enum class PartsWay { plain, on, off, both, later, once };
const char* const kPartsWay[] = {"made and set down, no part changed", "only parts put on", "only parts taken off", "taken off and put on, as a scene does it",
                                 "taken off and put on, with 0.6 s before the car is moved", "all in one picture with you at the wheel, as your own car comes back"};
constexpr uint64_t kPartsModels[] = {0x1E4C5B339626C217ull, 0xE72C86983FEF4C16ull};  // the two that were there at the crash: your car, the patrol car
constexpr ULONGLONG kPartsRuns = 240000, kPartsStays = 2500, kPartsWaits = 12000;
struct PartsCar {
    int step = 0, model = 0;  // 0 nothing, 1 asked for, 2 came, 3 taken off, 4 put on, 5 stands
    uint32_t ticket = 0;
    ULONGLONG at = 0;
    Entity e;
};
struct CarParts {
    bool on = false, first = false;
    PartsCar cars[3];
    std::vector<std::pair<Entity, ULONGLONG>> gone;  // deleted, and when: asked in the same picture the game still says it is there
    std::vector<uint32_t> want[std::size(kPartsModels)];  // the parts of the first car of each model: every later one is made like it
    int made = 0, refused = 0, changed = 0, off = 0, put = 0, no = 0, kept = 0, next = 0;
} g_carParts;
void partsSay(const std::string& what) { setBreadcrumb(what.c_str()); }  // the crash report's "Last action"
void carPartsGo(PartsCar& c) {
    if (c.e.valid() && ENTITY::DOES_ENTITY_EXIST(c.e)) {
        if (myVehicle() == c.e) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        removeEntity(c.e), g_carParts.gone.push_back({c.e, clockNow()});
    }
    c = {};
}
void carPartsEnd() {  // however the run ends
    if (!g_carParts.on) return;
    g_carParts.on = false;
    for (PartsCar& c : g_carParts.cars) {
        Entity late;
        if (c.step == 1 && spawnPersonState(c.ticket, &late) == 2) c.e = late;
        carPartsGo(c);
    }
    setBreadcrumb(g_crumb.c_str());
}
std::vector<uint32_t> partsHas(const Entity& e) {
    std::vector<uint32_t> has(vhstart::kPartsMost);
    has.resize(static_cast<size_t>(std::clamp(getVehicleParts(e, has.data(), static_cast<int>(has.size())), 0, static_cast<int>(has.size()))));
    return has;
}
void partsOff(const PartsCar& c) {
    CarParts& p = g_carParts;
    const auto& want = p.want[c.model];
    int n = 0;
    for (const uint32_t id : partsHas(c.e)) if (std::find(want.begin(), want.end(), id) == want.end()) removeVehiclePart(c.e, id) ? ++n : ++p.no;
    p.off += n, p.changed += n > 0;
}
void partsPut(const PartsCar& c) {
    CarParts& p = g_carParts;
    const std::vector<uint32_t> has = partsHas(c.e);
    int n = 0;
    for (const uint32_t id : p.want[c.model]) if (std::find(has.begin(), has.end(), id) == has.end()) addVehiclePart(c.e, id) ? ++n : ++p.no;
    p.put += n, p.changed += n > 0;
}
void addCarParts(PartsWay way) {
    const std::string name = std::string("Parts of a car: ") + kPartsWay[static_cast<int>(way)];
    if (rehearsal()) return once(name, [name] { result(SKIP, name, "only in the game"), g_menuHow = "skipped"; });
    quietPlace();
    once("car parts: begin", [] { g_carParts = {}, g_carParts.on = true, setMenuOpen(false); });
    add(name, kPartsRuns + 15000, [way, name](ULONGLONG t) {
        CarParts& p = g_carParts;
        const ULONGLONG now = clockNow();
        const bool ends = t >= kPartsRuns;
        while (!p.gone.empty() && now - p.gone.front().second >= 700) p.kept += ENTITY::DOES_ENTITY_EXIST(p.gone.front().first) != FALSE, p.gone.erase(p.gone.begin());
        bool busy = !p.gone.empty();
        for (int i = 0; i < (way == PartsWay::once ? 1 : static_cast<int>(std::size(p.cars))); ++i) {
            PartsCar& c = p.cars[i];
            const std::string who = fmt("car parts, way %d, car %d: ", static_cast<int>(way), p.made);
            const bool sample = c.step && p.want[c.model].empty();  // the first of its model is only read
            const auto on = [&](int step) { c.step = step, c.at = now; };
            busy |= c.step != 0;
            if (c.step > 1 && (!c.e.valid() || !ENTITY::DOES_ENTITY_EXIST(c.e))) { c = {}; continue; }
            switch (c.step) {
                case 0: {
                    if (ends) break;
                    const Vector3 to = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(static_cast<float>(i - 1) * 5.f, 10.f, 0.3f));
                    c.model = p.next++ % static_cast<int>(std::size(kPartsModels));
                    partsSay(who + "it is made");
                    if (way == PartsWay::once && !p.want[c.model].empty()) {  // bringCar() of start_place.inc, in its order
                        Vehicle v{};
                        if (!spawnVehicle(kPartsModels[c.model], to, ENTITY::GET_ENTITY_HEADING(me()), &v) || !v.valid()) { ++p.refused, c = {}; break; }
                        c.e = v, ++p.made;
                        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE), ENTITY::SET_ENTITY_VISIBLE(v, TRUE);
                        partsSay(who + "all in one picture");
                        partsOff(c), partsPut(c);
                        VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE);
                        PHYSICS::ACTIVATE_PHYSICS(v);
                        PED::SET_PED_INTO_VEHICLE(me(), v, -1);
                        on(5);
                        break;
                    }
                    c.ticket = spawnVehicleSoon(kPartsModels[c.model], to, ENTITY::GET_ENTITY_HEADING(me()));
                    if (c.ticket) on(1); else ++p.refused, c = {};
                    break;
                }
                case 1: {
                    Entity e;
                    const int is = spawnPersonState(c.ticket, &e);
                    if (is == 1 && now - c.at < kPartsWaits) break;
                    if (is != 2 || !e.valid()) { ++p.refused, c = {}; break; }
                    c.e = e, ++p.made;
                    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE), ENTITY::SET_ENTITY_VISIBLE(e, TRUE);
                    on(2);
                    break;
                }
                case 2:  // one picture later, as scene.inc does it
                    if (sample) {
                        if (now - c.at < 1000) break;
                        p.want[c.model] = partsHas(c.e);
                        line(fmt("car parts: the first car of model %d has %d parts: the others are made like it", c.model, static_cast<int>(p.want[c.model].size())));
                        carPartsGo(c);
                        break;
                    }
                    if (way == PartsWay::off || way == PartsWay::both || way == PartsWay::later) partsSay(who + "parts are taken off"), partsOff(c);
                    on(3);
                    break;
                case 3:
                    if (way == PartsWay::on || way == PartsWay::both || way == PartsWay::later) partsSay(who + "parts are put on"), partsPut(c);
                    on(4);
                    break;
                case 4:
                    if (way == PartsWay::later && now - c.at < 600) break;
                    partsSay(who + "it is set down");
                    vhdown::setDown(c.e, "vehicle", kPartsModels[c.model], here());
                    on(5);
                    break;
                default:
                    if (now - c.at < kPartsStays) break;
                    partsSay(who + "it goes");
                    carPartsGo(c);
                    break;
            }
        }
        if (!ends || (busy && t < kPartsRuns + 14000)) return false;
        const bool changes = way != PartsWay::plain;
        const std::string all = fmt("%d cars made, %d refused, %d changes of parts: %d taken off, %d put on, %d not taken; %d would not go; the game still runs", p.made, p.refused, p.changed, p.off, p.put, p.no, p.kept);
        const bool enough = p.made >= 60 && (!changes || p.changed >= 60);
        result(enough ? PASS : LOOK, name, enough ? all : all + "; too few to say anything");
        line(fmt("measure: M%d ", g_round.now) + (enough ? "yes " : "open ") + kPartsWay[static_cast<int>(way)] + ": " + all);
        g_menuHow = "answered";
        return true;
    });
    once("car parts: end", [] { carPartsEnd(); });
}
}  // namespace vhrt
