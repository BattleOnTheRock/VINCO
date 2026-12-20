// Features ported from ViceHook 0.7.0 - 0.9.0 (github.com/0x000NULL/vicehook, MIT, Ethan Aldrich), rebuilt for
// VINCØ's menu (2026-12-13): saved positions with names, landmarks, prop editor with sets, saved cars with their
// whole part list, the game's own weapon give, a second key for each menu key, the live settings file and About.
// Included at the end of menu.cpp, so every helper above is in scope. The comparison of the two is in local notes.

// luahost.h is included at the top of menu.cpp (outside the anonymous namespace: luahost.cpp defines lh::Host)

namespace vhup {
#include "landmarks.h"
#include "weaponlist.h"
}  // namespace vhup

// ViceHook exports newer than 0.3.4 are looked up at run time: a ViceMenu.asi reloaded (Insert) next to an older
// ViceHook.dll that the running game keeps locked still loads, and the rows say what is missing.
template <class F>
F vhExport(const char* name) {
    HMODULE m = GetModuleHandleW(L"ViceHook.dll");
    return m ? reinterpret_cast<F>(GetProcAddress(m, name)) : nullptr;
}
using GiveWeaponFn = BOOL (*)(Ped, uint32_t);
using GiveStartFn = uint32_t (*)(Ped, uint32_t);
using SpawnStartFn = uint32_t (*)(uint64_t, Vector3, float);
using AsyncStateFn = int (*)(uint32_t, Entity*);
using GetPartsFn = int (*)(Vehicle, uint32_t*, int);
using PartFn = BOOL (*)(Vehicle, uint32_t);

void notifyNeedsHook(const char* what) {
    notify(std::string(what) + ": needs the ViceHook.dll of 2026-12-13 (copy it while the game is closed)");
}

// ---------------------------------------------------------------------------
// Typing a name into a row (Enter keeps, Esc cancels). Keys arrive on the keyboard thread (textEditKey, called from
// onKey); the fiber shows the text in the row and runs the callback (tickTextEdit).
// ---------------------------------------------------------------------------
constexpr size_t kMaxTypedName = 40;
std::mutex g_textEditLock;
std::string g_textEditBuf;
std::atomic<bool> g_textEditDone{false}, g_textEditCancel{false};
std::function<void(std::string)> g_textEditThen;
std::function<void()> g_textEditOnCancel;
int g_textEditPage = -1, g_textEditRow = -1;
std::string g_textEditLabel;

bool textEditKey(DWORD vk, BYTE scanCode) {
    if (vk == VK_RETURN) { g_textEditDone = true; g_textEdit = false; return true; }
    if (vk == VK_ESCAPE) { g_textEditCancel = true; g_textEdit = false; return true; }
    std::lock_guard<std::mutex> lock(g_textEditLock);
    if (vk == VK_BACK) { popUtf8(g_textEditBuf); return true; }
    const std::string typed = typedUtf8(vk, scanCode);
    if (typed.empty()) return vk != VK_F4;  // other keys are swallowed while typing, F4 still closes the menu
    if (g_textEditBuf.size() + typed.size() <= kMaxTypedName) g_textEditBuf += typed;
    return true;
}

// A name as files keep it: printable, no tabs or line breaks, '|' replaced, trimmed, at most kMaxTypedName bytes.
std::string cleanTypedName(std::string s) {
    for (char& c : s)
        if (static_cast<unsigned char>(c) < 0x20 || c == '|') c = ' ';
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    while (!s.empty() && s.back() == ' ') s.pop_back();
    if (s.size() > kMaxTypedName) s.resize(kMaxTypedName);
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();  // no cut UTF-8
    return s;
}

void startTextEdit(int page, const std::string& rowLabel, std::function<void(std::string)> then,
                   std::function<void()> onCancel = nullptr) {
    Item* row = pageRow(page, rowLabel);
    if (!row) return;
    {
        std::lock_guard<std::mutex> lock(g_textEditLock);
        g_textEditBuf.clear();
    }
    g_textEditPage = page;
    g_textEditRow = static_cast<int>(row - g_pages[static_cast<size_t>(page)].items.data());
    g_textEditLabel = rowLabel;
    g_textEditThen = std::move(then);
    g_textEditOnCancel = std::move(onCancel);
    g_textEditDone = g_textEditCancel = false;
    g_textEdit = true;
    notify("Type a name - Enter keeps it, Esc cancels");
}

// Menu redesign (2026-12-19): the context panel shows a name being typed into a row of a page that is not on screen.
int textEditPage() { return g_textEdit ? g_textEditPage : -1; }
std::string textEditShown() {
    if (!g_textEdit || g_textEditPage < 0) return {};
    const auto& items = g_pages[static_cast<size_t>(g_textEditPage)].items;
    return g_textEditRow >= 0 && static_cast<size_t>(g_textEditRow) < items.size() ? items[static_cast<size_t>(g_textEditRow)].label
                                                                                 : std::string();
}

void tickTextEdit() {
    if (g_textEditPage < 0) return;
    auto& items = g_pages[static_cast<size_t>(g_textEditPage)].items;
    Item* row = g_textEditRow >= 0 && static_cast<size_t>(g_textEditRow) < items.size() ? &items[static_cast<size_t>(g_textEditRow)] : nullptr;
    std::string text;
    {
        std::lock_guard<std::mutex> lock(g_textEditLock);
        text = g_textEditBuf;
    }
    if (g_textEdit && row) {
        row->label = "Name: " + text + "_";
        return;
    }
    if (row) row->label = g_textEditLabel;
    const int page = g_textEditPage;
    g_textEditPage = g_textEditRow = -1;
    auto then = std::move(g_textEditThen);
    g_textEditThen = nullptr;
    auto onCancel = std::move(g_textEditOnCancel);
    g_textEditOnCancel = nullptr;
    if (g_textEditCancel.exchange(false)) {
        g_textEditDone = false;
        if (onCancel) onCancel();
        return notify("Cancelled");
    }
    if (g_textEditDone.exchange(false) && then) then(cleanTypedName(text));
    (void)page;
}

// Rebuilding a page while it is shown: the cursor stays on the same row number if it still exists.
void replacePageItems(int page, std::vector<Item> items) {
    g_pages[static_cast<size_t>(page)].items = std::move(items);
    const int last = std::max(0, static_cast<int>(g_pages[static_cast<size_t>(page)].items.size()) - 1);
    if (static_cast<size_t>(page) < g_cursor.size()) g_cursor[static_cast<size_t>(page)] = std::clamp(g_cursor[static_cast<size_t>(page)], 0, last);
}

std::vector<std::string> splitTabs(const std::string& line, char sep = '\t') {
    std::vector<std::string> f;
    size_t start = 0;
    for (size_t at; (at = line.find(sep, start)) != std::string::npos; start = at + 1) f.push_back(line.substr(start, at - start));
    f.push_back(line.substr(start));
    return f;
}

// Writes a whole file through a temporary one, so a crash mid-write never leaves half a file.
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text) {
    if (path.empty()) return false;
    auto tmp = path;
    tmp += L".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << text;
        if (!out) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

// ---------------------------------------------------------------------------
// Teleport to a point, the waypoint's way: held over it until the ground has loaded. Saved positions are exact and go
// straight there.
// ---------------------------------------------------------------------------
void startTeleportTo(Vector3 dest, const std::string& what) {
    beginTeleport(dest, what);
}

// ---------------------------------------------------------------------------
// Saved positions (ViceHook 0.8.0): as many as you like, each with a name. ViceMenu_Positions.ini beside the menu,
// one per line: x y z heading name.
// ---------------------------------------------------------------------------
struct SavedPosition { std::string name; Vector3 at; float heading; };
std::vector<SavedPosition> g_positions;
bool g_positionsRead = false;
int g_positionForget = 0;
void rebuildPositionsPage();

void readPositions() {
    g_positionsRead = true;
    g_positions.clear();
    std::ifstream in(menuFile(L"ViceMenu_Positions.ini"), std::ios::binary);
    std::string line;
    while (in && std::getline(in, line) && g_positions.size() < 1000) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        float x, y, z, h;
        int used = 0;
        if (sscanf(line.c_str(), "%f %f %f %f %n", &x, &y, &z, &h, &used) < 4) continue;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || std::fabs(x) > 20000.f || std::fabs(y) > 20000.f) continue;
        std::string name = cleanTypedName(line.substr(static_cast<size_t>(used)));
        if (name.empty()) name = "Position " + std::to_string(g_positions.size() + 1);
        g_positions.push_back({name, vec(x, y, z), h});
    }
}

bool writePositions() {
    std::string text = "# VINCO saved positions: x y z heading name (one per line)\n";
    char b[96];
    for (const auto& p : g_positions) {
        snprintf(b, sizeof(b), "%.2f %.2f %.2f %.1f ", p.at.x, p.at.y, p.at.z, p.heading);
        text += b + p.name + "\n";
    }
    return writeFileAtomic(menuFile(L"ViceMenu_Positions.ini"), text);
}

void savePositionHere(std::string name) {
    if (!g_positionsRead) readPositions();
    if (g_positions.size() >= 1000) return notify("1000 positions saved: forget some first");
    if (name.empty()) name = "Position " + std::to_string(g_positions.size() + 1);
    const Entity e = mover();
    g_positions.push_back({name, ENTITY::GET_ENTITY_COORDS(e, FALSE), ENTITY::GET_ENTITY_HEADING(e)});
    notify(writePositions() ? "Saved position: " + name : std::string("Positions: writing ViceMenu_Positions.ini failed"));
    rebuildPositionsPage();
}

void goToPosition(size_t i) {
    if (i >= g_positions.size()) return;
    const auto& p = g_positions[i];
    const Entity e = mover();
    STREAMING::REQUEST_COLLISION_AT_COORD(p.at);
    teleport(e, p.at);
    ENTITY::SET_ENTITY_HEADING(e, p.heading);
    notify("Teleported to " + p.name);
}

void rebuildPositionsPage() {
    if (!g_positionsRead) readPositions();
    std::vector<Item> items;
    items.push_back(section("Save"));
    items.push_back(described(action("Save here with a name", [] {
        startTextEdit(POSITIONS_P, "Save here with a name", [](std::string name) { savePositionHere(std::move(name)); });
    }), "Type the name on the keyboard, Enter saves (an empty name becomes Position N), Esc cancels. Kept in "
        "ViceMenu_Positions.ini beside the menu: x y z heading name per line."));
    items.push_back(described(action("Save here (Position N)", [] { savePositionHere(""); }),
        "Saves where you (or the vehicle you drive) are at once, named Position N."));
    items.push_back(section("Saved positions (" + std::to_string(g_positions.size()) + ")"));
    if (g_positions.empty()) items.push_back(described(action("No saved positions yet", [] {}), "Save one above."));
    for (size_t i = 0; i < g_positions.size(); ++i) {
        char where[64];
        snprintf(where, sizeof(where), "%.0f %.0f %.0f", g_positions[i].at.x, g_positions[i].at.y, g_positions[i].at.z);
        items.push_back(described(action(g_positions[i].name, [i] { goToPosition(i); }),
            std::string("Teleports straight there (") + where + ") and turns you the way you faced. Undo last teleport goes back."));
    }
    if (!g_positions.empty()) {
        items.push_back(section("Forget"));
        std::vector<std::string> names;
        for (const auto& p : g_positions) names.push_back(p.name);
        g_positionForget = std::clamp(g_positionForget, 0, static_cast<int>(names.size()) - 1);
        items.push_back(described(choice("Position to forget", &g_positionForget, names), "Pick it, then Forget it."));
        items.push_back(confirmed(action("Forget it", [] {
            if (g_positionForget < 0 || static_cast<size_t>(g_positionForget) >= g_positions.size()) return;
            const std::string name = g_positions[static_cast<size_t>(g_positionForget)].name;
            g_positions.erase(g_positions.begin() + g_positionForget);
            notify(writePositions() ? "Forgot " + name : std::string("Positions: writing ViceMenu_Positions.ini failed"));
            rebuildPositionsPage();
        }), "Forget the selected saved position?", true));
    }
    replacePageItems(POSITIONS_P, std::move(items));
}

// ---------------------------------------------------------------------------
// Landmarks (ViceHook 0.8.0): the story's 149 mission start points from the game's script data (build 1.0.2.1).
// ---------------------------------------------------------------------------
void buildLandmarksPage() {
    std::vector<Item> items;
    items.push_back(section(std::to_string(std::size(vhup::kLandmarks)) + " mission start points, A-Z"));
    for (size_t i = 0; i < std::size(vhup::kLandmarks); ++i) {
        const auto& l = vhup::kLandmarks[i];
        items.push_back(described(action(l.name, [i] {
            const auto& m = vhup::kLandmarks[i];
            startTeleportTo(vec(m.x, m.y, m.z), m.name);
        }), "Mission start point from the game's script data (ViceHook 0.8.0's list). Held high above it until the "
            "ground has loaded, then put down; Undo last teleport goes back."));
    }
    g_pages[LANDMARKS_P] = {"Landmarks", std::move(items)};
}

// ---------------------------------------------------------------------------
// Prop editor (ViceHook 0.8.0): the props spawned through the menu, moved along the map's axes or turned in steps,
// frozen where they are put. Sets: "ViceMenu props\<name>.txt", one prop per line: 0xMODEL x y z pitch roll yaw
// (degrees; the rotation natives take radians, so the menu converts).
// ---------------------------------------------------------------------------
int g_propPick = 0, g_propStep = 1, g_propSetPick = 0;
std::vector<size_t> g_propIndex;        // into g_spawned: the props that still exist
std::vector<std::string> g_propSetNames;
const float kPropMove[] = {0.05f, 0.25f, 1.0f, 5.0f};
const float kPropTurn[] = {1.f, 5.f, 15.f, 45.f};
constexpr float kDegToRad = 3.14159265f / 180.f;
void rebuildPropEditorPage();

std::filesystem::path propSetFolder() { return menuFile(L"ViceMenu props"); }

void readPropSetNames() {
    g_propSetNames.clear();
    std::error_code ec;
    for (const auto& f : std::filesystem::directory_iterator(propSetFolder(), ec))
        if (f.path().extension() == L".txt") g_propSetNames.push_back(f.path().stem().u8string());
    std::sort(g_propSetNames.begin(), g_propSetNames.end());
}

Entity pickedProp() {
    if (g_propPick < 0 || static_cast<size_t>(g_propPick) >= g_propIndex.size()) return Entity{};
    const size_t i = g_propIndex[static_cast<size_t>(g_propPick)];
    if (i >= g_spawned.size() || !ENTITY::DOES_ENTITY_EXIST(g_spawned[i].e)) return Entity{};
    return g_spawned[i].e;
}

void propMove(float dx, float dy, float dz) {
    const Entity e = pickedProp();
    if (!e.valid()) return notify("Prop editor: pick a prop that still exists (Refresh)");
    const float s = kPropMove[std::clamp(g_propStep, 0, 3)];
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    placeAt(e, vec(p.x + dx * s, p.y + dy * s, p.z + dz * s));
}

// Rotation order 2 (as ViceHook's flip and prop editor use it): x pitch, y roll, z yaw; radians.
void propTurn(float pitch, float roll, float yaw) {
    const Entity e = pickedProp();
    if (!e.valid()) return notify("Prop editor: pick a prop that still exists (Refresh)");
    const float s = kPropTurn[std::clamp(g_propStep, 0, 3)] * kDegToRad;
    Vector3 r = ENTITY::GET_ENTITY_ROTATION(e, 2);
    r.x += pitch * s, r.y += roll * s, r.z += yaw * s;
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    ENTITY::SET_ENTITY_ROTATION(e, r, 2, TRUE);
}

void propLevel() {
    const Entity e = pickedProp();
    if (!e.valid()) return notify("Prop editor: pick a prop that still exists (Refresh)");
    const Vector3 r = ENTITY::GET_ENTITY_ROTATION(e, 2);
    ENTITY::SET_ENTITY_ROTATION(e, vec(0.f, 0.f, r.z), 2, TRUE);
}

void propDelete(bool all) {
    int gone = 0;
    for (size_t k = 0; k < g_propIndex.size(); ++k) {
        if (!all && static_cast<int>(k) != g_propPick) continue;
        const size_t i = g_propIndex[k];
        if (i >= g_spawned.size() || !ENTITY::DOES_ENTITY_EXIST(g_spawned[i].e)) continue;
        Entity copy = g_spawned[i].e;
        ENTITY::DELETE_ENTITY(static_cast<Any>(reinterpret_cast<uintptr_t>(&copy)));
        gone += ENTITY::DOES_ENTITY_EXIST(g_spawned[i].e) ? 0 : 1;
    }
    notify("Prop editor: " + std::to_string(gone) + " prop(s) deleted");
    rebuildPropEditorPage();
}

void propSaveSet(std::string name) {
    if (name.empty()) return notify("Prop set: a name is needed");
    for (char& c : name)
        if (strchr("\\/:*?\"<>", c)) c = '_';
    std::string text = "# VINCO prop set: 0xMODEL x y z pitch roll yaw (degrees)\n";
    int n = 0;
    char b[160];
    for (size_t i : g_propIndex) {
        if (i >= g_spawned.size() || !ENTITY::DOES_ENTITY_EXIST(g_spawned[i].e)) continue;
        const Entity e = g_spawned[i].e;
        const Vector3 p = ENTITY::GET_ENTITY_COORDS(e, FALSE), r = ENTITY::GET_ENTITY_ROTATION(e, 2);
        snprintf(b, sizeof(b), "0x%016llX %.3f %.3f %.3f %.2f %.2f %.2f\n",
                 static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(e)), p.x, p.y, p.z, r.x / kDegToRad,
                 r.y / kDegToRad, r.z / kDegToRad);
        text += b;
        ++n;
    }
    if (!n) return notify("Prop set: no spawned prop exists to save");
    std::error_code ec;
    std::filesystem::create_directories(propSetFolder(), ec);
    const bool ok = writeFileAtomic(propSetFolder() / std::filesystem::u8path(name + ".txt"), text);
    notify(ok ? "Prop set " + name + " saved (" + std::to_string(n) + " props)" : std::string("Prop set: writing failed"));
    rebuildPropEditorPage();
}

