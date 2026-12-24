// The gun in your hand under the names the weapon studio still calls: menu/features/gunsmith.h.
}  // namespace vhports
}  // namespace
#include "../features/goods_page.h"
#include "../features/gunsmith.h"
namespace {
namespace vhports {
struct Part { uint32_t item, slot; bool fitted; };
struct Gun {
    vinco::gunsmith::Gun is;
    std::vector<Part> parts;  // the same ones in the same order
};
const WmWeapon* catalogWeapon(uint32_t weapon, uint32_t base = 0) { return wmWeapon(weapon, base); }
uint32_t uniqueSlot(uint32_t weapon) { return vinco::goods::namedVersions(weapon).empty() ? 0 : vinco::gunsmith::ownSlot(weapon); }  // 0: no named versions
bool readGun(uint32_t weapon, Gun* g, std::string* why) {
    auto gun = vinco::gunsmith::read(weapon, why);
    *g = {};
    if (!gun) return false;
    for (const vinco::gunsmith::Part& p : gun->parts) g->parts.push_back({p.goods, p.slot, p.worn});
    g->is = std::move(*gun);
    return true;
}
const Part* partOf(const Gun& g, const vinco::gunsmith::Part* p) { return p ? &g.parts[static_cast<size_t>(p - g.is.parts.data())] : nullptr; }
const Part* basePart(const Gun& g) { return partOf(g, vinco::gunsmith::basePart(g.is)); }
const Part* partIn(const Gun& g, uint32_t slot) { return partOf(g, vinco::gunsmith::inPlace(g.is, slot)); }
