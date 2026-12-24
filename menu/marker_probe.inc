// Release test, part "map icons and symbols" (2026-12-22): which of the game's own icons the map draws for places, and our symbols of
// menu/place_icons.h on the screen and in the world. The icons' names come from the game's sprite table; what a name shows, and
// whether it stays small or goes when you zoom out, only a picture tells. Markers are put round you and taken away again.
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
struct MapIcon { const char* what; const char* sprite; const char* proof; };
// proof: "seen" = on markers of the running game; "table" = in its sprite table only; the
// ones with "for" stand in for something the game has no icon of.
constexpr MapIcon kMapIcons[] = {
    {"police", "blip_location_police_station", "table"}, {"prison", "blip_location_prison", "table"}, {"bank", "blip_location_bank", "table"},
    {"hotel", "blip_location_hotel", "table"}, {"harbour", "blip_location_dock", "table"}, {"helipad", "blip_location_helipad", "table"},
    {"hospital", "blip_mission_ambulance", "table, for a hospital"}, {"hospital 2", "blip_status_health", "table, for a hospital"},
    {"hospital 3", "blip_psi_health", "table, for a hospital"}, {"fire station", "blip_emoji_fire", "table, for a fire station"},
    {"town hall", "blip_location_monument", "table, for an office"}, {"sight", "blip_ambient_landmark", "table"},
    {"fuel", "blip_store_gas_station", "seen"}, {"repair", "blip_store_paynspray", "seen"}, {"garage", "blip_garage", "seen"},
    {"car wash", "blip_store_car_wash", "table"}, {"car dealer", "blip_ambient_store_car_showroom", "table"}, {"car rental", "blip_location_car_rental", "seen"},
    {"gun shop", "blip_store_gun", "seen"}, {"clothes", "blip_store_clothes", "seen"}, {"shop", "blip_store_convenience", "seen"},
    {"restaurant", "blip_store_food", "seen"}, {"bar", "blip_store_bar", "seen"}, {"hairdresser", "blip_store_barber", "seen"},
    {"cash machine", "blip_ambient_atm", "seen"}, {"bus stop", "blip_ambient_bus_stop", "seen"}, {"station", "blip_location_train_station", "seen"},
    {"airport", "blip_plane", "table"}, {"parking", "blip_parking", "table"}, {"charging point", "blip_ambient_charge_station", "seen"},
    {"gym", "blip_activity_gym", "table"}, {"arcade", "blip_ambient_arcade", "table"}, {"payday loan", "blip_ambient_store_loans", "table"},
    {"night club", "blip_location_nightclub", "seen"}, {"hideout", "blip_location_gang_hideout", "seen"}, {"a name that is not there", "blip_vinco_no_such_icon", "none: what a wrong name does"}};