void propLoadSet() {
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    if (g_propSetPick < 0 || static_cast<size_t>(g_propSetPick) >= g_propSetNames.size()) return notify("Prop set: none picked");
    const std::string name = g_propSetNames[static_cast<size_t>(g_propSetPick)];
    std::ifstream in(propSetFolder() / std::filesystem::u8path(name + ".txt"), std::ios::binary);
    std::string line;
    int made = 0, failed = 0;
    while (in && std::getline(in, line) && made + failed < 500) {
        if (line.empty() || line[0] == '#') continue;
        unsigned long long key = 0;
        float x, y, z, pitch, roll, yaw;
        if (sscanf(line.c_str(), "%llx %f %f %f %f %f %f", &key, &x, &y, &z, &pitch, &roll, &yaw) != 7 || !key) continue;
        Object o{};
        if (!spawnObject(key, vec(x, y, z), &o) || !o.valid()) { ++failed; continue; }
        rememberSpawn(o, "object", key);
        ENTITY::SET_ENTITY_ROTATION(o, vec(pitch * kDegToRad, roll * kDegToRad, yaw * kDegToRad), 2, TRUE);
        ENTITY::FREEZE_ENTITY_POSITION(o, TRUE);
        ++made;
    }
    notify("Prop set " + name + ": " + std::to_string(made) + " placed" + (failed ? ", " + std::to_string(failed) + " refused (log)" : ""));
    rebuildPropEditorPage();
}

void rebuildPropEditorPage() {
    g_propIndex.clear();
    std::vector<std::string> props;
    for (size_t i = 0; i < g_spawned.size(); ++i) {
        if (g_spawned[i].what != "object" || !ENTITY::DOES_ENTITY_EXIST(g_spawned[i].e)) continue;
        g_propIndex.push_back(i);
        char b[64];
        snprintf(b, sizeof(b), "Prop %zu (%016llX)", g_propIndex.size(),
                 static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(g_spawned[i].e)));
        props.push_back(b);
    }
    if (props.empty()) props.push_back("no spawned prop - spawn one in the Prop Library");
    g_propPick = std::clamp(g_propPick, 0, static_cast<int>(props.size()) - 1);
    readPropSetNames();
    std::vector<std::string> sets = g_propSetNames;
    if (sets.empty()) sets.push_back("no saved set yet");
    g_propSetPick = std::clamp(g_propSetPick, 0, static_cast<int>(sets.size()) - 1);
    std::vector<Item> items;
    items.push_back(section("Prop"));
    items.push_back(described(action("Refresh prop list", [] { rebuildPropEditorPage(); notify("Prop list refreshed"); }),
        "Lists the props spawned through the menu this session that still exist (Prop Library, prop sets)."));
    items.push_back(described(choice("Prop", &g_propPick, props), "The prop the rows below move, turn or delete."));
    items.push_back(described(choice("Step", &g_propStep, {"0.05 m / 1 deg", "0.25 m / 5 deg", "1 m / 15 deg", "5 m / 45 deg"}),
        "How far one press moves or turns."));
    items.push_back(section("Move (map axes)"));
    items.push_back(action("East +X", [] { propMove(1, 0, 0); }));
    items.push_back(action("West -X", [] { propMove(-1, 0, 0); }));
    items.push_back(action("North +Y", [] { propMove(0, 1, 0); }));
    items.push_back(action("South -Y", [] { propMove(0, -1, 0); }));
    items.push_back(action("Up", [] { propMove(0, 0, 1); }));
    items.push_back(action("Down", [] { propMove(0, 0, -1); }));
    items.push_back(section("Turn"));
    items.push_back(action("Turn left", [] { propTurn(0, 0, 1); }));
    items.push_back(action("Turn right", [] { propTurn(0, 0, -1); }));
    items.push_back(action("Tilt forward", [] { propTurn(1, 0, 0); }));
    items.push_back(action("Tilt back", [] { propTurn(-1, 0, 0); }));
    items.push_back(action("Roll left", [] { propTurn(0, -1, 0); }));
    items.push_back(action("Roll right", [] { propTurn(0, 1, 0); }));
    items.push_back(described(action("Level it", [] { propLevel(); }), "Pitch and roll back to 0, the heading stays."));
    items.push_back(section("Delete"));
    items.push_back(confirmed(action("Delete this prop", [] { propDelete(false); }), "Delete the selected prop?", true));
    items.push_back(confirmed(action("Delete all my props", [] { propDelete(true); }), "Delete every prop spawned through the menu?", true));
    items.push_back(section("Prop sets"));
    items.push_back(described(action("Save all props as a set", [] {
        startTextEdit(PROP_EDITOR_P, "Save all props as a set", [](std::string name) { propSaveSet(std::move(name)); });
    }), "Type the set's name, Enter saves every listed prop to \"ViceMenu props\\<name>.txt\" beside the menu."));
    items.push_back(described(choice("Prop set", &g_propSetPick, sets), "Sets saved in the \"ViceMenu props\" folder."));
    items.push_back(described(action("Load the set", [] { propLoadSet(); }),
        "Spawns every prop of the set where it was saved, turned and frozen (needs SETTINGS > Labs > experimental spawning)."));
    replacePageItems(PROP_EDITOR_P, std::move(items));
}

// ---------------------------------------------------------------------------
// Saved cars (ViceHook 0.9.0's Garage): the car you sit in, saved by name with its whole part list (paint, tint,
// rims, neon, body parts and trim, performance parts). Spawned again exactly so: the model's own parts it didn't have
// come off, each saved part goes on. ViceMenu_Cars.txt beside the menu: name|0xMODEL|id,id,...
// ---------------------------------------------------------------------------
struct SavedCar { std::string name; uint64_t model; std::vector<uint32_t> parts; };
std::vector<SavedCar> g_cars;
bool g_carsRead = false;
int g_carForget = 0;
int g_carPick = 0;  // 2026-12-20: "Saved car" for Spawn and get in / Update it with the car I'm in
void rebuildSavedCarsPage();

void readCars() {
    g_carsRead = true;
    g_cars.clear();
    std::ifstream in(menuFile(L"ViceMenu_Cars.txt"), std::ios::binary);
    std::string line;
    while (in && std::getline(in, line) && g_cars.size() < 500) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const auto f = splitTabs(line, '|');
        if (f.size() != 3) continue;
        SavedCar c{cleanTypedName(f[0]), std::strtoull(f[1].c_str(), nullptr, 16), {}};
        if (!c.model) continue;
        for (const auto& id : splitTabs(f[2], ','))
            if (!id.empty() && c.parts.size() < 4096) c.parts.push_back(static_cast<uint32_t>(std::strtoul(id.c_str(), nullptr, 16)));
        g_cars.push_back(std::move(c));
    }
}

bool writeCars() {
    std::string text = "# VINCO saved cars: name|0xMODEL|part ids (hex, comma separated)\n";
    char b[32];
    for (const auto& c : g_cars) {
        snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(c.model));
        text += c.name + "|" + b + "|";
        for (size_t i = 0; i < c.parts.size(); ++i) {
            snprintf(b, sizeof(b), "%s%08X", i ? "," : "", c.parts[i]);
            text += b;
        }
        text += "\n";
    }
    return writeFileAtomic(menuFile(L"ViceMenu_Cars.txt"), text);
}

void saveCarHere(std::string name) {
    const auto getParts = vhExport<GetPartsFn>("getVehicleParts");
    if (!getParts) return notifyNeedsHook("Saved cars");
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Saved cars: sit in the car first");
    std::vector<uint32_t> parts(4096);
    const int n = getParts(v, parts.data(), static_cast<int>(parts.size()));
    if (n < 0) return notify("Saved cars: the part list is not readable (ViceHook log says why)");
    parts.resize(static_cast<size_t>(std::min(n, 4096)));
    if (!g_carsRead) readCars();
    if (name.empty()) name = "Car " + std::to_string(g_cars.size() + 1);
    g_cars.push_back({name, ENTITY::GET_ENTITY_MODEL(v), std::move(parts)});
    notify(writeCars() ? "Saved car " + name + " (" + std::to_string(n) + " parts)" : std::string("Saved cars: writing failed"));
    rebuildSavedCarsPage();
}

// VEHICLE > Garage cards (menu redesign): the saved cars without their parts.
size_t savedCarCount() {
    if (!g_carsRead) readCars();
    return g_cars.size();
}
std::string savedCarName(size_t i) { return i < g_cars.size() ? g_cars[i].name : std::string(); }
uint64_t savedCarModel(size_t i) { return i < g_cars.size() ? g_cars[i].model : 0; }
size_t savedCarParts(size_t i) { return i < g_cars.size() ? g_cars[i].parts.size() : 0; }

void spawnSavedCar(size_t i) {
    if (i >= g_cars.size()) return;
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    const auto getParts = vhExport<GetPartsFn>("getVehicleParts");
    const auto addPart = vhExport<PartFn>("addVehiclePart");
    const auto removePart = vhExport<PartFn>("removeVehiclePart");
    if (!getParts || !addPart || !removePart) return notifyNeedsHook("Saved cars");
    const SavedCar& c = g_cars[i];
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 5.f, 0.f));
    Vehicle v{};
    if (!spawnVehicle(c.model, at, ENTITY::GET_ENTITY_HEADING(me()), &v) || !v.valid())
        return notify("Saved cars: the game refused " + c.name + " (model missing? ViceHook log says why)");
    rememberSpawn(v, "vehicle", c.model);
    seatIfAsked(v, c.name.c_str());
    std::vector<uint32_t> has(4096);
    const int n = getParts(v, has.data(), static_cast<int>(has.size()));
    int removed = 0, missing = 0;
    for (int k = 0; k < std::min(n, 4096); ++k)
        if (std::find(c.parts.begin(), c.parts.end(), has[static_cast<size_t>(k)]) == c.parts.end())
            removed += removePart(v, has[static_cast<size_t>(k)]) ? 1 : 0;
    for (uint32_t id : c.parts) missing += addPart(v, id) ? 0 : 1;
    char b[160];
    snprintf(b, sizeof(b), "ViceMenu: saved car %s: %zu parts, %d of the model's own removed, %d not taken", c.name.c_str(),
             c.parts.size(), removed, missing);
    logLine(b);
    notify(c.name + " is here (" + std::to_string(c.parts.size()) + " parts" + (missing ? ", " + std::to_string(missing) + " not taken" : "") + ")");
}

// 2026-12-20: the chosen saved car gets the model and part list of the car you sit in (same name).
void updateSavedCar(size_t i) {
    if (i >= g_cars.size()) return;
    const auto getParts = vhExport<GetPartsFn>("getVehicleParts");
    if (!getParts) return notifyNeedsHook("Saved cars");
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Saved cars: sit in the car first");
    std::vector<uint32_t> parts(4096);
    const int n = getParts(v, parts.data(), static_cast<int>(parts.size()));
    if (n < 0) return notify("Saved cars: the part list is not readable (ViceHook log says why)");
    parts.resize(static_cast<size_t>(std::min(n, 4096)));
    g_cars[i].model = ENTITY::GET_ENTITY_MODEL(v);
    g_cars[i].parts = std::move(parts);
    notify(writeCars() ? "Updated " + g_cars[i].name + " (" + std::to_string(n) + " parts)" : std::string("Saved cars: writing failed"));
    rebuildSavedCarsPage();
}

void rebuildSavedCarsPage() {
    if (!g_carsRead) readCars();
    std::vector<Item> items;
    items.push_back(section("Save"));
    items.push_back(described(action("Save the car I'm in", [] {
        if (!myVehicle().valid()) return notify("Saved cars: sit in the car first");
        startTextEdit(SAVED_CARS_P, "Save the car I'm in", [](std::string name) { saveCarHere(std::move(name)); });
    }), "Type a name, Enter saves the car's model and its whole part list (ViceHook 0.9.0's getVehicleParts: paint, "
        "tint, rims, neon, body parts, trim, performance) to ViceMenu_Cars.txt beside the menu. Damage, dirt and fuel "
        "are not saved."));
    items.push_back(section("Saved cars (" + std::to_string(g_cars.size()) + ")"));
    if (g_cars.empty()) items.push_back(described(action("No saved cars yet", [] {}), "Sit in a car and save it above."));
    for (size_t i = 0; i < g_cars.size(); ++i)
        items.push_back(described(action(g_cars[i].name + "  (" + std::to_string(g_cars[i].parts.size()) + " parts)", [i] { spawnSavedCar(i); }),
            "Spawns the car 5 m in front of you and makes it exactly the saved one: parts it came with that the saved "
            "car didn't have come off, every saved part goes on (needs SETTINGS > Labs > experimental spawning)."));
    {  // 2026-12-20: one chosen car for the Garage tab
        items.push_back(section("Chosen car"));
        std::vector<std::string> names;
        for (const auto& c : g_cars) names.push_back(c.name);
        if (names.empty()) names.push_back("(no saved cars yet)");
        g_carPick = std::clamp(g_carPick, 0, static_cast<int>(names.size()) - 1);
        items.push_back(described(choice("Saved car", &g_carPick, names), "The saved car the two rows below use."));
        items.push_back(described(action("Spawn it and get in", [] {
            if (static_cast<size_t>(g_carPick) >= g_cars.size()) return notify("Saved cars: save a car first");
            spawnAndGetIn([] { spawnSavedCar(static_cast<size_t>(g_carPick)); });
        }), "Spawns the chosen saved car with all its parts and seats you at the wheel (needs SETTINGS > Labs > "
            "experimental spawning). In testing."));
        items.push_back(confirmed(described(action("Update it with the car I'm in", [] {
            if (static_cast<size_t>(g_carPick) >= g_cars.size()) return notify("Saved cars: save a car first");
            updateSavedCar(static_cast<size_t>(g_carPick));
        }), "The chosen saved car takes the model, paint and parts of the car you sit in; its name stays. For a car you "
            "tuned further after saving it. In testing."), "Overwrite the chosen saved car with the car you sit in?", true));
    }
    if (!g_cars.empty()) {
        items.push_back(section("Forget"));
        std::vector<std::string> names;
        for (const auto& c : g_cars) names.push_back(c.name);
        g_carForget = std::clamp(g_carForget, 0, static_cast<int>(names.size()) - 1);
        items.push_back(choice("Car to forget", &g_carForget, names));
        items.push_back(confirmed(action("Forget the car", [] {
            if (g_carForget < 0 || static_cast<size_t>(g_carForget) >= g_cars.size()) return;
            const std::string name = g_cars[static_cast<size_t>(g_carForget)].name;
            g_cars.erase(g_cars.begin() + g_carForget);
            notify(writeCars() ? "Forgot " + name : std::string("Saved cars: writing failed"));
            rebuildSavedCarsPage();
        }), "Forget the selected saved car?", true));
    }
    replacePageItems(SAVED_CARS_P, std::move(items));
}

// ---------------------------------------------------------------------------
// Give weapon, the game's way (ViceHook 0.6.0/0.6.1): VI_GIVE_ITEM_TO_PED_ASYNC as the game's own weapon cheats call
// it, with the WEAPONSPEC_* keys of the story item catalogue (117 weapons). Run in game under larp upstream.
// ---------------------------------------------------------------------------
int giveWeaponsGame(const vhup::GiveWeapon* list, int count) {
    const auto give = vhExport<GiveWeaponFn>("giveWeapon");
    if (!give) return notifyNeedsHook("Give weapon"), -1;
    int ok = 0;
    for (int i = 0; i < count; ++i) ok += give(me(), list[i].key) ? 1 : 0;
    return ok;
}

// One weapon for any person (bodyguards, riot, People Nearby). False: the DLL has no giveWeapon or the game refused.
bool giveWeaponTo(const Ped& p, uint32_t key) {
    const auto give = vhExport<GiveWeaponFn>("giveWeapon");
    if (!give) return notifyNeedsHook("Give weapon"), false;
    return give(p, key) != FALSE;
}
// The same for a crowd: hands the request over and goes on (0.1 s each otherwise, in which nothing else of the menu runs).
// The read-back is the caller's. With an older ViceHook.dll: the waiting call.
bool giveWeaponSoon(const Ped& p, uint32_t key) {
    static const auto start = vhExport<GiveStartFn>("giveWeaponStart");
    if (start && start(p, key)) return true;
    return giveWeaponTo(p, key);
}
// A person, created without waiting. Ticket 0: not possible (older ViceHook.dll or refused).
uint32_t spawnPersonSoon(uint64_t model, const Vector3& at, float heading) {
    static const auto start = vhExport<SpawnStartFn>("spawnPedStart");
    return start ? start(model, at, heading) : 0;
}
int spawnPersonState(uint32_t ticket, Ped* out) {  // 1 running, 2 done, 3 failed
    static const auto state = vhExport<AsyncStateFn>("asyncState");
    return state ? state(ticket, out) : 3;
}

// The item key of a Weapon Library entry: joaat of weaponspec_<name>_default (some melee weapons: _01a), taken only when
// the game's item list has it, so nothing is guessed. 0: no item of that name.
uint32_t weaponItemKey(const std::string& modelName) {
    if (modelName.rfind("weapon_", 0) != 0) return 0;
    for (const char* tail : {"_default", "_01a"}) {
        const uint32_t key = joaat(("weaponspec_" + modelName.substr(7) + tail).c_str());
        for (const auto& g : vhup::kWeapons)
            for (int i = 0; i < g.count; ++i)
                if (g.weapons[i].key == key) return key;
    }
    return 0;
}

