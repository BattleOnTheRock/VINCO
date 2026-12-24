// Notification cards and mouse pointer of the hook, both without a window: a made-up clock, a canvas that writes down, a pretended desktop.
#include "../hook/notices.h"
#include "../hook/pointer.h"
#include "support/check.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace vinco;

namespace {

// ---------------------------------------------------------------- cards

struct Box { float x, y, w, h; };
struct Shape { Box box; int corners; uint32_t from, to; float x0, y0, x1, y1; std::vector<float> xy; };
struct Line { std::string text; float x, y, size; uint32_t rgba; };

struct Paper : Notices::Canvas {
    std::vector<Shape> shapes;
    std::vector<Line> lines;
    bool sound = true;  // everything a painter would accept
    void shape(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) override {
        sound = sound && count >= 3 && count <= 64;
        float l = 9, t = 9, r = -9, b = -9;
        for (int i = 0; i < count; ++i) {
            sound = sound && std::isfinite(xy[i * 2]) && std::isfinite(xy[i * 2 + 1]);
            l = std::min(l, xy[i * 2]), r = std::max(r, xy[i * 2]), t = std::min(t, xy[i * 2 + 1]), b = std::max(b, xy[i * 2 + 1]);
        }
        shapes.push_back({{l, t, r - l, b - t}, count, from, to, x0, y0, x1, y1, std::vector<float>(xy, xy + count * 2)});
    }
    void text(const char* utf8, float x, float y, float size, uint32_t rgba) override { lines.push_back({utf8, x, y, size, rgba}); }
    size_t cards() const { return shapes.size() / 3; }
    const Shape& shadow(size_t card) const { return shapes[card * 3]; }  // the oldest card is number 0
    const Shape& card(size_t card) const { return shapes[card * 3 + 1]; }
    const Shape& stripe(size_t card) const { return shapes[card * 3 + 2]; }
};
constexpr int kW = 1920, kH = 1080;
Paper paint(Notices& n, uint64_t now, int w = kW, int h = kH, Notices::TextFilter filter = nullptr) {
    Paper p;
    n.draw(now, w, h, filter, p);
    return p;
}
bool near(float a, float b, float by = 0.00002f) { return std::fabs(a - b) <= by; }
bool same(const Box& a, const Box& b) { return near(a.x, b.x) && near(a.y, b.y) && near(a.w, b.w) && near(a.h, b.h); }
std::string say(const Box& b) { return std::to_string(b.x) + " " + std::to_string(b.y) + " " + std::to_string(b.w) + " " + std::to_string(b.h); }
std::string say(float a) { return std::to_string(a); }
std::string many(int n, char c = 'x') { return std::string(static_cast<size_t>(n), c); }
size_t letters(const std::string& s) {
    size_t n = 0;
    for (char c : s) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    return n;
}

void lineTests() {
    std::string a, b;
    auto cut = [&](const std::string& s, int most = 78) { Notices::breakText(s, most, a, b); };
    cut(many(78));
    check("78 letters are one line", a == many(78) && b.empty(), a + "|" + b);
    cut(many(79));
    check("without a blank the cut comes after 78", a == many(78) && b == "x", a + "|" + b);
    cut(many(45) + " " + many(10) + " " + many(43));
    check("the first blank from the middle on", a == many(45) + " " + many(10) && b == many(43), a + "|" + b);
    cut(many(50) + " " + many(49));
    check("a blank right in the middle counts", a == many(50) && b == many(49), a + "|" + b);
    cut(many(77) + " " + many(20));
    check("the last blank that lies within the first 78", a == many(77) && b == many(20), a + "|" + b);
    cut(many(20) + " " + many(10) + " " + many(60));
    check("else the last blank before the middle", a == many(20) + " " + many(10) && b == many(60), a + "|" + b);
    cut(many(78) + " " + many(20));
    check("a blank behind them does not count, and does not open the second line", a == many(78) && b == many(20), a + "|" + b);
    cut(many(30) + " " + many(49) + " " + many(120));
    check("a text of 200 letters: the first line still has 78 at most", a == many(30) && b == many(49) + " " + many(27) + "\xE2\x80\xA6", a + "|" + b);
    check("the second line ends with three points and has 78 letters", letters(b) == 78);
    cut(many(60) + " " + many(78));
    check("a second line of 78 letters stays whole", b == many(78), b);
    cut(many(70) + "   " + many(30));
    check("several blanks at the cut all go", a == many(70) && b == many(30), a + "|" + b);

    std::string umlauts;
    for (int i = 0; i < 78; ++i) umlauts += "\xC3\xA4";
    cut(umlauts);
    check("letters count, not bytes", a == umlauts && b.empty());
    cut(umlauts + "\xF0\x9F\x98\x80\xE2\x82\xAC");
    check("a cut never goes through a letter", a == umlauts && b == "\xF0\x9F\x98\x80\xE2\x82\xAC", b);

    std::mt19937 dice(4711);
    bool good = true;
    std::string worst;
    for (int i = 0; i < 20000; ++i) {  // broken bytes and all lengths
        std::string s;
        const int n = static_cast<int>(dice() % 260);
        const int kind = static_cast<int>(dice() % 3);
        for (int k = 0; k < n; ++k) s += kind == 0 ? static_cast<char>(dice() % 255 + 1) : dice() % 9 ? 'a' : ' ';
        const int most = 10 + static_cast<int>(dice() % 69);
        cut(s, most);
        // with broken bytes only the number of bytes can be compared
        const bool fits = kind == 0 ? a.size() <= static_cast<size_t>(most) * 4 && b.size() <= static_cast<size_t>(most) * 4 + 3
                                    : letters(a) <= static_cast<size_t>(most) && letters(b) <= static_cast<size_t>(most);
        const bool nothingLost = kind == 0 || b.size() >= 3 && b.compare(b.size() - 3, 3, "\xE2\x80\xA6") == 0 ||
                                 std::count(s.begin(), s.end(), 'a') == std::count(a.begin(), a.end(), 'a') + std::count(b.begin(), b.end(), 'a');
        if ((!fits || !nothingLost || (a.empty() && !b.empty())) && good) good = false, worst = s;
    }
    check("20,000 random texts: both lines fit, nothing is lost without the three points", good, worst);
}

void cardTests() {
    {
        Notices n;
        n.add(nullptr), n.add(""), n.add("   "), n.add("\n\t");
        check("null, empty and blank texts make no card", paint(n, 1000).shapes.empty());
    }
    {   // One card of 20 letters at every place: 0, 100, 300 and 4,300 ms.
        const float wide = 20 * 0.545f * 0.0185f * 9 / 16 + 0.0235f;
        for (int place = 0; place < 5; ++place) {
            const std::string at = "place " + std::to_string(place) + ": ";
            Notices n;
            n.setPlace(place);
            n.add(many(20).c_str());
            const float restX = place < 2 ? 0.015f : place == 2 ? 0.5f - wide / 2 : 0.985f - wide;
            const float restY = place == 0 || place == 4 ? 0.860f : 0.060f;
            for (const auto& [ms, share, opacity] : {std::tuple{0, 0.f, 0.f}, {100, 1 - 120.f * 120 * 120 / (220.f * 220 * 220), 1 - 120.f * 120 * 120 / (220.f * 220 * 220)}, {300, 1.f, 1.f}, {4300, 1.f, 0.5f}}) {
                const Paper p = paint(n, 5000 + static_cast<uint64_t>(ms));
                const std::string when = at + std::to_string(ms) + " ms, ";
                if (!check(when + "one card with shadow, stripe and one line", p.shapes.size() == 3 && p.lines.size() == 1 && p.sound)) continue;
                const float x = restX + (place < 2 ? -0.018f : place == 2 ? 0.f : 0.018f) * (1 - share), y = restY - (place == 2 ? 0.014f * (1 - share) : 0.f);
                auto faint = [&](uint32_t rgba) { return (rgba & 0xFFFFFF00u) | static_cast<uint32_t>(std::lround(static_cast<float>(rgba & 0xFF) * opacity)); };
                const Shape &s = p.shadow(0), &c = p.card(0), &t = p.stripe(0);
                check(when + "the card's place", same(c.box, {x, y, wide, 0.040f}), say(c.box));
                check(when + "the shadow's place", same(s.box, {x - 0.0008f, y + 0.0016f, wide + 0.0016f, 0.042f}), say(s.box));
                check(when + "the stripe's place", same(t.box, {x + 0.0042f, y + 0.0095f, 0.0022f, 0.021f}), say(t.box));
                check(when + "the text's place", near(p.lines[0].x, x + 0.0125f) && near(p.lines[0].y, y + 0.0075f) && p.lines[0].size == 0.0185f && p.lines[0].text == many(20));
                check(when + "colours", s.from == faint(0x00000030) && s.to == faint(0x00000060) && c.from == faint(0x232938F0) && c.to == faint(0x0D1119F4) &&
                                            t.from == faint(0xFF3E9AFF) && t.to == faint(0xFF9A4DFF) && p.lines[0].rgba == faint(0xF2F2F7FF));
                check(when + "the blend goes from above to below", near(c.y0, y) && near(c.y1, y + 0.040f) && c.x0 == c.x1);
            }
            check(at + "still there at 4,499 ms, gone at 4,500", paint(n, 9499).cards() == 1 && paint(n, 9500).cards() == 0);
        }
    }
    {
        Notices n;
        n.add(many(20).c_str());
        paint(n, 0);
        const Shape c = paint(n, 300).card(0);
        // 32 corners; the first lies at the right, at the height where the upper right corner ends
        check("corners: 8 points each, radius 0.0090 of the height, round on the screen", c.corners == 32 &&
              near(c.xy[0], c.box.x + c.box.w) && near(c.xy[1], c.box.y + 0.0090f) && near(c.xy[14], c.box.x + c.box.w - 0.0090f * 9 / 16) && near(c.xy[15], c.box.y));
    }
    {   // two lines
        Notices n;
        const std::string text = many(50) + " " + many(40);
        n.add(text.c_str());
        paint(n, 100);
        const Paper p = paint(n, 400);
        check("two lines: height 0.0635, width of the longer one", p.cards() == 1 && same(p.card(0).box, {0.015f, 0.900f - 0.0635f, 50 * 0.545f * 0.0185f * 9 / 16 + 0.0235f, 0.0635f}));
        check("two lines: the second 0.0235 below the first", p.lines.size() == 2 && p.lines[0].text == many(50) && p.lines[1].text == many(40) &&
              near(p.lines[1].y - p.lines[0].y, 0.0235f) && p.lines[1].x == p.lines[0].x);
        check("two lines stay 6 s", paint(n, 6099).cards() == 1 && paint(n, 6100).cards() == 0);
    }
    {
        Notices n;
        n.add("a"), n.add(many(78).c_str());
        paint(n, 0);
        const Paper p = paint(n, 300);
        check("the narrowest card is 0.120 wide", near(p.card(0).box.w, 0.120f), say(p.card(0).box.w));
        check("78 letters fit on a card at 16:9", p.card(1).box.w < 0.480f && p.card(1).box.w > 0.46f, say(p.card(1).box.w));
    }
    // every place, one to five cards, one and two lines, several windows
    {
        bool inside = true, apart = true, order = true, fits = true, sound = true;
        std::string where;
        for (const auto& [w, h] : {std::pair{1707, 960}, {3840, 2160}, {3440, 1440}, {1920, 1200}, {1024, 768}, {600, 900}, {0, 0}})
            for (int place = 0; place < 5; ++place)
                for (int count = 1; count <= 5; ++count)
                    for (int kinds = 0; kinds < 1 << count; ++kinds) {
                        Notices n;
                        n.setPlace(place);
                        uint64_t now = 1000;
                        for (int i = 0; i < count; ++i, now += 40) {
                            n.add((std::to_string(i) + (kinds >> i & 1 ? many(70) + " " + many(200) : many(10))).c_str());
                            paint(n, now, w, h);
                        }
                        const Paper p = paint(n, now + 220, w, h);  // 260 ms after the last one
                        const std::string here = std::to_string(w) + "x" + std::to_string(h) + " place " + std::to_string(place) + " cards " + std::to_string(count);
                        sound = sound && p.sound && static_cast<int>(p.cards()) == count;
                        for (size_t i = 0; i < p.cards(); ++i) {
                            const Box &b = p.card(i).box, &s = p.shadow(i).box;
                            if (b.x < 0 || b.y < 0 || b.x + b.w > 1 || b.y + b.h > 1 || s.x < 0 || s.x + s.w > 1 || s.y + s.h > 1) inside = false, where = here;
                            for (size_t k = 0; k < i; ++k) {
                                const Box& o = p.card(k).box;
                                if (b.y < o.y + o.h && o.y < b.y + b.h) apart = false, where = here;
                                if ((place == 0 || place == 4) != (b.y > o.y)) order = false, where = here;
                            }
                        }
                        const float letter = 0.545f * 0.0185f * (w ? static_cast<float>(h) / static_cast<float>(w) : 9.f / 16);
                        for (const Line& l : p.lines)
                            if (static_cast<float>(letters(l.text)) * letter + 0.0235f > 0.4801f) fits = false, where = here;
                    }
        check("at every place, 1 to 5 cards of 1 and 2 lines, 7 windows: all inside", inside, where);
        check("none lies on another", apart, where);
        check("the newest is nearest to the edge", order, where);
        check("no line is longer than the widest card", fits, where);
        check("every shape is one the painter takes", sound, where);
    }
    {   // the sixth
        Notices n;
        for (int i = 0; i < 5; ++i) n.add(std::to_string(i).c_str());
        paint(n, 0);
        check("five cards at most", paint(n, 100).lines.size() == 5);
        n.add("5");
        const Paper p = paint(n, 200);
        check("the sixth pushes the oldest out", p.lines.size() == 5 && p.lines[0].text == "1" && p.lines[4].text == "5");
        for (int i = 6; i < 5000; ++i) n.add(std::to_string(i).c_str());
        for (int i = 0; i < 7; ++i) n.add(i % 2 ? "  \t" : "\n");
        const Paper q = paint(n, 300);
        check("many between two ticks: the last five, and blank texts push none of them out", q.lines.size() == 5 && q.lines[0].text == "4995" && q.lines[4].text == "4999");
    }
    {   // movement
        Notices n;
        n.add("old");
        paint(n, 0), paint(n, 1000);
        n.add("new");
        const Paper a = paint(n, 1000), b = paint(n, 1050);
        check("the older card starts from where it stood", near(a.card(0).box.y, 0.860f) && near(a.card(1).box.y, 0.860f));
        check("it covers 1 - e^(-14 t) of the way", near(b.card(0).box.y, 0.860f - 0.047f * (1 - std::exp(-0.7f))), say(b.card(0).box));
        const Paper c = paint(n, 1400);
        check("below 0.0006 it is there", near(c.card(0).box.y, 0.813f, 0.000001f), say(c.card(0).box));
        n.setPlace(3);
        const Paper d = paint(n, 1410);
        check("another place: all stand there at once", near(d.card(1).box.y, 0.060f) && near(d.card(0).box.y, 0.107f) && near(d.card(0).box.x + d.card(0).box.w, 0.985f), say(d.card(0).box));
        n.setPlace(99);
        check("a place above 4 is 4", near(paint(n, 1420).card(1).box.y, 0.860f));
        n.setPlace(-7);
        check("a place below 0 is 0", near(paint(n, 1430).card(1).box.x, 0.015f));
        n.setPlace(1), n.setPlace(0);
        check("there and back between two ticks moves nothing", near(paint(n, 1440).card(0).box.y, 0.813f));
        check("a clock that goes back does no harm", paint(n, 3).cards() == 2);
    }
    {   // while no ticks come
        Notices n;
        n.add("before the load");
        const Paper p = paint(n, 60000);
        check("the time starts with the first tick that sees it", p.cards() == 1 && paint(n, 60300).card(0).to == 0x0D1119F4u);
        Notices m;
        m.add("right before the load");
        paint(m, 0);
        check("ticks that stop right after a card came: it is shown afterwards", paint(m, 30000).cards() == 1 && paint(m, 30040).card(0).to == 0x0D1119F4u && paint(m, 34400).cards() == 0);
    }
    {   // the text filter
        static int asked;
        static Notices* again;
        static char answer[64];
        asked = 0;
        Notices n;
        again = &n;
        const Notices::TextFilter german = [](const char* s) -> const char* {
            ++asked;
            if (std::string(s) == "Two\nlines") again->add("from the filter");  // must not wait for itself
            if (std::string(s) == "unknown") return nullptr;
            if (std::string(s) == "secret") return "";
            snprintf(answer, sizeof answer, "[%s]", s);
            return answer;
        };
        n.add("Car"), n.add("Two\nlines"), n.add("unknown"), n.add("secret");
        const Paper p = paint(n, 0, kW, kH, german);
        check("the filter gets each text whole, before it is tidied", p.lines.size() == 3 && p.lines[0].text == "[Car]" && p.lines[1].text == "[Two lines]", p.lines.size() > 1 ? p.lines[1].text : "");
        check("null as answer: the text stays", p.lines.size() == 3 && p.lines[2].text == "unknown");
        const Paper q = paint(n, 40, kW, kH, german);
        check("a card made by the filter itself comes with the next tick", q.lines.size() == 4 && q.lines[3].text == "[from the filter]");
        paint(n, 80, kW, kH, german), paint(n, 120, kW, kH, german);
        check("each text is asked for once", asked == 5, std::to_string(asked));
        Notices l;
        l.add("Car");
        const Paper longer = paint(l, 0, kW, kH, [](const char*) -> const char* { static const std::string s = many(60) + " " + many(60); return s.c_str(); });
        check("the lines are made from the translated text", longer.lines.size() == 2);
    }
    {   // broken and huge texts
        Notices n;
        std::string huge(3000000, 'x');
        n.add(huge.c_str());
        std::string edge = many(4095) + "\xC3\xA4";
        n.add(edge.c_str());
        n.add("\xFF\xC3");
        const Paper p = paint(n, 0);
        check("a text of 3 MB is a card like any other", p.cards() == 3 && p.lines[0].text == many(78) && letters(p.lines[1].text) == 78);
        check("broken bytes stay for the painter to replace", p.lines.back().text == "\xFF\xC3");
    }
    {   // other shapes of the window
        Notices n;
        n.add(many(78).c_str());
        paint(n, 0, 1024, 768);
        const Paper p = paint(n, 300, 1024, 768);
        check("4:3: a line has fewer letters, so that it stays on its card", p.lines.size() == 2 && letters(p.lines[0].text) == 60, p.lines.empty() ? "" : p.lines[0].text);
        check("the window becomes wide: one line again", paint(n, 340).lines.size() == 1);
        check("a wide window has narrower cards", paint(n, 380, 3440, 1440).card(0).box.w < 0.37f);
    }
    {   // any thread
        Notices n;
        std::vector<std::thread> crowd;
        for (int t = 0; t < 4; ++t)
            crowd.emplace_back([&n, t] {
                for (int i = 0; i < 20000; ++i) n.add(many(1 + i % 200, static_cast<char>('a' + t)).c_str()), n.setPlace(i % 5);
            });
        bool good = true;
        for (uint64_t now = 0; now < 5000; now += 5) {
            const Paper p = paint(n, now);
            good = good && p.cards() <= 5 && p.sound;
            for (const Line& l : p.lines) good = good && l.text.find_first_not_of(l.text[0]) >= std::min(l.text.size(), l.text.find("\xE2\x80\xA6"));
        }
        for (auto& t : crowd) t.join();
        check("four threads send while cards are drawn: never a mixed text", good);
    }
}

// ---------------------------------------------------------------- pointer

enum Shaped { kNone, kArrow, kGames };  // the shape that is drawn

// A desktop with the game's window over the whole of it, ours above, and another program that can come in front.
struct Desk : PointerDesktop {
    Pointer* pointer = nullptr;
    // the game
    int gameCounter = 0;
    int wish = -1;
    int shape = kGames;       // what its window answers when asked
    bool answers = true;      // whether it answers at all
    bool front = true;
    bool haveGame = true;
    PointerArea place{0, 0, 1707, 960};
    GameClip asked;
    // ours
    int ourCounter = 0;
    bool windowShown = false, mouse = false;
    bool wine = false, focusOurs = false;
    bool touch = false;       // Windows shows no pointer after a touch, whatever the counter says
    // Windows
    bool clipOn = false;
    PointerArea clipArea;
    int drawnShape = kGames;
    int onGame = 1;           // the pointer is over the game's area
    int nudges = 0, joins = 0, clippedAway = 0, setClips = 0;

