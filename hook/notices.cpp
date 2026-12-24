#include "notices.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

namespace vinco {
namespace {

// Shares of the window's height, across those marked "wide" shares of its width.
constexpr float kText = 0.0185f, kLine = 0.0235f, kLetter = 0.545f;
constexpr float kPadLeft = 0.0125f, kPadRight = 0.0110f, kNarrowest = 0.120f, kWidest = 0.480f;  // wide
constexpr float kOneLine = 0.040f, kTwoLines = 0.0635f, kGap = 0.007f, kTextDown = 0.0075f;
constexpr float kLowest = 0.900f, kHighest = 0.060f;
constexpr float kSide = 0.015f, kFromSide = 0.018f, kFromAbove = 0.014f;
constexpr float kNear = 0.0006f, kPace = 14.f;
constexpr uint64_t kStay = 4500, kStayTwo = 6000, kComeIn = 220, kFade = 400, kStall = 1000;

bool isBottom(int place) { return place == 0 || place == 4; }

// Bytes of the letter at `at`. A broken byte counts as a letter of its own, so a cut never makes things worse.
size_t letterBytes(const std::string& s, size_t at) {
    const auto b = static_cast<unsigned char>(s[at]);
    const size_t n = b >= 0xF0 && b < 0xF8 ? 4 : b >= 0xE0 && b < 0xF0 ? 3 : b >= 0xC2 && b < 0xE0 ? 2 : 1;
    if (at + n > s.size()) return 1;
    for (size_t i = 1; i < n; ++i)
        if ((static_cast<unsigned char>(s[at + i]) & 0xC0) != 0x80) return 1;
    return n;
}
int letters(const std::string& s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); i += letterBytes(s, i)) ++n;
    return n;
}
void trim(std::string& s) {
    s.erase(0, std::min(s.find_first_not_of(' '), s.size()));
    s.erase(s.find_last_not_of(' ') + 1);
}
// Line ends and other control signs would break the card's lines: each row of them becomes one blank.
std::string tidy(const char* text) {
    std::string out;
    bool blank = false;
    for (; *text; ++text) {
        const auto b = static_cast<unsigned char>(*text);
        if (b < 0x20 || b == 0x7F) { blank = true; continue; }
        if (blank) out += ' ', blank = false;
        out += *text;
    }
    trim(out);
    return out;
}

uint32_t faded(uint32_t rgba, float opacity) {
    return (rgba & 0xFFFFFF00u) | static_cast<uint32_t>(std::lround(static_cast<float>(rgba & 0xFF) * opacity));
}
// A rectangle with round corners of eight points each, blended from above to below. `tall` is height through width of the window.
void roundBox(Notices::Canvas& canvas, float x, float y, float w, float h, float radius, float tall, uint32_t from, uint32_t to) {
    const float ry = std::min(radius, h / 2), rx = std::min(ry * tall, w / 2);
    const float cx[4] = {x + w - rx, x + rx, x + rx, x + w - rx}, cy[4] = {y + ry, y + ry, y + h - ry, y + h - ry};
    float p[64];
    int n = 0;
    for (int corner = 0; corner < 4; ++corner)
        for (int i = 0; i < 8; ++i) {
            const float a = (static_cast<float>(corner) + static_cast<float>(i) / 7.f) * 1.57079633f;
            p[n++] = cx[corner] + std::cos(a) * rx;
            p[n++] = cy[corner] - std::sin(a) * ry;
        }
    canvas.shape(p, n / 2, from, to, x, y, x, y + h);
}

}  // namespace

void Notices::add(const char* utf8) {
    if (!utf8 || !*utf8) return;
    size_t size = strnlen(utf8, kMostBytes + 1);
    if (size > kMostBytes) {  // not in the middle of a letter
        size = kMostBytes;
        while (size > kMostBytes - 3 && (static_cast<unsigned char>(utf8[size]) & 0xC0) == 0x80) --size;
    }
    try {
        std::string text(utf8, size);
        if (tidy(text.c_str()).empty()) return;  // no card, so it must not take the place of one
        std::lock_guard<std::mutex> hold(lock_);
        if (waiting_.size() >= kMost) waiting_.erase(waiting_.begin());  // while no ticks come, only what can be shown is kept
        waiting_.push_back(std::move(text));
    } catch (const std::bad_alloc&) {  // a message is not worth the game
    }
}

void Notices::setPlace(int place) { place_.store(std::clamp(place, 0, 4), std::memory_order_relaxed); }

void Notices::breakText(const std::string& text, int most, std::string& first, std::string& second) {
    std::string whole = text;
    trim(whole);
    second.clear();
    most = std::max(most, 2);
    std::vector<size_t> at;  // where each letter begins
    for (size_t i = 0; i < whole.size(); i += letterBytes(whole, i)) at.push_back(i);
    const int count = static_cast<int>(at.size());
    if (count <= most) {
        first = std::move(whole);
        return;
    }
    const int middle = count / 2;
    int cut = -1;
    for (int i = middle; i < most && cut < 0; ++i)
        if (whole[at[i]] == ' ') cut = i;
    for (int i = std::min(middle, most) - 1; i > 0 && cut < 0; --i)
        if (whole[at[i]] == ' ') cut = i;
    if (cut < 0) cut = most;
    first = whole.substr(0, at[cut]);
    second = whole.substr(at[cut]);
    trim(first), trim(second);
    if (letters(second) <= most) return;
    size_t end = 0;
    for (int i = 0; i < most - 1; ++i) end += letterBytes(second, end);
    second.resize(end);
    trim(second);
    second += "\xE2\x80\xA6";  // …
}

