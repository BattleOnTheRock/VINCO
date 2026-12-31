// Saved positions with names, the story's start points, the prop editor with its sets, saved cars with their whole part list,
// weapons given the game's own way, a second key for each menu key, the settings file read again when it changes, the
// pages About and Diagnostics, the check for updates, and the menu's side of the Lua mods.
// Included at the end of menu.cpp, so every helper above is in scope.

// luahost.h is included at the top of menu.cpp, outside the anonymous namespace: menu/lua/ defines lh::Host

}  // namespace
#include "events_core.h"
#include "release_wait.h"
#include "util/windows_help.h"
namespace {

namespace vhup {
#include "landmarks.h"
#include "mission_starts.h"
}  // namespace vhup

using PartFn = BOOL (*)(Vehicle, uint32_t);  // for the Lua side below

// ---------------------------------------------------------------------------
// Typing a name into a row (Enter keeps, Esc cancels). Keys arrive in onKey (textEditKey);
// the fiber shows the text in the row and runs the callback (tickTextEdit).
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

std::string cleanTypedName(std::string s) { return textcore::cleanTypedName(s, kMaxTypedName); }
void tickTextEdit();
void startTextEdit(int page, const std::string& rowLabel, std::function<void(std::string)> then,
                   std::function<void()> onCancel = nullptr) {
    if (g_textEditPage >= 0 && g_textEditPage != page) {  // a name in a row of another page: left as with Esc, and that row reads as before
        if (g_textEdit) textEditKey(VK_ESCAPE, 0);  // not one that Enter has just finished
        tickTextEdit();
    }
    MenuRow* row = pageRow(page, rowLabel);
    if (!row) return;
    {
        std::lock_guard<std::mutex> lock(g_textEditLock);
        g_textEditBuf.clear();
    }
    g_textEditPage = page;
    g_textEditRow = static_cast<int>(row - g_book.sheets[static_cast<size_t>(page)].rows.data());
    g_textEditLabel = rowLabel;
    g_textEditThen = std::move(then);
    g_textEditOnCancel = std::move(onCancel);
    g_textEditDone = g_textEditCancel = false;
    g_textEdit = true, ++g_textEditBegun;
    notify("Type a name - Enter keeps it, Esc cancels");
}

// Menu redesign (2026-12-19): the context panel shows a name being typed into a row of a page that is not on screen.
int textEditPage() { return g_textEdit ? g_textEditPage : -1; }
std::string textEditShown() {
    if (!g_textEdit || g_textEditPage < 0) return {};
    const auto& items = g_book.sheets[static_cast<size_t>(g_textEditPage)].rows;
    return g_textEditRow >= 0 && static_cast<size_t>(g_textEditRow) < items.size() ? items[static_cast<size_t>(g_textEditRow)].caption
                                                                                 : std::string();
}

void tickTextEdit() {
    if (g_textEditPage < 0) return;
    auto& items = g_book.sheets[static_cast<size_t>(g_textEditPage)].rows;
    MenuRow* row = g_textEditRow >= 0 && static_cast<size_t>(g_textEditRow) < items.size() ? &items[static_cast<size_t>(g_textEditRow)] : nullptr;
    std::string text;
    {
        std::lock_guard<std::mutex> lock(g_textEditLock);
        text = g_textEditBuf;
    }
    if (g_textEdit && row) {
        row->caption = "Name: " + text + "_";
        return;
    }
    if (row) row->caption = g_textEditLabel;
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
void replacePageItems(int page, std::vector<MenuRow> items) {
    g_book.sheets[static_cast<size_t>(page)].rows = std::move(items);
    const int last = std::max(0, static_cast<int>(g_book.sheets[static_cast<size_t>(page)].rows.size()) - 1);
    if (static_cast<size_t>(page) < g_book.chosen.size()) g_book.chosen[static_cast<size_t>(page)] = std::clamp(g_book.chosen[static_cast<size_t>(page)], 0, last);
}

std::vector<std::string> splitTabs(const std::string& line, char sep = '\t') { return textcore::splitTabs(line, sep); }
// On the disk when it comes back. What the menu writes by itself while you play goes through filecore::writeSoon or a KeptFile.
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text) { return filecore::writeWhole(path, text); }
// ---------------------------------------------------------------------------
// Teleport to a point, the waypoint's way: held over it until the ground has loaded, then put down on it. Saved positions have
// a way of their own, below.
// ---------------------------------------------------------------------------
void startTeleportTo(Vector3 dest, const std::string& what) {
    beginTeleport(dest, what);
}

// ---------------------------------------------------------------------------
// Saved positions: up to 1,000, each with a name, in VINCO_Positions.ini beside the menu. The text of the file is saved_places.h.
// ---------------------------------------------------------------------------
vinco::places::Book g_positionBook;
std::vector<vinco::places::Place>& g_positions = g_positionBook.places;
bool g_positionsRead = false;  // stays false while a file is there that cannot be read: then nothing is written over it either
int g_positionForget = 0;
void rebuildPositionsPage();

void readPositions() {
    const auto path = menuFile(L"VINCO_Positions.ini");
    std::error_code ec;
    const bool there = std::filesystem::exists(path, ec);
    std::string text;
    if (there || ec) {
        const auto bytes = ec ? std::uintmax_t{0} : std::filesystem::file_size(path, ec);
        std::ifstream in(path, std::ios::binary);
        if (!ec && in && bytes <= 16u << 20) {
            text.resize(static_cast<size_t>(bytes));
            in.read(text.data(), static_cast<std::streamsize>(bytes));
        }
        if (ec || !in || bytes > 16u << 20) {
            static bool told = false;
            if (!std::exchange(told, true)) logLine("VINCO: saved positions: VINCO_Positions.ini cannot be read now - nothing is saved over it");
            return;
        }
    }
    g_positionBook = vinco::places::read(text);
    g_positionsRead = true;
    const auto& b = g_positionBook;
    if (!there) return;
    char line[200];
    snprintf(line, sizeof(line), "VINCO: saved positions: %zu read, %zu lines refused (%zu not numbers, %zu outside the map; they stay in the file)", b.places.size(), b.noNumber + b.offTheMap, b.noNumber,
             b.offTheMap);
    logLine(line);
}
bool writePositions() { return g_positionsRead && filecore::writeSoon(menuFile(L"VINCO_Positions.ini"), vinco::places::written(g_positionBook)); }

// Your place, or the place of the vehicle you drive. Without a name it gets the next free "Position N".
void savePositionHere(std::string name) {
    if (!g_positionsRead) readPositions();
    if (!g_positionsRead) return notify("Saved positions: VINCO_Positions.ini cannot be read now, so nothing is saved");
    if (g_positions.size() >= vinco::places::kMost) return notify("Saved positions: 1,000 is the limit. Forget one first");
    const Entity who = mover();
    if (!who.valid() || !ENTITY::DOES_ENTITY_EXIST(who)) return notify("Saved positions: you are not in the game yet");
    vinco::places::Place place;
    place.at = ENTITY::GET_ENTITY_COORDS(who, FALSE);
    if (!vinco::places::onTheMap(place.at)) return notify("Saved positions: this place is outside the map");
    const float heading = ENTITY::GET_ENTITY_HEADING(who);
    place.heading = std::isfinite(heading) ? vinco::places::wholeTurn(heading) : 0.f;
    place.name = vinco::places::freeName(g_positions, name);
    const std::string shown = place.name;
    g_positions.push_back(std::move(place));
    if (writePositions()) notify("Saved as " + shown);
    else g_positions.pop_back(), notify("Saved positions: the file could not be written, nothing is saved");
    rebuildPositionsPage();
}

// On the way to a saved position: you are there at once, held in place until the ground has loaded, then let go exactly there.
struct Arrival {
    Entity who{};
    Vector3 at{};
    float heading = 0.f;
    ULONGLONG since = 0;  // 0: nobody is on the way
} g_arrival;
LentGuard g_arrivalHold;
void arrivalOver() {
    if (!g_arrival.since) return;
    g_arrival = {};
    g_arrivalHold.giveBack();
}
void tickArrival() {
    if (!g_arrival.since) return;
    const Arrival a = g_arrival;
    const ULONGLONG age = GetTickCount64() - a.since;
    // Another teleport, no-clip, another body or vehicle, a death, a loaded save: this one lets go and does nothing more.
    const bool settled = age >= 500;  // the game may need a moment before it says the new place
    if (!ENTITY::DOES_ENTITY_EXIST(a.who) || mover() != a.who || ENTITY::IS_ENTITY_DEAD(me()) || g_wish.you.throughWalls || g_tp.phase != 0 ||
        (settled && distanceBetween(ENTITY::GET_ENTITY_COORDS(a.who, FALSE), a.at) > 5.f))
        return arrivalOver();
    STREAMING::REQUEST_COLLISION_AT_COORD(a.at);
    const bool loaded = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(a.who) != FALSE;
    if (!settled || (!loaded && age < 10000)) return;
    if (!loaded) logLine("VINCO: teleport: the ground there did not load in 10 s - you are let go anyway");
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(a.who, a.at, FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(a.who, a.heading);  // radians
    ENTITY::SET_ENTITY_VELOCITY(a.who, vec(0.f, 0.f, 0.f));
    arrivalOver();
}
void travelTo(Entity who, Vector3 at, float heading) {
    if (!who.valid()) return;
    arrivalOver();
    STREAMING::REQUEST_COLLISION_AT_COORD(at);
    teleport(who, at);  // also remembers where you were
    ENTITY::SET_ENTITY_HEADING(who, heading);  // radians
    if (g_wish.you.throughWalls) return;
    g_arrival = {who, at, heading, GetTickCount64()};
    g_arrivalHold.hold(who, true);
}
void goToPosition(size_t i) {
    if (i >= g_positions.size()) return;
    const vinco::places::Place place = g_positions[i];
    if (g_tp.phase != 0) return notify("Saved positions: another teleport is still running");
    const Entity who = mover();
    if (!who.valid() || !ENTITY::DOES_ENTITY_EXIST(who)) return notify("Saved positions: you are not in the game yet");
    travelTo(who, place.at, place.heading);
    notify("Taking you to " + place.name);
}

void rebuildPositionsPage() {
    if (!g_positionsRead) readPositions();
    std::vector<MenuRow> items;
    items.push_back(headline("Save"));
    items.push_back(buttonFor("Save here with a name", [] {
        startTextEdit(POSITIONS_P, "Save here with a name", [](std::string name) { savePositionHere(std::move(name)); });
    }).explain("Type the name on the keyboard, Enter saves (an empty name becomes Position N), Esc cancels. Kept in "
        "VINCO_Positions.ini beside the menu, a line for each."));
    items.push_back(buttonFor("Save here (Position N)", [] { savePositionHere(""); }).explain(
        "Saves where you (or the vehicle you drive) are at once, named Position N."));
    items.push_back(headline("Saved positions (" + std::to_string(g_positions.size()) + ")"));
    if (g_positions.empty()) items.push_back(buttonFor("No saved positions yet", [] {}).explain("Save one above."));
    for (size_t i = 0; i < g_positions.size(); ++i) {
        char where[64];
        snprintf(where, sizeof(where), "%.0f %.0f %.0f", g_positions[i].at.x, g_positions[i].at.y, g_positions[i].at.z);
        items.push_back(buttonFor(g_positions[i].name, [i] { goToPosition(i); }).explain(
            std::string("Takes you there (") + where + ") and turns you the way you faced. You are held until the ground has loaded. Undo last teleport goes back."));
    }
    if (!g_positions.empty()) {
        items.push_back(headline("Forget"));
        std::vector<std::string> names;
        for (const auto& p : g_positions) names.push_back(p.name);
        g_positionForget = std::clamp(g_positionForget, 0, static_cast<int>(names.size()) - 1);
        items.push_back(oneOf("Position to forget", &g_positionForget, names).explain("Pick it, then Forget it."));
        items.push_back(confirmed(buttonFor("Forget it", [] {
            if (g_positionForget < 0 || static_cast<size_t>(g_positionForget) >= g_positions.size()) return;
            const std::string name = g_positions[static_cast<size_t>(g_positionForget)].name;
            vinco::places::forget(g_positionBook, static_cast<size_t>(g_positionForget));
            notify(writePositions() ? "Forgot " + name : std::string("Forgotten for now, but the file could not be written: it comes back at the next start"));
            rebuildPositionsPage();
        }), "Forget the selected saved position?", true));
    }
    replacePageItems(POSITIONS_P, std::move(items));
}

// ---------------------------------------------------------------------------
// Landmarks: real places from two open maps, then the starts of the story's missions (last: their titles give the story away).
// Each row stands for its place by its label (a pin finds it by that), so no name is on the page twice (tests/tablestest.cpp).
// ---------------------------------------------------------------------------
void buildLandmarksPage() {
    std::vector<MenuRow> items;
    const auto add = [&items](const char* title, const vhup::Landmark* places, int count, const char* what) {
        items.push_back(headline(std::string(title) + " (" + std::to_string(count) + ")"));
        for (const auto* p = places; p != places + count; ++p)
            items.push_back(buttonFor(p->name, [p] { startTeleportTo(vec(p->x, p->y, p->z), p->name); }).explain(what));
    };
    for (const auto& g : vhup::kLandmarkGroups)
        add(g.title, g.places, g.count, "A place from Open GTA 6 Map and GTA VI Landmarks Data (CC BY 4.0). You are held high above it until the "
            "ground has loaded, then put down; Undo last teleport goes back.");
    add("Mission starts", vhup::kMissionStarts, static_cast<int>(std::size(vhup::kMissionStarts)),
        "Where a mission of the story starts. You are held high above it until the ground has loaded, then put down; Undo last teleport goes back.");
    g_book.sheets[LANDMARKS_P] = {"Landmarks", std::move(items)};
}

// ---------------------------------------------------------------------------
// Prop editor: the props spawned through the menu, moved along the map's axes or turned in steps,
// frozen where they are put. Sets: "props\<name>.txt", one prop per line: 0xMODEL x y z pitch roll yaw
// (degrees; the rotation natives take radians, so the menu converts).
// ---------------------------------------------------------------------------
int g_propPick = 0, g_propStep = 1, g_propSetPick = 0;
std::vector<size_t> g_propIndex;        // into g_spawned: the props that still exist
std::vector<Entity> g_propThing;        // the same props themselves: a place in g_spawned is another thing once that list has lost an entry
// The prop of a line of the list, none when it is gone. Never through its place in g_spawned: after the list had moved, MOVE and DELETE
// took the neighbour, which may be a car or a person.
Entity propAt(size_t k) { return k < g_propThing.size() && ENTITY::DOES_ENTITY_EXIST(g_propThing[k]) ? g_propThing[k] : Entity{}; }
std::vector<std::string> g_propSetNames;
const float kPropMove[] = {0.05f, 0.25f, 1.0f, 5.0f};
const float kPropTurn[] = {1.f, 5.f, 15.f, 45.f};
constexpr float kDegToRad = 3.14159265f / 180.f;
void rebuildPropEditorPage();

std::filesystem::path propSetFolder() { return menuFile(L"props"); }

void readPropSetNames() {
    g_propSetNames.clear();
    std::error_code ec;
    for (std::filesystem::directory_iterator it(propSetFolder(), ec), end; !ec && it != end; it.increment(ec))  // a range-for throws when the step fails
        if (it->path().extension() == L".txt") g_propSetNames.push_back(it->path().stem().u8string());
    std::sort(g_propSetNames.begin(), g_propSetNames.end());
}

Entity pickedProp() {
    return g_propPick < 0 ? Entity{} : propAt(static_cast<size_t>(g_propPick));
}

void propMove(float dx, float dy, float dz) {
    const Entity e = pickedProp();
    if (!e.valid()) return notify("Prop editor: pick a prop that still exists (Refresh)");
    const float s = kPropMove[std::clamp(g_propStep, 0, 3)];
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    // without the game's own lift: SET_ENTITY_COORDS put the prop 11 cm higher with every press (test run of 2026-12-22)
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, vec(p.x + dx * s, p.y + dy * s, p.z + dz * s), FALSE, FALSE, FALSE, 0.f);
}

// Rotation order 2: x pitch, y roll, z yaw; radians.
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
    for (size_t k = 0; k < g_propThing.size(); ++k) {
        if (!all && static_cast<int>(k) != g_propPick) continue;
        if (const Entity e = propAt(k); e.valid()) gone += removeEntity(e);
    }
    notify("Prop editor: " + std::to_string(gone) + " prop(s) deleted");
    rebuildPropEditorPage();
}

