// The area with points of ours (question 421), without the game: the test card itself, and hook/own_pixels.cpp behind hook/held.cpp with pretended functions
// of the game: what is made, written, drawn and given back, in which order and when, and what a fault leaves behind.
//   ownpixelstest [<file.ppm>]     writes the card there, to be looked at
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../hook/crash.h"
#include "../hook/held.h"
#include "../hook/natives.h"
#include "../hook/own_pixels.cpp"  // whole, so that the test can begin a new run of the game
#include "support/check.h"

using namespace vinco;
namespace card = vinco::ownpixels::card;
namespace {
struct Texture { std::vector<uint8_t> memory; uint8_t format = 0; bool open = false, gone = false; };
struct Pretended {
    std::vector<Texture*> all;
    std::string did;             // "make draw3 back0 ..."
    int order = 4, drawnOn = -1, depth = 0, opened = 0, drawnWhileOpen = 0;
    uint32_t row = 2048;
    bool noMake = false, noOpen = false, breakAdd = false, breakBack = false, guard = true, notHere = false;
    int finds = 0, backs = 0, lockBack = 0;
    float place[4] = {};
} g;
std::string g_said;
int32_t g_frame = 1;
bool g_tick = true;
int numberOf(void* t) {
    for (size_t i = 0; i < g.all.size(); ++i) if (g.all[i] == t) return static_cast<int>(i);
    return -1;
}
void fault() { *reinterpret_cast<volatile int*>(8) = 1; }
struct Description { uint16_t width, height, layers; uint8_t kind, format, tiles, samples, sizes; };
void describe(void* out, uint8_t format, uint32_t width, uint32_t height, uint32_t sizes, uint8_t samples, uint8_t tiles, uint32_t layers, uint8_t kind) {
    const Description d = {static_cast<uint16_t>(width), static_cast<uint16_t>(height), static_cast<uint16_t>(layers), kind, format, tiles, samples, static_cast<uint8_t>(sizes)};
    std::memcpy(out, &d, sizeof d);
}
bool g_madeRight = true;
void* make(const char* name, const void* description, uint8_t memory, uint32_t use, const void* first, uint32_t flags, uint8_t one, const float* clear, const void* none, void* old) {
    if (g.noMake) return nullptr;
    Description d;
    std::memcpy(&d, description, sizeof d);
    struct { const uint32_t* points; uint64_t bytes, rest[3]; } f;
    std::memcpy(&f, first, sizeof f);
    g_madeRight = g_madeRight && !name && memory == 3 && use == 2 && flags == 8 && one == 1 && clear && !none && !old && d.width == 480 && d.height == 270 && d.layers == 1 && d.kind == 1 &&
                  d.sizes == 1 && !d.tiles && !d.samples && f.bytes == 480 * 270 * 4 && f.points[20 * 480 + 25] == card::colour(255, 0, 0) && !f.rest[0] && !f.rest[1] && !(f.rest[2] & 0xFFFFFFFFFFull);
    Texture* t = new Texture;
    t->memory.assign(static_cast<size_t>(g.row) * 270, 0), t->format = d.format;
    g.all.push_back(t), g.did += "make ";
    return t;
}
bool open(ownpixels::Opened* o) {
    if (g.noOpen) return false;
    Texture* t = static_cast<Texture*>(o->texture);
    if (reinterpret_cast<uintptr_t>(o) & 15 || o->part || o->way != 2 || t->gone) return false;
    t->open = true, ++g.opened, o->at = t->memory.data(), o->row = g.row, o->resource = 1;
    return true;
}
void close(ownpixels::Opened* o) { static_cast<Texture*>(o->texture)->open = false, --g.opened; }
void giveBack(void** t) {
    if (g.breakBack) fault();
    static_cast<Texture*>(*t)->gone = true, ++g.backs, g.did += "back" + std::to_string(numberOf(*t)) + " ", *t = nullptr;
}
void add(void* texture, float x, float y, float width, float height, float degrees, int r, int gr, int b, int a, uint32_t film, const float* from, const float* to) {
    if (g.breakAdd) fault();
    if (static_cast<Texture*>(texture)->open || g.depth != 1) ++g.drawnWhileOpen;
    if (degrees != 0 || (r & gr & b & a) != 255 || film || from[0] != 0 || to[1] != 1 || static_cast<Texture*>(texture)->gone) g.did += "WRONG ";
    g.did += "draw" + std::to_string(numberOf(texture)) + " ", g.drawnOn = g.order;
    g.place[0] = x, g.place[1] = y, g.place[2] = width, g.place[3] = height;
}
void takeLock(void*) { ++g.depth; }
void giveLock(void*) { --g.depth; }
bool pretend(ownpixels::Game& out) {
    ++g.finds;
    out = {describe, make, open, close, giveBack, add, takeLock, giveLock, &g};
    return !g.notHere;
}
void setOrder(NativeCall* c) { g.order = static_cast<int>(c->cells[0]); }
void frames(int n) {
    for (int i = 0; i < n; ++i)
        if (++g_frame, onhold::any && onhold::wants(g_frame)) onhold::draw(g_frame);
}
VincoOwnPixelsCount g_count;
VincoOwnPixels g_how{0.2f, 0.8f, 0.25f, 0.25f, 10, 0};
int ask(int ms = 1000) { return ownpixels::hold(&g_how, ms, &g_count); }
int over() { return ownpixels::hold(nullptr, 0, &g_count); }
bool alone() { return !onhold::any; }
uint32_t at(const uint8_t* memory, uint32_t row, int x, int y) {
    uint32_t p;
    std::memcpy(&p, memory + static_cast<size_t>(y) * row + x * 4, 4);
    return p;
}

// Another run of the game: nothing is remembered.
void newRun() {
    using namespace vinco::ownpixels;
    frames(1);
    for (Texture* t : g.all) delete t;
    g = {}, g_said.clear();
    g_now = Now::nothing, g_here = 0, g_made = 0, g_wrongRow = 0;
    for (void*& t : g_texture) t = nullptr;
    ownpixels::find = pretend;
}
uintptr_t g_wrongAt = 0;  // where the pretended program has another byte
bool g_known = true;
// The jumps of the program that runs the game, as they were read in it: 0 none, 1 into it, 2 to somebody else, 3 into it, but another byte behind.
int g_jumps = 0;
void ofTheHost() {}

void theRefusals() {
    using namespace vinco::ownpixels;
    ownpixels::Game found;
    newRun();
    check("the real addresses: all bytes as read, so all are taken", findInGame(found) && found.make && found.lock && g_said.empty(), g_said);
    int caught = 0;
    for (const Expect& e : kExpect) g_wrongAt = e.rva, caught += !findInGame(found);
    check("one other byte at any of them: not on this build", caught == static_cast<int>(std::size(kExpect)), std::to_string(caught));
    ownpixels::find = findInGame, g_said.clear();
    check("... the caller hears it, and nothing at all is done", ask() == -1 && ask() == -1 && alone() && g.did.empty() && !g.depth && g_said.find("other bytes at game+0x4D9DAB0") != std::string::npos, g_said);
    g_wrongAt = 0;
    for (g_jumps = 1; g_jumps <= 3; ++g_jumps) {
        g_said.clear();
        const bool taken = findInGame(found);
        check(g_jumps == 1 ? "jumps into the program that runs the game: taken" : g_jumps == 2 ? "jumps to somebody else: not taken" : "a jump, but another byte behind it: not taken", taken == (g_jumps == 1), g_said);
    }
    g_jumps = 0, g_known = false;
    check("another build is not even read", !findInGame(found));
    g_known = true;

    newRun(), g.guard = false;
    check("without the guard of the lock nothing is drawn", !ask() && alone() && g.did.empty() && !g.depth && g_said.find("guard") != std::string::npos, g_said);

    newRun(), g.noMake = true, ask(), frames(2);
    check("the game makes no texture: refused, not \"another build\", and it is not asked again", ask() == 0 && g.did.empty() && g_said.find("makes no such texture") != std::string::npos, g_said);
    Sleep(1100), frames(70);
    check("... and it ends", alone() && ask() == 0);

    newRun(), ask(), frames(4), g.did.clear(), g.noOpen = true, frames(3);
    check("a texture that does not open: nothing is drawn, the layer is as before", g.did.empty() && g.order == 4 && ask() == 0 && !g.opened, g.did);
    Sleep(1100), frames(70);
    check("... and all four go back", g.did == "back3 back2 back1 back0 " && alone(), g.did);

    newRun(), g.row = 1000, ask(), frames(6);
    check("rows shorter than the picture: closed again, nothing written, and the log has the length", ask() == 0 && !g.opened && g.did.find("draw") == std::string::npos && g_said.find("1000 bytes") != std::string::npos, g_said);

    newRun(), ask(), frames(6), over(), g.breakBack = true, Sleep(1100), frames(70);
    check("a fault while they go back: told, and it does not come again and again", alone() && g_count.state == 2 && ask() == 0 && g_count.state == 3 && g_said.find("giving the textures back: 0xC0000005") != std::string::npos, g_said);
}

void theCard(const char* file) {
    std::vector<uint32_t> p(card::kPoints + 1000, 0x12345678u);
    card::paint(p.data());
    const auto is = [&](int x, int y) { return p[static_cast<size_t>(y) * card::kWidth + x]; };
    check("card: nothing is written behind its end", p[card::kPoints] == 0x12345678u && p.back() == 0x12345678u);
    check("card: red, green, blue, white and skin", is(25, 25) == 0xFF0000FFu && is(115, 25) == 0xFF00FF00u && is(205, 25) == 0xFFFF0000u && is(295, 25) == 0xFFFFFFFFu && is(385, 25) == card::colour(224, 172, 140));
    check("card: sixteen greys from black to white", is(30, 80) == card::grey(0) && is(24 + 15 * 27 + 3, 80) == 0xFFFFFFFFu && is(24 + 8 * 27 + 3, 80) == card::colour(136, 136, 136));
    check("card: the edge is chequered all round", is(0, 0) != is(4, 0) && is(0, 0) == is(4, 4) && is(479, 269) != is(475, 269) && is(0, 135) != is(0, 139));
    check("card: half see-through, nothing, and from nothing to solid", is(60, 180) >> 24 == 128 && is(180, 180) == 0x80000000u && is(260, 180) >> 24 == 0 && is(310, 180) >> 24 == 0 && is(459, 180) >> 24 == 255);
    int white = 0, points = 0;
    for (int y = 110; y < 153; ++y) for (int x = 20; x < 460; ++x) white += is(x, y) == 0xFFFFFFFFu, points += is(x, y) != card::kGround;
    check("card: letters stand there, white and coloured", white > 400 && points > white + 200, std::to_string(white) + " of " + std::to_string(points));
    std::string gaps;
    for (const char* c = "VINCO OWN PIXELS 480 X 270 SMALL WHITE LETTERS RED GREEN BLUE GREY ON DARK IS THE HARDEST"; *c; ++c) if (*c != ' ' && !card::letter(*c)) gaps += *c;
    check("card: every letter it uses is there", gaps.empty(), gaps);
    bool inside = true;
    for (uint32_t i = 0; i < 5000; ++i) inside = inside && card::barAt(i) >= card::kLaneX && card::barAt(i) + card::kBar <= card::kLaneX + card::kLaneWidth;
    std::vector<uint32_t> later = p;
    card::bar(later.data(), 7);
    int changed = 0, elsewhere = 0;
    for (int y = 0; y < card::kHeight; ++y) for (int x = 0; x < card::kWidth; ++x) if (later[static_cast<size_t>(y) * 480 + x] != is(x, y)) ++changed, elsewhere += y < card::kLaneY || y >= card::kLaneY + card::kLaneHeight;
    check("card: the bar moves with every picture, stays in its lane, and nothing else changes", inside && card::barAt(8) - card::barAt(7) == card::kStep && changed == 2 * card::kBar * card::kLaneHeight && !elsewhere, std::to_string(changed));
    if (FILE* f = nullptr; file && !fopen_s(&f, file, "wb") && f) {
        std::fprintf(f, "P6 480 270 255\n");
        for (int i = 0; i < card::kPoints; ++i) for (int s = 0; s < 24; s += 8) std::fputc(static_cast<int>((p[i] >> s & 255) * (p[i] >> 24) / 255), f);
        std::fclose(f);
    }
}
}  // namespace

