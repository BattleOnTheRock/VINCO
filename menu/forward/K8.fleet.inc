// The rows of the versions and standouts, and the menu's names for what menu/features/fleet does.
namespace fleet = vinco::fleet;
int g_index = 0, g_standout = 0;
bool isTracker(uint32_t item) { return fleet::isTracker(item); }
int trackerCount(const Vehicle& v) { return fleet::trackers(v); }
void taxiSign(const Vehicle& v, uint32_t part) { fleet::taxiSign(v, part); }
bool signOn() { return fleet::signOn(); }
void policeLookOnMyCar() {
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first (a hidden copy is spawned)");
    fleet::policeLook(GetTickCount64());
}
void policeToKeeper() {
    if (!g_allowLibrarySpawn) return notify("Police car to keep: enable experimental spawning in Settings first (a normal car is spawned)");
    fleet::policeCarToKeep(GetTickCount64());
}
void prepareForWorkshop() { fleet::prepareForWorkshop(GetTickCount64()); }

// The options of these rows are read out of the running game: until then a row says so, and what was chosen stays when they are read anew.
const char* const kNotRead = "(not read yet)";
void refill(const char* label, std::vector<std::string> options, int& index) {
    MenuRow* const row = pageRow(DRIVING_P, label);
    if (!row || row->oneOf.texts == options) return;
    const std::string chosen = index >= 0 && index < static_cast<int>(row->oneOf.texts.size()) ? row->oneOf.texts[static_cast<size_t>(index)] : std::string();
    const auto same = std::find(options.begin(), options.end(), chosen);
    index = same != options.end() ? static_cast<int>(same - options.begin()) : std::clamp(index, 0, std::max(0, static_cast<int>(options.size()) - 1));
    row->oneOf.texts = std::move(options);
}
template <class List>
std::vector<std::string> namesOf(const List& list) {
    std::vector<std::string> out;
    for (const auto& entry : list) out.push_back(entry.name);
    if (out.empty()) out.push_back(kNotRead);
    return out;
}
std::vector<std::string> names() { return namesOf(fleet::versions()); }
std::vector<std::string> standoutNames() { return namesOf(fleet::standouts()); }
template <class List>
void spawnFrom(const List& list, int index) {
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    if (list.empty()) return notify(vinco::carcare::noListYet());
    fleet::spawn(list[static_cast<size_t>(std::clamp(index, 0, static_cast<int>(list.size()) - 1))], GetTickCount64());
}
void spawnSelected() { spawnFrom(fleet::versions(), g_index); }
void spawnStandout() { spawnFrom(fleet::standouts(), g_standout); }
void tick() {
    static unsigned shown = 0;
    fleet::tick(GetTickCount64(), vehicleModelName);
    if (shown == fleet::changes()) return;
    shown = fleet::changes();
    refill("Police & service version", names(), g_index);
    refill("Standout vehicle", standoutNames(), g_standout);
}

// For the scenes of the release test.
struct Version { std::string name; uint64_t key; std::vector<uint32_t> presets; fleet::Kind kind; };
struct {
    std::vector<Version> list;
    const Version* begin() {
        list.clear();
        for (const auto& v : fleet::versions()) list.push_back({v.name, v.model, v.choices, v.kind});
        return list.data();
    }
    const Version* end() const { return list.data() + list.size(); }
} kVersions;