// Weapon Library > GIVE: the game's own give, read back with the item key. The old way (the inventory request with the
// weapon type's hash) is refused for melee weapons and was never confirmed for the stun gun and thrown weapons; it
// stays for the few entries without an item key.
void giveLibraryWeapon(Hash weapon, const char* modelName) {
    const uint32_t key = weaponItemKey(modelName);
    if (!key) return giveWeapon(weapon, modelName);
    const Ped p = me();
    if (playerHasWeapon(p, key)) return notify(std::string("Weapon: you already own ") + modelName + " - use EQUIP IF OWNED");
    if (!giveWeaponTo(p, key)) return notify(std::string("Weapon: the game refused ") + modelName + " (ViceHook log)");
    for (int i = 0; i < 30 && !playerHasWeapon(p, key); ++i) WAIT(0);
    notify(std::string("Weapon: ") + modelName + (playerHasWeapon(p, key) ? " is in your inventory" : " was given but is not listed as yours"));
}

// The player's weapon sets (Weapons > Weapon set): groups of vhup::kWeapons by title.
int giveWeaponSetGame(int set) {
    static const std::vector<std::vector<std::string>> kSets = {
        {"Pistols", "SMGs", "Shotguns"},
        {"Pistols", "Revolvers"},
        {"Assault rifles", "Machine guns", "Launchers", "Thrown"},
        {"Sniper rifles", "Tactical rifles", "Pistols", "Melee"}};
    if (set < 0 || set >= static_cast<int>(kSets.size())) return 0;
    int total = 0;
    for (const auto& title : kSets[static_cast<size_t>(set)])
        for (const auto& g : vhup::kWeapons)
            if (title == g.title) {
                const int n = giveWeaponsGame(g.weapons, g.count);
                if (n < 0) return -1;
                total += n;
            }
    return total;
}

// "Give every weapon" leaves these out (ViceHook 0.10.1, #18): with them given, picking unarmed kept switching weapons.
bool wheelWeapons(const vhup::WeaponGroup& g) {
    const std::string title = g.title;
    return title != "Tools" && title != "Sports" && title != "Other";
}

void buildWeaponGivePage() {
    std::vector<Item> items;
    int total = 0;
    for (const auto& g : vhup::kWeapons)
        if (wheelWeapons(g)) total += g.count;
    items.push_back(described(action("Give every weapon (" + std::to_string(total) + ")", [] {
        int ok = 0, all = 0;
        for (const auto& g : vhup::kWeapons) {
            if (!wheelWeapons(g)) continue;
            const int n = giveWeaponsGame(g.weapons, g.count);
            if (n < 0) return;
            ok += n, all += g.count;
        }
        notify("Gave " + std::to_string(ok) + " of " + std::to_string(all) + " weapons (weapon wheel)");
    }), "Every weapon of the weapon wheel, one after the other; tools, sports items and Other are given on their own below, "
        "because with them picking unarmed kept switching weapons (takes a few seconds; presses made meanwhile "
        "are ignored). The game's own weapon-cheat call, run in game under larp by ViceHook 0.6.1."));
    for (size_t gi = 0; gi < std::size(vhup::kWeapons); ++gi) {
        const auto& g = vhup::kWeapons[gi];
        items.push_back(section(std::string(g.title) + " (" + std::to_string(g.count) + ")"));
        items.push_back(action(std::string("Give all ") + g.title, [gi] {
            const auto& gg = vhup::kWeapons[gi];
            const int n = giveWeaponsGame(gg.weapons, gg.count);
            if (n >= 0) notify(std::string(gg.title) + ": gave " + std::to_string(n) + " of " + std::to_string(gg.count));
        }));
        for (int wi = 0; wi < g.count; ++wi)
            items.push_back(described(action(g.weapons[wi].name, [gi, wi] {
                const auto& w = vhup::kWeapons[gi].weapons[wi];
                const int n = giveWeaponsGame(&w, 1);
                if (n >= 0) notify(n ? std::string("Gave ") + w.name : std::string("The game refused ") + w.name + " (log)");
            }), "VI_GIVE_ITEM_TO_PED_ASYNC with this weapon's WEAPONSPEC key, as the game's weapon cheats do."));
    }
    g_pages[WEAPON_GIVE_P] = {"Give Weapon (game method)", std::move(items)};
}

// ---------------------------------------------------------------------------
// Second menu keys (ViceHook 0.7.0: no numpad needed). Each menu key can have a second key; defaults: the arrows,
// Enter and Backspace. Keys page: pick a row, press the new key (Delete clears it, Esc keeps the old one).
// ViceMenu_Keys.ini beside the menu: name=virtual key code.
// ---------------------------------------------------------------------------
struct MenuKeyInfo { Key key; const char* name; const char* primary; int def; };
const MenuKeyInfo kMenuKeys[] = {
    // B by default (2026-12-19): for keyboards without F keys or with F keys behind Fn. Free in VODKA's default bindings
// and in the GTA PC style layout for Larp (M is the map there, P the pause menu), on every keyboard layout in the same
// place, away from W A S D, R, F and G. Typing into a search or a name never opens or closes the menu (handled first).
    {K_OPEN, "Open / close menu", "F4", 'B'},  // asked for in issue #2: F4 always works, the second key too
    {K_UP, "Up", "Num 8", VK_UP},           {K_DOWN, "Down", "Num 2", VK_DOWN},
    {K_LEFT, "Left", "Num 4", VK_LEFT},     {K_RIGHT, "Right", "Num 6", VK_RIGHT},
    {K_SELECT, "Select", "Num 5", VK_RETURN}, {K_BACK, "Back", "Num 0 / Esc", VK_BACK},
    {K_PREV, "Previous group", "Page Up", 0}, {K_NEXT, "Next group", "Page Down", 0},
    {K_TAB_PREV, "Previous page", "Num 7", 0}, {K_TAB_NEXT, "Next page", "Num 9", 0},
    {K_ALT, "Next control in a row", "Num .", 0}, {K_HUB, "Catalogues", "Num *", 0}, {K_SEARCH, "Search", "Num /", 0},
    {K_PIN, "Pin a row to Home", "Num +", 0},  // menu redesign 2026-12-19
};
void rebuildKeysPage();

std::string vkName(int vk) {
    if (!vk) return "none";
    UINT sc = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    switch (vk) {  // extended keys: GetKeyNameText needs the extended bit
        case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
        case VK_INSERT: case VK_DELETE: case VK_DIVIDE: sc |= 0x100; break;
    }
    wchar_t w[48] = {};
    if (!GetKeyNameTextW(static_cast<LONG>(sc << 16), w, 48)) return "key " + std::to_string(vk);
    char u[96] = {};
    WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof(u), nullptr, nullptr);
    return u;
}

// The key a press is refused for, or "" when VK may be a second key.
std::string secondKeyRefusal(Key k, int vk) {
    if (vk == VK_F4) return "F4 opens the menu";
    if (vk == VK_INSERT) return "Insert reloads the plugins";
    if (vk >= VK_F5 && vk <= VK_F10) return "F5-F10 are larp's keys";
    if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON) return "mouse buttons are the menu's mouse";
    if (keyOfPrimary(static_cast<DWORD>(vk)) != K_NONE) return "it is already a menu key";
    for (int i = 0; i < K_COUNT; ++i)
        if (i != k && g_secondKey[i] == vk) return "it is already the second key of another menu key";
    return "";
}

void writeSecondKeys() {
    std::string text = "# VINCO second menu keys: name=virtual key code (0 = none)\n";
    for (const auto& m : kMenuKeys) text += std::string(m.name) + "=" + std::to_string(g_secondKey[m.key]) + "\n";
    writeFileAtomic(menuFile(L"ViceMenu_Keys.ini"), text);
}

void readSecondKeys() {
    for (const auto& m : kMenuKeys) g_secondKey[m.key] = m.def;
    std::ifstream in(menuFile(L"ViceMenu_Keys.ini"), std::ios::binary);
    std::string line;
    while (in && std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const int vk = std::atoi(line.c_str() + eq + 1);
        for (const auto& m : kMenuKeys)
            if (line.compare(0, eq, m.name) == 0 && vk >= 0 && vk < 256) g_secondKey[m.key] = vk;
    }
}

void tickKeyCapture() {
    const int got = g_keyCaptureGot.exchange(-1);
    if (got < 0) return;
    const int k = g_keyCaptureFor;
    g_keyCaptureFor = -1;
    if (k < 0) return;
    if (got == VK_ESCAPE) return notify("Keys: unchanged"), rebuildKeysPage();
    if (got == VK_DELETE) {
        g_secondKey[k] = 0;
    } else {
        const std::string why = secondKeyRefusal(static_cast<Key>(k), got);
        if (!why.empty()) return notify("Keys: " + vkName(got) + " refused - " + why), rebuildKeysPage();
        g_secondKey[k] = got;
    }
    writeSecondKeys();
    notify("Keys: second key is now " + vkName(g_secondKey[k]));
    rebuildKeysPage();
}

void rebuildKeysPage() {
    std::vector<Item> items;
    items.push_back(section("Second key of each menu key"));
    for (const auto& m : kMenuKeys) {
        const Key k = m.key;
        items.push_back(described(action(std::string(m.name) + ":  " + m.primary + "  /  " + vkName(g_secondKey[k]), [k] {
            g_keyCaptureFor = k;
            g_keyCaptureGot = -1;
            notify("Press the new key (Delete: none, Esc: keep)");
        }), k == K_OPEN
                ? "Select, then press a key that opens and closes the menu too, also while it is closed; F4 keeps working. "
                  "Default B, for keyboards without F keys (Delete sets none, Reset puts B back). "
                  "Pick a key that neither the game nor your layer uses (on VODKA and Larp for example F1 or F2; VIctory "
                  "uses F1-F3). F4, Insert, F5-F10 (VODKA, larp), mouse buttons and keys already in use are refused. Saved in "
                  "ViceMenu_Keys.ini, works at once."
                : "Select, then press the key that should do this too. F4, Insert, F5-F10 (VODKA, larp), mouse buttons and keys "
                  "already in use are refused. Saved in ViceMenu_Keys.ini."));
    }
    items.push_back(confirmed(action("Reset second keys", [] {
        for (const auto& m : kMenuKeys) g_secondKey[m.key] = m.def;
        writeSecondKeys();
        rebuildKeysPage();
        notify("Keys: B, arrows, Enter and Backspace again");
    }), "Put the second keys back to B (open / close), the arrows, Enter and Backspace?"));
    replacePageItems(KEYS_P, std::move(items));
}

// ---------------------------------------------------------------------------
// ViceMenu_Settings.ini read again when something else changed it (ViceHook 0.9.0, #17): checked once a second; read
// once its write time has held for half a second; the menu's own writes are skipped.
// ---------------------------------------------------------------------------
std::filesystem::file_time_type g_settingsSeen{};
ULONGLONG g_settingsNextLook = 0, g_settingsChangedAt = 0;

void noteOwnSettingsWrite() {
    std::error_code ec;
    g_settingsSeen = std::filesystem::last_write_time(menuFile(L"ViceMenu_Settings.ini"), ec);
    g_settingsChangedAt = 0;
}

void tickSettingsWatch() {
    const ULONGLONG now = GetTickCount64();
    if (now < g_settingsNextLook) return;
    g_settingsNextLook = now + 250;
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(menuFile(L"ViceMenu_Settings.ini"), ec);
    if (ec) return;
    if (g_settingsSeen == std::filesystem::file_time_type{}) { g_settingsSeen = t; return; }
    if (t == g_settingsSeen) { g_settingsChangedAt = 0; return; }
    static std::filesystem::file_time_type pending{};
    if (!g_settingsChangedAt || t != pending) { pending = t; g_settingsChangedAt = now; return; }
    if (now - g_settingsChangedAt < 500) return;
    g_settingsSeen = t;
    g_settingsChangedAt = 0;
    loadSettingsAtStart();
    if (!g_restorePending) return;
    g_restoreAt = now;  // put back on the next tick, not after the start's 5 s
    logLine("ViceMenu: ViceMenu_Settings.ini changed on disk - read again");
}

// ---------------------------------------------------------------------------
// About (ViceHook 0.7.0): versions, game build, layer, log path; Copy for bug report puts them on the clipboard.
// ---------------------------------------------------------------------------
std::string layerName() {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::string name = std::filesystem::path(exe).filename().u8string();
    if (GetModuleHandleW(L"SDL3.dll")) name += " (SDL 3: VODKA, larp or a fork)";
    return name;
}

// ---- Diagnostics (0.8.2, ROADMAP.md P0 stability): native validation, hook register, crash report, breadcrumb ----
namespace vhdiag {
const std::vector<std::pair<uint64_t, const char*>> kUsedNatives = {
#include "used_natives.inc"
};
// Every native the menu calls, checked once against the game: one summary line in the log, the missing ones by name.
const vhcompat::NativeReport& nativeReport() {
    static const vhcompat::NativeReport r = [] {
        auto rep = vhcompat::checkNatives(kUsedNatives, [](uint64_t id) { return nativeExists(id) != FALSE; });
        std::string line = "ViceMenu: natives: " + std::to_string(rep.used) + " used by the menu, " + std::to_string(rep.bound) +
                           " in this game";
        for (size_t i = 0; i < rep.missing.size() && i < 12; ++i) line += (i ? ", " : "; missing: ") + rep.missing[i];
        if (rep.missing.size() > 12) line += " and " + std::to_string(rep.missing.size() - 12) + " more";
        logLine(line.c_str());
        return rep;
    }();
    return r;
}
std::string fromExport(const char* name) {
    using Fn = uint32_t (*)(char*, uint32_t);
    const Fn f = vhExport<Fn>(name);
    if (!f) return {};
    const uint32_t need = f(nullptr, 0);
    if (!need) return {};
    std::string s(need, '\0');
    f(s.data(), need);
    s.resize(need ? need - 1 : 0);
    return s;
}
bool hasHookRegister() { return vhExport<uint32_t (*)(char*, uint32_t)>("getHookReport") != nullptr; }
// "Hooks: 13 of 14 on (off: SDL_GetGamepadAxis)"
std::string hookLine() {
    if (!hasHookRegister()) return "Hooks: this ViceHook.dll has no hook register (older than 0.8.2)";
    const std::string rep = fromExport("getHookReport");
    int on = 0, all = 0;
    std::string off;
    size_t start = 0;
    for (size_t nl; start < rep.size(); start = nl + 1) {
        nl = rep.find('\n', start);
        if (nl == std::string::npos) nl = rep.size();
        const std::string line = rep.substr(start, nl - start);
        const size_t tab = line.find('\t');
        if (tab == std::string::npos) continue;
        ++all;
        if (line.compare(tab + 1, 2, "on") == 0 && line.compare(tab + 1, 3, "off") != 0) ++on;
        else off += (off.empty() ? "" : ", ") + line.substr(0, tab);
    }
    return "Hooks: " + std::to_string(on) + " of " + std::to_string(all) + " on" + (off.empty() ? "" : " (off: " + off + ")");
}
std::string lastCrash() { return fromExport("getLastCrashReport"); }
void crumb(const std::string& what) {
    using Fn = void (*)(const char*);
    static const Fn f = vhExport<Fn>("setBreadcrumb");
    if (f) f(what.c_str());
}
}  // namespace vhdiag
void vhCrumb(const std::string& what) { vhdiag::crumb(what); }

// Privacy: only the log's file name goes into the text (no Windows user folder), because users paste it publicly.
std::string aboutText() {
    const uint32_t hook = getHookVersion();
    char b[512];
    snprintf(b, sizeof(b),
             "VINCO (ViceMenu) build %s %s\nViceHook %u.%u.%u\nGame build %u%s\nLayer: %s\nLog: %s\n"
             "ViceHook 0.9 exports: giveWeapon %s, vehicle parts %s, script clock %s",
             __DATE__, __TIME__, (hook >> 16) & 0xFF, (hook >> 8) & 0xFF, hook & 0xFF, getGameVersion(),
             vhcompat::known() ? " (Xbox Series 1.0.2.1, supported)" : " (not supported)", layerName().c_str(),
             ("<mods folder>\\ViceLogs\\" + runLogPath("ViceMenu").filename().u8string()).c_str(), vhExport<GiveWeaponFn>("giveWeapon") ? "yes" : "no",
             vhExport<GetPartsFn>("getVehicleParts") ? "yes" : "no",
             vhExport<BOOL (*)(BOOL)>("setScriptClockFrozen") ? "yes" : "no");
    // 0.8.2: the compatibility layer, the native check, the hook register and the last crash in one place
    std::string s = b;
    s += "\n" + vhcompat::describe(getGameVersion());
    const auto& nat = vhdiag::nativeReport();
    s += "\nNatives: " + std::to_string(nat.bound) + " of the " + std::to_string(nat.used) + " the menu uses are in this game";
    for (size_t i = 0; i < nat.missing.size() && i < 6; ++i) s += (i ? ", " : " (missing: ") + nat.missing[i];
    if (!nat.missing.empty()) s += nat.missing.size() > 6 ? ", ...)" : ")";
    s += "\n" + vhdiag::hookLine();
    const std::string crash = vhdiag::lastCrash();
    s += "\nLast crash report: " + (crash.empty() ? std::string("none") : crash.substr(6, crash.find('\n') - 6));
    return s;
}

