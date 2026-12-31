// "Each model drives its own way" (VEHICLE > Handling, Labs): the values of five rows, kept for the model of the car you drive. Rules, tables
// and the file: model_drive_core.h. Included by extra_rows.inc, inside vhx. Nothing here sets a value on a car: the parts of the menu that
// hold these rows on the car ask modeldrive::g_now instead of their row, and what they set goes with the car you leave, as it always did.
//
// Read, not used: the game keeps how a model drives in one record for all its cars (the vehicle's motion component, +0x18). Of its fields only
// the top speed is known (+0x9C, GET_VEHICLE_ESTIMATED_MAX_SPEED), so brakes, springs and the share of the axles have no row, and nothing
// writes there. SET_VEHICLE_FRICTION_OVERRIDE is no grip of the tyres: the game reads it where the body scrapes along something.
namespace mdrive = vinco::modeldrive;
bool g_modelDrive = false;
int g_readySet = 0, g_keptModel = 0;
mdrive::Seat g_seat;
Vehicle g_seatCar;
struct ModelFile {
    mdrive::Models models;
    KeptFile file;
    keptlines::Refused refused;  // lines that are written back as they were
    std::vector<uint64_t> told;  // models the player was told about in this session
    ULONGLONG next = 0;
} g_drives;
template <std::size_t N, std::size_t M>
constexpr bool sameTable(const float (&a)[N], const float (&b)[M]) {
    if (N != M) return false;
    for (std::size_t i = 0; i < N; ++i) if (a[i] != b[i]) return false;
    return true;
}
static_assert(sameTable(mdrive::kPower, ::kPower) && sameTable(mdrive::kGrip, vinco::carcare::kGrip) && sameTable(mdrive::kWeight, vhgs::kWeightFactors) && sameTable(mdrive::kTop, kTopSpeeds),
              "model_drive_core.h and the rows of VEHICLE > Handling have other tables");

mdrive::Values driveRows() { return {{g_wish.car.push, g_powerControl, g_gripPick, vhgs::g_weightPick, g_more.topSpeed}}; }
bool knownModel(uint64_t model) { return model && (!g_catalogLogger || !g_catalogLogger->Describe("vehicle", "spawn_key64", model).name.empty()); }
std::vector<std::string> keptModelNames() {
    std::vector<std::string> out;
    for (const mdrive::Kept& k : g_drives.models.all()) {
        const std::string values = mdrive::shown(k.values);
        out.push_back(k.name + ": " + (values.empty() ? "as the maker built it" : values));
    }
    if (out.empty()) out.push_back("(nothing kept yet)");
    return out;
}
void driveList() {  // the row "Kept models" follows
    if (MenuRow* const row = pageRow(DRIVING_P, "Kept models")) {
        row->oneOf.texts = keptModelNames();
        g_keptModel = std::clamp(g_keptModel, 0, static_cast<int>(row->oneOf.texts.size()) - 1);
    }
}
bool driveRead() {  // false: another program holds the file, or the names of the models are not there yet
    if (g_drives.file.known()) return true;
    if (!knownModel(0x1E4C5B339626C217ull)) return false;  // Gauntlet Hellfire: without the list every line would be one of an unknown model
    const bool there = g_drives.file.read(menuFile(L"VINCO_Driving.ini"), [](std::string_view line) {
        mdrive::Line one = mdrive::readLine(line);
        if (one.is != mdrive::Line::refused && !knownModel(one.kept.model)) one.is = mdrive::Line::refused, one.why = "no model the menu knows";
        if (one.is != mdrive::Line::good) logLine(("VINCO: driving by model: " + std::string(line.substr(0, 60)) + ": " + one.why + ", left out").c_str());
        if (one.is == mdrive::Line::refused) return g_drives.refused.note(line);
        if (one.kept.name.empty()) one.kept.name = vehicleModelName(one.kept.model);
        if (!g_drives.models.keep(std::move(one.kept))) g_drives.file.leftOut();
    });
    if (there) driveList();
    return there;
}
bool driveWrite() {
    std::string text = "# VINCO: how a car drives, kept for its model: model|engine|control|grip|weight|top speed in %|name. The numbers are those of the rows in VEHICLE > Handling\n";
    for (const mdrive::Kept& k : g_drives.models.all()) text += mdrive::writeLine(k) + "\n";
    g_drives.refused.addTo(text, [](std::string_view line) { return g_drives.models.find(mdrive::readLine(line).kept.model) != nullptr; });
    return g_drives.file.write(menuFile(L"VINCO_Driving.ini"), text);
}
Vehicle drivenCar() {  // the car you sit in at the wheel
    const Vehicle v = myVehicle();
    return v.valid() && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) == me() ? v : Vehicle{};
}
bool driveMayNow() { return vhgs::missionRuns() == 0; }  // 1: a mission or an activity, a race of the game is one; -1: nobody knows
void driveStep(const Vehicle& v) {
    g_seat.step(v.a, v.b, driveMayNow(), driveRows(), [&v]() -> const mdrive::Kept* {
        return driveRead() ? g_drives.models.find(ENTITY::GET_ENTITY_MODEL(v)) : nullptr;
    });
    g_seatCar = v;
    mdrive::g_now = {g_seat.on(), g_seat.values()};
}
void driveTick() {
    if (!g_drives.file.known() && GetTickCount64() >= g_drives.next) g_drives.next = GetTickCount64() + 2000, driveRead();  // once, for the list
    if (!g_modelDrive || !g_labsEnabled) {
        if (g_seatCar.valid() || mdrive::g_now.on) g_seat.leave(), g_seatCar = Vehicle{}, mdrive::g_now = {};
        return;
    }
    const Vehicle v = drivenCar();
    const bool newCar = v != g_seatCar;
    const bool before = mdrive::g_now.on;
    driveStep(v);
    if (!mdrive::g_now.on || (before && !newCar) || !g_seat.fromList()) return;
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(v);
    const mdrive::Kept* const k = g_drives.models.find(model);
    if (!k) return;
    const std::string values = mdrive::shown(k->values), says = k->name + ": " + (values.empty() ? "as the maker built it" : values);
    logLine(("VINCO: driving by model: " + says).c_str());
    if (std::find(g_drives.told.begin(), g_drives.told.end(), model) != g_drives.told.end()) return;
    g_drives.told.push_back(model);
    notify(says);
}
// The car whose power or top speed is ours because of its model, for whoever has to give it back when the menu goes.
Vehicle drivesOwnWay() { return mdrive::g_now.on && (mdrive::g_now.values[mdrive::power] || mdrive::g_now.values[mdrive::top]) ? g_seatCar : Vehicle{}; }

