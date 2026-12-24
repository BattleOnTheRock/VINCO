// The versions of a gun that have a name of their own: goods::namedVersions (menu/game/goods.h).
struct UniqueWeapon { uint32_t part, weapon, slot; int kind; const char *name, *shop; };  // kind is always 0; shop: what the game says about it
struct UniqueLists {
    std::vector<UniqueWeapon> named;
    void fill() {
        namespace goods = vinco::goods;
        for (const uint32_t weapon : goods::weapons())
            for (const uint32_t part : goods::namedVersions(weapon))
                named.push_back({part, weapon, goods::ownSlot(weapon), 0, vhlive::nameOf(part), vhlive::kept(goods::about(part))});
    }
};
const vhlive::Rows<UniqueWeapon> kUniqueWeapons{[]() -> const std::vector<UniqueWeapon>& { return vhlive::current<UniqueLists>().named; }};
