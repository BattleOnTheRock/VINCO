// Release test, part "maplist" (2026-12-27): the game's own list of map groups, read once and written into the log. Asking for a part of the
// map did nothing in 26 of 26 tries: the game takes a request only for a key that stands in this list with at least one map. Reads only.
// The layout was read in the program, not yet seen in the game: whatever does not look like it ends the part with "open".
namespace vhrt {
void addMapList() {
    once("maplist: the game's list of map groups", [] {
        constexpr uint32_t kCount = 0x9DF7928, kWhere = 0x9DF7930;  // for this build of the game only
        constexpr uint32_t kMost = 65536;
        constexpr uint64_t kGroup = 0x210;
        uint32_t groups = 0;
        uint64_t where = 0;
        const bool read = vhgs::ready() && vhgs::rd(vhgs::at(kCount), groups) && vhgs::rd(vhgs::at(kWhere), where);
        const bool sane = read && groups > 0 && groups <= kMost && (groups & (groups - 1)) == 0 && where > 0xFFFF && where < 0x7FFFFFFF0000ull && (where & 7) == 0;
        line(fmt("maplist: %u groups at 0x%llX, %s", groups, static_cast<unsigned long long>(where), sane ? "read on" : "that is not the list"));
        int taken = 0, withMaps = 0, on = 0, bad = 0;
        std::array<uint8_t, kGroup> g{};
        std::string row;
        for (uint32_t i = 0; sane && i < groups && !bad; ++i) {
            if (!vhgs::rd(where + i * kGroup, g)) { ++bad; break; }
            for (int s = 0; s < 16; ++s) {
                if (g[s] & 0x80) continue;  // an empty place
                const uint8_t* const p = g.data() + 0x10 + s * 0x20;
                uint64_t key = 0;
                uint32_t maps = 0;
                std::memcpy(&key, p, sizeof key), std::memcpy(&maps, p + 0x0C, sizeof maps);
                const unsigned state = p[0x18];
                ++taken;
                if (!maps) continue;
                ++withMaps, on += state != 3;
                row += fmt("%016llX,%u,%u ", static_cast<unsigned long long>(key), maps, state);
                if (row.size() > 700) line("maplist|" + std::exchange(row, {}));
            }
        }
        if (!row.empty()) line("maplist|" + row);
        const bool good = sane && !bad && withMaps > 0;
        const std::string all = fmt("%d places taken, %d with maps, %d of them on%s", taken, withMaps, on, bad ? ", a read failed" : "");
        line(fmt("measure: M%d %s ", g_round.now ? g_round.now : 489, good ? "yes" : "open") + all);
        result(good ? LOOK : SKIP, "Map groups: the game's own list", all + ": the lines \"maplist|key,maps,state\" (3 = off)");
        g_menuHow = good ? "answered" : "unclear";
    });
}
}  // namespace vhrt
