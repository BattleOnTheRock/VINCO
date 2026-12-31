// Snow against a made-up game: the object of the cover, the two pictures and what falls lie as memory at the places the code reads them from.
// Above all: what was changed is back when the row goes off, when the world changes under it, and when the menu goes.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../menu/features/snow.h"
#include "../menu/features/snow_cover.h"
#include "../menu/features/snow_map.h"
#include "../menu/features/snow_tracks.h"
#include "../menu/features/snow_wear.h"
#include "../menu/game/image.h"
#include "../menu/game/own_picture.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/stand_in.h"

namespace snow = vinco::snow;
namespace image = vinco::image;

namespace {
VincoHook g_table;
constexpr uint32_t kImageSize = 0xB06D000;
// The places, written down a second time on purpose.
constexpr uint32_t kCover = 0x92E32C8, kMap = 0x9165038, kBlack = 0xA958670, kWhite = 0x9F361D0, kSquare = 0x6176240, kShare = 0x9E6FFD8, kLit = 0x9E6FEC1, kGrey = 0x87703C8, kPick = 0x9E6FFE8, kKinds = 0x9E6FC60, kCount = 0x9E6FC5C, kFallsNow = 0x9E6FE70, kAmount = 0x9E6FFD0, kKeptAside = 0x9E6FFE0, kClear = 0x90C7260, kFlakeLight = 0xAB4A070;
constexpr uint32_t kLinksOfSnow[] = {0x0F6C919, 0x3A07D10, 0x3A07D1C, 0x5BFE728, 0x3A07945, 0x0E5F985, 0x33A30F6, 0x5BFE88C, 0x0E5F9BC, 0x0E5FBA0, 0x0E5FB90, 0x0E5FA8E, 0x0E5F923, 0x022F352};
constexpr uint32_t kCodeOfSnow[] = {0x3A07962, 0x5780FF0};
constexpr uint32_t kCarByte = 0x4DE6142;  // of the number a vehicle gets
constexpr uint32_t kRainPlaces[] = {0x0E4B224, 0x0206ED7, 0x11A9430}, kRainOn = 0x6ADE5A8, kRainPicture = 0x8FDC520, kRainPhase = 0x8527BC0;  // only for the log
constexpr uint32_t kCodeOfPictures[] = {0x034BEB0, 0x0699250, 0x501F4A0, 0x5204E60};
constexpr uint64_t kSetRain = 0xD97CF029E6C203FAull;

uint8_t* g_at = nullptr;
template <class T>
void put(uint32_t rva, T value) { std::memcpy(g_at + rva, &value, sizeof value); }
template <class T>
T get(uint32_t rva) {
    T value;
    std::memcpy(&value, g_at + rva, sizeof value);
    return value;
}
struct Cover {
    alignas(16) uint8_t raw[0x900];
    template <class T>
    T& at(int off) { return *reinterpret_cast<T*>(raw + off); }
    uint32_t& kind() { return at<uint32_t>(0x220); }
    float& edge() { return at<float>(0x3E8); }
    float& last() { return at<float>(0x3F0); }
    uint64_t& colour() { return at<uint64_t>(0x240); }
    uint64_t& file() { return at<uint64_t>(0x840); }
    float& none() { return at<float>(0x814); }
    float& all() { return at<float>(0x818); }
    uint8_t& warmth() { return at<uint8_t>(0x810); }
} g_cover, g_second;
struct alignas(16) Picture { uint64_t is, rest[4], view; } g_white, g_black, g_grey, g_clear;
alignas(16) uint32_t g_pixel = 0x00FFFFFF;
uint64_t g_view[2];
alignas(16) uint8_t g_kinds[3][0x240];  // the table of what can fall: rain, hail, heavy snow
alignas(16) float g_points[3][8], g_speeds[3][8];  // one point each in the curves of how many drops and how fast they are
uint64_t g_curve[3];
uint64_t& pictureOf(int kind, int which) { return *reinterpret_cast<uint64_t*>(g_kinds[kind] + 8 + which * 8); }
bool lent(int to, int from) {
    for (int k = 0; k < 3; ++k)
        if (pictureOf(to, k) != 0x1111111100000000ull * (from + 1) + k) return false;
    return true;
}
constexpr int kTurnedAt[] = {0x80A, 0x80B, 0x809, 0x811, 0x812};
std::string g_notes, g_log;
std::vector<float> g_rain;
bool g_stands = false;
uint64_t g_now = 1000000;
const float kOwnSquare[4] = {-3584.f, -4096.f, 4608.f, 4096.f};

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t*) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    if (id != kSetRain) return VINCO_CALL_UNKNOWN;
    float f;
    std::memcpy(&f, c, 4);
    g_rain.push_back(f);
    return VINCO_CALL_DONE;
}
// The grid that says what the map covers, as the running game had it on 2026-12-27.
void ownGrid(Cover& c) { c.at<uint32_t>(0xF0) = c.at<uint32_t>(0xF4) = 32768, c.at<uint32_t>(0xFC) = 512, c.at<float>(0x110) = 1384.f, c.at<float>(0x114) = 5616.f; }
bool gridIsOwn(Cover& c) { return c.at<uint32_t>(0xF0) == 32768 && c.at<uint32_t>(0xF4) == 32768 && c.at<uint32_t>(0xFC) == 512 && c.at<float>(0x110) == 1384.f && c.at<float>(0x114) == 5616.f; }
// The game's functions for pictures.
struct Made { Picture picture{}; std::vector<uint32_t> points; bool gone = false; };
struct {
    std::vector<Made*> all;
    bool none = false, breakMake = false, breakBack = false, right = true, other = false;
    int backs = 0;
} g_pictures;
struct Description { uint32_t width, height, sizes, layers; uint8_t format, samples, tiles, kind; };
void describe(void* out, uint8_t format, uint32_t width, uint32_t height, uint32_t sizes, uint8_t samples, uint8_t tiles, uint32_t layers, uint8_t kind) {
    const Description d = {width, height, sizes, layers, format, samples, tiles, kind};
    static_assert(sizeof d <= 0x20);
    std::memcpy(out, &d, sizeof d);
}
void* makePicture(const char* name, const void* description, uint8_t memory, uint32_t use, const void* first, uint32_t flags, uint8_t one, const float* clear, const void* none, void* old) {
    if (g_pictures.breakMake) *reinterpret_cast<volatile int*>(8) = 1;
    if (g_pictures.none) return nullptr;
    Description d;
    std::memcpy(&d, description, sizeof d);
    struct { const uint32_t* points; uint64_t rest[5]; } f;
    std::memcpy(&f, first, sizeof f);
    g_pictures.right = g_pictures.right && !name && !memory && use == 2 && flags == 8 && !one && clear && !clear[0] && !clear[3] && !none && !old && d.format == 0x1C && d.sizes == 1 && !d.samples &&
                       d.tiles == 0xFF && d.layers == 1 && d.kind == 1 && d.width == d.height && !f.rest[1] && !f.rest[2] && !f.rest[3];
    Made* const m = new Made;
    m->picture = {g_pictures.other ? 0x4321ull : 0x1234ull, {}, reinterpret_cast<uint64_t>(g_view)};
    m->points.assign(f.points, f.points + static_cast<std::size_t>(d.width) * d.height);
    g_pictures.all.push_back(m);
    return &m->picture;
}
void pictureGoes(void** picture) {
    if (g_pictures.breakBack) *reinterpret_cast<volatile int*>(8) = 1;
    ++g_pictures.backs;
    for (Made* m : g_pictures.all)
        if (&m->picture == *picture) m->gone = true;
    *picture = nullptr;
}
void clear(Cover& c) { std::memset(c.raw, 0, sizeof c.raw), c.edge() = 512.f, c.last() = 5.f, c.none() = 4.f, c.all() = 2.5f, c.colour() = reinterpret_cast<uint64_t>(&g_white), c.file() = 0x5000, c.raw[0x811] = 1, ownGrid(c); }
void fresh() {
    snow::startAnew();
    clear(g_cover), clear(g_second);
    g_white = {0x1234, {}, reinterpret_cast<uint64_t>(g_view)}, g_black = g_grey = {0x1234, {}, reinterpret_cast<uint64_t>(g_view)};
    put<uint64_t>(kGrey, reinterpret_cast<uint64_t>(&g_grey));
    for (const uint32_t id : kLinksOfSnow)
        for (std::size_t i = 0; i < image::kLinkCount; ++i)
            if (const auto& s = image::kLinks[i].build[0]; image::kLinks[i].id == id) put<int32_t>(s.rva + s.distanceAt, static_cast<int32_t>(static_cast<int64_t>(s.target) - s.rva - s.length));
    for (const uint32_t id : kCodeOfSnow) vtest::putFirstBytes(g_at, id);
    for (const uint32_t id : kCodeOfPictures) vtest::putFirstBytes(g_at, id);
    vtest::putFirstBytes(g_at, 0x4DE6130);
    const uint8_t cars[] = {0xBA, 0x42, 0, 0, 0, 0xBB, 0x41, 0, 0, 0};
    std::memcpy(g_at + kCarByte - 1, cars, sizeof cars);
    for (const uint32_t rva : kRainPlaces) put<uint64_t>(rva, 0);
    g_pictures = {};
    put<uint64_t>(kCover, reinterpret_cast<uint64_t>(&g_cover)), put<uint64_t>(kMap, 0);
    put<uint64_t>(kWhite, reinterpret_cast<uint64_t>(&g_white)), put<uint64_t>(kBlack, reinterpret_cast<uint64_t>(&g_black));
    put<float>(kShare, -1.f), put<uint8_t>(kLit, 0), put<int32_t>(kPick, -1), put<uint32_t>(kCount, 3), put<uint64_t>(kKinds, reinterpret_cast<uint64_t>(g_kinds));
    const uint32_t names[] = {0xE947723D, 0x62F8544C, 0x0B98D9AA};
    for (int i = 0; i < 3; ++i) std::memcpy(g_kinds[i], &names[i], 4);
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) pictureOf(i, k) = 0x1111111100000000ull * (i + 1) + k;
    for (int i = 0; i < 3; ++i) g_points[i][4] = 0.3f, std::memcpy(g_kinds[i] + 0x98, &(g_curve[i] = reinterpret_cast<uint64_t>(g_points[i])), 8), g_kinds[i][0xA0] = 1, g_kinds[i][0xA1] = 0;
    for (int i = 0; i < 3; ++i) {
        const uint64_t at = reinterpret_cast<uint64_t>(g_speeds[i]);
        const float box = 15.f;
        g_speeds[i][4] = 5.f, g_speeds[i][5] = 6.f, std::memcpy(g_kinds[i] + 0x60, &at, 8), g_kinds[i][0x68] = 1, std::memcpy(g_kinds[i] + 0x128, &box, 4);
    }
    put<uint64_t>(kFallsNow, 0);
    put<float>(kAmount, -1.f), put<float>(kKeptAside, -1.f);
    g_pixel = 0x00FFFFFF, g_clear = {0x1234, {}, reinterpret_cast<uint64_t>(g_view)}, g_clear.rest[2] = reinterpret_cast<uint64_t>(&g_pixel), put<uint64_t>(kClear, reinterpret_cast<uint64_t>(&g_clear));
    std::memcpy(g_at + kSquare, kOwnSquare, 16);
    g_notes.clear(), g_log.clear(), g_rain.clear(), g_stands = false;
    image::startAnew();
}
void run(snow::Wish wish, int ticks = 40) {
    for (int i = 0; i < ticks; ++i) snow::tick(wish, g_now += 50);
}
bool switchesOwn(Cover& c) { return !c.raw[0x80A] && !c.raw[0x80B] && !c.raw[0x809] && c.raw[0x811] == 1 && !c.raw[0x812]; }
bool squareIsOwn() { return !std::memcmp(g_at + kSquare, kOwnSquare, 16); }
bool allBack(Cover& c) { return c.none() == 4.f && c.all() == 2.5f && c.colour() == reinterpret_cast<uint64_t>(&g_white) && !c.kind() && !c.warmth() && !get<uint64_t>(kMap) && squareIsOwn() && get<float>(kShare) == -1.f && !get<uint8_t>(kLit) && get<int32_t>(kPick) == -1 && switchesOwn(c) && get<float>(kAmount) == -1.f && get<float>(kKeptAside) == -1.f && g_pixel == 0x00FFFFFF && gridIsOwn(c); }
bool noted(const char* part) { return g_notes.find(part) != std::string::npos; }

