// The menu's names for the teleport, the waypoint and the water. The work is in menu/features/moving.
}  // namespace
#include "../features/autodrive.h"
#include "../features/moving.h"
#include "../host.h"
namespace {
std::size_t copyGameMemory(uint64_t address, void* out, std::size_t bytes);  // both below, with the inventory
bool gameCodeMatches(uint64_t address, const uint8_t* want, std::size_t size);
struct TeleportState {  // g_tp.phase: 0 while no teleport runs
    struct Phase {
        operator int() const { return vinco::moving::teleportRunning() ? 1 : 0; }
    } phase;
} g_tp;
bool readWaypointPlace(Vector3* out) { return vinco::moving::waypointPlace(out) == vinco::moving::Waypoint::found; }
void beginTeleport(Vector3 dest, const std::string& what) { vinco::moving::teleportTo(dest, what); }
void beginGoal(const TravelGoal& g) { vinco::moving::teleportTo(vec(g.x, g.y, g.z), g.name, true, true); }
void startWaypointTeleport() { vinco::moving::teleportToWaypoint(); }
bool waterAbove(float x, float y, float ground, float* out) { return vinco::moving::waterAbove(x, y, ground, out); }
void tickWaypointTeleport() { vinco::moving::tickTeleport(GetTickCount64()); }