void propSaveSet(std::string name) {
    name = filecore::asFileName(std::move(name));  // what no file name of Windows may have, a device (CON, NUL), a dot at the end
    if (name.empty()) return notify("Prop set: a name is needed");
    std::string text = "# VINCO prop set: 0xMODEL x y z pitch roll yaw (degrees)\n";
    int n = 0;
    char b[160];
    for (size_t k = 0; k < g_propThing.size(); ++k) {
        const Entity e = propAt(k);
        if (!e.valid()) continue;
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
        // A set is a text file anybody can write or pass on: "nan" and "inf" are numbers for sscanf, and no place for the game.
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(pitch) || !std::isfinite(roll) || !std::isfinite(yaw)) continue;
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
    g_propIndex.clear(), g_propThing.clear();
    std::vector<std::string> props;
    for (size_t i = 0; i < g_spawned.size(); ++i) {
        if (g_spawned[i].what != "object" || !ENTITY::DOES_ENTITY_EXIST(g_spawned[i].e)) continue;
        g_propIndex.push_back(i), g_propThing.push_back(g_spawned[i].e);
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
    std::vector<MenuRow> items;
    items.push_back(headline("Prop"));
    items.push_back(buttonFor("Refresh prop list", [] { rebuildPropEditorPage(); notify("Prop list refreshed"); }).explain(
        "Lists the props spawned through the menu this session that still exist (Prop Library, prop sets)."));
    items.push_back(oneOf("Prop", &g_propPick, props).explain("The prop the rows below move, turn or delete."));
    items.push_back(oneOf("Step", &g_propStep, {"0.05 m / 1 deg", "0.25 m / 5 deg", "1 m / 15 deg", "5 m / 45 deg"}).explain(
        "How far one press moves or turns."));
    items.push_back(headline("Move (map axes)"));
    items.push_back(buttonFor("East +X", [] { propMove(1, 0, 0); }));
    items.push_back(buttonFor("West -X", [] { propMove(-1, 0, 0); }));
    items.push_back(buttonFor("North +Y", [] { propMove(0, 1, 0); }));
    items.push_back(buttonFor("South -Y", [] { propMove(0, -1, 0); }));
    items.push_back(buttonFor("Up", [] { propMove(0, 0, 1); }));
    items.push_back(buttonFor("Down", [] { propMove(0, 0, -1); }));
    items.push_back(headline("Turn"));
    items.push_back(buttonFor("Turn left", [] { propTurn(0, 0, 1); }));
    items.push_back(buttonFor("Turn right", [] { propTurn(0, 0, -1); }));
    items.push_back(buttonFor("Tilt forward", [] { propTurn(1, 0, 0); }));
    items.push_back(buttonFor("Tilt back", [] { propTurn(-1, 0, 0); }));
    items.push_back(buttonFor("Roll left", [] { propTurn(0, -1, 0); }));
    items.push_back(buttonFor("Roll right", [] { propTurn(0, 1, 0); }));
    items.push_back(buttonFor("Level it", [] { propLevel(); }).explain("Pitch and roll back to 0, the heading stays."));
    items.push_back(headline("Delete"));
    items.push_back(confirmed(buttonFor("Delete this prop", [] { propDelete(false); }), "Delete the selected prop?", true));
    items.push_back(confirmed(buttonFor("Delete all my props", [] { propDelete(true); }), "Delete every prop spawned through the menu?", true));
    items.push_back(headline("Prop sets"));
    items.push_back(buttonFor("Save all props as a set", [] {
        startTextEdit(PROP_EDITOR_P, "Save all props as a set", [](std::string name) { propSaveSet(std::move(name)); });
    }).explain("Type the set's name, Enter saves every listed prop to \"props\\<name>.txt\" beside the menu."));
    items.push_back(oneOf("Prop set", &g_propSetPick, sets).explain("Sets saved in the \"props\" folder."));
    items.push_back(buttonFor("Load the set", [] { propLoadSet(); }).explain(
        "Spawns every prop of the set where it was saved, turned and frozen (needs SETTINGS > Labs > experimental spawning)."));
    replacePageItems(PROP_EDITOR_P, std::move(items));
}

// ---------------------------------------------------------------------------
// Saved cars: the car you sit in, saved by name with its whole part list (paint, tint,
// rims, neon, body parts and trim, performance parts). Spawned again exactly so: the model's own parts it didn't have
// come off, each saved part goes on. VINCO_Cars.txt beside the menu: name|0xMODEL|id,id,...
// ---------------------------------------------------------------------------
struct SavedCar { std::string name; uint64_t model; std::vector<uint32_t> parts; };
std::vector<SavedCar> g_cars;
KeptFile g_carsFile;
bool g_carsPageBehind = false;  // the page was built while another program held the file
int g_carForget = 0;
int g_carPick = 0;  // 2026-12-20: "Saved car" for Spawn and get in / Update it with the car I'm in
void rebuildSavedCarsPage();

constexpr size_t kMostCars = 500;
bool readCars() {  // false: another program holds the file, so nobody knows the cars in it
    return g_carsFile.readNamed(menuFile(L"VINCO_Cars.txt"), [](std::string_view line) {
        const auto f = textcore::splitTabs(line, '|');
        if (f.size() != 3) return;
        if (g_cars.size() >= kMostCars) return g_carsFile.leftOut();  // more cars than the list takes: the file is not written short
        SavedCar c{cleanTypedName(textcore::nameAtStart(f[0])), std::strtoull(f[1].c_str(), nullptr, 16), {}};
        if (!c.model) return;
        for (const auto& id : splitTabs(f[2], ','))
            if (!id.empty() && c.parts.size() < 4096) c.parts.push_back(static_cast<uint32_t>(std::strtoul(id.c_str(), nullptr, 16)));
        g_cars.push_back(std::move(c));
    });
}
const char* const kCarsHeld = "Saved cars: VINCO_Cars.txt is in use by another program, so nothing is changed";
const char* const kCarsCut = "Saved cars: VINCO_Cars.txt holds more than 500 cars, so nothing is changed. Take lines out of the file first";
const char* const kCarsFull = "Saved cars: 500 is the most - forget one first";
const char* carsNotWritten() { return g_carsFile.cut() ? kCarsCut : "Saved cars: writing failed"; }

bool writeCars() {
    std::string text = "# VINCO saved cars: name|0xMODEL|part ids (hex, comma separated)\n";
    char b[32];
    for (const auto& c : g_cars) {
        snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(c.model));
        text += textcore::nameToStart(c.name) + "|" + b + "|";
        for (size_t i = 0; i < c.parts.size(); ++i) {
            snprintf(b, sizeof(b), "%s%08X", i ? "," : "", c.parts[i]);
            text += b;
        }
        text += "\n";
    }
    return g_carsFile.write(menuFile(L"VINCO_Cars.txt"), text);
}

// This one is the saved car, as long as it looks like it: for its picture.
void linkSavedCar(const Vehicle& v, const SavedCar& c) {
    if (const uint64_t look = vhcarpics::savedLook(c.model, c.parts)) vhcarpics::link(v, vinco::carpics::savedCar(c.model, c.parts), look);
}

void saveCarHere(std::string name) {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Saved cars: sit in the car first");
    std::vector<uint32_t> parts(4096);
    const int n = getVehicleParts(v, parts.data(), static_cast<int>(parts.size()));
    if (n < 0) return notify("Saved cars: the part list is not readable (VINCOHook log says why)");
    parts.resize(static_cast<size_t>(std::min(n, 4096)));
    if (!readCars()) return notify(kCarsHeld);
    if (g_carsFile.cut()) return notify(kCarsCut);
    if (g_cars.size() >= kMostCars) return notify(kCarsFull);  // the next start would read 500 of them and write the others away
    if (name.empty()) name = "Car " + std::to_string(g_cars.size() + 1);
    g_cars.push_back({name, ENTITY::GET_ENTITY_MODEL(v), std::move(parts)});
    linkSavedCar(v, g_cars.back());
    notify(writeCars() ? "Saved car " + name + " (" + std::to_string(n) + " parts)" : std::string(carsNotWritten()));
    rebuildSavedCarsPage();
}

// VEHICLE > Garage cards (menu redesign): the saved cars without their parts.
size_t savedCarCount() {
    if (!g_carsFile.asked()) readCars();  // asked in every frame: while the file is held only the tick looks again
    return g_cars.size();
}
std::string savedCarName(size_t i) { return i < g_cars.size() ? g_cars[i].name : std::string(); }
uint64_t savedCarModel(size_t i) { return i < g_cars.size() ? g_cars[i].model : 0; }
vinco::carpics::Owner savedCarOwner(size_t i) { return i < g_cars.size() ? vinco::carpics::savedCar(g_cars[i].model, g_cars[i].parts) : 0; }
size_t savedCarParts(size_t i) { return i < g_cars.size() ? g_cars[i].parts.size() : 0; }

void spawnSavedCar(size_t i) {
    if (i >= g_cars.size()) return;
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    const SavedCar& c = g_cars[i];
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 5.f, 0.f));
    Vehicle v{};
    if (!spawnVehicle(c.model, at, ENTITY::GET_ENTITY_HEADING(me()), &v) || !v.valid())
        return notify("Saved cars: the game refused " + c.name + " (model missing? VINCOHook log says why)");
    rememberSpawn(v, "vehicle", c.model);
    vhdown::setDown(v, "vehicle", c.model, ENTITY::GET_ENTITY_COORDS(me(), FALSE));  // before you are put at its wheel
    seatIfAsked(v, c.name.c_str());
    std::vector<uint32_t> has(4096);
    const int n = getVehicleParts(v, has.data(), static_cast<int>(has.size()));
    int removed = 0, missing = 0;
    for (int k = 0; k < std::min(n, 4096); ++k)
        if (std::find(c.parts.begin(), c.parts.end(), has[static_cast<size_t>(k)]) == c.parts.end())
            removed += removeVehiclePart(v, has[static_cast<size_t>(k)]) ? 1 : 0;
    for (uint32_t id : c.parts) missing += addVehiclePart(v, id) ? 0 : 1;
    linkSavedCar(v, c);
    char b[160];
    snprintf(b, sizeof(b), "VINCO: saved car %s: %zu parts, %d of the model's own removed, %d not taken", c.name.c_str(),
             c.parts.size(), removed, missing);
    logLine(b);
    notify(c.name + " is here (" + std::to_string(c.parts.size()) + " parts" + (missing ? ", " + std::to_string(missing) + " not taken" : "") + ")");
}

// 2026-12-20: the chosen saved car gets the model and part list of the car you sit in (same name).
void updateSavedCar(size_t i) {
    if (i >= g_cars.size()) return;
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Saved cars: sit in the car first");
    std::vector<uint32_t> parts(4096);
    const int n = getVehicleParts(v, parts.data(), static_cast<int>(parts.size()));
    if (n < 0) return notify("Saved cars: the part list is not readable (VINCOHook log says why)");
    parts.resize(static_cast<size_t>(std::min(n, 4096)));
    if (g_carsFile.cut()) return notify(kCarsCut);
    const auto before = savedCarOwner(i);
    g_cars[i].model = ENTITY::GET_ENTITY_MODEL(v);
    g_cars[i].parts = std::move(parts);
    if (before != savedCarOwner(i)) {
        const bool twin = std::any_of(g_cars.begin(), g_cars.end(), [before](const SavedCar& c) { return vinco::carpics::savedCar(c.model, c.parts) == before; });
        if (!twin) vhcarpics::changed(before, savedCarOwner(i), g_cars[i].model, vhcarpics::savedLook(g_cars[i].model, g_cars[i].parts));  // else the picture is the other one's too
    }
    linkSavedCar(v, g_cars[i]);
    notify(writeCars() ? "Updated " + g_cars[i].name + " (" + std::to_string(n) + " parts)" : std::string(carsNotWritten()));
    rebuildSavedCarsPage();
}

// Is there a car in the row "Saved car"? While the file was held the row showed none: then you choose first, or the wrong one is taken.
bool savedCarPicked() {
    if (!readCars()) return notify(kCarsHeld), false;
    if (g_carsPageBehind) return rebuildSavedCarsPage(), notify("Saved cars: the list is there again. Choose the car first"), false;
    if (static_cast<size_t>(g_carPick) < g_cars.size()) return true;
    return notify("Saved cars: save a car first"), false;
}

void rebuildSavedCarsPage() {
    g_carsPageBehind = !readCars();
    std::vector<MenuRow> items;
    items.push_back(headline("Save"));
    items.push_back(buttonFor("Save the car I'm in", [] {
        if (!myVehicle().valid()) return notify("Saved cars: sit in the car first");
        startTextEdit(SAVED_CARS_P, "Save the car I'm in", [](std::string name) { saveCarHere(std::move(name)); });
    }).explain("Type a name, Enter saves the car's model and its whole part list (paint, "
        "tint, rims, neon, body parts, trim, performance) to VINCO_Cars.txt beside the menu. Damage, dirt and fuel "
        "are not saved."));
    items.push_back(headline("Saved cars (" + std::to_string(g_cars.size()) + ")"));
    if (g_carsPageBehind) items.push_back(buttonFor("The list is in use by another program", [] { notify(kCarsHeld); }).explain(
        "VINCO_Cars.txt could not be read. Your cars are still in it: they come back here as soon as the other program lets go of it."));
    else if (g_cars.empty()) items.push_back(buttonFor("No saved cars yet", [] {}).explain("Sit in a car and save it above."));
    for (size_t i = 0; i < g_cars.size(); ++i)
        items.push_back(buttonFor(g_cars[i].name + "  (" + std::to_string(g_cars[i].parts.size()) + " parts)", [i] { spawnSavedCar(i); }).explain(
            "Spawns the car 5 m in front of you and makes it exactly the saved one: parts it came with that the saved "
            "car didn't have come off, every saved part goes on (needs SETTINGS > Labs > experimental spawning)."));
    {  // 2026-12-20: one chosen car for the Garage tab
        items.push_back(headline("Chosen car"));
        std::vector<std::string> names;
        for (const auto& c : g_cars) names.push_back(c.name);
        if (names.empty()) names.push_back(g_carsPageBehind ? "(in use elsewhere)" : "(no saved cars yet)");
        g_carPick = std::clamp(g_carPick, 0, static_cast<int>(names.size()) - 1);
        items.push_back(oneOf("Saved car", &g_carPick, names).explain("The saved car the two rows below use."));
        items.push_back(buttonFor("Spawn it and get in", [] {
            if (!savedCarPicked()) return;
            spawnAndGetIn([] { spawnSavedCar(static_cast<size_t>(g_carPick)); });
        }).explain("Spawns the chosen saved car with all its parts and seats you at the wheel (needs SETTINGS > Labs > "
            "experimental spawning). In testing."));
        items.push_back(confirmed(buttonFor("Update it with the car I'm in", [] {
            if (!savedCarPicked()) return;
            updateSavedCar(static_cast<size_t>(g_carPick));
        }).explain("The chosen saved car takes the model, paint and parts of the car you sit in; its name stays. For a car you "
            "tuned further after saving it. In testing."), "Overwrite the chosen saved car with the car you sit in?", true));
    }
    if (!g_cars.empty()) {
        items.push_back(headline("Forget"));
        std::vector<std::string> names;
        for (const auto& c : g_cars) names.push_back(c.name);
        g_carForget = std::clamp(g_carForget, 0, static_cast<int>(names.size()) - 1);
        items.push_back(oneOf("Car to forget", &g_carForget, names));
        items.push_back(confirmed(buttonFor("Forget the car", [] {
            if (g_carForget < 0 || static_cast<size_t>(g_carForget) >= g_cars.size()) return;
            if (g_carsFile.cut()) return notify(kCarsCut);
            const std::string name = g_cars[static_cast<size_t>(g_carForget)].name;
            const auto owner = savedCarOwner(static_cast<size_t>(g_carForget));
            g_cars.erase(g_cars.begin() + g_carForget);
            vhcarpics::forgotten(owner);
            notify(writeCars() ? "Forgot " + name : std::string(carsNotWritten()));
            rebuildSavedCarsPage();
        }), "Forget the selected saved car?", true));
    }
    replacePageItems(SAVED_CARS_P, std::move(items));
}

// ---------------------------------------------------------------------------
// Give weapon, the game's way: VI_GIVE_ITEM_TO_PED_ASYNC as the game's own weapon cheats call it, with the WEAPONSPEC_*
// keys of our list of weapons (weaponlist.h). Seen working in the game.
// ---------------------------------------------------------------------------
namespace vhsaves { bool may(const char* what, std::string* why); }  // save_pages.inc
int giveWeaponsGame(const vinco::arms::Weapons& list) {  // how many the game took
    int ok = 0;
    if (std::string why; !vhsaves::may("The weapons you own.", &why)) return notify(why), 0;
    for (const vinco::arms::Weapon* w : list) ok += giveWeapon(me(), w->item) ? 1 : 0;
    return ok;
}

// One weapon for any person (bodyguards, riot, People Nearby). False: the game refused.
bool giveWeaponTo(const Ped& p, uint32_t key) { return giveWeapon(p, key) != FALSE; }
// The same for a crowd: hands the request over and goes on (0.1 s each otherwise, in which nothing else of the menu runs).
// The read-back is the caller's. Refused at once: the waiting call has another try.
bool giveWeaponSoon(const Ped& p, uint32_t key) { return giveWeaponStart(p, key) != 0 || giveWeaponTo(p, key); }
// A person, a vehicle, a thing, created without waiting. Ticket 0: refused.
uint32_t spawnPersonSoon(uint64_t model, const Vector3& at, float heading) { return spawnPedStart(model, at, heading); }
uint32_t spawnVehicleSoon(uint64_t model, const Vector3& at, float heading) { return spawnVehicleStart(model, at, heading); }
uint32_t spawnObjectSoon(uint64_t model, const Vector3& at) { return spawnObjectStart(model, at); }
int spawnPersonState(uint32_t ticket, Entity* out) { return asyncState(ticket, out); }  // 1 running, 2 done, 3 failed

ULONGLONG g_luaStillAt = 0, g_luaStillMs = 0;  // since when the mods' clock stands (0: it runs), and how long it stood so far
namespace vhgs {
bool worldStands();  // game_state.inc
std::string weaponTitle(uint32_t key) {
    const vinco::arms::Weapon* const w = vinco::arms::find(key);
    return w ? w->label : "Weapon";
}
}  // namespace vhgs
// The player's weapon sets (Weapons > Weapon set). Which headings a set has: forward/R6.weapons.h.
int giveWeaponSetGame(int set) { return giveWeaponsGame(vinco::arms::ofSet(set)); }

// Things that are no weapons are no part of "Give every weapon": with them given, picking unarmed kept switching weapons.
void buildWeaponGivePage() {
    namespace arms = vinco::arms;
    std::vector<MenuRow> items;
    items.push_back(buttonFor("Give every weapon (" + std::to_string(arms::everyWeapon().size()) + ")", [] {
        const auto all = arms::everyWeapon();
        const int ok = giveWeaponsGame(all);
        notify("Gave " + std::to_string(ok) + " of " + std::to_string(all.size()) + " weapons (weapon wheel)");
    }).explain("Every weapon of the weapon wheel, one after the other. Tools, sports things and single pieces are given on their own below, "
        "because with them picking unarmed kept switching weapons. Takes a few seconds; presses made meanwhile "
        "are ignored. The game's own weapon-cheat call."));
    for (int i = 0; i < arms::kShelfCount; ++i) {
        const auto shelf = static_cast<arms::Shelf>(i);
        const arms::Weapons here = arms::onShelf(shelf);
        items.push_back(headline(std::string(arms::titleOf(shelf)) + " (" + std::to_string(here.size()) + ")"));
        MenuRow all = buttonFor(std::string("Give all ") + arms::titleOf(shelf), [shelf] {
            const auto list = arms::handedOut(shelf);
            notify(std::string(arms::titleOf(shelf)) + ": gave " + std::to_string(giveWeaponsGame(list)) + " of " + std::to_string(list.size()));
        });
        if (arms::handedOut(shelf).size() < here.size())
            all = std::move(all).explain("Without second pieces of a thing and things made for one mission: those have their own rows below.");
        items.push_back(std::move(all));
        for (const arms::Weapon* const w : here)
            items.push_back(buttonFor(w->label, [w] {
                notify(giveWeaponsGame({w}) ? std::string("Gave ") + w->label : std::string("The game refused ") + w->label + " (log)");
            }).explain(w->handout == arms::Handout::single
                    ? "A second piece of a thing, or one made for a mission: only this row gives it, no set and no row for all of them."
                    : "VI_GIVE_ITEM_TO_PED_ASYNC with this weapon's WEAPONSPEC key, as the game's weapon cheats do."));
    }
    g_book.sheets[WEAPON_GIVE_P] = {"Give Weapon (game method)", std::move(items)};
}

// ---------------------------------------------------------------------------
// Second menu keys, for keyboards without a numpad. Each menu key can have a second key; defaults: the arrows,
// Enter and Backspace. Keys page: pick a row, press the new key (Delete clears it, Esc keeps the old one).
// VINCO_Keys.ini beside the menu: name=virtual key code.
// ---------------------------------------------------------------------------
using vhmenukeys::kMenuKeys;
void rebuildKeysPage();

