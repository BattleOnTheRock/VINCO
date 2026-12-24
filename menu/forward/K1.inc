// The menu's names for the ray, the camera's direction, what a shot does and the lightning. The work is in menu/features/viewing.
// First of these files inside menu.cpp, so the headers for all of them are opened here: outside of the unnamed namespace.
}  // namespace
#include "../features/small.h"
#include "../features/viewing.h"
#include "../game/image.h"
#include "../game/texts.h"
namespace {
int g_rotUnits = 0;  // 0 not checked yet, 2 the game's camera rotations are radians; 1 would be degrees, which no build we know has
void learnRotationUnits() {
    vinco::viewing::checkCameraTurn(GetTickCount64());
    if (vinco::viewing::cameraTurn() == vinco::viewing::Turn::radians) g_rotUnits = 2;
}
Vector3 dirFromRot(Vector3 rot, bool degrees) {
    if (degrees) rot.x *= vinco::kDegree, rot.y *= vinco::kDegree, rot.z *= vinco::kDegree;
    return vinco::forwardOf(rot);
}
void tellAnswer(const vinco::Answer& a) {
    if (!a.text.empty()) notify(a.text);
}
bool aimHit(Vector3* at, Entity* hitEntity) {
    const vinco::viewing::Hit h = vinco::viewing::ahead();
    if (!h.any) return false;
    if (at) *at = h.at;
    if (hitEntity) *hitEntity = h.thing;
    return true;
}
void lightningStrike() { tellAnswer(vinco::viewing::lightning()); }
void tickImpact() { vinco::viewing::tickImpact(static_cast<vinco::viewing::Impact>(std::clamp(g_impactMode, 0, 5)), GetTickCount64()); }
