// The menu's names for body armour. The work is in menu/features/armour.
}  // namespace
#include "../features/armour.h"
namespace {
void armourStart(bool quiet) {
    const vinco::Answer a = vinco::armour::fill(quiet);
    if (quiet) logForNotify(a.text);
    else tellAnswer(a);
}
void armourAuto(bool) { vinco::armour::forget(); }
void armourKeep(Ped) { vinco::armour::keepFull(); }
void tickArmour() { vinco::armour::tick(); }