std::string vkName(int vk) { return winhelp::vkName(vk); }
namespace vhkeys { std::string takenBy(int vk, bool always); }  // row_keys.inc
// The key a press is refused for, or "" when VK may be a second key.
std::string secondKeyRefusal(Act k, int vk) {
    if (vk == VK_F4 && k != actOpen && k != actMenu) return "F4 opens the menu";
    if (vk == VK_INSERT) return "Insert reloads the plugins";
    if (vk >= VK_F5 && vk <= VK_F10) return "F5-F10 are larp's keys";
    if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON) return "mouse buttons are the menu's mouse";
    if (vk != VK_F4 && keyOfPrimary(static_cast<DWORD>(vk)) != actNone) return "it is already a menu key";
    for (int i = 0; i < actCount; ++i)
        if (i != k && g_secondKey[i] == vk) return "it is already the second key of another menu key";
    if (const std::string row = vhkeys::takenBy(vk, k == actOpen || k == actMenu); !row.empty()) return "it is already the key of " + row;
    return "";
}

KeptFile g_secondKeysFile;
bool g_keysPageBehind = false;
bool writeSecondKeys() {  // false: the player was told
    vhmenukeys::keepOneOpen(g_secondKey[actOpen], g_secondKey[actMenu]);
    std::string text = "# VINCO second menu keys: name=virtual key code (0 = none)\n";
    for (const auto& m : kMenuKeys) text += std::string(m.name) + "=" + std::to_string(g_secondKey[m.does]) + "\n";
    if (g_secondKeysFile.write(menuFile(L"VINCO_Keys.ini"), text)) return true;
    notify("Keys: VINCO_Keys.ini could not be written");
    return false;
}

bool readSecondKeys() {  // false: another program holds the file; the usual keys work until it can be read
    static bool set = false;
    if (!std::exchange(set, true))
        for (const auto& m : kMenuKeys) g_secondKey[m.does] = m.usual;
    const bool read = g_secondKeysFile.read(menuFile(L"VINCO_Keys.ini"), [](std::string_view line) {
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) return;
        const int vk = std::atoi(std::string(line.substr(eq + 1)).c_str());
        for (const auto& m : kMenuKeys)
            if (line.substr(0, eq) == m.name && vk >= 0 && vk < 256) g_secondKey[m.does] = vk;
    });
    vhmenukeys::keepOneOpen(g_secondKey[actOpen], g_secondKey[actMenu]);
    return read;
}
bool mayChangeSecondKeys() {  // false: the player was told; a change now would take away the keys in the file
    if (readSecondKeys()) return true;
    notify("Keys: VINCO_Keys.ini is in use by another program, so nothing is changed");
    return false;
}

// Lists another program held when their page was built: read and shown as soon as it lets go.
void tickHeldFiles() {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 2000;
    if (g_carsPageBehind && readCars()) rebuildSavedCarsPage();
    if (g_peopleRowBehind && readSavedPeople()) savedPeopleRefreshRow();
    if (g_keysPageBehind && readSecondKeys()) rebuildKeysPage();
    tickUnlock();
}

void tickKeyCapture() {
    const int got = g_keyCaptureGot.exchange(-1);
    if (got < 0) return;
    const int k = g_keyCaptureFor;
    g_keyCaptureFor = -1;
    if (k < 0) return;
    if (got == VK_ESCAPE) return notify("Keys: unchanged"), rebuildKeysPage();
    if (!mayChangeSecondKeys()) return;
    if (got == VK_DELETE) {
        g_secondKey[k] = 0;
    } else {
        const std::string why = secondKeyRefusal(static_cast<Act>(k), got);
        if (!why.empty()) return notify("Keys: " + vkName(got) + " refused - " + why), rebuildKeysPage();
        g_secondKey[k] = got;
    }
    if (writeSecondKeys()) notify("Keys: second key is now " + vkName(g_secondKey[k]));
    rebuildKeysPage();
}

namespace vhkeys { void page(std::vector<MenuRow>& items); std::string refusal(int vk, int mods); }
void rebuildKeysPage() {
    std::vector<MenuRow> items;
    g_keysPageBehind = !readSecondKeys();
    vhkeys::page(items);
    items.push_back(headline("Second key of each menu key"));
    for (const auto& m : kMenuKeys) {
        const Act k = m.does;
        items.push_back(buttonFor(std::string(m.name) + ":  " + (*m.primary ? std::string(m.primary) + "  /  " : std::string()) + vkName(g_secondKey[k]), [k] {
            g_keyCaptureFor = k;
            g_keyCaptureGot = -1;
            notify("Press the new key (Delete: none, Esc: keep)");
        }).explain(k == actOpen
                ? "Select, then press the key that opens and closes the menu, F4 at first. One of the two keys always stays. The same keys are refused as for the others. Saved in VINCO_Keys.ini, works at once."
                : k == actMenu
                ? "Select, then press a key that opens and closes the menu too, also while it is closed; the first key keeps working. "
                  "Default B, for keyboards without F keys (Delete sets none, Reset puts B back). "
                  "Pick a key that neither the game nor your layer uses (on VODKA and Larp for example F1 or F2; VIctory "
                  "uses F1-F3). Insert, F5-F10 (VODKA, larp), mouse buttons and keys already in use are refused. Saved in "
                  "VINCO_Keys.ini, works at once."
                : "Select, then press the key that should do this too. F4, Insert, F5-F10 (VODKA, larp), mouse buttons and keys "
                  "already in use are refused. Saved in VINCO_Keys.ini."));
    }
    items.push_back(confirmed(buttonFor("Reset second keys", [] {
        if (!mayChangeSecondKeys()) return;
        for (const auto& m : kMenuKeys) g_secondKey[m.does] = m.usual;
        const bool saved = writeSecondKeys();
        rebuildKeysPage();
        if (saved) notify("Keys: B, arrows, Enter and Backspace again");
    }), "Put the second keys back to B (open / close), the arrows, Enter and Backspace?"));
    replacePageItems(KEYS_P, std::move(items));
}

// ---------------------------------------------------------------------------
// VINCO_Settings.ini read again when something else changed it, or when another program held it the last time. The menu's own writes are
// no change (settings_file.h says when it is time).
// ---------------------------------------------------------------------------
void tickSettingsWatch() {
    static ULONGLONG nextLook = 0, heldSince = 0;
    static bool told = false;
    const ULONGLONG now = GetTickCount64();
    if (now < nextLook) return;
    nextLook = now + 1000;
    if (!g_settingsFile.due(menuFile(L"VINCO_Settings.ini"), now)) return;
    const bool late = g_settingsFile.unread();
    if (!readSettingsFile()) {
        if (!heldSince) heldSince = now;
        if (now - heldSince >= 3000 && !std::exchange(told, true))  // a virus scanner is through by then
            notify("Settings: another program holds VINCO_Settings.ini. It is read as soon as it is free, and nothing is written over it until then");
        return;
    }
    heldSince = 0, told = false;
    if (!late) logLine("VINCO: VINCO_Settings.ini changed on disk - read again");
}

// ---------------------------------------------------------------------------
// About: versions, game build, layer, log path; Copy for bug report puts them on the clipboard.
// ---------------------------------------------------------------------------
std::string layerName() {
    std::string name = vhlayers::text();
    if (GetModuleHandleW(L"SDL3.dll")) name += ", SDL 3";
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
        std::string line = "VINCO: natives: " + std::to_string(rep.used) + " used by the menu, " + std::to_string(rep.bound) +
                           " in this game";
        for (size_t i = 0; i < rep.missing.size() && i < 12; ++i) line += (i ? ", " : "; missing: ") + rep.missing[i];
        if (rep.missing.size() > 12) line += " and " + std::to_string(rep.missing.size() - 12) + " more";
        logLine(line.c_str());
        logLine(("VINCO: layer: " + vhlayers::text() + ", " + std::to_string(vhlayers::saveRoots().size()) + " data folder(s) found").c_str());
        return rep;
    }();
    return r;
}
std::string textOf(uint32_t (*ask)(char*, uint32_t)) {  // the first call says how much room the text needs, with its closing 0
    std::string s(ask(nullptr, 0), '\0');
    if (s.empty()) return s;
    const uint32_t now = ask(s.data(), static_cast<uint32_t>(s.size()));
    if (now > s.size()) return {};  // it has grown in between: nothing was written
    s.resize(std::strlen(s.c_str()));
    return s;
}
// "Hooks: 13 of 14 on (off: SDL_GetGamepadAxis)"
std::string hookLine() {
    const std::string rep = textOf(getHookReport);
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
std::string lastCrash() { return textOf(getLastCrashReport); }
}  // namespace vhdiag
std::string g_crumb;  // what you did last
void vhCrumb(const std::string& what) { setBreadcrumb((g_crumb = what).c_str()); }

// Privacy: only the log's file name goes into the text (no Windows user folder), because users paste it publicly.
std::string aboutText() {
    const uint32_t hook = getHookVersion();
    char b[512];
    snprintf(b, sizeof(b),
             "VINCO %s, build %08lX\nVINCOHook %u.%u.%u\nGame build %u%s\nLayer: %s\nLog: %s",
             vhcompat::kVersion, vhbuild::number(), (hook >> 16) & 0xFF, (hook >> 8) & 0xFF, hook & 0xFF, getGameVersion(),
             vhcompat::known() ? " (Xbox Series 1.0.2.1, supported)" : " (not supported)", layerName().c_str(),
             ("<mods folder>\\VINCO\\logs\\" + runLogPath("VINCOHook").filename().u8string()).c_str());
    // 0.8.2: the compatibility layer, the native check, the hook register and the last crash in one place
    std::string s = b;
    s += "\n" + vhcompat::describe(getGameVersion());
    const auto& nat = vhdiag::nativeReport();
    s += "\nNatives: " + std::to_string(nat.bound) + " of the " + std::to_string(nat.used) + " the menu uses are in this game";
    for (size_t i = 0; i < nat.missing.size() && i < 6; ++i) s += (i ? ", " : " (missing: ") + nat.missing[i];
    if (!nat.missing.empty()) s += nat.missing.size() > 6 ? ", ...)" : ")";
    s += "\n" + vhdiag::hookLine();
    const std::string crash = vhdiag::lastCrash();
    // Its first line without the six letters in front. A report that was cut off while the game went down may be shorter: substr would throw.
    s += "\nLast crash report: " + (crash.empty() ? std::string("none") : crash.size() <= 6 ? crash : crash.substr(6, crash.find('\n', 6) - 6));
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
std::atomic<bool> g_asking{false};        // the worker thread is under way
// fetch keeps the handle of its request here from WinHttpOpenRequest on and closes it only when it is still there afterwards
// (g_request.exchange(nullptr)): the end of the menu takes it out and closes it, which ends a waiting call at once. Closing the
// session or the connection does not: the call then waits its full time (tried on this computer).
std::atomic<void*> g_request{nullptr};

// The one question to the internet, on the worker thread: the public list of releases. Nothing about the player goes with it, no cookies.
// "" and WHY when it did not work.
std::string fetch(std::string* why) {
    struct Handle {
        HINTERNET h = nullptr;
        ~Handle() { if (h) WinHttpCloseHandle(h); }
    };
    constexpr DWORD kWord = 5000, kAnswer = 10000;  // milliseconds: the name, the connection and sending, each; the answer
    constexpr size_t kMost = 1024 * 1024;
    const auto failed = [why] {
        const DWORD error = GetLastError();  // before anything else asks Windows, and before the handles close
        *why = "GitHub could not be reached (error " + std::to_string(error) + ")";
    };
    why->clear();
    Handle session{WinHttpOpen(L"VINCO-update-check", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.h) return *why = "no internet library", std::string();
    WinHttpSetTimeouts(session.h, kWord, kWord, kWord, kAnswer);
    // TLS 1.2 or 1.3, nothing older: an older Windows 10 still offers 1.0 and 1.1, which a network in between can push a connection down to.
    // A Windows that does not know 1.3 keeps 1.2; one that refuses both keeps what it had, and the certificate is checked all the same.
    for (DWORD tls : {0x00000800ul | 0x00002000ul, 0x00000800ul})  // WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | _TLS1_3, then 1.2 alone
        if (WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) break;
    Handle connection{WinHttpConnect(session.h, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!connection.h) return failed(), std::string();
    // The request lies in g_request from the start: the end of the menu takes it out and closes it. Whoever takes it out closes it.
    struct Shared {
        ~Shared() { if (void* const request = g_request.exchange(nullptr)) WinHttpCloseHandle(request); }
    } shared;
    const HINTERNET request = WinHttpOpenRequest(connection.h, L"GET", L"/repos/BattleOnTheRock/VINCO/releases?per_page=20", nullptr, WINHTTP_NO_REFERER,
                                                 WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request) return failed(), std::string();
    g_request = request;
    // No cookies, and no signing in: without the second one Windows answers a proxy or a server that asks for it with the name and the
    // password hash of the Windows account, by itself. A network that is not the player's own (a hotel, a hostile WPAD) can ask. And a
    // redirection never leaves https. A request that cannot be limited like this is not sent, as with the test reports.
    DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION, redirect = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    if (!WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off)) || !WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)))
        return failed(), std::string();
    if (!WinHttpSendRequest(request, L"Accept: application/vnd.github+json", static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, nullptr))
        return failed(), std::string();
    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX))
        return failed(), std::string();
    if (status != 200) return *why = "GitHub answered " + std::to_string(status), std::string();
    std::string body;
    for (;;) {
        char piece[8192];
        DWORD got = 0;
        if (!WinHttpReadData(request, piece, sizeof(piece), &got)) return failed(), std::string();
        if (!got) return body;
        body.append(piece, (std::min)(static_cast<size_t>(got), kMost - body.size()));
        if (body.size() >= kMost) return body;  // twenty releases are far less; what is there is enough for the first ones
    }
}
// The worker holds the menu's module until it is out of it: when the menu goes while GitHub has not answered yet, its code
// stays until the limits of the request have ended it.
DWORD WINAPI askThread(LPVOID beta) {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&askThread), &self);
    {
        std::string why, tag;
        try {
            const std::string body = fetch(&why);
            if (why.empty()) tag = newer(parseReleases(body), vhcompat::kVersion, beta != nullptr);
        } catch (const std::exception& e) {
            why = e.what();
        }
        std::lock_guard<std::mutex> lock(g_lock);
        g_found = !tag.empty();
        if (!why.empty()) g_answer = "Update check: " + why;
        else if (tag.empty()) g_answer = std::string("VINCO ") + vhcompat::kVersion + " is up to date" + (beta ? " (beta channel on)" : "");
        else g_answer = "VINCO " + tag + " is out (you have " + vhcompat::kVersion + "): github.com/BattleOnTheRock/VINCO/releases";
        g_last = g_answer;
    }
    g_state = 2;
    g_asking = false;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
