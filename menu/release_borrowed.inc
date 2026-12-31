// Release test, part "borrowed" (2026-12-26): a save in a borrowed body (menu/body_save.h). You become somebody else for a few seconds, then
// the game's pause menu opens and counts as its page for saving: it has to close by itself, you have to be your own character again, and one
// sentence has to say so. Then the same in your own body: it has to stay open.
// The real page for saving is never opened, and nothing is saved by hand, so what stays open is whether that page is the part of the display we
// take it for, and the bed. The game may save by itself meanwhile, as it does once a minute: into its own automatic save.
// The keys are pressed and the times taken on the key thread of game_bridge.inc: the script may stand still under the pause menu.
namespace vhrt {
struct Borrowed {
    bool on = false, body = false, back = false, rested = false;
    uint64_t own = 0;                      // the model of your own body: every change gives you a new character, so that says nothing
    ULONGLONG looseUntil = 0, seenAt = 0;  // for borrowedLoose
    std::atomic<bool> came{false}, closed{false}, stayed{false}, done{false};
    std::atomic<int> ms{0};
    void anew() { on = true, seenAt = GetTickCount64(), body = back = rested = false, own = ENTITY::GET_ENTITY_MODEL(me()), came = closed = stayed = done = false, ms = 0; }
} g_borrowed;
const char* const kBorrowedName = "A borrowed body and the save";
// This part changes your body, and the way back takes a moment after its end: until then another character is no reason to stop the run.
bool borrowedLoose() {
    Borrowed& b = g_borrowed;
    const ULONGLONG now = GetTickCount64();
    if (b.on) b.looseUntil = now + 8000;
    if (now >= b.looseUntil) return false;
    if (me().valid()) b.seenAt = now;
    return now - b.seenAt < 8000;  // nobody there for that long: something else has happened
}
void borrowedEnd() {  // finish() calls it, too: whatever happened, back into your own body
    Borrowed& b = g_borrowed;
    if (!b.on) return;
    b.on = false;
    g_bodySave.pretend = false;
    if (transformed() || g_bodyPending) backToStoryCharacter(true);
}
// Opens the pause menu and waits MS for it to go by itself. In the end it is closed here in any case.
bool borrowedPause(int ms, std::atomic<bool>* wentByItself, std::atomic<bool>* stayed) {
    Borrowed& b = g_borrowed;
    b.done = false;
    std::string why;
    if (!vhgame::canOpen(vhgame::PAGE_PAUSE, &why) || vhgame::pageOpen()) return line("borrowed: the pause menu cannot be opened: " + (why.empty() ? "a page is open" : why)), false;
    return vhgame::begin([ms, wentByItself, stayed, pause = vhgame::keyOf(vhgame::PAGE_PAUSE)] {
        Borrowed& r = g_borrowed;
        if (vhgame::press(pause) && vhgame::waitFor(true, 3000)) {
            r.came = true;
            const ULONGLONG from = GetTickCount64();
            const bool gone = vhgame::waitFor(false, static_cast<ULONGLONG>(ms));
            r.ms = static_cast<int>(GetTickCount64() - from);
            if (wentByItself) *wentByItself = gone;
            if (stayed) *stayed = !gone;
        }
        vhgame::leavePages(pause);
        r.done = true;
    }, &why) || (line("borrowed: " + why), false);
}
void addBorrowed() {
    add("borrowed: into somebody else's body", 40000, [](ULONGLONG t) {
        Borrowed& b = g_borrowed;
        if (t == 0) {
            b.anew();
            const uint64_t mine = ENTITY::GET_ENTITY_MODEL(me());
            for (const auto& u : vinco::dresser::uniforms())
                if (u.key != mine) return !tryModel(u.key, "release test").ok();
            return true;
        }
        if (g_bodyPending) return false;
        b.body = transformed();
        return !b.body || t > 2500;
    });
    shot("borrowed-somebody-else", [] { return g_borrowed.body; });
    add("borrowed: the page for saving comes up", 60000, [](ULONGLONG t) {
        Borrowed& b = g_borrowed;
        if (!b.body) return true;
        if (t == 0) {
            g_bodySave.said.clear(), g_bodySave.pretend = true;
            return !borrowedPause(14000, &b.closed, nullptr);
        }
        if (!b.done) return false;
        g_bodySave.pretend = false;
        b.back = !transformed() && !g_bodyPending && me().valid() && ENTITY::GET_ENTITY_MODEL(me()) == b.own;
        if (!b.back && t < 45000) return false;
        b.rested = bodySaveRests(GetTickCount64());
        return true;
    });
    wait(1500);
    shot("borrowed-own-body-again", [] { return g_borrowed.back; });
    add("borrowed: in your own body it stays", 20000, [](ULONGLONG t) {
        Borrowed& b = g_borrowed;
        if (!b.back) return true;
        if (t == 0) return g_bodySave.pretend = true, !borrowedPause(3000, nullptr, &b.stayed);
        if (!b.done) return false;
        g_bodySave.pretend = false;
        return true;
    });
    once("borrowed: end", [] {
        const Borrowed& b = g_borrowed;
        const bool told = g_bodySave.said.rfind("You were in a borrowed body", 0) == 0, tried = b.body && b.came;
        const bool good = b.closed && b.back && told && b.rested && b.stayed;
        line(fmt("measure: M%d %s borrowed body %d, the page came %d, closed by itself %d after %d ms, own body again %d, said so %d, the replacer rests %d, in your own body it stays %d", g_round.now ? g_round.now : 412,
                 !tried ? "open" : good ? "yes" : "no", b.body, b.came.load(), b.closed.load(), b.ms.load(), b.back, told, b.rested, b.stayed.load()));
        line("borrowed: said: " + (g_bodySave.said.empty() ? std::string("nothing") : g_bodySave.said));
        result(!tried ? SKIP : good ? PASS : FAIL, kBorrowedName, !b.body ? "the game gave no other body" : !b.came ? "the pause menu did not open" : fmt("closed %d, back %d, said %d, replacer rests %d, stays in your own body %d", b.closed.load(), b.back, told, b.rested, b.stayed.load()));
        borrowedEnd();
    });
}
}  // namespace vhrt
