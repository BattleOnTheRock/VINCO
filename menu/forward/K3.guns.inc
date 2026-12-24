// What the weapon widget and the weapon studio say about a gun: the game's own words for class, calibre and fire mode, in the player's
// language. The rounds of the magazine are asked for the gun in the hand. The first row is the example the widget shows on its page.
struct GunInfo { uint32_t key; const char *cls, *calibre, *mode; };
struct GunLists {
    std::vector<GunInfo> guns;
    void fill() {
        namespace goods = vinco::goods;
        guns.push_back({goods::joaat("weaponspec_pistol_service_default"), "Pistol", "9 mm", "Semi-automatic"});
        for (const uint32_t weapon : goods::weapons()) {
            if (!goods::list()->label(weapon, goods::label::calibre)) continue;  // a blade, a ball: nothing to count
            // The words themselves may come later or never: it is a gun all the same, and its rounds are counted.
            const auto word = [weapon](uint32_t label) { return vhlive::kept(goods::said(weapon, label)); };
            guns.push_back({weapon, word(goods::label::cls), word(goods::label::calibre), word(goods::label::fireMode)});
        }
    }
};
// Whoever shows a gun keeps the pointer as long as it is in the hand, so these rows stay for good: a few lists of 60 rows in a session.
const vhlive::Rows<GunInfo> kGunInfo{[]() -> const std::vector<GunInfo>& {
    static std::deque<GunLists> all;
    static unsigned made = 0;
    if (const unsigned is = vinco::goods::version(); all.empty() || is != made) made = is, all.emplace_back(), all.back().fill();
    return all.back().guns;
}};