// The menu goes. A closed request ends a call that waits for GitHub at once. True: no thread of ours is left here.
bool shutdown() {
    if (void* const request = g_request.exchange(nullptr)) WinHttpCloseHandle(request);
    for (int i = 0; i < 100 && g_asking; ++i) Sleep(10);
    return !g_asking;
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
    g_asking = true;
    if (const HANDLE t = CreateThread(nullptr, 0, askThread, beta ? &g_beta : nullptr, 0, nullptr)) CloseHandle(t);
    else g_asking = false, g_state = 0, logLine("VINCO: update check: Windows gave no thread");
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
        logLine(("VINCO: " + text).c_str());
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

// The clipboard wants an owner: the window in front when it is one of this process, else its first one that shows.
HWND clipboardOwner() {
    const HWND front = GetForegroundWindow();
    DWORD process = 0;
    if (front && GetWindowThreadProcessId(front, &process) && process == GetCurrentProcessId()) return front;
    HWND own = nullptr;
    EnumWindows([](HWND w, LPARAM out) -> BOOL {
        DWORD of = 0;
        GetWindowThreadProcessId(w, &of);
        if (of != GetCurrentProcessId() || !IsWindowVisible(w)) return TRUE;
        *reinterpret_cast<HWND*>(out) = w;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&own));
    return own;
}
bool copyToClipboard(const std::string& utf8) { return winhelp::copyToClipboard(clipboardOwner(), utf8); }
void buildDiagPage();  // below tickLua: it reads the Lua mods

void buildAboutPage() {
    std::vector<MenuRow> items;
    items.push_back(headline("About this build"));
    items.push_back(buttonFor("Bugs and wishes: github.com/BattleOnTheRock/VINCO/issues", [] {}).explain(
        "Something does not work, or something is missing? "
        "Please report bugs and wishes in the VINCO repository."));
    std::string text = aboutText();
    size_t start = 0;
    for (size_t nl; start < text.size(); start = nl + 1) {
        nl = text.find('\n', start);
        if (nl == std::string::npos) nl = text.size();
        const std::string line = text.substr(start, nl - start);
        items.push_back(buttonFor(line, [] {}).explain(line));
    }
    items.push_back(buttonFor("Copy for bug report", [] {
        notify(copyToClipboard(aboutText()) ? "Copied - paste it into an issue at github.com/BattleOnTheRock/VINCO"
                                            : "The clipboard refused it");
    }).explain("Puts the lines above on the clipboard as plain text. Report bugs at "
        "github.com/BattleOnTheRock/VINCO/issues. Please "
        "read the text once before you send it."));
    items.push_back(buttonFor("Show the last crash report", [] {
        const std::string crash = vhdiag::lastCrash();
        if (crash.empty()) return notify("No crash report: the game has not crashed in an earlier run");
        notify(copyToClipboard(crash) ? "Crash report copied - paste it into a bug report with the logs"
                                      : "The clipboard refused it");
    }).explain("If the game crashed in an earlier run, there is a crash report in VINCO/logs: the "
        "error, where it happened, the native that ran and the menu row you used last. This copies it for a bug report."));
    items.push_back(buttonFor("Refresh", [] { buildAboutPage(); }).explain("Reads the values again."));
    g_book.sheets[ABOUT_P] = {"About", std::move(items)};
}


// ---------------------------------------------------------------------------
// Lua mods (menu/luahost.h, docs/lua-api.md): each mods\scripts\<mod>\main.lua runs in its own Lua 5.4
// state with a sandbox (no io, os.execute, package, require, debug; files only in its own folder; 50 million
// instructions per call, 64 MB). A mod that fails is turned off alone, with file and line in the log.
// ---------------------------------------------------------------------------
std::string g_luaOpenFolder;  // vh.open_page asked for a page (tickLua opens it)
size_t g_luaOpenPage = 0;
bool g_luaOpenWardrobe = false;  // vh.open_wardrobe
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

// Map markers for Lua mods (vh.marker_*): made and taken away by marker_calls.inc, with a style that draws; SET_BLIP_COORDS moves one.
// BLIP_ADD_FOR_ENTITY draws nothing, so a marker on an entity is one at a position that tickLuaMarkers moves. Script thread only.
struct LuaMarker {
    int id;
    Entity on;              // valid: follows this entity
    uint32_t modifier = 0;  // the colour modifier on it (taken off before another goes on)
    Vector3 at{};           // where it was put, and its icon: for our own minimap (minimap_marks.inc)
    uint32_t icon = 0;
    bool own = false;       // the player marked it: it waits at the edge of our own minimap
};
std::vector<LuaMarker> g_luaMarkers;
constexpr uint64_t kSetBlipCoords = 0x1DC2B631B0098B0Aull, kBlipLabel = 0xDDBB343E2839E45Eull;

uint64_t folderBytes(const std::filesystem::path& dir, size_t* files);
namespace vhsaves {  // save_pages.inc
bool may(const char* what, std::string* why);
bool payLater(int64_t amount, bool account, uint32_t ticket, std::string* why);
void bookedNow(uint32_t ticket, int64_t came);
int64_t gameMinute();
bool nativeMay(uint64_t id, const uint64_t* cells, int count);
bool rowMay(const MenuRow& row, std::string* why);
std::string stateForMods();
}
#include "forward/L-F.inc"

void tickLuaMarkers() {
    for (const auto& m : g_luaMarkers) {
        Vector3 at;
        if (m.on.valid() && luaEntityAt(m.on, &at)) luaMarkerTo(m.id, at);  // a gone entity: the marker stays put
    }
}

// What Lua mods are done with (vh.release, 2026-12-21): people and cars they spawned. Deleted when nobody looks: beyond
// 70 m and off the screen, beyond 250 m in any case, after four minutes as soon as it is off the screen and 15 m away.
// Who waits and who goes is release_wait.h: nothing is dropped from the list, and not more than six are removed in one frame.
vhrelease::Waiting<Entity> g_luaReleased;
void tickLuaReleased() {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (g_luaReleased.empty() || now < next) return;
    next = now + 1000;
    const Ped p = me();
    if (!p.valid()) return;
    const Vector3 mine = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const Vehicle car = myVehicle();
    const bool more = g_luaReleased.pass(
        [&](const vhrelease::Waiting<Entity>::One& one) {
            if (ENTITY::DOES_ENTITY_EXIST(one.e) == FALSE || (car.valid() && car == one.e)) return vhrelease::Look::forget;  // gone, or the player's car now
            if (one.now) return vhrelease::Look::remove;  // more than 256 waited
            const float d = distanceBetween(mine, ENTITY::GET_ENTITY_COORDS(one.e, FALSE));
            return vhrelease::goes(d, ENTITY::IS_ENTITY_ON_SCREEN(one.e) != FALSE, now - one.since) ? vhrelease::Look::remove : vhrelease::Look::stays;
        },
        [](const Entity& e) { removeEntity(e); });
    if (more) next = now;  // the rest with the next frame
}

// Real doors (2026-12-22): the list is menu/doors_core.h. Only ids that were read from it get to the
// door natives, one at a time: the game's own scripts were seen to fail when hashes were tried in bulk.
std::map<uint64_t, uint32_t> g_doorsRead;  // id -> its flags when it was read last
std::set<uint64_t> g_doorsChanged;         // locked or unlocked by a mod: one we locked looks like one that never opens
bool doorsAround(Vector3 at, float radius, std::vector<vhdoors::Door>* out) {
    if (!vhgs::ready()) return false;
    const auto rd = [](uint64_t address, auto& v) { return address >= 0x10000 && vhgs::rd(address, v); };
    const bool ok = vhdoors::around(vhgs::at(0), rd, at.x, at.y, at.z, radius, out);
    static int told = -1;  // the first answer, and the first doors: proof in the log that the list is the right one
    const int now = !ok ? 0 : out->empty() ? 1 : 2;
    if (now != told && (told < 0 || now == 2)) {
        char b[220];
        if (now == 2) snprintf(b, sizeof(b), "VINCO: doors: %zu within %.0f m, the nearest %016llX at %.1f %.1f %.1f, %.1f m away, flags %08X", out->size(), radius,
                               static_cast<unsigned long long>((*out)[0].id), (*out)[0].x, (*out)[0].y, (*out)[0].z, (*out)[0].away, (*out)[0].flags);
        else snprintf(b, sizeof(b), "VINCO: doors: %s", now ? "the list is there, none is near" : "the list is not where it should be, real doors stay as they are");
        logLine(b);
    }
    told = std::max(told, now);
    if (g_doorsRead.size() > 2000) g_doorsRead.clear();
    for (vhdoors::Door& d : *out) g_doorsRead[d.id] = d.flags, d.ours = g_doorsChanged.count(d.id) != 0;
    return ok;
}
// any: a door the game never opens by itself, or one without a lock, is asked all the same (vh.door_lock, 2026-12-25).
bool doorLockOf(uint64_t id, bool locked, std::string* why, bool any = false) {
    const auto f = g_doorsRead.find(id);
    vhdoors::Door d;
    d.ours = g_doorsChanged.count(id) != 0;
    if (f != g_doorsRead.end()) d.flags = f->second;
    if (!vhgs::ready() || (f == g_doorsRead.end() && !d.ours) || (!any && !d.lockable())) return *why = f == g_doorsRead.end() ? "no door from the list" : "this door has no lock", false;
    vh::invoke<void>(0x395269F19E3F424Eull, id, TRUE, 1, locked ? 1 : 0, 0);  // ask for its flags: 1 = locked
    g_doorsChanged.insert(id);
    char b[96];
    snprintf(b, sizeof(b), "VINCO: doors: %016llX %s", static_cast<unsigned long long>(id), locked ? "locked" : "unlocked");
    logLine(b);
    return *why = "asked", true;
}
// Places (2026-12-25): the list is menu/places_core.h. The story can shut a place although its doors have no lock; that is one bit, and the
// game has a function of its own for it. Only ids that were read from the list get to it. The list is read whole once a minute at most.
vhplaces::Book g_places;
std::set<uint32_t> g_placesRead;
bool placesAround(Vector3 at, float radius, std::vector<vhplaces::Place>* out) {
    if (!vhgs::ready()) return false;
    const auto rd = [](uint64_t address, auto& v) { return address >= 0x10000 && vhgs::rd(address, v); };
    static ULONGLONG learnt = 0;
    static int told = 0;
    const ULONGLONG now = GetTickCount64();
    if (learnt == 0 || now - learnt > (g_places.stale() ? 2000u : 60000u)) {
        learnt = now;
        const bool ok = g_places.learn(vhgs::at(0), rd);
        if (told < 3 || !ok) {
            char b[160];
            if (ok) snprintf(b, sizeof(b), "VINCO: places: %zu in the list, read in %llu ms", g_places.size(), static_cast<unsigned long long>(GetTickCount64() - now));
            else snprintf(b, sizeof(b), "VINCO: places: the list is not where it should be, places stay as they are");
            if (told < 6) logLine(b);
            ++told;
        }
    }
    if (!g_places.ready()) return false;
    g_places.around(vhgs::at(0), rd, at.x, at.y, at.z, radius, out);
    for (const vhplaces::Place& p : *out) g_placesRead.insert(p.id);
    return true;
}
bool placeOpenOf(uint32_t id, bool open, std::string* why) {
    if (!vhgs::ready() || g_placesRead.count(id) == 0) return *why = "no place from the list", false;
    vh::invoke<void>(0x4FE6BB85FEA33ED6ull, id, open ? 0 : 1);  // its own switch for the bit "shut"
    char b[96];
    snprintf(b, sizeof(b), "VINCO: places: %08X %s", id, open ? "opened" : "shut");
    logLine(b);
    return *why = "asked", true;
}
std::string g_luaDraws;                                 // the mod, or the part of a bundle, that draws right now
std::vector<std::pair<std::string, int>> g_luaDrawAs;  // vh.draw_as: part, kind, for this frame
namespace vhmap { bool windowSize(float& w, float& h); bool drawable(); bool placesSet(const std::string& key, std::vector<vhmapplaces::Place> list); }  // map_names.inc, map_places.inc
#include "mod_uniform.h"
struct VincoLuaGame : lh::Game {
    bool release(Entity e) override {
        if (!e.valid()) return false;
        g_luaReleased.add(e, GetTickCount64());
        return true;
    }
    void tidy() override { g_luaReleased.hurry(); }
    bool takeBack(Entity e) override {  // vh.take_back: it waits no more, if it is still there
        return g_luaReleased.take([&e](const Entity& one) { return one == e; }) && ENTITY::DOES_ENTITY_EXIST(e) != FALSE;
    }
    // vh.adopt and giving back (2026-12-26; in testing: not seen in the game). Taking over is the call the menu makes for what it spawns
    // (rememberSpawn) and for a bodyguard from the street, giving back the one a bodyguard is let go with (people.guards.cpp). The log
    // line says what the game answered about it before and after: that is what a run in the game has to show.
    std::string adopt(Entity e) override {
        if (!e.valid() || ENTITY::DOES_ENTITY_EXIST(e) == FALSE) return "gone";
        if (e == me()) return "you";
        const bool person = ENTITY::IS_ENTITY_A_PED(e) != FALSE;
        if (person && (e == otherCharacter() || PED::IS_PED_A_PLAYER(e))) return "story";
        if (ENTITY::IS_ENTITY_A_MISSION_ENTITY(e)) return "mission";  // a script of the game holds it, or the menu itself
        if (person && vhgs::storyPerson(e)) return "story";
        if (!person && ENTITY::IS_ENTITY_A_VEHICLE(e))
            for (int seat = -1, seats = std::clamp(VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(e), 0, 32); seat < seats; ++seat) {
                const Ped inside = VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, seat);
                if (inside.valid() && !(inside == me()) && (inside == otherCharacter() || (vhgs::storyPerson(inside) && !::modOwns(inside) && !isGuard(inside)))) return "story";  // a script holds a mod's people and your guards, too
            }
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
        const bool held = ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) != FALSE;
        logLine((std::string("VINCO: adopt: ") + (person ? "somebody" : "something") + " taken over for a mod: held by a script 0 before, " + (held ? "1" : "0") + " after").c_str());
        return held ? "" : "refused";
    }
    bool giveBack(Entity e, bool forgotten) override {
        if (!e.valid() || ENTITY::DOES_ENTITY_EXIST(e) == FALSE) return false;
        const bool person = ENTITY::IS_ENTITY_A_PED(e) != FALSE;
        if (forgotten && person && alivePed(e)) {  // the mod did not let them go itself: back to their own life, as the talk menu does it
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, FALSE);
            PED::SET_PED_KEEP_TASK(e, FALSE);
            if (!PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE)) TASK::CLEAR_PED_TASKS(e, FALSE, FALSE), TASK::TASK_WANDER_STANDARD(e, 10.f, 10);
        }
        Entity ref = e;
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
        const bool held = ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_A_MISSION_ENTITY(e);
        logLine((std::string("VINCO: adopt: ") + (person ? "somebody" : "something") + " given back to the game" + (forgotten ? " for a mod that ended" : "") +
                 ": held by a script " + (held ? "1" : "0") + " after").c_str());
        return true;
    }