// For the buttons: the car you drive. They switch the row on, or what they do would not be felt.
Vehicle driveCarFor() {
    const Vehicle v = drivenCar();
    if (!v.valid()) return notify("Driving by model: sit at the wheel first"), Vehicle{};
    if (!driveMayNow()) return notify("Driving by model: not in a mission or a race of the game"), Vehicle{};
    g_modelDrive = true;
    driveStep(v);
    return v;
}
void readySetUse() {
    const int set = std::clamp(g_readySet, 0, mdrive::kSets - 1);
    const Vehicle v = driveCarFor();
    if (!v.valid()) return;
    g_seat.use(mdrive::readySet(set));
    driveStep(v);
    const std::string values = mdrive::shown(g_seat.values());
    logLine(("VINCO: driving by model: the set " + std::string(mdrive::kSetName[set]) + " until you get out: " + (values.empty() ? "normal" : values)).c_str());
    notify(std::string(mdrive::kSetName[set]) + ": until you get out. 'Keep for this model' brings it back every time");
}
void keepForModel() {
    const Vehicle v = driveCarFor();
    if (!v.valid()) return;
    if (!driveRead()) return notify("Driving by model: VINCO_Driving.ini is in use by another program, so nothing is changed");
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(v);
    if (!knownModel(model)) return notify("Driving by model: the menu does not know this model, so nothing is kept for it");
    const mdrive::Kept one{model, g_seat.on() ? g_seat.values() : mdrive::clean(driveRows()), vehicleModelName(model), ""};
    if (!g_drives.models.keep(one)) return notify("Driving by model: 200 models is the limit. Take one off the list first");
    g_seat.use(one.values), driveStep(v);
    if (std::find(g_drives.told.begin(), g_drives.told.end(), model) == g_drives.told.end()) g_drives.told.push_back(model);
    driveList();
    for (std::size_t i = 0; i < g_drives.models.all().size(); ++i) if (g_drives.models.all()[i].model == model) g_keptModel = static_cast<int>(i);
    const std::string values = mdrive::shown(one.values);
    logLine(("VINCO: driving by model: kept for " + one.name + ": " + (values.empty() ? "as the maker built it" : values)).c_str());
    notify(driveWrite() ? "Kept for " + one.name + ": " + (values.empty() ? "as the maker built it" : values) : std::string("Driving by model: kept until the game ends, VINCO_Driving.ini could not be written"));
}
void forgetModel() {
    if (!driveRead()) return notify("Driving by model: VINCO_Driving.ini is in use by another program, so nothing is changed");
    if (g_drives.models.all().empty()) return notify("Driving by model: nothing is kept yet");
    const mdrive::Kept gone = g_drives.models.all()[static_cast<std::size_t>(std::clamp(g_keptModel, 0, static_cast<int>(g_drives.models.all().size()) - 1))];
    g_drives.models.forget(gone.model);
    if (g_seatCar.valid() && ENTITY::GET_ENTITY_MODEL(g_seatCar) == gone.model) g_seat.rowsAgain();
    driveList();
    notify(driveWrite() ? "Off the list: " + gone.name : std::string("Driving by model: VINCO_Driving.ini could not be written, it is back at the next start"));
}
// After a load the car is gone and its number may name another one.
const bool g_driveForgets = vinco::forgetAtLoad([] { g_seat.leave(), g_seatCar = Vehicle{}, vinco::modeldrive::g_now = {}; });