#include "update_check.h"
#include <shellapi.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
namespace vhupdate {
bool g_atStart = false, g_beta = false;   // SETTINGS > System > Updates, both off by default
std::atomic<int> g_state{0};              // 0 idle, 1 asking (worker thread), 2 answer ready for the script thread
std::mutex g_lock;
std::string g_answer, g_last = "not checked in this session";
bool g_quiet = false, g_found = false, g_startDone = false;
uint64_t g_inWorldSince = 0;

// One HTTPS GET of the public release list. No cookies, no data about the player; 10 s at most.
std::string fetch(std::string* why) {
    std::string body;
    HINTERNET s = WinHttpOpen(L"VINCO-update-check", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return *why = "no internet library", body;
    WinHttpSetTimeouts(s, 5000, 5000, 5000, 10000);
    HINTERNET c = WinHttpConnect(s, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", L"/repos/BattleOnTheRock/VINCO/releases?per_page=20", nullptr,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                    : nullptr;
    DWORD status = 0, size = sizeof(status);
    if (r && WinHttpAddRequestHeaders(r, L"Accept: application/vnd.github+json", static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD) &&
        WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr) &&
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) {
        char buf[8192];
        DWORD got = 0;
        while (body.size() < (1u << 20) && WinHttpReadData(r, buf, sizeof(buf), &got) && got) body.append(buf, got);
        if (status != 200) *why = "GitHub answered " + std::to_string(status), body.clear();
    } else {
        *why = "GitHub could not be reached (error " + std::to_string(GetLastError()) + ")";
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return body;
}
void ask(bool quiet) {
    int idle = 0;
    if (!g_state.compare_exchange_strong(idle, 1)) {
        if (!quiet) notify("Update check: already asking");
        return;
    }
    g_quiet = quiet;
    const bool beta = g_beta;
    if (!quiet) notify("Update check: asking GitHub...");
    std::thread([beta] {
        std::string why;
        const std::string body = fetch(&why);
        const std::string tag = why.empty() ? newer(parseReleases(body), vhcompat::kVersion, beta) : std::string();
        std::lock_guard<std::mutex> lock(g_lock);
        g_found = !tag.empty();
        if (!why.empty()) g_answer = "Update check: " + why;
        else if (tag.empty()) g_answer = std::string("VINCO ") + vhcompat::kVersion + " is up to date" + (beta ? " (beta channel on)" : "");
        else g_answer = "VINCO " + tag + " is out (you have " + vhcompat::kVersion + "): github.com/BattleOnTheRock/VINCO/releases";
        g_last = g_answer;
        g_state = 2;
    }).detach();
}
void tick() {
    if (g_state == 2) {
        std::string text;
        bool say;
        {
            std::lock_guard<std::mutex> lock(g_lock);
            text = g_answer;
            say = !g_quiet || g_found;  // at start: only when there is something new
        }
        logLine(("ViceMenu: " + text).c_str());
        if (say) notify(text);
        g_state = 0;
    }
    if (!g_atStart || g_startDone) return;
    if (!me().valid()) { g_inWorldSince = 0; return; }
    if (!g_inWorldSince) g_inWorldSince = GetTickCount64();
    if (GetTickCount64() - g_inWorldSince < 30000) return;  // after the saved settings are back (the switch is one)
    g_startDone = true;
    ask(true);
}
}  // namespace vhupdate

bool copyToClipboard(const std::string& utf8) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (n <= 0 || !OpenClipboard(nullptr)) return false;
    EmptyClipboard();
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, static_cast<size_t>(n) * sizeof(wchar_t));
    bool ok = false;
    if (mem) {
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, static_cast<wchar_t*>(GlobalLock(mem)), n);
        GlobalUnlock(mem);
        ok = SetClipboardData(CF_UNICODETEXT, mem) != nullptr;
        if (!ok) GlobalFree(mem);
    }
    CloseClipboard();
    return ok;
}

void buildDiagPage();  // below tickLua: it reads the Lua mods

void buildAboutPage() {
    std::vector<Item> items;
    items.push_back(section("About this build"));
    items.push_back(described(action("Bugs and wishes: github.com/BattleOnTheRock/VINCO/issues", [] {}),
        "VINCO is an independent project. ViceHook and its author are not involved and cannot help with it: "
        "please report VINCO bugs and wishes only in the VINCO repository."));
    std::string text = aboutText();
    size_t start = 0;
    for (size_t nl; start < text.size(); start = nl + 1) {
        nl = text.find('\n', start);
        if (nl == std::string::npos) nl = text.size();
        const std::string line = text.substr(start, nl - start);
        items.push_back(described(action(line, [] {}), line));
    }
    items.push_back(described(action("Copy for bug report", [] {
        notify(copyToClipboard(aboutText()) ? "Copied - paste it into an issue at github.com/BattleOnTheRock/VINCO"
                                            : "The clipboard refused it");
    }), "Puts the lines above on the clipboard as plain text. Report VINCO bugs only at "
        "github.com/BattleOnTheRock/VINCO/issues - VINCO is independent of ViceHook, so please never send VINCO "
        "reports to ViceHook or its author."));
    items.push_back(described(action("Show the last crash report", [] {
        const std::string crash = vhdiag::lastCrash();
        if (crash.empty()) return notify("No crash report - the game has not crashed with this ViceHook.dll");
        notify(copyToClipboard(crash) ? "Crash report copied - paste it into a bug report with the logs"
                                      : "The clipboard refused it");
    }), "If the game crashed in an earlier run, ViceHook.dll (0.8.2 or later) wrote a crash report into ViceLogs: the "
        "error, where it happened, the native that ran and the menu row you used last. This copies it for a bug report."));
    items.push_back(described(action("Refresh", [] { buildAboutPage(); }), "Reads the values again."));
    g_pages[ABOUT_P] = {"About", std::move(items)};
}


// ---------------------------------------------------------------------------
// Lua mods (ViceHook 0.9.0, menu/luahost.*, docs/lua-api.md): each mods\scripts\<mod>\main.lua runs in its own Lua 5.4
// state with a sandbox (no io, os.execute, package, require, debug; files only in its own folder; 50 million
// instructions per call, 64 MB). A mod that fails is turned off alone, with file and line in the log.
// ---------------------------------------------------------------------------
std::map<uint64_t, std::pair<std::string, lh::ModelKind>> g_luaModelByKey;
std::map<std::string, std::pair<uint64_t, lh::ModelKind>> g_luaModelByName;

void luaReadModels() {
    if (!g_luaModelByKey.empty() || !g_catalogLogger) return;
    const std::pair<const char*, lh::ModelKind> kinds[] = {
        {"vehicle", lh::VEHICLE}, {"ped", lh::PED}, {"animal", lh::PED}, {"object", lh::OBJECT}};
    for (const auto& [type, kind] : kinds)
        for (const auto& [key, name] : g_catalogLogger->DictionaryEntries(type, "spawn_key64")) {
            g_luaModelByKey.emplace(key, std::make_pair(name, kind));
            g_luaModelByName.emplace(name, std::make_pair(key, kind));
            // Animals are named "Dog (crm_dog_retrieverlabrador_m_00)": the model name in brackets finds them too
            // (vh.find_model("crm_dog_...") found nothing, so Pet dog said "dog model not found", log 2026-12-19).
            const size_t open = name.rfind(" (");
            if (open != std::string::npos && name.size() > open + 3 && name.back() == ')')
                g_luaModelByName.emplace(name.substr(open + 2, name.size() - open - 3), std::make_pair(key, kind));
        }
}

// Map markers for Lua mods (vh.marker_*), ViceHook 0.16.0's method (src/spawn.cpp, MIT; what makes a marker draw was
// found by VISE, MIT): BLIP_ADD_FOR_COORDS with a style that draws, SET_BLIP_COORDS to move it, REMOVE_BLIP with a
// pointer to the id (the game zeroes it). BLIP_ADD_FOR_ENTITY drew nothing upstream, so a marker on an entity is one at
// a position that tickLuaMarkers moves. Script thread only.
struct LuaMarker {
    int id;
    Entity on;              // valid: follows this entity
    uint32_t modifier = 0;  // the colour modifier on it (taken off before another goes on)
};
std::vector<LuaMarker> g_luaMarkers;
constexpr uint64_t kBlipAddForCoords = 0x09692FFDAAB262ACull, kSetBlipCoords = 0x1DC2B631B0098B0Aull,
                   kRemoveBlip = 0xB8555AB50D3C3625ull, kBlipLabel = 0xDDBB343E2839E45Eull;

bool luaMarkerTo(int id, Vector3 pos) {
    if (!nativeExists(kSetBlipCoords)) return false;
    uint64_t cells[3] = {static_cast<uint32_t>(id), 0, 0};
    memcpy(&cells[1], &pos, 16);
    nativeInit(kSetBlipCoords);
    for (uint64_t c : cells) nativePush64(c);
    return (nativeCall()[0] & 0xFF) != 0;
}

bool luaEntityAt(const Entity& e, Vector3* out) {
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e)) return false;
    *out = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    return true;
}

void tickLuaMarkers() {
    for (const auto& m : g_luaMarkers) {
        Vector3 at;
        if (m.on.valid() && luaEntityAt(m.on, &at)) luaMarkerTo(m.id, at);  // a gone entity: the marker stays put
    }
}

struct VincoLuaGame : lh::Game {
    bool native(uint64_t id, const uint64_t* cells, int n, uint64_t* ret, std::string* why) override {
        if (!nativeExists(id)) return *why = "not in this game", false;
        nativeInit(id);
        for (int i = 0; i < n; i++) nativePush64(cells[i]);
        memcpy(ret, nativeCall(), 4 * sizeof(uint64_t));
        return true;
    }
    void notify(const std::string& t) override { ::notify(t); }
    void log(const std::string& t) override { logLine(("ViceMenu: lua: " + t).c_str()); }
    bool spawn(lh::ModelKind k, uint64_t model, Vector3 at, float h, Entity* out) override {
        if (!g_allowLibrarySpawn) return ::notify("Lua mod spawn refused: SETTINGS > Labs > experimental spawning is OFF"), false;
        const BOOL ok = k == lh::VEHICLE ? spawnVehicle(model, at, h, out)
                        : k == lh::PED   ? spawnPed(model, at, h, out)
                                         : spawnObject(model, at, out);
        if (ok) rememberSpawn(*out, k == lh::VEHICLE ? "vehicle" : k == lh::PED ? "ped" : "object", model);
        return ok != FALSE;
    }
    bool modelInfo(uint64_t key, std::string* name, lh::ModelKind* kind) override {
        luaReadModels();
        const auto it = g_luaModelByKey.find(key);
        if (it == g_luaModelByKey.end()) return false;
        *name = it->second.first, *kind = it->second.second;
        return true;
    }
    bool findModel(const std::string& name, uint64_t* key, lh::ModelKind* kind) override {
        luaReadModels();
        const auto it = g_luaModelByName.find(name);
        if (it == g_luaModelByName.end()) return false;
        *key = it->second.first, *kind = it->second.second;
        return true;
    }
    std::vector<uint32_t> parts(Entity v, bool* full) override {
        *full = false;
        std::vector<uint32_t> ids(4096);
        const auto getParts = vhExport<GetPartsFn>("getVehicleParts");
        const int n = getParts && v.valid() ? getParts(v, ids.data(), static_cast<int>(ids.size())) : -1;
        if (n < 0) return {};
        *full = true;
        ids.resize(static_cast<size_t>(std::min(n, 4096)));
        return ids;
    }
    bool addPart(Entity v, uint32_t id) override {
        const auto add = vhExport<PartFn>("addVehiclePart");
        if (add) return v.valid() && add(v, id);
        if (!v.valid()) return false;
        _UNNAMED::_0xF8D9720AB9633C40(v, static_cast<int>(id));  // the game's add-a-part native (Workshop's call)
        return true;
    }
    bool removePart(Entity v, uint32_t id) override {
        const auto remove = vhExport<PartFn>("removeVehiclePart");
        return remove && v.valid() && remove(v, id);
    }
    uint64_t session() override {
        FILETIME made, ended, kernel, user;
        if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) return GetCurrentProcessId();
        return (static_cast<uint64_t>(made.dwHighDateTime) << 32 | made.dwLowDateTime) ^ GetCurrentProcessId();
    }
    uint64_t ticks() override { return GetTickCount64(); }
    // The Lua API of ViceHook 0.9.0 plus 0.12-0.16's timers, events, JSON, storage, markers and give_weapon
    // (docs/lua-api.md lists what is there): mods that ask for min_vicehook 0.12.0 load.
    uint32_t version() override { return 0x000C00; }
    int markerAdd(Vector3 pos, uint32_t style, Entity follow) override {
        if (!nativeExists(kBlipAddForCoords)) return 0;
        if (follow.valid() && !luaEntityAt(follow, &pos)) return 0;
        uint64_t cells[3] = {style ? style : 0x85C4987Bu, 0, 0};
        memcpy(&cells[1], &pos, 16);
        nativeInit(kBlipAddForCoords);
        for (uint64_t c : cells) nativePush64(c);
        const int id = static_cast<int>(nativeCall()[0]);
        if (id) g_luaMarkers.push_back({id, follow});
        else logLine("ViceMenu: lua: the game made no map marker for this style");
        return id;
    }
    bool markerMove(int id, Vector3 pos) override {
        for (auto& m : g_luaMarkers)
            if (m.id == id) return m.on = Entity{}, luaMarkerTo(id, pos);  // it stays where the mod puts it
        return false;
    }
    bool markerRemove(int id) override {
        const auto it = std::find_if(g_luaMarkers.begin(), g_luaMarkers.end(), [id](const LuaMarker& m) { return m.id == id; });
        if (it == g_luaMarkers.end() || !nativeExists(kRemoveBlip)) return false;
        g_luaMarkers.erase(it);
        uint64_t cell = static_cast<uint32_t>(id);
        nativeInit(kRemoveBlip);
        nativePush64(reinterpret_cast<uint64_t>(&cell));
        nativeCall();
        return static_cast<uint32_t>(cell) == 0;  // the game zeroes the id when it removed the marker
    }
    bool markerName(int id, uint32_t label) override {  // unnamed native; VISE's finding, seen working upstream
        if (!label || !nativeExists(kBlipLabel)) return false;
        for (auto& m : g_luaMarkers)
            if (m.id == id) {
                nativeInit(kBlipLabel);
                nativePush64(static_cast<uint32_t>(id)), nativePush64(label);
                nativeCall();
                return true;
            }
        return false;
    }
    // A marker's icon, colour and size (ViceHook 0.18.0, MIT; natives SET_BLIP_SPRITE 0xF812ADA38B08B2CD (id, sprite, 1),
    // BLIP_ADD_MODIFIER 0x40E921D099D2C9B5 / BLIP_REMOVE_MODIFIER 0xC2873E904FA62842 (id, modifier), SET_BLIP_SCALE
    // 0x84D05DA82C78BBE9 (id, float bits); confirmed in game there).
    int hudHint(const std::string& title, const std::string& body, float seconds) override { return vhhud::hint(title, body, seconds); }
    int hudNotice(int kind, const std::string& text, float seconds) override { return vhhud::notice(kind, text, seconds); }
    void hudClear(int id) override { vhhud::hintClear(id); }
    bool guide(const std::string& title, const std::vector<std::string>& steps) override {
        if (steps.empty()) return false;
        vhguide::play(title, steps);
        return true;
    }
    bool markerSprite(int id, uint32_t sprite) override {
        if (!sprite || !nativeExists(0xF812ADA38B08B2CDull)) return false;
        nativeInit(0xF812ADA38B08B2CDull);
        nativePush64(static_cast<uint32_t>(id)), nativePush64(sprite), nativePush64(1);
        nativeCall();
        return true;
    }
    bool markerColour(int id, uint32_t colour) override {
        const auto it = std::find_if(g_luaMarkers.begin(), g_luaMarkers.end(), [id](const LuaMarker& m) { return m.id == id; });
        if (it == g_luaMarkers.end() || !nativeExists(0x40E921D099D2C9B5ull) || !nativeExists(0xC2873E904FA62842ull)) return false;
        auto modifier = [id](uint64_t native, uint32_t hash) {
            nativeInit(native);
            nativePush64(static_cast<uint32_t>(id)), nativePush64(hash);
            return (nativeCall()[0] & 0xFF) != 0;
        };
        if (it->modifier) modifier(0xC2873E904FA62842ull, it->modifier), it->modifier = 0;
        if (!colour) return true;
        if (!modifier(0x40E921D099D2C9B5ull, colour)) return false;
        it->modifier = colour;
        return true;
    }
    bool markerScale(int id, float scale) override {
        if (!(scale > 0.f) || scale > 10.f || !nativeExists(0x84D05DA82C78BBE9ull)) return false;
        uint32_t u;
        memcpy(&u, &scale, 4);
        nativeInit(0x84D05DA82C78BBE9ull);
        nativePush64(static_cast<uint32_t>(id)), nativePush64(u);
        nativeCall();
        return true;
    }
    bool giveWeapon(Entity ped, uint32_t weapon) override { return ped.valid() && giveWeaponTo(ped, weapon); }
    int64_t cash() override { return readCashGetter(reinterpret_cast<uintptr_t>(getGameBase())); }
    bool cashAdd(int64_t amount, std::string* why) override {
        const std::string text = walletAddCash(amount);  // build, code bytes, one booking at a time, $20,000 cap
        if (why) *why = text;
        return text.rfind("Wallet: added", 0) == 0;
    }
    bool cashTake(int64_t amount, std::string* why) override {
        const std::string text = walletTakeCash(amount);
        if (why) *why = text;
        return text.rfind("Wallet: took", 0) == 0;
    }
    void dim(float alpha, uint32_t ms, const std::string& caption) override;
    bool keyDown(int vk) override { return keyHeld(vk); }  // only while the game window is in front
    bool imperialUnits() override { return vhgs::g_unit == 1; }  // vh.units()
    bool speedometerCruise() override { return vhgs::g_cruiseKeys; }  // VEHICLE > Handling > Cruise control keys
    // 2026-12-20 (route arrows): the route, the screen position and shapes for this frame (drawn by drawLuaShapes).
    bool gpsRoute(float ahead, float step, std::vector<lh::RoutePoint>* out) override { return vhgs::routeAhead(ahead, step, out); }
    bool worldToScreen(Vector3 p, float* sx, float* sy) override { return vhgs::worldToScreen(p, sx, sy); }
    void drawArrow(float x, float y, float size, float angle, float opacity) override;
    void drawArrow3d(const lh::Arrow3d& a) override;
    void drawRect(float x, float y, float w, float h, uint32_t rgba) override;
    void drawText(const std::string& text, float x, float y, float size, uint32_t rgba, int align) override;
    // 2026-12-20 (sandbox guns, threat arrows): the aim target, the people nearby (the People scan, at most every
    // 250 ms: a mod asking each frame gets the last answer) and a throw on Shockwave's path.
    bool aimedEntity(uint32_t within, Entity* out) override {
        Entity target;
        if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) &&
            target.valid() && ENTITY::DOES_ENTITY_EXIST(target) && target != me()) {
            g_luaAimed = target, g_luaAimedAt = GetTickCount64();
            return *out = target, true;
        }
        if (within && g_luaAimedAt && GetTickCount64() - g_luaAimedAt <= within && ENTITY::DOES_ENTITY_EXIST(g_luaAimed))
            return *out = g_luaAimed, true;
        return false;
    }
    bool nearbyPeople(float radius, int max, std::vector<Entity>* out) override {
        const ULONGLONG now = GetTickCount64();
        if (now >= g_luaPeopleAt + 250 || radius != g_luaPeopleRadius) {
            g_luaPeople.clear();
            for (const Ped& p : peopleNearby(radius, 48)) g_luaPeople.push_back(p);
            g_luaPeopleAt = now, g_luaPeopleRadius = radius;
        }
        out->assign(g_luaPeople.begin(), g_luaPeople.begin() + std::min<size_t>(g_luaPeople.size(), static_cast<size_t>(max)));
        return true;
    }
    // vh.nearby_vehicles (2026-12-20): the game's nearby-vehicle list of the player and of the three nearest people
    // (the same guarded scan as People), nearest first, cached 250 ms.
    bool nearbyVehicles(float radius, int max, std::vector<Entity>* out) override {
        const ULONGLONG now = GetTickCount64();
        if (now >= g_luaCarsAt + 250 || radius != g_luaCarsRadius) {
            g_luaCars.clear();
            const Ped self = me();
            if (!self.valid()) return false;
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(self, FALSE);
            std::vector<Entity> raw;
            nearbyListOf(self, raw, false);
            if (radius > 30.f) {
                const auto people = peopleNearby(std::min(radius, 60.f), 3);
                for (const Ped& p : people) nearbyListOf(p, raw, false);
            }
            std::vector<std::pair<float, Entity>> found;
            for (const Entity& e : raw) {
                if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) continue;
                bool dup = false;
                for (const auto& f : found) dup = dup || f.second == e;
                if (dup) continue;
                const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at);
                if (d <= radius) found.push_back({d, e});
            }
            std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            for (const auto& f : found) g_luaCars.push_back(f.second);
            g_luaCarsAt = now, g_luaCarsRadius = radius;
        }
        out->assign(g_luaCars.begin(), g_luaCars.begin() + std::min<size_t>(g_luaCars.size(), static_cast<size_t>(max)));
        return true;
    }
    ULONGLONG g_luaCarsAt = 0;
    float g_luaCarsRadius = 0.f;
    std::vector<Entity> g_luaCars;
    bool throwEntity(Entity e, Vector3 v) override {
        if (!throwable(e)) return false;
        if (ENTITY::IS_ENTITY_A_PED(e) && PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE)) return false;
        ::throwEntity(e, v);
        return true;
    }
    // vh.row (2026-12-20): a row of a tab as the menu shows it ("View", "Clean recording mode"; a merged row's control as
    // "Mix › PART"). Never a risky row or one with a question, Lab rows only with Labs on, the same switch as the menu.
    bool runRow(const std::string& tab, const std::string& row, int mode, int value, int* state, std::string* why) override {
        Item* leaf = nullptr;
        for (const RdTab& t : g_rdTabs) {
            if (t.name != tab || t.page < 0 || static_cast<size_t>(t.page) >= g_pages.size()) continue;
            for (const Item& it : g_pages[static_cast<size_t>(t.page)].items) {
                if (it.header) continue;
                if (!it.parts.empty()) {
                    for (const RdPart& p : it.parts)
                        if (p.kind != 3 && (it.label + " \xE2\x80\xBA " + (p.text.empty() ? p.label : p.text) == row || vhui::stripLab(p.label) == row))
                            leaf = rdPartTarget(p);
                } else if (it.refPage >= 0 && vhui::stripLab(it.label) == row) {
                    leaf = rdRefTarget(it);
                }
                if (leaf) break;
            }
            if (leaf) break;
        }
        if (!leaf) return *why = "no row \"" + row + "\" in the tab \"" + tab + "\"", false;
        if (!leaf->risk.empty() || !leaf->confirm.empty()) return *why = "risky or confirmed rows can only be used in the menu", false;
        if (leaf->disabled && !leaf->lab) return *why = "the row is not available", false;
        if (leaf->lab && !g_labsEnabled) return *why = "a Lab row: SETTINGS > Labs > Experimental features is OFF", false;
        if (leaf->flag) {
            if (mode != 2) {
                const bool want = mode == 1 ? value != 0 : !*leaf->flag;
                if (want != *leaf->flag) {
                    *leaf->flag = want;
                    if (leaf->onToggle) leaf->onToggle(want);
                    logLine(("ViceMenu: lua: row " + tab + " > " + row + (want ? " = ON" : " = OFF")).c_str());
                }
            }
            *state = *leaf->flag ? 1 : 0;
            *why = "switch";
            return true;
        }
        if (leaf->value && !leaf->options.empty()) {
            const int count = static_cast<int>(leaf->options.size());
            if (mode != 2) {
                const int next = mode == 1 ? value : (*leaf->value + 1) % count;
                if (next < 0 || next >= count) return *why = "option " + std::to_string(next + 1) + " is not there (1 to " + std::to_string(count) + ")", false;
                if (next != *leaf->value) {
                    *leaf->value = next;
                    if (leaf->onChoice) leaf->onChoice(next);
                    logLine(("ViceMenu: lua: row " + tab + " > " + row + " = " + leaf->options[static_cast<size_t>(next)]).c_str());
                }
            }
            *state = std::clamp(*leaf->value, 0, count - 1);
            *why = "choice";
            return true;
        }
        if (leaf->action) {
            if (mode != 2) {
                logLine(("ViceMenu: lua: row " + tab + " > " + row + " runs").c_str());
                leaf->action();
            }
            *state = -1;
            return true;
        }
        return *why = "the row has nothing to run", false;
    }
    Entity g_luaAimed{};
    ULONGLONG g_luaAimedAt = 0, g_luaPeopleAt = 0;
    float g_luaPeopleRadius = 0.f;
    std::vector<Entity> g_luaPeople;
} g_luaGame;