#include "forward/L-F.game.inc"
    void notify(const std::string& t) override { ::notify(t); }
    void notifyFrom(const std::string& folder, const std::string& t) override {  // vh.notify of a mod: it can be read again on the phone, as vh.note
        if (t.empty()) return;
        vhnote::Note n;
        n.text = t;
        vhphoneui::remember(vhphoneui::clockText(), n);
        ::notifyFrom(folder, t);
    }
    void enters(const std::string& folder) override { setBreadcrumb(("Lua mod " + folder).c_str()); }  // only during the search for the mod that crashes the game
    bool note(const vhnote::Note& n) override {
        const std::string line = (n.title.empty() ? "" : n.title + ": ") + n.text + (n.amount.empty() ? "" : "  " + n.amount);
        logLine(("VINCO: " + line).c_str());
        rememberActivity(line);
        vhphoneui::remember(vhphoneui::clockText(), n);
        vhpanels::push(n);  // whether it stands on the screen or is only kept is decided there (notes_rules.h); the list above has it either way
        return true;
    }
    bool phoneTold(const std::string& folder, const vhnote::Note& n) override {  // the one place where that goes to the phone
        if (!vhphoneui::told(folder, n)) return false;
        const std::string line = (n.title.empty() ? "" : n.title + ": ") + n.text + (n.amount.empty() ? "" : "  " + n.amount);
        logLine(("VINCO: on the phone: " + line).c_str());
        vhphoneui::remember(vhphoneui::clockText(), n);
        rememberActivity(line);
        return true;
    }
    void taskLine(const vhnote::TaskLine& t) override { vhpanels::g_notes.task(t); }
    void taskEnd(const std::string& key) override { vhpanels::g_notes.taskEnd(key); }
    int ask(vhnote::Ask a, Entity ped) override {
        a.unasked = vhpanels::g_byPlayer <= 0;  // not the answer to a key, a row or a click: it must not be answered by accident (notes_rules.h)
        if (const int there = vhphoneui::askedNow(a, ped)) return there;
        return vhphoneui::g_phone.isOpen() ? 0 : vhpanels::ask(std::move(a), ped);
    }
    int askNow(vhnote::Ask a, Entity ped) override {
        a.unasked = vhpanels::g_byPlayer <= 0;
        return vhpanels::ask(std::move(a), ped);
    }
    int phoneCall(vhnote::Ask a, int icon) override { return vhphoneui::g_phone.ring(std::move(a), icon, true); }
    int prompt(vhnote::Prompt p, const Vector3* at, Entity on, float radius) override { return vhpanels::prompt(std::move(p), at, on, radius); }
    void panelClose(int id) override { if (!vhphoneui::closed(id)) vhpanels::close(id); }
    bool phoneApp(vhphone::App a) override { return vhphoneui::g_phone.add(std::move(a)); }
    void phoneRemove(const std::string& key) override { vhphoneui::g_phone.remove(key); }
    void phoneBadge(const std::string& key, int n) override { vhphoneui::g_phone.badge(key, n); }
    bool phoneOpen(const std::string& key, const std::string& path) override { return vhphoneui::g_phone.isOpen() && vhphoneui::g_phone.want(key, path); }
    bool gameScreens(std::vector<std::string>* names) override { return vhscreens::partsNow(names); }
    bool screenAdd(vhscreen::Def d) override { return vhscreens::g_screens.add(std::move(d)); }
    void screenRemove(const std::string& key) override { vhscreens::g_screens.remove(key); }
    bool screenOpen(const std::string& key, const std::string& path, bool alone, std::string* why) override { return vhscreens::open(key, path, alone, why); }
    void screenClose(const std::string& key) override { vhscreens::g_screens.close(key); }
    void screenEnd(const std::string& key) override { vhscreens::g_screens.drop(key); }
    void screenRefresh(const std::string& key) override { vhscreens::g_screens.refresh(key); }
    std::string panelKey(int which) override {
        const int vk = which == 0 ? vhpanels::keyOf(vhpanels::kYesKeys, vhpanels::g_yes) : which == 1 ? vhpanels::keyOf(vhpanels::kNoKeys, vhpanels::g_no)
                                                                                                       : vhpanels::keyOf(vhpanels::kUseKeys, vhpanels::g_use);
        return std::string(1, static_cast<char>(vk));
    }
    void playerActs(bool begin) override { vhpanels::g_byPlayer += begin ? 1 : -1; }
    bool paused() override { return g_luaStillAt != 0; }
    int hudHint(const std::string& title, const std::string& body, float seconds) override { return vhtips::hint(title, body, seconds); }
    int hudNotice(int kind, const std::string& text, float seconds) override { return vhtips::notice(kind, text, seconds); }
    void hudClear(int id) override { vhtips::clear(id); }
    void offeredActions(std::vector<OfferedAction>& out) override {
        std::vector<vinco::gamehints::Offer> list;
        vhgs::offeredActions(list);
        for (auto& o : list) out.push_back({o.kind, std::move(o.text), o.able});
    }
    std::string pickupWhose() override { return vhgs::pickupWhose(); }
    bool gameHints(std::vector<std::string>& out, std::vector<std::string>& grey) override {
        std::vector<vinco::gamehints::Hint> list;
        if (!vhgs::everyHint(list)) return false;
        for (auto& h : list) (h.able ? out : grey).push_back(std::move(h.text));
        return true;
    }
    bool holdPictures(const std::vector<HeldPicture>& list, int ms, uint32_t* frames, uint32_t* missed) override {
        if (!vinco::has(&VincoHook::holdPictures)) return false;
        std::vector<VincoHeld> held;
        for (const HeldPicture& p : list) held.push_back({p.store, p.picture, p.x, p.y, p.width, p.height, 0.f, p.rgba, p.order});
        VincoHeldCount count = {};
        const bool good = vinco::hook->holdPictures(held.data(), static_cast<int>(held.size()), ms, &count) != 0;
        *frames = count.frames, *missed = count.missed;
        return good;
    }
    bool holdLights(const std::vector<HeldLight>& list, int ms, uint32_t* frames, uint32_t* missed) override {
        if (!vinco::has(&VincoHook::holdLights)) return false;
        std::vector<VincoLight> held;
        for (const HeldLight& l : list) held.push_back({l.x, l.y, l.z, l.r, l.g, l.b, l.range, l.intensity});
        VincoHeldCount count = {};
        const bool good = vinco::hook->holdLights(held.data(), static_cast<int>(held.size()), ms, &count) != 0;
        *frames = count.frames, *missed = count.missed;
        return good;
    }
    bool holdCamera(const CameraWish& w, int ms, CameraNow* now, std::string* why) override {
        namespace view = vinco::viewing;
        view::Lend lend;
        lend.whose = w.whose, lend.from = {w.at, w.pitch, w.yaw, w.lens}, lend.middle = w.middle;
        lend.reach = w.reach, lend.speed = w.speed, lend.move = w.move, lend.turn = w.turn, lend.jump = w.jump;
        view::Lent lent;
        const vinco::Answer a = view::lendCamera(lend, GetTickCount64(), static_cast<uint32_t>(ms), &lent);
        if (!a.ok()) return *why = a.text, false;
        *now = {lent.eye.at, lent.eye.pitch, lent.eye.yaw, lent.eye.lens, lent.turnedPitch, lent.turnedYaw, lent.shown};
        return true;
    }
    bool playCamera(const std::string& whose, const RideWish* w, int ms, RideNow* now, std::string* why) override {
        namespace view = vinco::viewing;
        view::Playing is;
        const uint64_t tick = GetTickCount64();
        const auto time = static_cast<uint32_t>(ms);
        const vinco::Answer a = w ? view::playCamera({whose, w->ride, w->from, w->wait, w->bars, w->shows}, tick, time, &is) : view::playOn(whose, tick, time, &is);
        if (!a.ok()) return *why = a.text, false;
        return *now = {is.eye.at, is.eye.pitch, is.eye.yaw, is.eye.lens, is.at, is.total, is.shown, is.done}, true;
    }
    void cameraBack(const std::string& whose) override {
        if (!g_gameOutOfReach) vinco::viewing::lentCameraBack(whose);  // else leaving.inc leaves word of it for the next menu
    }
    bool ray(Vector3 from, Vector3 to, Entity ignore, int what, RayHit* out) override {
        const vinco::viewing::Hit h = vinco::viewing::ray(from, to, ignore, what);
        if (!h.any) return false;
        return *out = {h.at, h.normal, h.thing, h.distance}, true;
    }
    bool modelSize(uint64_t key, Vector3* low, Vector3* high) override {
        alignas(16) float lo[4] = {}, hi[4] = {};
        vh::invoke<void>(0x2FAB58182347222Aull, key, lo, hi);  // GET_MODEL_DIMENSIONS with the whole key, as set_down.inc reads it
        for (int i = 0; i < 3; ++i) if (!std::isfinite(lo[i]) || !std::isfinite(hi[i]) || hi[i] - lo[i] <= 0.f || hi[i] - lo[i] > 200.f) return false;
        return *low = vec(lo[0], lo[1], lo[2]), *high = vec(hi[0], hi[1], hi[2]), true;
    }
    bool waterAt(Vector3 at, float* height) override {  // from 10 m over it, so that a bank does not hide its own ground; nothing hit: deep, or not loaded
        const vinco::viewing::Hit ground = vinco::viewing::ray(vec(at.x, at.y, at.z + 10.f), vec(at.x, at.y, at.z - 60.f), Entity{}, 1);
        return vinco::moving::waterAbove(at.x, at.y, ground.any ? ground.at.z : at.z - 60.f, height);
    }
    bool mapPlaces(const std::string& key, const std::vector<MapPlace>& list) override {
        static_assert(kPlacesMost == vhmapplaces::kMost);
        std::vector<vhmapplaces::Place> places;
        places.reserve(list.size());
        for (const MapPlace& p : list) places.push_back({p.name, p.group, p.note, p.x, p.y, p.icon, p.colour, p.inside});
        return vhmap::placesSet(key, std::move(places)) && (list.empty() || vhmap::drawable());
    }
    bool guide(const std::string& folder, const std::string& title, const std::vector<std::string>& steps) override { return vhlua::guide(folder, title, steps); }
    bool wears(Entity ped, std::vector<uint32_t>* pieces) override {
        const auto all = ped.valid() && ENTITY::DOES_ENTITY_EXIST(ped) ? vinco::dresser::worn(ped) : std::nullopt;
        if (!all) return false;
        for (const auto& p : vinco::dresser::clothesOf(*all)) pieces->push_back(p.goods);
        return true;
    }
    // What the clothes are: by the wardrobe's list, else by the place the game gives them and their name in the goods list. How
    // warm: a share for each piece, a T-shirt with trousers about 0.35, a jacket over it about 0.7. The table is made at the first
    // question, and again when the game's list of clothes was read anew.
    bool outfit(Entity ped, Outfit* out) override {
        const auto all = ped.valid() && ENTITY::DOES_ENTITY_EXIST(ped) ? vinco::dresser::worn(ped) : std::nullopt;
        if (!all) return false;
        struct Kind { float warm = 0.f; bool jacket = false, mask = false; };
        static const auto kind = [](const std::string& cat, const std::string& name) {
            struct Warm { const char* cat; float warm; };
            static const Warm warm[] = {{"Coats", 0.40f}, {"Jackets", 0.35f}, {"Outfits", 0.35f}, {"Sweaters", 0.27f}, {"Hoodies", 0.25f}, {"Unitards & suits", 0.25f}, {"Pants", 0.20f},
                {"Shirts", 0.13f}, {"Dresses", 0.12f}, {"Vests", 0.12f}, {"Body armor", 0.10f}, {"T-shirts & tops", 0.09f}, {"Shoes", 0.07f}, {"Shorts", 0.06f}, {"Corsets", 0.05f}, {"Gloves", 0.05f},
                {"Hats & caps", 0.05f}, {"Helmets", 0.05f}, {"Masks & bandanas", 0.05f}, {"Skirts", 0.05f}, {"Tank tops", 0.04f}, {"Crop tops", 0.03f}, {"Socks", 0.03f}};
            Kind k;
            for (const Warm& w : warm) if (cat == w.cat) k.warm = w.warm;
            k.jacket = cat == "Jackets" || cat == "Coats";
            k.mask = cat.rfind("Masks", 0) == 0;
            const std::string n = textcore::lower(name);
            for (const char* thick : {"puffer", "parka", "fleece", "wool", "winter", "coat", "turtleneck", "beanie"}) if (n.find(thick) != std::string::npos) { k.warm += 0.12f; break; }
            return k;
        };
        if (!g_clothesLoaded) loadClothing();
        static std::unordered_map<uint32_t, Kind> kinds;
        static unsigned kindsMade = ~0u;
        if (kindsMade != g_clothesMade) kindsMade = g_clothesMade, kinds = [] {
            std::unordered_map<uint32_t, Kind> m;
            for (const ClothingItem& c : g_clothes) m.emplace(c.hash, kind(c.category, c.base));
            return m;
        }();
        for (const auto& p : vinco::dresser::clothesOf(*all)) {
            ++out->pieces;
            const auto listed = kinds.find(p.goods);
            const std::string name = listed == kinds.end() ? vinco::goods::wordsFor(p.goods) : std::string();
            const Kind k = listed == kinds.end() ? kind(vinco::dresser::title(p.category), name) : listed->second;
            out->known += listed != kinds.end() || !name.empty();
            out->warm += listed != kinds.end() || k.warm > 0.f ? k.warm : p.cover & vinco::dresser::kUpper ? 0.10f : p.cover & vinco::dresser::kLegs ? 0.15f : p.cover & vinco::dresser::kFeet ? 0.06f : 0.03f;
            out->jacket |= k.jacket, out->mask |= k.mask;
        }
        out->warm = std::clamp(out->warm, 0.f, 1.f);
        out->uniform = vinco::dresser::jobOf(ped, *all);
        if (out->uniform.empty() && ped != me() && policePed(ped)) out->uniform = "police";  // an officer in clothes the menu has not seen yet
        return true;
    }
    // The uniform a mod has put on you: only that one goes again by wearOwn. What you chose yourself in the menu is yours.
    uint64_t uniformByMod = 0;
    vhuniform::OfMod uniformOf;  // and which mod it was: when that one is off, the uniform comes off (tickModUniform)
    void uniformFor(const std::string& mod) override { uniformOf.by(mod); }
    bool wearUniform(const std::string& job, std::string* why) override {
        namespace d = vinco::dresser;
        const Ped p = me();
        const auto no = [&](const char* text) { return *why = text, false; };
        if (!p.valid() || !d::readable()) return no("your clothes cannot be read now");
        if (d::busy()) return no("busy: something goes on or comes off right now");
        if (d::uniformOn()) return no("a uniform is on already");
        const bool woman = !PED::IS_PED_MALE(p);
        const d::Uniform* found = nullptr;
        for (const d::Uniform& u : d::uniforms())
            if (!found && u.woman == woman && job == d::jobForMods(u.job)) found = &u;
        if (!found) return no(d::uniforms().empty() ? "busy: the list of uniforms is not read yet" : "there is no such uniform for your body");
        const uint64_t key = found->key;
        const vinco::Answer a = d::wearClothes(key, 0, found->name, true);
        if (a.ok()) uniformByMod = key;
        return *why = a.text, a.ok();
    }
    bool wearOwn(std::string* why) override {
        namespace d = vinco::dresser;
        if (!uniformByMod) return *why = "no uniform of a mod is on", false;
        if (d::busy()) return *why = "busy: something goes on or comes off right now", false;
        const auto on = d::uniformOn();
        const bool ours = on && on->key == uniformByMod;      // after a load the game has dressed you itself; and you may have chosen another one
        uniformByMod = 0;
        if (!ours) return *why = "it is off already", false;
        const vinco::Answer a = d::ownLook();
        if (!a.ok()) uniformByMod = on->key;
        return *why = a.text, a.ok();
    }
    int64_t cash() override {  // with what is still waiting for its turn, so that nobody spends it twice
        return vinco::ledger::cashWithWaiting();
    }
    int64_t bank() override { return vinco::ledger::accountAndSavings(); }
    std::string saveState() override { return vhsaves::stateForMods(); }
    static bool told(const vinco::Answer& a, std::string* why) {  // taken by the game, or it waits for its turn
        if (why) *why = a.text;
        return a.ok() || a.outcome == vinco::Outcome::waiting;
    }
    uint32_t ticketNow = 0;
    bool ticket(uint32_t number) override { return ticketNow = number, true; }
    int who() override { return host::bodyWho(); }
    int64_t minute() override { return vhsaves::gameMinute(); }
    bool booked(const vinco::Answer& a, bool out, std::string* why) const {  // what waits is told by ledger::setSettled
        if (a.outcome == vinco::Outcome::done) vhsaves::bookedNow(ticketNow, out ? -a.amount : a.amount);
        return told(a, why);
    }
    bool bankMove(int64_t amount, std::string* why) override {
        if (!vhsaves::may(vhsave::wordsFor(L"bank"), why)) return amount > 0 && vhsaves::payLater(amount, true, ticketNow, why);
        return booked(vinco::ledger::accountForMod(amount, ticketNow), amount < 0, why);
    }
    bool itemMove(uint32_t item, int count, std::string* why) override {
        if (!vhsaves::may(vhsave::wordsFor(L"items"), why)) return false;
        return told(vinco::ledger::moveGoods(item, count), why);
    }
    bool storyPerson(Entity e) override { return vhgs::storyPerson(e); }
    bool gameWants(Entity e) override { return vhgs::gamesNow(e); }
    bool byMod(Entity e) override { return ::modOwns(e) || isGuard(e); }
    int mission() override { return g_modsWait ? 1 : vhports::wfix::missionNow(); }
    bool openPage(const std::string& folder, size_t page) override { return g_luaOpenFolder = folder, g_luaOpenPage = page, true; }
    bool openWardrobe() override { return g_luaOpenWardrobe = true; }
    bool cashAdd(int64_t amount, std::string* why) override {
        if (!vhsaves::may(vhsave::wordsFor(L"wallet"), why)) return vhsaves::payLater(amount, false, ticketNow, why);
        return booked(vinco::ledger::walletForMod(amount, vinco::ledger::kModCashIn, ticketNow), false, why);
    }
    bool cashTake(int64_t amount, std::string* why) override {
        if (!vhsaves::may(vhsave::wordsFor(L"wallet"), why)) return false;
        return booked(vinco::ledger::walletForMod(-amount, vinco::ledger::kModCashIn, ticketNow), true, why);
    }
    void dim(float alpha, uint32_t ms, const std::string& caption) override;
    bool imperialUnits() override { return vhgs::g_unit == 1; }  // vh.units()
    std::string scene(std::string* way) override {
        vhgs::g_sceneHeard = true;
        if (way) *way = vhgs::g_scene.wayWord();
        return vhgs::g_scene.word();
    }
    bool drawer(const char* part, const char* as) override {
        g_luaDraws = part;
        const int kind = as ? vhscene::kindSaid(as) : 0;
        if (as && kind >= 0) g_luaDrawAs.emplace_back(g_luaDraws, kind);
        return kind >= 0;
    }
    bool speedometerCruise() override { return vhgs::g_cruiseKeys || vhgs::g_cruise.on; }  // its keys are on, or its row switched it on: never two that hold one car
    // 2026-12-20 (route arrows): the route, the screen position and shapes for this frame (drawn by drawLuaShapes).
    bool gpsRoute(float ahead, float step, std::vector<lh::RoutePoint>* out) override { return vhgs::routeAhead(ahead, step, out); }
    bool worldToScreen(Vector3 p, float* sx, float* sy) override {
        const auto on = vhgs::screenPlace(p);
        if (on) *sx = on.x, *sy = on.y;
        return on.seen;
    }
    bool drawOver(const Vector3* at) override;
    void drawArrow(float x, float y, float size, float angle, float opacity) override;
    void drawArrow3d(const lh::Arrow3d& a) override;
    void drawMark(float x, float y, float size, float angle, uint32_t rgba) override;
    bool drawIcon(const std::string& name, float x, float y, float size, uint32_t rgba, uint32_t plate) override;
    void drawRect(float x, float y, float w, float h, uint32_t rgba) override;
    void drawText(const std::string& text, float x, float y, float size, uint32_t rgba, int align) override;
    void drawPoly(const float* xy, int count, uint32_t rgba) override;  // for mods made for other loaders (menu/lua/foreign_scripts.cpp)
    bool windowSize(float* w, float* h) override { return vhmap::windowSize(*w, *h); }
    // 2026-12-20 (sandbox guns, threat arrows): the aim target, the people nearby (the People scan, at most every
    // 250 ms: a mod asking each frame gets the last answer) and a throw on Shockwave's path.
    // vh.aimed_entity: what is aimed at now, else what was aimed at last, when that was in the past WITHIN ms and it is still
    // there. Cars, things and the dead count.
    bool aimTarget(uint32_t within, Entity* out) override {
        Entity e = aimedAt();
        if (!e.valid() && within)
            e = g_aims.last(vinco::AimMemory::What::anything, GetTickCount64(), std::min(within, 60000u), [](const Entity& it) { return it != me() && ENTITY::DOES_ENTITY_EXIST(it); }).who;
        if (!e.valid()) return false;
        *out = e;
        return true;
    }
    // 2026-12-22: one scan for everybody. The parts of Better Life ask with ten different radii, and each new radius was a
    // scan of its own (150 to 300 natives). Now the scan reaches as far as anybody asked in the last seconds and every
    // answer is cut out of it by distance.
    bool nearbyPeople(float radius, int max, std::vector<Entity>* out) override {
        const ULONGLONG now = GetTickCount64();
        if (g_luaPeople.due(now, radius)) {
            std::vector<float> metres;
            const std::vector<Ped> people = peopleNearby(g_luaPeople.start(now, radius), 48, 3, &metres);
            for (size_t i = 0; i < people.size(); ++i) g_luaPeople.list.push_back({metres[i], people[i]});
        }
        g_luaPeople.cut(radius, max, out);
        return true;
    }
    // vh.nearby_vehicles (2026-12-20): the game's nearby-vehicle list of the player and of the three nearest people
    // (the same guarded scan as People), nearest first, cached 250 ms.
    bool doorsNear(Vector3 at, float radius, std::vector<vhdoors::Door>* out) override { return doorsAround(at, radius, out); }
    bool doorLock(uint64_t id, bool locked, bool any, std::string* why) override { return doorLockOf(id, locked, why, any); }
    bool placesNear(Vector3 at, float radius, std::vector<vhplaces::Place>* out) override { return placesAround(at, radius, out); }
    bool placeOpen(uint32_t id, bool open, std::string* why) override { return placeOpenOf(id, open, why); }
    bool hazards(Entity car, bool on, const std::string& mod, std::string* why) override { return vhx::hazards(Vehicle(car), on, mod, why); }
    bool horn(Entity car, int way, const std::string& mod, std::string* why) override { return vhx::horn(Vehicle(car), way, mod, why); }
    bool carMine(Entity car, const std::string& mod, const std::string& id, std::string* why) override { return vhcarpics::modCar(car, mod, id, why); }
    std::string carPicture(const std::string& mod, const std::string& id) override { return vhcarpics::modPicture(mod, id); }
    std::string facePicture(const std::string& who, FaceDo what, std::string* why) override {
        const int which = vinco::idpic::whoOf(who);
        if (which < 0) return "none";
        if (what == FaceDo::take) vhface::take(which, why);
        if (what == FaceDo::remove) vhface::remove(which);
        return vhface::state(which, why);
    }
    bool nearbyVehicles(float radius, int max, std::vector<Entity>* out) override {
        const ULONGLONG now = GetTickCount64();
        if (g_luaCars.due(now, radius)) {
            const float reach = g_luaCars.start(now, radius);
            const Ped self = me();
            if (!self.valid()) return false;
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(self, FALSE);
            std::vector<Entity> raw;
            nearbyListOf(self, raw, false);
            if (reach > 30.f) {
                std::vector<Entity> people;
                nearbyPeople(std::min(reach, 60.f), 3, &people);  // the shared scan of the people
                for (const Entity& p : people) nearbyListOf(p, raw, false);
            }
            std::vector<std::pair<float, Entity>>& found = g_luaCars.list;
            for (const Entity& e : raw) {
                if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) continue;
                bool dup = false;
                for (const auto& f : found) dup = dup || f.second == e;
                if (dup) continue;
                const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at);
                if (d <= reach) found.push_back({d, e});
            }
            std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        }
        g_luaCars.cut(radius, max, out);
        return true;
    }
    lh::SharedScan g_luaCars, g_luaPeople;
    std::string notThrown(Entity e) override { return ::notThrown(e); }
    bool throwEntity(Entity e, Vector3 v) override {
        return ::throwEntity(e, v);  // true only when it really flies: a mod that holds something goes by it
    }
    bool widgetLook(const std::string& name, int* size, int* opacity, int* design) override { return vhgs::widgetLook(name, size, opacity, design); }
    int shown(const std::string& value, int tell, Place* at) override {
        int by = -1;
        const int is = vhgs::valueShown(value, tell, &by);
        if (by >= 0) vhgs::widgetBox(by, at->x, at->y, at->w, at->h);
        return is;
    }
    bool runRow(const std::string& tab, const std::string& row, int mode, int value, int* state, std::string* why) override {
        // Until the clock of the settings has begun it takes what stands for what the file says. A mod that gives a row back in that time
        // (the game was ended while it had borrowed it) must reach the file too, or the row stands wrong again at the start after this one.
        const bool early = mode != 2 && !g_restorePending && !g_keepClock.begun();
        const uint64_t before = early ? settingsNumber() : 0;
        const bool done = vhlua::useRow(tab, rdRowToday(row), mode, value, state, why);  // menu/lua/menu_rows.inc; a mod may still use a name the row had before
        if (early && settingsNumber() != before) g_keepClock.owe();
        return done;
    }
} g_luaGame;
void gravityCars(std::vector<Entity>* out) { g_luaGame.nearbyVehicles(80.f, 32, out); }  // Change gravity (menu.cpp)
namespace vhgs { void nearbyPeopleShared(float radius, int max, std::vector<Entity>* out) { g_luaGame.nearbyPeople(radius, max, out); } }  // wanted_widget.inc

// Shapes of the Lua mods for one frame: the list is emptied before every vh.on_frame round and drawn by the HUD pass,
// never over the menu, the pause menu or a shop. At most 400 shapes a frame.
struct LuaShape { int kind; float x, y, w, h, angle, opacity; uint32_t rgba; int align; std::string text; int over = -1; };  // over: the place of the world it hangs over (world_signs.inc)
std::vector<LuaShape> g_luaShapes;
struct { std::string part; int at = -1; } g_luaOver;  // vh.draw_over: which part, and which of vhhung::g_hung
// What is shown when (hud_scene.h) counts for a mod's drawing too, without the mod doing anything: by the part that draws, by what it
// draws, or by what it said itself with vh.draw_as (g_luaDrawAs, for this frame).
float luaStrength(vhscene::Drawn what, float w, float h) {
    int kind = -1;
    for (const auto& as : g_luaDrawAs) if (as.first == g_luaDraws) kind = as.second;
    if (kind < 0) kind = vhscene::kindDrawn(g_luaDraws, what, w, h);
    vhgs::g_scene.says(kind, true);
    return vhgs::g_scene.strength(kind);
}
uint32_t luaFaint(uint32_t rgba, float by) { return by >= 1.f ? rgba : (rgba & 0xFFFFFF00u) | static_cast<uint32_t>(std::lround(static_cast<float>(rgba & 0xFF) * by)); }
void luaShape(LuaShape s) {
    using vhscene::Drawn;
    static constexpr Drawn kWhat[] = {Drawn::arrow, Drawn::rect, Drawn::text, Drawn::mark, Drawn::icon, Drawn::rect};
    const float by = g_luaShapes.size() < 400 ? luaStrength(kWhat[s.kind], s.w, s.h) : 0.f;
    if (by <= 0.f) return;
    s.opacity *= by, s.rgba = luaFaint(s.rgba, by);
    if (s.kind == 4) s.align = static_cast<int>(luaFaint(static_cast<uint32_t>(s.align), by));  // a symbol's plate
    if (g_luaOver.at >= 0 && g_luaOver.part == g_luaDraws && s.kind >= 1 && s.kind <= 4) s.over = g_luaOver.at;
    g_luaShapes.push_back(std::move(s));
}
std::vector<lh::Arrow3d> g_luaArrows;  // 3D arrows of this frame (at most 40), drawn by drawLuaArrows

