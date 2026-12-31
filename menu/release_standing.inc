// Release test, part "standing" (2026-12-26): does what you spawn stand on the ground? Seven things, each through the library's own function
// (spawnLibraryRecord), once on level ground and once with a slope before you. The gap under each is measured one and three seconds after it is
// there; then there is a picture from the side, and it goes again. At most five minutes. The rules: set_down_core.h, what is done: set_down.inc,
// whose own lines in the log begin with "set down". Models: VINCO_BaseCatalog.tsv. Included by release_test.inc after release_showcase.inc, whose
// camera it uses.
namespace vhrt {
struct StandModel { const char* name; int page; const char* list; uint64_t key; vhdown::Kind kind; };
const StandModel kStand[] = {
    {"a car", VEHICLE_HANGAR_P, "vehicle", 0x17E47FD641C94862ull, vhdown::Kind::car},              // sultan
    {"a big vehicle", VEHICLE_HANGAR_P, "vehicle", 0xEFBDE46D13A6E565ull, vhdown::Kind::car},      // boxville
    {"a person", NPC_LIBRARY_P, "ped", 0x7CA631FEDD1F9B70ull, vhdown::Kind::person},               // a_f_m_aa_touristhigh_mixed_mixed_high_00
    {"a small animal", ANIMAL_LIBRARY_P, "animal", 0x9F0F8BC9AA7474B5ull, vhdown::Kind::animal},   // crm_cat_feral_m_00
    {"a big animal", ANIMAL_LIBRARY_P, "animal", 0x3221ACA0CDC1F58Dull, vhdown::Kind::animal},     // crm_horse_generic_m_00
    {"a small thing", PROP_LIBRARY_P, "object", 0xA96A198DA252988Full, vhdown::Kind::thing},       // prop_am_box_cardboard_01a
    {"a big thing", PROP_LIBRARY_P, "object", 0x562D22A2B2A59D6Aull, vhdown::Kind::thing}};        // prop_am_dumpster_01a
constexpr ULONGLONG kStandMost = 255000;  // ms: nothing new begins after it, the longest one takes about half a minute
struct Standing {
    bool on = false, gotIn = false, hillFound = false;
    int page = -1, record = -1;               // "Spawn the last one again" stays yours
    ULONGLONG began = 0, madeAt = 0;
    Entity was, thing;                        // the last one on the list before; the one that is looked at
    Vector3 hill{};
    float hillTurn = 0.f, steep = 0.f;
    int down = 0, hangs = 0, left = 0;
} g_stand;
void standingEnd() {  // however the run ends
    if (!g_stand.on) return;
    g_stand.on = false;
    topicCamOff();
    clearAway(g_stand.thing);
    g_lastSpawnPage = g_stand.page, g_lastSpawnRecord = g_stand.record, g_lastSpawnGotIn = g_stand.gotIn;
}
int standRecord(const StandModel& m) {
    auto& records = libraryRecords(m.page);
    if (records.empty() && g_catalogLogger) records = g_catalogLogger->Snapshot(m.list);  // filled only once the library was open
    for (size_t i = 0; i < records.size(); ++i) if (records[i].model_id_kind == "spawn_key64" && parseModelKey(records[i].model_hash) == m.key) return static_cast<int>(i);
    return -1;
}
// How far its lowest point is over the ground below its middle, and for a vehicle the same at its four corners.
struct Gap { float middle = NAN, game = NAN, least = NAN, most = NAN, reach = 0.f; int beyond = 0; };
Gap gapUnder(const StandModel& m, const Entity& e) {
    Gap g;
    const Vector3 at = whereIs(e);
    const vhdown::Model model = vhdown::modelSize(m.key);
    const vhdown::Reach reach = vhdown::reachOf(m.kind, model.size);
    g.reach = reach.down;
    float z = 0.f;
    if (groundUnder(vec(at.x, at.y, at.z + 0.1f), &z) && z != 0.f) g.middle = at.z - z - reach.down;
    if (const float says = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(e, FALSE); std::isfinite(says) && says != 0.f) g.game = says - reach.down;
    if (!vhdown::vehicle(m.kind)) return g;
    for (const float side : {-0.8f, 0.8f})
        for (const float end : {-0.7f, 0.7f}) {
            const Vector3 p = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(e, vec(model.wide * side, model.longer * end, -reach.down));
            if (!groundUnder(vec(p.x, p.y, p.z + 1.2f), &z) || z == 0.f) continue;
            const float gap = p.z - z;
            if (gap > 2.f) { ++g.beyond; continue; }  // past the edge of a roof or a ramp: what is read there lies far below
            if (!(g.least <= gap)) g.least = gap;
            if (!(g.most >= gap)) g.most = gap;
        }
    return g;
}
std::string gapSays(const Gap& g) {
    const auto cm = [](float v) { return std::isfinite(v) ? fmt("%.0f cm", v * 100.f) : std::string("not known"); };
    return cm(g.middle) + " (the game's own number " + cm(g.game) + ")" + (std::isfinite(g.most) ? ", corners " + cm(g.least) + " to " + cm(g.most) : "") + (g.beyond ? fmt(", %d corner past an edge", g.beyond) : std::string());
}
void addStandOne(const StandModel& m, bool hill) {
    const std::string name = std::string("standing: ") + m.name + (hill ? ", on a slope" : ", on level ground");
    static Gap first, second;
    static Vector3 stood;
    add(name, 30000, [&m, hill, name](ULONGLONG t) {
        Standing& s = g_stand;
        const auto leave = [&](const std::string& why) { return ++s.left, result(SKIP, name, why), true; };
        if (t == 0) {
            clearAway(s.thing);
            if (hill && !s.hillFound) return leave("no slope was found near");
            if (clockNow() - s.began > kStandMost) return leave("no time left for it");
            const int record = standRecord(m);
            if (record < 0) return leave("the library does not have this model");
            if (!g_libraryPeds.empty()) return leave("something of yours was still on its way");
            s.was = g_spawned.empty() ? Entity{} : g_spawned.back().e, s.madeAt = 0;
            stood = here();
            spawnLibraryRecord(m.page, record);
        }
        if (!s.thing.valid()) {
            if (!g_spawned.empty() && !(g_spawned.back().e == s.was)) s.thing = g_spawned.back().e, s.madeAt = clockNow();
            else if (g_libraryPeds.empty() || t > 24000) return leave("the game did not give it (log)");
            return false;
        }
        if (!there(s.thing)) return ++s.left, result(LOOK, name, "it went away before it was measured (log)"), true;
        const ULONGLONG since = clockNow() - s.madeAt;
        if (since < 1000) return false;
        if (!g_phase) g_phase = 1, first = gapUnder(m, s.thing);
        if (since < 3000) return false;
        second = gapUnder(m, s.thing);
        const bool known = std::isfinite(first.middle) && std::isfinite(second.middle);
        const auto good = [&](const Gap& g) { return g.beyond < 2 && vhdown::looksDown(m.kind, g.middle) && (!std::isfinite(g.most) || (g.least > -0.3f && g.most < 0.4f)); };
        const bool down = known && good(first) && good(second), fell = known && m.kind == vhdown::Kind::thing && second.middle < -0.15f;
        ++(down ? s.down : known && !fell ? s.hangs : s.left);
        const Vector3 now = whereIs(s.thing);
        result(down ? PASS : known && !fell ? FAIL : LOOK, name, "under it after 1 s: " + gapSays(first) + "; after 3 s: " + gapSays(second) + fmt("; its model reaches %.2f m down; it stands %.1f m from you, %.2f m %s your middle", second.reach,
               distanceBetween(now, stood), std::fabs(now.z - stood.z), now.z < stood.z ? "under" : "over") + (fell ? "; it lies lower than a standing one: tipped over?" : ""));
        const vhdown::Model model = vhdown::modelSize(m.key);
        const float size = std::max({0.5f, model.longer, model.wide, second.reach});
        lookFrom(now, ENTITY::GET_ENTITY_HEADING(s.thing) + kQuarterTurn, 1.5f + size * 2.2f, 0.3f + size * 0.25f, 0.f, 50.f, size + 0.2f);
        return true;
    });
    wait(300, "standing: the camera");
    shot(std::string("standing-") + m.name + (hill ? "-slope" : "-level"), [] { return there(g_stand.thing); });
    once("standing: it goes", [] { topicCamOff(), clearAway(g_stand.thing); });
}
// A slope of 9 to 22 degrees near the test ground: open sky, even for six metres uphill, nothing in the way. You look up it.
bool slopeAt(float x, float y, float turn, float like, Vector3* at, float* steep) {
    const Hit down = ray(vec(x, y, like + 25.f), vec(x, y, like - 25.f));
    if (!down.any || down.what.valid()) return false;
    const float z0 = like + 25.f - down.dist, sx = -std::sin(turn), sy = std::cos(turn);
    float z[4] = {z0}, left = 0.f, right = 0.f;
    const auto ground = [&](float ahead, float aside, float* out) { return groundUnder(vec(x + sx * ahead + sy * aside, y + sy * ahead - sx * aside, z0 + 4.f), out) && *out != 0.f; };
    for (int i = 1; i < 4; ++i) if (!ground(static_cast<float>(i) * 2.f, 0.f, &z[i])) return false;
    if (!ground(4.f, -1.f, &left) || !ground(4.f, 1.f, &right) || std::fabs(left - right) > 0.3f) return false;
    const float each = (z[3] - z[0]) / 3.f;
    if (each < 0.32f || each > 0.8f || std::fabs(z[1] - z[0] - each) > 0.15f || std::fabs(z[2] - z[1] - each) > 0.15f) return false;
    if (waterAbove(x, y, z0, nullptr) || ray(vec(x, y, z0 + 1.f), vec(x + sx * 7.f, y + sy * 7.f, z[3] + 1.4f)).any) return false;
    return *at = vec(x, y, z0 + 1.f), *steep = each / 2.f, true;
}
void addStanding() {
    if (rehearsal()) return once("standing", [] { result(SKIP, "Standing on the ground", "only in the game"); });
    once("standing: begin", [] {
        g_stand = {};
        g_stand.on = true, g_stand.page = g_lastSpawnPage, g_stand.record = g_lastSpawnRecord, g_stand.gotIn = g_lastSpawnGotIn, g_stand.began = clockNow();
        setMenuOpen(false);
    });
    for (const StandModel& m : kStand) addStandOne(m, false);
    add("standing: a slope near", 20000, [](ULONGLONG t) {
        static int at = 0;
        if (t == 0) at = 0;
        const Vector3 mine = here();
        for (int n = 0; n < 12 && at < 11 * 16 * 8; ++n, ++at) {  // eleven rings, sixteen places on each, eight ways to look
            const float r = 8.f + static_cast<float>(at / 128) * 6.f, a = 0.3926991f * static_cast<float>(at / 8 % 16), turn = 0.7853982f * static_cast<float>(at % 8);
            if (!slopeAt(mine.x + std::cos(a) * r, mine.y + std::sin(a) * r, turn, mine.z, &g_stand.hill, &g_stand.steep)) continue;
            g_stand.hillFound = true, g_stand.hillTurn = turn;
            line(fmt("standing: a slope of %.0f degrees at %.1f %.1f %.1f", std::atan(g_stand.steep) * 57.2957795f, g_stand.hill.x, g_stand.hill.y, g_stand.hill.z));
            return true;
        }
        if (at < 11 * 16 * 8) return false;
        return line("standing: no slope within 68 m"), true;
    });
    add("standing: to the slope", 14000, [](ULONGLONG t) {
        if (!g_stand.hillFound) return true;
        holdAt(g_stand.hill);
        if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        ENTITY::SET_ENTITY_HEADING(me(), g_stand.hillTurn);
        return true;
    });
    for (const StandModel& m : kStand) addStandOne(m, true);
    once("standing: end", [] {
        const Standing s = g_stand;
        standingEnd();
        const char* const answer = s.hangs ? "no" : s.down > s.left ? "yes" : "open";
        line(fmt("measure: M%d %s %d of %d stand on the ground, %d hang or are in it, %d not measured; see the results \"standing: ...\" and the lines \"set down\"", g_round.now ? g_round.now : 383, answer, s.down,
                 static_cast<int>(std::size(kStand)) * 2, s.hangs, s.left));
        g_menuHow = s.hangs || s.down > s.left ? "answered" : s.down ? "unclear" : "skipped";
    });
}
}  // namespace vhrt
