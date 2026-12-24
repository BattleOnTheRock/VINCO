// Weapon parts and finishes in the shape the weapon studio still reads: a weapon has places, a place has parts or a palette of
// finishes. Made from goods::placesOf (menu/game/goods.h), where new code asks directly. WmSlot::kind is a goods::Kind.
struct WmPart { uint32_t hash; const char* name; int handling, accuracy, range, damage; uint16_t needs, gives; uint8_t flags; };  // flags 1: standard
struct WmSlot { uint32_t slot; uint8_t kind; int palette, first, count; };  // palette -1: parts
struct WmWeapon { uint32_t weapon, baseSlot, basePart; int first, count; };
struct WmPalette { int first, count; };
struct WmFinish { uint32_t hash; const char* name; };
struct WmLists {  // a weapon gets its rows when somebody asks for it: all 85 at once take 15 ms
    std::vector<WmWeapon> weapons, versions;  // versions: guns with another base part on, which may have other places
    std::vector<WmSlot> slots;
    std::vector<WmPart> parts;
    std::vector<WmPalette> palettes;
    std::vector<WmFinish> finishes;
    std::unordered_map<uint64_t, int> rowOf;    // by base part and weapon
    std::unordered_map<uint32_t, int> paletteOf;  // -1: no places; a place for finishes takes the same ones on every gun
    void fill() {}
    int row(uint32_t weapon, uint32_t base = 0) {  // its place in `weapons`, with a base part in `versions`
        namespace goods = vinco::goods;
        const auto [known, fresh] = rowOf.emplace(static_cast<uint64_t>(base) << 32 | weapon, -1);
        if (!fresh) return known->second;
        const auto places = goods::placesOf(weapon, base);
        if (places.empty()) return -1;
        WmWeapon w{weapon, 0, 0, static_cast<int>(slots.size()), 0};
        for (const auto& p : places) {
            if (p.ownSlot) {  // its parts are the versions of the gun: kUniqueWeapons
                w.baseSlot = p.slot, w.basePart = p.standard;
                continue;
            }
            WmSlot s{p.slot, static_cast<uint8_t>(p.kind), -1, static_cast<int>(parts.size()), 0};
            if (p.finish) {
                const auto [at, first] = paletteOf.emplace(p.slot, static_cast<int>(palettes.size()));
                if (first) {
                    palettes.push_back({static_cast<int>(finishes.size()), static_cast<int>(p.parts.size())});
                    for (const uint32_t hash : p.parts) finishes.push_back({hash, vhlive::nameOf(hash)});
                }
                s.palette = at->second;
            } else
                for (const uint32_t hash : p.parts) {
                    const goods::Change c = goods::changes(hash);
                    parts.push_back({hash, vhlive::nameOf(hash), c.handling, c.accuracy, c.range, c.damage, 0, 0, static_cast<uint8_t>(hash == p.standard)});
                    ++s.count;
                }
            slots.push_back(s), ++w.count;
        }
        std::vector<WmWeapon>& list = base ? versions : weapons;
        list.push_back(w);
        return known->second = static_cast<int>(list.size()) - 1;
    }
};
// The weapon's row, null: not a weapon with parts. For this tick.
// base: the base part it has now, 0: the one it is sold with.
inline const WmWeapon* wmWeapon(uint32_t weapon, uint32_t base = 0) {
    WmLists& all = vhlive::current<WmLists>();
    if (base == vinco::goods::standardPart(weapon)) base = 0;
    const int row = all.row(weapon, base);
    return row < 0 ? nullptr : &(base ? all.versions : all.weapons)[static_cast<size_t>(row)];
}
const vhlive::Rows<WmSlot> kWmSlots{[]() -> const std::vector<WmSlot>& { return vhlive::current<WmLists>().slots; }};
const vhlive::Rows<WmPart> kWmParts{[]() -> const std::vector<WmPart>& { return vhlive::current<WmLists>().parts; }};
const vhlive::Rows<WmPalette> kWmPalettes{[]() -> const std::vector<WmPalette>& { return vhlive::current<WmLists>().palettes; }};
const vhlive::Rows<WmFinish> kWmFinishes{[]() -> const std::vector<WmFinish>& { return vhlive::current<WmLists>().finishes; }};
const char* const kWmNeeds[] = {""};  // which tag asks for which other part is not known: no part has a hint
