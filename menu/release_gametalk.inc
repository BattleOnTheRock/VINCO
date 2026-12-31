// Release test, parts "gametalkwatch" and "gametalk" (2026-12-28): the game's own answers and our talk window (menu/game_people.inc).
//   gametalkwatch   only looks on while you walk up to somebody of an event yourself: whom the game has in its focus, how far they are, what we take them for,
//                   the words of the hints and whether a script asks, whether a marker of the map is on them. Changes nothing and presses nothing.
//   gametalk        a passer-by: our window opens and carries the game's two rows, the last but one is chosen with the keys, then the right button is held as
//                   far as the test may press it: do the game's own answers come up? Pictures of the window, of our hint and of the game's answers.
// What the game answers to a key is not tried: nobody presses it for you. Included by release_test.inc after release_onsite.inc.
namespace vhrt {
struct GameTalkRun {
    Ped who{}, focus{};
    ULONGLONG last = 0, seenAt = 0;
    int seen = 0, looks = 0, most = 0, scripts = 0, step = 1;
    std::string lines, table;
    bool on = false, opened = false;
} g_gameTalk;
std::string gameTalkSays(const vhgs::GameSeen& s) {
    return s.who + fmt(", %.1f m, ", s.far_) + (s.held ? "button held" : "no button") + ", we say: " + vhgs::gameWhyText(s.why) + "; hints " + s.lines + "; marker " + (vhgs::g_gp.markedRead ? s.marker ? "yes" : "no" : "not readable");
}
void gameTalkEnd() {  // however the run ends
    if (!std::exchange(g_gameTalk.on, false)) return;
    handHolds(0);
    vhgs::talkClose("the release test");
}
void addGameTalkWatch() {
    if (rehearsal()) return once("the game's answers: watching", [] { result(SKIP, "The game's answers: watching", "only in the game"), g_menuHow = "skipped"; });
    add("the game's answers: watching", 240000, [](ULONGLONG t) {
        GameTalkRun& r = g_gameTalk;
        if (t == 0) {
            setMenuOpen(false);
            r = GameTalkRun{};
            r.last = vhgs::g_gp.last.at, r.looks = vhgs::g_gp.looks;
            notify("Go to somebody who wants something of you, hold the right button on them and answer with the game's key. Then the same with a passer-by");
        }
        const vhgs::GameSeen& s = vhgs::g_gp.last;
        if (s.at != r.last && s.at) {
            r.last = s.at;
            if (++r.seen <= 12) line("the game's answers: " + gameTalkSays(s));
            r.scripts += s.why != vhgs::NOT_THE_GAMES;
            r.lines = gameTalkSays(s);
        }
        if (t < 170000) return false;
        const int looks = vhgs::g_gp.looks - r.looks;
        const std::string all = fmt("%d looks, %d times something new, %d of them the game's; markers on people: %d; the last: ", looks, r.seen, r.scripts, vhgs::g_gp.marks) + (r.lines.empty() ? "none" : r.lines);
        result(!vhgs::g_gameFirst ? SKIP : LOOK, "The game's answers: watching", vhgs::g_gameFirst ? all : "the row is off");
        line(fmt("measure: M%d ", g_round.now ? g_round.now : 780) + all);
        return g_menuHow = r.seen ? "answered" : "unclear", true;
    });
}
void addGameTalk() {
    static const char* const kName = "The game's answers: ";
    if (rehearsal()) return once("the game's answers", [] { result(SKIP, "The game's answers", "only in the game"), g_menuHow = "skipped"; });
    add("the game's answers: a passer-by", 20000, [](ULONGLONG t) {
        GameTalkRun& r = g_gameTalk;
        if (t == 0) setMenuOpen(false), r = GameTalkRun{}, r.on = true;
        if (!r.who.valid()) {
            for (const Ped& p : peopleNearby(35.f, 24)) if (vhgs::talkFits(p) && !PED::IS_PED_USING_ANY_SCENARIO(p, FALSE)) { r.who = p; break; }
            if (!r.who.valid()) return t > 18000 && (result(SKIP, std::string(kName) + "a passer-by", "nobody walks by here"), g_menuHow = "skipped", true);
            chatPlace(r.who), r.seenAt = t;
        }
        if (t < r.seenAt + 1500) return false;
        vhgs::talkOpen(r.who);
        return true;
    });
    wait(900, "the game's answers: our window");
    once("the game's answers: our window", [] {
        GameTalkRun& r = g_gameTalk;
        if (!r.who.valid()) return;
        const vhnote::Ask* const a = vhgs::g_tk.open ? vhpanels::g_notes.find(vhgs::g_tk.panel) : nullptr;
        r.opened = a && a->options.size() == vhgs::T_COUNT + 2u;
        result(r.opened ? PASS : FAIL, std::string(kName) + "two rows at the end of our window", a ? fmt("%zu rows, the last \"", a->options.size()) + a->options.back().text + "\"" : std::string("the window is not open"));
    });
    shot("gametalk-window", [] { return g_gameTalk.opened; });
    add("the game's answers: its first row", 5000, [](ULONGLONG t) {
        GameTalkRun& r = g_gameTalk;
        if (!r.opened) return true;
        if (!vhgs::g_tk.open) {
            const bool free = vhpanels::g_notes.takes() != 1, left = vhgs::gameHas(r.who) == vhgs::LEFT_TO_GAME;
            result(free && left && !vhgs::talkFits(r.who) ? PASS : FAIL, std::string(kName) + "the row gives them to the game", fmt("window closed, keys with the game: %d, left to it: %d", free ? 1 : 0, left ? 1 : 0));
            return true;
        }
        if (t == 0) r.seenAt = 0;
        if (t > 4000) return result(FAIL, std::string(kName) + "the row gives them to the game", "the window stayed open"), true;
        if (t / 120 == r.seenAt / 120) return false;
        r.seenAt = t;
        vhpanels::onKey(vhpanels::g_notes.marked() == vhgs::T_COUNT ? VK_RETURN : VK_DOWN, false);
        return false;
    });
    shot("gametalk-our-hint", [] { return g_gameTalk.opened; });
    add("the game's answers: the button held", 12000, [](ULONGLONG t) {
        GameTalkRun& r = g_gameTalk;
        if (!r.opened) return true;
        if (t == 0) r.seenAt = 0, r.step = 1;
        handHolds(2);
        const auto lines = vhgs::hintLines();
        if (static_cast<int>(lines.size()) > r.most) r.most = static_cast<int>(lines.size()), r.scripts = vinco::gameanswers::scriptsIn(lines), r.lines = vhgs::linesText(lines);
        if (!r.focus.valid()) r.focus = vhgs::gameFocus();
        if (t < 1500) return false;
        if (!r.seenAt) r.seenAt = t;
        if (!snap("gametalk-game-answers", t - r.seenAt, r.step) && t < 9000) return false;
        handHolds(0);
        const bool still = r.focus == r.who;
        const std::string all = fmt("%d hints while the button was held, %d of a script: ", r.most, r.scripts) + (r.lines.empty() ? "none" : r.lines) + "; the game's focus: " + (still ? "them" : r.focus.valid() ? "somebody else" : "nobody") +
                                fmt("; we say afterwards: %s", vhgs::gameWhyText(vhgs::gameHas(r.who)));
        result(r.most >= 2 ? PASS : LOOK, std::string(kName) + "they come up while the button is held", all);
        line(fmt("measure: M%d ", g_round.now ? g_round.now : 781) + all);
        g_menuHow = r.most >= 2 ? "answered" : "unclear";
        return true;
    });
    // Somebody who wants something of you comes by chance (2026-12-30: four minutes of looking found nobody). So the passer-by stands in for them: first with
    // a marker of a script on them, then held by one, as the game does both. What a real event then does is not shown by this.
    add("the game's answers: a stand-in for somebody of an event", 12000, [](ULONGLONG t) {
        GameTalkRun& r = g_gameTalk;
        static int step = 0;
        static bool marker = false, held = false;
        if (t == 0) vhgs::talkClose("the release test"), step = 0, marker = held = false;
        if (!alivePed(r.who)) return result(SKIP, std::string(kName) + "a stand-in", "the passer-by is gone"), true;
        if (t < 1500) return false;
        vhgs::g_gp.left = Ped{};  // the row of before had left them to the game
        if (step == 0) {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(r.who, FALSE);
            vhgs::g_gp.marked.push_back({at.x, at.y, at.z}), vhgs::g_gp.markedAt = GetTickCount64();
            marker = vhgs::gameHas(r.who) == vhgs::HAS_MARKER && vhgs::gamesNow(r.who) && !vhgs::talkFits(r.who);
            vhgs::g_gp.marked.clear(), vhgs::g_gp.markedAt = 0;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(r.who, TRUE, TRUE);
            return step = 1, false;
        }
        if (t < 2500) return false;
        held = vhgs::gamesNow(r.who) && !vhgs::talkFits(r.who);
        Out<Entity> gone(r.who);
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(gone.cell());
        result(marker && held ? PASS : FAIL, std::string(kName) + "somebody of an event is left to the game", fmt("with a marker: %d, held by a script: %d", marker ? 1 : 0, held ? 1 : 0));
        return true;
    });
    once("the game's answers: end", gameTalkEnd);
}
}  // namespace vhrt
