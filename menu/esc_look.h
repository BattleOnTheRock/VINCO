// The open look of the pause page (2026-12-26): the game stays in sight behind it. The entries stand at the left without a card, what
// belongs to the one with the focus is on a card at the right, on Continue where you stand: money, play time, saved games.
//
// What lies behind the page is what the game draws in its pause, and that is not known from here: nothing here asks it for a still picture.
// So the ground is a thin dark one all over the window ("How solid the pause page is"), and where words stand it is denser, whatever the
// row says. Two texts through each other cannot be read, and the game's own menu may well be under ours.
//
// Laid out for 1920 x 1080, as the other windows over the game; the fit of the launch screen does the rest. Colours: panel_skin.h.
// The steps are those of esc_menu.h, which includes this file. No game, no Windows.
#pragma once

namespace vhescui {
class OpenPage {
public:
    static constexpr float kW = 1920.f, kH = 1080.f;
    static constexpr float kLeft = 192.f, kListW = 440.f, kTop = 188.f, kCardX = 660.f, kCardW = 1068.f, kBottom = 952.f, kIn = 32.f;
    static constexpr float kFootY = 992.f, kLeast = 20.f;                     // no words smaller than this
    static constexpr float kWords = 0.90f, kCard = 0.90f, kPatch = 0.90f;     // at least this solid: behind the entries, the card, words by themselves
    static constexpr float kOver = 1.f;                                       // over the words of the game's own page, which stands behind this one: its list on the left, its keys below. On an HDR screen even 1.5 % of its white was still to be read (2026-12-27)
    static constexpr float kStrong = 0.88f;                                   // the ground in High contrast
    static float solidOf(const State& s) { return std::clamp(vhpanel::strong(s.skin) ? std::max(kStrong, s.solid) : s.solid, 0.f, 1.f); }
    static float denser(float least, float solid) { return std::max(least, least + (1.f - least) * (solid - 0.7f) / 0.3f); }
    static uint32_t veilOf(const vhpanel::Skin& k) { return k.light ? k.ground : vhpanel::strong(k) ? 0x000000FFu : vhpanel::mixed(k.bar, 0x000000FFu, 0.55f); }

    OpenPage(const ui::Canvas& canvas, State& state, const ui::Input& input) : c_(canvas), s_(state), k_(state.skin), in_(input), solid_(solidOf(state)), z_(std::clamp(state.size, 0.9f, 1.3f)) {
        in_.mx *= kW, in_.my *= kH;
        // the more of the game comes through, the nearer the quiet and the coloured words come to the plain ones
        const float thin = 1.f - solid_;
        for (uint32_t* const c : {&k_.text2, &k_.text3, &k_.accent, &k_.warn, &k_.bad, &k_.good}) *c = vhpanel::mixed(*c, k_.text, 0.4f * thin);
        // on the ground there is no card to help them
        quiet_ = vhpanel::mixed(k_.text2, k_.text, 0.35f);
    }

