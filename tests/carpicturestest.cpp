// Pictures of your own cars: whose it is, when it is old, what of the screen is taken, and what is tidied away (menu/car_pictures_core.h).
#include "../menu/car_pictures_core.h"
#include "../menu/release_car_stand.h"

#include <sstream>

#include "support/check.h"

using namespace vinco::carpics;

namespace {
constexpr uint64_t kModel = 0x1E4C5B339626C217ull, kOther = 0x2222222222222222ull;
bool visible(uint32_t p) { return p < 1000; }

std::array<Spot, 8> carAt(float x, float y, float w, float h) {
    std::array<Spot, 8> c;
    for (size_t i = 0; i < 8; ++i) c[i] = {i & 1 ? x + w : x, i & 2 ? y + h : y, true};
    return c;
}
// The picture of the release test, reckoned: you, the camera behind you, and a car that stands with its front half towards you. The camera is
// not known exactly. These fit the size and the place of the car in the pictures of 2026-12-27, 21:55.
struct Lens { float wide, back, side, up; };  // tan of half the width; metres behind you, to the right, above your middle
constexpr Lens kLenses[] = {{0.72f, 4.f, 0.f, 0.2f}, {0.72f, 4.f, 0.f, 0.5f}, {0.78f, 3.f, 0.f, 0.5f}, {0.78f, 3.f, 0.3f, 0.2f}, {0.78f, 3.f, 0.3f, 0.5f}, {0.82f, 2.5f, 0.f, 0.2f}, {0.73f, 2.8f, 0.41f, 0.2f}};
// The last one fits the lines of 2026-12-27, 23:59: your figure 529 of 1707 wide with its middle at 681, a saloon 14.7 m away at 1431 and at 219.
constexpr size_t kMeasured = std::size(kLenses) - 1;
Crop seen(const Lens& l, const Stand& s, float length, float width, float height, bool armed = false) {
    const float fx = -std::sin(s.aside), fy = std::cos(s.aside), rx = fy, ry = -fx, cx = -fx * l.back + rx * l.side, cy = -fy * l.back + ry * l.side, cz = 1.f + l.up;
    const auto at = [&](float x, float y, float z) {
        const float deep = (x - cx) * fx + (y - cy) * fy;
        return Spot{0.5f + ((x - cx) * rx + (y - cy) * ry) / (2.f * deep * l.wide), 0.5f - (z - cz) / (2.f * deep * l.wide * 9.f / 16.f), deep > 0.05f};
    };
    std::array<Spot, 8> corners;
    const float turn = 3.1415927f - 0.7f;
    for (size_t i = 0; i < 8; ++i) {
        const float x = i & 1 ? width / 2.f : -width / 2.f, y = i & 2 ? length / 2.f : -length / 2.f;
        corners[i] = at(x * std::cos(turn) - y * std::sin(turn), s.metres + x * std::sin(turn) + y * std::cos(turn), i & 4 ? height : 0.f);
    }
    // You as vhpanels::personBox and pieceOf() have it, then the minimap.
    const Spot head = at(0.f, 0.f, 1.86f), chest = at(0.f, 0.f, 0.94f);
    const float h = std::fabs(chest.y - head.y) * 1080.f, w = h * 0.74f;
    return cropOf(corners, 1920, 1080, {figureOf({(head.x + chest.x) * 960.f - w * 0.5f, head.y * 1080.f - h * 0.1f, w, h * 1.12f}, armed), {24, 838, 306, 206}, {1683, 840, 232, 232}});  // and the speedometer
}
int freeIn(const Stand& s, float length, float width, float height) {
    int n = 0;
    for (const Lens& l : kLenses) n += seen(l, s, length, width, height).cut == Cut::ok;
    return n;
}
std::vector<uint8_t> picture(uint8_t car, uint8_t round) {  // a car in the middle third, the street round it
    std::vector<uint8_t> px(320 * 180 * 3);
    for (size_t y = 0; y < 180; ++y)
        for (size_t x = 0; x < 320; ++x)
            for (size_t c = 0; c < 3; ++c) px[(y * 320 + x) * 3 + c] = x > 100 && x < 220 && y > 60 && y < 130 ? car : static_cast<uint8_t>(round + x % 24);
    return px;
}
Light light(uint8_t car, uint8_t round) {
    const auto px = picture(car, round);
    return litOf(px.data(), 320, 180, 960).light;
}
}  // namespace