constexpr const char* kMapStyles[] = {"blip_style_store", "blip_style_store_priority", "blip_style_objective", "blip_style_activity", "blip_style_safehouse", "blip_style_friendly"};
struct MarkerRun {
    std::vector<int> ids;
    int made = 0, dressed = 0, sheet = 0;  // sheet: 1 all symbols on the screen, 2 symbols in the world
    Vector3 at{};
    ULONGLONG until = 0;                   // the row that leaves the icons standing for a look at the big map
} g_markerRun;
// All words of vh.marker_colour, five in a picture; their numbers stand in marker_colours.h, which the Lua host uses as well.
constexpr size_t kColoursInPicture = 5;
constexpr const char* kMarkerColours[][kColoursInPicture] = {{"red", "light_blue", "orange", "green", "white"}, {"yellow", "purple", "gold", "grey", "pink"}};  // clockwise, neighbours as unlike as can be
std::string markerColourNames(size_t picture) {
    std::string all;
    for (const char* word : kMarkerColours[picture]) all += (all.empty() ? "" : ", ") + std::string(word);
    std::replace(all.begin(), all.end(), '_', ' ');
    return all;
}
void markersAway() {
    for (int id : g_markerRun.ids) g_luaGame.markerGone(id);
    g_markerRun.ids.clear();
}
void markerEnd() { markersAway(), g_markerRun = MarkerRun{}; }
// The I-th of N round you, clockwise from the north; the first one stands nearer, so that it can be told on a map that turns.
Vector3 markerSpot(size_t i, size_t n, float reach) {
    const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(n), r = i ? reach : reach * 0.55f;
    return vec(g_markerRun.at.x + std::sin(a) * r, g_markerRun.at.y + std::cos(a) * r, g_markerRun.at.z);
}
int putIcon(const char* style, const char* sprite, Vector3 at) {
    const int id = g_luaGame.markerMake(at, joaat(style), Entity{});
    if (!id) return 0;
    g_markerRun.ids.push_back(id);
    ++g_markerRun.made;
    if (*sprite && g_luaGame.markerLook(id, lh::Game::Look::icon, joaat(sprite)) && HUD::DOES_BLIP_EXIST(id)) ++g_markerRun.dressed;
    return id;
}
void addMarkers() {
    once("map icons: ready", [] {
        setMenuOpen(false);
        markerEnd();
        g_markerRun.at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        line(fmt("map icons: natives: add %d, sprite %d, colour %d, name %d", nativeExists(kBlipAddForCoords) ? 1 : 0, nativeExists(0xF812ADA38B08B2CDull) ? 1 : 0,
                 nativeExists(0x40E921D099D2C9B5ull) ? 1 : 0, nativeExists(kBlipLabel) ? 1 : 0));
    });
    constexpr size_t all = std::size(kMapIcons), each = 6;
    for (size_t from = 0; from < all; from += each) {
        const size_t n = std::min(each, all - from);
        std::string names;
        for (size_t i = 0; i < n; ++i) names += std::string(i ? ", " : "") + kMapIcons[from + i].what;
        once("map icons: " + names, [from, n] {
            markersAway();
            for (size_t i = 0; i < n; ++i) {
                const MapIcon& m = kMapIcons[from + i];
                const int id = putIcon("blip_style_store", m.sprite, markerSpot(i, n, 45.f));
                line(fmt("map icons: %s: %s %08X (%s): marker %d%s", m.what, m.sprite, joaat(m.sprite), m.proof, id, id && HUD::DOES_BLIP_EXIST(id) ? ", still there with its icon" : ", GONE or not made"));
            }
        });
        wait(1200, "the map shows them");
        shot("map icons clockwise from north, first one nearer: " + names);
    }
    for (const bool wide : {false, true}) {  // one icon in six styles: which of them keeps the picture, near and at the edge
        once("map icons: styles", [wide] {
            markersAway();
            for (size_t i = 0; i < std::size(kMapStyles); ++i)
                line(fmt("map icons: style %s %08X at %s: marker %d", kMapStyles[i], joaat(kMapStyles[i]), wide ? "400 m" : "45 m", putIcon(kMapStyles[i], "blip_location_police_station", markerSpot(i, std::size(kMapStyles), wide ? 400.f : 45.f))));
        });
        wait(1200, "the map shows them");
        shot(std::string("map styles ") + (wide ? "400 m away" : "near") + ", clockwise from north: store, store priority, objective, activity, safehouse, friendly");
    }
    for (size_t picture = 0; picture < std::size(kMarkerColours); ++picture) {
        const std::string words = markerColourNames(picture), what = "Map icons: colours " + words;
        once("map icons: colours " + words, [picture, what] {
            markersAway();
            if (const std::string open = vhmarker::withoutNumber(); !picture && !open.empty())  // those markers keep the colour of their style
                result(FAIL, "Map icons: every colour word has its number", "no number in menu/marker_colours.h: " + open);
            constexpr size_t n = kColoursInPicture;
            size_t taken = 0, known = 0;
            for (size_t i = 0; i < n; ++i) {
                const char* const word = kMarkerColours[picture][i];
                const int id = putIcon("blip_style_store", "blip_location_police_station", markerSpot(i, n, 45.f));
                const uint32_t colour = vhmarker::colourNumber(word);
                const bool ok = id && colour && g_luaGame.markerLook(id, lh::Game::Look::colour, colour);
                taken += ok, known += colour != 0;
                line(fmt("map icons: colour %s %08X: marker %d, %s", word, colour, id, ok ? "taken" : colour ? "NOT taken" : "its number is not known"));
            }
            if (!known) return result(SKIP, what, "the host knows the number of none of these colours yet");
            result(taken == n ? PASS : FAIL, what, fmt("the game took %zu of %zu, %zu are known", taken, n, known));
        });
        wait(1200, "the map shows them");
        shot("map icons in colour, clockwise from north, first one nearer: " + words, [] { return !g_markerRun.ids.empty(); });
    }
    once("map icons: away", [] {
        const std::vector<int> ids = g_markerRun.ids;
        markersAway();
        int left = 0;
        for (int id : ids) left += HUD::DOES_BLIP_EXIST(id) != FALSE;
        result(left ? FAIL : PASS, "Map icons: they go away again", fmt("%d of %zu still there", left, ids.size()));
        result(LOOK, "Map icons: which of them the map draws", "pictures of the small map, six at a time; the log has their names");
        g_markerRun.sheet = 1;
    });
    wait(700, "our own symbols");
    shot("our symbols, all of them");
    once("our symbols: in the world", [] { g_markerRun.sheet = 2; });
    wait(700, "our own symbols in the world");
    shot("our symbols in the world, 15, 40 and 100 m round you");
    once("our symbols: done", [] {
        g_markerRun.sheet = 0;
        result(LOOK, "Our symbols on the screen and in the world", "two pictures");
        markerEnd();
    });
}
// All the map icons round you at once, to look at the big map by hand: pressed again they go, and by themselves after five minutes.
void leaveIcons() {
    if (g_on) return notify("Release test: already running");
    if (!g_markerRun.ids.empty()) return markerEnd(), notify("Map icons: taken away");
    if (!me().valid()) return;
    g_markerRun.at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    constexpr size_t n = std::size(kMapIcons) - 1;  // without the wrong name
    for (size_t i = 0; i < n; ++i) {
        const int id = putIcon("blip_style_store", kMapIcons[i].sprite, markerSpot(i, n, 260.f));
        line(fmt("map icons left standing: number %zu clockwise from north, %s: marker %d", i + 1, kMapIcons[i].what, id));
        // A marker's name is a key of the game's text table: does the map show nothing, or something odd, for one it has not?
        if (id && i == 1) g_luaGame.markerLook(id, lh::Game::Look::label, joaat("CT_CONTACTS"));      // seen as "Contacts"
        if (id && i == 2) g_luaGame.markerLook(id, lh::Game::Look::label, joaat("Vinco test name"));  // what vh.marker_name does with free text
    }
    g_markerRun.until = GetTickCount64() + 300000;
    notify(fmt("Map icons: %zu round you for five minutes. Open the map", g_markerRun.ids.size()));
}
void markerTick() {
    if (g_markerRun.until && GetTickCount64() > g_markerRun.until) markerEnd();
}
// Called by the drawing of the test, also while a picture is taken.
void drawMarkerSheet() {
    const MarkerRun& r = g_markerRun;
    if (!r.sheet) return;
    constexpr uint32_t plates[] = {0xE5484DFF, 0x3B8FE0FF, 0xF28C28FF, 0x2EA66FFF, 0x8B5CF6FF};
    size_t i = 0;
    for (const char* name : vhplace::kIcons) {
        if (r.sheet == 1) {
            const float x = 0.14f + static_cast<float>(i % 10) * 0.08f, y = 0.16f + static_cast<float>(i / 10) * 0.14f;
            vhplace::draw(vhpanels::canvas(), name, x, y, i % 2 ? 0.036f : 0.060f, 0xFFFFFFFF, plates[i % 5]);
            vhtheme::text(name, x, y + 0.038f, 0.015f, kText, 1);
        } else if (i < 24) {
            const float a = 6.2831853f * static_cast<float>(i % 8) / 8.f, reach = i < 8 ? 15.f : i < 16 ? 40.f : 100.f;
            if (const auto on = vhgs::screenPlace(vec(r.at.x + std::sin(a) * reach, r.at.y + std::cos(a) * reach, r.at.z + 3.f))) {
                vhplace::draw(vhpanels::canvas(), name, on.x, on.y, 0.036f, 0xFFFFFFFF, plates[i % 5]);
                vhtheme::text(fmt("%s, %.0f m", name, reach).c_str(), on.x, on.y + 0.022f, 0.015f, kText, 1);
            }
        }
        ++i;
    }
}
