// Fire modes for the gun in your hand: automatic as the game has it, bursts of three, single shots. Which gun: firemode_core.h; the shots
// are counted by the hook in every frame of the game (limitShots, hook/shots.h). Included by extra_rows.inc, inside vhx. In testing.
// The game's own trigger is shut for the frame, nothing else: ammunition, recoil, sound and reloading are the game's, aiming too.
bool g_fireModes = false, g_fireInMissions = false;
vinco::firemode::Memory g_fireMemory;
KeptFile g_fireFile;
bool g_fireLimited = false;
void fireRead() {
    g_fireFile.read(menuFile(L"VINCO_FireModes.ini"), [](std::string_view l) { g_fireMemory.line(l); });
}
bool firesOn(uint32_t gun) {  // it goes on as long as the trigger is held
    static unsigned listed = 0;
    static uint32_t text = 0;
    namespace goods = vinco::goods;
    if (!gun || !goods::list()) return false;
    if (listed != goods::version() || !text) {
        listed = goods::version();
        std::vector<vinco::firemode::Gun> guns;
        for (const auto& w : vinco::arms::kWeapons)
            guns.push_back({w.shelf == vinco::arms::Shelf::smgs || w.shelf == vinco::arms::Shelf::machineGuns, goods::list()->label(w.item, goods::label::fireMode)});
        text = vinco::firemode::automaticText(guns);
        static uint32_t said = 1;
        if (std::exchange(said, text) != text) {
            char b[120];
            snprintf(b, sizeof b, "VINCO: fire modes: the game's text for an automatic gun is 0x%08X%s", text, text ? "" : " (not certain: no gun has modes)");
            logLine(b);
        }
    }
    return text && goods::list()->label(gun, goods::label::fireMode) == text;
}
bool fireCan() { return vinco::has(&VincoHook::limitShots); }
VincoShots fireLimit(int most) {  // 0 ends it
    VincoShots s = {};
    if (!fireCan()) return s;
    const Ped p = me();
    const VincoRef you = {p.a, p.b};
    const bool good = vinco::hook->limitShots(&you, most, 1, 700, &s) != 0;
    g_fireLimited = good && most > 0;
    static bool told = false;
    if (!good && most && !std::exchange(told, true)) logLine("VINCO: fire modes: the hook refuses, the guns fire as always");
    return s;
}
const char* fireRests() {  // why the gun fires as always just now, or null
    const Ped p = me();
    if (!p.valid() || ENTITY::IS_ENTITY_DEAD(p) || !host::playing()) return "not now";
    if (myVehicle().valid()) return "not in a vehicle";
    if (!g_fireInMissions && vhgs::missionRuns() != 0) return "not in a mission";
    return nullptr;
}
void fireTick() {
    if (!g_fireModes) {
        if (g_fireLimited) fireLimit(0);
        return;
    }
    if (g_open || fireRests()) return g_fireLimited ? void(fireLimit(0)) : void();
    static bool read = false;
    if (!std::exchange(read, true)) fireRead();
    vhgs::weaponRead();
    const uint32_t gun = vhgs::g_wp.info ? vhgs::g_wp.key : 0;
    const int most = gun ? shotsOf(g_fireMemory.of(gun)) : 0;
    if (most && firesOn(gun)) fireLimit(most);
    else if (g_fireLimited) fireLimit(0);
}
void fireNext() {
    if (!fireCan()) return notify("Fire modes: VINCOHook is older than the menu, copy both");
    if (!g_fireModes) return notify("Fire modes: switch them on first");
    if (const char* why = fireRests()) return notify(std::string("Fire modes: ") + why);
    fireRead();
    vhgs::g_wp.at = 0, vhgs::weaponRead();
    if (!vhgs::g_wp.info) return notify("Fire modes: no gun in your hand");
    if (!firesOn(vhgs::g_wp.key)) return notify(vhgs::g_wp.name + ": one shot a pull, nothing to switch");
    const auto mode = nextOf(g_fireMemory.of(vhgs::g_wp.key));
    g_fireMemory.set(vhgs::g_wp.key, mode);
    if (!g_fireFile.write(menuFile(L"VINCO_FireModes.ini"), g_fireMemory.text())) logLine("VINCO: VINCO_FireModes.ini could not be written");
    notify(vhgs::g_wp.name + ": " + vinco::firemode::kTitles[static_cast<int>(mode)]);
    fireTick();
}
