// The picture on the identity card: whose it is, what of the screen is taken, and which picture is thrown away (menu/id_pictures_core.h).
#include "../menu/id_pictures_core.h"

#include <vector>

#include "support/check.h"

using namespace vinco::idpic;
using vtest::check;

namespace {
struct Canvas {  // a picture of one colour, with a face in the middle
    int w = kWide, h = kHigh, stride = (kWide * 3 + 3) & ~3;
    std::vector<uint8_t> px = std::vector<uint8_t>(static_cast<size_t>(stride) * static_cast<size_t>(kHigh));
    void fill(float x0, float x1, float y0, float y1, int r, int g, int b, int rough = 0) {
        for (int y = static_cast<int>(y0 * static_cast<float>(h)); y < static_cast<int>(y1 * static_cast<float>(h)); ++y)
            for (int x = static_cast<int>(x0 * static_cast<float>(w)); x < static_cast<int>(x1 * static_cast<float>(w)); ++x) {
                uint8_t* p = px.data() + static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x) * 3;
                const int d = (x / 4 + y / 4) % 2 ? rough : -rough;
                p[0] = static_cast<uint8_t>(std::clamp(b + d, 0, 255)), p[1] = static_cast<uint8_t>(std::clamp(g + d, 0, 255)), p[2] = static_cast<uint8_t>(std::clamp(r + d, 0, 255));
            }
    }
    Is is() const { return lookOf(px.data(), w, h, stride).is; }
};
Canvas person(int wall, int face, int rough = 0) {
    Canvas c;
    c.fill(0.f, 1.f, 0.f, 1.f, wall, wall, wall, rough), c.fill(0.2f, 0.8f, 0.1f, 1.f, face, face * 3 / 4, face * 3 / 5);
    return c;
}
void whose() {
    check("Lucia and Jason, nobody else", whoOf("jason") == 0 && whoOf("lucia") == 1 && whoOf("") == -1 && whoOf("you") == -1 && whoOf("Lucia") == -1 && whoOf("../lucia") == -1);
    check("a file and its number", fileOf(1, 7, false) == "lucia-7.jpg" && numberIn("lucia-7.jpg", 1, false) == 7 && numberIn("lucia-7.jpg", 0, false) == 0);
    check("the test has files of its own", fileOf(0, 1, true) == "test-jason-1.jpg" && numberIn("test-jason-1.jpg", 0, false) == 0 && numberIn("jason-1.jpg", 0, true) == 0 && numberIn("test-jason-1.jpg", 0, true) == 1);
    for (const char* other : {"lucia-.jpg", "lucia-x.jpg", "lucia-1.png", "lucia-123456789.jpg", "lucia-1.jpg.jpg", "lucia"}) check(std::string("not one of ours: ") + other, numberIn(other, 1, false) == 0);
}
void piece() {
    // 1.3 m away with an angle of 24 degrees 1,080 lines are 0.553 m: 1,954 pixels a metre.
    const Piece p = pieceOf(960.f, 540.f, 1954.f, 1920.f, 1080.f);
    check("the piece round the head, five to six", std::fabs(p.h - 664.f) < 2.f && std::fabs(p.w * 6.f - p.h * 5.f) < 1.f && std::fabs(p.x + p.w / 2.f - 960.f) < 0.1f);
    check("far away, or not whole: none", pieceOf(960.f, 540.f, 400.f, 1920.f, 1080.f).w == 0.f && pieceOf(100.f, 540.f, 1954.f, 1920.f, 1080.f).w == 0.f && pieceOf(960.f, 100.f, 1954.f, 1920.f, 1080.f).w == 0.f);
    check("no number: none", pieceOf(NAN, 540.f, 1954.f, 1920.f, 1080.f).w == 0.f);
    check("the minimap is not in the way, a display on the head is", !meets(p, {24.f, 838.f, 306.f, 206.f}) && meets(p, {900.f, 300.f, 200.f, 60.f}));
    Piece moved = p;
    moved.x += p.w * 0.02f;
    check("a breath is no movement, a turn is", still(p, moved) && !still(p, {p.x + p.w * 0.1f, p.y, p.w, p.h}) && !still(p, {}));
}
void looks() {
    check("before a plain wall", person(200, 150).is() == Is::good);
    check("a grey wall does as well", person(110, 130).is() == Is::good);
    check("a street behind it", person(120, 150, 40).is() == Is::busy);
    Canvas c = person(200, 150);
    c.fill(0.f, 0.15f, 0.f, 1.f, 40, 120, 60);
    check("a green car at one side", c.is() == Is::busy);
    c = person(200, 150), c.fill(0.f, 0.15f, 0.f, 1.f, 90, 90, 90);
    check("two grounds", c.is() == Is::busy);
    c = Canvas{}, c.fill(0.f, 1.f, 0.f, 1.f, 210, 60, 50), c.fill(0.2f, 0.8f, 0.1f, 1.f, 150, 120, 100);
    check("a red ground is not neutral", c.is() == Is::busy);
    c = Canvas{}, c.fill(0.f, 1.f, 0.f, 1.f, 145, 118, 85), c.fill(0.2f, 0.8f, 0.1f, 1.f, 170, 125, 80, 20);
    check("the white wall in the evening sun is plain", c.is() == Is::good);
    vinco::idpic::evened(c.px.data(), c.w, c.h, c.stride, lookOf(c.px.data(), c.w, c.h, c.stride));
    check("and grey in the picture", lookOf(c.px.data(), c.w, c.h, c.stride).colour < 3.f);
    c = Canvas{}, c.fill(0.f, 1.f, 0.f, 1.f, 200, 155, 90), c.fill(0.2f, 0.8f, 0.1f, 1.f, 140, 95, 50, 40);
    check("nor does the last sun before the night spoil it", c.is() == Is::good);
    vinco::idpic::evened(c.px.data(), c.w, c.h, c.stride, lookOf(c.px.data(), c.w, c.h, c.stride));
    check("grey as well", lookOf(c.px.data(), c.w, c.h, c.stride).colour < 3.f);
    c = Canvas{}, c.fill(0.f, 1.f, 0.f, 1.f, 90, 120, 150), c.fill(0.2f, 0.8f, 0.1f, 1.f, 150, 120, 100);
    check("the bare wall is no picture of anybody", [] { Canvas e; e.fill(0.f, 1.f, 0.f, 1.f, 150, 135, 90, 6); return e.is(); }() == Is::nothing);
    const auto real = vinco::idpic::scaled({700.f, 200.f, 400.f, 480.f}, 1920.f, 1080.f, 3840.f, 2160.f);
    check("Windows at 200 %: the same place in real pixels", real.x == 1400.f && real.y == 400.f && real.w == 800.f && real.h == 960.f);
    check("the sky is no wall", c.is() == Is::busy);
    check("too dark, nothing", person(200, 30).is() == Is::dark && lookOf(nullptr, 300, 360, 900).is == Is::nothing);
    Canvas b;
    b.fill(0.f, 1.f, 0.f, 1.f, 255, 255, 255);
    check("all white", b.is() == Is::bright);
    b = person(200, 150), b.fill(0.2f, 0.8f, 0.1f, 1.f, 240, 235, 230);
    check("too bright: the face without its skin", b.is() == Is::bright);
    check("each has a word", *wordOf(Is::good) == 0 && *wordOf(Is::busy) && std::string(wordOf(Is::dark)) == "it is too dark" && std::string(wordOf(Is::bright)) == "it is too bright");
}
}  // namespace

int main() {
    whose(), piece(), looks();
    return vtest::finish("idpicturestest");
}
