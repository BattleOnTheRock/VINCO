// Vehicles. The work is in menu/features/carcare and menu/features/fleet; this is the first of their places in menu.cpp.
}  // namespace
#include "../features/carcare.h"
#include "../features/fleet.h"
#include "../game/image.h"
#include "../host.h"
namespace {
bool vehicleNeedsRepair(const Vehicle& v) { return vinco::carcare::needsRepair(v, GetTickCount64()); }