// Shapes of the Lua mods for one frame: the list is emptied before every vh.on_frame round and drawn by the HUD pass,
// never over the menu, the pause menu or a shop. At most 400 shapes a frame.
struct LuaShape { int kind; float x, y, w, h, angle, opacity; uint32_t rgba; int align; std::string text; };
std::vector<LuaShape> g_luaShapes;
void luaShape(LuaShape s) { if (g_luaShapes.size() < 400) g_luaShapes.push_back(std::move(s)); }
void LuaGameImpl_drawArrow(float x, float y, float size, float angle, float opacity);
std::vector<lh::Arrow3d> g_luaArrows;  // 3D arrows of this frame (at most 40), drawn by drawLuaArrows

// ---- 3D route arrows (2026-12-20) ------------------------------------------------------------------------------
// Solid bodies lying on the road: a top face, side walls lit from the sky and a soft glow under them, all filled
// polygons in perspective (drawPolygon, new in ViceHook.dll; an older ViceHook.dll gets the flat heading arrows).
// Projection: the camera once a frame (GET_FINAL_RENDERED_CAM_COORD / ROT / FOV) and our own maths for every corner,
// kept true by one GET_SCREEN_COORD_FROM_WORLD_COORD a frame: its answer corrects the two scale factors (they hold
// the screen's aspect and whether the game's FOV is vertical), so the drawing matches the game's own projection.
namespace vharrow3d {
using PolygonFn = void (*)(const float*, int, uint32_t);
PolygonFn polygonFn() {
    static const PolygonFn fn = [] {
        HMODULE dll = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(&drawRect), &dll) || !dll)
            return PolygonFn{};
        const PolygonFn f = reinterpret_cast<PolygonFn>(GetProcAddress(dll, "drawPolygon"));
        logLine(f ? "ViceMenu: route arrows: 3D bodies (drawPolygon)" : "ViceMenu: route arrows: this ViceHook.dll has no drawPolygon - flat arrows");
        return f;
    }();
    return fn;
}
struct Cam { Vector3 pos{}, f{}, r{}, u{}; float t = 1.f; bool ok = false; };
float g_rx = 0.5f * 9.f / 16.f, g_ry = 0.5f;  // screen scale per unit of tan(fov/2): kept true against the game
int g_calibLogs = 0;
// Camera lead (2026-12-20, against the arrows' jitter): the overlay shows a frame later than the game samples the
// camera, so a moving camera leaves the arrows a step behind the road. LEAD frames of the camera's own movement since
// the last frame are added (0 = off); a jump (cut, teleport) is never extrapolated.
Vector3 g_lastPos{};
float g_lastP = 0.f, g_lastY = 0.f;
bool g_haveLast = false;
Cam camNow(int lead = 0, Cam* rawCam = nullptr) {
    Cam c;
    c.pos = CAM::GET_FINAL_RENDERED_CAM_COORD();
    const Vector3 rot = CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    const float fov = CAM::GET_FINAL_RENDERED_CAM_FOV();
    if (!std::isfinite(c.pos.x) || !std::isfinite(rot.x) || !(fov > 5.f && fov < 140.f)) return g_haveLast = false, c;
    // This build gives camera rotations in radians (learnRotationUnits finds it in every session's log); degrees only
    // once that check says so.
    const float k = g_rotUnits == 1 ? 0.0174533f : 1.f;
    float p = rot.x * k, y = rot.z * k;
    const Vector3 raw = c.pos;
    const float rawP = p, rawY = y;
    if (lead > 0 && g_haveLast) {
        const float dx = raw.x - g_lastPos.x, dy = raw.y - g_lastPos.y, dz = raw.z - g_lastPos.z;
        float dyaw = rawY - g_lastY;
        while (dyaw > 3.14159265f) dyaw -= 6.2831853f;
        while (dyaw < -3.14159265f) dyaw += 6.2831853f;
        const float dp = rawP - g_lastP;
        if (dx * dx + dy * dy + dz * dz < 4.f * 4.f && std::fabs(dyaw) < 0.35f && std::fabs(dp) < 0.35f) {
            c.pos = Vector3{raw.x + dx * lead, raw.y + dy * lead, raw.z + dz * lead};
            y = rawY + dyaw * lead, p = rawP + dp * lead;
        }
    }
    g_lastPos = raw, g_lastP = rawP, g_lastY = rawY, g_haveLast = true;
    auto axes = [fov](Cam& o, float p, float y) {
        o.f = Vector3{-std::sin(y) * std::cos(p), std::cos(y) * std::cos(p), std::sin(p)};
        o.r = Vector3{std::cos(y), std::sin(y), 0.f};
        o.u = Vector3{std::sin(y) * std::sin(p), -std::cos(y) * std::sin(p), std::cos(p)};
        o.t = std::tan(fov * 0.5f * 0.0174533f);
        o.ok = true;
    };
    axes(c, p, y);
    if (rawCam) rawCam->pos = raw, axes(*rawCam, rawP, rawY);  // the game's own camera: for the projection check
    return c;
}
// Camera space: x right, y up, z ahead (metres).
void toCam(const Cam& c, const Vector3& w, float* x, float* y, float* z) {
    const float dx = w.x - c.pos.x, dy = w.y - c.pos.y, dz = w.z - c.pos.z;
    *x = dx * c.r.x + dy * c.r.y + dz * c.r.z;
    *y = dx * c.u.x + dy * c.u.y + dz * c.u.z;
    *z = dx * c.f.x + dy * c.f.y + dz * c.f.z;
}
// Safety net: when our maths and the game's own projection disagree for a while, every corner goes through the game's
// GET_SCREEN_COORD_FROM_WORLD_COORD instead (slower, always right); a good match again brings our maths back.
int g_bad = 0;
bool g_useGame = false;
bool project(const Cam& c, const Vector3& w, float* sx, float* sy) {
    float x, y, z;
    toCam(c, w, &x, &y, &z);
    if (g_useGame) return z > 0.5f && vhgs::worldToScreen(w, sx, sy);
    if (z < 0.5f) return false;
    *sx = 0.5f + g_rx * x / (z * c.t);
    *sy = 0.5f - g_ry * y / (z * c.t);
    return true;
}
// One point a frame through the game's own projection: corrects g_rx / g_ry (slowly, and only from points well off
// the centre, where the factor can be read).
void calibrate(const Cam& c, const Vector3& w) {
    float gx, gy;
    float x, y, z;
    toCam(c, w, &x, &y, &z);
    if (!vhgs::worldToScreen(w, &gx, &gy)) {  // the game: not on screen
        if (z > 2.f && std::fabs(x / (z * c.t)) < 0.8f && std::fabs(y / (z * c.t)) < 0.8f) ++g_bad;  // ours: well on it
        if (g_bad > 30 && !g_useGame) { g_useGame = true; logLine("ViceMenu: route arrows: our projection disagrees with the game's - using the game's"); }
        return;
    }
    if (z < 2.f) { ++g_bad; return; }
    const float nx = x / (z * c.t), ny = y / (z * c.t);
    const float err = std::fabs(0.5f + g_rx * nx - gx) + std::fabs(0.5f - g_ry * ny - gy);
    if (err > 0.08f) ++g_bad;
    else if (g_bad > 0) --g_bad;
    if (g_bad > 30 && !g_useGame) { g_useGame = true; logLine("ViceMenu: route arrows: our projection disagrees with the game's - using the game's"); }
    g_bad = std::min(g_bad, 60);
    if (g_useGame && g_bad == 0) { g_useGame = false; logLine("ViceMenu: route arrows: our projection matches the game's again"); }
    float rx = g_rx, ry = g_ry;
    if (std::fabs(nx) > 0.08f) rx = (gx - 0.5f) / nx;
    if (std::fabs(ny) > 0.04f) ry = (0.5f - gy) / ny;
    if (!(rx > 0.15f && rx < 0.9f) || !(ry > 0.15f && ry < 0.9f)) return;  // not plausible: keep the old ones
    // 2026-12-20: the scale only follows slowly and ignores single odd readings - a fast follow (20 % a frame) made
    // every arrow breathe with the noise of the game's own projection, which looked like jitter
    if (std::fabs(rx - g_rx) > 0.05f * g_rx || std::fabs(ry - g_ry) > 0.05f * g_ry) return;
    g_rx += (rx - g_rx) * 0.02f, g_ry += (ry - g_ry) * 0.02f;
    if (g_calibLogs < 4 && GetTickCount64() % 3000 < 40) {
        ++g_calibLogs;
        char b[200];
        snprintf(b, sizeof(b), "ViceMenu: route arrows: projection check - game %.3f, %.3f / ours %.3f, %.3f (scale %.3f, %.3f)", gx, gy,
                 0.5f + g_rx * nx, 0.5f - g_ry * ny, g_rx, g_ry);
        logLine(b);
    }
}
uint32_t rgba(float r, float g, float b, float a) {
    auto c = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    return c(r) << 24 | c(g) << 16 | c(b) << 8 | c(a);
}
// The outline in the arrow's own frame (u ahead, v right), 1 = size 1 (about 3 m long), centred.
const float kChevron[6][2] = {{1.25f, 0.f}, {-0.35f, 1.15f}, {-1.15f, 1.15f}, {0.35f, 0.f}, {-1.15f, -1.15f}, {-0.35f, -1.15f}};
const float kArrow[7][2] = {{1.5f, 0.f}, {0.2f, 1.1f}, {0.2f, 0.42f}, {-1.5f, 0.42f}, {-1.5f, -0.42f}, {0.2f, -0.42f}, {0.2f, -1.1f}};
struct Body { float depth = 0.f; lh::Arrow3d a; };
// The player's vehicle on the screen (a box of 2.4 x 5.2 x 1.7 m around it) and how far from the camera: the overlay
// has no depth, so an arrow behind the car would be drawn over it - those are left out.
struct Occluder { bool on = false; float x0 = 0, y0 = 0, x1 = 0, y1 = 0, depth = 0; };
Occluder carOnScreen(const Cam& c) {
    Occluder o;
    const Vehicle v = myVehicle();
    if (!v.valid()) return o;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
    const float h = ENTITY::GET_ENTITY_HEADING(v) * 0.0174533f;
    const Vector3 fw{-std::sin(h), std::cos(h), 0.f}, rt{std::cos(h), std::sin(h), 0.f};
    o.x0 = o.y0 = 9.f, o.x1 = o.y1 = -9.f;
    for (int i = 0; i < 8; ++i) {
        const float u = (i & 1 ? 2.6f : -2.6f), w = (i & 2 ? 1.2f : -1.2f), z = (i & 4 ? 1.2f : -0.5f);
        float sx, sy;
        if (!project(c, Vector3{at.x + fw.x * u + rt.x * w, at.y + fw.y * u + rt.y * w, at.z + z}, &sx, &sy)) return o;
        o.x0 = std::min(o.x0, sx), o.y0 = std::min(o.y0, sy), o.x1 = std::max(o.x1, sx), o.y1 = std::max(o.y1, sy);
    }
    float x, y, z;
    toCam(c, at, &x, &y, &z);
    o.depth = z, o.on = true;
    return o;
}
void drawOne(const Cam& c, const lh::Arrow3d& a, PolygonFn poly, float pulse, const Occluder& car) {
    const int n = a.style == 1 ? 7 : 6;
    const float (*shape)[2] = a.style == 1 ? kArrow : kChevron;
    const float s = std::clamp(a.size, 0.2f, 4.f), op = std::clamp(a.opacity, 0.f, 1.f);
    const float h = a.heading * 0.0174533f, pitch = std::clamp(a.pitch, -30.f, 30.f) * 0.0174533f;
    // flat: flush on the road (no tilt, 3 cm up); hover: raised and tilted towards the camera. The body's height is
    // the mod's choice (height 1 = 7 cm flat, 16 cm floating, per size 1; 2026-12-20: up to 4x for a taller body)
    const float tilt = (a.hover ? 32.f : 0.f) * 0.0174533f, lift = a.hover ? 0.55f : 0.03f;
    const float thick = (a.hover ? 0.16f : 0.07f) * s * std::clamp(a.height, 0.3f, 4.f);
    const Vector3 fw{-std::sin(h) * std::cos(pitch), std::cos(h) * std::cos(pitch), std::sin(pitch)}, rt{std::cos(h), std::sin(h), 0.f};
    // a corner: along U and V, raised to H above the base; the front rises with the tilt
    auto corner = [&](float u, float v, float hgt) {
        const float uu = u * s * std::cos(tilt), up = (u + 1.5f) * s * std::sin(tilt) * 0.5f;
        return Vector3{a.x + fw.x * uu + rt.x * v * s, a.y + fw.y * uu + rt.y * v * s, a.z + lift + fw.z * uu + up + hgt};
    };
    // its footprint on the road (no lift, no tilt): the glow and the shadow
    auto ground = [&](float u, float v, float k) {
        const float uu = u * s * std::cos(tilt) * k, vv = v * s * k;
        return Vector3{a.x + fw.x * uu + rt.x * vv, a.y + fw.y * uu + rt.y * vv, a.z + fw.z * uu + 0.03f};
    };
    float top[8][2], bot[8][2], glow[8][2], shade[8][2];
    for (int i = 0; i < n; ++i) {
        if (!project(c, corner(shape[i][0], shape[i][1], thick), &top[i][0], &top[i][1])) return;
        if (!project(c, corner(shape[i][0], shape[i][1], 0.f), &bot[i][0], &bot[i][1])) return;
        if (!project(c, ground(shape[i][0], shape[i][1], 1.32f), &glow[i][0], &glow[i][1])) return;
        if (!project(c, ground(shape[i][0], shape[i][1], 1.04f), &shade[i][0], &shade[i][1])) return;
    }
    float cx = 0, cy = 0;  // a corrupt projection (all on one spot or far off) is not drawn
    for (int i = 0; i < n; ++i) cx += top[i][0] / n, cy += top[i][1] / n;
    if (cx < -0.3f || cx > 1.3f || cy < -0.3f || cy > 1.3f) return;
    if (car.on) {  // behind the player's car from the camera and on it on the screen: hidden by the car
        float x, y, z;
        toCam(c, Vector3{a.x, a.y, a.z}, &x, &y, &z);
        float ax0 = 9, ax1 = -9, low = -9;  // the body's sides and its lowest point on the screen
        for (int i = 0; i < n; ++i)
            ax0 = std::min({ax0, top[i][0], bot[i][0]}), ax1 = std::max({ax1, top[i][0], bot[i][0]}), low = std::max({low, top[i][1], bot[i][1]});
        if (z > car.depth - 1.f && ax1 > car.x0 && ax0 < car.x1 && low > car.y0 + 0.01f) return;
    }
    // 0.8.4: the arrows' colour (route arrows' page): mint as before, blue, amber, pink or white
    static const float kBase[5][3] = {{0.30f, 0.95f, 0.78f}, {0.35f, 0.70f, 1.00f}, {1.00f, 0.74f, 0.25f}, {1.00f, 0.45f, 0.78f}, {0.92f, 0.95f, 0.98f}};
    const float* base = kBase[std::clamp(a.color, 0, 4)];
    if (a.light && op > 0.3f)  // the game's own light on the road, in the arrows' colour, only for the nearest ones
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(Vector3{a.x, a.y, a.z + 0.6f}, static_cast<int>(base[0] * 255), static_cast<int>(base[1] * 240),
                                        static_cast<int>(base[2] * 240), 4.5f * s, a.turn ? 3.f : 1.6f);
    if (!poly) {  // older ViceHook.dll: the flat heading arrow, pointing from the tail to the tip
        const float ang = std::atan2((top[0][0] - cx) * 16.f / 9.f, -(top[0][1] - cy)) * 57.29578f;
        LuaGameImpl_drawArrow(cx, cy, std::clamp(std::fabs(top[0][1] - cy) * 4.f + 0.02f, 0.02f, 0.12f), ang, op);
        return;
    }
    const float boost = a.turn ? 0.25f + 0.15f * pulse : 0.f;
    float buf[16];
    auto fill = [&](float (*pts)[2], int count, uint32_t col) {
        for (int i = 0; i < count; ++i) buf[i * 2] = pts[i][0], buf[i * 2 + 1] = pts[i][1];
        poly(buf, count, col);
    };
    // on the road: a soft mint glow, two layers, and a dark shadow under the body (contrast on bright concrete)
    fill(glow, n, rgba(base[0], base[1], base[2], (0.10f + boost * 0.3f) * op));
    float inner[8][2];
    for (int i = 0; i < n; ++i) inner[i][0] = (glow[i][0] + shade[i][0]) * 0.5f, inner[i][1] = (glow[i][1] + shade[i][1]) * 0.5f;
    fill(inner, n, rgba(base[0], base[1], base[2], (0.16f + boost * 0.3f) * op));
    fill(shade, n, rgba(0.f, 0.06f, 0.05f, 0.34f * op));
    // side walls, the far ones first; lit from the sky in the north-west, darker away from it
    struct Wall { float depth, shade; int i; };
    Wall walls[8];
    int wn = 0;
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        const float eu = shape[j][0] - shape[i][0], ev = shape[j][1] - shape[i][1];
        float nu = ev, nv = -eu;  // outward for a clockwise outline in (u, v)
        const float len = std::sqrt(nu * nu + nv * nv);
        if (len < 1e-4f) continue;
        nu /= len, nv /= len;
        const Vector3 mid = corner((shape[i][0] + shape[j][0]) * 0.5f, (shape[i][1] + shape[j][1]) * 0.5f, thick * 0.5f);
        const Vector3 nw{fw.x * nu + rt.x * nv, fw.y * nu + rt.y * nv, 0.f};
        const float toCamX = c.pos.x - mid.x, toCamY = c.pos.y - mid.y;
        if (nw.x * toCamX + nw.y * toCamY <= 0.f) continue;  // faces away from the camera
        float x, y, z;
        toCam(c, mid, &x, &y, &z);
        walls[wn++] = {z, 0.55f + 0.35f * (nw.x * -0.6f + nw.y * 0.8f), i};
    }
    std::sort(walls, walls + wn, [](const Wall& l, const Wall& r) { return l.depth > r.depth; });
    for (int k = 0; k < wn; ++k) {
        const int i = walls[k].i, j = (i + 1) % n;
        float q[4][2] = {{bot[i][0], bot[i][1]}, {bot[j][0], bot[j][1]}, {top[j][0], top[j][1]}, {top[i][0], top[i][1]}};
        const float sh = std::clamp(walls[k].shade, 0.2f, 1.f);
        const float kShade = 0.35f + 0.40f * sh;
        fill(q, 4, rgba(base[0] * kShade + boost * 0.2f, base[1] * kShade + boost * 0.3f, base[2] * kShade + boost * 0.2f, 0.92f * op));
    }
    // the top face, and a lighter sheen towards its front
    const float lift2 = 0.08f + boost * 0.4f;  // the top a little lighter than the colour, brighter at a turn
    fill(top, n, rgba(base[0] + (1.f - base[0]) * lift2, base[1] + (1.f - base[1]) * lift2, base[2] + (1.f - base[2]) * lift2, 0.95f * op));
    float sheen[8][2];
    const float fx = top[0][0], fy = top[0][1];
    for (int i = 0; i < n; ++i) sheen[i][0] = fx + (top[i][0] - fx) * 0.62f, sheen[i][1] = fy + (top[i][1] - fy) * 0.62f;
    fill(sheen, n, rgba(0.80f, 1.f, 0.94f, (0.30f + boost * 0.4f) * op));
}
void drawAll() {
    if (g_luaArrows.empty() || g_open || vhgs::screen()) return;
    Cam raw;
    const Cam c = camNow(g_luaArrows.front().lead, &raw);
    if (!c.ok) return;
    const PolygonFn poly = polygonFn();
    std::vector<Body> bodies;
    bodies.reserve(g_luaArrows.size());
    for (const auto& a : g_luaArrows) {
        float x, y, z;
        toCam(c, Vector3{a.x, a.y, a.z}, &x, &y, &z);
        if (z > 1.f) bodies.push_back({z, a});
    }
    if (bodies.empty()) return;
    std::sort(bodies.begin(), bodies.end(), [](const Body& l, const Body& r) { return l.depth > r.depth; });  // far first
    // the check point: the nearest arrow (on the screen almost always, and off its centre)
    calibrate(raw, Vector3{bodies.back().a.x, bodies.back().a.y, bodies.back().a.z});  // the game's camera, not the led one
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(GetTickCount64() % 100000) * 0.006f);
    const Occluder car = carOnScreen(c);
    for (const auto& b : bodies) drawOne(c, b.a, poly, pulse, car);
}
}  // namespace vharrow3d
void LuaGameImpl_drawArrow(float x, float y, float size, float angle, float opacity) {
    if (std::isfinite(x) && std::isfinite(y) && size > 0.f && size < 0.5f) luaShape({0, x, y, size, size, angle, std::clamp(opacity, 0.f, 1.f), 0, 0, {}});
}
void VincoLuaGame::drawArrow(float x, float y, float size, float angle, float opacity) { LuaGameImpl_drawArrow(x, y, size, angle, opacity); }
void VincoLuaGame::drawArrow3d(const lh::Arrow3d& a) {
    if (g_luaArrows.size() < 40 && std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z) && std::isfinite(a.heading)) g_luaArrows.push_back(a);
}
void VincoLuaGame::drawRect(float x, float y, float w, float h, uint32_t rgba) {
    if (std::isfinite(x) && std::isfinite(y) && w > 0.f && h > 0.f) luaShape({1, x, y, w, h, 0.f, 1.f, rgba, 0, {}});
}
void VincoLuaGame::drawText(const std::string& text, float x, float y, float size, uint32_t rgba, int align) {
    if (std::isfinite(x) && std::isfinite(y) && size > 0.f && size < 0.2f && !text.empty())
        luaShape({2, x, y, 0.f, size, 0.f, 1.f, rgba, std::clamp(align, 0, 2), text.substr(0, 120)});
}
void drawLuaShapes() {
    VH_PERF_CALL("lua.arrows3d", vharrow3d::drawAll());
    if (g_luaShapes.empty() || g_open || vhgs::screen()) return;
    const int tex = vhgs::speedoTexture();
    for (const LuaShape& s : g_luaShapes) {
        if (s.kind == 0 && tex >= 0) {  // the navigation's heading arrows: 72 steps of 5 degrees, clockwise from up
            int i = static_cast<int>(std::lround(s.angle / 5.f)) % vhspeedo::kHeads;
            if (i < 0) i += vhspeedo::kHeads;
            const float h = s.w, w = h * 9.f / 16.f;  // square on a 16:9 screen
            drawImageRegion(tex, s.x - w / 2, s.y - h / 2, w, h, vhspeedo::kHeadAt[i][0], vhspeedo::kHeadAt[i][1], vhspeedo::kHead,
                            vhspeedo::kHead, s.opacity);
        } else if (s.kind == 1) {
            vhtheme::rect(s.x, s.y, s.w, s.h, s.rgba);
        } else if (s.kind == 2) {
            vhtheme::text(s.text.c_str(), s.x, s.y, s.h, s.rgba, s.align);
        }
    }
}