    void gameClips(bool confined, PointerArea a, bool blocked) {
        ++asked.calls, asked.confined = confined, asked.area = a, asked.reached = !blocked;
        if (!blocked) clipOn = confined, clipArea = a;
    }
    bool overOurs() const { return windowShown && mouse && onGame; }
    void ask() {  // Windows asks the window below the pointer for the shape
        if (overOurs()) { if (pointer->freed()) drawnShape = kArrow; }
        else if (onGame && answers) drawnShape = shape;
    }
    bool visible() override { return !touch && gameCounter + ourCounter >= 0; }  // both threads share a queue, because our window is owned
    bool drawn() override { return visible() && drawnShape != kNone; }
    void countShown(bool up) override { ourCounter += up ? 1 : -1; }
    bool clipped(PointerArea& a) override { a = clipArea; return clipOn; }
    void clip(const PointerArea* a) override {
        ++setClips;
        clipOn = a != nullptr;
        if (a) clipArea = *a;
        if (a && !front) ++clippedAway;
    }
    GameClip gameClip() override { return asked; }
    int gameWish() override { return wish; }
    bool gameArea(PointerArea& a) override { a = place; return haveGame; }
    void takeMouse(bool on) override { mouse = on; }
    bool arrowMissing() override { return overOurs() && visible() && drawnShape == kNone; }
    void setArrow() override { drawnShape = kArrow; }
    void nudge() override { ++nudges; ask(); }
    bool drawnOverGame() override { return front && onGame && !overOurs() && drawn(); }
    void clearShape() override { ++joins; drawnShape = kNone; }
    void focusToGame() override { if (wine && focusOurs) focusOurs = false; }
};

struct Scene {
    Desk desk;
    Pointer p{desk};
    uint64_t now = 100000;
    bool list = true;
    Scene() { desk.pointer = &p; }
    uint32_t go(uint64_t ms = 0) {  // one round of the overlay thread, as chapter 8.3 wants the window
        now += ms;
        desk.windowShown = list && desk.front && desk.haveGame;
        const uint32_t wait = p.round(now, desk.windowShown, desk.front);
        desk.ask();
        return wait;
    }
    void settle() { for (int i = 0; i < 40; ++i) go(50); }
};
const PointerArea kCage{0, 0, 1707, 960}, kSmall{100, 100, 200, 200};

void pointerTests() {
    {
        Scene s;
        s.desk.gameClips(true, kCage, false);
        s.desk.gameCounter = -1, s.desk.shape = kNone, s.desk.drawnShape = kNone, s.desk.wish = 0;
        check("nothing asked for: nothing is touched", s.go() == Pointer::kNoHurry && !s.p.freed() && s.desk.clipOn && s.desk.nudges == 0 && s.desk.setClips == 0);
        check("a new wish wakes, the same again does not", s.p.setWish(true) && !s.p.setWish(true));
        check("not freed before the next round", !s.p.freed());
        s.go();
        check("freed: no clip, pointer visible, our window takes the mouse", s.p.freed() && !s.desk.clipOn && s.desk.visible() && s.desk.mouse);
        check("the arrow is there without a movement", s.desk.drawnShape == kArrow && s.desk.nudges == 1);
        check("the counter was raised once", s.desk.ourCounter == 1);
        check("rounds in between change nothing", s.go(50) == Pointer::kNoHurry && s.desk.ourCounter == 1 && s.desk.nudges == 1 && s.desk.setClips == 1);
        s.p.addWheel(120), s.p.addWheel(-360);
        check("the wheel is summed up", s.p.takeWheel() == -240 && s.p.takeWheel() == 0);
        s.p.addWheel(120);
        s.p.setWish(false);
        check("given back: the wait is that of settling", s.go() == 50);
        check("given back: clip, counter and window as before", !s.p.freed() && s.desk.clipOn && s.desk.clipArea == kCage && s.desk.ourCounter == 0 && !s.desk.visible() && !s.desk.mouse);
        check("the wheel is empty after giving back", s.p.takeWheel() == 0);
        s.p.addWheel(120);
        s.p.setWish(true), s.go(100);
        check("wheel messages count only while it is freed", s.p.takeWheel() == 0);
    }
    {   // VODKA: the counter says visible, the shape is empty
        Scene s;
        s.desk.shape = kNone, s.desk.drawnShape = kNone;
        s.p.setWish(true), s.go();
        check("hidden by an empty shape: the arrow comes, the counter stays", s.desk.drawnShape == kArrow && s.desk.ourCounter == 0);
        s.desk.drawnShape = kNone;
        s.go(50);
        check("an empty shape over our window later is replaced by the arrow", s.desk.drawnShape == kArrow);
        s.p.setWish(false), s.go(50);
        check("given back: the game's window sets its own shape", s.desk.drawnShape == kNone);
    }
    {   // the wish first, the window later
        Scene s;
        s.list = false;
        s.p.setWish(true), s.go(), s.go(250);
        check("nothing shown: waiting, not freed", !s.p.freed() && s.desk.nudges == 0 && !s.desk.mouse);
        s.list = true, s.go(10);
        check("the arrow comes with the first picture when the wish came before it", s.p.freed() && s.desk.drawnShape == kArrow);
    }
    {   // focus
        Scene s;
        s.desk.gameClips(true, kCage, false);
        s.p.setWish(true), s.go();
        s.desk.front = false, s.go(50);
        check("another program in front: given back at once", !s.p.freed() && !s.desk.mouse);
        check("the clip does not lock the pointer into the game's place there", !s.desk.clipOn && s.desk.clippedAway == 0);
        s.desk.front = true, s.go(3000);
        check("the wish survives the loss of the focus", s.p.freed() && s.desk.mouse && !s.desk.clipOn);
        s.desk.front = false, s.go(50), s.p.setWish(false), s.go(50);
        s.desk.front = true, s.go(50);
        check("back in front without a wish: the clip is as before", !s.p.freed() && s.desk.clipOn && s.desk.clipArea == kCage);
        s.p.setWish(true), s.go(50), s.desk.front = false, s.go(1), s.desk.front = true, s.go(1);
        check("a flicker of the focus: freed again", s.p.freed() && s.desk.ourCounter == 0);
    }
    {   // back in front, and the game asked itself meanwhile
        Scene s;
        s.desk.gameClips(true, kCage, false);
        s.p.setWish(true), s.go();
        s.desk.front = false, s.p.setWish(false), s.go(50);
        s.desk.front = true, s.desk.gameClips(true, kSmall, false), s.go(50);
        check("a clip the game set itself is not overwritten by the noted one", s.desk.clipOn && s.desk.clipArea == kSmall);
    }
    {   // gaps
        Scene s;
        s.p.setWish(true), s.go();
        s.list = false;
        check("an empty list: the pointer stays, a wait until the gap ends", s.go(10) == 500 && s.p.freed() && s.go(300) == 200 && s.p.freed());
        s.list = true;
        const int before = s.desk.nudges;
        s.go(199);
        check("shown again in time: still freed, and Windows is asked again", s.p.freed() && s.desk.nudges == before + 1 && s.desk.drawnShape == kArrow);
        s.list = false;
        s.go(10), s.go(499);
        check("499 ms are a gap", s.p.freed());
        s.go(1);
        check("500 ms are the end, though the wish is still there", !s.p.freed() && !s.desk.mouse);
        s.settle();
        check("a plugin that died with its wish: the game keeps its pointer", !s.p.freed() && s.desk.drawnShape == kGames);
        s.list = true, s.go(10);
        check("something is shown again: freed again", s.p.freed());
    }
    {   // the game asks for a clip while the menu is open
        Scene s;
        s.p.setWish(true), s.go();
        s.desk.gameClips(true, kSmall, true), s.go(50);
        check("a clip that the block kept away does not disturb the menu", !s.desk.clipOn);
        s.p.setWish(false), s.go(50);
        check("the game gets it afterwards", s.desk.clipOn && s.desk.clipArea == kSmall);
        s.p.setWish(true), s.go(50);
        s.desk.gameClips(false, {}, true), s.p.setWish(false), s.go(50);
        check("no clip, asked for meanwhile, counts too", !s.desk.clipOn);
        s.p.setWish(true), s.go(50);
        s.desk.gameClips(true, kSmall, false);
        s.go(50);
        check("one that no block kept away is lifted again", !s.desk.clipOn);
        s.p.setWish(false), s.go(50);
        check("and comes back at the end", s.desk.clipOn && s.desk.clipArea == kSmall);
        s.desk.gameClips(true, kCage, true), s.go(50);
        check("a block that lasts a little longer than the pointer: the clip is made good", s.desk.clipArea == kCage);
        const int calls = s.desk.setClips;
        s.settle();
        check("only once", s.desk.setClips == calls);
    }
    {   // the block comes later than the menu, or runs out for a moment
        Scene s;
        s.desk.gameClips(true, kCage, false);
        s.p.setWish(true), s.go();
        s.desk.gameClips(true, kSmall, false), s.desk.gameClips(true, kSmall, true);
        s.go(50);
        check("a clip that got through is lifted, though the next one was blocked", s.p.freed() && !s.desk.clipOn);
        s.desk.gameClips(true, kSmall, false), s.desk.gameClips(false, {}, true), s.go(50);
        check("the same when the blocked one asked for none", !s.desk.clipOn);
        s.desk.clipOn = true, s.go(50);  // the detour counts a call after Windows has done it
        check("a clip that is not counted yet is lifted", !s.desk.clipOn);
        s.desk.gameClips(true, kSmall, true), s.desk.asked.reached = true;
        s.p.setWish(false), s.go(50);
        check("and comes back when it was counted afterwards", s.desk.clipOn && s.desk.clipArea == kSmall);
        s.p.setWish(true), s.go(50), s.list = false, s.go(50);
        s.desk.gameClips(true, kCage, false), s.go(50);
        check("a clip in a gap of the list is lifted as well", s.p.freed() && !s.desk.clipOn);
    }
    {   // the game's window moves while its clip is noted
        Scene s;
        s.desk.gameClips(true, kCage, false);
        s.p.setWish(true), s.go();
        s.desk.place = {50, 60, 1757, 1020};
        s.p.setWish(false), s.go(50);
        check("the window moved: a clip that was its area moves along", s.desk.clipOn && s.desk.clipArea == s.desk.place);
        s.desk.gameClips(true, kSmall, false);
        s.p.setWish(true), s.go(50), s.desk.place = kCage, s.p.setWish(false), s.go(50);
        check("the window moved: any other old clip is dropped", !s.desk.clipOn);
    }
    for (const bool looked : {false, true}) {  // the same with a clip that a block kept away, without and with a round before the move
        const std::string when = looked ? "asked, seen, moved: " : "asked and moved between two rounds: ";
        const PointerArea away{2000, 0, 3707, 960}, inside{2100, 100, 2200, 200};
        auto closed = [&](PointerArea asked, bool moveFirst) {
            Scene s;
            s.p.setWish(true), s.go();
            if (moveFirst) s.desk.place = away;
            if (moveFirst && looked) s.go(50);
            s.desk.gameClips(true, asked, true);
            if (!moveFirst && looked) s.go(50);
            s.desk.place = away, s.p.setWish(false), s.go(50);
            return s.desk;
        };
        const Desk area = closed(kCage, false), other = closed(kSmall, false), later = closed(inside, true), whole = closed(away, true);
        check(when + "a blocked clip for the client area moves along", area.clipOn && area.clipArea == away);
        check(when + "another blocked clip is dropped", !other.clipOn);
        check(when + "asked for after the move: it stays as asked", later.clipOn && later.clipArea == inside && whole.clipOn && whole.clipArea == away);
    }
    {
        Scene s;  // without any wish: the block outlasts the pointer, another program is in front, the window moves
        s.go();
        s.desk.front = false, s.desk.gameClips(true, kCage, true), s.go(50);
        s.desk.place = {2000, 0, 3707, 960}, s.go(50);
        s.desk.front = true, s.go(50);
        check("a blocked clip made good later moves along, too", s.desk.clipOn && s.desk.clipArea == s.desk.place);
    }
    {   // the window goes
        Scene s;
        s.desk.gameCounter = -3, s.desk.wish = 0, s.desk.shape = s.desk.drawnShape = kNone;
        s.desk.gameClips(true, kCage, false);
        s.p.setWish(true), s.go();
        check("a counter far down is raised as often as needed", s.desk.ourCounter == 3 && s.desk.visible());
        s.p.release(s.now);
        check("release: counter and mouse back at once", !s.p.freed() && !s.desk.mouse && s.desk.ourCounter == 0);
        s.list = false, s.go();
        check("the clip with the next round", !s.p.freed() && s.desk.clipOn && s.desk.clipArea == kCage);
        s.list = true, s.go(10);
        check("the wish stays, the next round frees it again", s.p.freed() && s.desk.ourCounter == 3 && !s.desk.clipOn);
        s.p.release(s.now), s.p.release(s.now);
        check("release twice does it once", s.desk.ourCounter == 0);
        s.go(10);
        s.desk.haveGame = false, s.p.release(s.now), s.go(10);
        check("the game's window is gone: no old clip is left", !s.p.freed() && !s.desk.clipOn);
    }
    {
        Scene s;
        s.desk.gameClips(true, kCage, false);
        s.p.setWish(true), s.go();
        s.desk.front = false, s.p.release(s.now + 20);  // no round has seen the other program yet
        check("release after the focus went away: no clip", !s.desk.clipOn);
        s.settle();
        check("nor in later rounds", !s.desk.clipOn && s.desk.clippedAway == 0);
        s.p.setWish(false), s.desk.front = true, s.go(50);
        check("but when the game is in front again", s.desk.clipOn && s.desk.clipArea == kCage);
    }
    {
        Scene s;
        s.desk.touch = true;
        s.p.setWish(true), s.go(), s.go(50), s.go(50);
        check("a pointer that cannot be shown: 64 tries, no more", s.desk.ourCounter == 64);
        s.desk.touch = false, s.p.setWish(false), s.go(50);
        check("and all 64 are taken back", s.desk.ourCounter == 0);
    }
    {   // the game hides it while the menu is open
        Scene s;
        s.p.setWish(true), s.go();
        s.desk.gameCounter = -1, s.desk.wish = 0, s.go(50);
        check("hidden by the game while the menu is open: visible again", s.desk.visible() && s.desk.ourCounter == 1);
        s.p.setWish(false), s.go(50);
        check("afterwards hidden, as the game wants it", !s.desk.visible() && s.desk.ourCounter == 0);
    }
    {   // settling
        Scene s;
        s.desk.shape = s.desk.drawnShape = kNone, s.desk.wish = 0;
        s.p.setWish(true), s.go();
        s.desk.answers = false;  // the game's window does not say anything, our arrow stays on its picture
        s.p.setWish(false), s.go(50);
        check("a leftover arrow is there at first", s.desk.drawnShape == kArrow && s.desk.joins == 0);
        s.go(20);
        check("not looked at before 50 ms", s.desk.joins == 0);
        check("after 50 ms its shape is taken away", s.go(30) == 50 && s.desk.drawnShape == kNone && s.desk.joins == 1);
        s.go(50);
        check("nothing drawn: the queues are not joined", s.desk.joins == 1);
        s.desk.drawnShape = kArrow, s.go(50);
        check("it comes again: taken away again", s.desk.joins == 2);
        for (int i = 0; i < 30; ++i) s.go(50);
        s.desk.drawnShape = kArrow;
        check("after 1.5 s the game is left alone", s.go(50) == Pointer::kNoHurry && s.desk.joins == 2 && s.desk.drawnShape == kArrow);
    }
    for (int wish : {1, -1}) {
        Scene s;
        s.desk.wish = wish;
        s.p.setWish(true), s.go(), s.desk.answers = false, s.p.setWish(false), s.settle();
        check(wish > 0 ? "a game that wants a pointer keeps it" : "never said, but a pointer was there before: it stays", s.desk.joins == 0);
    }
    {
        Scene s;
        s.desk.shape = s.desk.drawnShape = kNone;
        s.p.setWish(true), s.go(), s.desk.answers = false, s.p.setWish(false), s.go(50);
        s.p.setWish(true), s.go(10), s.p.setWish(false), s.go(10);  // open and closed again while our arrow is still there
        s.settle();
        check("never said and none before: taken away, also after opening twice in a row", s.desk.drawnShape == kNone && s.desk.joins > 0);
    }
    for (const bool before : {false, true}) {  // a wish that stays on while another program is in front, whose pointer is the other way round
        Scene s;
        s.desk.shape = s.desk.drawnShape = before ? kGames : kNone;
        s.p.setWish(true), s.go();
        s.desk.front = false;
        for (int i = 0; i < 100; ++i) s.go(50), s.desk.drawnShape = before ? kNone : kArrow;
        s.desk.front = true, s.go(50);
        check("back in front after 5 s: freed again", s.p.freed());
        s.desk.answers = false, s.p.setWish(false), s.settle();
        check(before ? "there before the menu came: it stays" : "none before the menu came: the arrow goes, whatever the other program showed",
              s.desk.drawnShape == (before ? kArrow : kNone) && (s.desk.joins > 0) != before);
    }
    {
        Scene s;
        s.desk.shape = s.desk.drawnShape = kNone;
        s.p.setWish(true), s.go(), s.p.setWish(false), s.go(50), s.settle();
        s.desk.shape = s.desk.drawnShape = kGames, s.go(50);  // a map screen of the game
        s.p.setWish(true), s.go(50), s.desk.answers = false, s.p.setWish(false), s.settle();
        check("the game has its own pointer by the next time: what counts is noted anew", s.desk.joins == 0);
    }
    {
        Scene s;
        s.desk.shape = s.desk.drawnShape = kNone, s.desk.wish = 0;
        s.p.setWish(true), s.go(), s.desk.answers = false, s.p.setWish(false), s.go(50);
        s.desk.front = false, s.go(50), s.go(50);
        check("another program in front: its pointer is not touched", s.desk.joins == 0 && s.desk.drawnShape == kArrow);
    }
    {   // Wine
        Scene s;
        s.desk.wine = s.desk.focusOurs = true;
        s.p.setWish(true), s.go(), s.p.setWish(false), s.go(50);
        check("the focus goes back to the game's window", !s.desk.focusOurs);
    }
    {   // a clock that goes back
        Scene s;
        s.p.setWish(true), s.go(), s.list = false, s.go(10);
        s.now = 5;
        check("a clock that goes back: still freed, no endless wait", s.go() <= 500 && s.p.freed());
    }
}

// Any order of anything, also several things between two rounds. While it runs: freed means usable, not freed means nothing of ours is
// left. At the end the game has what it wants. With `moving` the game's window moves as well, and no clip may be left at an old place.
void randomOrders(bool moving) {
    std::mt19937 dice(20261223);
    auto one = [&](int in) { return dice() % static_cast<unsigned>(in) == 0; };
    int bad = 0, freedRuns = 0, clips = 0;
    std::string what;
    auto must = [&](bool ok, const char* name) { if (!ok && ++bad == 1) what = name; };
    for (int run = 0; run < 10000; ++run) {
        Scene s;
        Desk& d = s.desk;
        d.gameCounter = one(3) ? -1 - static_cast<int>(dice() % 3) : 0;
        d.shape = d.drawnShape = one(2) ? kNone : kGames;
        if (one(2)) d.wish = d.gameCounter >= 0 && d.shape != kNone;
        const PointerArea places[] = {kCage, {2000, 0, 3707, 960}, {-1800, 50, -93, 1010}};
        auto clips3 = [&] {
            const PointerArea &p = d.place;
            const PointerArea cages[] = {p, {p.left + 100, p.top + 100, p.left + 200, p.top + 200}, {p.left + 5, p.top + 5, p.left + 900, p.top + 900}};
            return cages[dice() % 3];
        };
        if (one(2)) d.gameClips(true, clips3(), false);
        s.go();
        bool wants = false, was = false, moved = false;
        for (int step = 0; step < 30; ++step) {
            for (int events = 1 + static_cast<int>(dice() % 3); events > 0; --events) switch (dice() % 9) {
                case 0: case 1: case 2: wants = !one(3), s.p.setWish(wants); break;
                case 3: d.front = !one(2); break;
                case 4: s.list = !one(2); break;
                case 5: s.p.release(s.now); break;  // window lost, or sharp drawing switched
                case 6: d.gameClips(one(2), clips3(), one(2) || !d.front); break;
                case 7: s.p.addWheel(120); d.wine = d.focusOurs = one(3); break;
                case 8:
                    if (one(2)) d.answers = !d.answers;
                    if (moving) {
                        d.place = places[dice() % 3], moved = true;
                        if (!s.p.freed()) d.gameClips(false, {}, false);  // Windows ends the game's own clip when its window moves
                    }
                    break;
            }
            s.go(one(4) ? 600 : dice() % 120);
            was = was || s.p.freed();
            if (s.p.freed()) {
                must(wants && d.front, "freed only with a wish and in front");
                must(!d.clipOn && d.visible() && d.mouse, "freed: no clip, visible, our window has the mouse");
                must(!d.windowShown || d.drawnShape == kArrow, "freed and shown: the arrow");
            } else {
                must(d.ourCounter == 0 && !d.mouse, "not freed: counter and window as before");
                must(s.p.takeWheel() == 0, "not freed: no wheel");
                must(!(wants && d.windowShown && d.front), "a wish, a shown window and the game in front: freed");
            }
        }
        freedRuns += was;
        s.p.setWish(false), d.front = true, d.answers = true;
        s.settle();
        clips += d.clipOn;
        must(!s.p.freed() && d.ourCounter == 0 && !d.mouse, "at the end: counter and window as before");
        if (!moved) must(d.clipOn == d.asked.confined && (!d.clipOn || d.clipArea == d.asked.area), "at the end: the clip the game asked for last");
        must(!d.clipOn || (d.asked.confined && d.clipArea.left >= d.place.left && d.clipArea.right <= d.place.right), "at the end: no clip outside of the game's window");
        must(d.drawnShape == d.shape, "at the end: the shape of the game");
        must(d.clippedAway == 0, "never a clip while another program is in front");
    }
    const std::string kind = moving ? "10,000 random orders with a window that moves: " : "10,000 random orders: ";
    check(kind + "usable while freed, as before otherwise", bad == 0, what + ", " + std::to_string(bad));
    check(kind + "more than 8,000 freed the pointer at least once", freedRuns > 8000, std::to_string(freedRuns));
    check(kind + "more than 2,000 end with a clip", clips > 2000, std::to_string(clips));
}

void pointerThreads() {
    Scene s;
    std::atomic<bool> stop{false};
    std::thread wisher([&] { for (int i = 0; i < 200000; ++i) s.p.setWish(i % 3 != 0); stop = true; });
    std::thread asker([&] { while (!stop) s.p.addWheel(120), s.p.takeWheel(); });
    while (!stop) s.go(1);
    wisher.join(), asker.join();
    s.p.setWish(false), s.go(1);
    check("wishes and wheel from other threads: in the end all is given back", !s.p.freed() && s.desk.ourCounter == 0 && !s.desk.mouse);
}

}  // namespace

int main() {
    lineTests();
    cardTests();
    pointerTests();
    randomOrders(false);
    randomOrders(true);
    pointerThreads();
    return vtest::finish("cardstest");
}