int main(int count, char** words) {
    theCard(count > 1 ? words[1] : nullptr);
    ownpixels::find = pretend;

    g_tick = false;
    check("not from outside of a script", !ask() && alone());
    g_tick = true;
    g_how.order = 12;
    const bool layer = !ask();
    g_how.order = 10, g_how.x = NAN;
    check("no such layer, no such place, no time: refused, and the game is not even looked at", layer && !ask() && (g_how.x = 0.2f, !ask(0)) && !g.finds && alone());

    check("taken; nothing is done before the game's next frame", ask() == 1 && !alone() && g.did.empty() && g_count.state == 1 && !g.depth);
    frames(4);
    check("one texture in each frame, and nothing is drawn yet", g.did == "make make make make " && g_madeRight && g.all[0]->format == 0x1D, g.did);
    g.did.clear(), frames(5), ask();
    check("then they take turns", g.did == "draw0 draw1 draw2 draw3 draw0 ", g.did);
    check("where and on which layer; the layer is set back, the lock given back, everything closed", g.drawnOn == 10 && g.order == 4 && g.place[0] == 0.2f && g.place[3] == 0.25f && !g.depth && !g.opened && !g.drawnWhileOpen);
    check("counted: pictures, bytes, memory", g_count.frames == 5 && !g_count.missed && g_count.copied == 5 * 518400ull && g_count.held == 4 * 2048ull * 270 && g_count.textures == 4 && g_count.longest > 0 && g_count.all >= g_count.longest,
          std::to_string(g_count.frames) + ", " + std::to_string(g_count.copied));
    const auto& now = g.all[0]->memory;  // the fifth picture
    check("the points arrive in rows of the texture's own length", at(now.data(), 2048, 25, 25) == card::colour(255, 0, 0) && at(now.data(), 2048, 479, 269) == at(now.data(), 2048, 471, 269) && !at(now.data(), 2048, 480, 100));
    check("the bar stands where the fifth picture has it", at(now.data(), 2048, card::barAt(4), 230) == card::kMoving && at(now.data(), 2048, card::barAt(4) - 1, 230) != card::kMoving);
    g_frame += 3, frames(1), g_how.order = 1, ask();
    check("frames without a call are counted", g_count.missed == 3, std::to_string(g_count.missed));
    frames(1);
    check("another layer counts from the next picture on, with the same textures", g.drawnOn == 1 && g.all.size() == 4);

    g.did.clear(), g_how.plain = 1;
    check("other colours: the area before has to go first", ask() == 2 && g_count.state == 2);
    frames(70);
    check("nothing is drawn meanwhile, and nothing goes back before a second is over", g.did.empty() && !alone(), g.did);
    Sleep(1100), frames(1);
    check("then all go back, once each, and nothing is left", g.did == "back3 back2 back1 back0 " && alone(), g.did);
    check("and the other ones are made", ask() == 1 && (frames(5), g.all.size() == 8) && g.all[7]->format == 0x1C && ask() == 1 && g_count.frames == 1 && !g_count.missed);

    g.did.clear(), ask(40), Sleep(80), frames(3);
    check("not said again: nothing is drawn any more", g.did.empty() && !alone(), g.did);
    ask(), Sleep(1100), frames(20);
    check("a second alone is not enough: sixty pictures have to pass as well", g.did.empty() && !alone());
    frames(60), over();
    check("then it is over", g.did == "back7 back6 back5 back4 " && alone() && !g_count.state && !g_count.textures && g.backs == 8, g.did);

    // The end while it is still being made
    g.did.clear(), ask(), frames(2), over(), frames(70), Sleep(1100), frames(1);
    check("ended in the middle of the making: only what was made goes back", g.did == "make make back9 back8 " && alone(), g.did);

    // A fault while a picture is put into the game's list, with the lock taken
    ask(), frames(5), g_said.clear(), g.did.clear(), g.breakAdd = true, frames(1);
    check("a fault: over for this run, told, the lock given back, the layer set back", alone() && g_said.find("own pixels: writing and drawing: 0xC0000005") != std::string::npos && !g.depth && g.lockBack == 1 && g.order == 4, g_said);
    g.breakAdd = false;
    check("... nothing is taken any more, nothing goes back that may still be read, and ending is allowed", !ask() && g_count.state == 3 && over() == 1 && (frames(80), g.did.empty()) && g_count.textures == 4, g.did);
    theRefusals();
    newRun();
    return vtest::finish("ownpixelstest");
}