void theGround() {
    fresh();
    run({});
    check("nothing wished: nothing is touched", allBack(g_cover) && g_cover.last() == 5.f && g_rain.empty());
    run({2, 0});
    check("thick: the second kind, at any warmth", g_cover.kind() == 2 && g_cover.warmth() == 1);
    check("thick: the white picture stands for the map", get<uint64_t>(kMap) == reinterpret_cast<uint64_t>(&g_white));
    check("thick: the square is away from the city", !squareIsOwn() && get<float>(kSquare) > 8000.f);
    check("thick: the game is made to work it out anew", g_cover.last() == 90000.f && !snow::lies());
    g_cover.edge() = 0.f, g_cover.last() = 7.f;
    run({2, 0});
    check("it lies: nobody nudges any more", snow::lies() && g_cover.last() == 7.f);
    run({1, 0});
    check("thin: the third kind", g_cover.kind() == 3 && g_cover.last() == 90000.f);
    check("the ground alone lets no rain be set", g_rain.empty() && get<float>(kShare) == -1.f);
    run({}, 1);
    check("off: everything is back with the first tick", allBack(g_cover) && !snow::lies());
    check("off: the game works it out anew", g_cover.last() == 90000.f);
    run({2, 0});
    check("on again", g_cover.kind() == 2);
    snow::stop(), snow::stop();
    check("the menu goes: everything is back, twice does no harm", allBack(g_cover));
    fresh();
    g_cover.warmth() = 1;
    run({2, 0}), run({});
    check("what stood there before comes back, not a zero", g_cover.warmth() == 1 && !g_cover.kind());
}
void theWorldChanges() {
    fresh();
    run({2, 0});
    put<uint64_t>(kCover, 0);
    run({2, 0});
    check("a load, no cover for a moment: nothing happens, nothing is said", g_notes.empty());
    const Cover old = g_cover;
    put<uint64_t>(kCover, reinterpret_cast<uint64_t>(&g_second));
    run({2, 0});
    check("a new world: snow on the new cover", g_second.kind() == 2 && g_second.warmth() == 1 && get<uint64_t>(kMap));
    check("a new world: nothing is written into the old one", !std::memcmp(&old, &g_cover, sizeof old));
    run({});
    check("a new world: off gives everything back", allBack(g_second) && !std::memcmp(&old, &g_cover, sizeof old));
    fresh();
    run({2, 0});
    put<uint64_t>(kCover, 0);
    run({}, 1);
    check("off while there is no cover: map and square are back", !get<uint64_t>(kMap) && squareIsOwn());
}
void others() {
    fresh();
    g_cover.kind() = 3;
    run({2, 0});
    check("another mod has the snow: it is left alone, said once", g_cover.kind() == 3 && !get<uint64_t>(kMap) && squareIsOwn() && noted("another mod") && g_notes.find("another mod") == g_notes.rfind("another mod"), g_notes);
    run({}), g_cover.kind() = 0, run({2, 0});
    check("off and on: it is asked again", g_cover.kind() == 2);
    put<uint64_t>(kMap, 0x77770000ull);
    run({}, 1);
    check("somebody has put another map since: his stays", get<uint64_t>(kMap) == 0x77770000ull && !g_cover.kind());
}
void notPossible() {
    for (const uint32_t id : kLinksOfSnow) {
        fresh();
        for (std::size_t i = 0; i < image::kLinkCount; ++i)
            if (const auto& s = image::kLinks[i].build[0]; image::kLinks[i].id == id) put<int32_t>(s.rva + s.distanceAt, 77);
        image::startAnew();
        run({2, 3});
        check("a place is elsewhere: nothing is touched", allBack(g_cover) && g_rain.empty() && !snow::whyNot().empty() && noted("not possible"));
    }
    for (const uint32_t id : kCodeOfSnow) {
        fresh();
        g_at[id] ^= 0xFF;
        image::startAnew();
        run({2, 3});
        check("other code: nothing is touched", allBack(g_cover) && g_rain.empty() && noted("not possible"));
    }
    fresh();
    g_white.is = 0x9999;
    run({2, 0});
    check("the white picture is something else: nothing is touched", allBack(g_cover) && noted("white picture"));
    fresh();
    put<uint64_t>(kWhite, 0);
    run({2, 0});
    check("no white picture: nothing is touched", allBack(g_cover) && noted("white picture"));
    fresh();
    std::memset(g_at + kSquare, 0x11, 16);
    run({2, 0});
    check("another square: it stays as it is, the snow lies outside", g_cover.kind() == 2 && g_at[kSquare] == 0x11);
    run({});
}
float amountAt(Cover& c, float degrees) {  // as the game works it out
    return c.warmth() ? 1.f : std::clamp((c.none() - degrees) / (c.none() - c.all()), 0.f, 1.f);
}
void theLook() {
    const uint64_t white = reinterpret_cast<uint64_t>(&g_white), grey = reinterpret_cast<uint64_t>(&g_grey);
    for (const float amount : {0.75f, 0.5f, 0.25f}) {
        fresh();
        snow::look({amount});
        run({2, 0});
        for (const float degrees : {-10.f, 26.f, 45.f}) check("the amount, whatever the temperature", std::fabs(amountAt(g_cover, degrees) - amount) < 0.01f);
        snow::look({});
        run({2, 0}, 1);
        check("back to all of it at once", amountAt(g_cover, 26.f) == 1.f);
        run({}, 1);
        check("off: the game's own weighing is back", allBack(g_cover));
    }
    fresh();
    snow::Look real;
    real.byWarmth = true;
    snow::look(real);
    run({2, 0});
    check("by the real degrees: all of it in the frost, none when it is warm", g_cover.kind() == 2 && amountAt(g_cover, -5.f) == 1.f && std::fabs(amountAt(g_cover, 3.25f) - 0.5f) < 0.01f && amountAt(g_cover, 4.f) == 0.f);
    snow::look({});
    run({2, 0}, 1);
    check("by the real degrees, and back: all of it again", amountAt(g_cover, 26.f) == 1.f);
    run({}, 1);
    check("by the real degrees, off: the game's own weighing is back", allBack(g_cover));
    fresh();
    snow::look({1.f, true, true});
    run({2, 0});
    check("grey: not before the snow is drawn", g_cover.colour() == white && get<uint64_t>(kMap) == grey);
    g_cover.edge() = 0.f, g_cover.file() = 0;
    run({2, 0});
    check("grey: not while the game has no pictures", g_cover.colour() == white);
    g_cover.file() = 0x5000;
    run({2, 0});
    check("grey: the colour and the map", g_cover.colour() == grey && get<uint64_t>(kMap) == grey);
    snow::look({1.f, false, false});
    run({2, 0}, 1);
    check("white again without going off", g_cover.colour() == white && get<uint64_t>(kMap) == white);
    snow::look({0.5f, true, true});
    run({2, 0}, 1), run({}, 1);
    check("grey, then off: everything is back", allBack(g_cover));
    // The game lets go of its pictures and gets them again: the entry is written anew, and what stood there before is no good any more.
    const uint64_t second = reinterpret_cast<uint64_t>(&g_black);
    run({2, 0}, 1), g_cover.edge() = 0.f, run({2, 0});
    g_cover.colour() = second;
    run({2, 0});
    check("the game writes its picture anew: grey again", g_cover.colour() == grey);
    run({}, 1);
    check("the game writes its picture anew: off gives back the new one", g_cover.colour() == second);
    g_cover.colour() = white;
    run({2, 0});
    g_cover.colour() = second;
    run({}, 1);
    check("written anew just before off: it stays", g_cover.colour() == second);
    g_cover.colour() = white;
    g_second.edge() = 0.f;
    run({2, 0}), put<uint64_t>(kCover, reinterpret_cast<uint64_t>(&g_second)), run({2, 0});
    check("a new world gets the same look", g_second.colour() == grey && get<uint64_t>(kMap) == grey);
    run({}, 1);
    check("a new world: off gives everything back there", allBack(g_second));
    fresh();
    g_cover.edge() = 0.f;
    put<uint64_t>(kGrey, 0), snow::look({1.f, true, true});
    run({2, 0});
    check("no grey picture: the white ones stay", g_cover.colour() == white && get<uint64_t>(kMap) == white);
    run({});
}
// The numbers of the look: two sets of thirteen in a buffer, changed only while they are what we know, and given back to the last bit.
struct Numbers { uint64_t is, kind, more, at, rest[8]; float sets[26]; };
Numbers g_snowOnes, g_bareOnes;
void fill(Numbers& n, float relief) {
    n = {}, n.kind = 0x0108003400000002ull, n.at = reinterpret_cast<uint64_t>(n.sets);
    for (int i = 0; i < 26; ++i) n.sets[i] = i % 13 == 9 ? relief : 0.1f * static_cast<float>(i + 1);
}
void theNumbers() {
    const auto begin = [] {
        fresh(), fill(g_snowOnes, 1.246f), fill(g_bareOnes, 0.1f);
        for (Cover* c : {&g_cover, &g_second}) c->at<uint64_t>(0x2B0) = reinterpret_cast<uint64_t>(&g_snowOnes), c->at<uint64_t>(0x2A0) = reinterpret_cast<uint64_t>(&g_bareOnes);
    };
    const auto own = [] { Numbers n; fill(n, 1.246f); return !std::memcmp(n.sets, g_snowOnes.sets, sizeof n.sets); };
    const auto one = [](int number, float value) { snow::Look l; l.number = number, l.value = value; return l; };
    const uint64_t snowOnes = reinterpret_cast<uint64_t>(&g_snowOnes), bareOnes = reinterpret_cast<uint64_t>(&g_bareOnes);
    begin(), run({2, 0});
    check("numbers: the plain look touches none", own());
    snow::look(one(9, 4.f)), run({2, 0});
    check("numbers: one of them, in both sets", g_snowOnes.sets[9] == 4.f && g_snowOnes.sets[22] == 4.f && g_snowOnes.sets[8] == 0.1f * 9);
    snow::look(one(0, 0.4f)), run({2, 0});
    check("numbers: another one, the first is back", g_snowOnes.sets[0] == 0.4f && g_snowOnes.sets[9] == 1.246f);
    snow::look({}), run({2, 0}, 1);
    check("numbers: the plain look has them back", own());
    snow::look(one(12, 0.2f)), run({2, 0}), run({}, 1);
    check("numbers: off gives them back", own());
    run({2, 0}), g_snowOnes.sets[12] = 0.9f, run({}, 1);
    check("numbers: what somebody else wrote stays", g_snowOnes.sets[12] == 0.9f);
    snow::Look bare;
    bare.barePair = true;
    begin(), snow::look(bare), run({2, 0});
    check("numbers: the bare ones in the place of the snow's", g_cover.at<uint64_t>(0x2B0) == bareOnes);
    run({}, 1);
    check("numbers: and out again", g_cover.at<uint64_t>(0x2B0) == snowOnes && own());
    begin(), g_snowOnes.kind = 7, snow::look(one(9, 4.f)), run({2, 0});
    check("numbers: another kind of buffer is left alone", own());
    begin(), g_snowOnes.sets[3] = NAN, snow::look(one(9, 4.f)), run({2, 0});
    check("numbers: nonsense is left alone", g_snowOnes.sets[9] == 1.246f);
    run({}, 1);
    snow::Look black;
    black.blackColour = true;
    begin(), g_cover.edge() = 0.f, snow::look(black), run({2, 0});
    check("the black colour", g_cover.colour() == get<uint64_t>(kBlack));
    snow::look({1.f, true, false}), run({2, 0}, 2);
    check("from black to grey", g_cover.colour() == reinterpret_cast<uint64_t>(&g_grey));
    run({}, 1);
    check("the colour is back", g_cover.colour() == reinterpret_cast<uint64_t>(&g_white));
}
void whatFalls() {
    fresh();
    run({0, 2}, 3);
    check("falling: all of it is snow, lit, and asked for each tick", get<float>(kShare) == 1.f && get<uint8_t>(kLit) == 1 && get<float>(kAmount) == 0.6f && get<float>(kKeptAside) == 0.6f && g_rain.empty());
    check("falling alone leaves the ground alone", !g_cover.kind() && !get<uint64_t>(kMap) && squareIsOwn());
    g_stands = true;
    run({0, 2}, 3);
    check("in the game's own pause nothing is asked for", g_rain.empty());
    g_stands = false;
    run({}, 1);
    check("falling off: share and light are back", allBack(g_cover));
    put<float>(kShare, 0.25f);
    run({0, 3}, 2), run({}, 1);
    check("a share that stood there before comes back", get<float>(kShare) == 0.25f);
}
// The row "Falling snow": real flakes, and the number of the row says how many there are. And nothing at all under a rain cloud.
void theRow() {
    const auto many = [] { return g_points[2][4]; };
    fresh();
    snow::look(snow::rowsLook());
    run({0, 1}, 2);
    const float few = many();
    check("the row: heavy snow by its own name, not the hail", get<int32_t>(kPick) == 2 && get<float>(kShare) == -1.f && snow::snows());
    run({0, 2}, 2);
    const float some = many();
    run({0, 3}, 2);
    check("the row: more flakes with each step", few > 0.3f && few < some && some < many() && many() == 20.f);
    run({2, 0, true}, 3);
    check("dry: nothing falls, and the kind of snow has its own numbers", get<float>(kAmount) == 0.f && get<float>(kKeptAside) == 0.f && many() == 0.3f && get<int32_t>(kPick) == -1 && get<float>(kShare) == -1.f && !snow::snows() && g_cover.kind() == 2);
    run({2, 2, true}, 2);
    check("flakes come before dry", get<float>(kAmount) == 0.6f && snow::snows());
    run({2, 0, false}, 2);
    check("no longer dry: what falls is the weather's again", get<float>(kAmount) == -1.f && g_cover.kind() == 2);
    run({0, 0, true}, 2), run({}, 1);
    check("the row and dry off: all is back", allBack(g_cover) && many() == 0.3f && !snow::snows());
    run({2, 0, true}, 2), snow::stop();
    check("the menu goes while it is dry: all is back", allBack(g_cover));
}
void thePictures() {
    fresh();
    snow::Look l;
    l.flakes = snow::kHeavySnow, l.pictures = snow::kHail;
    snow::look(l);
    run({0, 3}, 3);
    check("heavy snow borrows the hail's three pictures", lent(2, 1) && lent(1, 1) && lent(0, 0));
    alignas(16) struct { int32_t kind; float a, much; } now = {2, 0.f, 0.75f};
    put<uint64_t>(kFallsNow, reinterpret_cast<uint64_t>(&now));
    const std::string told = snow::status();
    check("the line says what falls, how much and with which pictures", told.find("falling now 2 at 0.75 with borrowed pictures") != std::string::npos);
    l.pictures = 0, snow::look(l);
    run({0, 3}, 1);
    check("own pictures again while it falls", lent(2, 2));
    l.pictures = snow::kHail, snow::look(l);
    run({0, 3}, 1);
    snow::look({}), run({0, 3}, 1);
    check("another kind falls: the pictures are back", lent(2, 2));
    snow::look(l), run({0, 3}, 1), run({}, 1);
    check("off: the pictures are back", lent(2, 2) && allBack(g_cover));
    snow::look(l), run({0, 3}, 1), snow::stop();
    check("the menu goes: the pictures are back", lent(2, 2));
    snow::look(l), run({0, 3}, 1);
    pictureOf(2, 1) = 77;
    snow::stop();
    check("a key somebody else changed is left alone", pictureOf(2, 1) == 77 && pictureOf(2, 0) == 0x3333333300000000ull);
    fresh();
    l.pictures = 0x12345678, snow::look(l), run({0, 3}, 1);
    check("a kind the game has not lends nothing", lent(2, 2));
    l.pictures = snow::kHeavySnow, snow::look(l), run({0, 3}, 1);
    check("nobody borrows from itself", lent(2, 2));
}
void theTint() {
    fresh();
    snow::Look l;
    l.tint = 0x544E4A, snow::look(l);
    g_cover.edge() = 0.f;
    run({2, 0});
    const auto shows = [](std::size_t i, uint32_t what) { return g_pictures.all.size() > i && g_pictures.all[i]->points == std::vector<uint32_t>(16, what) && g_cover.colour() == reinterpret_cast<uint64_t>(&g_pictures.all[i]->picture); };
    check("a colour of our own: one small picture is made and the snow has it", g_pictures.all.size() == 1 && g_pictures.right && shows(0, 0xFF544E4A) && snow::status().find("colour painted") != std::string::npos);
    l.tint = 0x7E756F, snow::look(l), run({2, 0});
    check("another colour: a new picture, and the old one waits", g_pictures.all.size() == 2 && shows(1, 0xFF7E756F) && !g_pictures.all[1]->gone);
    l.tintFourth = 0x80, snow::look(l), run({2, 0});
    check("... and the fourth number of its points is as asked", g_pictures.all.size() == 3 && shows(2, 0x807E756F));
    l.tintFourth = 0xFF, snow::look(l), run({2, 0});
    check("... and back", g_pictures.all.size() == 4 && shows(3, 0xFF7E756F));
    snow::look(l), run({2, 0});
    check("the same colour again makes none", g_pictures.all.size() == 4 && shows(3, 0xFF7E756F));
    snow::look({}), run({2, 0});
    check("no colour of our own: both are back while it lies", g_cover.colour() == reinterpret_cast<uint64_t>(&g_white));
    snow::look(l), run({2, 0}), run({}, 1);
    check("off: both are back", allBack(g_cover));
    g_cover.edge() = 0.f, snow::look(l), run({2, 0}), snow::stop();
    check("the menu goes: both are back", allBack(g_cover));
    fresh();
    g_pictures.none = true, g_cover.edge() = 0.f, snow::look(l), run({2, 0});
    check("the game makes no picture: the snow keeps its own, said once", g_cover.kind() == 2 && g_cover.colour() == reinterpret_cast<uint64_t>(&g_white) && g_log.find("no colour of our own") != std::string::npos && g_log.find("no colour of our own") == g_log.rfind("no colour of our own"));
    fresh();
    g_pictures.other = true, g_cover.edge() = 0.f, snow::look(l), run({2, 0});
    check("a picture of another kind is never shown", g_pictures.all.size() == 1 && g_cover.colour() == reinterpret_cast<uint64_t>(&g_white) && !g_pictures.backs);
}
void theDrops() {
    const auto many = [](int kind) { return g_points[kind][4]; };
    fresh();
    snow::Look l;
    l.flakes = snow::kHeavySnow, l.drops = 6.f, snow::look(l);
    run({0, 3}, 3);
    check("more flakes: only of the kind that falls", many(2) == 6.f && many(1) == 0.3f && many(0) == 0.3f);
    l.drops = 20.f, snow::look(l), run({0, 3}, 1);
    check("still more", many(2) == 20.f);
    l.drops = 900.f, snow::look(l), run({0, 3}, 2);
    check("never more than the heaviest rain", many(2) == 30.f);
    l.drops = 0.f, snow::look(l), run({0, 3}, 1);
    check("its own number again while it falls", many(2) == 0.3f);
    l.drops = 6.f, snow::look(l), run({0, 3}, 1), run({}, 1);
    check("off: its own number", many(2) == 0.3f && allBack(g_cover));
    snow::look(l), run({0, 3}, 1), snow::stop();
    check("the menu goes: its own number", many(2) == 0.3f);
    snow::look(l), run({0, 3}, 1), g_points[2][4] = 5.f, snow::stop();
    check("a number somebody else changed is left alone", many(2) == 5.f);
    fresh();
    g_kinds[2][0xA0] = 3, snow::look(l), run({0, 3}, 1);
    check("a curve with more points is not touched", many(2) == 0.3f);
    const auto box = [](int kind) { float f; std::memcpy(&f, g_kinds[kind] + 0x128, 4); return f; };
    fresh();
    snow::look({});
    run({0, 3}, 2);
    check("the plain look changes neither speed nor box", g_speeds[2][4] == 5.f && box(2) == 15.f);
    l.slowest = 1.5f, l.fastest = 2.5f, l.box = 8.f, snow::look(l), run({0, 3}, 2);
    check("slower and nearer: only the kind that falls", g_speeds[2][4] == 1.5f && g_speeds[2][5] == 2.5f && box(2) == 8.f && g_speeds[1][4] == 5.f && box(1) == 15.f);
    l.box = 0.1f, snow::look(l), run({0, 3}, 1);
    check("the box never gets tiny", box(2) == 3.f);
    run({}, 1);
    check("off: speed and box are its own", g_speeds[2][4] == 5.f && g_speeds[2][5] == 6.f && box(2) == 15.f);
}
void theGlow() {
    const auto shines = [](int i) { return get<float>(kFlakeLight + i * 4); };
    const auto weather = [] { for (int i = 0; i < 3; ++i) put<float>(kFlakeLight + i * 4, -1.f); };
    fresh(), weather();
    snow::Look l;
    l.flakes = snow::kHeavySnow, snow::look(l), run({0, 3}, 2);
    check("no glow unless asked for", !pictureOf(2, 3) && shines(0) == -1.f && get<uint8_t>(kLit) == 1);
    l.glow = true, l.light = 50.f, l.unlit = true, snow::look(l), run({0, 3}, 2);
    check("glow: the first picture in the fourth place", lent(2, 2) && pictureOf(2, 3) == pictureOf(2, 0) && !pictureOf(1, 3));
    check("light: all three colours, and the second drawing is off", shines(0) == 50.f && shines(1) == 50.f && shines(2) == 50.f && get<uint8_t>(kLit) == 0);
    weather(), run({0, 3}, 1);
    check("light: again after the weather wrote its own", shines(2) == 50.f);
    l.light = 0.f, l.glow = false, snow::look(l), run({0, 3}, 1);
    check("both off again while it falls", !pictureOf(2, 3) && shines(0) == -1.f);
    l.light = 50.f, l.glow = true, snow::look(l), run({0, 3}, 1), run({}, 1);
    check("off: glow and light are back", !pictureOf(2, 3) && lent(2, 2) && shines(1) == -1.f && allBack(g_cover));
    l.wet = 0.2f, snow::look(l);
    check("wet: as it was asked for", snow::wet() == 0.2f);
    l.wet = 7.f, snow::look(l);
    check("wet: never more than all of it", snow::wet() == 1.f);
    snow::look({});
    check("wet: dry again", snow::wet() == 0.f);
}
void theKinds() {
    fresh();
    snow::Look l;
    l.flakes = snow::kHeavySnow;
    snow::look(l);
    run({0, 3}, 2);
    check("a kind of snow: it is picked by its name, and none of it is hail", get<int32_t>(kPick) == 2 && get<float>(kShare) == -1.f && get<float>(kAmount) == 1.f);
    snow::look({});
    run({0, 3}, 1);
    check("back to the hail without going off", get<int32_t>(kPick) == -1 && get<float>(kShare) == 1.f);
    snow::look(l);
    run({0, 3}, 1), run({}, 1);
    check("a kind of snow, then off: everything is back", allBack(g_cover));
    l.flakes = 0x12345678, snow::look(l);
    run({0, 3}, 1);
    check("a kind the game has not: nothing is picked", get<int32_t>(kPick) == -1);
    l.flakes = snow::kHeavySnow, snow::look(l), put<uint32_t>(kCount, 0);
    run({0, 3}, 1);
    check("no table yet: nothing is picked", get<int32_t>(kPick) == -1);
    run({}, 1);
    for (int i = 0; i < 5; ++i) {
        fresh();
        l = {}, l.turned = static_cast<uint8_t>(1 << i), snow::look(l);
        run({2, 0});
        bool only = true;
        for (int k = 0; k < 5; ++k) only = only && (g_cover.raw[kTurnedAt[k]] != (k == 3)) == (k == i);
        check("one switch of the cover is turned, and only that one", only);
        run({}, 1);
        check("the switches go back", allBack(g_cover));
    }
    fresh();
    g_cover.raw[0x80B] = 77;
    run({2, 0});
    check("a switch that is none: nothing is touched", !g_cover.kind() && g_cover.raw[0x80B] == 77 && noted("the switches"));
}
// ---- a map of our own ---------------------------------------------------------------------------------------------------
namespace map = vinco::snowmap;
bool closeTo(float a, float b, float by = 0.01f) { return std::fabs(a - b) <= by; }
void theArea() {
    check("area: the whole world is the grid as the game has it", map::gridOf(map::kWorld) == map::Grid{} && map::areaOf({}) == map::kWorld);
    for (const int side : {256, 512, 1024, 4096, 32768})
        for (const float x : {-746.5f, 0.f, 9000.f}) {
            const map::Area a{x, -x * 2.f, side};
            check("area: into the grid and back", map::areaOf(map::gridOf(a)) == a);
        }
    const map::Grid small = map::gridOf({100.f, 200.f, 512}), smaller = map::gridOf({100.f, 200.f, 256}), even = map::gridOf({100.f, 200.f, 1024});
    check("area: half a tile over is taken off first", small.x == -156.f && small.y == 456.f && smaller.x == -28.f && smaller.y == 328.f && even.x == 100.f && even.y == 200.f);
    const map::Spot first = map::worldOf(map::kWorld, 1024, 0, 0), last = map::worldOf(map::kWorld, 1024, 1023, 1023);
    check("area: the first point is in the north-west, the last in the south-east", closeTo(first.x, -14984.f) && closeTo(first.y, 21984.f) && closeTo(last.x, 17752.f) && closeTo(last.y, -10752.f));
    const map::Spot back = map::pointOf(map::kWorld, 1024, first.x, first.y);
    check("area: from the world to the point", closeTo(back.x, 0.5f) && closeTo(back.y, 0.5f) && map::metresPerPoint(map::kWorld, 1024) == 32.f);
    const map::Area a = map::around(-746.6f, 2883.5f, 256, 1024);
    check("area: it moves by whole points", a.x == -746.5f && a.y == 2883.5f && a.side == 256);
    check("area: only what the grid can take", map::sensible(map::kWorld) && map::sensible(a) && map::sensible({0.f, 0.f, 128}) && !map::sensible({0.f, 0.f, 64}) && !map::sensible({0.f, 0.f, 700}) && !map::sensible({0.f, 0.f, 65536}) && !map::sensible({NAN, 0.f, 512}) && !map::sensible({0.f, 90000.f, 512}));
}
void thePatterns() {
    using map::Pattern;
    const map::Area a{0.f, 0.f, 256};
    const auto at = [&](const std::vector<uint32_t>& p, float x, float y) { const map::Spot s = map::pointOf(a, 64, x, y); return p[static_cast<std::size_t>(s.y) * 64 + static_cast<std::size_t>(s.x)] & 0xFF; };
    const auto white = map::draw(Pattern::white, a, 64, 0.f, 0.f);
    check("patterns: white is snow everywhere", white.size() == 4096 && std::all_of(white.begin(), white.end(), [](uint32_t c) { return c == 0xFFFFFFFFu; }));
    const auto east = map::draw(Pattern::east, a, 64, 20.f, 0.f);
    check("patterns: east", at(east, 22.f, 90.f) == 255 && at(east, 22.f, -90.f) == 255 && at(east, 18.f, 90.f) == 0 && at(east, -100.f, 0.f) == 0);
    const auto quarter = map::draw(Pattern::quarter, a, 64, 20.f, -40.f);
    check("patterns: the quarter to the north-east", at(quarter, 22.f, -38.f) == 255 && at(quarter, 22.f, -42.f) == 0 && at(quarter, 18.f, -38.f) == 0 && at(quarter, 18.f, -42.f) == 0);
    const auto chequer = map::draw(Pattern::chequer, a, 64, 0.f, 0.f, 16.f);
    check("patterns: the chequer has snow to the north-east and to the south-west", at(chequer, 2.f, 2.f) == 255 && at(chequer, -2.f, -2.f) == 255 && at(chequer, 2.f, -2.f) == 0 && at(chequer, -2.f, 2.f) == 0);
    check("patterns: its squares are as large as asked for", at(chequer, 14.f, 2.f) == 255 && at(chequer, 18.f, 2.f) == 0 && at(chequer, -14.f, 2.f) == 0 && at(chequer, -18.f, 2.f) == 255);
    const auto ramp = map::draw(Pattern::ramp, a, 64, 0.f, 0.f, 64.f);
    check("patterns: the ramp climbs to the east", at(ramp, -70.f, 0.f) == 0 && at(ramp, 70.f, 0.f) == 255 && std::abs(static_cast<int>(at(ramp, 2.f, 50.f)) - 131) <= 1);
    check("patterns: where the ramp has a value", closeTo(map::rampAt(64.f, 0.7f), 25.6f) && closeTo(map::rampAt(64.f, 0.3f), -25.6f));
    {   // the patterns that say which place of the picture is read (question 619)
        const auto west = map::draw(Pattern::west, a, 64, 0.f, 0.f), north = map::draw(Pattern::north, a, 64, 0.f, 0.f), south = map::draw(Pattern::south, a, 64, 0.f, 0.f);
        const auto hole = map::draw(Pattern::hole, a, 64, 0.f, 0.f, 64.f), columns = map::draw(Pattern::columns, a, 64, 0.f, 0.f, 16.f), rows = map::draw(Pattern::rows, a, 64, 0.f, 0.f, 16.f);
        check("patterns: a side each", at(west, -70.f, 5.f) == 255 && at(west, 70.f, 5.f) == 0 && at(north, 5.f, 70.f) == 255 && at(north, 5.f, -70.f) == 0 && at(south, 5.f, -70.f) == 255 && at(south, 5.f, 70.f) == 0);
        check("patterns: a hole and white round it", at(hole, 30.f, 30.f) == 0 && at(hole, -30.f, 30.f) == 255 && at(hole, 30.f, -30.f) == 255 && at(hole, 90.f, 30.f) == 255 && at(hole, 30.f, 90.f) == 255);
        const auto grey = [](const std::vector<uint32_t>& p, int column, int row) { return p[static_cast<size_t>(row) * 64 + static_cast<size_t>(column)] & 0xFF; };
        check("patterns: stripes are counted from the first point", grey(columns, 0, 40) == 0 && grey(columns, 15, 0) == 0 && grey(columns, 16, 0) == 255 && grey(columns, 32, 0) == 0 && grey(rows, 40, 0) == 0 && grey(rows, 0, 16) == 255);
    }
    const map::Spot corner = map::cornerOf(map::kWorld, 1024, -746.6f, 2883.5f);
    check("patterns: the edge lies between two points, no more than half a point away", closeTo(std::fmod(corner.x + 15000.f, 32.f), 0.f) && closeTo(std::fmod(22000.f - corner.y, 32.f), 0.f) && std::fabs(corner.x + 746.6f) <= 16.f && std::fabs(corner.y - 2883.5f) <= 16.f);
    check("nothing measured: everything that needs it is shut", !map::mayPatch(map::Measured{}) && !map::mayTrack(map::Measured{}));
    check("the values that stand in snow_map.h are none at all, or good enough for patches", map::mayPatch(map::kMeasured) || (!map::kMeasured.world && !map::kMeasured.small && map::kMeasured.points == 0 && map::kMeasured.threshold == 0.f));
    map::Measured m;
    m.world = true, m.points = 1024, m.threshold = 0.7f;
    check("measured: patches need the map, tracks also a small one", map::mayPatch(m) && !map::mayTrack(m));
    m.small = true, m.leastSide = 512;
    check("measured: half a metre is too coarse for a tyre", !map::mayTrack(m));
    m.leastSide = 256;
    check("measured: a quarter of a metre will do", map::mayTrack(m));
}
snow::Map quarter(map::Area area = {}, int points = 64) { return {map::draw(map::Pattern::quarter, area, points, area.x, area.y), points, area, false}; }
uint64_t ours(std::size_t i) { return i < g_pictures.all.size() ? reinterpret_cast<uint64_t>(&g_pictures.all[i]->picture) : 1; }
void theMap() {
    const uint64_t white = reinterpret_cast<uint64_t>(&g_white);
    fresh();
    snow::map(quarter());
    run({}, 3);
    check("own map: without snow none is made", g_pictures.all.empty() && allBack(g_cover) && snow::mapWaits());
    run({2, 0}, 3);
    check("own map: made once, as the game makes its own", g_pictures.all.size() == 1 && g_pictures.right && g_pictures.all[0]->points == quarter().points);
    check("own map: it stands where the white picture stood", get<uint64_t>(kMap) == ours(0) && snow::mapLies() && !snow::mapWaits() && snow::mapWhyNot().empty());
    check("own map: the whole world needs no other grid", gridIsOwn(g_cover) && !squareIsOwn());
    check("own map: the line says so", snow::status().find("map ours") != std::string::npos && snow::status().find("our map of 64 points over 32768 m") != std::string::npos, snow::status());
    snow::map(quarter({}, 128)), run({2, 0}, 2);
    check("own map: a new one takes its place, the old one is not gone yet", get<uint64_t>(kMap) == ours(1) && !g_pictures.backs && vinco::ownpicture::waiting() == 1);
    run({2, 0}, 50);
    check("own map: the old one waits for enough pictures", !g_pictures.backs);
    run({2, 0}, 30);
    check("own map: then it goes, once", g_pictures.backs == 1 && g_pictures.all[0]->gone && !g_pictures.all[1]->gone);
    snow::map({}), run({2, 0}, 2);
    check("own map: none asked for, the white picture again", get<uint64_t>(kMap) == white && !snow::mapLies());
    run({2, 0}, 100);
    check("own map: and the last one goes too", g_pictures.backs == 2);
    snow::map(quarter()), run({2, 0}, 3), run({}, 1);
    check("own map: snow off, everything is back at once", allBack(g_cover) && g_pictures.backs == 2);
    run({}, 100);
    check("own map: snow off, it still goes later", g_pictures.backs == 3 && !vinco::ownpicture::waiting());
    snow::map(quarter()), run({2, 0}, 3), snow::stop();
    check("own map: the menu goes, nobody is pointed to it any more", allBack(g_cover));

    fresh();
    snow::map(quarter()), run({2, 0}, 3);
    for (int i = 0; i < 70; ++i) snow::tick({2, 0}, g_now);  // many ticks, no time
    snow::map(quarter()), run({2, 0}, 1);
    for (int i = 0; i < 200; ++i) snow::tick({2, 0}, g_now);
    check("own map: many ticks without time do not let it go", !g_pictures.backs);
    g_now += 5000;
    snow::tick({2, 0}, g_now);
    check("own map: time and ticks do", g_pictures.backs == 1);
    for (int i = 0; i < 9; ++i) snow::map(quarter()), snow::tick({2, 0}, g_now += 1);
    check("own map: no more than a few old ones wait, the next one has to as well", vinco::ownpicture::waiting() == vinco::ownpicture::kMostWaiting && snow::mapWaits());
    run({2, 0}, 400);
    check("own map: it is made when there is room again", !snow::mapWaits() && snow::mapLies() && !vinco::ownpicture::waiting());

    // A smaller area is written into the grid of the cover.
    fresh();
    const map::Area small{-746.5f, 2883.5f, 512};
    snow::map(quarter(small)), run({2, 0}, 3);
    check("small area: the grid is its own", g_cover.at<uint32_t>(0xF0) == 512 && g_cover.at<uint32_t>(0xF4) == 512 && g_cover.at<uint32_t>(0xFC) == 512 && g_cover.at<float>(0x110) == -1002.5f && g_cover.at<float>(0x114) == 3139.5f && snow::mapLies());
    const map::Area moved{-740.5f, 2890.5f, 512};
    snow::map(quarter(moved)), run({2, 0}, 3);
    check("small area: it moves along", map::areaOf({g_cover.at<uint32_t>(0xF0), g_cover.at<float>(0x110), g_cover.at<float>(0x114)}) == moved);
    snow::map(quarter()), run({2, 0}, 3);
    check("small area: the whole world again, the grid is back while it lies", gridIsOwn(g_cover) && snow::mapLies());
    snow::map(quarter(small)), run({2, 0}, 3), snow::map({}), run({2, 0}, 3);
    check("small area: the white picture again, the grid is back too", gridIsOwn(g_cover) && get<uint64_t>(kMap) == white);
    snow::map(quarter(small)), run({2, 0}, 3), run({}, 1);
    check("small area: off, everything is back", allBack(g_cover));
    run({}, 400);  // the old pictures are given back first, else the next one waits for room
    snow::map(quarter(small)), run({2, 0}, 3);
    check("small area: ours lies again before somebody changes it", snow::mapLies());
    g_cover.at<float>(0x110) = 7.f;
    run({2, 0}, 12);
    check("small area: somebody else changed the grid: our map goes, his number stays", g_cover.at<float>(0x110) == 7.f && get<uint64_t>(kMap) == white && !snow::mapWhyNot().empty());
    run({}, 1);
    check("small area: his number stays when the snow goes", g_cover.at<float>(0x110) == 7.f && !g_cover.kind());
    fresh();
    snow::map(quarter(small)), run({2, 0}, 3);
    put<uint64_t>(kCover, reinterpret_cast<uint64_t>(&g_second));
    const Cover old = g_cover;
    run({2, 0}, 24);
    check("a new world: the map and its area on the new cover, nothing into the old one", get<uint64_t>(kMap) == ours(0) && g_second.at<uint32_t>(0xF0) == 512 && !std::memcmp(&old, &g_cover, sizeof old));
    run({}, 1);
    check("a new world: off gives everything back there", allBack(g_second));

    // What is not as expected.
    for (const int off : {0xF0, 0xF4, 0xFC, 0x110, 0x114}) {
        fresh();
        g_cover.at<uint32_t>(off) += 1;
        const Cover before = g_cover;
        snow::map(quarter(small)), run({2, 0}, 12);
        check("another grid: no map of ours, the grid is left alone, plain snow", get<uint64_t>(kMap) == white && !std::memcmp(before.raw + 0xF0, g_cover.raw + 0xF0, 0x30) && snow::mapWhyNot().find("grid") != std::string::npos);
        snow::map(quarter()), run({2, 0}, 12);
        check("another grid: nor for the whole world, since nobody knows what it would cover", get<uint64_t>(kMap) == white && !snow::mapLies());
    }
    for (const uint32_t id : kCodeOfPictures) {
        fresh();
        g_at[id] ^= 0xFF;
        image::startAnew();
        snow::map(quarter()), run({2, 0}, 12);
        check("other code for pictures: none is made, plain snow", g_pictures.all.empty() && get<uint64_t>(kMap) == white && !snow::mapWhyNot().empty() && !snow::mapWaits());
    }
    fresh();
    g_pictures.none = true, snow::map(quarter()), run({2, 0}, 12);
    check("the game makes none: plain snow", get<uint64_t>(kMap) == white && snow::mapWhyNot() == "the game made none");
    g_pictures.none = false, snow::map(quarter()), run({2, 0}, 12);
    check("and it may be asked again", snow::mapLies());
    fresh();
    g_pictures.breakMake = true, snow::map(quarter()), run({2, 0}, 12);
    g_pictures.breakMake = false, snow::map(quarter()), run({2, 0}, 12);
    check("a fault while making: none any more in this run, plain snow", g_pictures.all.empty() && get<uint64_t>(kMap) == white && snow::mapWhyNot().find("fault") != std::string::npos);
    fresh();
    g_pictures.other = true, snow::map(quarter()), run({2, 0}, 12);
    check("another kind of picture: it is not used, and not given back either", get<uint64_t>(kMap) == white && !g_pictures.backs);
    fresh();
    snow::map(quarter()), run({2, 0}, 3), snow::map(quarter()), run({2, 0}, 3);
    g_pictures.breakBack = true, run({2, 0}, 100);
    g_pictures.breakBack = false, snow::map(quarter()), run({2, 0}, 100);
    check("a fault while giving back: nothing is made or given back any more", g_pictures.all.size() == 2 && !g_pictures.backs && get<uint64_t>(kMap) == white);
    fresh();
    snow::Map odd = quarter();
    odd.side = 65, snow::map(odd), run({2, 0}, 12);
    check("numbers that do not fit: nothing is made", g_pictures.all.empty() && get<uint64_t>(kMap) == white);

    fresh();
    snow::Map stays = quarter();
    stays.squareStays = true, snow::map(stays), run({2, 0}, 3);
    check("the square stays when it is asked for", squareIsOwn() && snow::mapLies());
    snow::map(quarter()), run({2, 0}, 3);
    check("and goes away again", !squareIsOwn());
    snow::map(stays), run({2, 0}, 3);
    check("and comes back while it lies", squareIsOwn());
    run({}, 1);
    check("the square: off", allBack(g_cover));
    // The square over the picture (questions "snowmapsquare" and "snowmapround").
    fresh();
    const map::Area near_you{-746.5f, 2883.5f, 1024};
    snow::Map over = quarter(near_you);
    const auto corners = [] { map::Corners c{}; for (int i = 0; i < 4; ++i) (&c.x0)[i] = get<float>(kSquare + i * 4); return c; };
    over.frame = map::Frame::square, snow::map(over), run({2, 0}, 3);
    check("the square over the picture: its corners are those of the area, the grid stays", corners().x0 == -1258.5f && corners().y0 == 2371.5f && corners().x1 == -234.5f && corners().y1 == 3395.5f && gridIsOwn(g_cover) && snow::mapLies());
    check("the square over the picture: the points as they are", g_pictures.all.back()->points == over.points);
    over.frame = map::Frame::turned, snow::map(over), run({2, 0}, 3);
    check("turned: the corners are swapped", corners().x0 == -234.5f && corners().y0 == 3395.5f && corners().x1 == -1258.5f && corners().y1 == 2371.5f && snow::mapLies());
    check("turned: the points lie the other way round", std::equal(over.points.rbegin(), over.points.rend(), g_pictures.all.back()->points.begin()));
    snow::map({}), run({2, 0}, 3);
    check("the white picture again: the square is at sea", corners().x0 > 60000.f && get<uint64_t>(kMap) == white);
    snow::map(over), run({2, 0}, 3), run({}, 1);
    check("the square over the picture: off, everything is back", allBack(g_cover) && squareIsOwn());
}
// ---- patches ---------------------------------------------------------------------------------------------------------------
namespace cover = vinco::snowcover;
map::Measured measured(bool small, int points) { map::Measured m; return m.world = true, m.small = small, m.leastSide = small ? 256 : 0, m.points = points, m.threshold = 0.7f, m; }
int byteAt(const std::vector<uint8_t>& p, const cover::Plan& plan, float x, float y) {
    const map::Spot s = map::pointOf(plan.area, plan.points, x, y);
    return static_cast<int>(p[static_cast<std::size_t>(s.y) * static_cast<std::size_t>(plan.points) + static_cast<std::size_t>(s.x)]);
}
void thePatches() {
    bool inside = true, grows = true, same = true, even = true;
    int white[5] = {};
    const float steps[5] = {0.f, 0.25f, 0.5f, 0.75f, 1.f};
    for (int i = 0; i < 4000; ++i) {
        const float x = -900.f + static_cast<float>(i % 80) * 7.f, y = 2700.f + static_cast<float>(i / 80) * 7.f, h = cover::heightAt(x, y, 28.f);
        inside = inside && h >= 0.f && h <= 1.f, same = same && h == cover::heightAt(x, y, 28.f), even = even && std::fabs(h - cover::heightAt(x + 0.05f, y, 28.f)) < 0.05f;
        float before = -2.f;
        for (int k = 0; k < 5; ++k) {
            const float c = cover::coverAt(x, y, steps[k], 1.f);
            grows = grows && c >= before, before = c, white[k] += c > 0.f;
        }
    }
    check("patches: a height between 0 and 1, the same every time, without jumps", inside && same && even);
    check("patches: more snow never means less anywhere", grows);
    check("patches: none, islands, half, holes, all", !white[0] && white[1] > 100 && white[1] < 1500 && white[2] > white[1] + 500 && white[3] > white[2] + 500 && white[3] < 4000 && white[4] == 4000, std::to_string(white[1]) + " " + std::to_string(white[2]) + " " + std::to_string(white[3]));
    const map::Measured m = measured(true, 1024);
    check("patches: the edge lies at the threshold", cover::valueOf(-1.f, m) == 0.f && closeTo(cover::valueOf(0.f, m), 0.7f) && cover::valueOf(1.f, m) == 1.f && cover::valueOf(-0.1f, m) < 0.7f && cover::valueOf(0.1f, m) > 0.7f);
    const cover::Bare b{100.f, 100.f, 26.f};
    check("bare: free in the middle, untouched further away", cover::keepFree(b, 100.f, 100.f, 1.f) == -1.f && cover::keepFree(b, 145.f, 100.f, 1.f) == 1.f && cover::keepFree(b, 145.f, 100.f, -0.5f) == -0.5f && cover::keepFree(b, 100.f, 100.f, -1.f) == -1.f);
    check("nothing measured: no plan at all", !cover::planFor({}, 0.f, 0.f, {}).points);
    const cover::Plan world = cover::planFor(measured(false, 1024), 50.f, 60.f, {});
    check("only the whole world: one plan for everywhere, no petrol station in points of 32 m", world.area == map::kWorld && world.points == 1024 && cover::bareIn(world).empty());
    const cover::Plan here = cover::planFor(m, -746.f, 2883.f, {}), near_ = cover::planFor(m, -700.f, 2883.f, here), far_ = cover::planFor(m, -600.f, 2883.f, here);
    check("a small area: a metre for each point, it stays until you are an eighth away", here.area.side == 1024 && here.area.x == -746.f && near_.area == here.area && far_.area.x == -600.f);
    check("a small area: the petrol station beside it is found", !cover::bareIn(here).empty() && cover::bareIn({{3000.f, -9000.f, 1024}, 1024}).empty());
    cover::Painter p;
    p.begin(here, 1.f, m);
    int calls = 0;
    while (!p.work(100 * 1024) && calls < 99) ++calls;
    check("painting: row by row until it is done", calls == 10 && !p.busy() && p.points().size() == 1024u * 1024u);
    check("painting: all of it lies, but not at the petrol station", byteAt(p.points(), here, -746.f, 2700.f) == 255 && byteAt(p.points(), here, -794.f, 2938.f) == 0);
    p.begin(here, 0.4f, m);
    while (!p.work(100 * 1024)) {}
    bool rim = true;
    for (int i = 0; i < 1024; ++i) rim = rim && p.points()[static_cast<std::size_t>(i)] == p.points()[0] && p.points()[static_cast<std::size_t>(i) * 1024] == p.points()[0];
    check("painting: the outermost points are all the same, since they go on for ever", rim);
}
void theCourse() {
    cover::Course shut{map::Measured{}};
    cover::In in{true, true, -746.f, 2883.f, 1000, 1.f};
    bool any = false;
    for (int i = 0; i < 100; ++i) in.now += 50, any = shut.tick(in) || any;
    check("nothing measured: the course stays shut", !any && !shut.open() && !shut.lies() && !shut.ready());
    cover::Course c(measured(true, 256));
    const auto go = [&](float seconds, bool ground) { int pictures = 0; for (int i = 0; i < static_cast<int>(seconds * 20.f); ++i) in.now += 50, in.ground = ground, pictures += c.tick(in); return pictures; };
    const int first = go(12.f, true);
    check("it begins with little, and there is a picture of it", first >= 1 && c.ready() && c.lies() && closeTo(c.lying(), 12.f / cover::kGrowSeconds, 0.002f));
    const int more = go(cover::kGrowSeconds, true);
    check("it lies after its time, with no more pictures than steps", c.lying() == 1.f && more > 20 && more < 60 && std::count(c.points().begin(), c.points().end(), 255) > 30000, std::to_string(more));
    check("it lies: nothing more to paint", !go(30.f, true));
    in.x += 100.f;
    check("you went on: one picture round the new place", go(5.f, true) == 1 && c.plan().area.x == in.x);
    go(cover::kThawSeconds * 0.5f, false);
    check("it melts slowly", c.lies() && closeTo(c.lying(), 0.5f, 0.01f));
    go(cover::kThawSeconds * 0.5f + 5.f, false);
    check("then nothing lies", !c.lies() && std::count(c.points().begin(), c.points().end(), 0) == 256 * 256 && !go(20.f, false));
    go(20.f, true);
    in.now += 600000, c.tick(in);
    check("a game that stood still for ten minutes has no more snow", c.lying() < 0.1f);
    in.on = false, c.tick(in);
    check("off: it forgets everything", !c.lies() && !c.ready() && c.points().empty());
}
// ---- tracks ----------------------------------------------------------------------------------------------------------------
namespace track = vinco::snowtracks;
namespace wear = vinco::snowwear;
// What the graphics card makes of the points between them, and how wide a line is that lies bare across a way there. As thin.py tried it before it was built.
float between(const std::vector<uint8_t>& p, const cover::Plan& plan, float x, float y) {
    const map::Spot s = map::pointOf(plan.area, plan.points, x, y);
    const float px = std::clamp(s.x - 0.5f, 0.f, static_cast<float>(plan.points) - 1.001f), py = std::clamp(s.y - 0.5f, 0.f, static_cast<float>(plan.points) - 1.001f);
    const std::size_t c = static_cast<std::size_t>(px), r = static_cast<std::size_t>(py), n = static_cast<std::size_t>(plan.points);
    const float u = px - static_cast<float>(c), v = py - static_cast<float>(r);
    const auto at = [&](std::size_t q, std::size_t w) { return static_cast<float>(p[w * n + q]) / 255.f; };
    return (at(c, r) * (1.f - u) + at(c + 1, r) * u) * (1.f - v) + (at(c, r + 1) * (1.f - u) + at(c + 1, r + 1) * u) * v;
}
float bareWidth(const std::vector<uint8_t>& p, const cover::Plan& plan, float x, float y, float ax, float ay, float threshold) {  // across the way (ax, ay) through that spot
    int bare = 0;
    for (int i = -100; i <= 100; ++i) bare += between(p, plan, x - ay * static_cast<float>(i) * 0.01f, y + ax * static_cast<float>(i) * 0.01f) < threshold;
    return static_cast<float>(bare) * 0.01f;
}
std::vector<uint8_t> pressedInto(const track::Tracks& t, const cover::Plan& plan, const map::Measured& m) {
    std::vector<uint8_t> p(static_cast<std::size_t>(plan.points) * static_cast<std::size_t>(plan.points), uint8_t{255});
    return t.press(plan.area, plan.points, m, 0, plan.points, p.data()), p;
}
void drive(track::Wheels& w, track::Tracks& t, track::Car& car, uint64_t& now, float to, float step = 0.1f) {  // straight on, `to` metres, below 0 backwards
    const float s = -std::sin(car.heading) * (to < 0.f ? -step : step), k = std::cos(car.heading) * (to < 0.f ? -step : step);
    for (int i = 0; i < static_cast<int>(std::fabs(to) / step + 0.5f); ++i) car.x += s, car.y += k, now += 16, w.roll(car, now, t);
}
void theWheels() {
    track::Tracks t;
    track::Wheels w;
    track::Car car;  // heading 0: north
    uint64_t now = 1000;
    w.roll(car, now, t), drive(w, t, car, now, 20.f);
    check("tracks: twenty metres straight on are four lines of two strokes", t.count() == 8, std::to_string(t.count()));
    float least = 9.f, most = -9.f;
    for (const track::Track& s : t.all()) least = std::min(least, s.ax), most = std::max(most, s.ax);
    check("tracks: as far apart as the wheels", closeTo(least, -0.8f) && closeTo(most, 0.8f));
    drive(w, t, car, now, -6.f);
    bool along = true;
    for (const track::Track& s : t.all()) along = along && closeTo(std::fabs(s.ax), 0.8f) && closeTo(std::fabs(s.bx), 0.8f);
    check("tracks: backwards in the same lines, new strokes and none cut short", t.count() == 12 && along && closeTo(t.all()[2].by, t.all()[0].by) == false, std::to_string(t.count()));
    car.x = 500.f, now += 16, w.roll(car, now, t);
    check("tracks: another place is no stroke", t.count() == 12);
    drive(w, t, car, now, 1.f);
    const std::size_t there = t.count();
    car.speed = 0.f, now += 60000, w.roll(car, now, t), car.y += 5.f, now += 16, w.roll(car, now, t);
    check("tracks: nor is a jump of five metres of a car that stood", t.count() == there);
    t.forget(), w.lift(), car = {}, car.speed = 50.f, w.roll(car, now, t);
    for (int i = 0; i < 40; ++i) car.y += 5.f, now += 100, w.roll(car, now, t);
    check("tracks: 180 kph at ten pictures a second are still tracks", t.count() >= 60 && closeTo(t.all().back().by, car.y - car.halfLength), std::to_string(t.count()));

    t.forget(), w.lift(), car = {}, car.two = true;
    w.roll(car, now, t), drive(w, t, car, now, 10.f);
    check("tracks: a motorcycle has its wheels one behind the other", t.count() == 2 && closeTo(t.all()[0].ax, 0.f) && closeTo(t.all()[1].ax, 0.f));
    t.forget(), w.lift(), car = {}, car.own = false, car.behind = true;
    w.roll(car, now, t), drive(w, t, car, now, 10.f);
    check("tracks: others and trailers only with the wheels at the back", t.count() == 2 && !t.all()[0].own && t.all()[0].ay < -1.f && t.freshOther() && !t.freshOwn());

    for (const float radius : {10.f, 100.f, 400.f}) {  // a bend to the left: no stroke may cut it, however slowly it turns
        t.forget(), w.lift(), car = {};
        const int steps = static_cast<int>(radius * 0.3f * 6.283f / 0.4f);
        for (int i = 0; i <= steps; ++i) {
            const float a = static_cast<float>(i) * 0.4f / radius;
            car.x = radius * std::cos(a), car.y = radius * std::sin(a), car.heading = a, now += 16, w.roll(car, now, t);
        }
        float off = 0.f;
        const float inner = std::hypot(radius - 0.8f, 1.4f), outer = std::hypot(radius + 0.8f, 1.4f);
        for (const track::Track& s : t.all())
            for (const float part : {0.f, 0.25f, 0.5f, 0.75f, 1.f}) {
                const float r = std::hypot(s.ax + (s.bx - s.ax) * part, s.ay + (s.by - s.ay) * part);
                off = std::max(off, std::min(std::fabs(r - inner), std::fabs(r - outer)));
            }
        const float metres = static_cast<float>(steps) * 0.4f;
        check("tracks: in a bend the strokes stay on the way, and there are few of them", off < 0.05f && static_cast<float>(t.count()) < 4.f * (metres / 0.9f + 2.f), std::to_string(radius) + ": " + std::to_string(off) + " " + std::to_string(t.count()));
    }
}
void theHour() {  // the flakes of the rows go with the hour, those of a test do not
    snow::daylight(false);
    const snow::Look night = snow::rowsLook();
    snow::daylight(true);
    const snow::Look day = snow::rowsLook();
    check("flakes: small and further away by day, large and near at night", day.flakes == snow::kLightSnow && night.flakes == snow::kHeavySnow && day.box > night.box);
    check("flakes: nothing else of the look depends on the hour", day.tint == night.tint && day.slowest == night.slowest && day.fastest == night.fastest);
    snow::daylight(false);
}
void theSky() {  // the tone belongs to the sky of heavy rain (726, 727)
    fresh();
    snow::underRainSky(false), snow::look(snow::rowsLook());
    g_cover.edge() = 0.f;
    run({2, 0});
    check("sky: the game's own picture under any other one", !snow::rowsLook().tint && g_pictures.all.empty());
    snow::underRainSky(true), run({2, 0});
    check("sky: the tone under heavy rain, its fourth number 0", g_pictures.all.size() == 1 && g_pictures.all[0]->points == std::vector<uint32_t>(16, 0x00D2CADA) && snow::status().find("colour painted") != std::string::npos, snow::status());
    snow::underRainSky(true), run({2, 0});
    check("sky: said again it makes no other picture", g_pictures.all.size() == 1);
    snow::underRainSky(false), run({2, 0});
    check("sky: and the game's own again when it goes", snow::status().find("colour painted") == std::string::npos, snow::status());
    snow::Look asked = snow::rowsLook();
    asked.tint = 0x544E4A, snow::look(asked), snow::underRainSky(true), run({2, 0});
    check("sky: the colour of a test stays", g_pictures.all.back()->points == std::vector<uint32_t>(16, 0xFF544E4A));
    snow::underRainSky(false), snow::look(snow::rowsLook()), run({}, 2);
}
void theFeet() {
    track::Tracks t;
    track::Feet f;
    uint64_t now = 1000;
    for (int i = 0; i <= 100; ++i) now += 60, f.walk(0.f, static_cast<float>(i) * 0.1f, now, 1.6f, t);
    bool turns = t.count() > 10 && t.count() < 14;
    for (std::size_t i = 1; i < t.count(); ++i) turns = turns && t.all()[i].ax * t.all()[i - 1].ax < 0.f && closeTo(std::fabs(t.all()[i].ax), 0.13f) && t.all()[i].by > t.all()[i].ay;
    check("tracks: feet, left and right in turn, along the way", turns, std::to_string(t.count()));
    const std::size_t walked = t.count();
    for (int i = 0; i <= 100; ++i) now += 17, f.walk(0.f, 10.f + static_cast<float>(i) * 0.1f, now, 6.f, t);
    check("tracks: who runs takes longer steps", t.count() - walked >= 5 && t.count() - walked <= 7, std::to_string(t.count() - walked));
    const std::size_t ran = t.count();
    f.walk(3.f, 25.f, now += 16, 1.f, t);
    check("tracks: put somewhere else there is no print", t.count() == ran);
    const map::Measured fine = measured(true, 2048), coarse = measured(true, 1024);
    const auto anyBare = [&](const map::Measured& m) { const auto p = pressedInto(t, {{0.f, 0.f, 256}, m.points}, m); return std::count_if(p.begin(), p.end(), [](uint8_t b) { return b < 178; }); };
    check("tracks: prints only in a map that is fine enough for them", anyBare(fine) > 30 && !anyBare(coarse));
    const cover::Plan plan{{0.f, 0.f, 256}, 2048};
    const auto p = pressedInto(t, plan, fine);
    const track::Track& one = t.all()[4];
    const float wide = bareWidth(p, plan, one.ax, (one.ay + one.by) * 0.5f, 0.f, 1.f, 0.7f), long_ = bareWidth(p, plan, one.ax, (one.ay + one.by) * 0.5f, 1.f, 0.f, 0.7f);
    check("tracks: a print has the size of a shoe", wide > 0.08f && wide < 0.21f && long_ > 0.24f && long_ < 0.42f, std::to_string(wide) + " by " + std::to_string(long_));
}
void theRoofs() {
    track::Roofs r;
    check("roofs: nothing is known at first, and one may ask", r.at(10.f, 10.f, 3.f) == track::Roofs::unknown && r.mayAsk(0));
    r.learn(10.f, 10.f, 3.f, true, 5000), r.learn(10.f, 10.f, 9.f, false, 5000);
    check("roofs: under the bridge and on it are two things", r.at(11.f, 11.f, 2.f) == track::Roofs::covered && r.at(11.f, 11.f, 10.f) == track::Roofs::open);
    check("roofs: not asked again at once", !r.mayAsk(5000 + track::kRoofEvery - 1) && r.mayAsk(5000 + track::kRoofEvery));
    check("roofs: south and west of the middle of the map, too", (r.learn(-1.f, -1.f, -1.f, true, 0), r.at(-3.f, -3.f, -3.f) == track::Roofs::covered && r.at(1.f, 1.f, 1.f) == track::Roofs::unknown));
}
void theTracks() {
    track::Tracks t;
    const map::Measured m = measured(true, 1024);
    const map::Area a{0.f, 0.f, 256};
    const cover::Plan plan{a, 1024};
    const auto pressed = [&] { return pressedInto(t, plan, m); };
    t.lay(0, -20.f, 5.f, 20.f, 5.f, 0.5f);
    auto p = pressed();
    check("tracks: pressed into the map, bare in its middle and nothing beside it", byteAt(p, plan, 0.f, 5.f) < 90 && byteAt(p, plan, 0.f, 6.5f) == 255 && byteAt(p, plan, 0.f, -5.f) == 255 && byteAt(p, plan, 22.f, 5.f) == 255 && byteAt(p, plan, 19.f, 5.f) < 90);
    // Whatever way a tyre rolls and wherever the threshold turns out to be: one line without a gap, about as wide as a tyre can be drawn with points of a quarter of a metre.
    for (const float threshold : {0.7f, 0.3f, 0.05f}) {
        map::Measured other = m;
        other.threshold = threshold;
        float least = 9.f, most = 0.f, sum = 0.f;
        int looks = 0;
        for (int k = 0; k < 24; ++k) {
            const float turn = static_cast<float>(k) * 0.2618f + 0.03f, ax = std::cos(turn), ay = std::sin(turn), off = static_cast<float>(k) * 0.017f;
            t.forget(), t.lay(0, -10.f * ax, off - 10.f * ay, 10.f * ax, off + 10.f * ay, 0.12f);
            const auto q = pressedInto(t, plan, other);
            for (int i = -40; i <= 40; ++i) {
                const float w = bareWidth(q, plan, static_cast<float>(i) * 0.21f * ax, off + static_cast<float>(i) * 0.21f * ay, ax, ay, threshold);
                least = std::min(least, w), most = std::max(most, w), sum += w, ++looks;
            }
        }
        const float mean = sum / static_cast<float>(looks);
        check("tracks: a tyre is one even line in every direction, for every threshold", least > 0.2f && most < 0.36f && mean > 0.25f && mean < 0.32f, std::to_string(threshold) + ": " + std::to_string(least) + " " + std::to_string(mean) + " " + std::to_string(most));
    }
    t.forget(), t.lay(0, -20.f, 5.f, 20.f, 5.f, 0.5f), p = pressed();
    const auto bare = [](const std::vector<uint8_t>& q) { return std::count_if(q.begin(), q.end(), [](uint8_t b) { return b < 178; }); };  // below 0.7
    const auto before = bare(p);
    t.age(track::kCloseSeconds * 0.8f, false);
    check("tracks: they fill up from their edges", bare(pressed()) < before && bare(pressed()) > 0 && t.wantsWhole());
    t.wholeBegins();
    check("tracks: not painted anew before enough of it can be seen", !t.wantsWhole() && (t.age(10.f, false), !t.wantsWhole()) && (t.age(40.f, false), t.wantsWhole()));
    t.age(track::kCloseSeconds * 0.2f / track::kFallingFaster + 6.f, true);
    check("tracks: faster while snow falls, then they are gone", !t.count() && std::count(p.begin(), p.end(), 255) < std::count_if(p.begin(), p.end(), [](uint8_t) { return true; }) && !bare(pressed()) && t.wantsWhole());

    t.forget();
    t.lay(0, -500.f, 0.f, 500.f, 0.f, 0.5f), t.lay(0, 900.f, 900.f, 910.f, 900.f, 0.5f), t.lay(0, 127.9f, 127.9f, 140.f, 140.f, 0.5f), t.lay(0, 3.f, -400.f, 3.f, 400.f, 0.5f);
    p = pressed();
    bool rim = true;
    for (std::size_t i = 0; i < 1024; ++i) rim = rim && p[i] == 255 && p[i * 1024] == 255 && p[1023 * 1024 + i] == 255 && p[i * 1024 + 1023] == 255;
    check("tracks: none reaches the rim of the map, where it would go on to the horizon", rim && byteAt(p, plan, 100.f, 0.f) < 90 && byteAt(p, plan, 3.f, -100.f) < 90);
    std::vector<uint8_t> rows(1024u * 1024u, uint8_t{255});
    for (int r = 0; r < 1024; r += 37) t.press(a, 1024, m, r, std::min(1024, r + 37), rows.data());
    check("tracks: a few rows at a time are the same as all at once", rows == p);
    std::vector<uint8_t> added(1024u * 1024u, uint8_t{255});
    t.pressFresh(a, 1024, m, added.data());
    check("tracks: only what is new, on top of the last picture, is the same again", added == p && !t.freshOwn() && !t.freshOther());
    const map::Area next = map::around(47.1f, -12.3f, 256, 1024);
    const auto there = pressedInto(t, {next, 1024}, m);
    bool same = true;
    for (int i = 0; i < 2000; ++i) {
        const float x = -50.f + static_cast<float>(i % 50) * 2.f + 0.1f, y = -60.f + static_cast<float>(i / 50) * 2.f + 0.1f;
        same = same && byteAt(there, {next, 1024}, x, y) == byteAt(p, plan, x, y);
    }
    check("tracks: round another place every spot looks as before, nothing jumps", same);

    t.forget();
    t.lay(0, 0.f, 0.f, 1.f, 0.f, 0.1f, true), t.lay(0, 0.f, 1.f, 1.f, 1.f, 0.1f, false);
    for (std::size_t i = 0; i < track::kMost; ++i) t.lay(0, 0.f, 2.f, 1.f, 2.f, 0.1f, true);
    check("tracks: never more than the most, those of others go first, then the oldest", t.count() == track::kMost && t.all().front().ay == 2.f && t.all().front().own);
    t.forget();
    t.lay(0, 0.f, 0.f, 1.f, 0.f, 0.1f, true), t.lay(0, 0.f, 1.f, 1.f, 1.f, 0.1f, false), t.age(track::kOthersClose + 6.f, false);
    check("tracks: those of the traffic are gone much sooner than yours", t.count() == 1 && t.all().front().own && t.closed(t.all().front()) < 0.3f);
    t.forget();
    uint32_t mine = t.lay(0, 0.f, 0.f, 0.f, 1.f, 0.1f);
    for (int i = 0; i < 60; ++i) t.lay(0, 9.f, static_cast<float>(i), 10.f, static_cast<float>(i), 0.1f, false);
    check("tracks: a stroke goes on however many cars are round you", t.lay(mine, 0.f, 1.f, 0.f, 2.f, 0.1f) == mine && t.count() == 61);
}
void theWear() {
    wear::Wear w;
    const map::Measured m = measured(true, 1024);
    const cover::Plan plan{{0.f, 0.f, 256}, 1024};
    const auto road = [&](int cars) { for (int i = 0; i < cars; ++i) for (int k = -40; k < 40; ++k) w.roll(static_cast<float>(k), 3.2f, static_cast<float>(k + 1), 3.2f); };
    const auto snowOn = [&] { std::vector<uint8_t> p(1024u * 1024u, uint8_t{255}); w.press(plan.area, plan.points, m, 0, 1024, p.data()); return p; };
    const auto bareOn = [&](const std::vector<uint8_t>& p) { int n = 0; for (int i = -300; i < 300; ++i) n += between(p, plan, static_cast<float>(i) * 0.1f, 3.2f) < 0.7f; return n; };
    road(3);
    const auto few = snowOn();
    int thinner = 0;
    for (int i = -30; i < 30; ++i) thinner += byteAt(few, plan, static_cast<float>(i), 3.2f) < 255;
    check("roads: after three cars it is thinner, and nowhere bare", closeTo(w.at(0.f, 3.2f), 3.f * wear::kOnePass, 0.08f) && thinner > 30 && !bareOn(few), std::to_string(w.at(0.f, 3.2f)) + " " + std::to_string(thinner));
    road(17);
    const int some = bareOn(snowOn());
    road(32);
    const int most = bareOn(snowOn());
    check("roads: then it breaks up, and after fifty it is bare", some > 60 && some < 575 && most > 590, std::to_string(some) + " " + std::to_string(most));
    check("roads: two metres beside it nothing is gone", w.at(0.f, 5.4f) == 0.f && byteAt(snowOn(), plan, 0.f, 5.6f) == 255);
    std::vector<uint8_t> added = few;
    int turns = 0;
    while (w.pressFresh(plan.area, plan.points, m, added.data(), 2) && turns < 99) ++turns;
    check("roads: nothing is new right after all of it was painted", !turns);
    road(2);
    added = snowOn(), road(3);
    while (w.pressFresh(plan.area, plan.points, m, added.data(), 2) && turns < 99) ++turns;
    check("roads: squares that changed, two at a time", turns >= 1 && turns < 12, std::to_string(turns));
    w.age(wear::kFillSeconds * 0.6f / wear::kFallingFaster, true);
    check("roads: it fills up while snow falls", bareOn(snowOn()) < most && w.at(0.f, 3.2f) < 0.45f && w.wantsWhole());
    w.age(wear::kFillSeconds * 0.5f, false);
    check("roads: and is white in the end, and forgotten", w.at(0.f, 3.2f) == 0.f && (w.age(wear::kFillSeconds, false), !w.count()));
    for (int i = 0; i < 900; ++i) w.roll(static_cast<float>(i) * 40.f, 0.f, static_cast<float>(i) * 40.f + 1.f, 0.f);
    check("roads: never more squares than the most", w.count() <= wear::kMost);
    w.forget(), w.roll(-0.3f, -0.2f, -16.2f, -0.2f), w.roll(0.f, 0.f, 500.f, 0.f);
    check("roads: across the middle of the map, and no road from a jump", w.at(-1.f, -0.2f) > 0.01f && w.at(-16.f, -0.2f) > 0.01f && w.at(100.f, 0.f) == 0.f);
}
void theCourseOfTracks() {
    const map::Measured m = measured(true, 1024);
    cover::Course c(m);
    cover::In in{true, true, 0.f, 0.f, 1000, 400.f, true, false};
    const auto go = [&](int ticks) { int pictures = 0; for (int i = 0; i < ticks; ++i) in.now += 50, pictures += c.tick(in); return pictures; };
    go(700);
    in.speed = 0.f, go(200);
    check("course: with tracks a quarter of a metre for each point", c.openForTracks() && !c.openForFeet() && c.plan().area.side == 256 && c.lying() == 1.f && c.ready());
    {
        const map::Measured is = map::kMeasured;
        const cover::Plan foot = cover::planFor(is, 10.f, 20.f, {}, true, true), car = cover::planFor(is, 10.f, 20.f, foot, true, false);
        check("as measured: open for tracks; on foot fine enough for prints, in a car twice as wide", map::mayTrack(is) && foot.area.side == 128 && map::metresPerPoint(foot.area, foot.points) <= track::kFeetNeed && car.area.side == 256);
        cover::Course real;
        cover::In at{true, true, 0.f, 0.f, 1000, 1.f, true, false};
        at.grows = false, at.close = true;
        for (int i = 0; i < 400; ++i) at.now += 16, real.tick(at);
        check("as measured: on foot the course takes prints", real.openForFeet() && real.ready() && real.plan().area.side == 128);
        real.tracks().lay(0, 0.f, -5.f, 0.f, 5.f, 0.12f), real.tracks().lay(0, 3.f, 0.f, 3.f, 0.1f, 0.088f, true, true);
        for (int i = 0; i < 100; ++i) at.now += 16, real.tick(at);
        const auto v = [&](float x, float y) { return byteAt(real.points(), real.plan(), x, y); };
        check("as measured: a wheel and a foot are bare, the snow beside them is whole", v(0.f, 0.f) < 13 && v(3.f, 0.05f) < 13 && v(1.f, 0.f) == 255 && v(3.6f, 0.05f) == 255, std::to_string(v(0.f, 0.f)) + " " + std::to_string(v(3.f, 0.05f)));
        at.close = false;
        for (int i = 0; i < 100; ++i) at.now += 16, real.tick(at);
        check("as measured: you get into a car, the wheels are still there", real.plan().area.side == 256 && !real.openForFeet() && v(0.f, 0.f) < 13, std::to_string(v(0.f, 0.f)));
    }
    check("course: with twice as many points there are prints, too", cover::planFor(measured(true, 2048), 0.f, 0.f, {}, true).area.side == 256);
    c.tracks().lay(0, -5.f, 0.f, 5.f, 0.f, 0.5f);
    check("course: a new track, one new picture", go(40) == 1 && byteAt(c.points(), c.plan(), 0.f, 0.f) < 90 && byteAt(c.points(), c.plan(), 0.f, 3.f) == 255);
    in.x = 50.f;
    check("course: round a new place it is still there", go(100) == 1 && c.plan().area.x == 50.f && byteAt(c.points(), c.plan(), 0.f, 0.f) < 90);
    c.tracks().forget();
    check("course: without tracks the snow is whole again", go(60) == 1 && byteAt(c.points(), c.plan(), 0.f, 0.f) == 255 && !go(200));
    in.tracks = false, c.tracks().lay(0, 0.f, 0.f, 1.f, 0.f, 0.1f), go(1);
    check("course: tracks not wanted, none are kept", !c.tracks().count());
    cover::Course coarse(measured(false, 1024));
    check("course: without a small area it is shut for tracks", coarse.open() && !coarse.openForTracks());

    // As the row has it: no islands, all of it at once. A minute at 108 kph, then a stand beside a road.
    cover::Course row(m);
    cover::In is{true, true, 0.f, 0.f, 1000, 1.f, true, false};
    is.grows = false, is.makes = 5.;
    track::Wheels w;
    track::Car car;
    car.speed = 30.f;
    int pictures = 0, first = 0;
    for (int i = 0; i < 3600; ++i) {
        car.y += 0.5f, is.y = car.y, is.now += 16;
        w.roll(car, is.now, row.tracks());
        if (row.tick(is) && ++pictures == 1) first = i;
    }
    check("the row: all of it lies at once, the first picture within half a second", row.lying() == 1.f && first < 30, std::to_string(first));
    check("the row: a minute of driving makes a new one each 0.7 seconds, not more", pictures >= 60 && pictures <= 125, std::to_string(pictures));
    const map::Spot under{car.x - 0.8f, car.y - 40.f};
    check("the row: the tracks are behind you, and you are inside of the map", byteAt(row.points(), row.plan(), under.x, under.y) < 178 && std::fabs(car.y - row.plan().area.y) < 100.f);
    is.waits = true;
    pictures = 0;
    for (int i = 0; i < 300; ++i) car.y += 0.5f, is.y = car.y, is.now += 16, w.roll(car, is.now, row.tracks()), pictures += row.tick(is);
    check("the row: no new one while the game has not made the last one", !pictures);
    is.waits = false, is.makes = 40.;
    for (int i = 0; i < 625; ++i) is.now += 16, row.tracks().lay(0, car.x, car.y + static_cast<float>(i) * 0.01f, car.x + 1.f, car.y, 0.12f), pictures += row.tick(is);
    check("the row: one that costs the game 40 ms comes every two seconds at most", pictures >= 4 && pictures <= 7, std::to_string(pictures));
    for (int i = 0; i < 300; ++i) is.now += 16, row.tick(is);
    pictures = 0, is.makes = 5.;
    for (int i = 0; i < 625; ++i) is.now += 16, row.tracks().lay(0, car.x, car.y + static_cast<float>(i) * 0.01f, car.x + 1.f, car.y, 0.12f, false), pictures += row.tick(is);
    check("the row: when only others move, one in two and a half seconds", pictures >= 3 && pictures <= 5, std::to_string(pictures));
    for (int i = 0; i < 300; ++i) is.now += 16, row.tick(is);
    pictures = 0;
    for (int i = 0; i < 1250; ++i) is.now += 16, pictures += row.tick(is);
    check("the row: nobody moves, no new picture for a while", pictures <= 1, std::to_string(pictures));
    row.rest();
    check("a mission: no tracks and no picture afterwards, but the snow", !row.ready() && !row.tracks().count() && row.lying() == 1.f && row.points().empty());
    is.ground = false;
    row.tick(is);
    check("the row off: gone at once", !row.lies());

    cover::Course twice(m);  // the same way in one go and with pictures in between: nothing may be left out
    cover::In at{true, true, 0.f, 0.f, 1000, 1.f, true, false};
    at.grows = false;
    track::Wheels b;
    car = {}, car.y = -40.f;
    for (int i = 0; i < 2000; ++i) {
        if (i < 800) {
            car.y += 0.1f, car.x = std::sin(car.y * 0.2f) * 3.f, car.heading = -std::atan(std::cos(car.y * 0.2f) * 0.6f);
            for (const auto& q : b.roll(car, at.now, twice.tracks())) twice.wear().roll(q.ax, q.ay, q.bx, q.by);
        }
        at.now += 16, twice.tick(at);
    }
    std::vector<uint8_t> whole(1024u * 1024u, uint8_t{255});
    const cover::Plan plan = twice.plan();
    twice.tracks().press(plan.area, plan.points, m, 0, 1024, whole.data());
    int missing = 0;
    for (std::size_t i = 0; i < whole.size(); ++i) missing += whole[i] < 178 && twice.points()[i] >= 178;
    check("piece by piece everything gets into the picture", missing == 0 && std::count_if(whole.begin(), whole.end(), [](uint8_t v) { return v < 178; }) > 500, std::to_string(missing));
}
// How long the work of one tick takes at most. Only said, not judged: a computer that builds something else beside it is slow.
void theTime() {
    for (const int points : {1024, 2048}) {
        const map::Measured m = measured(true, points);
        cover::Course c(m);
        cover::In in{true, true, -746.f, 2883.f, 1000, 1.f, true, false};
        in.grows = false;
        track::Tracks& t = c.tracks();
        for (std::size_t i = 0; i < track::kMost; ++i) {
            const float x = -846.f + static_cast<float>(i % 80) * 2.5f, y = 2783.f + static_cast<float>(i / 80) * 4.f;
            t.lay(0, x, y, x + 7.f, y + 8.f, 0.12f);
        }
        LARGE_INTEGER rate, from, to;
        QueryPerformanceFrequency(&rate);
        const auto ms = [&] { return static_cast<double>(to.QuadPart - from.QuadPart) * 1000. / static_cast<double>(rate.QuadPart); };
        double most = 0., sum = 0.;
        int ticks = 0;
        for (; ticks < 400; ++ticks) {
            in.now += 16;
            QueryPerformanceCounter(&from);
            const bool done = c.tick(in);
            QueryPerformanceCounter(&to);
            most = std::max(most, ms()), sum += ms();
            if (done) break;
        }
        QueryPerformanceCounter(&from);
        const auto picture = c.picture();
        QueryPerformanceCounter(&to);
        std::printf("time: %d points, %d strokes: %d ticks, %.2f ms each, %.2f ms at most, the points for the game %.2f ms (%zu)\n", points, static_cast<int>(t.count()), ticks + 1, sum / (ticks + 1), most, ms(), picture.size());
        cover::Painter p;
        p.begin({{-746.f, 2883.f, 1024}, points}, 0.5f, m);
        QueryPerformanceCounter(&from);
        p.work(cover::kPointsATick);
        QueryPerformanceCounter(&to);
        std::printf("time: %d points while it grows: %.2f ms a tick\n", points, ms());
    }
}
// `snowtest --picture <file>`: the map as the game gets it, and beside it what the graphics card should make of it, as grey PGM. For the eye.
int thePicture(const char* file, float side, int points, float threshold) {
    map::Measured m = measured(true, points);
    m.threshold = threshold;
    cover::Course c(m);
    cover::In in{true, true, -746.f, 2883.f, 1000, 1.f, true, true};
    in.grows = false, in.falls = false;
    const auto tick = [&](int n) { for (int i = 0; i < n; ++i) in.now += 16, c.tick(in); };
    tick(200);
    const auto along = [&](track::Car car, auto&& way, int steps, int cars) {
        for (int k = 0; k < cars; ++k) {
            track::Wheels w;
            for (int i = 0; i < steps; ++i) {
                const float s = static_cast<float>(i) * 0.4f;
                const map::Spot a = way(s, k), b = way(s + 0.1f, k);
                car.x = a.x, car.y = a.y, car.heading = std::atan2(-(b.x - a.x), b.y - a.y);
                for (const auto& p : w.roll(car, in.now, c.tracks())) c.wear().roll(p.ax, p.ay, p.bx, p.by);
                if (i % 8 == 0) tick(1); else in.now += 16;
            }
        }
    };
    track::Car car, bike, other;
    bike.two = true, bike.halfTyre = 0.07f, other.own = false, other.behind = true;
    const float x0 = in.x, y0 = in.y;
    const auto noise = [](int k) { return static_cast<float>((k * 37) % 11 - 5) * 0.09f; };
    along(other, [&](float s, int k) { return map::Spot{x0 + 5.f + noise(k), y0 - 40.f + s}; }, 200, 14);                        // a lane with a lot of traffic
    along(other, [&](float s, int k) { return map::Spot{x0 + 8.6f + noise(k), y0 + 40.f - s}; }, 200, 5);                       // and one with little
    along(car, [&](float s, int) { return map::Spot{x0 - 4.f - 8.f * std::cos(s / 8.f), y0 + 4.f + 8.f * std::sin(s / 8.f)}; }, 95, 1);  // once round
    along(bike, [&](float s, int) { return map::Spot{x0 - 10.f + s * 0.7f, y0 - 14.f + s * 0.35f}; }, 60, 1);
    const auto walk = [&](float x, float y, float dx, float dy, float way, float speed) {
        track::Feet f;
        for (float s = 0.f; s < way; s += speed * 0.016f) in.now += 16, f.walk(x + dx * s, y + dy * s, in.now, speed, c.tracks());
    };
    walk(x0 - 8.f, y0 - 6.f, 0.9f, 0.43f, 14.f, 1.6f), walk(x0 - 3.f, y0 - 12.f, 0.2f, 0.98f, 18.f, 6.f);
    in.now += 5000, tick(400);
    constexpr int kSide = 1024;
    FILE* f = nullptr;
    if (fopen_s(&f, file, "wb") || !f) return std::puts("the picture cannot be written"), 1;
    std::fprintf(f, "P5\n%d %d\n255\n", kSide * 2, kSide);
    for (int r = 0; r < kSide; ++r)
        for (int half = 0; half < 2; ++half)
            for (int q = 0; q < kSide; ++q) {
                const float x = x0 + (static_cast<float>(q) / kSide - 0.5f) * std::min(side, 220.f), y = y0 + (0.5f - static_cast<float>(r) / kSide) * std::min(side, 220.f);
                const float v = between(c.points(), c.plan(), x, y);
                std::fputc(half ? v < threshold ? 60 : static_cast<int>(165.f + 90.f * std::min(1.f, (v - threshold) / (1.f - threshold))) : byteAt(c.points(), c.plan(), x, y), f);
            }
    std::fclose(f);
    std::printf("%d strokes, %d squares of road, %d pictures, %.3f m for each point\n", static_cast<int>(c.tracks().count()), static_cast<int>(c.wear().count()), c.pictures(), map::metresPerPoint(c.plan().area, c.plan().points));
    return 0;
}
// A question may let cars count as other things: one byte, only while the snow lies, and it always comes back.
void theCars() {
    const auto is = [] { return get<uint8_t>(kCarByte); };
    fresh();
    run({2, 0}, 5);
    check("cars: the rows never touch the byte", is() == 0x42 && !snow::carsCount() && !snow::rowsLook().cars);
    snow::Look l;
    l.cars = true;
    snow::look(l), run({0, 0}, 3);
    check("cars: without snow it stays", is() == 0x42);
    run({2, 0}, 5);
    check("cars: with snow they count as other things, and nothing beside the byte changed", is() == 0x40 && snow::carsCount() && get<uint8_t>(kCarByte - 1) == 0xBA && get<uint8_t>(kCarByte + 4) == 0xBB && get<uint8_t>(kCarByte + 5) == 0x41);
    snow::look(snow::rowsLook()), run({2, 0}, 3);
    check("cars: another look, the byte is back while the snow lies on", is() == 0x42 && !snow::carsCount() && g_cover.kind() == 2);
    snow::look(l), run({2, 0}, 3), run({}, 1);
    check("cars: the snow goes, the byte is back", is() == 0x42 && allBack(g_cover));
    snow::look(l), run({2, 0}, 3), snow::stop();
    check("cars: stopped, the byte is back", is() == 0x42);
    fresh();
    snow::look(l), run({2, 0}, 3), snow::startAnew();
    check("cars: begun anew, the byte is back", is() == 0x42);
    fresh();
    put<uint8_t>(kCarByte, 0x43);
    snow::look(l), run({2, 0}, 5);
    check("cars: other code is left alone, and the snow lies all the same", is() == 0x43 && !snow::carsCount() && g_cover.kind() == 2);
    fresh();
    put<uint8_t>(0x4DE6130, 0x90);
    snow::look(l), run({2, 0}, 5);
    check("cars: another function at that place is left alone", is() == 0x42 && !snow::carsCount() && g_cover.kind() == 2);
    fresh();
}
void theLowRoofs() {
    namespace roofs = vinco::snowroofs;
    // A covered walk, 6 m wide, from west to east through -822, 67; a lamp post; a house whose closed rooms are told as open.
    const auto air = [](const map::Spot& s) { return s.y >= 64.f && s.y < 70.f ? 3.2f : s.x > -811.f && s.x < -810.f && s.y > 80.f && s.y < 81.f ? 2.f : -1.f; };
    roofs::Roofs r;
    map::Spot todo[32];
    const auto learn = [&](float x, float y, int rounds) {
        int asked = 0;
        for (int i = 0; i < rounds; ++i)
            for (int k = 0, n = r.next(x, y, todo, 32); k < n; ++k) r.tell(todo[k], air(todo[k])), ++asked;
        return asked;
    };
    check("roofs: nothing is known, all is open", r.openAt(-822.f, 67.f) == 1.f && !r.count());
    r.next(-822.4f, 67.2f, todo, 1);
    check("roofs: the square you stand on comes first", todo[0].x == -822.5f && todo[0].y == 67.5f);
    r.forget();
    const int asked = learn(-822.4f, 67.2f, 400);
    check("roofs: each square within reach is looked at once", asked > 4900 && asked < 5100 && r.looked() == static_cast<uint32_t>(asked) && !learn(-822.4f, 67.2f, 10), std::to_string(asked));
    check("roofs: bare in the middle, open outside, a rim between", r.openAt(-822.f, 67.f) == -1.f && r.openAt(-822.f, 75.f) == 1.f && r.openAt(-822.f, 64.5f) == 0.f);
    check("roofs: a lamp is no roof", r.openAt(-810.5f, 80.5f) == 1.f);
    const int more = learn(-802.f, 67.f, 400);
    check("roofs: you went on: only the new squares", more > 1000 && more < 2600 && r.openAt(-822.f, 67.f) == -1.f && r.openAt(-770.f, 67.f) == -1.f, std::to_string(more));
    learn(-822.4f + 1000.f, 67.2f, 400);
    check("roofs: what lies 1000 m away is not taken for here", r.openAt(-822.f + 1024.f, 75.f) == 1.f && !r.covered(-822 + 128, 67));
    const float none = std::numeric_limits<float>::quiet_NaN();
    check("roofs: no place, no squares", !r.next(none, 0.f, todo, 32) && !r.next(1e9f, 0.f, todo, 32));
    r.tell({-900.5f, 10.5f}, roofs::kLowest + 0.1f);
    bool above = false;
    check("roofs: from high up they are white, from the street the ground under them is bare", !roofs::fromAbove(above, 6.f) && !roofs::fromAbove(above, 10.f) && roofs::fromAbove(above, 12.f) && roofs::fromAbove(above, 9.f) && !roofs::fromAbove(above, 7.f));
    check("roofs: a high one keeps its snow", !r.covered(-901, 10));

    // On the map: only where a square metre can be shown, and never more snow than without.
    r.forget(), learn(-822.4f, 67.2f, 400);
    cover::Plan plan;
    plan.area = map::Area{-822.f, 67.f, 256}, plan.points = 1024;
    const auto painted = [&](const roofs::Roofs* with) { cover::Painter p; p.begin(plan, 1.f, measured(true, 1024), with); while (!p.work(64)) {} return p.points(); };
    const auto with = painted(&r), without = painted(nullptr);
    bool never = true;
    for (std::size_t i = 0; i < with.size(); ++i) never = never && (with[i] & 0xFF) <= (without[i] & 0xFF);
    check("roofs: the map is bare under the walk and as before beside it", byteAt(with, plan, -822.f, 67.f) == 0 && byteAt(without, plan, -822.f, 67.f) == 255 && byteAt(with, plan, -822.f, 76.f) == 255 && never);
    plan.area.side = 32768;
    check("roofs: too coarse a map leaves them out", painted(&r) == painted(nullptr));

    // In the course: a new roof brings one new picture, not one for each square.
    cover::Course c(measured(true, 1024));
    roofs::Roofs seen;
    cover::In in{true, true, -822.f, 67.f, 1000, 400.f};
    in.roofs = &seen;
    const auto go = [&](int ticks) { int pictures = 0; for (int i = 0; i < ticks; ++i) in.now += 50, pictures += c.tick(in); return pictures; };
    go(400);
    check("course: no roofs yet, snow everywhere", byteAt(c.points(), c.plan(), -822.f, 67.f) == 255 && !go(200));
    for (int y = 64; y < 70; ++y)
        for (int x = -830; x < -815; ++x) seen.tell({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f}, 3.f);
    check("course: roofs were found: one new picture, bare there", go(300) == 1 && byteAt(c.points(), c.plan(), -822.f, 67.f) == 0);
    in.roofs = nullptr;
    check("course: roofs not wanted any more: the snow is back", go(300) == 1 && byteAt(c.points(), c.plan(), -822.f, 67.f) == 255);
    cover::Course shut{map::Measured{}};
    in.roofs = &seen;
    bool any = false;
    for (int i = 0; i < 100; ++i) in.now += 50, any = shut.tick(in) || any;
    check("course: nothing measured, roofs do not open it", !any);
}
void theRainPicture() {
    fresh();
    run({2, 0}, 3);
    check("rain picture: its places are not known, the snow lies all the same", !snow::rainPicture().known && g_cover.kind() == 2 && snow::status().find("rain picture not read") != std::string::npos);
    alignas(16) static uint8_t phase[0x1000];
    const float half = 0.025f, top = 40.f, bottom = -10.f;
    std::memcpy(phase + 0xEF0, &half, 4), std::memcpy(phase + 0xF50, &top, 4), std::memcpy(phase + 0xF54, &bottom, 4);
    for (const uint32_t id : kRainPlaces)
        for (std::size_t i = 0; i < image::kLinkCount; ++i)
            if (const auto& s = image::kLinks[i].build[0]; image::kLinks[i].id == id) put<int32_t>(s.rva + s.distanceAt, static_cast<int32_t>(static_cast<int64_t>(s.target) - s.rva - s.length));
    image::startAnew();
    put<uint8_t>(kRainOn, 1), put<uint64_t>(kRainPicture, reinterpret_cast<uint64_t>(&g_grey)), put<uint64_t>(kRainPhase, reinterpret_cast<uint64_t>(phase));
    const snow::RainPicture r = snow::rainPicture();
    check("rain picture: on, there, with its heights", r.known && r.on && r.there && r.top == 40.f && r.bottom == -10.f && closeTo(r.across, 40.f, 0.1f) && snow::status().find("rain picture on, from 40.0 down to -10.0") != std::string::npos, snow::status());
    put<uint8_t>(kRainOn, 0), put<uint64_t>(kRainPicture, 0);
    check("rain picture: off", snow::rainPicture().known && !snow::rainPicture().on && !snow::rainPicture().there);
    put<uint64_t>(kRainPhase, 0);
    check("rain picture: no object, nothing is said", !snow::rainPicture().known);
    fresh();
}
}  // namespace

