// The release test looks at the save protection and at the states of the mods' stores. It never loads and never saves: whether a load is
// recognised can only be read off one that you have made yourself since the start. Pulled in by release_test.inc after release_money.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
void addSaves() {
    once("saves: protection", [] {
        std::string gone;
        int rows = 0;
        for (const vhsave::Stays& s : vhsave::kStays) {
            bool there = false;
            for (const MenuSheet& page : g_book.sheets)
                for (const MenuRow& row : page.rows) there = there || (row.stands.page < 0 && vhsave::fits(s.row, vhui::stripLab(row.caption)) && (row.onOff.at || row.button.run));
            ++rows;
            if (!there) gone += (gone.empty() ? "" : ", ") + std::string(s.row);
        }
        result(gone.empty() ? PASS : FAIL, "Save protection: every row of its list is in the menu", gone.empty() ? std::to_string(rows) + " rows" : gone);
        // The protection rests while this test runs, or the test could not book a dollar: so its answer is asked for, and no row is run.
        const char* const kLevel = "System" VH_IN "Save protection";
        const bool turned = press(kLevel, vhsave::Guard::LOCKED);
        vhsave::Guard as;
        as.level = vhsaves::g_level;
        const MenuRow* const max = rowOf("Vitals" VH_IN "Training level" VH_IN "MAX");
        const bool shut = turned && max && vhsaves::staysOf(PLAYER_P, *max) && as.say() == vhsave::Guard::SHUT;
        putBack(kLevel);
        rowResult(shut ? PASS : FAIL, kLevel, shut ? "on Locked a row that stays in the save is refused" : !turned ? "the row is not there" : "not refused");
        if (rehearsal()) return result(SKIP, "Saves", "the rest only in the game");
        // Which layer this is and what of it was found: for layers and systems nobody has tried yet. Names only, no paths.
        const LayerKeys keys = vhlayers::keyFile();
        std::error_code none;
        const bool keysThere = std::filesystem::exists(keys.file, none);
        const auto roots = vhlayers::saveRoots();
        line("layer: " + vhlayers::text() + ", data folders " + std::to_string(roots.size()) + ", keys from " + keys.file.filename().u8string() + (keys.named ? " (named by the layer)" : "") + (keysThere ? "" : " (not there)"));
        result(vhlayers::running().known ? PASS : LOOK, "Layer: its program is known", vhlayers::text());
        result(roots.empty() ? FAIL : PASS, "Layer: its data folder was found", std::to_string(roots.size()) + " found");
        result(keysThere ? PASS : LOOK, "Layer: its key file was found", keys.file.filename().u8string());
        const std::filesystem::path saves = vinco::ledger::savesFolder();
        vhsave::Slots slots;
        const bool listed = !saves.empty() && vhsave::listSaves(saves, slots);
        result(listed && !slots.empty() ? PASS : FAIL, "Saves: the game's saves can be listed", listed ? std::to_string(slots.size()) + " saves" : "their folder was not found");
        std::string kept;
        for (const auto& [slot, stamp] : slots) kept += (kept.empty() ? "" : ", ") + vhsave::slotWords(slot);
        line("saves: there are " + kept);
    });
    if (rehearsal()) return;
    once("saves: states", [] {
        const vhsave::Keeper& k = vhsaves::g_keeper;
        const char* const kFollow = "System" VH_IN "Mods follow your saves";
        const MenuRow* const follow = rowOf(kFollow);  // looked at only: switched off and on it would lose sight of the save
        rowResult(follow && follow->onOff.at ? PASS : FAIL, kFollow, vhsaves::g_keeper.words());
        if (!vhsaves::g_statesOn) return result(SKIP, "Mods follow your saves", "the row is off");
        result(k.ready() ? PASS : FAIL, "Mods follow your saves: their folder can be written", vhsaves::g_keeper.words());
        size_t whole = 0, placed = 0;
        for (const vhsave::State& s : k.book().states) if (!s.left) whole += s.at.whole(), placed += !s.stamp.empty();
        if (!whole) result(SKIP, "Mods follow your saves: a save of the game was noticed", "play until the game has saved once, then run this again");
        else result(placed ? PASS : FAIL, "Mods follow your saves: a save of the game was noticed", std::to_string(whole) + " states with clock and money, " + std::to_string(placed) + " with their file");
        // The first look of a session is at the save the game started with, each further one at a load of yours.
        const std::string answer = k.answer();
        line("saves: vh.save_state " + (answer.empty() ? std::string("not clear") : answer) + ", loads seen " + std::to_string(k.loads()));
        if (!k.loads()) result(SKIP, "Mods follow your saves: a load was recognised", "load one of your saves by hand, play a minute, then run this again");
        else result(answer.find("\"matched\":true") != std::string::npos ? PASS : LOOK, "Mods follow your saves: a load was recognised", answer + ". Right when money, cars and homes of the mods are those of that save");
        // The last load of this session, if there was one: how far from the place of the save you were in the end.
        char off[24];
        snprintf(off, sizeof(off), "%.2f m", static_cast<double>(vhback::g_lastOff));
        const char* const kStart = "Where you start after loading: after a real load";
        if (vhback::g_mode != vhstart::SAVED) result(SKIP, kStart, "the row is on another choice");
        else if (vhback::g_lastEnd < 0) result(SKIP, kStart, "save with this version, load that save, then run this again");
        else result(vhback::g_lastEnd == 0 ? LOOK : vhback::g_lastOff >= 0.f && vhback::g_lastOff < 2.f ? PASS : LOOK, kStart, vhback::g_last + ", " + off);
    });
    // The same way as after a load, eight metres long: noted, moved, held until the ground is there, let go.
    add("saves: where you start", 30000, [](ULONGLONG t) {
        static std::string kept;
        static vhstart::Place from;
        static ULONGLONG went = 0;
        const char* const kRow = "System" VH_IN "Where you start after loading";
        if (t < 100) {
            if (went) return false;
            kept = vhback::g_text, from = vhback::placeNow(false), went = 1;
            if (!from.any || myVehicle().valid() || vhstart::unfit(vhback::standNow())) return went = 0, rowResult(SKIP, kRow, "you do not stand on your feet"), true;
            from.gun = 0, vhback::g_text = vhstart::write(from), vhback::g_lastEnd = -1, vhback::g_lastOff = -1.f;
            vhback::put(me(), vec(from.x + 8.f, from.y, from.z + 0.3f), from.h + 1.f);
            return false;
        }
        if (went == 1) { if (t > 1200) went = 2, vhback::goByHand(); return false; }
        if (vhback::g_way.runs() && t < 28000) return false;
        went = 0, vhback::g_text = kept;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        char b[120];
        snprintf(b, sizeof(b), "%.2f m from the place, %.2f m in height, the direction %.2f rad off", static_cast<double>(std::hypot(at.x - from.x, at.y - from.y)), static_cast<double>(std::fabs(at.z - from.z)),
                 static_cast<double>(std::fabs(std::remainder(ENTITY::GET_ENTITY_HEADING(me()) - from.h, 6.2831853f))));
        const bool good = vhback::g_lastEnd == 1 && std::hypot(at.x - from.x, at.y - from.y) < 1.5f && std::fabs(at.z - from.z) < 1.f;
        return rowResult(good ? PASS : FAIL, kRow, vhback::g_last + ": " + b), true;
    });
}
}  // namespace vhrt
#undef VH_IN
