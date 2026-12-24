// Release test, part "streets" (2026-12-22): the names of the roads and of the parts of town (menu/street_names.h) once in the
// game. It walks nowhere: the game answers for any spot of the map, so a grid of 400 m over all towns and districts is asked from where you stand.
// TEMPORARY, goes before the release with the rest of the release test (menu/release_test.h). Included by release_test.inc.
struct StreetRun {
    bool set = false;
    int names = 0, tape = 0;
    int next = 0;  // spot of the grid
    int spots = 0, nodes = 0, named = 0, none = 0;
    std::set<uint32_t> known, unknown;
} g_streetRun;
void streetsEnd() {
    if (!g_streetRun.set) return;
    vhgs::g_streetNames = g_streetRun.names, vhgs::g_compassWidget = g_streetRun.tape;
    g_streetRun = StreetRun{};
}
void addStreets() {
    once("streets: ready", [] {
        g_streetRun = StreetRun{};
        g_streetRun.set = true, g_streetRun.names = vhgs::g_streetNames, g_streetRun.tape = vhgs::g_compassWidget;
        setMenuOpen(false);
        if (!nativeExists(vhstreet::kNative)) result(FAIL, "Street names: the game's answer", "this game has no GET_STREET_NAME_AT_COORD");
    });
    // How much the game writes: 64 bytes of a pattern each, and what of it changed.
    once("streets: how much the game writes", [] {
        if (!nativeExists(vhstreet::kNative)) return;
        alignas(16) uint8_t a[64], b[64];
        memset(a, 0xA5, sizeof(a)), memset(b, 0xA5, sizeof(b));
        PATHFIND::GET_STREET_NAME_AT_COORD(ENTITY::GET_ENTITY_COORDS(me(), FALSE), reinterpret_cast<Any>(a), reinterpret_cast<Any>(b));
        int last[2] = {};
        for (int i = 0; i < 64; ++i) {
            if (a[i] != 0xA5) last[0] = i + 1;
            if (b[i] != 0xA5) last[1] = i + 1;
        }
        result(last[0] <= 8 && last[1] <= 8 ? PASS : FAIL, "Street names: how much the game writes", fmt("%d and %d bytes (4 each expected, there is room for 32)", last[0], last[1]));
    });
    // The nearest road of every spot of the grid that lies in a place of our map: does the table know it.
    add("streets: the roads of the whole map", 90000, [](ULONGLONG) {
        StreetRun& r = g_streetRun;
        if (!nativeExists(vhstreet::kNative)) return true;
        constexpr int kStep = 400, kWest = -10000, kSouth = -8400, kWide = 33, kAll = kWide * 46;  // up to 2800, 9600
        for (int n = 0; n < 12 && r.next < kAll; ++r.next) {
            const float x = static_cast<float>(kWest + r.next % kWide * kStep), y = static_cast<float>(kSouth + r.next / kWide * kStep);
            const int place = vhstreet::placeAround(x, y);
            if (place < 0) continue;
            ++n, ++r.spots;
            alignas(16) float node[8] = {}, heading[8] = {};
            if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(vec(x, y, 0.f), reinterpret_cast<Any>(node), reinterpret_cast<Any>(heading), 1, 3.0f, FALSE) ||
                !std::isfinite(node[0]) || (node[0] == 0.f && node[1] == 0.f)) continue;
            ++r.nodes;
            const Vector3 at = vec(node[0], node[1], node[2]);
            const auto [road, crossing] = vhgs::streetCodesAt(at).value_or(vhgs::StreetCodes{});
            const uint32_t codes[2] = {road, crossing};
            if (!codes[0] && !codes[1]) { ++r.none; continue; }
            r.named += vhstreet::roadName(codes[0] ? codes[0] : codes[1]) != nullptr;
            for (const uint32_t c : codes) {
                if (!c) continue;
                if (vhstreet::roadName(c)) r.known.insert(c);
                else if (r.unknown.insert(c).second && r.unknown.size() <= 60)
                    line(fmt("streets: no name for the code 0x%08X at %.1f %.1f %.1f, %s", c, at.x, at.y, at.z, vhstreet::placeName(place)));
            }
        }
        if (r.next < kAll) return false;
        result(!r.nodes ? SKIP : r.known.empty() ? FAIL : r.unknown.empty() ? PASS : LOOK, "Street names: the whole map",
               fmt("%d places, %d with a road near, %d of them named, %d without a street; %zu different roads known, %zu codes without a name (in the log)", r.spots,
                   r.nodes, r.named, r.none, r.known.size(), r.unknown.size()));
        return true;
    });
    // Whether the game would tell the part of town itself: its zones of a type at a spot. The names of the types are guesses
    // (nobody knows them yet); a wrong one gives an empty list. The list has room for all the 1,024 the game would write.
    once("streets: the game's own zones", [] {
        constexpr uint64_t kZones = 0x5741C9BD35C97D02ull;
        if (!nativeExists(kZones)) return result(SKIP, "Street names: the game's own zones", "the native is not there");
        static uint64_t list[1040];
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        int found = 0;
        for (const char* type : {"state", "states", "county", "counties", "district", "districts", "city", "town", "city_town_rural", "neighborhood", "neighborhoods",
                                 "neighbourhood", "subneighborhood", "subneighborhoods", "region", "regions", "map_region", "map_regions", "zone", "world", "water",
                                 "10_states", "20_counties", "30_districts", "40_city_town_rural", "50_neighborhoods", "90_subneighborhoods", "97_water"}) {
            memset(list, 0, sizeof(list));
            list[0] = 1024;  // a script's list begins with its length
            vh::invoke<void>(kZones, at, static_cast<Hash>(joaat(type)), reinterpret_cast<Any>(list));
            if (!list[1] && list[0] == 1024) continue;
            ++found;
            line(fmt("streets: zones of the type %s: %016llX %016llX %016llX %016llX", type, static_cast<unsigned long long>(list[0]), static_cast<unsigned long long>(list[1]),
                     static_cast<unsigned long long>(list[2]), static_cast<unsigned long long>(list[3])));
        }
        const int place = vhstreet::placeAt(at.x, at.y);
        result(found ? LOOK : SKIP, "Street names: the game's own zones", fmt("%d of 28 guessed types gave something; our map says %s", found, vhstreet::placeName(place) ? vhstreet::placeName(place) : "nothing"));
    });
    static const struct { const char* name; int names, tape; } kLooks[] = {{"alone", 2, 0}, {"compass", 2, 1}};
    for (const auto& look : kLooks) {
        once(std::string("streets: ") + look.name, [look] { vhgs::g_streetNames = look.names, vhgs::g_compassWidget = look.tape; });
        wait(2500, "streets: the line");
        shot(std::string("streets-") + look.name);
        once(std::string("streets: ") + look.name, [look] {
            if (rehearsal()) vhgs::streetRead();  // the line is only drawn, and read, while the game says you play
            const vhstreet::Line& s = vhgs::g_street;
            result(s.any() ? LOOK : FAIL, std::string("Street names: the line, ") + look.name, s.any() ? "\"" + s.top() + "\", \"" + s.below() + "\": is it right, and does it cover nothing of the game" : "it has nothing to show");
        });
    }
    once("streets: as before", streetsEnd);
}