// ---- 3D route arrows (2026-12-20) ------------------------------------------------------------------------------
// Solid bodies lying on the road: a top face, side walls lit from the sky and a soft glow under them, all filled
// polygons in perspective.
// Projection: the camera once a frame (GET_FINAL_RENDERED_CAM_COORD / ROT / FOV) and our own maths for every corner,
// kept true by one GET_SCREEN_COORD_FROM_WORLD_COORD a frame: its answer corrects the two scale factors (they hold
// the screen's aspect and whether the game's FOV is vertical), so the drawing matches the game's own projection.
namespace vharrow3d {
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
    if (g_useGame) {
        const auto on = z > 0.5f ? vhgs::screenPlace(w) : vinco::ScreenPlace{};
        if (on) *sx = on.x, *sy = on.y;
        return on.seen;
    }
    if (z < 0.5f) return false;
    *sx = 0.5f + g_rx * x / (z * c.t);
    *sy = 0.5f - g_ry * y / (z * c.t);
    return true;
}
// One point a frame through the game's own projection: corrects g_rx / g_ry (slowly, and only from points well off
// the centre, where the factor can be read).
void calibrate(const Cam& c, const Vector3& w) {
    float x, y, z;
    toCam(c, w, &x, &y, &z);
    const auto game = vhgs::screenPlace(w);
    const float gx = game.x, gy = game.y;
    if (!game) {  // the game: not on screen
        if (z > 2.f && std::fabs(x / (z * c.t)) < 0.8f && std::fabs(y / (z * c.t)) < 0.8f) ++g_bad;  // ours: well on it
        if (g_bad > 30 && !g_useGame) { g_useGame = true; logLine("VINCO: route arrows: our projection disagrees with the game's - using the game's"); }
        return;
    }
    if (z < 2.f) { ++g_bad; return; }
    const float nx = x / (z * c.t), ny = y / (z * c.t);
    const float err = std::fabs(0.5f + g_rx * nx - gx) + std::fabs(0.5f - g_ry * ny - gy);
    if (err > 0.08f) ++g_bad;
    else if (g_bad > 0) --g_bad;
    if (g_bad > 30 && !g_useGame) { g_useGame = true; logLine("VINCO: route arrows: our projection disagrees with the game's - using the game's"); }
    g_bad = std::min(g_bad, 60);
    if (g_useGame && g_bad == 0) { g_useGame = false; logLine("VINCO: route arrows: our projection matches the game's again"); }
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
        snprintf(b, sizeof(b), "VINCO: route arrows: projection check - game %.3f, %.3f / ours %.3f, %.3f (scale %.3f, %.3f)", gx, gy,
                 0.5f + g_rx * nx, 0.5f - g_ry * ny, g_rx, g_ry);
        logLine(b);
    }
}
uint32_t rgba(float r, float g, float b, float a) { return shapecore::pack(r, g, b, a); }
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
    const float h = ENTITY::GET_ENTITY_HEADING(v);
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
void drawOne(const Cam& c, const lh::Arrow3d& a, float pulse, const Occluder& car) {
    const int n = a.style == 1 ? 7 : 6;
    const float (*shape)[2] = a.style == 1 ? kArrow : kChevron;
    const float s = std::clamp(a.size, 0.2f, 4.f), op = std::clamp(a.opacity, 0.f, 1.f);
    const float h = a.heading * 0.0174533f, pitch = std::clamp(a.pitch, -30.f, 30.f) * 0.0174533f;
    // flat: flush on the road (no tilt, 3 cm up); hover: raised and tilted towards the camera. The body's height is
    // the mod's choice (height 1 = 7 cm flat, 16 cm floating, per size 1; 2026-12-20: up to 4x for a taller body)
    const float tilt = (a.hover ? 32.f : 0.f) * 0.0174533f, lift = a.hover ? 0.55f : 0.015f;
    const float thick = (a.hover ? 0.16f : 0.07f) * s * std::clamp(a.height, 0.f, 4.f);  // 0 = painted on the road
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
    const float boost = a.turn ? (0.25f + 0.15f * pulse) * a.glow : 0.f;
    float buf[16];
    auto fill = [&](float (*pts)[2], int count, uint32_t col) {
        for (int i = 0; i < count; ++i) buf[i * 2] = pts[i][0], buf[i * 2 + 1] = pts[i][1];
        vinco::draw::polygon(buf, count, col);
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
// The mark at the goal: a ring on the road, and a pin over it that you see from afar.
void drawGoal(const Cam& c, const lh::Arrow3d& a) {
    const float s = std::clamp(a.size, 0.2f, 4.f), op = std::clamp(a.opacity, 0.f, 1.f);
    static const float kBase[5][3] = {{0.30f, 0.95f, 0.78f}, {0.35f, 0.70f, 1.00f}, {1.00f, 0.74f, 0.25f}, {1.00f, 0.45f, 0.78f}, {0.92f, 0.95f, 0.98f}};
    const float* base = kBase[std::clamp(a.color, 0, 4)];
    constexpr int kParts = 24;
    float in[kParts][2], out[kParts][2];
    bool seen = true;
    for (int i = 0; i < kParts && seen; ++i) {
        const float w = 6.2831853f * static_cast<float>(i) / kParts, x = std::cos(w) * s, y = std::sin(w) * s;
        seen = project(c, Vector3{a.x + x * 1.55f, a.y + y * 1.55f, a.z + 0.05f}, &in[i][0], &in[i][1]) && project(c, Vector3{a.x + x * 2.0f, a.y + y * 2.0f, a.z + 0.05f}, &out[i][0], &out[i][1]);
    }
    for (int i = 0; i < kParts && seen; ++i) {
        const int j = (i + 1) % kParts;
        const float q[8] = {in[i][0], in[i][1], out[i][0], out[i][1], out[j][0], out[j][1], in[j][0], in[j][1]};
        vinco::draw::polygon(q, 4, rgba(base[0], base[1], base[2], 0.85f * op));
    }
    float x0, y0, x1, y1;
    if (!project(c, Vector3{a.x, a.y, a.z + 1.0f * s}, &x0, &y0) || !project(c, Vector3{a.x, a.y, a.z + 3.4f * s}, &x1, &y1)) return;
    const float tall = std::clamp(y0 - y1, 0.022f, 0.16f), r = tall * 0.34f, cy = y0 - tall + r;  // never too small to see
    for (const float grow : {1.16f, 1.f}) {
        float pin[2 * 16];
        for (int i = 0; i < 15; ++i) {
            const float w = 1.03f + (6.2831853f - 2.06f) * static_cast<float>(i) / 14.f;  // round, with straight sides down to the tip
            pin[i * 2] = x0 + std::sin(w) * r * grow * 9.f / 16.f, pin[i * 2 + 1] = cy + std::cos(w) * r * grow;
        }
        pin[30] = x0, pin[31] = y0 + (grow - 1.f) * r;
        vinco::draw::polygon(pin, 16, grow > 1.f ? rgba(0.02f, 0.06f, 0.05f, 0.75f * op) : rgba(base[0], base[1], base[2], 0.95f * op));
    }
    float eye[2 * 12];
    for (int i = 0; i < 12; ++i) eye[i * 2] = x0 + std::sin(0.5236f * static_cast<float>(i)) * r * 0.4f * 9.f / 16.f, eye[i * 2 + 1] = cy + std::cos(0.5236f * static_cast<float>(i)) * r * 0.4f;
    vinco::draw::polygon(eye, 12, rgba(0.02f, 0.06f, 0.05f, 0.9f * op));
}
void drawAll() {
    if (g_luaArrows.empty() || g_open || vhgs::screen() || !vhgs::playing()) return;
    Cam raw;
    const Cam c = camNow(g_luaArrows.front().lead, &raw);
    if (!c.ok) return;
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
    for (const auto& b : bodies) b.a.style == 2 ? drawGoal(c, b.a) : drawOne(c, b.a, pulse, car);
}
}  // namespace vharrow3d
void LuaGameImpl_drawArrow(float x, float y, float size, float angle, float opacity) {
    if (std::isfinite(x) && std::isfinite(y) && size > 0.f && size < 0.5f) luaShape({0, x, y, size, size, angle, std::clamp(opacity, 0.f, 1.f), 0, 0, {}});
}
void VincoLuaGame::drawArrow(float x, float y, float size, float angle, float opacity) { LuaGameImpl_drawArrow(x, y, size, angle, opacity); }
void VincoLuaGame::drawArrow3d(const lh::Arrow3d& a) {
    if (g_luaArrows.size() >= 40 || !std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z) || !std::isfinite(a.heading)) return;
    const float by = luaStrength(vhscene::Drawn::arrow3d, 0.f, 0.f);
    if (by <= 0.f) return;
    g_luaArrows.push_back(a), g_luaArrows.back().opacity *= by;
}
void VincoLuaGame::drawMark(float x, float y, float size, float angle, uint32_t rgba) {
    if (std::isfinite(x) && std::isfinite(y) && std::isfinite(angle) && size > 0.f && size < 0.5f) luaShape({3, x, y, size, size, angle, 1.f, rgba, 0, {}});
}
// A slim dart pointing up at angle 0, turned clockwise; a thin dark edge keeps it readable on a bright sky.
void luaMark(const LuaShape& s) {
    static const float kDart[4][2] = {{0.f, -0.5f}, {0.30f, 0.42f}, {0.f, 0.20f}, {-0.30f, 0.42f}};
    const float a = s.angle * 0.01745329f, ca = std::cos(a), sa = std::sin(a);
    for (const float grow : {1.28f, 1.f}) {
        float p[8];
        for (int i = 0; i < 4; ++i) {
            const float u = kDart[i][0] * grow * s.w, v = kDart[i][1] * grow * s.w;
            p[i * 2] = s.x + (u * ca - v * sa) * 9.f / 16.f, p[i * 2 + 1] = s.y + u * sa + v * ca;
        }
        vinco::draw::polygon(p, 4, grow > 1.f ? (s.rgba & 0xFF) / 2 : s.rgba);
    }
}
// kind 4: a symbol of menu/place_icons.h; h holds nothing, align the plate's colour.
bool VincoLuaGame::drawIcon(const std::string& name, float x, float y, float size, uint32_t rgba, uint32_t plate) {
    if (vhplace::find(name) < 0 || !std::isfinite(x) || !std::isfinite(y) || !(size > 0.f) || size > 0.5f) return false;
    luaShape({4, x, y, size, 0.f, 0.f, 1.f, rgba, static_cast<int>(plate), name});
    return true;
}
void VincoLuaGame::drawRect(float x, float y, float w, float h, uint32_t rgba) {
    if (std::isfinite(x) && std::isfinite(y) && w > 0.f && h > 0.f) luaShape({1, x, y, w, h, 0.f, 1.f, rgba, 0, {}});
}
void VincoLuaGame::drawText(const std::string& text, float x, float y, float size, uint32_t rgba, int align) {
    if (std::isfinite(x) && std::isfinite(y) && size > 0.f && size < 0.2f && !text.empty())
        luaShape({2, x, y, 0.f, size, 0.f, 1.f, rgba, std::clamp(align, 0, 2), text.substr(0, 120)});
}
// kind 5: a filled shape; its corners stand as bytes in the text, w and h are its size.
void VincoLuaGame::drawPoly(const float* xy, int count, uint32_t rgba) {
    if (count < 3 || count > 32 || !std::all_of(xy, xy + count * 2, [](float n) { return std::isfinite(n) && n > -4.f && n < 5.f; })) return;
    float low[2] = {xy[0], xy[1]}, high[2] = {xy[0], xy[1]};
    for (int i = 0; i < count * 2; ++i) low[i % 2] = std::min(low[i % 2], xy[i]), high[i % 2] = std::max(high[i % 2], xy[i]);
    luaShape({5, low[0], low[1], high[0] - low[0], high[1] - low[1], 0.f, 1.f, rgba, count, std::string(reinterpret_cast<const char*>(xy), static_cast<size_t>(count) * 8)});
}
#include "world_signs.inc"
bool VincoLuaGame::drawOver(const Vector3* at) {
    g_luaOver = {};
    if (!at) return true;
    const auto on = vhgs::screenPlace(*at);
    if (!on || !on.seen || vhhung::g_hung.size() >= 200) return false;
    vhhung::g_hung.push_back({*at, on.x, on.y, g_luaDraws});
    g_luaOver.part = g_luaDraws, g_luaOver.at = static_cast<int>(vhhung::g_hung.size()) - 1;
    return true;
}
void drawLuaShapes() {
    VH_PERF_CALL("lua.arrows3d", vharrow3d::drawAll());
    const bool show = !g_open && !vhgs::screen() && vhgs::playing(), hung = vhhung::hand(show);
    if (g_luaShapes.empty() || !show) return;
    const int tex = vhgs::speedoTexture();
    for (const LuaShape& s : g_luaShapes) {
        if (hung && s.over >= 0) continue;  // the thread of the signs has them
        if (s.kind == 0 && tex >= 0) {  // the navigation's heading arrows: 72 steps of 5 degrees, clockwise from up
            int i = static_cast<int>(std::lround(s.angle / 5.f)) % vhspeedo::kHeads;
            if (i < 0) i += vhspeedo::kHeads;
            const float h = s.w, w = h * 9.f / 16.f;  // square on a 16:9 screen
            vinco::draw::image(tex, {s.x - w / 2, s.y - h / 2, w, h},
                               {vhspeedo::kHeadAt[i][0], vhspeedo::kHeadAt[i][1], vhspeedo::kHead, vhspeedo::kHead}, s.opacity);
        } else if (s.kind == 3) {
            luaMark(s);
        } else if (s.kind == 4) {
            vhplace::draw(vhpanels::canvas(), s.text, s.x, s.y, s.w, s.rgba, static_cast<uint32_t>(s.align));
        } else if (s.kind == 5) {
            float xy[64];
            std::memcpy(xy, s.text.data(), s.text.size());
            vinco::draw::polygon(xy, s.align, s.rgba);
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
        logLine("VINCO: lua: a dark screen was left on for 30 s - lifted");
        liftLuaDim();
    }
    const float a = luaDimNow();
    if (a <= 0.f && g_luaDim.to <= 0.f && now - g_luaDim.start >= g_luaDim.ms) return void(g_luaDim.start = 0);
    if (!CAM::IS_SCREEN_FADED_OUT() && vhgs::sceneRuns()) return;  // 2026-12-22: a mod's dark screen never covers a scene of the game
    const uint32_t alpha = static_cast<uint32_t>(std::clamp(a, 0.f, 1.f) * 255.f);
    if (alpha) vinco::draw::fill({0.f, 0.f, 1.f, 1.f}, alpha);  // 0x000000AA
    if (!g_luaDim.caption.empty() && a > 0.5f && !g_cleanMode) vhtheme::text(g_luaDim.caption.c_str(), 0.5f, 0.47f, 0.032f, 0xF2F2F7FFu, 1);
}
lh::Host g_lua(g_luaGame);
size_t modNumber(const std::string& folder) { return vinco::modNumberIn(g_lua.mods(), folder); }  // SIZE_MAX: not loaded
bool modOwns(const Entity& e) {  // a mod brought it (vh.spawn_*) or took it over from the street (vh.adopt)
    for (const auto& m : g_lua.mods()) {
        for (const Entity& s : m->spawned) if (s == e) return true;
        for (const Entity& s : m->adopted) if (s == e) return true;
    }
    return false;
}
namespace vhgs { void sceneEvent(const std::string& json) { g_lua.event("scene", json); } }  // hud_scene.inc
namespace vhgs { void talkEvent(const std::string& json) { g_lua.event("talked", json); } }  // talk_menu.inc
namespace vhgs { bool talkToMods(const Ped& p) { return g_lua.talkTo(p); } }                       // vh.on_talk
size_t g_luaMod = 0, g_luaPage = 0;
bool g_luaLoaded = false, g_luaReload = false;
// Script manager (0.8.5, ROADMAP.md P1 Lua): the mod it shows, and live reload (off by default: a mod author's switch).
int g_smPick = 0;
bool g_luaLive = false;
uint64_t g_luaLiveAt = 0;
std::mutex g_luaKeyLock;
std::vector<DWORD> g_luaKeys;  // key presses while the menu is closed, for the mods' hotkeys (onKey -> tick)

void luaQueueKey(DWORD vk) {
    std::lock_guard<std::mutex> lock(g_luaKeyLock);
    if (g_luaKeys.size() < 16) g_luaKeys.push_back(vk);
}
void luaForgetKeys() {  // presses that no mod has heard of yet
    std::lock_guard<std::mutex> lock(g_luaKeyLock);
    g_luaKeys.clear();
}

// Which Lua mods are switched on (MODS > Built-in, MODS > Lua scripts): mods\VINCO_LuaMods.ini, "folder=on" or "folder=off". A mod not
// listed runs, unless its manifest says "default = off" (the built-in mods that come with VINCO).
std::map<std::string, bool> g_luaSwitch;  // the rows' values (stable addresses)

bool g_luaChoicesUnread = false;  // the file is there but could not be read: it is not written over in this session
#include "forward/L-F.choices.inc"

void writeLuaChoices() {
    if (g_luaChoicesUnread) return;
    std::string text = "# VINCO Lua mods: folder=on or folder=off (MODS > Built-in and MODS > Lua scripts switch them)\n";
    for (const auto& [folder, on] : g_lua.choices()) text += folder + "=" + (on ? "on" : "off") + "\n";
    if (!filecore::writeSoon(menuFile(L"VINCO_LuaMods.ini"), text)) notWritten("VINCO_LuaMods.ini");
}

#include "lua/mod_start.inc"

void rebuildLuaModsPage();
std::vector<std::shared_ptr<void>> g_luaHeld;  // the values the shown mod page's rows point at
std::string g_luaOffAsk;  // the page's own OFF button: the mod goes on the next tick, not inside its row's action
struct LuaRowRef {  // one row of one mod; GEN: of this load of the mods
    uint32_t gen = 0;
    size_t mod = 0, page = 0, item = 0;
    bool operator==(const LuaRowRef& o) const { return gen == o.gen && mod == o.mod && page == o.page && item == o.item; }
};
LuaRowRef g_luaKeyRow;  // the row that waits for its key
#include "forward/L-F.keys.inc"
namespace vhguide {
bool readFile(const std::wstring& dir, const std::string& name, std::string* title, std::vector<std::string>* lines);
std::string plainStep(const std::string& line, const lh::Mod& m);
bool playMod(const lh::Mod& m);
}
LuaOpenMod luaOpenMod() {
    if (g_luaMod >= g_lua.mods().size()) return {};
    const lh::Mod& m = *g_lua.mods()[g_luaMod];
    return {true, m.offByDefault, m.on, m.name, m.version};
}
#include "lua_page.inc"
// ---- In-game guides for Lua mods (2026-12-19) ----
// A mod's guide.txt (beside its main.lua): one step per line, shown one after the other in the game's own hint box
// (menu/hud.inc), each long enough to read. "title: ..." sets the box's title, "#" starts a comment. Played the first
// time a mod is switched on (remembered in VINCO_Guides.ini), from GUIDE on MODS > Built-in at any time, and by the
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
constexpr int kGuideNextKey = VK_DECIMAL;
}  // namespace vhguide
#include "guide_card.inc"
bool modHasGuide(const lh::Mod& m) {  // with an error code: the plain exists() throws when the folder cannot be asked
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::path(m.dir) / L"guide.txt", ec);
}
namespace vhguide {
// NUM . confirms the step on screen (2026-12-20): the next one comes at once, after the last the hint goes. Only while
// a guide shows and the menu is closed (in the menu NUM . is its secondary action); a press counts once, held or not.
bool g_keyWasDown = false;
void tick() {
    cardTick();
    const ULONGLONG now = GetTickCount64();
    static ULONGLONG look = 0;  // VINCO_Guides.ini was held at the start: again every five seconds
    if (!g_seenRead && now >= look) look = now + 5000, readSeen();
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
#include "forward/L-F.guides.inc"
const std::vector<std::string> kLuaGuide = {
    "Lua mods are small add-ons in mods\\scripts, each in its own folder. VINCO brings some of its own; they stay off until you switch them on.",
    "All Lua mods are still in testing: what they do is not confirmed in game yet. Tell us what works and what does not.",
    "Open the menu (F4), go to MODS > Library. Each mod has a switch there that works at once.",
    "The first time a mod is switched on, its guide plays here; NUM . shows the next step at once. GUIDE on its card replays it.",
    "OPEN on a running mod's card shows its panel: its state, actions, settings, keys and how it works.",
    "Many mods have keys of their own. Each panel lists them under Keys: press the button there to choose another one.",
    "Mods that bring people or cars (Partner, Pet, Courier, Police duty, Taxi) need SETTINGS > Labs > experimental spawning ON.",
    "Money a mod pays goes into your wallet as the game's own cash; prices come out of it. Saving keeps both.",
    "Your own mod: a folder with main.lua and manifest.ini; a guide.txt beside it becomes its guide. lua-api.md has the rest.",
};
std::vector<std::string> modsWithGuide() {
    std::vector<std::string> names;
    for (auto& m : g_lua.mods())
        if (modHasGuide(*m)) names.push_back(m->name);
    if (names.empty()) names.push_back("(no mod has a guide)");
    return names;
}
}  // namespace vhguide
#include "lua/mod_switch.inc"

// Better Life first, then our own mods, mods of others last; inside each by folder name.
std::vector<size_t> luaModOrder() {
    auto& mods = g_lua.mods();
    std::vector<size_t> order(mods.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    const auto rank = [&](size_t i) { return mods[i]->folder == "better-life" ? 0 : mods[i]->author.rfind("VINC", 0) == 0 ? 1 : 2; };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return rank(a) < rank(b); });
    return order;
}
bool luaModRow(const MenuRow& item) {
    if (item.oneOf.at && (item.oneOf.at == &g_smPick || item.oneOf.at == &vhguide::g_pick)) return true;
    if (item.onOff.at)
        for (const auto& [folder, on] : g_luaSwitch) if (item.onOff.at == &on) return true;
    return false;
}
void rebuildLuaModsPage() {
    std::vector<MenuRow> items;
    auto& mods = g_lua.mods();
    items.push_back(headline("Mods in mods\\scripts (" + std::to_string(mods.size()) + ")"));
    if (mods.empty())
        items.push_back(buttonFor("No Lua mods found", [] {}).explain(
            "Each mod goes in its own folder: mods\\scripts\\<name>\\main.lua. The release brings "
            "VINCO's own mods there, off until you switch them on. The Lua API is in "
            "lua-api.md. Then "
            "Reload Lua mods."));
    for (const size_t i : luaModOrder()) {
        const lh::Mod& m = *mods[i];
        const std::string state = m.on ? "running" : m.switchedOff ? "switched off" : m.waits ? m.error : "off: " + m.error;
        items.push_back(buttonFor(m.name + (m.version.empty() ? "" : " " + m.version) + "  (" + shorten(state, 60) + ", in testing)", [i] {
            auto& mm = g_lua.mods();
            if (i >= mm.size() || !mm[i]->on)
                return notify(i < mm.size() && mm[i]->switchedOff ? "This mod is switched off - switch it on below"
                                                                  : "This mod is off - the log says why");
            if (mm[i]->pages.empty()) return notify("This mod has no menu page");
            g_luaMod = i, g_luaPage = 0;
            rebuildLuaPage();
            selectMenuPage(LUA_P);
        }).explain("IN TESTING: Lua mods use the menu's interfaces, which are not confirmed in game yet. " +
                (m.author.empty() ? "" : "By " + m.author + ". ") + (m.on ? "Opens the mod's first page." : "Off: " + m.error)));
    }
    if (!mods.empty()) items.push_back(headline("Switch mods on or off"));
    for (const size_t i : luaModOrder()) {
        const lh::Mod& m = *mods[i];
        bool& on = g_luaSwitch[m.folder];
        on = !m.switchedOff;
        const std::string folder = m.folder;
        items.push_back(onOff(m.name, &on, [i, folder](bool want) {
            if (i >= g_lua.mods().size() || g_lua.mods()[i]->folder != folder) return rebuildLuaModsPage();
            switchLuaMod(i, want);
        }).explain(std::string("IN TESTING (not confirmed in game yet). ") + (m.offByDefault ? "Comes with VINCO, off until you switch it on. " : "") +
                "Switches this mod on or off at once, no restart; the choice is kept in VINCO_LuaMods.ini. Its map "
                "markers go when it is switched off; what it saved in its folder stays."));
    }
    // Script manager (0.8.5): one mod at a time - state, version, permissions, its log and errors, reload alone.
    if (!mods.empty()) {
        items.push_back(headline("Script manager"));
        std::vector<std::string> names;
        for (auto& m : mods) names.push_back(m->name);
        g_smPick = std::clamp(g_smPick, 0, static_cast<int>(mods.size()) - 1);
        const lh::Mod& s = *mods[static_cast<size_t>(g_smPick)];
        std::string perms;
        const std::vector<std::string>& groups = s.outside ? s.wants : s.perms;
        if (!s.permsDeclared && !s.outside) perms = "everything (no permissions line in manifest.ini)";
        for (const auto& p : groups) perms += (perms.empty() ? "" : ", ") + p;
        if (perms.empty()) perms = "none beyond the menu, timers, markers, the HUD and vh.store";
        char mem[32];
        snprintf(mem, sizeof(mem), "%.0f KB", s.mem / 1024.0);
        const std::string state = s.on ? "running" : s.switchedOff ? "switched off" : s.waits ? "it waits" : "stopped by an error";
        items.push_back(oneOf("Mod", &g_smPick, names, [](int) { rebuildLuaModsPage(); }).explain(
            s.name + (s.version.empty() ? "" : " " + s.version) + (s.author.empty() ? "" : ". By " + s.author) + ". Folder: scripts\\" +
                s.folder + ". State: " + state + ". Memory: " + mem + ". Needs " +
                (s.minVersion.empty() ? "VINCO" : s.minVersion) + ". Permissions: " + perms + "." +
                (s.error.empty() ? "" : s.waits ? " It waits: MODS > Library says for what." : " Last error: " + shorten(s.error.substr(0, s.error.find('\n')), 160))));
        const std::string folder = s.folder;
        auto pickIndex = [folder]() -> long { return static_cast<long>(static_cast<std::ptrdiff_t>(modNumber(folder))); };  // -1: gone
        items.push_back(buttonFor("Reload this mod", [pickIndex] {
            const long i = pickIndex();
            if (i < 0) return notify("Script manager: the mod is gone - Reload Lua mods");
            auto& mm = g_lua.mods();
            if (mm[static_cast<size_t>(i)]->switchedOff) return notify("This mod is switched off - switch it on above");
            reloadLuaMod(static_cast<size_t>(i));
        }).explain("Loads only this mod fresh from its files without touching the other mods. What "
            "it saved (vh.store, its files) is kept."));
        items.push_back(buttonFor("Copy its error with the trace", [pickIndex] {
            const long i = pickIndex();
            if (i < 0) return;
            const std::string& e = g_lua.mods()[static_cast<size_t>(i)]->error;
            if (e.empty()) return notify("No error - the mod runs or was switched off by you");
            notify(copyToClipboard(e) ? "Error and Lua stack trace copied (file:line of every call)" : "The clipboard refused it");
        }).explain("The debugger part: the full error with the Lua stack trace - each line names the file and line of a call - "
            "copied for the mod's author or a bug report."));
        items.push_back(buttonFor("Copy its log", [pickIndex] {
            const long i = pickIndex();
            if (i < 0) return;
            const auto& tail = g_lua.mods()[static_cast<size_t>(i)]->logTail;
            if (tail.empty()) return notify("Nothing logged yet (vh.log and errors show here)");
            std::string text;
            for (const auto& l : tail) text += l + "\r\n";
            notify(copyToClipboard(text) ? std::to_string(tail.size()) + " log lines copied" : "The clipboard refused it");
        }).explain("The mod's last 20 vh.log lines and errors (all of them are in VINCO/logs/VINCOHook.log, marked 'Lua <folder>')."));
        items.push_back(onOff("Live reload (watch the mod files)", &g_luaLive).explain(
            "OFF by default. ON: once a second the menu looks at the dates of each running mod's manifest.ini and Lua files "
            "(nothing is read) and reloads a mod you saved in your editor - write, save, see it in the "
            "game. A mod stopped by an error is tried again after the next save. For mod authors."));
    }
    items.push_back(headline("Guides"));
    vhguide::readSeen();
    items.push_back(buttonFor("How Lua mods work", [] { vhguide::play("Lua mods", vhguide::kLuaGuide); }).explain(
        "Nine short steps in the game's own hint box: where the mods are, switching them on, their pages, keys, spawning "
        "and money, and your own mod."));
    items.push_back(oneOf("Guide of", &vhguide::g_pick, vhguide::modsWithGuide()).explain(
        "Every mod with a guide.txt beside its main.lua."));
    items.push_back(buttonFor("Show this guide", [] {
        auto& mm = g_lua.mods();
        int k = 0;
        for (auto& m : mm) {
            if (!modHasGuide(*m)) continue;
            if (k++ == vhguide::g_pick) { vhguide::playMod(*m); return; }
        }
        notify("Guides: no mod has a guide");
    }).explain("Plays the guide step by step on a card in the game. NUM . goes on, held it closes the card. Some steps wait until you did what they say."));
    items.push_back(oneOf("Guide card", &vhguide::g_cardSide, {"Left", "Middle", "Right"}, [](int) { vhguide::writeSeen(); }).explain("Where the card stands at the top of the screen."));
    items.push_back(oneOf("Guide text", &vhguide::g_cardText, {"Normal", "Large", "Very large"}, [](int) { vhguide::writeSeen(); }).explain("The size of the words on the card."));
    items.push_back(oneOf("Guides use", &vhguide::g_style, {"The card", "The game's hint box"}, [](int) { vhguide::writeSeen(); }).explain("The card has room, shows keys as key caps and waits for you. The game's hint box is small and goes by itself."));
    items.push_back(onOff("Guide steps go on by themselves", &vhguide::g_cardAuto, [](bool) { vhguide::writeSeen(); }).explain("OFF: a step stays until you press NUM . - steps to try always wait for you."));
    for (auto& m : mods)  // one guide row per mod (MODS > Built-in shows them as the cards' GUIDE buttons)
        if (modHasGuide(*m)) {
            const std::string folder = m->folder;
            items.push_back(buttonFor("Guide: " + m->name, [folder] {
                if (const size_t i = modNumber(folder); i != SIZE_MAX) vhguide::playMod(*g_lua.mods()[i]);
            }).explain("Plays this mod's guide on the guide card."));
        }
    items.push_back(buttonFor("Stop the guide", [] { vhguide::stop(); }).explain("Takes the hint down and drops the rest of the steps."));
    items.push_back(onOff("Show a mod's guide when it is first switched on", &vhguide::g_auto, [](bool) { vhguide::writeSeen(); }).explain(
        "ON (default): each mod's guide plays once, the first time you switch it on. Kept in VINCO_Guides.ini."));
    items.push_back(headline("Reload"));
    items.push_back(buttonFor("Reload Lua mods", [] { g_luaReload = true; }).explain(
        "Loads every mod again without a restart (files the mods saved are kept)."));
    replacePageItems(MODS_P, std::move(items));
    rebuildBuiltinModsPage();
}