// vh.dim: a black layer over the game (under the menu) that fades to the mod's alpha. It lifts by itself 30 s after
// the last call, so a mod that stops or fails never leaves the screen dark; turning mods off or reloading lifts it too.
struct { float from = 0.f, to = 0.f; ULONGLONG start = 0, ms = 0, lastCall = 0; std::string caption; } g_luaDim;
float luaDimNow() {
    const ULONGLONG now = GetTickCount64();
    if (!g_luaDim.start) return 0.f;
    const float t = g_luaDim.ms ? std::min(1.f, static_cast<float>(now - g_luaDim.start) / g_luaDim.ms) : 1.f;
    return g_luaDim.from + (g_luaDim.to - g_luaDim.from) * t;
}
void VincoLuaGame::dim(float alpha, uint32_t ms, const std::string& caption) {
    const ULONGLONG now = GetTickCount64();
    g_luaDim.from = luaDimNow();
    g_luaDim.to = alpha;
    g_luaDim.start = now;
    g_luaDim.ms = ms;
    g_luaDim.lastCall = now;
    g_luaDim.caption = caption;
}
void liftLuaDim() { if (g_luaDim.start) g_luaGame.dim(0.f, 300, ""); }
void drawLuaDim() {
    if (!g_luaDim.start) return;
    const ULONGLONG now = GetTickCount64();
    if (g_luaDim.to > 0.f && now - g_luaDim.lastCall > 30000) {
        logLine("ViceMenu: lua: a dark screen was left on for 30 s - lifted");
        liftLuaDim();
    }
    const float a = luaDimNow();
    if (a <= 0.f && g_luaDim.to <= 0.f && now - g_luaDim.start >= g_luaDim.ms) return void(g_luaDim.start = 0);
    const uint32_t alpha = static_cast<uint32_t>(std::clamp(a, 0.f, 1.f) * 255.f);
    if (alpha) drawRect(0.f, 0.f, 1.f, 1.f, alpha);  // 0x000000AA
    if (!g_luaDim.caption.empty() && a > 0.5f && !g_cleanMode) vhtheme::text(g_luaDim.caption.c_str(), 0.5f, 0.47f, 0.032f, 0xF2F2F7FFu, 1);
}
lh::Host g_lua(g_luaGame);
size_t g_luaMod = 0, g_luaPage = 0;
bool g_luaLoaded = false, g_luaReload = false;
// Script manager (0.8.5, ROADMAP.md P1 Lua): the mod it shows, and live reload (off by default: a mod author's switch).
int g_smPick = 0;
bool g_luaLive = false;
uint64_t g_luaLiveAt = 0;
std::mutex g_luaKeyLock;
std::vector<DWORD> g_luaKeys;  // key presses while the menu is closed, for the mods' hotkeys (keyboard thread -> tick)

void luaQueueKey(DWORD vk) {
    std::lock_guard<std::mutex> lock(g_luaKeyLock);
    if (g_luaKeys.size() < 16) g_luaKeys.push_back(vk);
}

// Which Lua mods are switched on (MODS > Built-in, MODS > Lua scripts): mods\ViceMenu_LuaMods.ini, "folder=on" or "folder=off". A mod not
// listed runs, unless its manifest says "default = off" (the built-in mods that come with VINCO).
std::map<std::string, bool> g_luaSwitch;  // the rows' values (stable addresses)

std::map<std::string, bool> readLuaChoices() {
    std::map<std::string, bool> out;
    std::ifstream in(menuFile(L"ViceMenu_LuaMods.ini"), std::ios::binary);
    std::string line;
    while (in && std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos || eq == 0) continue;
        const std::string v = line.substr(eq + 1);
        if (v == "on" || v == "off") out[line.substr(0, eq)] = v == "on";
    }
    return out;
}

void writeLuaChoices() {
    std::string text = "# VINCO Lua mods: folder=on or folder=off (MODS > Built-in and MODS > Lua scripts switch them)\n";
    for (const auto& [folder, on] : g_lua.choices()) text += folder + "=" + (on ? "on" : "off") + "\n";
    writeFileAtomic(menuFile(L"ViceMenu_LuaMods.ini"), text);
}

void rebuildLuaModsPage();
std::vector<std::shared_ptr<void>> g_luaHeld;  // the values the shown mod page's rows point at
void rebuildLuaPage() {
    std::vector<Item> items;
    std::vector<std::shared_ptr<void>> held;
    held.swap(g_luaHeld);  // the old rows keep theirs until the new page replaces them
    auto& mods = g_lua.mods();
    const uint32_t gen = g_lua.generation();
    if (g_luaMod >= mods.size() || !mods[g_luaMod]->on || g_luaPage >= mods[g_luaMod]->pages.size()) {
        items.push_back(described(action("No mod page open", [] {}), "Open a mod with OPEN on MODS > Built-in or from its row on MODS > Lua scripts."));
        g_pages[LUA_P].title = "Lua Mod";
        return replacePageItems(LUA_P, std::move(items));
    }
    lh::Mod& m = *mods[g_luaMod];
    lh::Page& page = m.pages[g_luaPage];
    g_pages[LUA_P].title = m.name + ": " + page.title;
    if (g_luaPage) items.push_back(action("< " + m.pages[0].title, [] { g_luaPage = 0; rebuildLuaPage(); }));
    const size_t mi = g_luaMod, pi = g_luaPage;
    for (size_t ii = 0; ii < page.items.size(); ++ii) {
        const lh::Item& it = page.items[ii];
        switch (it.kind) {
            case lh::Item::ACTION:
                items.push_back(action(it.label, [gen, mi, pi, ii] { g_lua.select(gen, mi, pi, ii); }));
                break;
            // Mod pages as real menu rows (2026-12-20): a switch, a value with arrows, a slider, sections - the same
            // controls as the menu's own pages. The menu row points at the mod's value; g_luaHeld keeps it alive
            // while the page is shown, even when the mod clears the page.
            case lh::Item::TOGGLE:
                if (!it.on) break;
                g_luaHeld.push_back(it.on);
                items.push_back(toggle(it.label, it.on.get(), [gen, mi, pi, ii](bool) { g_lua.select(gen, mi, pi, ii); }));
                break;
            case lh::Item::CHOICE:
            case lh::Item::SLIDER:
                if (!it.value || it.options.empty()) break;
                g_luaHeld.push_back(it.value);
                *it.value = std::clamp(*it.value, 0, static_cast<int>(it.options.size()) - 1);
                items.push_back(choice(it.label, it.value.get(), it.options, [gen, mi, pi, ii](int) { g_lua.select(gen, mi, pi, ii); }));
                break;
            case lh::Item::SECTION:
                items.push_back(section(it.label));
                break;
            case lh::Item::LINK: {
                const int to = it.page;
                items.push_back(action(it.label + "  >", [to] { g_luaPage = static_cast<size_t>(std::max(0, to)); rebuildLuaPage(); }));
                break;
            }
            default:
                items.push_back(described(action(it.label, [] {}), it.label));
        }
    }
    if (page.items.empty()) items.push_back(described(action("(empty page)", [] {}), "The mod added no items here."));
    replacePageItems(LUA_P, std::move(items));  // held (the old page's values) is released after this
}

