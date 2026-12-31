// Release test, parts "tips" and "trainingwindow" (2026-12-28): the game's tips, our hints and what a training brought (menu/tips.inc).
//   tips            the row off: does the game's own question for tips say no, and does it say its old answer again afterwards. A tip we hand in
//                   ourselves stands in the game's box; with "In our look" its message is read out of the game's ring, ours stands, and the box goes.
//                   That is the one thing nobody has measured: whether the message is still there a frame later
//   trainingwindow  four minutes in which you do one workout: do the values tell us of it at the moment the game's own window comes, and through
//                   which calls does the game's script fill that window. Without that no way is known to hide it alone
// Changes three rows and puts them back; writes nothing into the game but the setting the row holds. Log lines start with "tips:".
// Included by release_test.inc.
struct TipsRun {
    bool on = false;
    int tips = 0, boxes = 0, training = 0;
    int number = 0, last = 0;
    unsigned seen = 0, lost = 0;
    bool stood = false, cleared = false;
} g_tipsRun;
bool gameTips() { return vh::invoke<BOOL>(0xADC73992A7F4D4D9ull) != FALSE; }  // measured on 2026-12-22: it answers with the setting "Tips"
void tipsBegin() {
    if (g_tipsRun.on) return;
    g_tipsRun = {};
    g_tipsRun.on = true, g_tipsRun.tips = vhpanels::g_tips, g_tipsRun.boxes = vhpanels::g_boxes, g_tipsRun.training = vhpanels::g_training;
}
void tipsEnd() {
    if (!g_tipsRun.on) return;
    vhpanels::g_tips = g_tipsRun.tips, vhpanels::g_boxes = g_tipsRun.boxes, vhpanels::g_training = g_tipsRun.training;
    vhtips::g_countOwn = false, g_tipsRun.on = false;
    if (vhTraceActive()) { char said[200] = {}; vhTraceStop(said, sizeof said); }
}
void addTips() {
    add("tips: the row off", 6000, [](ULONGLONG t) {
        static bool was = false, off = false;
        if (t == 0) {
            tipsBegin(), setMenuOpen(false);
            if (!vhgame::block(nullptr)) return result(rehearsal() ? SKIP : FAIL, "Tips of the game: off", "the game's settings are not readable"), true;
            vhpanels::g_tips = 2;
            return false;
        }
        if (g_phase == 0) {
            if (t < 700) return false;
            was = gameTips(), vhpanels::g_tips = 0, g_phase = 1;
            return false;
        }
        if (g_phase == 1) {
            if (t < 1800) return false;
            off = !gameTips(), vhpanels::g_tips = 2, g_phase = 2;
            return false;
        }
        if (t < 2900) return false;
        const uint64_t p = vhgame::block(nullptr);
        const bool back = gameTips() == was;
        result(!was ? LOOK : off && back ? PASS : vhtips::ourTime() ? FAIL : SKIP, "Tips of the game: off",
               fmt("the game's own question: %s before, %s while the row is off, %s afterwards; %d setting(s) not saved", was ? "yes" : "no", off ? "no" : "yes", back ? "as before" : "NOT as before", p ? vhbridge::unsaved(p, vhgame::Rd{}) : -1) +
                   (was ? "" : "; you have the tips switched off in the game, so there was nothing to hold off"));
        return true;
    });
    once("tips: one in the game's own box", [] {
        vhpanels::g_boxes = 1, vhpanels::g_tips = 2;
        g_tipsRun.number = vhtips::notice(vhhud::TIP, "~b~Tip:~s~ this one stands in the game's own box.", 12.f);
        line(fmt("tips: handed in, number %d", g_tipsRun.number));
    });
    add("tips: it stands", 3000, [](ULONGLONG t) { return t > 1500; });
    shot("tip-of-the-game", [] { return g_tipsRun.number > 0; });
    add("tips: the next one in our look", 9000, [](ULONGLONG t) {
        TipsRun& r = g_tipsRun;
        if (t == 0) {
            if (r.number <= 0) return result(rehearsal() ? SKIP : FAIL, "Tips of the game: in our look", "the game did not take the tip"), true;
            vh::invoke<void>(0x028F05B3DB4CB0FAull, static_cast<int>(vhhud::TIP), r.number);
            vhtips::g_countOwn = true, vhpanels::g_tips = 1, r.stood = r.cleared = false;
            return false;
        }
        if (g_phase == 0) {
            if (t < 1500) return false;
            r.seen = vhtips::g_queue.seen(), r.lost = vhtips::g_queue.lost(), g_phase = 1;
            r.last = vhtips::g_lastOurs;
            r.number = vhtips::notice(vhhud::TIP, "~b~Tip:~s~ this one is read from the game and stands in our window.", 12.f);
            return false;
        }
        r.stood = vhtips::g_lastOurs != r.last;
        r.cleared = r.stood && !vhtips::g_swap.waiting() && vhpanels::g_notes.stands(vhtips::g_lastOurs);
        if (!r.cleared && t < 6000) return false;
        const unsigned seen = vhtips::g_queue.seen() - r.seen, lost = vhtips::g_queue.lost() - r.lost;
        result(r.cleared ? PASS : vhtips::ourTime() ? FAIL : SKIP, "Tips of the game: in our look",
               fmt("%u seen in the game's ring, %u of them gone before they could be read; ours %s, the game's box %s", seen, lost, r.stood ? "was told" : "did not come", r.cleared ? "was taken away" : "was left alone") +
                   (seen ? "" : "; the game had taken it out of the ring before we looked"));
        return true;
    });
    add("tips: the box has time to go", 2000, [](ULONGLONG t) { return t > 900; });
    shot("tip-in-our-look", [] { return g_tipsRun.number > 0; });
    once("tips: hints of ours", [] {
        vhtips::g_countOwn = false, vhpanels::g_boxes = 0;
        vhtips::hint("Fishing", "Press the key again to stop.", 12.f), vhtips::notice(vhhud::TOAST, "Caught one", 12.f);
        vhnote::Note n;
        const auto told = vinco::training::words({0, vinco::training::kStrength, {1, 0, 0}, {2, 0, 0}});
        n.title = told.title, n.text = told.text, n.progress = told.progress, n.before = told.before, n.seconds = 12.f;
        vhpanels::push(std::move(n));
    });
    add("tips: they stand", 2500, [](ULONGLONG t) { return t > 1200; });
    shot("hints-in-our-look");
    once("tips: end", tipsEnd);
}
void addTrainingWindow() {
    add("training window: do one workout now", 245000, [](ULONGLONG t) {
        static int told = 0;
        static ULONGLONG first = 0;
        char said[200] = {};
        if (t == 0) {
            tipsBegin(), told = 0, first = 0, vhtips::g_trainingTold = 0;
            vhpanels::g_training = 0, setMenuOpen(false);
            if (rehearsal()) return result(SKIP, "Training window", "only in the game"), true;
            notify("Do one workout now (weights, a punching bag, a run). Four minutes, it ends by itself");
            // What the game fills its windows with: the entries of its lists, and what its scripts hand to the manager of messages.
            for (const char* one : {"_DATABINDING*", "DATABINDING*", "0x808D0C83BECE7ACE", "0x9E6D7DBA958A3325", "0xBA7724030088670D", "0xDEC439A6D9502CAB", "0x980649006A81A193", "0x5E66DD02E54CC35C",
                                    "0x8087DCA1216118D5", "0x4D217EB6E757EA26", "0xE03ED5F3CF89BE78", "0xC3D88B09FDB62E69"})
                vhTraceNatives(one, said, sizeof said), line(std::string("tips: watching ") + one + ": " + said);
            return false;
        }
        if (const int now = vhtips::g_trainingTold; g_phase == 0 && now != 0) g_phase = 1, first = t, told = now, line(fmt("tips: ours told of the training %.1f s after the beginning", static_cast<double>(t) / 1000.0));
        if (first ? t < first + 12000 : t < 240000) return false;  // a little longer: the game's own window comes near it
        vhTraceStop(said, sizeof said);
        result(told ? LOOK : SKIP, "Training window", told ? fmt("ours came after %.1f s; which calls filled the game's own stands in VINCO_Trace, compare the times", static_cast<double>(first) / 1000.0) : std::string("no workout counted within four minutes"));
        return true;
    });
    shot("training-window", [] { return vhtips::g_trainingTold != 0; });
    once("training window: end", tipsEnd);
}
