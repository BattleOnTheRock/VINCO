// Release test, part "callcount" (2026-12-25): which natives the game's own scripts call in every frame, above all in the frames that our two
// ways into a tick (PLAYER_PED_ID, GET_GAME_TIMER) leave out. What the hook draws for a mod, such as the light of a room, was missing in those
// frames: the room went black for a moment. The list stands in the log ("watch: in ... frames") and, complete, in VINCO_Trace.
namespace vhrt {
void addCallCount() {
    // On 2026-12-25 one frame in 17 was left out in the room behind the first, one in five in the flat behind the second.
    struct Spot { const char* name; float x, y, z; };
    static constexpr Spot kSpots[] = {{"in front of a shop", -1320.26f, -1594.33f, 7.15f}, {"in front of a flat", -6767.07f, 834.95f, 5.62f}};
    static bool began = false;
    static int counted = 0;
    once("callcount: begin", [] { counted = 0; });
    for (const Spot& spot : kSpots) {
        add(std::string("callcount: ") + spot.name, 9000, [&spot](ULONGLONG t) {
            const Vector3 at = vec(spot.x, spot.y, spot.z);
            if (t == 0) began = false, STREAMING::REQUEST_COLLISION_AT_COORD(at), ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), vec(at.x, at.y, at.z + 1.1f), FALSE, FALSE, FALSE, 0.f), ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
            if (t < 3000 || (t < 8000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
            ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
            return true;
        });
        add(std::string("callcount: twenty seconds ") + spot.name, 45000, [&spot](ULONGLONG t) {
            if (t < 2000) return false;
            char said[200] = {};
            if (!began) {
                vhTraceCount(20, said, sizeof said);
                began = true, counted += vhTraceActive() != 0;
                line(std::string("callcount: ") + spot.name + ": " + said);
                return false;
            }
            if (vhTraceActive() && t < 40000) return false;
            if (vhTraceActive()) vhTraceStop(said, sizeof said);
            return true;
        });
    }
    once("callcount: end", [] {
        const int all = static_cast<int>(std::size(kSpots));
        line(fmt("measure: M%d %s counted at %d of %d places, see the lines \"watch: in ... frames\"", g_round.now ? g_round.now : 84, counted == all ? "yes" : "open", counted, all));
        // A result too: until 2026-12-26 the part said nothing of itself, so the end of a run did not name it and its round was written down
        // as "skipped" although it had counted. What the list says is for a person to read: never a pass.
        result(counted ? LOOK : SKIP, "Call count: the natives of the game's own scripts", counted ? fmt("counted at %d of %d places: the lines \"watch: in ... frames\" in the log", counted, all) : "not run: the counting could not begin at either place");
        g_menuHow = counted == all ? "answered" : counted ? "unclear" : "skipped";
    });
}
}  // namespace vhrt
