// Police, military and service versions of the game's vehicles, and a police look that keeps a car a normal one
// (2026-12-19). Included in menu.cpp's anonymous namespace.
//
// In GTA VI a police Lowline is not a model of its own: it is the plain model on its police mod kit, built from one of
// the model's presets. _APPLY_VEHICLE_PRESET_BY_HASH 0x6641A3E95C5A9BCF (vehicle, preset) turns a plain car into it.
// Three of the presets drop the body: there the body is kept. Every spawned version gets its tracker parts
// taken off (the workshop refuses a car with a tracker; every police and military preset fits one).
//
// Police look on your own car: a real police version is a police vehicle to the game (no fuel, no mod shop, and the phone
// often won't deliver it). The patrol car's parts on the
// NORMAL car (normal kit) are delivered, fuelled and modded like any other. How: a hidden copy of your model gets the
// police preset, its parts are read, the copy is deleted, and the parts your car lacks (no trackers) go onto your car
// with VINCOHook.dll's part routine (the game's own add, no kit check). Your car keeps its kit, so it stays a normal car.
namespace svc {

#include "forward/K8.fleet.inc"

}  // namespace svc