namespace host {
void notify(const std::string& text) { g_notes += text + "\n"; }
void logLine(const std::string& s) { g_log += s + "\n"; }
bool worldStands() { return g_stands; }
}  // namespace host

int main(int count, char** given) {
    if (count >= 6 && !std::strcmp(given[1], "--picture")) return thePicture(given[2], std::strtof(given[3], nullptr), std::atoi(given[4]), std::strtof(given[5], nullptr));
    g_table = vtest::makeHook();
    g_table.callNative = native;
    vinco::hook = &g_table;
    g_at = static_cast<uint8_t*>(VirtualAlloc(nullptr, kImageSize, MEM_RESERVE, PAGE_NOACCESS));
    if (!g_at) return std::puts("no room for the made-up image"), 1;
    g_table.gameBase = g_at, g_table.gameSize = kImageSize;
    const auto commit = [](uint32_t rva) { VirtualAlloc(g_at + rva, 32, MEM_COMMIT, PAGE_READWRITE); };
    for (const uint32_t rva : {kCover, kMap, kBlack, kWhite, kSquare, kShare, kLit, kGrey, kClear, kFlakeLight}) commit(rva);
    for (const uint32_t rva : kLinksOfSnow) commit(rva);
    for (const uint32_t rva : kRainPlaces) commit(rva);
    for (const uint32_t rva : {kRainOn, kRainPicture, kRainPhase}) commit(rva);
    for (const uint32_t rva : kCodeOfSnow) commit(rva);
    for (const uint32_t rva : kCodeOfPictures) commit(rva);
    vtest::standIn(g_at, 0x501F4A0, &describe), vtest::standIn(g_at, 0x5204E60, &makePicture), vtest::standIn(g_at, 0x0699250, &pictureGoes);
    theGround();
    theWorldChanges();
    others();
    notPossible();
    theLook(), theNumbers();
    whatFalls(), theRow(), theKinds(), thePictures(), theDrops(), theGlow(), theTint();
    theArea(), thePatterns(), theMap(), thePatches(), theCourse(), theWheels(), theHour(), theSky(), theFeet(), theRoofs(), theTracks(), theWear(), theCourseOfTracks(), theTime(), theCars(), theLowRoofs(), theRainPicture();
    snow::startAnew();
    return vtest::finish("snowtest");
}