// MODS > Built-in (menu redesign, draft 2): the mods that come with VINCO as cards in groups (Better Life on top, mods of others at the end), each with its
// switch, OPEN (its page) and GUIDE. The parts run the Lua scripts tab's own rows (one switch, one place).
void rebuildBuiltinModsPage() {
    struct Group { const char* title; std::vector<const char*> folders; };
    // Groups of the 1.0 design (2026-12-21): what a mod is about, not how it is built.
    static const Group kGroups[] = {{"Showcase", {"better-life"}},
                                    {"Life", {"pet", "partner", "my-plane", "match-day"}},
                                    {"Driving", {"speed-records", "street-race", "train-driver"}},
                                    {"Jobs", {"courier", "taxi", "police-duty", "bounty", "city-jobs", "city-careers", "collector", "crew", "air-service", "harbour", "big-jobs", "my-boat", "city-hack"}},
                                    {"World", {"come-back", "chaos", "cases", "arena", "doors", "hit-reactions", "outbreak", "firefights", "riddles"}},
                                    {"Tools", {"photo-mode", "film", "sandbox-guns", "probe"}},
                                    {"From others", {}}};
    std::vector<MenuRow> items;
    auto& mods = g_lua.mods();
    std::vector<bool> used(mods.size(), false);
    auto card = [&](const lh::Mod& m) {
        MenuRow it;
        it.caption = m.name + "  (in testing)";  // 2026-12-19: no Lua mod is confirmed in game yet
        const std::string state = m.on ? "Running." : m.switchedOff ? "Switched off." : "Off: " + shorten(m.error, 80);
        it.help = "IN TESTING: not confirmed in game yet, tell us what works. " + state + " Comes with VINCO. ON starts it at once (no restart), OPEN shows its panel, GUIDE plays its "
                         "guide step by step on a card in the game. Mods that bring people or cars need SETTINGS > Labs > experimental "
                         "spawning ON.";
        it.formerly = "Lua scripts \xE2\x80\xBA " + m.name;
        RdPart sw;
        sw.kind = 2, sw.page = MODS_P, sw.label = m.name, sw.text = "ON";
        it.stands.parts.push_back(sw);
        RdPart open;
        open.kind = 0, open.page = MODS_P, open.label = m.name + " ", open.text = "OPEN";  // the row "Name 0.1.0  (state)"
        it.stands.parts.push_back(open);
        if (modHasGuide(m)) {
            RdPart guide;
            guide.kind = 0, guide.page = MODS_P, guide.label = "Guide: " + m.name, guide.text = "GUIDE";
            it.stands.parts.push_back(guide);
        }
        items.push_back(std::move(it));
    };
    for (const Group& g : kGroups) {
        bool any = false;
        for (const char* folder : g.folders)
            for (size_t i = 0; i < mods.size(); ++i)
                if (mods[i]->folder == folder) {
                    if (!any) items.push_back(headline(g.title));
                    any = true;
                    used[i] = true;
                    card(*mods[i]);
                }
    }
    bool others = false;  // a built-in mod not in the groups (newer release)
    for (size_t i = 0; i < mods.size(); ++i)
        if (!used[i] && mods[i]->offByDefault) {
            if (!others) items.push_back(headline("More"));
            others = true;
            card(*mods[i]);
        }
    if (items.empty()) {  // before the mods load (no character in the world yet), or mods\scripts is missing: a plain note
        MenuRow note;
        note.caption = g_luaLoaded ? "No built-in mods found" : "The mods start once you are in the game";
        note.help = g_luaLoaded ? "The mods that come with VINC\xC3\x98 belong in mods\\scripts, each in its own folder. "
                          "Copy them from the release again, then use Reload Lua mods."
                        : "The mods load as soon as your character is in the world (a few seconds after a save has loaded); "
                          "their cards appear here then.";
        items.push_back(std::move(note));
    }
    replacePageItems(MODS_BUILTIN_P, std::move(items));
}