// ---- In-game guides for Lua mods (2026-12-19) ----
// A mod's guide.txt (beside its main.lua): one step per line, shown one after the other in the game's own hint box
// (menu/hud.inc), each long enough to read. "title: ..." sets the box's title, "#" starts a comment. Played the first
// time a mod is switched on (remembered in ViceMenu_Guides.ini), from GUIDE on MODS > Built-in at any time, and by the
// mod itself with vh.guide(). Where the hint box can't be used the steps come as the menu's notifications.
namespace vhguide {
struct Step { std::string title, body; float seconds; };
std::deque<Step> g_queue;
ULONGLONG g_next = 0;
int g_shown = 0;  // the hint on screen now (taken down when another guide starts)
ULONGLONG g_shownUntil = 0;  // when it goes by itself
bool g_auto = true;
int g_pick = 0;
std::set<std::string> g_seen;
bool g_seenRead = false;

float secondsFor(const std::string& body) { return std::clamp(4.f + static_cast<float>(body.size()) / 16.f, 6.f, 15.f); }
void play(const std::string& title, const std::vector<std::string>& lines) {
    g_queue.clear();
    vhhud::hintClear(g_shown);
    g_shown = 0;
    const int n = static_cast<int>(lines.size());
    for (int i = 0; i < n; ++i)
        g_queue.push_back({(n > 1 ? title + " (" + std::to_string(i + 1) + "/" + std::to_string(n) + ")" : title) + "  -  NUM . next", lines[static_cast<size_t>(i)],
                           secondsFor(lines[static_cast<size_t>(i)])});
    g_next = 0;
}
void stop() {
    g_queue.clear();
    vhhud::hintClear(g_shown);
    g_shown = 0, g_shownUntil = 0;
}
// NUM . confirms the step on screen (2026-12-20): the next one comes at once, after the last the hint goes. Only while
// a guide shows and the menu is closed (in the menu NUM . is its secondary action); a press counts once, held or not.
constexpr int kGuideNextKey = VK_DECIMAL;
bool g_keyWasDown = false;
void tick() {
    const ULONGLONG now = GetTickCount64();
    const bool showing = g_shown > 0 && now < g_shownUntil;
    const bool down = (showing || !g_queue.empty()) && !g_open && keyHeld(kGuideNextKey);
    const bool pressed = down && !g_keyWasDown;
    g_keyWasDown = down;
    if (pressed && showing) {
        vhhud::hintClear(g_shown);
        g_shown = 0, g_shownUntil = 0;
        g_next = now;  // the next step, if there is one, at once
    }
    if (g_queue.empty()) return;
    if (now < g_next || DLC::GET_IS_LOADING_SCREEN_ACTIVE()) return;
    const Step s = g_queue.front();
    g_queue.pop_front();
    g_shown = vhhud::hint(s.title, s.body, s.seconds);
    g_shownUntil = now + static_cast<ULONGLONG>(s.seconds * 1000.f);
    g_next = g_shownUntil + 600;
}
// guide.txt of a mod: its title (default: the mod's name) and its steps.
bool readFile(const std::wstring& dir, const std::string& name, std::string* title, std::vector<std::string>* lines) {
    std::ifstream in(std::filesystem::path(dir) / L"guide.txt", std::ios::binary);
    if (!in) return false;
    *title = name;
    lines->clear();
    std::string line;
    while (std::getline(in, line) && lines->size() < 40) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);  // a UTF-8 mark
        if (line.empty() || line[0] == '#') continue;
        if (line.rfind("title:", 0) == 0) { *title = line.substr(line.find_first_not_of(' ', 6) == std::string::npos ? 6 : line.find_first_not_of(' ', 6)); continue; }
        lines->push_back(line);
    }
    return !lines->empty();
}
void readSeen() {
    if (g_seenRead) return;
    g_seenRead = true;
    std::ifstream in(menuFile(L"ViceMenu_Guides.ini"), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind("auto=", 0) == 0) g_auto = line != "auto=off";
        else if (line.size() > 5 && line.compare(line.size() - 5, 5, "=seen") == 0) g_seen.insert(line.substr(0, line.size() - 5));
    }
}
void writeSeen() {
    std::string text = "# VINCO: guides already shown (folder=seen); auto=off shows none by itself\nauto=";
    text += g_auto ? "on\n" : "off\n";
    for (const auto& f : g_seen) text += f + "=seen\n";
    writeFileAtomic(menuFile(L"ViceMenu_Guides.ini"), text);
}
bool playMod(const lh::Mod& m) {
    std::string title;
    std::vector<std::string> lines;
    if (!readFile(m.dir, m.name, &title, &lines)) return false;
    play(title, lines);
    return true;
}
// Switched on for the first time: its guide once.
void firstTime(const lh::Mod& m) {
    readSeen();
    if (!g_auto || g_seen.count(m.folder)) return;
    if (playMod(m)) {
        g_seen.insert(m.folder);
        writeSeen();
    }
}
const std::vector<std::string> kLuaGuide = {
    "Lua mods are small add-ons in mods\\scripts, each in its own folder. VINCO brings nineteen; they stay off until you switch them on.",
    "All Lua mods are still in testing: what they do is not confirmed in game yet. Tell us what works and what does not.",
    "Open the menu (F4), go to MODS > Built-in. Each mod has an ON switch there that works at once (the same as on MODS > Lua scripts).",
    "The first time a mod is switched on, its guide plays here; NUM . shows the next step at once. GUIDE on its card replays it.",
    "OPEN on a running mod's card shows its own page: its actions, switches and notes.",
    "Some mods have numpad keys (Partner, Sleep, Pet, Cruise control); their pages and guides name them.",
    "Mods that bring people or cars (Partner, Pet, Courier, Police duty, Taxi) need SETTINGS > Labs > experimental spawning ON.",
    "Money a mod pays goes into your wallet as the game's own cash; prices come out of it. Saving keeps both.",
    "Your own mod: a folder with main.lua and manifest.ini; a guide.txt beside it becomes its guide. lua-api.md has the rest.",
};
std::vector<std::string> modsWithGuide() {
    std::vector<std::string> names;
    for (auto& m : g_lua.mods())
        if (std::filesystem::exists(std::filesystem::path(m->dir) / L"guide.txt")) names.push_back(m->name);
    if (names.empty()) names.push_back("(no mod has a guide)");
    return names;
}
}  // namespace vhguide

void rebuildLuaModsPage() {
    std::vector<Item> items;
    auto& mods = g_lua.mods();
    items.push_back(section("Mods in mods\\scripts (" + std::to_string(mods.size()) + ")"));
    if (mods.empty())
        items.push_back(described(action("No Lua mods found", [] {}),
            "Each mod goes in its own folder: mods\\scripts\\<name>\\main.lua beside ViceMenu.asi. The release brings eleven "
            "built-in mods there (MODS > Built-in), off until you switch them on. The Lua API is in "
            "lua-api.md (ViceHook 0.9.0's, plus 0.12-0.16's timers, events, JSON, storage and map markers). Then "
            "Reload Lua mods."));
    for (size_t i = 0; i < mods.size(); ++i) {
        const lh::Mod& m = *mods[i];
        const std::string state = m.on ? "running" : m.switchedOff ? "switched off" : "off: " + m.error;
        items.push_back(described(action(m.name + (m.version.empty() ? "" : " " + m.version) + "  (" + shorten(state, 60) + ", in testing)", [i] {
            auto& mm = g_lua.mods();
            if (i >= mm.size() || !mm[i]->on)
                return notify(i < mm.size() && mm[i]->switchedOff ? "This mod is switched off - switch it on below"
                                                                  : "This mod is off - the log says why");
            if (mm[i]->pages.empty()) return notify("This mod has no menu page");
            g_luaMod = i, g_luaPage = 0;
            rebuildLuaPage();
            selectMenuPage(LUA_P);
        }), "IN TESTING: Lua mods use the menu's interfaces, which are not confirmed in game yet. " +
                (m.author.empty() ? "" : "By " + m.author + ". ") + (m.on ? "Opens the mod's first page." : "Off: " + m.error)));
    }
    if (!mods.empty()) items.push_back(section("Switch mods on or off"));
    for (size_t i = 0; i < mods.size(); ++i) {
        const lh::Mod& m = *mods[i];
        bool& on = g_luaSwitch[m.folder];
        on = !m.switchedOff;
        const std::string folder = m.folder;
        items.push_back(described(toggle(m.name, &on, [i, folder](bool want) {
            auto& mm = g_lua.mods();
            if (i >= mm.size() || mm[i]->folder != folder) return rebuildLuaModsPage();
            const bool runs = g_lua.setOn(i, want);
            if (!want) liftLuaDim();  // a mod switched off never leaves the screen dark
            if (want && runs) vhguide::firstTime(*mm[i]);
            writeLuaChoices();
            notify("Lua mod " + mm[i]->name + (want ? (runs ? ": on" : ": could not start - " + shorten(mm[i]->error, 80)) : ": off"));
            if (g_luaMod == i) g_luaPage = 0;
            rebuildLuaModsPage();
            rebuildLuaPage();
        }), std::string("IN TESTING (not confirmed in game yet). ") + (m.offByDefault ? "Comes with VINCO, off until you switch it on. " : "") +
                "Switches this mod on or off at once, no restart; the choice is kept in ViceMenu_LuaMods.ini. Its map "
                "markers go when it is switched off; what it saved in its folder stays."));
    }
    // Script manager (0.8.5): one mod at a time - state, version, permissions, its log and errors, reload alone.
    if (!mods.empty()) {
        items.push_back(section("Script manager"));
        std::vector<std::string> names;
        for (auto& m : mods) names.push_back(m->name);
        g_smPick = std::clamp(g_smPick, 0, static_cast<int>(mods.size()) - 1);
        const lh::Mod& s = *mods[static_cast<size_t>(g_smPick)];
        std::string perms;
        if (!s.permsDeclared) perms = "everything (no permissions line in manifest.ini)";
        for (const auto& p : s.perms) perms += (perms.empty() ? "" : ", ") + p;
        if (s.permsDeclared && perms.empty()) perms = "none beyond the menu, timers, markers, the HUD and vh.store";
        char mem[32];
        snprintf(mem, sizeof(mem), "%.0f KB", s.mem / 1024.0);
        const std::string state = s.on ? "running" : s.switchedOff ? "switched off" : "stopped by an error";
        items.push_back(described(choice("Mod", &g_smPick, names, [](int) { rebuildLuaModsPage(); }),
            s.name + (s.version.empty() ? "" : " " + s.version) + (s.author.empty() ? "" : " by " + s.author) + ". Folder: scripts\\" +
                s.folder + ". State: " + state + ". Memory: " + mem + ". Needs ViceHook " +
                (s.minVersion.empty() ? "any" : s.minVersion) + ". Permissions: " + perms + "." +
                (s.error.empty() ? "" : " Last error: " + shorten(s.error.substr(0, s.error.find('\n')), 160))));
        const std::string folder = s.folder;
        auto pickIndex = [folder]() -> long {
            auto& mm = g_lua.mods();
            for (size_t i = 0; i < mm.size(); ++i)
                if (mm[i]->folder == folder) return static_cast<long>(i);
            return -1;
        };
        items.push_back(described(action("Reload this mod", [pickIndex] {
            const long i = pickIndex();
            if (i < 0) return notify("Script manager: the mod is gone - Reload Lua mods");
            auto& mm = g_lua.mods();
            if (mm[static_cast<size_t>(i)]->switchedOff) return notify("This mod is switched off - switch it on above");
            const bool ok = g_lua.setOn(static_cast<size_t>(i), true);
            liftLuaDim();
            notify("Lua mod " + mm[static_cast<size_t>(i)]->name + (ok ? ": reloaded" : ": failed - " + shorten(mm[static_cast<size_t>(i)]->error, 80)));
            rebuildLuaModsPage();
            rebuildLuaPage();
        }), "Loads only this mod fresh from its files - main.lua and manifest.ini - without touching the other mods. What "
            "it saved (vh.store, its files) is kept."));
        items.push_back(described(action("Copy its error with the trace", [pickIndex] {
            const long i = pickIndex();
            if (i < 0) return;
            const std::string& e = g_lua.mods()[static_cast<size_t>(i)]->error;
            if (e.empty()) return notify("No error - the mod runs or was switched off by you");
            notify(copyToClipboard(e) ? "Error and Lua stack trace copied (file:line of every call)" : "The clipboard refused it");
        }), "The debugger part: the full error with the Lua stack trace - each line names the file and line of a call - "
            "copied for the mod's author or a bug report."));
        items.push_back(described(action("Copy its log", [pickIndex] {
            const long i = pickIndex();
            if (i < 0) return;
            const auto& tail = g_lua.mods()[static_cast<size_t>(i)]->logTail;
            if (tail.empty()) return notify("Nothing logged yet (vh.log and errors show here)");
            std::string text;
            for (const auto& l : tail) text += l + "\r\n";
            notify(copyToClipboard(text) ? std::to_string(tail.size()) + " log lines copied" : "The clipboard refused it");
        }), "The mod's last 20 vh.log lines and errors (all of them are in ViceLogs\\ViceHook.log, marked 'Lua <folder>')."));
        items.push_back(described(toggle("Live reload (watch the mod files)", &g_luaLive),
            "OFF by default. ON: once a second the menu looks at the date of each running mod's main.lua and manifest.ini "
            "(two file reads per mod, nothing else) and reloads a mod you saved in your editor - write, save, see it in the "
            "game. A mod stopped by an error is tried again after the next save. For mod authors."));
    }
    items.push_back(section("Guides"));
    vhguide::readSeen();
    items.push_back(described(action("How Lua mods work", [] { vhguide::play("Lua mods", vhguide::kLuaGuide); }),
        "Nine short steps in the game's own hint box: where the mods are, switching them on, their pages, keys, spawning "
        "and money, and your own mod."));
    items.push_back(described(choice("Guide of", &vhguide::g_pick, vhguide::modsWithGuide()),
        "Every mod with a guide.txt beside its main.lua."));
    items.push_back(described(action("Show this guide", [] {
        auto& mm = g_lua.mods();
        int k = 0;
        for (auto& m : mm) {
            if (!std::filesystem::exists(std::filesystem::path(m->dir) / L"guide.txt")) continue;
            if (k++ == vhguide::g_pick) { vhguide::playMod(*m); return; }
        }
        notify("Guides: no mod has a guide");
    }), "Plays the guide step by step in the game's hint box (each step 6 to 15 s, by its length)."));
    for (auto& m : mods)  // one guide row per mod (MODS > Built-in shows them as the cards' GUIDE buttons)
        if (std::filesystem::exists(std::filesystem::path(m->dir) / L"guide.txt")) {
            const std::string folder = m->folder;
            items.push_back(described(action("Guide: " + m->name, [folder] {
                for (auto& mm : g_lua.mods())
                    if (mm->folder == folder) {
                        vhguide::playMod(*mm);
                        return;
                    }
            }), "Plays this mod's guide in the game's hint box."));
        }
    items.push_back(described(action("Stop the guide", [] { vhguide::stop(); }), "Takes the hint down and drops the rest of the steps."));
    items.push_back(described(toggle("Show a mod's guide when it is first switched on", &vhguide::g_auto, [](bool) { vhguide::writeSeen(); }),
        "ON (default): each mod's guide plays once, the first time you switch it on. Kept in ViceMenu_Guides.ini."));
    items.push_back(section("Reload"));
    items.push_back(described(action("Reload Lua mods", [] { g_luaReload = true; }),
        "Loads every mod again without a restart (files the mods saved are kept)."));
    replacePageItems(MODS_P, std::move(items));
    rebuildBuiltinModsPage();
}

