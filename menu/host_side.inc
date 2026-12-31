// The menu's side of host.h. Pulled in at the very end of menu.cpp, outside of its unnamed namespace, so everything here says ::name.
#include "host.h"

namespace host {

void notify(const std::string& text) {
    if (!text.empty()) ::notify(text);
}
void logLine(const std::string& text) { ::logLine(text.c_str()); }
void logForNotify(const std::string& text) { ::logForNotify(text); }
void tell(const vinco::Answer& answer) { host::notify(answer.text); }

Ped me() { return ::me(); }
Vehicle myVehicle() { return ::myVehicle(); }
Entity mover() { return ::mover(); }
Ped otherCharacter() { return ::otherCharacter(); }
bool ofStory(const Ped& who) { return ::vhgs::storyPerson(who) && !::modOwns(who); }
int bodyWho() { return ::bodyWho(); }
void placeAt(Entity thing, Vector3 at) { ::placeAt(thing, at); }
void teleport(Entity thing, Vector3 at) { ::teleport(thing, at); }
OwnRows ownRows() { return {::g_wish.you.rooted, ::g_wish.you.unseen, ::g_wish.law.blindPolice, ::g_wish.law.blindPeople}; }
void setOwnRows(const OwnRows& rows) {  // the record says what each of them does at once (kept_switches.inc)
    ::turnKept(&::g_wish.you.rooted, rows.still);
    ::turnKept(&::g_wish.you.unseen, rows.unseen);
    ::turnKept(&::g_wish.law.blindPolice, rows.police);
    ::turnKept(&::g_wish.law.blindPeople, rows.everyone);
}
bool flying() { return ::g_wish.you.throughWalls; }
void stopFlying() { ::turnKept(&::g_wish.you.throughWalls, false); }

bool playing() { return ::vhgs::playing(); }
namespace {
// By the game's own word, so a scene that takes the picture away from the studio is one. It holds for a second longer: when the studio
// gives its camera back, the game's own needs a moment to report itself, and a part that is being fitted is finished all the same.
bool studioFilms() {
    static ULONGLONG until = 0;
    const auto films = [](bool on, int camera) { return on && camera >= 0 && CAM::IS_CAM_RENDERING(camera) != FALSE; };
    const ULONGLONG now = GetTickCount64();
    if (films(::wpstudio::g_camOn, ::wpstudio::g_cam) || films(::vstudio::g_camOn, ::vstudio::g_cam) || films(::cstudio::g_camOn, ::cstudio::g_cam) ||
        films(::wstudio::g_camOn, ::wstudio::g_cam) || films(::istudio::g_camOn, ::istudio::g_cam))
        until = now + 1000;
    return now < until;
}
}  // namespace
// Several parts of the menu ask this in every round, and each time the game was asked five things: now once a round for all of them
// (2026-12-26). The answer stands until the next round, as with the seat of the displays (widget_spots.inc), and no longer than until
// somebody waited for the game in between (a mod that spawns something): the game went on then.
Away away() {
    static uint32_t asked = 0;
    static uint64_t waited = 0;
    static Away answer = Away::loading;
    const uint32_t round = ::vhlaunch::g_ticks.load(std::memory_order_relaxed);
    if (round && round == asked && waited == vinco::detail::waited) return answer;
    asked = round, waited = vinco::detail::waited;
    Moment m;
    m.plays = ::vhgs::playing(), m.began = ::vhgs::g_stage.entered;
    m.loads = !::me().valid() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
    m.dark = CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT();
    m.studio = studioFilms();
    return answer = awayIn(m);
}
bool onlyFilmed() { return ::vhgs::onlyFilmed(); }
int mission() { return ::vhports::wfix::missionNow(); }
bool worldStands() { return ::vhgs::worldStands(); }
bool menuOpen() { return ::g_open; }
bool labsOn() { return ::g_labsEnabled; }
bool gameInFront() { return ::gameInFront(); }
bool gameIsSaving() { return ::gameIsSaving(); }
bool mapLine(const Vector3& to, std::vector<Vector3>* out) { return ::vhgs::mapLine(to, out); }
bool cameraTaken() { return ::vhgs::g_rearHandle >= 0 || ::vhgs::g_testCamera || ::vstudio::g_open || ::cstudio::g_open || ::wpstudio::g_open || ::wstudio::g_camOn || ::istudio::g_camOn; }
bool weatherHeld() { return ::g_weatherOwned || ::g_wish.nature.skyStays; }

bool keyDown(int vk) { return ::keyDown(vk); }
bool keyHeld(int vk) { return ::keyHeld(vk); }

Vector3 vec(float x, float y, float z) { return ::vec(x, y, z); }
float distanceBetween(const Vector3& a, const Vector3& b) { return ::distanceBetween(a, b); }
bool groundZ(Vector3 at, float* z) { return ::groundZ(at, z); }
bool alivePed(const Ped& ped) { return ::alivePed(ped); }
std::vector<Ped> peopleNearby(float radius, std::size_t max, std::size_t most, std::vector<float>* metres) { return ::peopleNearby(radius, max, most, metres); }
void nearbyListOf(const Ped& ped, std::vector<Entity>& out, bool peds) { ::nearbyListOf(ped, out, peds); }
std::string personName(const Ped& ped) { return ::personName(ped); }
std::string shownPersonName(const Ped& ped) { return ::shownPersonName(ped); }
bool deletePerson(Ped ped) { return ::deletePerson(ped); }
uint32_t spawnPersonSoon(uint64_t model, const Vector3& at, float heading) { return ::spawnPersonSoon(model, at, heading); }
int spawnPersonState(uint32_t ticket, Entity* out) { return ::spawnPersonState(ticket, out); }
void rememberSpawn(const Entity& thing, const std::string& what, uint64_t key) { ::rememberSpawn(thing, what, key); }
void moreRegisterVehicle() { ::moreRegisterVehicle(); }
bool modOwns(const Entity& thing) { return ::modOwns(thing); }

std::filesystem::path menuFile(const wchar_t* name) { return ::menuFile(name); }
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text) { return filecore::writeSoon(path, text); }
std::string utf8Path(const std::filesystem::path& path) { return ::utf8Path(path); }

bool nativeExists(uint64_t id) { return ::nativeExists(id) != FALSE; }

}  // namespace host
