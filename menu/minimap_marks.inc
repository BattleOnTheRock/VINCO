// What the menu's own minimap (minimap_widget.inc) takes from other parts: the markers of the mods, the scan of the cars, and places where
// we know whether there is water. Included by menu.cpp after platform_pages.inc and map_names.inc, whose lists these are, and mod_library.inc.
namespace vhgs {
void nearbyCarsShared(float radius, int max, std::vector<Entity>* out) { g_luaGame.nearbyVehicles(radius, max, out); }

// The game's icon of a marker as one of our symbols (place_icons.h), by the name mods use for it.
const char* mapSymbol(uint32_t icon) {
    static constexpr struct { const char *name, *symbol; } symbolOf[] = {
        {"BLIP_LOCATION_POLICE_STATION", "shield"}, {"BLIP_LOCATION_PRISON", "bars"}, {"BLIP_LOCATION_BANK", "bank"}, {"BLIP_LOCATION_HOTEL", "bed"}, {"BLIP_LOCATION_NIGHTCLUB", "note"},
        {"BLIP_LOCATION_TRAIN_STATION", "train"}, {"BLIP_LOCATION_HELIPAD", "helicopter"}, {"BLIP_LOCATION_DOCK", "boat"}, {"BLIP_LOCATION_CAR_RENTAL", "car"}, {"BLIP_LOCATION_MONUMENT", "star"},
        {"BLIP_LOCATION_GANG_HIDEOUT", "mask"}, {"BLIP_MISSION_AMBULANCE", "cross"}, {"BLIP_EMOJI_FIRE", "flame"}, {"BLIP_STORE_GAS_STATION", "pump"}, {"BLIP_STORE_CAR_WASH", "drop"},
        {"BLIP_STORE_PAYNSPRAY", "wrench"}, {"BLIP_STORE_GUN", "gun"}, {"BLIP_STORE_GUN_RANGE", "target"}, {"BLIP_STORE_CLOTHES", "shirt"}, {"BLIP_STORE_CONVENIENCE", "bag"},
        {"BLIP_STORE_FOOD", "fork"}, {"BLIP_STORE_BAR", "glass"}, {"BLIP_STORE_BARBER", "scissors"}, {"BLIP_STORE_TATTOO", "needle"}, {"BLIP_STORE_ELECTRONICS", "screen"}, {"BLIP_STORE_PAWN", "gem"},
        {"BLIP_ACTIVITY_GYM", "dumbbell"}, {"BLIP_AMBIENT_ATM", "card"}, {"BLIP_AMBIENT_STORE_LOANS", "coins"}, {"BLIP_AMBIENT_STORE_CAR_SHOWROOM", "car"}, {"BLIP_AMBIENT_CHARGE_STATION", "bolt"},
        {"BLIP_AMBIENT_BUS_STOP", "bus"}, {"BLIP_AMBIENT_ARCADE", "ticket"}, {"BLIP_AMBIENT_LANDMARK", "signpost"}, {"BLIP_PARKING", "parking"}, {"BLIP_GARAGE", "garage"}, {"BLIP_PLANE", "plane"}};
    static const std::map<uint32_t, const char*> by = [] {
        std::map<uint32_t, const char*> m;
        for (const auto& k : symbolOf) m[static_cast<uint32_t>(joaat(k.name))] = k.symbol;
        return m;
    }();
    const auto it = by.find(icon);
    return it == by.end() ? nullptr : it->second;
}
uint32_t mapColour(uint32_t modifier) {
    static constexpr struct { const char* word; uint32_t ink; } inkOf[] = {
        {"red", 0xF0525AFF}, {"green", 0x4FBF7BFF}, {"light_blue", 0x5CB8F2FF}, {"yellow", 0xF5CE42FF}, {"gold", 0xD9A441FF},
        {"orange", 0xF28C28FF}, {"purple", 0x9B6BE8FF}, {"pink", 0xE05297FF}, {"white", 0xF2F5F8FF}, {"grey", 0x9AA5B4FF}};
    for (const auto& k : inkOf) if (modifier && modifier == vhmarker::colourNumber(k.word)) return k.ink;
    return 0;
}
void minimapThings(std::vector<MapThing>* out) {
    for (const LuaMarker& l : g_luaMarkers) {
        if (!l.on.valid() && l.at.x == 0.f && l.at.y == 0.f) continue;
        MapThing t;
        t.key = 0x8000000000000000ull | static_cast<uint32_t>(l.id), t.on = l.on, t.at.read = {l.at.x, l.at.y}, t.z = l.at.z;
        t.sign.what = mm::MARK, t.sign.colour = mapColour(l.modifier), t.sign.icon = mapSymbol(l.icon);
        t.sign.stays = l.own;  // yours: it may wait at the edge
        out->push_back(std::move(t));
    }
}
// From the pack of map names that ships with the menu: large waters by the point their name stands at, and as many streets. None: no pack.
void minimapWaters(std::vector<std::pair<mm::Spot, bool>>* out) {
    std::string text;
    if (filecore::readWhole(dataFolder() / L"mapnames" / L"10-leonida.tsv", text, 4000000) != filecore::Read::done) return;
    std::vector<std::pair<mm::Spot, bool>> wet, dry;
    for (const vhmaplabels::Row& r : vhmaplabels::readPack(text)) {
        if (r.kind == vhmaplabels::WATER && r.size <= 4) wet.push_back({{r.x, r.y}, true});
        else if (r.kind == vhmaplabels::STREET) dry.push_back({{r.x, r.y}, false});
    }
    out->insert(out->end(), wet.begin(), wet.end());
    const size_t step = std::max<size_t>(1, dry.size() / 60);
    for (size_t i = 0; i < dry.size(); i += step) out->push_back(dry[i]);
}
}  // namespace vhgs