int main() {
    // whose
    check("two of one model in the garage", garageCar(5, 100) != garageCar(5, 101) && garageCar(5, 100) == garageCar(5, 100));
    check("a car without a number of its own is nobody's", garageCar(5, 0) == 0 && garageCar(0, 7) == 0);
    check("the lists do not get into each other's way", listCar(kModel, "a") != modCar("market", "a") && listCar(kModel, "a") != listCar(kModel, "b") && !listCar(kModel, ""));
    check("a saved car is what it is made of", savedCar(kModel, {1, 2}) == savedCar(kModel, {1, 2}) && savedCar(kModel, {1, 2}) != savedCar(kModel, {1, 3}) && savedCar(kModel, {}) != savedCar(kOther, {}));
    check("two mods with the same word", modCar("a", "1") != modCar("b", "1") && modCar("ab", "c") != modCar("a", "bc"));

    // the look
    const uint64_t red = lookOf(kModel, {1, 2, 3}, visible);
    check("the order and a part named twice do not matter", red == lookOf(kModel, {3, 1, 2, 2, 0}, visible));
    check("an engine nobody sees", red == lookOf(kModel, {1, 2, 3, 5000}, visible));
    check("another paint, another model", red != lookOf(kModel, {1, 2, 4}, visible) && red != lookOf(kOther, {1, 2, 3}, visible));

    // which one stands there
    const std::vector<uint32_t> has = {1, 2, 3, 4, 5, 6};
    check("one fits", whichOf({{11, {1, 2, 3}}, {12, {1, 2, 9}}}, has) == 11);
    check("two fit: nobody can say", whichOf({{11, {1, 2, 3}}, {12, {1, 2, 4}}}, has) == 0);
    check("too little is known about it", whichOf({{11, {1, 2}}}, has) == 0 && whichOf({{11, {}}}, has) == 0);
    check("one that is certain beside one of which nothing is known", whichOf({{11, {1, 2, 3}}, {12, {}}}, has) == 0 && whichOf({{12, {}}, {11, {1, 2, 3}}}, has) == 0);
    check("none", whichOf({}, has) == 0 && whichOf({{11, {7, 8, 9}}}, has) == 0);

    // the piece of the screen
    const Crop c = cropOf(carAt(0.4f, 0.4f, 0.25f, 0.2f), 1920, 1080, {});
    check("in the middle", c.cut == Cut::ok && std::fabs(c.take.w * 9 - c.take.h * 16) < 1.f, wordOf(c.cut));
    check("the whole car with a margin", c.take.x < c.car.x && c.take.y < c.car.y && c.take.right() > c.car.right() && c.take.bottom() > c.car.bottom());
    const Crop edge = cropOf(carAt(0.01f, 0.4f, 0.3f, 0.2f), 1920, 1080, {});
    check("at the edge the piece moves inwards", edge.cut == Cut::ok && edge.take.x >= 0.f && edge.take.right() >= edge.car.right());
    check("half outside", cropOf(carAt(-0.05f, 0.4f, 0.3f, 0.2f), 1920, 1080, {}).cut == Cut::edge);
    check("behind you", cropOf({}, 1920, 1080, {}).cut == Cut::away);
    check("far away", cropOf(carAt(0.5f, 0.5f, 0.05f, 0.04f), 1920, 1080, {}).cut == Cut::small);
    check("a small window", cropOf(carAt(0.5f, 0.5f, 0.2f, 0.1f), 800, 450, {}).cut == Cut::small);
    check("right before your nose", cropOf(carAt(0.02f, 0.02f, 0.95f, 0.9f), 1920, 1080, {}).cut == Cut::large);
    check("a tall lorry gives a wide piece", cropOf(carAt(0.4f, 0.2f, 0.12f, 0.6f), 1920, 1080, {}).take.w > 1000.f);
    check("the minimap lies over it", cropOf(carAt(0.02f, 0.7f, 0.3f, 0.2f), 1920, 1080, {{24, 838, 306, 206}}).cut == Cut::covered);
    const Crop two = cropOf(carAt(0.02f, 0.7f, 0.3f, 0.2f), 1920, 1080, {{900, 0, 50, 50}, {24, 838, 306, 206}});
    check("and it is said which one", two.cut == Cut::covered && two.by == 1 && c.by == -1 && two.car.any());
    check("a display somewhere else", cropOf(carAt(0.4f, 0.4f, 0.25f, 0.2f), 1920, 1080, {{24, 838, 306, 206}}).cut == Cut::ok);
    check("nothing that can be reckoned with", cropOf(carAt(NAN, 0.4f, 0.25f, 0.2f), 1920, 1080, {}).cut == Cut::away);
    check("it stood still", still(c, c) && still(c, cropOf(carAt(0.405f, 0.4f, 0.25f, 0.2f), 1920, 1080, {})));
    check("you turned away meanwhile", !still(c, cropOf(carAt(0.45f, 0.4f, 0.25f, 0.2f), 1920, 1080, {})) && !still(c, {}));

    // where you stand in the release test
    constexpr struct { const char* name; float length, width, height; } kCars[] = {{"saloon", 4.55f, 1.85f, 1.45f}, {"motorbike", 2.1f, 0.85f, 1.2f}, {"lorry", 8.f, 2.6f, 3.2f}, {"small lorry", 6.5f, 2.3f, 2.9f}};
    for (const auto& k : kCars) {
        size_t free = 0;
        for (size_t l = 0; l < std::size(kLenses); ++l) {  // a few tries, and it lies free
            Stand s = standFor(k.length);
            int tries = 1;
            Crop p = seen(kLenses[l], s, k.length, k.width, k.height);
            for (; p.cut != Cut::ok && tries < 12; ++tries) s = standAfter(s, p, 1920.f, tries), p = seen(kLenses[l], s, k.length, k.width, k.height);
            free += p.cut == Cut::ok;
            if (l == kMeasured)
                check(std::string(k.name) + ": free beside you", p.cut == Cut::ok && tries <= 6 && s.metres < 33.f, std::to_string(tries) + " tries, " + std::to_string(s.metres) + " m, " + std::to_string(s.aside) + ", " + wordOf(p.cut));
        }
        check(std::string(k.name) + ": and with most other cameras", free + 2 >= std::size(kLenses), std::to_string(free));
    }
    {  // the game's sign over the car, 2026-12-28: the red saloon as it was measured, in pixels
        const Crop car{Cut::ok, {456.f, 507.f, 317.f, 142.f}, {431.f, 475.f, 367.f, 207.f}, -1};
        bool out = false;
        const Crop free = withoutSign(car, 512.f, 540.f, 1707.f, 960.f, {}, &out);
        check("sign: air below it: the piece begins there, a little smaller, the whole car in it", out && free.take.y > 509.f && free.take.y < 512.f && free.take.w >= kLeastPx && free.take.w <= 367.f && free.take.x <= 456.f && free.take.right() >= 773.f && free.take.bottom() > free.car.bottom(), std::to_string(free.take.y));
        // The green saloon as the log had it: the sign's lower edge at 546, the roof at 574.
        const Crop green{Cut::ok, {1117.f, 543.f, 313.f, 160.f}, {1057.f, 502.f, 433.f, 243.f}, -1};
        const Crop seen_ = withoutSign(green, 555.f, 560.f, 1707.f, 960.f, {}, &out);
        check("sign: the green saloon: between the sign and the roof, not at the upper edge", out && seen_.take.y > 547.f && seen_.take.y < 558.f && seen_.take.w < 370.f && seen_.take.bottom() > 703.f, std::to_string(seen_.take.y));
        const Crop van = withoutSign(car, 512.f, 511.f, 1707.f, 960.f, {}, &out);
        check("sign: a roof as high as the box is not cut off", !out && van.take.y == 475.f);
        check("sign: above the piece already", withoutSign(car, 440.f, 515.f, 1707.f, 960.f, {}, &out).take.y == 475.f && out);
        check("sign: no display comes in from below", withoutSign(car, 512.f, 540.f, 1707.f, 960.f, {{500.f, 700.f, 50.f, 50.f}}, &out).take.y == 475.f && !out);
        check("sign: not out of the window", withoutSign(car, 512.f, 540.f, 1707.f, 700.f, {}, &out).take.y == 475.f && !out);
        check("sign: the top is not known", withoutSign(car, 512.f, NAN, 1707.f, 960.f, {}, &out).take.y == 475.f && !out);
        Door d;
        check("door: none open, no wait", !doorWaits(d, false, 5000));
        check("door: open, and a second until it is shut whole", doorWaits(d, true, 5000) && doorWaits(d, true, 6000) && doorWaits(d, false, 6500) && !doorWaits(d, false, 7000));
        Door torn;
        check("door: one that stays open: eight seconds, then the picture all the same", doorWaits(torn, true, 100) && doorWaits(torn, true, 8000) && !doorWaits(torn, true, 8100) && !doorWaits(torn, true, 60000));
    }
    {  // the lorry of 2026-12-28: it lay free and there was no picture; further away it was too small
        float m = 22.7f;
        bool less = true, free = true;
        for (int i = 0; i < 6; ++i) {
            const float next = nearer(m, 6.6f);
            less &= next <= m, m = next;
            const Crop p = seen(kLenses[kMeasured], {m, 0.46f}, 6.6f, 2.3f, 3.f);
            free &= p.cut != Cut::small && p.cut != Cut::large;
        }
        check("no picture: nearer each time, never too small nor too close", less && free && m > 12.f && m < 16.f, std::to_string(m));
        check("nearer is never further away", nearer(6.f, 10.f) <= 6.f);
        check("what a lorry carries is the lorry", inItsBox({0.9f, -3.f, 2.9f}, {-1.f, -3.3f, -0.5f}, {1.f, 3.3f, 2.8f}));
        check("what stands before it is not", !inItsBox({0.f, 4.f, 1.f}, {-1.f, -3.3f, -0.5f}, {1.f, 3.3f, 2.8f}) && !inItsBox({NAN, 0.f, 1.f}, {-1.f, -3.3f, -0.5f}, {1.f, 3.3f, 2.8f}));
    }
    {  // as it was on 2026-12-27, 23:59: at the right edge, over the place of the speedometer
        const Crop was{Cut::covered, {1201.f, 574.f, 402.f, 162.f}, {1169.f, 524.f, 467.f, 263.f}, 0};
        const Stand next = standAfter({13.9f, 0.56f}, was, 1707.f, 1);
        check("too far to the right: the next look is less far past it", next.aside < 0.45f && next.aside > 0.3f, std::to_string(next.aside));
        check("not in the picture: the same again", std::fabs(standAfter({13.9f, 0.46f}, {}, 1707.f, 1).aside - 0.46f) < 0.001f);
    }
    {  // your own figure
        const Box person{551.f, 281.f, 294.f, 444.f}, bare = figureOf(person, false), armed = figureOf(person, true);  // 2026-12-27, 23:58
        check("your figure with a margin on both sides", bare.x < 534.f && bare.right() > 827.f && bare.w < 390.f, std::to_string(bare.x) + " to " + std::to_string(bare.right()));
        check("with a weapon in the hand it is as wide as before", std::fabs(armed.w - 529.f) < 1.f && armed.x < bare.x && armed.right() > bare.right());
        check("in the middle of it, and down to the feet", std::fabs(bare.x + bare.right() - armed.x - armed.right()) < 0.1f && bare.h == armed.h && bare.bottom() > 1400.f);
        int free = 0, before = 0, asked = 0;  // everywhere around you where a saloon may stand, on both sides
        for (float m = 8.f; m < 22.f; m += 0.5f)
            for (float aside = -0.8f; aside < 0.81f; aside += 0.05f, ++asked)
                free += seen(kLenses[kMeasured], {m, aside}, 4.55f, 1.85f, 1.45f).cut == Cut::ok, before += seen(kLenses[kMeasured], {m, aside}, 4.55f, 1.85f, 1.45f, true).cut == Cut::ok;
        check("more places to stand than before", free > before && before > 0, std::to_string(free) + " and " + std::to_string(before) + " of " + std::to_string(asked));
        printf("note  places to stand: %d, before %d, of %d\n", free, before, asked);
    }
    for (const float aside : {0.42f, -0.42f, 0.34f, -0.34f}) {
        const Crop was = seen(kLenses[2], {6.f, aside}, 4.55f, 1.85f, 1.45f);
        check("6 m away, as it was: you are in the way", was.cut == Cut::covered && was.by == 0 && freeIn({6.f, aside}, 4.55f, 1.85f, 1.45f) == 0, wordOf(was.cut));
    }

    // the light
    check("a red car by day", light(90, 120) == Light::ok);
    check("a black car by day", light(3, 110) == Light::ok);
    check("a white car by day", light(252, 110) == Light::ok);
    check("any car at night", light(20, 4) == Light::dark && light(200, 4) == Light::dark);
    check("the game's black picture, and none", light(0, 0) == Light::dark && litOf(nullptr, 320, 180, 960).light == Light::nothing);
    const std::vector<uint8_t> grey(320 * 180 * 3, 128), white(320 * 180 * 3, 255);
    check("one colour, and all white", litOf(grey.data(), 320, 180, 960).light == Light::flat && litOf(white.data(), 320, 180, 960).light == Light::glare);

    check("later and later", waitAfter(1) < waitAfter(2) && waitAfter(kTries) == waitAfter(99) && waitAfter(0) == waitAfter(1));

    // the list
    Book b;
    b.put(11, kModel, red, b.nextNumber(), false, 100);
    check("there it is, and only for this model", b.find(11, kModel) && b.find(11, kModel)->number == 1 && !b.find(11, kOther) && !b.find(0) && !b.find(12));
    check("the same look needs no picture", !b.wants(11, kModel, red) && b.wants(12, kModel, red) && !b.wants(0, kModel, red) && !b.wants(12, kModel, 0));
    check("painted: the old one stays and counts as old", b.looks(11, kModel, red + 1, 200) && b.find(11, kModel)->old && b.wants(11, kModel, red + 1));
    check("painted back: it is right again", b.looks(11, kModel, red, 210) && !b.find(11)->old && !b.looks(11, kModel, red, 220));
    check("nobody knows how it looks now: nothing changes", !b.looks(11, kModel, 0, 230) && !b.find(11)->old);
    b.put(11, kModel, red + 1, b.nextNumber(), true, 300);
    check("a new one has a new number, the old file goes", b.find(11)->number == 2 && b.find(11)->studio && b.takeGone() == std::vector<uint32_t>{1} && b.takeGone().empty());
    check("one of the studio stays while the car looks like it", !b.wants(11, kModel, red + 1) && b.wants(11, kModel, red));
    b.put(12, kModel, red + 1, 2, true, 300);
    check("two lists share a picture", b.size() == 2 && b.pictures() == 1 && b.drop(11) && b.takeGone().empty() && b.drop(12) && b.takeGone() == std::vector<uint32_t>{2});
    b.put(12, kModel, red, b.nextNumber(), false, 300);
    check("another model under the same owner: away with it", b.looks(12, kOther, red, 310) && !b.find(12) && b.takeGone().size() == 1);

    b.put(20, kModel, red, b.nextNumber(), false, 400);
    check("a saved car was changed", b.move(20, 21, kModel, red + 5) && !b.find(20) && b.find(21)->old && b.takeGone().empty());
    check("into another model", b.move(21, 22, kOther, red) && !b.find(22) && b.takeGone().size() == 1);

    // the file
    Book w;
    w.put(1, kModel, red, 7, true, 10), w.put(0xFFFFFFFFFFFFFFFFull, kOther, 5, 9, false, 20), w.looks(1, kModel, 4, 30);
    Book r;
    std::istringstream file(w.text());
    int bad = 0;
    for (std::string l; std::getline(file, l);) if (l[0] != '#' && !r.line(l)) ++bad;
    check("comes back from the file", !bad && r.text() == w.text() && r.size() == 2 && r.find(1)->old && r.find(1)->studio, r.text());
    check("a number is never given twice", r.nextNumber() == 10);
    for (const char* l : {"", "last\t", "last\t-1", "x", "1\t2\t3", "1\t2\t3\t4\t5\t6\t7\t8\t9", "0\t1\t1\t1\t1\t1\t0\t0", "1\t1\t1\t0\t1\t1\t0\t0", "1\t1\t1\t1\t1\t1\t2\t0", "-1\t1\t1\t1\t1\t1\t0\t0", "1\t1\t1\t99999999999\t1\t1\t0\t0"})
        check(std::string("a line that is none: ") + l, !r.line(l));
    check("nothing but numbers in it", w.text().find(':') == w.text().rfind(':') && w.text().find('\\') == std::string::npos && w.text().find('/') == std::string::npos);

    {  // cars you left before there was a picture
        Book a;
        check("a wish is noted once, and once a day", a.wish(1, kModel, 1000) && !a.wish(1, kModel, 2000) && a.wish(1, kModel, 1000 + 86'400) && a.wishes() == 1);
        check("no wish for nobody's car", !a.wish(0, kModel, 1) && !a.wish(2, 0, 1) && a.wishes() == 1);
        check("which models are looked for", a.wished(kModel) && !a.wished(kOther));
        a.wish(2, kOther, 5000);
        Book again;
        std::istringstream lines(a.text());
        int wrong = 0;
        for (std::string l; std::getline(lines, l);) if (l[0] != '#' && !again.line(l)) ++wrong;
        check("a wish comes back after an end of the game", !wrong && again.wishes() == 2 && again.wished(kModel) && again.wished(kOther) && again.text() == a.text(), again.text());
        a.put(1, kModel, red, a.nextNumber(), false, 6000);
        check("with its picture the wish is over", a.wishes() == 1 && !a.wished(kModel) && !a.unwish(1));
        check("a saved car was changed: the wish goes with it", a.move(2, 3, kOther, red) && a.wishes() == 1 && a.unwish(3));
        a.wish(4, kModel, 100), a.wish(5, kModel, 900'000);
        check("after two weeks it is forgotten", a.oldWishesGo(100 + kWishLasts + 1) && a.wishes() == 1 && !a.oldWishesGo(100 + kWishLasts + 1) && a.unwish(5));
        for (uint32_t i = 1; i <= 30; ++i) a.wish(100 + i, kModel, i);
        check("no more than so many, the oldest go", a.wishes() == kMostWishes && !a.unwish(106) && a.unwish(107));
        a.clear();
        check("all pictures away: the wishes as well", a.wishes() == 0);
        for (const char* l : {"wish", "wish\t1\t2", "wish\t0\t1\t1", "wish\t1\t0\t1", "wish\t1\t1\tx", "wish\t1\t1\t1\t1"}) check(std::string("a wish that is none: ") + l, !a.line(l) && !a.wishes());
    }

    // the colour of the doors: twelve pictures of 2026-12-28, in the first six the paint is to be seen
    {
        const Rgb seen[] = {{151, 34, 37}, {48, 50, 82}, {43, 79, 25}, {42, 40, 33}, {200, 193, 177}}, silver[] = {{188, 167, 141}, {136, 127, 109}, {188, 186, 150}, {130, 118, 86}};
        for (int i = 0; i < 5; ++i) check("paint: seen " + std::to_string(i), looksLike(seen[i], static_cast<Paint>(i)));
        for (int i = 0; i < 4; ++i) check("paint: under a silver shine " + std::to_string(i), !looksLike(silver[i], static_cast<Paint>(i)));
        check("paint: the green one again", looksLike({25, 58, 16}, Paint::green) && !looksLike({185, 187, 154}, Paint::green));
        for (int i = 0; i < 5; ++i) check("paint: without a picture none " + std::to_string(i), !looksLike({}, static_cast<Paint>(i)));
        std::vector<uint8_t> px(100 * 50 * 3 + 50 * 4, 9);
        for (int y = 10; y < 20; ++y) for (int x = 50; x < 70; ++x) { uint8_t* p = px.data() + y * 304 + x * 3; p[0] = 30, p[1] = 20, p[2] = x == 50 ? 255 : 150; }
        const Rgb m = middleOf(px.data(), 100, 50, 304, {0.5f, 0.2f, 0.2f, 0.2f});
        check("paint: the middle value, red last in the bytes", m.r == 150 && m.g == 20 && m.b == 30, std::to_string(m.r));
        check("paint: too small a part, no picture", middleOf(px.data(), 100, 50, 304, {0.5f, 0.2f, 0.02f, 0.02f}).r < 0 && middleOf(nullptr, 100, 50, 304, {0, 0, 1, 1}).r < 0);
        const Box d = doorsOf({100, 200, 200, 100});
        check("paint: where the doors are", d.x == 200.f && d.y == 242.f && d.right() < 300.f && d.bottom() < 300.f);
    }

    // tidying up
    Book t;
    for (uint32_t i = 1; i <= 6; ++i) t.put(i, kModel, red, i, false, 100 + i);
    t.put(7, kModel, red, 1, false, 900);  // the oldest picture is that of another car as well, which was seen just now
    check("within the limit nothing goes", t.tidy(6, [](const Record&) { return false; }) == 0);
    check("a car that is gone goes first, though it was seen later", t.tidy(5, [](const Record& x) { return x.owner != 6; }) == 1 && !t.find(6) && t.find(2));
    check("then the one not seen for the longest time", t.tidy(3, [](const Record&) { return true; }) == 2 && !t.find(2) && !t.find(3) && t.find(1) && t.find(7) && t.find(5));
    check("their files", t.takeGone() == std::vector<uint32_t>{6, 2, 3});
    check("seen again: once a day is enough", !t.touch(5, 200) && t.touch(5, 105 + 86'400) && t.find(5)->seen == 86'505 && !t.touch(99, 1));
    check("a picture whose file is gone", t.dropUnless([](const Record& x) { return x.number != 5; }) == 1 && !t.find(5) && t.takeGone() == std::vector<uint32_t>{5});
    t.clear();
    check("all away", t.size() == 0 && t.takeGone().size() == 2 && t.nextNumber() == 7);

    check("the name of a file", fileOf(12) == "12.jpg" && numberOf("12.jpg") == 12);
    for (const char* f : {"", ".jpg", "012.jpg", "a.jpg", "12.png", "-1.jpg", "99999999999.jpg", "12.jpg.tmp"}) check(std::string("a file that is not ours: ") + f, numberOf(f) == 0);
    check("the word for a page of a mod", ownerIn(wordFor(0x1234567890ABCDEFull)) == 0x1234567890ABCDEFull && ownerIn(wordFor(1)) == 1);
    for (const char* f : {"", "own:", "own:123", "own:123456789012345g", "0x1234567890123456", "OWN:1234567890ABCDEF"}) check(std::string("no such word: ") + f, ownerIn(f) == 0);
    return vtest::finish("carpicturestest");
}
