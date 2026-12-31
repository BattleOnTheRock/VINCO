// The window "What's new" of the launch screen, over the home page: what the version brought and, on its second tab, what is planned. One list,
// news.h. It comes by itself once for somebody from an older version ("seen" in VINCO_Launch.ini), later with the button on the home page.
// A row folds out below itself, one at a time. The x at the top right and Esc (B on a pad) close it, and nothing else does.
//
// What is pressed for the window stays with it. While it is open the page behind it gets no key, no click, no wheel and no pointer. After it
// opened and after it closed, whatever is pressed counts for neither until there was a round with nothing held down and nothing going down
// (NewsWindow::waits): the Esc that closes it cannot close the start screen as well, nor the click or the Enter that opened it choose a row.
// The game gets nothing either way: the launch screen holds its input as long as it is there, and lets go only when the keys are up.
// Included by launch_ui.h behind launch_trouble.h. Plain C++17, no Windows: tests/launchtest.cpp.
#pragma once
#include "news.h"

namespace vhlaunchui {

// Is version A newer than B? Numbers with dots between them; what is missing or no number counts as 0.
inline bool newerThan(const std::string& a, const std::string& b) {
    const auto part = [](const std::string& s, size_t& at) {
        int n = 0;
        for (; at < s.size() && s[at] != '.'; ++at)
            if (s[at] >= '0' && s[at] <= '9' && n < 100000) n = n * 10 + (s[at] - '0');
        if (at < s.size()) ++at;
        return n;
    };
    for (size_t x = 0, y = 0; x < a.size() || y < b.size();) {
        const int is = part(a, x), was = part(b, y);
        if (is != was) return is > was;
    }
    return false;
}
inline bool newsSince(const std::string& seen) {
    for (const NewsItem& n : kNews)
        if (newerThan(n.since, seen)) return true;
    return false;
}

inline void openNews(State& s, bool byItself) {
    s.win = {};
    s.win.open = s.win.waits = true, s.win.byItself = byItself, s.win.since = s.t;
}
inline Action closeNews(State& s) {
    s.win.open = false, s.win.waits = true, s.win.since = s.t;
    if (!s.news) return NONE;
    s.news = false;
    return NEWS_READ;
}

// Who gets what of this round's input. Asked once a round, before anything is drawn.
struct Shares { Input page, window; };
inline Shares shareInput(State& s, const Input& in) {
    Input looks;  // where the pointer is, and nothing that was pressed
    looks.mouse = in.mouse, looks.arrow = in.arrow, looks.mx = in.mx, looks.my = in.my;
    const bool open = s.win.open && s.page == HOME;
    bool still = s.win.waits;
    if (still) {
        const bool went = in.click || in.enter || in.esc || in.space;
        // Two seconds are enough for a key that hangs or a pad that always reports a button: the page must not be lost to it. What goes down anew still waits.
        if (went) s.win.since = s.t;
        else if (!in.busy || s.t - s.win.since > 2.f) s.win.waits = false;
    }
    if (open && s.win.byItself && s.motion && s.t - s.win.since < kCheatsQuiet) still = true;  // it came unasked: a key meant for the page before
    if (!open) return {still ? looks : in, looks};
    Input none;
    none.arrow = in.arrow;
    return {none, still ? looks : in};
}

namespace newswin {
inline constexpr float kX = 0.200f, kY = 0.100f, kW = 0.600f, kH = 0.782f;  // the window
inline constexpr float kListY = 0.232f, kListH = kY + kH - 0.020f - kListY;
inline constexpr float kRowX = kX + 0.016f, kRowW = kW - 0.032f - 0.014f, kRow = 0.066f, kRowGap = 0.006f;
inline constexpr float kText0 = kRowX + 0.046f, kTextW = kRowX + kRowW - 0.036f - kText0;  // the sentence, up to the arrow
inline constexpr float kX0 = kX + kW - 0.036f, kX1 = kY + 0.018f, kXw = 0.024f, kXh = 0.043f;  // the x
}  // namespace newswin

inline const NewsItem* newsList(int tab, int& count) {
    count = static_cast<int>(tab ? std::size(kPlans) : std::size(kNews));
    return tab ? kPlans : kNews;
}
inline float newsRowHeight(const State& s, const NewsItem& n, bool open) {
    float h = newswin::kRow;
    if (!open) return h;
    for (const char* m : n.more)
        if (m) h += static_cast<float>(wrap(T(s, m), newswin::kTextW, look::kSmall).size()) * look::kSmall * 1.42f + 0.006f;
    return h + 0.010f;
}
// How many rows from AT on fit whole, one at least.
inline int newsFit(const State& s, int at) {
    int count = 0, n = 0;
    const NewsItem* const list = newsList(s.win.tab, count);
    for (float y = 0; at + n < count; ++n) {
        y += newsRowHeight(s, list[at + n], s.win.unfolded == at + n);
        if (y > newswin::kListH + 0.0005f) break;
        y += newswin::kRowGap;
    }
    return std::max(1, n);
}
inline int newsLastTop(const State& s) {  // no further down than until the last row stands at the end
    int count = 0;
    newsList(s.win.tab, count);
    int top = 0;
    while (top < count - 1 && top + newsFit(s, top) < count) ++top;
    return top;
}

// WHOLE: the real canvas, for the shade over all of the screen; C is the fitted one.
inline Action newsWindow(const Canvas& c, const Canvas& whole, State& s, const Input& in) {
    using namespace newswin;
    NewsWindow& w = s.win;
    int count = 0;
    const NewsItem* list = newsList(w.tab, count);
    const auto turn = [&](int tab) {
        if (tab == w.tab) return;
        w.tab = tab, w.sel = w.top = 0, w.unfolded = -1;
        list = newsList(w.tab, count);
    };
    const auto show = [&] {  // the chosen row, whole
        w.top = std::min(w.top, w.sel);
        while (w.top < w.sel && w.top + newsFit(s, w.top) <= w.sel) ++w.top;
    };
    const auto fold = [&](int i) {  // one press, one row: held down it does nothing more
        w.sel = i, w.unfolded = w.unfolded == i ? -1 : i, show();
        w.waits = true, w.byItself = false, w.since = s.t;
    };
    if (in.left) turn(0);
    if (in.right) turn(1);
    if (in.next || in.key == 0x09) turn(1 - w.tab);  // Tab, or a shoulder of the pad
    if (in.up && w.sel > 0) --w.sel, show();
    if (in.down && w.sel < count - 1) ++w.sel, show();
    if (in.enter || in.space) fold(w.sel);
    if (in.wheel != 0.f) w.top -= in.wheel > 0.f ? 1 : -1;
    w.top = std::clamp(w.top, 0, newsLastTop(s));

    whole.rect(0.f, 0.f, 1.f, 1.f, 0x000000A8);
    surface(c, kX, kY, kW, kH, look::kRoundCard, kBg);
    label(c, (std::string(T(s, "What's new")) + "  \xC2\xB7  VINC\xC3\x98 " + s.version).c_str(), kRowX, kY + 0.040f, look::kTitle, kText, 0, kW - 0.10f);
    // the x
    const bool onX = inside(in, kX0, kX1, kXw, kXh);
    if (onX) rounded(c, kX0, kX1, kXw, kXh, look::kRoundRow, in.held ? kSurface : kLift);
    const float cx = kX0 + kXw / 2, cy = kX1 + kXh / 2, arm = 0.0095f;
    line(c, cx - arm * kAspect, cy - arm, cx + arm * kAspect, cy + arm, 0.0028f, onX ? kText : kText2);
    line(c, cx - arm * kAspect, cy + arm, cx + arm * kAspect, cy - arm, 0.0028f, onX ? kText : kText2);
    // the tabs
    const char* const tabs[2] = {T(s, "What's new"), T(s, "Roadmap")};
    const float ty = kY + 0.076f, th = 0.040f, size = look::kSmall;
    const float tw = std::max({0.090f, textWidth(tabs[0], size) + 0.030f, textWidth(tabs[1], size) + 0.030f});
    well(c, kRowX, ty, 2 * tw, th, th / 2);
    int wish = -1;
    for (int i = 0; i < 2; ++i) {
        const float x = kRowX + static_cast<float>(i) * tw;
        const bool hot = inside(in, x, ty, tw, th), on = w.tab == i;
        if (on) surface(c, x, ty, tw, th, th / 2, kLift, 0.f);
        else if (hot) rounded(c, x, ty, tw, th, th / 2, seen(kText, 0x14));
        label(c, tabs[i], x + tw / 2, ty + th / 2, size, on ? kMint : hot ? kText : kText2, 1, tw - 0.012f);
        if (hot && in.click) wish = i;
    }
    const float left = kRowX + 2 * tw + 0.018f;
    label(c, T(s, w.tab ? "Planned, not promised. There are no dates." : "Choose a line to read more."), left, ty + th / 2, look::kSmall, kText2, 0, kRowX + kRowW - left);
    // the rows
    float y = kListY, ringY = 0.f, ringH = 0.f;
    const int rows = newsFit(s, w.top);
    for (int i = w.top; i < std::min(count, w.top + rows); ++i) {
        const NewsItem& n = list[i];
        const bool open = w.unfolded == i;
        const float h = newsRowHeight(s, n, open);
        const bool hot = inside(in, kRowX, y, kRowW, h);
        surface(c, kRowX, y, kRowW, h, look::kRoundTile, hot && in.held ? kSurface : hot || open ? kRaised : kSurface, 0.f);
        icon(c, n.icon, kRowX + 0.023f, y + kRow / 2, 0.026f, kMint, 0.0019f);
        const char* const title = T(s, n.title);
        const char* const mark = n.testing ? T(s, "in testing") : nullptr;
        const float mw = mark ? textWidth(mark, 0.0155f) + 0.026f : 0.f;
        label(c, title, kText0, y + 0.021f, look::kBody, kText, 0, kTextW - mw - 0.012f);
        if (mark) chip(c, std::min(kText0 + textWidth(title, look::kBody) + 0.012f, kText0 + kTextW - mw) + mw / 2, y + 0.021f, mark, kAmber);
        label(c, T(s, n.line), kText0, y + 0.046f, look::kSmall, kText2, 0, kTextW);
        const float ax = kRowX + kRowW - 0.018f, ay = y + kRow / 2, d = open ? -0.0045f : 0.0045f;
        line(c, ax - 0.0048f, ay - d, ax, ay + d, 0.0024f, hot ? kText : kText2);
        line(c, ax, ay + d, ax + 0.0048f, ay - d, 0.0024f, hot ? kText : kText2);
        if (open) {
            float my = y + kRow;
            for (const char* m : n.more)
                if (m) my = para(c, T(s, m), kText0, my, kTextW, look::kSmall, kText) + 0.006f;
        }
        if (hot && in.click) wish = 2 + i;
        if (w.sel == i) ringY = y, ringH = h;
        y += h + kRowGap;
    }
    if (ringH > 0.f) focusRing(c, kRowX, ringY, kRowW, ringH, look::kRoundTile);  // last: the row below would cover its edge
    if (const int last = newsLastTop(s); last > 0) {  // where in the list
        const float bx = kX + kW - 0.016f, bh = kListH * static_cast<float>(rows) / static_cast<float>(count);
        well(c, bx, kListY, 0.0036f, kListH, 0.003f);
        rounded(c, bx, kListY + (kListH - bh) * static_cast<float>(w.top) / static_cast<float>(last), 0.0036f, bh, 0.003f, kText2);
    }
    footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"\xE2\x86\x90 \xE2\x86\x92", T(s, "Change")}, {"Enter", T(s, "Read more")}, {"Esc", T(s, "Close")}});
    if (in.esc || (onX && in.click)) return closeNews(s);
    if (wish == 0 || wish == 1) turn(wish);
    else if (wish > 1) fold(wish - 2);
    return NONE;
}

}  // namespace vhlaunchui