// MODS > Built-in (menu redesign, draft 2): the mods that come with VINCO as cards in three groups, each with its
// switch, OPEN (its page) and GUIDE. The parts run the Lua scripts tab's own rows (one switch, one place).
void rebuildBuiltinModsPage() {
    struct Group { const char* title; std::vector<const char*> folders; };
    static const Group kGroups[] = {{"Jobs", {"courier", "taxi", "police-duty", "bounty"}},
                                    {"Life", {"partner", "pet", "sleep", "houses", "world-events"}},
                                    {"Driving & map", {"cruise-control", "speed-records", "map-markers", "street-race", "train-driver"}},
                                    {"Camera & challenge", {"photo-mode", "hardcore"}},
                                    {"Action (experimental)", {"sandbox-guns", "threat-arrows"}}};
    std::vector<Item> items;
    auto& mods = g_lua.mods();
    std::vector<bool> used(mods.size(), false);
    auto card = [&](const lh::Mod& m) {
        Item it;
        it.label = m.name + "  (in testing)";  // 2026-12-19: no Lua mod is confirmed in game yet
        const std::string state = m.on ? "Running." : m.switchedOff ? "Switched off." : "Off: " + shorten(m.error, 80);
        it.description = "IN TESTING: not confirmed in game yet, tell us what works. " + state + " Comes with VINCO. ON starts it at once (no restart), OPEN shows its page, GUIDE plays its "
                         "short guide in the game's hint box. Mods that bring people or cars need SETTINGS > Labs > experimental "
                         "spawning ON.";
        it.was = "Lua scripts \xE2\x80\xBA " + m.name;
        RdPart sw;
        sw.kind = 2, sw.page = MODS_P, sw.label = m.name, sw.text = "ON";
        it.parts.push_back(sw);
        RdPart open;
        open.kind = 0, open.page = MODS_P, open.label = m.name + " ", open.text = "OPEN";  // the row "Name 0.1.0  (state)"
        it.parts.push_back(open);
        if (std::filesystem::exists(std::filesystem::path(m.dir) / L"guide.txt")) {
            RdPart guide;
            guide.kind = 0, guide.page = MODS_P, guide.label = "Guide: " + m.name, guide.text = "GUIDE";
            it.parts.push_back(guide);
        }
        items.push_back(std::move(it));
    };
    for (const Group& g : kGroups) {
        bool any = false;
        for (const char* folder : g.folders)
            for (size_t i = 0; i < mods.size(); ++i)
                if (mods[i]->folder == folder) {
                    if (!any) items.push_back(section(g.title));
                    any = true;
                    used[i] = true;
                    card(*mods[i]);
                }
    }
    bool others = false;  // a built-in mod not in the groups (newer release)
    for (size_t i = 0; i < mods.size(); ++i)
        if (!used[i] && mods[i]->offByDefault) {
            if (!others) items.push_back(section("More"));
            others = true;
            card(*mods[i]);
        }
    if (items.empty()) {  // before the mods load (no character in the world yet), or mods\scripts is missing: a plain note
        Item note;
        note.label = g_luaLoaded ? "No built-in mods found" : "The mods start once you are in the game";
        note.description = g_luaLoaded ? "The mods that come with VINC\xC3\x98 belong in mods\\scripts, each in its own folder beside "
                          "ViceMenu.asi. Copy them from the release again, then MODS > Lua scripts > Reload Lua mods."
                        : "The mods load as soon as your character is in the world (a few seconds after a save has loaded); "
                          "their cards appear here then.";
        items.push_back(std::move(note));
    }
    replacePageItems(MODS_BUILTIN_P, std::move(items));
}

// The game's events for vh.on (ViceHook 0.12's names and values), seen here every 200 ms and only while a mod listens.
void tickLuaEvents() {
    static ULONGLONG next = 0;
    static bool seen = false, wasDead = false, wasInCar = false, wasOpen = false;
    static Ped wasMe;
    static int wasWanted = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 200;
    const Ped p = me();
    if (!p.valid()) return;
    const bool dead = ENTITY::IS_ENTITY_DEAD(p) != FALSE;
    const bool inCar = !dead && PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE;
    const int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    const bool open = g_open;
    if (seen) {
        if (!(p == wasMe) || (wasDead && !dead)) g_lua.event("player_spawned", "{}");
        if (dead && !wasDead) g_lua.event("player_died", "{}");
        if (inCar != wasInCar) g_lua.event(inCar ? "entered_vehicle" : "left_vehicle", "{}");
        if (wanted != wasWanted)
            g_lua.event("wanted_changed", "{\"level\":" + std::to_string(wanted) + ",\"was\":" + std::to_string(wasWanted) + "}");
        if (open != wasOpen) g_lua.event(open ? "menu_opened" : "menu_closed", "{}");
    }
    seen = true, wasMe = p, wasDead = dead, wasInCar = inCar, wasWanted = wanted, wasOpen = open;
}

void tickLua() {
    if (!me().valid()) return;
    if (!g_luaLoaded || g_luaReload) {
        const bool first = !g_luaLoaded;
        g_luaLoaded = true, g_luaReload = false;
        liftLuaDim();
        if (first) g_lua.setChoices(readLuaChoices());
        const int running = g_lua.loadAll(menuFile(L"scripts").wstring());
        if (!first || !g_lua.mods().empty())
            notify("Lua mods: " + std::to_string(running) + " of " + std::to_string(g_lua.mods().size()) + " running");
        g_luaMod = g_luaPage = 0;
        rebuildLuaModsPage();
        rebuildLuaPage();
    }
    std::vector<DWORD> keys;
    {
        std::lock_guard<std::mutex> lock(g_luaKeyLock);
        keys.swap(g_luaKeys);
    }
    for (DWORD vk : keys) g_lua.hotkey(static_cast<int>(vk));
    if (g_luaLive && GetTickCount64() - g_luaLiveAt >= 1000) {  // live reload (0.8.5): file dates only, once a second
        g_luaLiveAt = GetTickCount64();
        for (size_t i : g_lua.changed()) {
            const bool ok = g_lua.setOn(i, true);
            notify("Live reload: " + g_lua.mods()[i]->name + (ok ? " reloaded" : " failed - " + shorten(g_lua.mods()[i]->error, 80)));
        }
    }
    VH_PERF_CALL("lua.tickLuaEvents", tickLuaEvents());
    VH_PERF_CALL("lua.vhguide.tick", vhguide::tick());
    g_luaShapes.clear(), g_luaArrows.clear();  // a mod draws again every frame; switched off or failed, its shapes go at once
    VH_PERF_CALL("lua.frame", g_lua.frame());
    VH_PERF_CALL("lua.tickLuaMarkers", tickLuaMarkers());
    if (g_lua.takeDirty()) { rebuildLuaModsPage(); rebuildLuaPage(); }
    size_t mi = 0, pi = 0;
    if (g_lua.takeOpen(&mi, &pi)) {
        g_luaMod = mi, g_luaPage = pi;
        rebuildLuaPage();
        if (!g_open) notify("A Lua mod opened its page - press F4");
        selectMenuPage(LUA_P);
    }
    if (g_lua.takeBack() && !g_stack.empty() && g_stack.back() == LUA_P && g_stack.size() > 1) g_stack.pop_back();
    std::string title, start;
    if (g_lua.takeAsk(&title, &start)) {
        auto& items = g_pages[LUA_P].items;
        items.insert(items.begin(), action(title, [] {}));
        if (!g_open) notify("A Lua mod opened its page - press F4");
        selectMenuPage(LUA_P);
        startTextEdit(LUA_P, title, [](std::string text) { g_lua.answer(text); rebuildLuaPage(); },
                      [] { g_lua.cancelAsk(); rebuildLuaPage(); });
        std::lock_guard<std::mutex> lock(g_textEditLock);
        g_textEditBuf = start.substr(0, kMaxTypedName);
    }
}

// ---------------------------------------------------------------------------
void buildUpstreamPages() {
    readSecondKeys();
    rebuildPositionsPage();
    g_pages[POSITIONS_P].title = "Saved Positions";
    buildLandmarksPage();
    rebuildPropEditorPage();
    g_pages[PROP_EDITOR_P].title = "Prop Editor";
    rebuildSavedCarsPage();
    g_pages[SAVED_CARS_P].title = "Saved Cars";
    buildWeaponGivePage();
    rebuildKeysPage();
    g_pages[KEYS_P].title = "Menu Keys";
    buildAboutPage();
    buildDiagPage();
    rebuildLuaModsPage();
    g_pages[MODS_P].title = "Lua Mods";
    rebuildLuaPage();
}

// ---- Quit game and the save warning (2026-12-20; ideas from VISE 0.9.1 pause_quit_logic and save protection, MIT,
// and ViceHook 0.24's save warning) ----
// The game saves while _IS_SAVE_IN_PROGRESS (0xF5B05E48C919637E, no arguments, BOOL; named in VISE's native list) is
// TRUE. Polled twice a second; the native is used only when the table has it.
bool g_saveWarn = true;
bool gameIsSaving() {
    static const bool has = nativeExists(0xF5B05E48C919637Eull) != FALSE;
    return has && _UNNAMED::_0xF5B05E48C919637E() != FALSE;
}
void tickSaveWarning() {
    static ULONGLONG at = 0;
    static bool was = false;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 500) return;
    at = now;
    const bool saving = gameIsSaving();
    if (saving == was) return;
    was = saving;
    if (!saving) return logLine("ViceMenu: save warning: the game finished saving");
    std::vector<std::string> on;
    int count = 0;
    for (const auto& m : g_lua.mods())
        if (m->on) { if (on.size() < 3) on.push_back(m->folder); ++count; }
    std::string list;
    for (const auto& n : on) list += (list.empty() ? "" : ", ") + n;
    if (count > 3) list += " and " + std::to_string(count - 3) + " more";
    logLine(("ViceMenu: save warning: the game is saving; Lua mods on: " + (list.empty() ? std::string("none") : list)).c_str());
    if (g_saveWarn && count > 0)
        notify("The game is saving with Lua mods on (" + list + "). The save may need them to load as it was.");
}

// Quit game: the window is asked to close (the game's own way out); if the game still runs 10 s later the process
// ends. Never while the game saves.
BOOL CALLBACK quitFindWindow(HWND h, LPARAM p) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    if (wcscmp(cls, L"ConsoleWindowClass") == 0 || wcscmp(cls, L"ViceHookOverlay") == 0) return TRUE;
    RECT r{};
    GetClientRect(h, &r);
    auto best = reinterpret_cast<std::pair<HWND, long>*>(p);
    const long area = (r.right - r.left) * (r.bottom - r.top);
    if (area > best->second) *best = {h, area};
    return TRUE;
}
void quitGame() {
    if (gameIsSaving()) return notify("The game is saving - quit again in a few seconds.");
    std::pair<HWND, long> best{nullptr, 0};
    EnumWindows(quitFindWindow, reinterpret_cast<LPARAM>(&best));
    logLine(best.first ? "ViceMenu: quit game: the game window was asked to close" : "ViceMenu: quit game: no game window found, ending the game");
    if (best.first) PostMessageW(best.first, WM_CLOSE, 0, 0);
    // The fallback runs on its own thread: if the game closes in time, Windows ends it with the process.
    CloseHandle(CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
        Sleep(10000);
        TerminateProcess(GetCurrentProcess(), 0);
        return 0;
    }, nullptr, 0, nullptr));
    if (!best.first) TerminateProcess(GetCurrentProcess(), 0);
}

// ---- Diagnostic centre and rollback (0.9.0, ROADMAP.md P2) --------------------------------------------------------
// One page that checks what usually goes wrong and lists what can be put back. Built when it is opened, not in a loop.
std::vector<std::filesystem::path> settingsSnapshots();
void restoreSnapshot(const std::filesystem::path& p);
std::string g_diagReport;
uint64_t folderBytes(const std::filesystem::path& dir, size_t* files) {
    uint64_t sum = 0;
    std::error_code ec;
    for (auto& e : std::filesystem::directory_iterator(dir, ec))
        if (e.is_regular_file(ec)) sum += e.file_size(ec), ++*files;
    return sum;
}
void buildDiagPage() {
    std::vector<Item> items;
    std::string report = std::string("VINCO diagnostic report, ") + vhcompat::kVersion + "\n";
    int warn = 0;
    auto line = [&](const char* state, const std::string& what, const std::string& detail) {
        if (std::strcmp(state, "OK") != 0) ++warn;
        report += std::string(state) + "  " + what + ": " + detail + "\n";
        items.push_back(described(action(std::string(state) + "  " + what, [] {}), detail));
    };
    items.push_back(section("Checks"));
    line(vhcompat::known() ? "OK" : "WARN", "Game build", vhcompat::describe(getGameVersion()));
    const uint32_t hv = getHookVersion();
    char dll[32];
    snprintf(dll, sizeof(dll), "%u.%u.%u", (hv >> 16) & 0xFF, (hv >> 8) & 0xFF, hv & 0xFF);
    line(vhdiag::hasHookRegister() ? "OK" : "WARN", "ViceHook.dll",
         std::string("version ") + dll + (vhdiag::hasHookRegister() ? ", crash reports and hook register present"
                                                                    : " is older than this menu: update ViceMenu.asi and ViceHook.dll together"));
    const auto& nat = vhdiag::nativeReport();
    std::string miss;
    for (size_t i = 0; i < nat.missing.size() && i < 8; ++i) miss += (i ? ", " : " Missing: ") + nat.missing[i];
    line(nat.missing.empty() ? "OK" : "WARN", "Natives",
         std::to_string(nat.bound) + " of the " + std::to_string(nat.used) + " the menu uses are in this game." + miss);
    line("OK", "Hooks", vhdiag::hookLine());
    const std::string crash = vhdiag::lastCrash();
    line(crash.empty() ? "OK" : "WARN", "Crash reports",
         crash.empty() ? std::string("none from an earlier run") : "an earlier run crashed - About > Show the last crash report copies it");
    line("OK", "Layer", layerName());
    size_t on = 0, failed = 0;
    std::string bad;
    for (auto& m : g_lua.mods()) {
        on += m->on;
        if (!m->on && !m->switchedOff) ++failed, bad += (bad.empty() ? " Stopped: " : ", ") + m->name;
    }
    line(failed ? "WARN" : "OK", "Lua mods", std::to_string(on) + " running, " + std::to_string(failed) + " stopped by an error." + bad +
         (failed ? " MODS > Lua scripts > Script manager shows why." : ""));
    std::error_code ec;
    const bool speedo = std::filesystem::exists(menuFile(L"VINCO_Speedo.png"), ec);
    const bool thumbs = std::filesystem::exists(menuFile(L"ViceHook_Thumbs.tsv"), ec) && std::filesystem::exists(menuFile(L"thumbs"), ec);
    line(speedo && thumbs ? "OK" : "WARN", "Menu files", std::string(speedo ? "" : "VINCO_Speedo.png missing (no gauges). ") +
         (thumbs ? "" : "thumbs or ViceHook_Thumbs.tsv missing (no pictures). ") + (speedo && thumbs ? "pictures and gauges present" : "Copy the whole release."));
    size_t logFiles = 0;
    const uint64_t logBytes = folderBytes(moduleDirectory() / L"ViceLogs", &logFiles);
    line(logBytes < (200ull << 20) ? "OK" : "WARN", "Logs", std::to_string(logFiles) + " files, " + std::to_string(logBytes >> 20) +
         " MB in ViceLogs" + (logBytes < (200ull << 20) ? "" : " - old logs can be deleted by hand"));
    line(std::filesystem::exists(menuFile(L"ViceMenu_Settings.ini"), ec) ? "OK" : "OK", "Saved settings",
         std::filesystem::exists(menuFile(L"ViceMenu_Settings.ini"), ec) ? "ViceMenu_Settings.ini is there (put back at start)" : "none saved (defaults at start)");
    {
        std::lock_guard<std::mutex> lock(vhupdate::g_lock);
        line("OK", "Update check", vhupdate::g_last + (vhupdate::g_atStart ? " (checks at start)" : " (off at start)"));
    }
    items.insert(items.begin(), section(warn ? std::to_string(warn) + " point(s) to look at" : "Everything looks fine"));
    items.push_back(described(action("Run the checks again", [] { buildDiagPage(); }), "Reads everything again (once, no loop)."));
    items.push_back(described(action("Copy the diagnostic report", [] {
        notify(copyToClipboard(g_diagReport + "\n" + aboutText()) ? "Diagnostic report copied - paste it into a bug report"
                                                                  : "The clipboard refused it");
    }), "The checks above plus the About lines, as plain text for an issue on GitHub. No personal data: versions, the "
        "game build, the layer's file name and counts."));
    items.push_back(described(action("Open the logs folder", [] {
        ShellExecuteW(nullptr, L"open", (moduleDirectory() / L"ViceLogs").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }), "Opens ViceLogs in Explorer (the game keeps running)."));
    // Rollback: the settings snapshots, the save backups and the menu files.
    items.push_back(section("Rollback"));
    const auto snaps = settingsSnapshots();
    if (snaps.empty())
        items.push_back(described(action("No settings snapshots yet", [] {}),
            "A snapshot of every switch and choice is kept before Load saved settings now, a profile, an import or a reset."));
    for (const auto& p : snaps) {
        const std::string name = p.stem().u8string().substr(9);
        items.push_back(described(action("Put back: " + name, [p] { restoreSnapshot(p); buildDiagPage(); }),
            "Puts every switch and choice of this snapshot back (ViceMenu_Backups\\" + p.filename().u8string() + "). A "
            "snapshot of the current state is not taken first - use Save to the profile if you want to keep it."));
    }
    size_t saveCopies = 0;
    const auto data = moduleDirectory().parent_path() / L"data";
    for (auto& title : std::filesystem::directory_iterator(data, ec))
        for (auto& e : std::filesystem::directory_iterator(title.path(), ec))
            if (e.path().filename().u8string().rfind("saves.before-vinco-", 0) == 0) ++saveCopies;
    items.push_back(described(action("Save backups: " + std::to_string(saveCopies) + " (game's data folder)", [] {}),
        "Before a row changes the save (bank, garage, 10 spots) the save folder is copied to saves.before-vinco-<what>-<time> "
        "beside it. To go back: quit the game, rename the saves folder, rename the backup to saves. The menu never "
        "does this itself."));
    items.push_back(described(action("Menu version: tools\\install-vinco.ps1 -Rollback", [] {}),
        "The release's install script copies the old ViceMenu.asi, ViceHook.dll and scripts to mods\\VINCO-backups before "
        "an update; with -Rollback it puts the newest backup back (game closed)."));
    g_diagReport = report;
    replacePageItems(DIAG_P, std::move(items));
    g_pages[DIAG_P].title = "Diagnostic centre";
}

#include "tester_tools.inc"

void tickUpstream() {
    VH_PERF_CALL("up.vhupdate.tick", vhupdate::tick());
    VH_PERF_CALL("up.vhtest.tick", vhtest::tick());  // the test list is built when it is opened (2026-12-20)
    {  // the diagnostic centre is read when it is opened (0.9.0)
        static bool wasDiag = false;
        const bool diag = g_open && !g_stack.empty() && g_stack.back() == DIAG_P;
        if (diag && !wasDiag) buildDiagPage();
        wasDiag = diag;
    }
    VH_PERF_CALL("up.tickSaveWarning", tickSaveWarning());
    VH_PERF_CALL("up.tickTextEdit", tickTextEdit());
    VH_PERF_CALL("up.tickKeyCapture", tickKeyCapture());
    VH_PERF_CALL("up.tickSettingsWatch", tickSettingsWatch());
    VH_PERF_CALL("up.tickLua", tickLua());
}
