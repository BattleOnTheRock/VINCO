#include "snow.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>
#include "../game/image.h"
#include "../game/own_picture.h"
#include "../host.h"

namespace vinco::snow {
namespace {

// ---- Where it is (game/image, kLinks) ---------------------------------------------------------------------------------
// The cover is an object of the game. Where snow lies is one picture of the whole map; no file has one, and the game's own black picture
// stands in for it: no snow anywhere. Its own white picture means snow everywhere.
enum Place : uint32_t { kCover = 0x0F6C919, kMap = 0x3A07D10, kBlack = 0x3A07D1C, kWhite = 0x5BFE728, kShare = 0x0E5F985, kLit = 0x33A30F6, kSquare = 0x3A07945, kGrey = 0x5BFE88C, kPick = 0x0E5F9BC, kFallsNow = 0x0E5FA8E, kAmount = 0x0E5F923, kKinds = 0x0E5FBA0, kKindCount = 0x0E5FB90, kFlakeLight = 0x022F352 };
constexpr Place kPlaces[] = {kCover, kMap, kBlack, kWhite, kShare, kLit, kSquare, kGrey, kPick, kFallsNow, kAmount, kKinds, kKindCount, kFlakeLight};
// Only for the log, so nothing waits for them (rainPicture):
constexpr uint32_t kRainOn = 0x0E4B224, kRainPicture = 0x0206ED7, kRainPhase = 0x11A9430;
constexpr uint32_t kSquareAt = 0x6176240;
// In the object:
constexpr uint64_t kKind = 0x220;       // 0 to 3; 2 and 3 are the ones the game's code takes for snow
constexpr uint64_t kEdge = 0x3E8;       // 512 no snow, 0 snow; worked out anew when the camera is a metre away from the last place
constexpr uint64_t kLastPlace = 0x3F0;
constexpr uint64_t kColour = 0x240;     // the picture of its colour; the game takes its white one where its own is missing
// Nobody counts who uses these pictures, and nobody lets go of them with the object (0x143A073F0). But the game gives the file with its own back
// when no snow is drawn (0x143A074E0) and writes the entry anew when it has it again (0x1457810A0). So what we found there is only good for as
// long as our picture still stands in it.
constexpr uint64_t kFile = 0x840;       // the file with its pictures, 0 while it is not there
constexpr uint64_t kAnyWarmth = 0x810;  // 0: the snow is weighed with the temperature, and it is never cold enough here
// The numbers of its look: two sets of thirteen, in a buffer the graphics card reads (bound at 0x143A07B0A). Three of them, one a kind of ground.
constexpr uint64_t kNumbers = 0x2B0, kNumbersBare = 0x2A0;  // for kinds 2 and 3, and for kind 0
constexpr uint64_t kBufferIs = 0x0108003400000002ull;       // at +8 of such a buffer: two sets of 34h bytes
constexpr int kSet = 13, kAllNumbers = 2 * kSet;
constexpr uint64_t kSwitches[] = {0x80A, 0x80B, 0x809, 0x811, 0x812};  // 0 or 1, sent to the graphics card with every picture (0x143A078D4)
constexpr uint64_t kNoneAbove = 0x814, kAllBelow = 0x818;  // that weighing: (none - degrees) / (none - all), kept between 0 and 1
// The grid that says which piece of the world the map covers (snow_map.h): two sides, the side of a tile, the middle. The game works its record for
// the graphics card out of it for every picture, three of them in turn; no table is as long as these numbers say.
constexpr uint64_t kGridSides = 0xF0, kGridTile = 0xFC, kGridMiddle = 0x110, kRecords = 0x168, kRecordNow = 0x1F8;
// Within a square of eight kilometres over the city the snow is to come from fine tiles, which no file has either. Meanwhile it lies at sea.
constexpr image::Code kSquareOwn = image::code("00 00 60 C5 00 00 80 C5 00 00 90 45 00 00 80 45"), kSquareAway = image::code("00 00 72 47 00 00 70 47 00 00 89 47 00 00 88 47");

struct {
    uint64_t cover = 0;      // the object our values stand in, 0 none
    uint8_t warmth = 0;      // what stood there before
    float none = 0.f, all = 0.f;
    uint64_t colour = 0;     // the same, while another picture stands there
    uint64_t grey = 0;       // that other one
    uint64_t buffer = 0;     // the buffer whose numbers are changed, 0 none
    uint64_t numbersAt = 0;  // where they lie
    float numbers[2]{};      // what stood there, for the one that is changed
    int number = -1;
    float value = 0.f;
    uint64_t pair = 0;       // the buffer of the snow, while the bare one stands in its place
    uint64_t white = 0;      // what we put for the map, 0 nothing
    bool falls = false, flakes = false;  // our hands are on what falls; something is wanted to fall
    float share = -1.f;
    uint8_t lit = 0;
    uint64_t borrower = 0;   // the entry of the kind that has another one's pictures, 0 none
    uint64_t own[4]{}, lent[4]{};
    uint64_t lightAt = 0;    // the weather's light of what falls, while it is ours, 0 not
    float light[3]{};
    struct Lent { uint64_t at = 0; float own = 0.f, set = 0.f; } loans[4];  // numbers in the game's table that are ours for now (likeSnow)
    int32_t pick = -1;       // which kind falls: -1 the weather's, else a number in the game's table
    uint8_t switches[5]{};   // the cover's own ones, as they stood
    uint64_t next = 0;
    int nudges = 0;
    bool gridded = false;    // the grid of the cover is ours
    snowmap::Grid grid;      // what we wrote there
    uint64_t now = 0;        // of the last tick
    bool refused = false;    // said once; asked again when the row goes off and on
} g;
bool g_day = false;  // daylight()
bool g_rainSky = false;  // underRainSky()
Look g_look = rowsLook(false);
struct {
    Map next;                // asked for; its points go as soon as the picture is made
    bool wanted = false;
    uint64_t picture = 0;    // the one the game made of it, 0 none
    snowmap::Area area{};    // what that one covers
    int side = 0;
    bool squareStays = false;
    snowmap::Frame frame = snowmap::Frame::grid;
    std::string why;
} g_map;
struct { uint64_t picture = 0; uint32_t of = 0, refused = 0; int side = 0; } g_tint;  // the picture with a colour of our own, which colour, and the one that could not be made
image::Patch g_square;  // goes back at the latest when the DLL goes
// Every thing that is drawn carries a small number for what it is: 0x42 a vehicle, 0x41 a person, 0x40 anything else (0x144DE6130), and the snow leaves out the
// first two. With this byte a vehicle gets the number of anything else. It is asked for when the game sets a thing up to be drawn, so only new cars take it.
image::Patch g_cars;
bool g_carsRefused = false;
constexpr uint32_t kMaterialOf = 0x4DE6130, kMaterialOfCars = 0x11;
constexpr image::Code kCarsOwn = image::code("BA 42 00 00 00"), kCarsAway = image::code("BA 40 00 00 00");

void carsTo(bool wanted) {
    if (!wanted) return void(g_cars.ours() && g_cars.takeBack()), void(g_carsRefused = false);
    if (g_cars.ours() || g_carsRefused) return;
    if (image::at(kMaterialOf) && g_cars.put(kMaterialOf, kMaterialOfCars, kCarsOwn, kCarsAway) == image::PatchResult::done) return host::logLine("VINCO: snow: cars count as other things");
    g_carsRefused = true, host::logLine("VINCO: snow: cars stay as they are, the code is not the known one");
}

template <class T>
bool get(uint64_t at, T& out) { return at && image::read(at, out); }
template <class T>
bool put(uint64_t at, T value) { return at && image::guarded([&] { *reinterpret_cast<volatile T*>(at) = value; }); }
uint64_t coverNow() {
    uint64_t at = 0;
    return get(image::reach(kCover), at) && image::plausible(at) ? at : 0;
}
void workOutAnew(uint64_t cover) {  // its last place far away from everybody
    for (int i = 0; i < 3; ++i) put(cover + kLastPlace + i * 4, 90000.f);
}
void colourBack(uint64_t cover) {
    uint64_t now = 0;
    if (g.colour && get(cover + kColour, now) && now == g.grey) put(cover + kColour, g.colour);
    g.colour = 0;
}
// Where the numbers of a buffer lie, 0 when it is not such a buffer or holds nothing sensible.
uint64_t numbersOf(uint64_t buffer) {
    uint64_t is = 0, at = 0;
    if (!image::plausible(buffer) || !get(buffer + 8, is) || is != kBufferIs || !get(buffer + 0x18, at) || !image::plausible(at)) return 0;
    for (int i = 0; i < kAllNumbers; ++i)
        if (float f = 0.f; !get(at + i * 4, f) || !(std::fabs(f) < 100000.f)) return 0;
    return at;
}
void numbersBack(uint64_t cover) {
    uint64_t now = 0, bare = 0;
    if (g.pair && get(cover + kNumbers, now) && get(cover + kNumbersBare, bare) && now == bare) put(cover + kNumbers, g.pair);
    g.pair = 0;
    if (g.buffer && get(cover + kNumbers, now) && now == g.buffer && numbersOf(now) == g.numbersAt)
        for (int i = 0; i < 2; ++i)
            if (float is = 0.f; get(g.numbersAt + (g.number + i * kSet) * 4, is) && is == g.value) put(g.numbersAt + (g.number + i * kSet) * 4, g.numbers[i]);
    g.buffer = g.numbersAt = 0, g.number = -1;
}
void numbers(uint64_t cover) {
    const bool one = g_look.number >= 0 && g_look.number < kSet && std::isfinite(g_look.value);
    const bool plain = g_look.barePair && !one;
    if ((g.pair && !plain) || (g.buffer && (!one || g.number != g_look.number || g.value != g_look.value))) numbersBack(cover);
    uint64_t snow = 0, bare = 0;
    if (!get(cover + kNumbers, snow)) return;
    if (plain && !g.pair) {
        if (get(cover + kNumbersBare, bare) && snow != bare && numbersOf(snow) && numbersOf(bare)) g.pair = snow, put(cover + kNumbers, bare);
        return;
    }
    if (!one || g.buffer) return;
    const uint64_t at = numbersOf(snow);
    if (!at || !get(at + g_look.number * 4, g.numbers[0]) || !get(at + (g_look.number + kSet) * 4, g.numbers[1])) return;
    g.buffer = snow, g.numbersAt = at, g.number = g_look.number, g.value = g_look.value;
    for (int i = 0; i < 2; ++i) put(at + (g.number + i * kSet) * 4, g.value);
}
bool readGrid(uint64_t cover, snowmap::Grid& out) {
    uint32_t sides[2] = {}, tile = 0;
    if (!get(cover + kGridSides, sides[0]) || !get(cover + kGridSides + 4, sides[1]) || !get(cover + kGridTile, tile) || !get(cover + kGridMiddle, out.x) || !get(cover + kGridMiddle + 4, out.y)) return false;
    out.side = sides[0];
    return sides[0] == sides[1] && tile == snowmap::kTile;
}
void writeGrid(uint64_t cover, const snowmap::Grid& to) {
    put(cover + kGridSides, to.side), put(cover + kGridSides + 4, to.side), put(cover + kGridMiddle, to.x), put(cover + kGridMiddle + 4, to.y);
}
void gridBack(uint64_t cover) {
    if (snowmap::Grid now; g.gridded && readGrid(cover, now) && now == g.grid) writeGrid(cover, {});
    g.gridded = false;
}
bool gridTo(uint64_t cover, const snowmap::Area& area) {  // false: the grid is not what we know, so nobody can say what a picture would cover
    snowmap::Grid now;
    if (area == snowmap::kWorld) gridBack(cover);
    if (!readGrid(cover, now) || !(now == (g.gridded ? g.grid : snowmap::Grid{}))) return false;
    if (area == snowmap::kWorld) return true;
    const snowmap::Grid want = snowmap::gridOf(area);
    if (!(now == want)) writeGrid(cover, want);
    g.gridded = true, g.grid = want;
    return true;
}
// The square of the city lies where the picture needs it: at sea, or over the area of ours (snow_map.h, Frame).
image::Code squareFor(snowmap::Frame f, const snowmap::Area& a) {
    if (f == snowmap::Frame::grid) return kSquareAway;
    const snowmap::Corners c = snowmap::cornersOf(a, f);
    image::Code code;
    std::memcpy(code.byte, &c, sizeof c), code.size = sizeof c;
    return code;
}
void squareTo(const image::Code& want) {
    static image::Code is;
    if (!g_square.ours()) return void((g_square.put(kSquareAt, 0, kSquareOwn, want), is = want));  // without it only the city stays bare
    if (std::memcmp(is.byte, want.byte, want.size) && g_square.change(want)) is = want;
}
// Our picture goes, once nobody is pointed to it any more (own_picture.h waits long enough).
void pictureBack() {
    ownpicture::giveBack(std::exchange(g_map.picture, 0), g.now);
    g_map.squareStays = false, g_map.frame = snowmap::Frame::grid;
}
// The picture with our colour in it, 0 none. The game makes it anew for every colour: a changed point of a finished picture did not reach the graphics
// card (question 508). `old` is one that nobody needs as soon as the new one stands in its place.
uint64_t tinted(uint64_t white, uint64_t& old) {
    const int kSide = std::clamp(g_look.tintSide, 4, 1024);
    old = 0;
    const uint32_t want = g_look.tint ? (g_look.tint & 0xFFFFFFu) | static_cast<uint32_t>(g_look.tintFourth) << 24 : 0;
    if ((want == g_tint.of && (!want || g_tint.side == g_look.tintSide)) || want == g_tint.refused) {
        if (want != g_tint.of) old = std::exchange(g_tint.picture, 0), g_tint.of = 0;
        return g_tint.picture;
    }
    uint64_t made = 0, is = 0, whiteIs = 1;
    if (want) {
        if (ownpicture::whyNot().empty() && !ownpicture::roomForAnother()) return g_tint.picture;  // later
        const std::vector<uint32_t> points(static_cast<std::size_t>(kSide) * static_cast<std::size_t>(kSide), want);
        made = ownpicture::make(points.data(), kSide);
        const bool good = made && get(made, is) && get(white, whiteIs) && is == whiteIs;  // of another kind: it stays where it is, we do not know what it is
        if (!good) g_tint.refused = want, host::logLine("VINCO: snow: no colour of our own, " + (made ? std::string("the picture is of another kind than the game's white one") : ownpicture::lastError())), made = 0;
    }
    old = std::exchange(g_tint.picture, made), g_tint.of = made ? want : 0, g_tint.side = g_look.tintSide;
    return made;
}
void tintBack() { ownpicture::giveBack(std::exchange(g_tint.picture, 0), g.now), g_tint = {}; }
void noMap(const std::string& why) {
    g_map.why = why, g_map.wanted = false, g_map.next = {}, g_map.squareStays = false, g_map.frame = snowmap::Frame::grid;
    host::logLine("VINCO: snow: no map of our own, " + why);
}
// The picture for the map: ours when there is one, else 0. `old` is one that nobody needs as soon as the new one stands in its place.
uint64_t ownMap(uint64_t cover, uint64_t white, uint64_t& old) {
    old = 0;
    if (g_map.wanted && (g_map.next.points.empty() || ownpicture::roomForAnother() || !ownpicture::whyNot().empty())) {
        Map next = std::exchange(g_map.next, {});
        g_map.wanted = false, g_map.why.clear(), g_map.squareStays = next.squareStays, g_map.frame = next.points.empty() ? snowmap::Frame::grid : next.frame;
        uint64_t made = 0, is = 0, whiteIs = 1;
        if (g_map.frame == snowmap::Frame::turned) std::reverse(next.points.begin(), next.points.end());
        if (next.points.empty()) {
        } else if (!snowmap::sensible(next.area) || (g_map.frame == snowmap::Frame::grid && next.area.side < snowmap::kLeastGrid) || next.side <= 0 || next.points.size() != static_cast<std::size_t>(next.side) * static_cast<std::size_t>(next.side)) {
            noMap("it was asked for with numbers that make no sense");
        } else if (!(made = ownpicture::make(next.points.data(), next.side))) {
            noMap(ownpicture::lastError());
        } else if (!get(made, is) || !get(white, whiteIs) || is != whiteIs) {
            made = 0, noMap("the picture the game made is of another kind than its white one");  // and stays where it is: we do not know what it is
        }
        old = std::exchange(g_map.picture, made), g_map.area = next.area, g_map.side = next.side;
    }
    if (g_map.picture && g_map.frame != snowmap::Frame::grid) return gridBack(cover), g_map.picture;
    if (g_map.picture && !gridTo(cover, g_map.area)) {
        if (!old) old = g_map.picture;
        else ownpicture::giveBack(g_map.picture, g.now);  // made just now, never shown
        g_map.picture = 0;
        noMap("the grid of the cover is not the known one");
    }
    if (!g_map.picture) gridBack(cover);
    return g_map.picture;
}
void groundBack() {
    uint64_t map = 0;
    if (g.white && get(image::reach(kMap), map) && map == g.white) put<uint64_t>(image::reach(kMap), 0);  // only ours: another one stays
    g.white = 0;
    if (g.cover && g.cover == coverNow()) {
        put<uint32_t>(g.cover + kKind, 0), put(g.cover + kAnyWarmth, g.warmth), put(g.cover + kNoneAbove, g.none), put(g.cover + kAllBelow, g.all);
        for (int i = 0; i < 5; ++i) put(g.cover + kSwitches[i], g.switches[i]);
        colourBack(g.cover), numbersBack(g.cover), gridBack(g.cover);
        workOutAnew(g.cover);
    }
    tintBack(), pictureBack();
    g.cover = 0, g.colour = 0, g.nudges = 0, g.gridded = false;
    g.buffer = g.numbersAt = g.pair = 0, g.number = -1;
    if (g_square.ours()) g_square.takeBack();
    carsTo(false);
}
// The pictures of a kind are three keys in its entry, looked up again for every picture (0x14022F5BA, 0x14022F6D7, 0x14022F72E).
constexpr uint64_t kPictures = 0x08;
// What a kind falls like is asked for anew for every picture, partly as curves over the amount of rain: how many drops (0x1433A16B7), the slowest and the
// fastest of them (0x14022F872), and the side of the box round the camera they are in (0x14022F4AF). The kinds of snow have one point in each curve.
// All drops together are 16384 at most, so a smaller box is what makes it snow thicker. Their size is on the graphics card since the start.
constexpr uint64_t kDrops = 0x98, kSpeeds = 0x60, kBox = 0x128, kPointValue = 0x10;
void lentBack(int which) {
    auto& l = g.loans[which];
    if (float now = 0.f; l.at && get(l.at, now) && now == l.set) put(l.at, l.own);
    l.at = 0;
}
uint64_t pointOf(uint64_t entry, uint64_t curve) {
    uint64_t points = 0;
    uint16_t count = 0;
    return entry && get(entry + curve, points) && get(entry + curve + 8, count) && count == 1 && image::plausible(points) ? points + kPointValue : 0;
}
void lend(int which, uint64_t at, float want) {  // 0 or no place: its own
    auto& l = g.loans[which];
    if (!(want > 0.f)) at = 0;
    if (l.at && (l.at != at || l.set != want)) lentBack(which);
    if (l.at || !at || !get(at, l.own)) return;
    l.at = at, l.set = want;
    put(at, want);
}
void picturesBack() {
    for (int i = 0; i < 4 && g.borrower; ++i)
        if (uint64_t now = 0; get(g.borrower + kPictures + i * 8, now) && now == g.lent[i]) put(g.borrower + kPictures + i * 8, g.own[i]);
    g.borrower = 0;
}
// Red, green and blue the weather has for what falls, below 0 the kind's own (0x14022F34A copies them for every picture). The weather may write them
// anew at any time, so ours are put again with every tick.
void lightBack() {
    for (int i = 0; i < 3 && g.lightAt; ++i) put(g.lightAt + i * 4, g.light[i]);
    g.lightAt = 0;
}
void light(float much) {
    if (!(much > 0.f)) return lightBack();
    if (!g.lightAt) {
        const uint64_t at = image::reach(kFlakeLight);
        for (int i = 0; i < 3; ++i)
            if (!get(at + i * 4, g.light[i])) return;
        g.lightAt = at;
    }
    for (int i = 0; i < 3; ++i) put(g.lightAt + i * 4, std::min(much, 100000.f));
}
// How much falls: below 0 the weather's own. While the game makes a picture it keeps the number aside, 10h further on, and puts it back afterwards
// (0x14336E6D0, 0x14336E760), so it goes to both places. SET_RAIN writes elsewhere and showed nothing (questions 507 and before).
void amount(float much) {
    const uint64_t at = image::reach(kAmount);
    put(at, much), put(at ? at + 0x10 : 0, much);
}
void fallingBack() {
    if (!g.falls) return;
    g.falls = false;
    picturesBack(), lightBack();
    for (int i = 0; i < 4; ++i) lentBack(i);
    put(image::reach(kPick), g.pick);
    put(image::reach(kShare), g.share);
    put(image::reach(kLit), g.lit);
    amount(-1.f);
}
bool begin(uint64_t cover, std::string& why) {
    uint32_t kind = 0;
    uint64_t map = 0, white = 0, black = 0, whiteIs = 0, blackIs = 1, view = 0;
    uint8_t warmth = 0;
    float none = 0.f, all = 0.f;
    if (!get(cover + kKind, kind) || !get(cover + kAnyWarmth, warmth) || !get(cover + kNoneAbove, none) || !get(cover + kAllBelow, all) || !get(image::reach(kMap), map)) why = "the snow cover cannot be read";
    else if (kind || map) why = "another mod has its hands on the snow";
    else if (!get(image::reach(kWhite), white) || !get(image::reach(kBlack), black) || !image::plausible(white) || !image::plausible(black) || white == black ||
             !get(white, whiteIs) || !get(black, blackIs) || whiteIs != blackIs || !get(white + 0x28, view) || !image::plausible(view)) why = "the game's white picture is not there";
    uint8_t switches[5]{};
    for (int i = 0; i < 5 && why.empty(); ++i)
        if (!get(cover + kSwitches[i], switches[i]) || switches[i] > 1) why = "the switches of the snow are not what they were";
    if (!why.empty()) return false;
    std::copy(switches, switches + 5, g.switches);
    g.cover = cover, g.warmth = warmth, g.none = none, g.all = all, g.colour = 0, g.white = white, g.nudges = 0;
    return true;
}
void tellOnce(const std::string& why) {
    if (std::exchange(g.refused, true)) return;
    host::notify("Snow: not possible, " + why);
}
void ground(int how, uint64_t now) {
    if (!how) return void(g.cover || g.white || g_square.ours() || g_cars.ours() ? groundBack() : void());
    if (now < g.next) return;
    g.next = now + 500;
    const uint64_t cover = coverNow();
    if (!cover) return;                              // a load: there is none for a moment
    if (g.cover && g.cover != cover) g.cover = 0, g.colour = 0, g.buffer = g.numbersAt = g.pair = 0, g.number = -1, g.gridded = false;    // a new world with a new one: the old one is gone, nothing is written there
    if (!g.cover) {
        uint64_t map = 0;
        if (g.white && get(image::reach(kMap), map) && map == g.white) put<uint64_t>(image::reach(kMap), 0);
        g.white = 0;
        std::string why;
        if (!begin(cover, why)) return tellOnce(why);
        host::logLine("VINCO: snow: the game's own cover goes on");
    }
    const uint32_t kind = how == 1 ? 3 : 2;
    uint32_t is = 0;
    uint64_t map = 0;
    float edge = 0.f;
    const bool stays = g_map.wanted ? g_map.next.squareStays : g_map.squareStays;
    if (stays && g_square.ours()) g_square.takeBack();
    carsTo(g_look.cars);
    if (!stays && !g_square.ours()) squareTo(squareFor(g_map.frame, g_map.area));
    if (!get(cover + kKind, is) || !get(image::reach(kMap), map) || !get(cover + kEdge, edge)) return;
    uint64_t white = 0, grey = 0, colour = 0, black = 0;
    if (!get(image::reach(kBlack), black) || !get(image::reach(kWhite), white) || !get(image::reach(kGrey), grey) || !get(cover + kColour, colour)) return;
    const bool greyThere = image::plausible(grey);
    uint64_t old = 0;
    const uint64_t ours = ownMap(cover, white, old);
    if (!g_map.squareStays) squareTo(squareFor(g_map.picture ? g_map.frame : snowmap::Frame::grid, g_map.area));
    if (const uint64_t want = ours ? ours : g_look.greyMap && greyThere ? grey : white; map != want) g.white = want, put(image::reach(kMap), want);
    ownpicture::giveBack(old, now);
    uint64_t oldTint = 0;
    const uint64_t own = tinted(white, oldTint);
    const uint64_t other = own ? own : g_look.blackColour && image::plausible(black) ? black : g_look.greyColour && greyThere ? grey : 0;
    if (g.colour && g.grey != other) colourBack(cover), get(cover + kColour, colour);
    if (other) {
        uint64_t file = 0;
        if (edge == 0.f && get(cover + kFile, file) && file && colour && colour != other) g.colour = colour, g.grey = other, put(cover + kColour, other);
    } else {
        colourBack(cover);
    }
    ownpicture::giveBack(oldTint, now);
    numbers(cover);
    for (int i = 0; i < 5; ++i) {
        const uint8_t want = g.switches[i] ^ (g_look.turned >> i & 1);
        if (uint8_t stands = 2; get(cover + kSwitches[i], stands) && stands != want) put(cover + kSwitches[i], want);
    }
    if (g_look.byWarmth) {
        put(cover + kNoneAbove, g.none), put(cover + kAllBelow, g.all), put<uint8_t>(cover + kAnyWarmth, 0);
    } else if (g_look.amount >= 1.f) {
        put<uint8_t>(cover + kAnyWarmth, 1);
    } else {  // so far away from any temperature that only the share is left
        constexpr float kFar = 100000.f;
        put(cover + kNoneAbove, kFar), put(cover + kAllBelow, kFar - kFar / g_look.amount), put<uint8_t>(cover + kAnyWarmth, 0);
    }
    if (is != kind) put(cover + kKind, kind), workOutAnew(cover), g.nudges = 0;
    else if (edge > 0.f && g.nudges < 40) ++g.nudges, workOutAnew(cover);
}
// Where a kind stands in the game's table, -1 when it is not there. 26 kinds of 240h bytes, each beginning with the key of its name.
int32_t kindOf(uint32_t name) {
    uint32_t count = 0;
    uint64_t table = 0;
    if (!get(image::reach(kKindCount), count) || !get(image::reach(kKinds), table) || !image::plausible(table) || count > 64) return -1;
    for (uint32_t i = 0, key = 0; i < count; ++i)
        if (get(table + i * 0x240ull, key) && key == name) return static_cast<int32_t>(i);
    return -1;
}
uint64_t entryOf(int32_t kind) {
    uint64_t table = 0;
    return kind >= 0 && get(image::reach(kKinds), table) ? table + kind * 0x240ull : 0;
}
void likeSnow(int32_t kind, float part) {
    const uint64_t entry = entryOf(kind), speeds = pointOf(entry, kSpeeds);
    const auto within = [](float v, float least, float most) { return v > 0.f ? std::clamp(v, least, most) : 0.f; };
    lend(0, pointOf(entry, kDrops), within(g_look.drops, 0.f, 30.f) * part);  // more than its heaviest rain the game never makes
    lend(1, speeds, within(g_look.slowest, 0.2f, 30.f));
    lend(2, speeds ? speeds + 4 : 0, within(g_look.fastest, 0.2f, 30.f));
    lend(3, entry ? entry + kBox : 0, within(g_look.box, 3.f, 60.f));
}
void borrow(int32_t kind) {
    const uint64_t to = entryOf(kind), from = g_look.pictures ? entryOf(kindOf(g_look.pictures)) : 0;
    const bool others = from && from != to;
    if (g.borrower && (g.borrower != to || (!others && !g_look.glow))) picturesBack();
    if (g.borrower || !to || (!others && !g_look.glow)) return;
    for (int i = 0; i < 4; ++i)
        if (!get(to + kPictures + i * 8, g.own[i]) || !get((others && i < 3 ? from : to) + kPictures + i * 8, g.lent[i])) return;
    if (g_look.glow) g.lent[3] = g.lent[0];  // the fourth place (0x14022F827) is empty for every kind, and then black: what shines by itself, we think
    g.borrower = to;
    for (int i = 0; i < 4; ++i) put(to + kPictures + i * 8, g.lent[i]);
}
void falling(int how, bool dry) {
    if (!how && !dry) return fallingBack();
    static constexpr float kMuch[] = {0.f, 0.25f, 0.6f, 1.f};
    if (!g.falls) {
        float share = 0.f;
        uint8_t lit = 0;
        int32_t pick = -1;
        if (!get(image::reach(kShare), share) || !get(image::reach(kLit), lit) || !get(image::reach(kPick), pick)) return tellOnce("what falls cannot be read");
        g.share = share, g.lit = lit, g.pick = pick, g.falls = true;
    }
    g.flakes = how != 0;
    if (host::worldStands()) return;
    if (!how) {  // nothing falls: an amount of none, everything else as the game has it
        picturesBack(), lightBack();
        for (int i = 0; i < 4; ++i) lentBack(i);
        put(image::reach(kPick), g.pick), put(image::reach(kShare), g.share), put(image::reach(kLit), g.lit);
        return amount(0.f);
    }
    how = std::min(how, 3);
    amount(kMuch[how]);
    const int32_t kind = g_look.flakes ? kindOf(g_look.flakes) : -1;
    borrow(kind), likeSnow(kind, how == 1 ? 0.3f : how == 2 ? 0.6f : 1.f), light(g_look.light);  // the kinds of snow do not ask for the amount, so their number says how thick it falls
    put(image::reach(kPick), kind >= 0 ? kind : g.pick);           // one of the game's own kinds of snow (0x140E5F9BC), or
    put(image::reach(kShare), kind >= 0 ? g.share : 1.f);          // all of it is what belongs to the share of snow, and that is hail
    put<uint8_t>(image::reach(kLit), g_look.unlit ? 0 : 1);
}

}  // namespace

void look(Look how) {
    how.amount = std::clamp(how.amount, 0.05f, 1.f), how.wet = std::clamp(how.wet, 0.f, 1.f);
    if (how.glow != g_look.glow || how.pictures != g_look.pictures) picturesBack();  // the next tick lends the new ones
    g_look = how, g.next = 0;
}
Look rowsLook() { return rowsLook(g_day, g_rainSky); }
void underRainSky(bool is) {
    if (is == g_rainSky) return;
    const Look was = rowsLook(), now = rowsLook(g_day, is);
    g_rainSky = is;
    if (g_look.tint != was.tint || g_look.tintFourth != was.tintFourth) return;
    Look l = g_look;
    l.tint = now.tint, l.tintFourth = now.tintFourth, look(l);
}
void daylight(bool is) {
    if (is == g_day) return;
    const Look was = rowsLook(g_day), now = rowsLook(is);
    g_day = is;
    if (g_look.flakes != was.flakes || g_look.drops != was.drops || g_look.box != was.box) return;
    Look l = g_look;
    l.flakes = now.flakes, l.drops = now.drops, l.box = now.box, look(l);
}
float wet() { return g_look.wet; }
void map(Map how) {
    g_map.why.clear();
    g_map.wanted = !how.points.empty() || how.squareStays || g_map.picture || g_map.squareStays;  // else there is nothing to go back from
    g_map.next = std::move(how), g.next = 0;
}
bool mapWaits() { return g_map.wanted; }
bool mapLies() {
    uint64_t is = 0;
    snowmap::Grid grid;
    return !g_map.wanted && g_map.picture && g.cover && g.cover == coverNow() && get(image::reach(kMap), is) && is == g_map.picture && readGrid(g.cover, grid) && grid == (g_map.frame == snowmap::Frame::grid ? snowmap::gridOf(g_map.area) : snowmap::Grid{});
}
const std::string& mapWhyNot() { return g_map.why; }
std::string whyNot() {
    if (!image::known()) return "only for game build 1794606036";
    for (const Place at : kPlaces)
        if (!image::reach(at)) return "the code of the snow is not where 1.0.2.1 has it";
    if (!image::at(0x5780FF0) || !image::at(0x3A07962)) return "the code of the snow is not the known one";
    return {};
}
void tick(Wish wish, uint64_t now) {
    g.now = now;
    ownpicture::tick(now);
    if (!wish.ground && !wish.falling && !wish.dry) {
        g.refused = false;
        if (g.cover || g.white || g.falls || g_square.ours() || g_cars.ours()) stop();
        return;
    }
    if (g.refused) return;
    if (const std::string why = whyNot(); !why.empty()) return tellOnce(why);
    ground(wish.ground, now);
    falling(wish.falling, wish.dry);
}
void stop() {
    groundBack();
    fallingBack();
    g.next = 0;
}
bool snows() { return g.falls && g.flakes; }
bool lies() {
    float edge = 512.f;
    return g.cover && g.cover == coverNow() && get(g.cover + kEdge, edge) && edge == 0.f;
}
bool carsCount() { return g_cars.ours(); }
RainPicture rainPicture() {
    RainPicture r;
    uint8_t on = 2;
    uint64_t picture = 0, phase = 0;
    float half = 0.f;
    if (!get(image::reach(kRainOn), on) || on > 1 || !get(image::reach(kRainPicture), picture) || !get(image::reach(kRainPhase), phase) || !image::plausible(phase)) return r;
    if (!get(phase + 0xF50, r.top) || !get(phase + 0xF54, r.bottom) || !get(phase + 0xEF0, half)) return r;
    r.known = true, r.on = on != 0, r.there = image::plausible(picture);
    r.across = half > 0.f ? 1.f / half : 0.f;
    return r;
}
static std::string mapStatus(uint64_t cover) {  // the grid as it stands, and what the game last made of it for the graphics card
    char b[400];
    snowmap::Grid grid;
    const bool known = readGrid(cover, grid);
    float record[4] = {};
    if (uint8_t which = 3; get(cover + kRecordNow, which) && which < 3)
        for (int i = 0; i < 4; ++i) get(cover + kRecords + which * 0x30ull + i * 4, record[i]);
    snprintf(b, sizeof b, ", grid %s%u m round %.1f %.1f, its record %.1f %.1f %.1f %.1f", known ? "" : "UNKNOWN ", grid.side, grid.x, grid.y, record[0], record[1], record[2], record[3]);
    std::string all = b;
    if (g_map.picture) {
        const snowmap::Area& a = g_map.area;
        snprintf(b, sizeof b, ", our map of %d points over %d m round %.1f %.1f, made in %.1f ms", g_map.side, a.side, a.x, a.y, ownpicture::lastMs());
        all += b;
    }
    if (ownpicture::waiting()) all += ", old maps that wait " + std::to_string(ownpicture::waiting());
    return g_map.why.empty() ? all : all + ", no map of ours: " + g_map.why;
}
std::string status() {
    const uint64_t cover = coverNow();
    uint32_t kind = 0;
    float edge = -1.f, share = -1.f;
    uint64_t map = 0;
    uint8_t warmth = 0, lit = 0;
    if (!get(cover + kKind, kind) || !get(cover + kEdge, edge) || !get(cover + kAnyWarmth, warmth)) return "no snow cover to read";
    get(image::reach(kMap), map), get(image::reach(kShare), share), get(image::reach(kLit), lit);
    uint64_t white = 0, grey = 0, colour = 0, bumps = 0, black = 0, snow = 0;
    get(image::reach(kBlack), black), get(cover + kNumbers, snow);
    get(image::reach(kWhite), white), get(image::reach(kGrey), grey), get(cover + kColour, colour), get(cover + kColour + 8, bumps);
    float none = 0.f, all = 0.f;
    get(cover + kNoneAbove, none), get(cover + kAllBelow, all);
    const auto name = [&](uint64_t p) { return !p ? "none" : p == g_map.picture ? "ours" : p == white ? "white" : p == grey ? "grey" : p == black ? "black" : p == g_tint.picture ? "painted" : "one of its own"; };
    int32_t pick = -1;
    uint8_t s[5]{};
    get(image::reach(kPick), pick);
    for (int i = 0; i < 5; ++i) get(cover + kSwitches[i], s[i]);
    uint64_t falls = 0;
    int32_t fallsKind = -1;
    float much = 0.f;
    if (get(image::reach(kFallsNow), falls) && image::plausible(falls)) get(falls, fallsKind), get(falls + 8, much);
    float drops = -1.f, slow = -1.f, fast = -1.f, box = -1.f;
    if (const uint64_t entry = entryOf(fallsKind)) {
        if (const uint64_t at = pointOf(entry, kDrops)) get(at, drops);
        if (const uint64_t at = pointOf(entry, kSpeeds)) get(at, slow), get(at + 4, fast);
        get(entry + kBox, box);
    }
    std::string look = "none";
    if (const uint64_t at = numbersOf(snow)) {
        look.clear();
        for (int i = 0; i < kSet; ++i) {
            float f = 0.f;
            char n[24];
            get(at + i * 4, f), snprintf(n, sizeof n, i ? " %.3g" : "%.3g", f), look += n;
        }
    }
    float shine[3] = {-9.f, -9.f, -9.f};
    for (int i = 0; i < 3; ++i) get(image::reach(kFlakeLight) + i * 4, shine[i]);
    uint64_t glows = 0;
    get(entryOf(fallsKind) + kPictures + 24, glows);
    char b[800], b2[160];
    snprintf(b, sizeof b, "colour %s, bumps %s, weighed %.1f to %.1f, kind %u, edge %.0f, any warmth %u, map %s, square %s, share of snow %.2f, lit %u, kind that falls %d, falling now %d at %.2f with %s pictures, %.2f drops, speed %.1f to %.1f, box %.1f, light %.2f %.2f %.2f, glow %u, switches %u%u%u%u%u, numbers %s", name(colour), name(bumps), none, all, kind, edge, warmth, name(map), !g_square.ours() ? "over the city" : g_map.frame == snowmap::Frame::grid ? "at sea" : g_map.frame == snowmap::Frame::square ? "over our map" : "over our map, turned", share, lit, pick, fallsKind, much, g.borrower ? "borrowed" : "its own", drops, slow, fast, box, shine[0], shine[1], shine[2], glows ? 1u : 0u, s[0], s[1], s[2], s[3], s[4], look.c_str());
    std::string more;
    if (const RainPicture r = rainPicture(); !r.known) more = ", rain picture not read";
    else snprintf(b2, sizeof b2, ", rain picture %s%s, from %.1f down to %.1f, about %.0f m across", r.on ? "on" : "off", r.there ? "" : " and not there", r.top, r.bottom, r.across), more = b2;
    if (g_cars.ours()) more += ", cars count as things";
    return b + more + mapStatus(cover);
}
void startAnew() { stop(), g = {}, g_look = {}, g_map = {}, g_tint = {}, g_carsRefused = false, ownpicture::startAnew(); }

}  // namespace vinco::snow
