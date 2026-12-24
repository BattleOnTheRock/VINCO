#include "forward/K4.lists.inc"

namespace vhports {

#include "forward/K2.items.inc"

#include "forward/K4.gun.inc"

#include "forward/K4.fit.inc"

// ---------------------------------------------------------------------------------------------------------------
// 3. Fix game weather: the names of its rows. The work is in features/weather_care.
// ---------------------------------------------------------------------------------------------------------------
namespace wfix {
#include "forward/K6.care.inc"
}  // namespace wfix

}  // namespace vhports

#include "forward/K4.pages.inc"

// ---------------------------------------------------------------------------------------------------------------
// 2026-12-18: two more.
//   Fast health regeneration (Player & Vitals): 1.5 s after the last hit, 1/25 of max health every 0.5 s (empty to full in
//   about 13 s), never while dead. The game's recharge multiplier native does nothing in the game, so it is not used. Asked is
//   IS_ENTITY_DEAD, not IS_PED_DEAD_OR_DYING (see alivePed).
//   Police siren on any car (Vehicles > This vehicle): the four parts every police preset shares are the siren; on a plain car or
//   motorbike the horn then runs it. They go on with VINCOHook.dll's addVehiclePart (the Workshop's routine, the game's own add); a
//   part the catalogue lacks is reported, not searched for.
// ---------------------------------------------------------------------------------------------------------------
namespace regen {
#include "forward/K9.heal.inc"
}  // namespace regen

namespace siren {
#include "forward/K8.siren.inc"
}  // namespace siren

#include "forward/K1.ports.inc"