    // Over the whole window, also beside the layout: X of the layout reach its edges (Fit::snap).
    void ground() const {
        const uint32_t veil = veilOf(k_);
        const float left = std::max(kOver, denser(kWords, solid_)), more = solid_ < 0.995f ? std::clamp(1.f - (1.f - left) / (1.f - solid_), 0.f, 1.f) : 0.f;
        area({0.f, 0.f, kW, kH}, solidly(veil, solid_));
        if (more <= 0.f) return;
        const float full = kLeft + kListW + 8.f, end = kCardX + 200.f;  // it thins out under the card
        if (c_.blend) {  // one shape: with two side by side the seam would be seen
            const float p[8] = {0.f, 0.f, end / kW, 0.f, end / kW, 1.f, 0.f, 1.f};
            c_.blend(p, 4, solidly(veil, more), solidly(veil, 0.f), full / kW, 0.f, end / kW, 0.f);
        } else {
            area({0.f, 0.f, full, kH}, solidly(veil, more));
            for (int i = 0; i < 10; ++i) area({full + 20.f * static_cast<float>(i), 0.f, 20.f, kH}, solidly(veil, more * (1.f - (static_cast<float>(i) + 0.5f) / 10.f)));
        }
        // The keys of the game's own page, all along the lower edge.
        const float from = 960.f, all = 1010.f;
        if (c_.blend) {
            const float p[8] = {0.f, from / kH, 1.f, from / kH, 1.f, 1.f, 0.f, 1.f};
            c_.blend(p, 4, solidly(veil, 0.f), solidly(veil, more), 0.f, from / kH, 0.f, all / kH);
        } else {
            area({0.f, all, kW, kH - all}, solidly(veil, more));
            for (int i = 0; i < 5; ++i) area({0.f, from + 10.f * static_cast<float>(i), kW, 10.f}, solidly(veil, more * (static_cast<float>(i) + 0.5f) / 5.f));
        }
    }
    void head() const {
        const float w = wide("VINC", 46.f);
        text("VINC", kLeft, 126.f, 46.f, k_.text), text("\xC3\x98", kLeft + w, 126.f, 46.f, k_.accent);
        text(T(s_, "Paused"), kLeft + w + wide("\xC3\x98", 46.f) + 20.f, 129.f, px(24.f), quiet_, 0, kListW - w - 60.f);
        if (!s_.clock.empty()) {
            static const char* const kDays[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
            const std::string day = s_.day >= 0 && s_.day < 7 ? std::string(T(s_, kDays[s_.day])) + ", " : std::string();
            pill(day + s_.clock, 126.f, px(24.f), k_.text);
        }
        pill(s_.base.version + " " + T(s_, "PARTLY STABLE"), kFootY, kLeast, k_.warn);
    }

    // ---- the first page
    Action home() {
        const auto list = entries(s_);
        int at = entryAt(s_, list, in_);
        bool fire = in_.enter;
        const float step = stepOf(static_cast<int>(list.size()) - 1);
        std::vector<Box> places;
        for (size_t i = 0; i < list.size(); ++i) {
            places.push_back(list[i] == E_GAME ? last() : place(static_cast<int>(i), step));
            if (in_.click && over(places[i])) at = static_cast<int>(i), fire = true;
        }
        s_.sel = list[static_cast<size_t>(at)];
        for (size_t i = 0; i < list.size(); ++i) {
            const int e = list[i];
            entry(places[i], T(s_, kEntry[e].name), e == E_SAVE ? lastSave() : e == E_MENU ? s_.menuKeys : e == E_LIBRARY && s_.modsOn >= 0 ? filled("# on", s_.modsOn) : std::string(), static_cast<int>(i) == at, false);
        }
        card();
        if (s_.sel == E_CONTINUE) stand();
        else about();
        foot({{"\xE2\x86\x91 \xE2\x86\x93", "Navigate"}, {"Enter", "Select"}, {"Esc", "Continue"}});
        return entryChosen(s_, fire, in_.esc);
    }

    // ---- the settings
    Action settings(int wheel, bool tab) {
        if (tab) s_.area = 1 - s_.area;
        const Box back = last();
        const bool away = (in_.click && over(back)) || in_.esc;
        card();
        sides();  // a click on one changes the side before anything else is asked for
        entry(back, T(s_, "Back"), "", false, false, -1);
        const auto all = rowsOf(s_, s_.area, -1);
        const Action act = all.empty() ? nothing() : rows(all, wheel);
        const char* const other = s_.area == GAME ? "VINC\xC3\x98" : "Game";
        if (all.empty()) foot({{"Tab", other}, {"Enter", "Select"}, {"Esc", "Back"}});
        else foot({{"\xE2\x86\x91 \xE2\x86\x93", "Navigate"}, {"\xE2\x86\x90 \xE2\x86\x92", "Change"}, {"Tab", other}, {"Esc", "Back"}});
        if (away) s_.page = P_HOME;
        return act;
    }
    // Where the track of a slider stands in its row: for the test's clicks.
    static constexpr float kValueW = 84.f, kTrackW = 280.f;
    static float sliderMiddle(float size) { return kCardX + kCardW - 20.f - 24.f - kValueW * std::max(1.f, size) - kTrackW / 2; }

private:
    struct Box { float x = 0, y = 0, w = 0, h = 0; };
    struct Hint { const char* key; const char* what; };

    // ---- small parts, in pixels of the layout
    float px(float size) const { return std::max(kLeast, size * z_); }
    static uint32_t solidly(uint32_t rgba, float part) { return ui::seen(rgba, static_cast<uint32_t>(std::lround(std::clamp(part, 0.f, 1.f) * 255.f))); }
    static float wide(const std::string& t, float size) { return ui::textWidth(t.c_str(), size / kH) * kW; }
    bool over(const Box& b) const { return in_.mouse && in_.mx >= b.x && in_.mx <= b.x + b.w && in_.my >= b.y && in_.my <= b.y + b.h; }
    bool lines() const { return k_.light || vhpanel::strong(k_); }  // there the surfaces alone do not tell the parts apart
    void area(const Box& b, uint32_t rgba) const { c_.rect(b.x / kW, b.y / kH, b.w / kW, b.h / kH, rgba); }
    void box(const Box& b, float radius, uint32_t rgba) const { ui::rounded(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, rgba); }
    void ring(const Box& b, float radius, float thick, uint32_t rgba) const { ui::ring(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, thick / kH, rgba); }
    void plate(const Box& b, float radius, uint32_t rgba) const {
        box(b, radius, rgba);
        if (lines()) ring(b, radius, 1.5f, k_.line);
    }
    void marked(const Box& b, float radius) const { ring(b, radius, 3.f, k_.accent); }
    void text(const std::string& t, float x, float mid, float size, uint32_t rgba, int align = 0, float width = 0.f) const {
        if (!t.empty()) ui::label(c_, t.c_str(), x / kW, mid / kH, size / kH, rgba, align, width / kW);
    }
    void stroke(float x1, float y1, float x2, float y2, float thick, uint32_t rgba) const { ui::line(c_, x1 / kW, y1 / kH, x2 / kW, y2 / kH, thick / kH, rgba); }
    void chevron(float x, float mid, float r, int dir, uint32_t rgba) const {
        const float d = static_cast<float>(dir) * r * 0.5f;
        stroke(x - d, mid - r, x + d, mid, 2.6f, rgba), stroke(x + d, mid, x - d, mid + r, 2.6f, rgba);
    }
    void sign(int which, float cx, float mid, float size, uint32_t rgba) const { glyph(c_, which, cx / kW, mid / kH, size / kH, rgba, 2.6f / kH); }
    void info(float cx, float mid, uint32_t rgba) const { ui::icon(c_, ui::I_INFO, cx / kW, mid / kH, 20.f / kH, rgba, 2.f / kH); }
    // Words by themselves at the right edge of the layout, on a patch as large as they are.
    void pill(const std::string& t, float mid, float size, uint32_t rgba) const {
        const float w = wide(t, size) + 36.f, h = size + 22.f, right = kCardX + kCardW;
        plate({right - w, mid - h / 2, w, h}, 14.f, solidly(k_.bar, denser(kPatch, solid_)));
        text(t, right - w / 2, mid, size, rgba, 1);
    }
    // As many lines as it takes, MOST at most: before anything is cut the letters get smaller. From the top Y; the bottom.
    float para(const std::string& t, float x, float y, float w, float size, uint32_t rgba, int most) const {
        while (size > kLeast && static_cast<int>(ui::wrap(t, w / kW, size / kH).size()) > most) size = std::max(kLeast, size - 1.f);
        return ui::para(c_, t, x / kW, y / kH, w / kW, size / kH, rgba, 0, most) * kH;
    }
    std::string filled(const char* english, int64_t n) const {  // "# h ago", "{} min ago"
        std::string t = T(s_, english);
        const size_t at = t.find('#'), gap = t.find("{}");
        if (at != std::string::npos) t.replace(at, 1, std::to_string(n));
        else if (gap != std::string::npos) t.replace(gap, 2, std::to_string(n));
        return t;
    }
    std::string ago(const Save& v) const {
        if (v.age < 0) return v.when;
        return v.age < 60 ? filled("{} min ago", v.age) : v.age < 48 * 60 ? filled("# h ago", v.age / 60) : filled("# days ago", v.age / 1440);
    }
    std::string lastSave() const { return s_.saves.empty() || s_.saves.front().age < 0 ? std::string() : ago(s_.saves.front()); }  // the newest comes first

    // ---- the column at the left
    float stepOf(int count) const { return std::min(66.f * std::max(1.f, 0.5f + z_ / 2), (last().y - 8.f - kTop) / static_cast<float>(std::max(1, count))); }
    Box place(int i, float step) const { return {kLeft, kTop + static_cast<float>(i) * step, kListW, step - 6.f}; }
    Box last() const { return {kLeft, kBottom - 60.f, kListW, 60.f}; }
    // ARROW -1: it leads back.
    void entry(const Box& b, const std::string& name, const std::string& right, bool focus, bool chosen, int arrow = 0) const {
        const bool hot = over(b);
        if (focus || chosen) box(b, 14.f, k_.chosen);
        else if (hot) box(b, 14.f, solidly(k_.raised, 0.75f));
        if (focus) marked(b, 14.f);
        if (chosen) box({b.x, b.y + 14.f, 5.f, b.h - 28.f}, 2.5f, k_.accent);
        const float mid = b.y + b.h / 2, x = b.x + 20.f + (arrow ? 24.f : 0.f), size = px(21.f), rw = right.empty() ? 0.f : std::min(wide(right, size), 180.f);
        if (arrow) chevron(b.x + 24.f, mid, 9.f, arrow, hot ? k_.accent : quiet_);
        text(name, x, mid, px(26.f), k_.text, 0, b.x + b.w - 20.f - x - (rw > 0.f ? rw + 16.f : 0.f));
        text(right, b.x + b.w - 20.f, mid, size, focus || chosen ? k_.text2 : quiet_, 2, rw);
    }

    // ---- the card at the right
    static constexpr float kX = kCardX + kIn, kRoom = kCardW - 2 * kIn;
    void card() const {
        const Box b{kCardX, kTop, kCardW, kBottom - kTop};
        const float thick = vhpanel::strong(k_) ? 1.f : denser(kCard, solid_);
        if (thick > 0.95f) ui::shadow(c_, b.x / kW, b.y / kH, b.w / kW, b.h / kH, 24.f / kH, 20.f / kH);  // through a thinner one it would be seen itself
        box(b, 24.f, solidly(k_.ground, thick));
        ring(b, 24.f, lines() ? 2.f : 1.5f, lines() ? k_.line : ui::seen(k_.line, 0x70u));
    }
    float title(const std::string& t, int which) const {  // the bottom of it
        const float mid = kTop + 50.f, x = which < 0 ? kX : kX + 56.f;
        if (which >= 0) sign(which, kX + 18.f, mid, 34.f, k_.accent);
        text(t, x, mid, px(34.f), k_.text, 0, kX + kRoom - x);
        return kTop + 80.f + (z_ > 1.f ? (z_ - 1.f) * 20.f : 0.f);
    }
    // A line of facts: a sign, a name, a value. Returns the top for the next.
    float fact(float y, int which, const std::string& name, const std::string& value) const {
        const float h = 64.f * std::max(1.f, 0.6f + 0.4f * z_), mid = y + h / 2, size = px(23.f);
        plate({kX, y, kRoom, h}, 14.f, k_.card);
        float x = kX + 20.f;
        if (which >= 0) sign(which, x + 14.f, mid, 26.f, k_.accent), x += 46.f;
        const float vw = std::min(wide(value, size), kRoom * 0.5f);
        text(value, kX + kRoom - 20.f, mid, size, k_.text, 2, vw);
        const float room = kX + kRoom - 40.f - vw - x;
        text(ui::shortened(name, room / kW, size / kH), x, mid, size, k_.text);  // the player's own names may be of any length
        return y + h + 10.f;
    }
    float saves(float y, float bottom, int most) const {
        text(T(s_, "Your saved games"), kX, y + 14.f, px(21.f), k_.text2, 0, kRoom);
        y += 38.f;
        const float h = 74.f * std::max(1.f, 0.6f + 0.4f * z_);
        for (const Save& v : s_.saves) {
            if (most-- <= 0 || y + h > bottom) break;
            y = fact(y, E_SAVE, v.automatic ? text_(s_, "Autosave") : v.name, v.when);
        }
        return y;
    }
    static std::string text_(const State& s, const char* english) { return T(s, english); }
    void stand() const {  // on Continue: how things are
        float y = title(T(s_, "Where you stand"), -1);
        struct Tile { const char* name; std::string value; };
        std::vector<Tile> tiles;
        if (!s_.cash.empty()) tiles.push_back({"Cash", s_.cash});
        if (!s_.account.empty()) tiles.push_back({"Account", s_.account});
        if (s_.played >= 0) tiles.push_back({"Played with VINC\xC3\x98", s_.played < 60 ? std::to_string(s_.played) + " min" : std::to_string(s_.played / 60) + " h"});
        if (!tiles.empty()) {
            const float gap = 14.f, w = (kRoom - gap * static_cast<float>(tiles.size() - 1)) / static_cast<float>(tiles.size()), h = 116.f * std::max(1.f, 0.6f + 0.4f * z_);
            for (size_t i = 0; i < tiles.size(); ++i) {
                const Box b{kX + static_cast<float>(i) * (w + gap), y, w, h};
                plate(b, 18.f, k_.bar);
                text(T(s_, tiles[i].name), b.x + 20.f, b.y + h * 0.29f, px(21.f), k_.text2, 0, w - 40.f);
                text(tiles[i].value, b.x + 20.f, b.y + h * 0.68f, px(36.f), k_.text, 0, w - 40.f);
            }
            y += h + 18.f;
        }
        const float line = kBottom - 58.f - (z_ - 1.f) * 20.f;
        if (!s_.saves.empty()) saves(y, line, 5);
        para(T(s_, kEntry[E_CONTINUE].what), kX, line, kRoom, px(22.f), k_.text2, 1);
    }
    void about() const {  // on every other entry: what it does, and what there is to know before
        const EntryText& e = kEntry[s_.sel];
        float y = title(T(s_, e.name), s_.sel);
        y = para(T(s_, e.what), kX, y + 4.f, kRoom, px(24.f), k_.text2, 4) + 18.f;
        const bool games = e.games && s_.sel != E_GAME, opens = direct(s_, s_.sel);
        const std::string hint = opens ? T(s_, "Opens the game's own page.") : T(s_, "It cannot be opened directly yet: choose it in the game's own pause menu.");
        const float note = kBottom - 26.f - px(22.f) * 1.42f * static_cast<float>(std::min<size_t>(2, ui::wrap(hint, (kRoom - 34.f) / kW, px(22.f) / kH).size()));
        if (s_.sel == E_SETTINGS) {
            const auto count = [&](int area) { return std::to_string(rowsOf(s_, area, -1).size()); };
            y = fact(y, -1, T(s_, "Game"), s_.gameRows ? count(GAME) : T(s_, "in the game's own menu"));
            fact(y, -1, "VINC\xC3\x98", count(OURS));
        } else if (s_.sel == E_MENU && !s_.menuKeys.empty()) {
            fact(y, -1, T(s_, "Key while you play"), s_.menuKeys);
        } else if (s_.sel == E_LIBRARY && s_.modsOn >= 0) {
            fact(y, -1, T(s_, "Mods on"), std::to_string(s_.modsOn));
        } else if ((s_.sel == E_SAVE || s_.sel == E_LOAD) && !s_.saves.empty()) {
            saves(y, note - 8.f, 6);
        }
        if (!games) return;
        info(kX + 10.f, note + px(22.f) * 0.72f, opens ? k_.text2 : k_.warn);
        para(hint, kX + 34.f, note, kRoom - 34.f, px(22.f), k_.text2, 2);
    }

    // ---- the settings
    static constexpr float kRowX = kCardX + 20.f, kRowW = kCardW - 40.f;
    void sides() {  // Game and VINCO, at the right of the headline
        const float w = 190.f, h = 50.f, y = kTop + 24.f;
        const char* const names[2] = {T(s_, "Game"), "VINC\xC3\x98"};
        Box b[2];
        for (int i = 0; i < 2; ++i) {
            b[i] = {kCardX + kCardW - kIn - static_cast<float>(2 - i) * w - static_cast<float>(1 - i) * 10.f, y, w, h};
            if (in_.click && over(b[i])) s_.area = i;
        }
        for (int i = 0; i < 2; ++i) {
            const bool on = i == s_.area, hot = over(b[i]);
            if (on) box(b[i], 14.f, k_.chosen), marked(b[i], 14.f);
            else plate(b[i], 14.f, hot ? k_.raised : k_.card);
            text(names[i], b[i].x + w / 2, y + h / 2, px(23.f), on ? k_.accent : hot ? k_.text : k_.text2, 1, w - 24.f);
        }
        const float room = b[0].x - 24.f - kX;
        text(T(s_, "Settings"), kX, kTop + 38.f, px(32.f), k_.text, 0, room);
        const std::string sub = s_.area == GAME ? T(s_, "What you change here is changed in the game's own menu too.") : T(s_, "The settings you need most. All of them: F4 > SETTINGS.");
        const float full = px(21.f), fits = std::min(full, std::max(18.f, full * room / std::max(1.f, wide(sub, full))));
        text(sub, kX, kTop + 76.f, fits, k_.text2, 0, room);
    }
    Action nothing() const {  // the game's side, and nothing of it can be read
        const float mid = kCardX + kCardW / 2;
        ui::icon(c_, ui::I_SLIDERS, mid / kW, (kTop + 210.f) / kH, 64.f / kH, k_.accent, 3.f / kH);
        text(s_.area == GAME ? T(s_, "The game's settings cannot be read here yet") : T(s_, "Nothing to show yet"), mid, kTop + 300.f, px(28.f), k_.text, 1, kRoom);
        if (s_.area != GAME) return {};
        const float w = 860.f;
        const float y = para(T(s_, "They are all in the game's own menu. It opens with the button, and the game's Esc brings you back into the game."), mid - w / 2, kTop + 336.f, w, px(23.f), k_.text2, 3);
        const std::string open = T(s_, "Open the game's menu");
        const float bw = std::max(420.f, wide(open, px(26.f)) + 72.f);
        const Box b{mid - bw / 2, y + 26.f, bw, 64.f};
        box(b, 15.f, k_.accent), text(open, mid, b.y + 32.f, px(26.f), k_.ink, 1, bw - 40.f);
        ring({b.x - 6.f, b.y - 6.f, b.w + 12.f, b.h + 12.f}, 21.f, 3.f, k_.accent);
        return in_.enter || (in_.click && over(b)) ? gamesSettings(s_) : Action{};
    }
    Action rows(const std::vector<int>& all, int wheel) {
        Action act;
        const int before = pickedRow(s_, s_.area);
        int index = rowAt(s_, all, in_, wheel);
        const auto groups = groupsOf(s_, s_.area);
        const float step = stepOf(static_cast<int>(groups.size()));
        for (size_t g = 0; g < groups.size(); ++g)
            if (in_.click && over(place(static_cast<int>(g), step))) index = rowsOf(s_, s_.area, groups[g]).front();
        for (size_t g = 0; g < groups.size(); ++g)
            entry(place(static_cast<int>(g), step), T(s_, groupName(s_.area, groups[g])), "", false, s_.rows[static_cast<size_t>(index)].group == groups[g]);
        // as many rows as fit above the words; more are scrolled so that the focus stays in sight
        const auto list = rowsOf(s_, s_.area, s_.rows[static_cast<size_t>(index)].group);
        const int count = static_cast<int>(list.size()), focus = static_cast<int>(std::find(list.begin(), list.end(), index) - list.begin());
        const float h = 62.f * std::max(1.f, z_), top = kTop + 104.f, words = px(21.f) * 1.42f * 4.f, room = kBottom - 22.f - words - 12.f - top;
        const int shown = std::max(1, static_cast<int>(room / h)), first = std::clamp(focus - shown + 2, 0, std::max(0, count - shown));
        const bool bar = count > shown;
        const float w = kRowW - (bar ? 16.f : 0.f);
        for (int n = 0; n < std::min(shown, count - first); ++n) {
            const int i = list[static_cast<size_t>(first + n)];
            Row& r = s_.rows[static_cast<size_t>(i)];
            const Box b{kRowX, top + static_cast<float>(n) * h, w, h - 6.f};
            const bool hot = over(b), on = i == index;
            plate(b, 14.f, on ? k_.chosen : hot ? k_.raised : k_.card);
            if (on) marked(b, 14.f);
            float used = 0.f;
            Touched t = control(r, b, on, hot, used);
            text(T(s_, r.name.c_str()), b.x + 24.f, b.y + b.h / 2, px(24.f), k_.text, 0, b.w - 24.f - 24.f - used - 16.f);
            if (hot && in_.click) index = i;
            if (on && !t) t = rowKeys(r, in_);
            rowAction(s_, t, i, act);
        }
        if (act.what != NOTHING || index != before) s_.trouble.clear(), s_.done.clear();
        if (bar) {
            const float full = static_cast<float>(shown) * h - 6.f, part = full * static_cast<float>(shown) / static_cast<float>(count), x = kRowX + kRowW - 6.f;
            box({x, top, 6.f, full}, 3.f, k_.track), box({x, top + (full - part) * static_cast<float>(first) / static_cast<float>(count - shown), 6.f, part}, 3.f, k_.accent);
        }
        pickRow(s_, s_.area, index);
        const Said said = saidOf(s_, index);
        if (said.text.empty()) return act;
        const uint32_t colour = said.tone == BAD ? k_.bad : said.tone == GOOD ? k_.good : said.tone == WARN ? k_.warn : k_.text2;
        const float size = px(21.f), w2 = kRowW - 60.f, lines = std::min(4.f, static_cast<float>(ui::wrap(said.text, w2 / kW, size / kH).size()));
        const float y = kBottom - 24.f - size * 1.42f * lines;  // they stand on the bottom of the card
        info(kRowX + 22.f, y + size * 0.72f, colour);
        para(said.text, kRowX + 44.f, y, w2, size, colour, 4);
        return act;
    }
    // What a row is changed with, at its right end. USED: how wide it is.
    Touched control(Row& r, const Box& b, bool focus, bool hotRow, float& used) const {
        Touched t;
        const float right = b.x + b.w - 24.f, mid = b.y + b.h / 2, size = px(21.f), grow = std::max(1.f, z_);
        const uint32_t ink = focus || hotRow ? k_.text : k_.text2;
        const std::string value = valueText(s_, r);
        const auto button = [&](const char* verb, bool& pressed) {
            const float w = std::clamp(wide(verb, size) + 44.f, 150.f, 360.f), h = 42.f * grow;
            const Box k{right - w, mid - h / 2, w, h};
            const bool hot = over(k);
            box(k, 12.f, hot ? k_.raised : k_.bar), ring(k, 12.f, 1.5f, focus || hot ? k_.accent : k_.line);
            text(verb, k.x + w / 2, mid, size, ink, 1, w - 28.f);
            pressed = hot && in_.click;
            used = w;
            if (value.empty()) return;
            const float vw = std::min(wide(value, size), 230.f);
            text(value, k.x - 16.f, mid, size, ink, 2, vw), used += vw + 16.f;
        };
        if (!r.live) {
            button(T(s_, "In the game's menu"), t.opens);
        } else if (r.kind == R_TOGGLE) {
            const float h = 34.f, w = 61.f;
            const Box k{right - w, mid - h / 2, w, h};
            const bool on = r.now != 0;
            box(k, h / 2, on ? k_.accent : k_.bar);
            if (!on) ring(k, h / 2, 2.f, k_.text3);
            ui::disc(c_, (on ? k.x + w - h / 2 : k.x + h / 2) / kW, mid / kH, 12.f / kH, on ? k_.ink : k_.text3);
            text(value, k.x - 16.f, mid, size, on ? ink : k_.text3, 2, 110.f);
            used = w + 126.f;
            if (hotRow && in_.click) r.now = stepped(r, 1), t.changed = true;
        } else if (r.kind == R_CHOICE) {
            const float w = 384.f * (0.6f + 0.4f * grow), h = 42.f * grow;
            const Box k{right - w, mid - h / 2, w, h};
            box(k, 12.f, k_.bar), ring(k, 12.f, 1.5f, focus ? k_.accent : k_.line);
            for (const int dir : {-1, 1}) {
                const Box a{dir < 0 ? k.x : k.x + w - 48.f, k.y, 48.f, h};
                chevron(a.x + 24.f, mid, 8.f, dir, over(a) ? k_.accent : focus ? k_.text : k_.text3);
            }
            text(value, k.x + w / 2, mid, size, ink, 1, w - 104.f);
            used = w;
            if (in_.click && over(k)) r.now = stepped(r, in_.mx < k.x + w / 2 ? -1 : 1), t.changed = true;
        } else if (r.kind == R_SLIDER) {
            const float vw = kValueW * grow, x = right - vw - kTrackW, part = r.hi > r.lo ? std::clamp(static_cast<float>((r.now - r.lo) / (r.hi - r.lo)), 0.f, 1.f) : 0.f;
            box({x, mid - 3.f, kTrackW, 6.f}, 3.f, k_.track);
            if (lines()) ring({x, mid - 3.f, kTrackW, 6.f}, 3.f, 1.f, k_.line);
            if (part > 0.02f) box({x, mid - 3.f, kTrackW * part, 6.f}, 3.f, k_.accent);
            ui::disc(c_, (x + kTrackW * part) / kW, mid / kH, 10.f / kH, focus || hotRow ? k_.text : k_.text2);
            text(value, right, mid, size, ink, 2, vw - 12.f);
            used = vw + kTrackW + 16.f;
            if (in_.click && over({x - 16.f, mid - 21.f, kTrackW + 32.f, 42.f})) sliderTo(r, (in_.mx - x) / kTrackW), t.changed = true;
        } else {
            button(T(s_, r.verb.empty() ? "Select" : r.verb.c_str()), t.run);
        }
        return t;
    }

    // The keys, under the column and as far to the right as they need.
    void foot(std::initializer_list<Hint> hints) const {
        const float size = px(21.f), h = 34.f * std::max(1.f, z_);
        float x = kLeft;
        for (int pass = 0; pass < 2; ++pass) {  // first how long it is, for the patch behind it
            if (pass) box({kLeft - 14.f, kFootY - h / 2 - 8.f, x - kLeft + 4.f, h + 16.f}, 14.f, solidly(veilOf(k_), denser(kPatch, solid_)));
            x = kLeft;
            for (const Hint& n : hints) {
                const float w = std::max(h, wide(n.key, size - 2.f) + 20.f);
                const std::string what = T(s_, n.what);
                if (pass) {
                    const Box b{x, kFootY - h / 2, w, h};
                    box(b, 9.f, k_.card), ring(b, 9.f, 1.5f, k_.line);
                    text(n.key, x + w / 2, kFootY, size - 2.f, k_.text, 1), text(what, x + w + 10.f, kFootY, size, quiet_);
                }
                x += w + 10.f + wide(what, size) + 26.f;
            }
        }
    }

    const ui::Canvas& c_;
    State& s_;
    vhpanel::Skin k_;
    ui::Input in_;
    float solid_, z_;
    uint32_t quiet_ = 0;
};

inline Action openFrame(const ui::Canvas& canvas, State& s, const ui::Input& given, int wheel, bool tab, bool leaving) {
    const auto on = [&](const ui::Canvas& c, const ui::Input& mine) {
        OpenPage p(c, s, leaving ? ui::Input{} : mine);
        p.ground(), p.head();
        const Action act = s.page == P_SETTINGS ? p.settings(wheel, tab) : p.home();
        if (!leaving) ui::pointer(c, mine);
        return act;
    };
    if (ui::fitsAsIs(s.base.wide)) return on(canvas, given);
    const ui::Fitting fitting(canvas, ui::fitFor(s.base.wide));
    return on(fitting.fitted, ui::fitInput(given, ui::g_fit));
}
}  // namespace vhescui
