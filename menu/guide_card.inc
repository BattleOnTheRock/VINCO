// Guides on a card of our own (2026-12-21). The game's hint box shows at most 255 bytes in one small block and goes by
// itself; this card stays until you confirm, has room, draws keys as key caps and can wait until you did the thing it
// talks about. Included by platform_pages.inc after vhguide's data; drawn from drawHud, only while the menu is closed.
// tests/luagametest.cpp plays guides on it.
//
// guide.txt: one step a line. In a step's text
//   {id}        the key the player has for the mod's key row ID (page:key), as a key cap
//   numpad 5    (also NUM ., Page Down, Page Up) becomes a key cap by itself
//   *words*     are highlighted
// and a step can wait for the player ("do" steps):
//   do key ID: text        until that key is pressed        do car: / do foot: text   until in / out of a vehicle
//   do menu: text          until the menu was opened        do event NAME: text       until a mod sends vh.emit(NAME)
namespace vhguide {
// The steps and how a line becomes one: events_core.h.
using vhevents::CardStep, vhevents::parseStep, vhevents::Wait;
using vhevents::READ, vhevents::KEY_, vhevents::CAR, vhevents::FOOT, vhevents::MENU, vhevents::EVENT;

// Advance widths of Segoe UI Semibold, 1/1000 em, for the characters 32 to 126 (the overlay cannot measure text).
constexpr short kAdvance[95] = {275,304,438,591,555,840,715,258,332,332,434,694,241,402,241,414,555,402,555,555,576,555,558,536,
    555,558,241,241,694,694,694,444,955,671,604,621,717,518,502,697,735,292,396,611,489,924,767,756,584,756,623,544,552,703,642,
    966,619,577,587,332,405,332,694,415,289,522,603,470,603,531,345,603,582,261,261,525,261,886,584,597,603,603,370,431,361,584,
    507,756,501,508,464,332,278,332,694};
float widthOf(const std::string& s, float px) {
    float w = 0.f;
    for (const unsigned char c : s) {
        if (c >= 32 && c < 127) w += kAdvance[c - 32];
        else if ((c & 0xC0) != 0x80) w += 560.f;  // a letter beyond ASCII, counted once
    }
    return w * px / 1000.f;
}

using Word = vhnote::small::Word;  // kind: 0 text, 1 highlighted, 2 a key cap
std::vector<Word> wordsOf(const std::string& text, const std::function<std::string(const std::string&)>& keyName) {
    std::vector<Word> out;
    bool bright = false;
    std::vector<std::string> raw;
    std::string cur;
    for (const char c : text) {
        if (c != ' ') { cur += c; continue; }
        if (!cur.empty()) raw.push_back(cur);
        cur.clear();
    }
    if (!cur.empty()) raw.push_back(cur);
    const auto low = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    const auto tail = [](std::string& s) {  // punctuation after a key goes back to the text
        std::string t;
        while (s.size() > 1 && std::strchr(",:;)", s.back())) t.insert(t.begin(), s.back()), s.pop_back();
        if (s.size() > 1 && s.back() == '.') t.insert(t.begin(), '.'), s.pop_back();
        return t;
    };
    for (size_t i = 0; i < raw.size(); ++i) {
        std::string w = raw[i];
        const size_t open = w.find('{'), close = w.find('}');
        if (open != std::string::npos && close != std::string::npos && close > open) {
            if (open) out.push_back({w.substr(0, open), bright ? 1 : 0});
            out.push_back({keyName(w.substr(open + 1, close - open - 1)), 2, open == 0});
            if (close + 1 < w.size()) out.push_back({w.substr(close + 1), bright ? 1 : 0, false});
            continue;
        }
        const std::string l = low(w);
        if ((l == "numpad" || l == "num" || l == "page") && i + 1 < raw.size()) {
            std::string k = raw[i + 1];
            const std::string t = tail(k), kl = low(k);
            const bool pad = l != "page" && k.size() == 1 && std::strchr("0123456789.+-*/", k[0]);
            if (pad || (l == "page" && (kl == "up" || kl == "down"))) {
                out.push_back({pad ? "Num " + k : kl == "up" ? "Page Up" : "Page Down", 2});
                if (!t.empty()) out.push_back({t, bright ? 1 : 0, false});
                ++i;
                continue;
            }
        }
        if (!w.empty() && w[0] == '*') bright = true, w.erase(0, 1);
        const size_t star = w.find('*');
        if (star != std::string::npos) {
            if (star) out.push_back({w.substr(0, star), bright ? 1 : 0});
            bright = false;
            if (star + 1 < w.size()) out.push_back({w.substr(star + 1), 0, false});
            continue;
        }
        if (!w.empty()) out.push_back({w, bright ? 1 : 0});
    }
    return out;
}
// Lays the words out in a box and draws them (alpha 0: only measures). Returns the height.
// The sentence was translated as a whole; the filter must not look its words up again, one by one (2026-12-22).
float drawWords(const std::vector<Word>& words, float x, float y, float w, float px, float alpha) {
    const vhlang::AsItIs plain;
    const float lineH = px * 1.62f, space = widthOf(" ", px), capPx = px * 0.80f;
    float cx = x, cy = y;
    const auto a = [&](uint32_t c) { return vhhub::alpha(c, static_cast<uint32_t>((c & 0xFF) * std::clamp(alpha, 0.f, 1.f))); };
    const auto widthAt = [&](const Word& v) { return v.kind == 2 ? widthOf(v.text, capPx) + px * 0.9f : widthOf(v.text, px); };
    for (size_t i = 0; i < words.size(); ++i) {
        const Word& q = words[i];
        const float own = widthAt(q);
        float need = own;
        for (size_t j = i + 1; j < words.size() && !words[j].space; ++j) need += widthAt(words[j]);  // a comma stays with its word
        if (cx > x && q.space) {
            if (cx + space + need > x + w) cx = x, cy += lineH;
            else cx += space;
        }
        if (alpha > 0.f) {
            if (q.kind == 2) {
                const vhhub::Rect cap{cx, cy + px * 0.02f, own, px * 1.36f};
                vhhub::softR({cap.x, cap.y + 3, cap.w, cap.h}, a(0x05080DFF), 6);
                vhhub::softR(cap, a(0xE9EEF4FF), 6);
                vhhub::T(q.text, cap.x + cap.w / 2, cap.y + (cap.h - capPx * 1.33f) / 2, capPx, a(0x101822FF), 1);
            } else {
                vhhub::T(q.text, cx, cy, px, a(q.kind ? vhui::kMint : vhui::kText));
            }
        }
        cx += own;
    }
    return cy - y + lineH;
}

struct Card {
    std::string title, folder;
    std::vector<CardStep> steps;
    size_t at = 0;
    ULONGLONG shownAt = 0, doneAt = 0, holdAt = 0, idleAt = 0;
    std::map<std::string, std::string> keys;  // key id -> its name, read when the guide starts
} g_card;
int g_cardSide = 0;       // 0 left, 1 middle, 2 right
int g_cardText = 1;       // 0 normal, 1 large, 2 very large
int g_style = 0;          // 0 the card, 1 the game's own hint box
bool g_cardAuto = false;  // steps to read go on by themselves

bool cardOn() { return !g_card.steps.empty(); }
vhnote::Box g_cardBox;  // where it was drawn last (px), so that the panels stay clear of it
vhnote::Box cardBox() { return g_cardBox; }
void cardClose() { g_card = {}; g_lua.watch(""); }
void cardStep(size_t i) {
    g_card.at = i, g_card.shownAt = g_card.idleAt = GetTickCount64(), g_card.doneAt = 0;
    if (i >= g_card.steps.size()) return cardClose();
    g_lua.watch(g_card.steps[i].wait == EVENT ? g_card.steps[i].arg : std::string());
}
void readKeys(const std::string& folder) {  // the keys of the mod's key rows, by id
    g_card.keys.clear();
    for (auto& m : g_lua.mods()) {
        if (m->folder != folder) continue;
        for (auto& p : m->pages)
            for (auto& it : p.rows) {
                if (it.kind != lh::Item::KEY) continue;
                g_card.keys[it.id] = it.vk ? keyLabel(it.vk) : "no key";
                for (CardStep& s : g_card.steps) if (s.wait == KEY_ && s.arg == it.id) s.vk = it.vk;
            }
    }
}
void cardPlay(const std::string& title, const std::vector<std::string>& lines, const std::string& folder) {
    g_card = {};
    g_card.title = title, g_card.folder = folder;
    for (const auto& l : lines) g_card.steps.push_back(parseStep(l));
    readKeys(folder);
    cardStep(0);
}
// A step as plain text: the mod's panel shows the same guide to read ("How it works").
std::string plainStep(const std::string& line, const lh::Mod& m) {
    std::string out;
    const auto name = [&](const std::string& id) {
        for (auto& p : m.pages)
            for (auto& it : p.rows)
                if (it.kind == lh::Item::KEY && it.id == id) return it.vk ? keyLabel(it.vk) : std::string("no key");
        return std::string("its key");
    };
    for (const Word& w : wordsOf(vhlang::tr(parseStep(line).text), name)) {
        if (w.space && !out.empty()) out += ' ';
        out += w.kind == 2 ? "[" + w.text + "]" : w.text;
    }
    return out;
}
bool cardMay() { return vhgs::playing() && !vhgs::screen() && vhgs::g_scene.says(vhscene::CARD_, true); }  // and what is shown when allows it
// Script tick: what the player did, and NUM . (tap: next, hold: close).
void cardTick() {
    if (!cardOn()) return;
    const ULONGLONG now = GetTickCount64();
    if (!g_open && !cardMay()) { g_card.shownAt = g_card.idleAt = now, g_card.holdAt = 0; return; }  // a scene, a fight: the step waits
    const CardStep s = g_card.steps[g_card.at];
    if (s.wait != READ && !g_card.doneAt) {
        bool done = false;
        switch (s.wait) {
            case KEY_: done = !s.vk || (!g_open && keyHeld(s.vk)); break;
            case CAR: done = myVehicle().valid(); break;
            case FOOT: done = !myVehicle().valid(); break;
            case MENU: done = g_open; break;
            case EVENT: done = g_lua.watchHit(); break;
            default: break;
        }
        if (done && now - g_card.shownAt > 500) g_card.doneAt = now;
    }
    if (g_open) { g_card.idleAt = now, g_card.holdAt = 0; if (!g_card.doneAt) return; }
    if (g_card.doneAt) { if (now - g_card.doneAt > 1100 && !g_open) cardStep(g_card.at + 1); return; }
    const bool down = !g_open && keyHeld(kGuideNextKey);
    if (down && !g_card.holdAt) g_card.holdAt = now;
    if (down && now - g_card.holdAt > 800) return cardClose();
    if (!down && g_card.holdAt) { g_card.holdAt = 0; return cardStep(g_card.at + 1); }
    if (g_cardAuto && s.wait == READ && !down && now - g_card.shownAt > static_cast<ULONGLONG>(secondsFor(s.text) * 1000.f))
        return cardStep(g_card.at + 1);
    if (now - g_card.idleAt > 180000) cardClose();  // nobody reads it: three minutes
}
// The words of the step the guide is at, with the names of the keys.
std::vector<Word> stepWords(const CardStep& s) {
    return wordsOf(vhlang::tr(s.text), [](const std::string& id) {
        const auto it = g_card.keys.find(id);
        return std::string(vhlang::tr(it == g_card.keys.end() ? std::string("its key") : it->second));
    });
}
// The small look of the card (row "Talk and message windows"), drawn by notes_small.h with everything else that is said while you play.
void drawSmallCard() {
    using namespace vhnote;
    const ULONGLONG now = GetTickCount64();
    const CardStep& s = g_card.steps[g_card.at];
    const float z = g_cardText == 2 ? 1.35f : g_cardText == 1 ? 1.15f : 1.f, in = std::min(1.f, static_cast<float>(now - g_card.shownAt) / 180.f);
    Scene look;
    vhpanels::wear(look);
    small::Guide g;
    g.title = vhlang::tr(g_card.title), g.words = stepWords(s), g.at = g_card.at, g.all = g_card.steps.size();
    g.waits = s.wait != READ, g.done = g_card.doneAt != 0, g.next = g.waits ? "skip" : g.at + 1 == g.all ? "finish" : "next";
    g.held = g_card.holdAt ? static_cast<float>(now - g_card.holdAt) / 800.f : 0.f;
    const small::GuideShape o = small::guideOf(g, z);
    const float k = small::windowScale(look.wide), width = kW / k, w = o.size.w, h = o.size.h;
    const float x = g_cardSide == 1 ? (width - w) / 2 : g_cardSide == 2 ? width - w - 36.f : 36.f;
    float y = vhgs::underWidgets(x * k / kW, 96.f / kH, w * k / kW, h / kH) * kH;
    if (y + h > 1040.f) y = 96.f;
    y -= (1.f - in) * 10.f;
    g_cardBox = {x * k, y, w * k, h};
    vhlaunchui::Fit f;
    f.kx = k;
    const vhpanels::Drawing raw;
    const Canvas real = vhpanels::canvas();
    const vhlaunchui::Fitting fit(real, f);
    small::draw(small::Brush(fit.fitted, look.skin, look.solid, std::max(in, 0.05f)), g, o, x, y, z, 0.45f + 0.55f * std::fabs(std::sin(static_cast<float>(now % 2000) / 2000.f * 3.14159f)));
}
void drawCard() {
    if (!cardOn() || g_open || !cardMay()) return;
    if (!vhpanels::g_look) return drawSmallCard();
    const ULONGLONG now = GetTickCount64();
    const CardStep& s = g_card.steps[g_card.at];
    const float px = g_cardText == 2 ? 30.f : g_cardText == 1 ? 25.f : 21.f;
    const float w = px * 25.f, pad = 26.f, in = std::min(1.f, static_cast<float>(now - g_card.shownAt) / 180.f);
    const auto words = stepWords(s);
    const float body = drawWords(words, 0, 0, w - 2 * pad, px, 0.f);
    const bool waits = s.wait != READ;
    const float h = pad + 34.f + body + (waits ? 52.f : 8.f) + 52.f;
    const float x = g_cardSide == 1 ? (1920.f - w) / 2 : g_cardSide == 2 ? 1920.f - w - 36.f : 36.f;
    float y = vhgs::underWidgets(x / 1920.f, 96.f / 1080.f, w / 1920.f, h / 1080.f) * 1080.f;  // under the weather, the money or the compass
    if (y + h > 1040.f) y = 96.f;  // no room anywhere: over them rather than off the screen
    y -= (1.f - in) * 10.f;
    g_cardBox = {x, y, w, h};
    vhhub::softR({x + 3, y + 5, w, h}, 0x00000050, 14);
    vhhub::softR({x, y, w, h}, 0x0F1621F4, 14);
    vhhub::softR({x, y + 16, 4, h - 32}, waits ? vhui::kAmber : vhui::kMint, 2);
    vhhub::T(g_card.title, x + pad, y + 18, px * 0.76f, waits ? vhui::kAmber : vhui::kMint);
    vhhub::T(std::to_string(g_card.at + 1) + " / " + std::to_string(g_card.steps.size()), x + w - pad, y + 20, px * 0.66f, vhui::kMuted, 2);
    float cy = y + pad + 34.f;
    drawWords(words, x + pad, cy, w - 2 * pad, px, std::max(in, 0.05f));
    cy += body + 6.f;
    if (waits) {
        const bool ok = g_card.doneAt != 0;
        const uint32_t c = ok ? vhui::kGreen : vhui::kAmber;
        const vhhub::Rect r{x + pad, cy, w - 2 * pad, 38};
        vhhub::softR(r, vhhub::alpha(c, 0x26), 8);
        const float dot = ok ? 1.f : 0.45f + 0.55f * std::fabs(std::sin(static_cast<float>(now % 2000) / 2000.f * 3.14159f));
        vhhub::softR({r.x + 14, r.y + 14, 10, 10}, vhhub::alpha(c, static_cast<uint32_t>(255 * dot)), 5);
        vhhub::TC(ok ? "Done" : "Try it now, the guide waits for you", r.x + 36, r.y, r.h, px * 0.7f, c);
    }
    // Footer: where you are, and the two things NUM . does.
    float dx = x + pad;
    for (size_t i = 0; i < g_card.steps.size() && i < 12; ++i) {
        const bool here = i == g_card.at;
        vhhub::softR({dx, y + h - 34, here ? 22.f : 8.f, 8}, i <= g_card.at ? vhui::kMint : vhui::kTrack, 4);
        dx += here ? 29.f : 15.f;
    }
    const std::string next = vhlang::tr(std::string(waits ? "skip" : g_card.at + 1 == g_card.steps.size() ? "finish" : "next")), hold = vhlang::tr(std::string("hold: close"));
    const float fpx = 16.f, holdW = widthOf(hold, fpx);
    const float nextW = widthOf("Num .", fpx * 0.8f) + fpx * 0.9f + widthOf(" ", fpx) + widthOf(next, fpx);
    drawWords({{"Num .", 2}, {next, 0}}, x + w - pad - holdW - 18.f - nextW, y + h - 44, 400.f, fpx, 0.92f);
    vhhub::T(vhlang::Shown{hold}, x + w - pad, y + h - 44, fpx, vhui::kMuted, 2);
    if (g_card.holdAt) {
        const float k = std::min(1.f, static_cast<float>(now - g_card.holdAt) / 800.f);
        vhhub::softR({x + pad, y + h - 12, (w - 2 * pad) * k, 4}, vhui::kRed, 2);
    }
}

// ---- a guide, on the card or in the game's hint box ------------------------------------------------------------------------------
void readSeen();  // forward/L-F.guides.inc
void writeSeen();
void play(const std::string& title, const std::vector<std::string>& lines, const std::string& folder) {
    readSeen();  // the card's place and size
    g_queue.clear();
    vhhud::hintClear(g_shown);
    g_shown = 0;
    if (!g_style) return cardPlay(title, lines, folder);
    const int n = static_cast<int>(lines.size());
    for (int i = 0; i < n; ++i)
        g_queue.push_back({(n > 1 ? title + " (" + std::to_string(i + 1) + "/" + std::to_string(n) + ")" : title) + "  -  NUM . next", lines[static_cast<size_t>(i)],
                           secondsFor(lines[static_cast<size_t>(i)])});
    g_next = 0;
}
void stop() {
    cardClose();
    g_queue.clear();
    vhhud::hintClear(g_shown);
    g_shown = 0, g_shownUntil = 0;
}
}  // namespace vhguide