// ---- the rest of the hook ------------------------------------------------------------------------------------------------------------------
namespace vinco {
void say(const char* format, ...) {
    char line[1024];
    va_list values;
    va_start(values, format);
    std::vsnprintf(line, sizeof line, format, values);
    va_end(values);
    (g_said += line) += '\n';
}
NativeHandler handlerOf(uint64_t id) { return id == 0xE374C7EB303387C6ull ? setOrder : nullptr; }
DWORD tickThread() { return g_tick ? GetCurrentThreadId() : 0; }
uint32_t lockDepth() { return g.guard ? static_cast<uint32_t>(g.depth) : 0; }
void giveLockBack(uint32_t before, const char*) { ++g.lockBack, g.depth = static_cast<int>(before); }
uint8_t* gameBase() { return reinterpret_cast<uint8_t*>(0x140000000ull); }
uint64_t gameSize() { return 0; }
bool knownBuild() { return g_known; }
bool readMemory(const void* from, void* to, size_t bytes) {
    const uintptr_t rva = reinterpret_cast<uintptr_t>(from) - 0x140000000ull;
    if (g_jumps && rva == 0x40) {
        const uint8_t on[6] = {0xFF, 0x25, 0, 0, 0, 0};
        return std::memcpy(to, on, bytes), true;
    }
    if (g_jumps && rva == 0x46) {
        const uint64_t end = g_jumps == 2 ? 0x10000 : reinterpret_cast<uint64_t>(&ofTheHost);
        return std::memcpy(to, &end, bytes), true;
    }
    for (const auto& e : ownpixels::kExpect)
        if (e.rva == rva && bytes == e.count) {
            std::memcpy(to, e.bytes, bytes);
            if (g_jumps && (rva == ownpixels::kOpenRva || rva == ownpixels::kCloseRva)) {
                auto* const b = static_cast<uint8_t*>(to);
                const int32_t away = static_cast<int32_t>(0x40 - static_cast<int64_t>(rva) - 5);
                b[0] = 0xE9, std::memcpy(b + 1, &away, 4), b[5] = 0xCC;
                if (rva == ownpixels::kCloseRva) b[6] = 0xCC;
                if (g_jumps == 3) b[bytes - 1] ^= 1;
            }
            if (rva == g_wrongAt) static_cast<uint8_t*>(to)[bytes - 1] ^= 1;
            return true;
        }
    return false;
}
}  // namespace vinco
