// Release test: the rows of the training. A part of release_rows.inc; tests/trainingtest.cpp walks through the same steps on its made-up game.
// The cardio of whoever you play goes one level up (down from the top one) and back, then a level is taken away under a freeze.
// Read back each time out of the game: the value, its progress, the most stamina. What you have frozen yourself is left alone.
struct { bool set = false, asked = false; int who = -1, to = 0; vinco::training::Record was; int stamina = -1; } g_trained;  // to: the level the test makes of it
bool trainedBack() {  // false: not yet. Asked for once, it goes back by itself, also when the run is over and nobody asks again
    namespace train = vinco::training;
    if (!g_trained.set) return true;
    if (!g_trained.asked) g_trained.asked = true, train::giveBack(g_trained.who, train::kCardio);
    if (train::givingBack()) return false;
    g_trained.set = g_trained.asked = false;
    return true;
}
void addTraining() {
    namespace train = vinco::training;
    static const std::string kSet = "Vitals" VH_IN "Training level" VH_IN "SET", kFreeze = "Vitals" VH_IN "Freeze training (never drops)";
    static bool ready = false;
    add("training: an earlier run", 20000, [](ULONGLONG t) { return !train::givingBack() || t >= 18000; });
    add("training: the values", 20000, [](ULONGLONG t) {
        if (t == 0) {
            ready = false, g_trained = {};
            const int who = bodyWho();
            std::string no;
            if (rehearsal() || !vhcompat::known()) no = "no game, or a version we do not know";
            else if (who < 0) no = "you are neither Jason nor Lucia";
            else if (train::givingBack()) no = "what an earlier run changed has not gone back yet, see the log: training:";
            else if (train::frozenNow().of[who][train::kCardio].on) no = "you have frozen this value";
            if (!no.empty()) return rowResult(SKIP, kSet, no), rowResult(SKIP, kFreeze, no), true;
            g_trained.who = who;
            press("Vitals" VH_IN "Train" VH_IN "Training of", who);
            press("Vitals" VH_IN "Train" VH_IN "Skill", 1 + train::kCardio);
            train::whenFound(who, [] {}, GetTickCount64());
        }
        if (!train::read(g_trained.who, g_trained.was)) {
            if (t < 18000) return false;
            return rowResult(FAIL, kSet, "the values were not found, see the log: training:"), rowResult(SKIP, kFreeze, "the values were not found"), true;
        }
        g_trained.stamina = train::bodyValue(g_trained.who, 31);
        g_trained.to = g_trained.was.cardio.level < train::kTopLevel ? g_trained.was.cardio.level + 1 : g_trained.was.cardio.level - 1;
        return ready = true;
    });
    add(kSet, 20000, [](ULONGLONG t) {
        if (!ready) return true;
        if (t == 0) {
            g_trained.set = true;
            press("Vitals" VH_IN "Training level" VH_IN "Level", g_trained.to);
            if (!press(kSet)) return ready = g_trained.set = false, rowResult(SKIP, kSet, "the row cannot be used now"), true;
            train::lend(g_trained.who, train::kCardio, g_trained.was.cardio, g_trained.to);  // from here on a load is noticed
        }
        train::Record now{};
        const bool read = train::read(g_trained.who, now), there = read && now.cardio.level == g_trained.to;
        if (!there && t < 17000) return false;
        const int stamina = train::bodyValue(g_trained.who, 31), want = train::rewarded(g_trained.stamina, g_trained.to - g_trained.was.cardio.level);
        const bool others = now.strength == g_trained.was.strength && now.build == g_trained.was.build && now.focusLevel == g_trained.was.focusLevel;
        rowResult(there && others && stamina == want ? PASS : FAIL, kSet, fmt("cardio level %d before, %d wanted, %d after; max stamina %d before, %d wanted, %d after; strength and focus %s",
                  g_trained.was.cardio.level + 1, g_trained.to + 1, read ? now.cardio.level + 1 : -1, g_trained.stamina, want, stamina, others ? "as before" : "CHANGED"));
        return true;
    });
    shot("row-" + kSet, [] { return ready; });
    add(kSet + ": back", 20000, [](ULONGLONG t) {
        if (!ready) return true;
        train::Record now{};
        const bool back = trainedBack(), read = train::read(g_trained.who, now);
        if (!(back && read) && t < 17000) return false;
        const int stamina = train::bodyValue(g_trained.who, 31);
        const bool home = read && !g_trained.set && now.cardio == g_trained.was.cardio && stamina == g_trained.stamina;
        rowResult(home ? PASS : FAIL, kSet, fmt("put back: cardio level %d, progress %d (was %d, %d); max stamina %d (was %d)", now.cardio.level + 1, now.cardio.points, g_trained.was.cardio.level + 1,
                  g_trained.was.cardio.points, stamina, g_trained.stamina));
        return ready = home, true;
    });
    add(kFreeze, 25000, [](ULONGLONG t) {
        if (!ready) return true;
        static ULONGLONG lost = 0, unseen = 0;  // when it was set down, and when it could not be read last
        static train::Value less;
        if (t == 0) {
            less = g_trained.was.cardio;
            less.level = std::max(0, less.level - 1), less.points = 0;
            if (less == g_trained.was.cardio) return rowResult(SKIP, kFreeze, "cardio is at the very bottom: nothing to take away"), true;
            lost = unseen = 0, press(kFreeze, 1);
            g_trained.set = true, g_trained.to = less.level, train::lend(g_trained.who, train::kCardio, g_trained.was.cardio, less.level, true);
        }
        if (!train::lent(g_trained.who, train::kCardio)) return putBack(kFreeze), rowResult(FAIL, kFreeze, "not finished: the game has loaded in between, see the log: training:"), true;
        const auto frozen = train::frozenNow().of[g_trained.who][train::kCardio];
        if (!lost) {
            if (!frozen.on || t < 1500) {
                if (t < 18000) return false;
                return putBack(kFreeze), rowResult(FAIL, kFreeze, "nothing was frozen"), true;
            }
            if (!train::setOne(g_trained.who, train::kCardio, less).ok()) {
                if (t < 18000) return false;
                return putBack(kFreeze), rowResult(FAIL, kFreeze, "the level could not be set down, see the log: training:"), true;
            }
            lost = t ? t : 1;
            return false;
        }
        train::Record now{};
        const bool read = train::read(g_trained.who, now), home = read && now.cardio == g_trained.was.cardio;
        if (!read) unseen = t;
        if (!home && t - std::max(lost, unseen) < 4000 && t < 24000) return false;
        const int stamina = train::bodyValue(g_trained.who, 31);
        putBack(kFreeze);
        const bool still = train::frozenNow().of[g_trained.who][train::kCardio].on;  // the other skills may be frozen by you
        rowResult(home && stamina == g_trained.stamina && !still ? PASS : FAIL, kFreeze, fmt("set down to level %d, frozen at %d: %s after %.1f s, max stamina %d (was %d), %s", less.level + 1,
                  g_trained.was.cardio.level + 1, home ? "put back" : "NOT put back", static_cast<double>(t - lost) / 1000.0, stamina, g_trained.stamina, still ? "cardio is still frozen" : "the freeze is off again"));
        return true;
    });
    add("training: as before", 6000, [](ULONGLONG t) {
        if (!trainedBack() && t < 5000) return false;
        for (const char* const row : {"Vitals" VH_IN "Training level" VH_IN "Level", "Vitals" VH_IN "Train" VH_IN "Skill", "Vitals" VH_IN "Train" VH_IN "Training of"}) putBack(row);
        return true;
    });
}
