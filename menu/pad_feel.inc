// The light bar and the triggers of a DualSense: what goes on, five times a second, to the hook, which talks to the pad (hook/pad_feel.h).
// What for what: pad_feel_core.h. Nobody has tried it on a pad yet [Lab]. Included by extra_rows.inc, inside vhx. Nothing here touches what you
// press, and nothing is asked of the game while both switches are off.
bool g_padLight = false, g_padTriggers = false, g_padWanted = true, g_padHurt = true, g_padEmpty = true;
int g_padColour = 0, g_padBright = 1, g_padPedals = 2, g_padGun = 2;
struct PadColour { const char* name; uint32_t rgb; };
constexpr PadColour kPadColours[] = {{"Mint", 0x32DCA0}, {"White", 0xFFFFFF}, {"Blue", 0x2060FF}, {"Turquoise", 0x00D0D0}, {"Green", 0x20FF20}, {"Yellow", 0xFFC800}, {"Orange", 0xFF6000}, {"Pink", 0xFF30A0}, {"Violet", 0x8030FF}};
std::vector<std::string> padColourNames() {
    std::vector<std::string> out;
    for (const PadColour& c : kPadColours) out.push_back(c.name);
    return out;
}
const std::shared_ptr<std::string> g_padText = std::make_shared<std::string>("Off");
VincoPadState g_padSays = {};
vinco::padfeel::Wish padWish() {
    constexpr int kBright[] = {25, 50, 100}, kStrong[] = {0, 25, 50, 100};
    const auto of = [](const auto& list, int i) { return list[std::clamp(i, 0, static_cast<int>(std::size(list)) - 1)]; };
    vinco::padfeel::Wish w;
    w.light = g_padLight, w.triggers = g_padTriggers, w.wanted = g_padWanted, w.hurt = g_padHurt, w.empty = g_padEmpty;
    w.colour = of(kPadColours, g_padColour).rgb, w.brightness = of(kBright, g_padBright), w.pedals = of(kStrong, g_padPedals), w.gun = of(kStrong, g_padGun);
    return w;
}
vinco::padfeel::Now padNow() {
    vinco::padfeel::Now n;
    const Ped p = me();
    n.playing = p.valid() && !g_open && host::playing() && !ENTITY::IS_ENTITY_DEAD(p);
    if (!n.playing) return n;
    if (g_padLight) {
        n.stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
        const int most = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
        if (most > 0) n.health = static_cast<float>(ENTITY::GET_ENTITY_HEALTH(p)) / static_cast<float>(most);
    }
    if (!g_padTriggers) return n;
    if (myVehicle().valid()) return n.driving = !ridingAlong(), n;
    vhgs::weaponRead();
    n.armed = vhgs::g_wp.info != nullptr, n.rounds = vhgs::g_wp.reloading ? -1 : vhgs::g_wp.clip;
    return n;
}
void padTick() {
    static bool on = false;
    static ULONGLONG next = 0;
    const bool can = vinco::has(&VincoHook::padFeel), want = g_labsEnabled && (g_padLight || g_padTriggers);
    if (!want) {
        if (std::exchange(on, false) && can) vinco::hook->padFeel(nullptr, 0, &g_padSays), *g_padText = "Off";
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 200, on = true;
    if (can) {
        const VincoPadFeel feel = choose(padWish(), padNow(), now);
        vinco::hook->padFeel(&feel, 1500, &g_padSays);
    }
    using vinco::padfeel::Why;
    const Why w = vinco::padfeel::why(g_padSays, can && g_padSays.light != VINCO_PAD_BLIND);
    *g_padText = w == Why::works ? (g_padSays.wired ? "DualSense by cable" : "DualSense by Bluetooth") : w == Why::none ? "No pad the layer has open" : w == Why::other ? "Another pad: it has neither"
               : w == Why::half ? (g_padSays.light < 0 ? "Triggers only: the light is refused" : "Light only: the triggers are refused") : w == Why::layer ? "The layer does it itself" : w == Why::refused ? "The pad or its connection refuses"
               : can ? "Not with this layer" : "VINCOHook is older than the menu";
}
MenuRow padSaysRow() {
    MenuRow row = captioned("DualSense: what the pad says");
    row.read.live = g_padText;
    return row;
}