void Notices::takeIn(uint64_t now, int most, TextFilter filter) {
    std::vector<std::string> fresh;
    {
        std::lock_guard<std::mutex> hold(lock_);
        fresh.swap(waiting_);
    }
    for (const std::string& raw : fresh) {  // the filter is foreign code, so no lock is held here
        const char* other = filter ? filter(raw.c_str()) : nullptr;
        Card card;
        card.text = tidy(other ? other : raw.c_str());
        if (card.text.empty()) continue;
        breakText(card.text, most, card.first, card.second);
        card.broken = most;
        card.born = now;
        card.life = card.second.empty() ? kStay : kStayTwo;
        cards_.push_back(std::move(card));
    }
}

void Notices::draw(uint64_t now, int width, int height, TextFilter filter, Canvas& canvas) try {
    now = std::max(now, last_);
    const float tall = width > 0 && height > 0 ? static_cast<float>(height) / static_cast<float>(width) : 9.f / 16.f;
    const float letterWide = kLetter * kText * tall;
    const int most = static_cast<int>(std::clamp((kWidest - kPadLeft - kPadRight) / letterWide, 10.f, static_cast<float>(kLineLetters)));
    for (Card& c : cards_) {
        if (!c.seen && now - c.born > kStall) c.born = now - kComeIn;  // the ticks stopped right after it came
        c.seen = true;
    }
    takeIn(now, most, filter);
    cards_.erase(std::remove_if(cards_.begin(), cards_.end(), [&](const Card& c) { return now - c.born >= c.life; }), cards_.end());
    if (cards_.size() > kMost) cards_.erase(cards_.begin(), cards_.end() - kMost);

    const int place = place_.load(std::memory_order_relaxed);
    if (place != shownPlace_) {  // at the new place at once, not across the screen
        shownPlace_ = place;
        for (Card& c : cards_) c.placed = false;
    }
    const float glide = 1.f - std::exp(-kPace * static_cast<float>(now - last_) / 1000.f);
    last_ = now;

    float edge = isBottom(place) ? kLowest : kHighest;
    for (size_t i = cards_.size(); i-- > 0;) {  // the newest nearest to the edge
        Card& c = cards_[i];
        if (c.broken != most) breakText(c.text, most, c.first, c.second), c.broken = most;
        const float h = c.second.empty() ? kOneLine : kTwoLines;
        const float goal = isBottom(place) ? edge - h : edge;
        edge = isBottom(place) ? goal - kGap : goal + h + kGap;
        if (c.placed) c.y += (goal - c.y) * glide;
        if (!c.placed || std::fabs(goal - c.y) < kNear) c.y = goal;
        c.placed = true;
    }
    for (const Card& c : cards_) {
        const uint64_t age = now - c.born, left = c.life - age;
        const float missing = age >= kComeIn ? 0.f : 1.f - static_cast<float>(age) / static_cast<float>(kComeIn);
        const float in = 1.f - missing * missing * missing;  // fast first, then slower
        const float opacity = left >= kFade ? in : in * static_cast<float>(left) / static_cast<float>(kFade);
        const float w = std::clamp(static_cast<float>(std::max(letters(c.first), letters(c.second))) * letterWide + kPadLeft + kPadRight, kNarrowest, kWidest);
        const float h = c.second.empty() ? kOneLine : kTwoLines;
        const float x = place == 2 ? 0.5f - w / 2 : place < 2 ? kSide - (1.f - in) * kFromSide : 1.f - kSide - w + (1.f - in) * kFromSide;
        const float y = place == 2 ? c.y - (1.f - in) * kFromAbove : c.y;
        roundBox(canvas, x - 0.0008f, y + 0.0016f, w + 0.0016f, h + 0.0020f, 0.0100f, tall, faded(0x00000030, opacity), faded(0x00000060, opacity));
        roundBox(canvas, x, y, w, h, 0.0090f, tall, faded(0x232938F0, opacity), faded(0x0D1119F4, opacity));
        roundBox(canvas, x + 0.0042f, y + 0.0095f, 0.0022f, h - 0.0190f, 0.0020f, tall, faded(0xFF3E9AFF, opacity), faded(0xFF9A4DFF, opacity));
        const uint32_t ink = faded(0xF2F2F7FF, opacity);
        canvas.text(c.first.c_str(), x + kPadLeft, y + kTextDown, kText, ink);
        if (!c.second.empty()) canvas.text(c.second.c_str(), x + kPadLeft, y + kTextDown + kLine, kText, ink);
    }
} catch (const std::bad_alloc&) {
}

}  // namespace vinco