// What happened to the player, for the mods (events_core.h: the events and their fields).
void tickLuaEvents() {
    static vhevents::Seen last;
    static bool looked = false;
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 200;
    static bool screen = false;  // the loading screen was up at one of the looks since the last one that saw the player: player_spawned says why
    const bool screenNow = DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE;
    screen = screen || screenNow;
    const Ped p = me();
    if (!p.valid()) return;
    vhevents::Seen seen;
    seen.who[0] = p.a, seen.who[1] = p.b;
    seen.alive = !ENTITY::IS_ENTITY_DEAD(p);
    seen.inVehicle = PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE;
    seen.stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    seen.menuOpen = g_open;
    seen.body = ::bodyWho(), seen.screen = std::exchange(screen, screenNow);
    if (looked)
        for (const vhevents::Event& e : vhevents::changes(last, seen)) {
            if (e.name == "player_spawned")  // what the word was made of, so that a game run can say whether the rule holds (events_core.h)
                logLine(("VINCO: events: player_spawned " + e.json + ": alive before " + std::to_string(last.alive) + ", loading screen since " + std::to_string(seen.screen) + ", character " +
                         std::to_string(last.body) + " before and " + std::to_string(seen.body) + " now, the game changes characters " + std::to_string(STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() != FALSE)).c_str());
            g_lua.event(e.name, e.json), vhforeign::tell(e.name, e.json);
        }
    last = seen, looked = true;
    vhfaults::looked(seen);
    static vinco::goods::News goods;  // vh.goods has a list now, or another one
    if (goods.come()) g_lua.event("goods_changed", "{}");
}
// A KEY row waits for its key (2026-12-21).
void tickLuaKeyCapture() {
    if (!g_luaKeyAsk.load()) return;
    const int got = g_luaKeyGot.exchange(0);
    if (!got && g_open) return;
    g_luaKeyAsk = false;
    if (got && got != VK_ESCAPE) {
        const int vk = got == VK_BACK ? 0 : got;
        std::string why = vk ? vhkeys::refusal(vk, 0) : std::string();
        if (why.empty()) why = g_lua.bindKey(g_luaKeyRow.gen, g_luaKeyRow.mod, g_luaKeyRow.page, g_luaKeyRow.item, vk);
        notify(why.empty() ? (vk ? "The key is now " + keyLabel(vk) : std::string("This row has no key now")) : keyLabel(vk) + " refused - " + why);
    }
    rebuildLuaPage();
}
namespace vhmodlib { void tickProfileRest(); void orderForLoading(); }  // lua/mod_set.inc, lua/mod_order_file.inc
namespace vhmodlib { void foreignLoaded(bool first); void tickForeign(); }  // lua/foreign_page.inc
namespace vhfind { bool on(); void beforeLoad(); void afterLoad(); void tick(); void rebuildPage(); }  // crash_search.inc
bool luaRests();  // release_test.inc: the menu's own rows are tested, the mods stand still
#include "start_place.inc"        // where you start after a load
#include "scene.inc"              // and who is round you: in development, off
#include "save_pages.inc"
#include "save_builder.inc"  // SETTINGS > System > Save builder
#include "test_reports_page.inc"  // SETTINGS > System > Test reports
// A uniform a mod put on you comes off when that mod is off (mod_uniform.h; in testing: not seen in the game).
void tickModUniform() {
    if (!g_luaGame.uniformByMod && g_luaGame.uniformOf.folder.empty()) return;
    const std::string line = g_luaGame.uniformOf.step(
        g_luaGame.uniformByMod != 0, GetTickCount64(),
        [](const std::string& folder) {
            for (const auto& m : g_lua.mods()) if (m->folder == folder) return m->on;
            return false;
        },
        [](std::string* why) { return g_luaGame.wearOwn(why); });
    if (!line.empty()) logLine(("VINCO: " + line).c_str());
}
void tickLua() {
    vhsaves::tick();
    vhback::tick();
    vhwhole::tick(DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE);
    if (!me().valid()) return;
    tickLuaReleased();
    tickModUniform();
    if (vhgs::worldStands() || luaRests()) {
        if (!g_luaStillAt) g_luaStillAt = GetTickCount64();
    } else if (g_luaStillAt) {
        g_luaStillMs += GetTickCount64() - g_luaStillAt;
        g_luaStillAt = 0;
    }
    // It is not clear yet which save this is: no mod reads its store before. Nor before the saved rows are back (tickRestoreSettings): what a
    // mod had borrowed when the game ended it could not give back, and the file would switch it on again after that.
    const bool waits = vhsaves::wait() || (!g_luaLoaded && g_restorePending);
    if ((!g_luaLoaded || g_luaReload) && !waits) {
        const bool first = !g_luaLoaded;
        g_luaLoaded = true, g_luaReload = false;
        liftLuaDim();
        if (first)
            if (const vhsplit::Done moved = vhsplit::carryOver(menuFile(L"VINCO_LuaMods.ini").parent_path(), scriptsFolder()); !moved.say.empty()) logLine(("VINCO: lua: " + moved.say).c_str());
        if (first) g_lua.setChoices(readLuaChoices()), beforeModsStart(), vhfind::beforeLoad();
        vhmodlib::orderForLoading();
        const int running = g_lua.loadAll(scriptsFolder().wstring());
        afterModsStart(first);
        vhmodlib::foreignLoaded(first);
        vhfind::afterLoad();
        vhfaults::modsLoaded();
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
    if (!keys.empty()) {
        const vhpanels::ByPlayer answer;  // what a mod says now is the answer to its key
        for (DWORD vk : keys)
            if (const vhscreens::ByKey now(static_cast<int>(vk)); vk != VK_DECIMAL || !vhguide::cardOn()) g_lua.hotkey(static_cast<int>(vk));  // NUM . turns the guide's page first
    }
    tickLuaKeyCapture();
    tickModStart();
    vhmodlib::tickProfileRest();
    vhmodlib::tickForeign();
    vhfind::tick();
    if (g_luaLive && GetTickCount64() - g_luaLiveAt >= 1000) {  // live reload (0.8.5): file dates only, once a second
        g_luaLiveAt = GetTickCount64();
        reloadSavedLuaMods();
    }
    // In the game's own pause nothing of a mod runs. With this menu or a screen of a mod open they go on (their pages are alive), but their
    // clock stands and vh.paused() says so.
    VH_PERF_CALL("lua.tickLuaEvents", tickLuaEvents());
    VH_PERF_CALL("lua.vhguide.tick", vhguide::tick());
    if (g_luaLoaded && !waits) vhsaves::beforeFrame(), vhback::beforeFrame();
    g_luaShapes.clear(), g_luaArrows.clear(), vhhung::g_hung.clear(), g_luaOver = {};  // a mod draws again every frame; switched off or failed, its shapes go at once
    VH_PERF_CALL("lua.frame", g_lua.frame(waits || (g_luaStillAt != 0 && ((!g_open && !vhscreens::up()) || luaRests()))));
    VH_PERF_CALL("lua.tickLuaMarkers", tickLuaMarkers());
    if (vhfind::on()) setBreadcrumb(g_crumb.c_str());  // from here on it is none of the mods
    g_luaDrawAs.clear();  // vh.draw_as counts for one picture
    {  // once a minute: what each running mod costs (2026-12-22)
        static ULONGLONG next = GetTickCount64() + 60000;
        if (GetTickCount64() >= next) {
            next = GetTickCount64() + 60000;
            const std::string costs = g_lua.costs();
            if (!costs.empty()) logLine(("perf: Lua mods (avg per tick / longest tick, natives per tick): " + costs).c_str());
        }
    }
    if (std::exchange(g_luaOpenWardrobe, false)) vhonsite::openForMod();
    if (!g_luaOpenFolder.empty()) {  // vh.open_page: after the mods' frame, the menu may rebuild its pages now
        const std::string folder = std::exchange(g_luaOpenFolder, {});
        if (const size_t i = modNumber(folder); i != SIZE_MAX && g_lua.mods()[i]->on && g_luaOpenPage < g_lua.mods()[i]->pages.size()) {
            setMenuOpen(true);
            g_luaMod = i, g_luaPage = g_luaOpenPage;
            rebuildLuaPage();
            selectMenuPage(LUA_P);
        }
    }
    if (!g_luaOffAsk.empty()) {  // OFF on the mod's own page
        const std::string folder = std::exchange(g_luaOffAsk, {});
        if (const size_t i = modNumber(folder); i != SIZE_MAX) {
            const std::string name = g_lua.mods()[i]->name;
            g_lua.setOn(i, false);
            liftLuaDim();
            writeLuaChoices();
            notify("Lua mod " + name + ": off");
            if (!g_book.way.empty() && g_book.way.back() == LUA_P) selectMenuPage(MODS_BUILTIN_P);
        }
    }
    {  // the STATUS rows of the page on screen
        static ULONGLONG next = 0;
        if (g_open && !g_book.way.empty() && g_book.way.back() == LUA_P && GetTickCount64() >= next) {
            next = GetTickCount64() + 500;
            g_lua.refresh(g_lua.generation(), g_luaMod, g_luaPage);
        }
    }
#include "forward/L-F.wishes.inc"
}

// ---------------------------------------------------------------------------
void buildPlatformPages() {
    vhsaves::rebuildPage();
    readSecondKeys();
    rebuildPositionsPage();
    g_book.sheets[POSITIONS_P].heading = "Saved Positions";
    buildLandmarksPage();
    rebuildPropEditorPage();
    g_book.sheets[PROP_EDITOR_P].heading = "Prop Editor";
    rebuildSavedCarsPage();
    g_book.sheets[SAVED_CARS_P].heading = "Saved Cars";
    buildWeaponGivePage();
    rebuildKeysPage();
    g_book.sheets[KEYS_P].heading = "Menu Keys";
    buildAboutPage();
    buildDiagPage();
    vhfind::rebuildPage();
    rebuildLuaModsPage();
    g_book.sheets[MODS_P].heading = "Lua Mods";
    rebuildLuaPage();
}

// ---- Quit game and the save warning (2026-12-20) ----
// The game saves while _IS_SAVE_IN_PROGRESS (0xF5B05E48C919637E, no arguments, BOOL) is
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
    if (!saving) return logLine("VINCO: save warning: the game finished saving");
    ::vhfault::step("game-save");
    std::vector<std::string> on;
    int count = 0;
    for (const auto& m : g_lua.mods())
        if (m->on) { if (on.size() < 3) on.push_back(m->folder); ++count; }
    std::string list;
    for (const auto& n : on) list += (list.empty() ? "" : ", ") + n;
    if (count > 3) list += " and " + std::to_string(count - 3) + " more";
    logLine(("VINCO: save warning: the game is saving; Lua mods on: " + (list.empty() ? std::string("none") : list)).c_str());
    // 2026-12-21: shown once a session and again only when the mods that are on changed; the game saves about once a
    // minute, and a long line every time covered the minimap and the subtitles. The log keeps every save.
    static std::string shownFor;
    std::string all;
    for (const auto& m : g_lua.mods()) if (m->on) all += m->folder + ";";
    if (g_saveWarn && count > 0 && all != shownFor) {
        shownFor = all;
        notify("Autosave with " + std::to_string(count) + (count == 1 ? " mod on" : " mods on"));
    }
}

#include "forward/K1.quit.inc"

// ---- Diagnostic centre and rollback (0.9.0, ROADMAP.md P2) --------------------------------------------------------
// One page that checks what usually goes wrong and lists what can be put back. Built when it is opened, not in a loop.
std::vector<std::filesystem::path> settingsSnapshots();
void restoreSnapshot(const std::filesystem::path& p);
std::string g_diagReport;
uint64_t folderBytes(const std::filesystem::path& dir, size_t* files) {
    uint64_t sum = 0;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code one;  // of this file alone: the walk goes on
        if (!it->is_regular_file(one)) continue;
        const auto bytes = it->file_size(one);
        if (!one) sum += bytes, ++*files;
    }
    return sum;
}
void buildDiagPage() {
    std::vector<MenuRow> items;
    std::string report = std::string("VINCO diagnostic report, ") + vhcompat::kVersion + "\n";
    int warn = 0;
    auto here = [&](const char* state, const std::string& what, const std::string& detail) {  // on this page alone
        if (std::strcmp(state, "OK") != 0) ++warn;
        items.push_back(buttonFor(std::string(state) + "  " + what, [] {}).explain(detail));
    };
    auto line = [&](const char* state, const std::string& what, const std::string& detail) {
        report += std::string(state) + "  " + what + ": " + detail + "\n";
        here(state, what, detail);
    };
    items.push_back(headline("Checks"));
    line(vhcompat::known() ? "OK" : "WARN", "Game build", vhcompat::describe(getGameVersion()));
    const uint32_t hv = getHookVersion();
    char dll[32];
    snprintf(dll, sizeof(dll), "%u.%u.%u", (hv >> 16) & 0xFF, (hv >> 8) & 0xFF, hv & 0xFF);
    line(hv == VINCO_RELEASE_NUMBER ? "OK" : "WARN", "VINCOHook.dll",
         std::string("version ") + dll + (hv == VINCO_RELEASE_NUMBER ? ", like this menu"
              : std::string(", this menu is ") + vhcompat::kVersion + ": copy the whole mods folder of one download"));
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
         (failed ? " The Script manager under MODS shows why." : ""));
    std::error_code ec;
    const bool speedo = std::filesystem::exists(menuFile(L"VINCO_Speedo.png"), ec);
    const bool thumbs = std::filesystem::exists(menuFile(L"VINCO_Thumbs.tsv"), ec) && std::filesystem::exists(menuFile(L"thumbs"), ec);
    line(speedo && thumbs ? "OK" : "WARN", "Menu files", std::string(speedo ? "" : "VINCO_Speedo.png missing (no gauges). ") +
         (thumbs ? "" : "thumbs or VINCO_Thumbs.tsv missing (no pictures). ") + (speedo && thumbs ? "pictures and gauges present" : "Copy the whole release."));
    {  // the files against the list of the release (files_check.inc). Only on this page: not in the report that is copied for others
        const vhfiles::Told files = vhfiles::told();
        here(files.fine ? "OK" : "WARN", "Files of VINCO", files.state);
        for (size_t i = 0; i < files.rows.size() && i < 40; ++i) items.push_back(buttonFor(files.rows[i], [] {}).explain(files.rows[i]));
    }
    size_t logFiles = 0;
    const uint64_t logBytes = folderBytes(logsFolder(), &logFiles);
    line(logBytes < (200ull << 20) ? "OK" : "WARN", "Logs", std::to_string(logFiles) + " files, " + std::to_string(logBytes >> 20) +
         " MB in VINCO/logs" + (logBytes < (200ull << 20) ? "" : " - old logs can be deleted by hand"));
    // Only when the hook has copied everything that belongs to the player, or somebody deletes what is still missing.
    if (std::filesystem::exists(menuFile(L"VINCO_Takeover.txt"), ec))
        if (const oldfiles::Count old = oldfiles::countIn(dataFolder().parent_path()); old.files)
            line("OK", "Files of an older version", std::to_string(old.files) + " files, " + std::to_string(old.bytes >> 20) + " MB in mods. They are not used any more.");
    line(std::filesystem::exists(menuFile(L"VINCO_Settings.ini"), ec) ? "OK" : "OK", "Saved settings",
         std::filesystem::exists(menuFile(L"VINCO_Settings.ini"), ec) ? "VINCO_Settings.ini is there (put back at start)" : "none saved (defaults at start)");
    {
        std::lock_guard<std::mutex> lock(vhupdate::g_lock);
        line("OK", "Update check", vhupdate::g_last + (vhupdate::g_atStart ? " (checks at start)" : " (off at start)"));
    }
    items.insert(items.begin(), headline(warn ? std::to_string(warn) + " point(s) to look at" : "Everything looks fine"));
    items.push_back(buttonFor("Run the checks again", [] { buildDiagPage(); }).explain("Reads everything again (once, no loop)."));
    items.push_back(buttonFor("Copy the diagnostic report", [] {
        notify(copyToClipboard(g_diagReport + "\n" + aboutText()) ? "Diagnostic report copied - paste it into a bug report"
                                                                  : "The clipboard refused it");
    }).explain("The checks above plus the About lines, as plain text for an issue on GitHub. No personal data: versions, the "
        "game build, the layer's file name and counts."));
    items.push_back(opensPage("Which mod crashes the game?", CRASH_FIND_P).explain("A guided search: half of our mods off, you play and say how it was, then half of the rest, until one is left."));
    items.push_back(buttonFor("Open the logs folder", [] {
        vhfolders::showFolder(logsFolder());
    }).explain("Opens VINCO/logs in Explorer (the game keeps running)."));
    // Rollback: the settings snapshots, the save backups and the menu files.
    items.push_back(headline("Rollback"));
    const auto snaps = settingsSnapshots();
    if (snaps.empty())
        items.push_back(buttonFor("No settings snapshots yet", [] {}).explain(
            "A snapshot of every switch and choice is kept before Load saved settings now, a profile, an import or a reset."));
    for (const auto& p : snaps) {
        const std::string name = p.stem().u8string().substr(9);
        items.push_back(buttonFor("Put back: " + name, [p] { restoreSnapshot(p); buildDiagPage(); }).explain(
            "Puts every switch and choice of this snapshot back (VINCO_Backups\\" + p.filename().u8string() + "). A "
            "snapshot of the current state is not taken first - use Save to the profile if you want to keep it."));
    }
    size_t saveCopies = 0, oldCopies = 0;
    for (std::filesystem::directory_iterator it(vhsaves::copiesFolder(), ec), end; !ec && it != end; it.increment(ec)) saveCopies += !vhsave::timeIn(it->path().filename().wstring()).empty();
    for (const auto& data : vhgaragegame::saveDataRoots())  // versions before 1.1 put them beside the saves; they stay where they are
        for (std::filesystem::directory_iterator title(data, ec), end; !ec && title != end; title.increment(ec)) {
            std::error_code in;  // a folder that cannot be listed has no copies to count; the others still count
            for (std::filesystem::directory_iterator e(title->path(), in); !in && e != end; e.increment(in))
                if (e->path().filename().u8string().rfind("saves.before-vinco-", 0) == 0) ++oldCopies;
        }
    items.push_back(buttonFor("Copies of your saves: " + std::to_string(saveCopies), [] {}).explain(
        "Before the first change of a session that stays in your save, the game's save folder is copied into VINCO's own folder (save-copies, the newest ten). "
        "SETTINGS > System > Saves shows them and says how to put one back by hand. The menu never does this itself."));
    if (oldCopies) items.push_back(buttonFor("Older copies beside the game's saves: " + std::to_string(oldCopies), [] {}).explain(
        "Made by an older version of VINCO (saves.before-vinco-...). They are never deleted by the menu; you can delete them by hand."));
    items.push_back(buttonFor("Menu version: tools\\install-vinco.ps1 -Rollback", [] {}).explain(
        "The release's install script copies the old VINCO.asi, VINCOHook.dll and scripts to mods\\VINCO-backups before "
        "an update; with -Rollback it puts the newest backup back (game closed)."));
    g_diagReport = report;
    replacePageItems(DIAG_P, std::move(items));
    g_book.sheets[DIAG_P].heading = "Diagnostic centre";
}

#include "tester_tools.inc"

void tickPlatform() {
    VH_PERF_CALL("up.vhupdate.tick", vhupdate::tick());
    VH_PERF_CALL("up.vhtest.tick", vhtest::tick());  // the test list is built when it is opened (2026-12-20)
    {  // the diagnostic centre is read when it is opened (0.9.0)
        static bool wasDiag = false;
        const bool diag = g_open && !g_book.way.empty() && g_book.way.back() == DIAG_P;
        const bool compared = vhfiles::tick();
        if (diag && (!wasDiag || compared)) buildDiagPage();
        wasDiag = diag;
        static bool wasSaves = false;
        const bool saves = g_open && !g_book.way.empty() && g_book.way.back() == SAVES_P;
        if (saves && !wasSaves) vhsaves::rebuildPage();
        wasSaves = saves;
        vhreports::tickPage();
        VH_PERF_CALL("up.vhbuilder.tick", vhbuilder::tick());
    }
    VH_PERF_CALL("up.tickSaveWarning", tickSaveWarning());
    VH_PERF_CALL("up.tickArrival", tickArrival());
    VH_PERF_CALL("up.tickTextEdit", tickTextEdit());
    VH_PERF_CALL("up.tickKeyCapture", tickKeyCapture());
    tickHeldFiles();
    VH_PERF_CALL("up.rowKeys", vhkeys::tick());
    VH_PERF_CALL("up.extraRows", vhx::tick());
    VH_PERF_CALL("up.carPictures", vhcarpics::tick());
    VH_PERF_CALL("up.idPictures", vhface::tick());
    VH_PERF_CALL("up.tickSettingsWatch", tickSettingsWatch());
    VH_PERF_CALL("up.tickLua", tickLua());
}
