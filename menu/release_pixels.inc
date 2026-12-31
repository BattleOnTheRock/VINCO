// Release test, part "ownpixels" (2026-12-26, question 421): the game draws an area with points of ours, out of the hook (hook/own_pixels.cpp): a card with
// colours, greys, small letters, a chequered edge, a see-through part and a bar that moves with every picture. Over the game's displays, under them, and
// with the colours as plain numbers, about a minute together. Nobody has tried these functions of the game before: IT MAY CLOSE THE GAME. So the part runs
// only when it is asked for by name, never with "all", stands in no list a player gets, and belongs behind everything else ("last of all").
// It calls no native that changes the world and saves nothing. Included by release_test.inc last.
#define VH_IN " \xE2\x80\xBA "

namespace vhrt {
struct PixelsTest {
    bool on = false, wants = false;    // the part runs; the area is wanted just now
    VincoOwnPixels how{};
    VincoOwnPixelsCount count{};
    int answer = 0;                    // of the hook, the last one
    int frame = 0;                     // the game's count of frames when a stretch began
    long long from = 0;
    double pace[4] = {};               // ms between two frames of the game: without, over, under, plain
    double drawn = 0.0, longest = 0.0, making = 0.0, copied = 0.0, held = 0.0;  // of all three areas; ms and MB
    uint32_t pictures = 0, missed = 0;
    double memory[3] = {};             // MB of this process: before, with, after
} g_pixels;
const char* const kPixelsName = "Own points, drawn by the game";
const char* const kPixelsHud = "View" VH_IN "Hide the game's HUD";
const char* const kPixelsMap = "View" VH_IN "Hide the game's minimap";
double processMb() {
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof(m);
    return K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)) ? static_cast<double>(m.PrivateUsage) / 1048576.0 : 0.0;
}
void pixelsTick() {  // in every tick of a run: the hook ends the area by itself when it is not asked for again
    PixelsTest& p = g_pixels;
    if (p.on) p.answer = vinco::hook->ownPixels(p.wants ? &p.how : nullptr, 700, &p.count);
}
void pixelsEnd() {  // however the run ends. The hook gives its textures back a second later by itself
    if (!std::exchange(g_pixels.on, false)) return;
    vinco::hook->ownPixels(nullptr, 0, nullptr);
    putBack(kPixelsHud), putBack(kPixelsMap);
}
bool pixelsBad() { return !g_pixels.on || g_pixels.answer < 1; }
void paceBegin() { g_pixels.frame = MISC::GET_FRAME_COUNT(), g_pixels.from = fineClock(); }
double paceNow() { return fineMicros(fineClock() - g_pixels.from) / 1000.0 / std::max(1, MISC::GET_FRAME_COUNT() - g_pixels.frame); }
// One area: until it stands, a picture, MS of measuring, a second picture with the bar elsewhere, away, and until the textures are given back.
void addPixels(int which, const char* name, int order, bool plain, ULONGLONG ms) {
    const std::string say = std::string("own points: ") + name, slug = std::string("own-points-") + name;
    const auto stands = [] { return g_pixels.on && g_pixels.count.frames > 0; };
    add(say, 9000, [=](ULONGLONG t) {
        PixelsTest& p = g_pixels;
        if (!p.on) return true;
        if (t == 0) {
            line(say + ": is asked for now");  // in the log before it happens
            p.how = {0.17f, 0.80f, 0.25f, 0.25f, order, plain ? 1 : 0}, p.wants = true;
            return false;
        }
        if (pixelsBad() && t > 100) return line(say + fmt(": the hook says %d, state %d", p.answer, p.count.state)), true;
        return p.count.frames > 20;
    });
    shot(slug, stands);
    add(say + ": measured", ms + 2000, [=](ULONGLONG t) {
        PixelsTest& p = g_pixels;
        if (!p.on || !p.count.frames) return true;
        if (t == 0) return paceBegin(), false;
        if (t < ms && !pixelsBad()) return false;
        p.pace[which] = paceNow(), p.memory[1] = std::max(p.memory[1], processMb());
        return true;
    });
    shot(slug + "-later", stands);
    add(say + ": away", 8000, [=](ULONGLONG t) {
        PixelsTest& p = g_pixels;
        if (!p.on) return true;
        if (t == 0) {
            const VincoOwnPixelsCount c = p.count;
            p.wants = false;
            if (!c.frames) return false;
            p.pictures += c.frames, p.missed += c.missed, p.drawn += c.all, p.longest = std::max(p.longest, static_cast<double>(c.longest)), p.making = std::max(p.making, static_cast<double>(c.making));
            p.copied += static_cast<double>(c.copied) / 1048576.0, p.held = static_cast<double>(c.held) / 1048576.0;
            line(say + fmt(": %u pictures drawn, %u left out, %.3f ms each on average, %.3f the longest, %.1f MB copied, %u textures with %.1f MB; a frame of the game took %.2f ms, without it %.2f", c.frames, c.missed,
                           c.all / static_cast<float>(c.frames), c.longest, static_cast<double>(c.copied) / 1048576.0, c.textures, static_cast<double>(c.held) / 1048576.0, p.pace[which], p.pace[0]));
            return false;
        }
        return p.count.state == 0 || p.count.state == 3;
    });
}
void addOwnPixels() {
    if (rehearsal()) return once("own points", [] { result(SKIP, kPixelsName, "only in the game"); });
    quietPlace();
    once("own points: begin", [] {
        PixelsTest& p = g_pixels = {};
        setMenuOpen(false);
        if (!vinco::has(&VincoHook::ownPixels)) return result(SKIP, kPixelsName, "the hook is older than this test");
        p.on = true, p.memory[0] = processMb();
        press(kPixelsHud, 0), press(kPixelsMap, 0);  // the area lies half over the game's minimap: that says which is on top
    });
    wait(1500);
    shot("own-points-without", [] { return g_pixels.on; });
    add("own points: without them, measured", 9000, [](ULONGLONG t) {
        if (!g_pixels.on) return true;
        if (t == 0) return paceBegin(), false;
        if (t < 6000) return false;
        g_pixels.pace[0] = paceNow();
        return true;
    });
    addPixels(1, "over-the-displays", 10, false, 22000);
    addPixels(2, "under-the-displays", 1, false, 12000);
    addPixels(3, "plain-colours", 10, true, 12000);
    wait(1500);
    shot("own-points-after", [] { return g_pixels.on; });
    once("own points: end", [] {
        PixelsTest& p = g_pixels;
        if (!p.on) return void(g_menuHow = "skipped");
        p.memory[2] = processMb();
        const PixelsTest r = p;
        pixelsEnd();
        const int nr = g_round.now ? g_round.now : 421;
        if (!r.pictures) {
            const bool here = r.answer >= 0;
            result(here ? FAIL : SKIP, kPixelsName, here ? "the addresses fit, but nothing was drawn: the log says why (own pixels: ...)" : "not on this build: nothing was done");
            line(fmt("measure: M%d ", nr) + (here ? "no nothing was drawn" : "open not on this build"));
            return void(g_menuHow = here ? "answered" : "skipped");
        }
        const double each = r.drawn / r.pictures;
        const bool clean = r.count.state == 0 && !r.count.textures;
        result(clean ? LOOK : FAIL, kPixelsName, fmt("%u pictures, %u left out, %.3f ms each. Look at own-points-...: are the colours right in the first or in the plain ones, are the letters sharp, does the ground show through, and is nothing left in after?", r.pictures, r.missed, each) + (clean ? "" : " It did not end cleanly, the log says why"));
        line(fmt("own points: memory of the game before %.0f MB, with %.0f, after %.0f (the game's own swings are in it); our textures %.1f MB; the longest making %.2f ms, the longest picture %.2f ms", r.memory[0], r.memory[1], r.memory[2], r.held, r.making, r.longest));
        // 3840 x 2160 has 64 times the points. Reckoned, not measured: every point in every picture, as here.
        line(fmt("own points: reckoned for 3840 x 2160: %.1f ms a picture on this thread, %.0f MB of textures, %.1f MB copied a picture", each * 64.0, r.held * 64.0, r.copied / r.pictures * 64.0));
        line(fmt("measure: M%d %s %u pictures, %u left out, %.3f ms each, %.1f MB copied, frames %.2f ms without, %.2f over, %.2f under, %.2f plain; the pictures say how it looks", nr, clean ? "yes" : "no", r.pictures, r.missed, each, r.copied,
                 r.pace[0], r.pace[1], r.pace[2], r.pace[3]));
        g_menuHow = "answered";
    });
}
}  // namespace vhrt
#undef VH_IN
