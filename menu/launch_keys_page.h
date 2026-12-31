// The setup's pages about the keys, included by launch_ui.h: "Change the keys?", which keyboard it is, and the keyboard and the mouse as a line
// drawing with the list of functions beside it. What a key may be and what is written is decided in launch_keys.h; here it is drawn and asked.
// Nothing leaves these pages before the setup is saved: they change State::keys.model, and whoever runs them writes it (launch_key_files.h).
//
// The way through the big page, with the pointer: a function in the list, then a key in the picture, or the real one. Without it: up and down choose
// the function, left and right the group, Enter waits for the new key, and the next key that is pressed is it. Tab goes on to the buttons. With a
// pad a cursor walks over the picture instead, because it has no keys to press.
#pragma once

namespace vhlaunchui {

// ---- "Change the keys?" -------------------------------------------------------------------------------------------------------------
inline void pageKeysAsk(const Canvas& c, State& s, const Input& in) {
    head(c, T(s, "Change the keys?"), T(s, "For the menu, for the game and for the mods you have switched on."));
    s.sel = std::clamp(s.sel + (in.down ? 1 : 0) - (in.up ? 1 : 0), 0, 1);
    const int changed = vhkeyset::changes(s.keys.model);
    struct Way { const char *name, *text; int icon; };
    const Way ways[2] = {{T(s, "No, go on"), changed ? T(s, "The keys you have changed here go back, and nothing is written.") : T(s, "Every key stays as it is."), I_LIST},
                         {T(s, "Yes, show me my keyboard"), T(s, "Choose a function, then the key on the picture or the real one."), I_KEYCAP}};
    const float w = 0.52f, h = 0.160f, x = 0.5f - w / 2, y0 = 0.300f, step = h + look::kGap;
    for (int k = 0; k < 2; ++k) {
        const float y = y0 + static_cast<float>(k) * step;
        const bool on = s.sel == k, hot = card(c, in, x, y, w, h, on, on);
        if (hot && in.click) s.sel = k;
        const float tile = 0.076f, tx = x + look::kPad, ty = y + (h - tile) / 2, left = tx + tile * kAspect + 0.020f, wide = x + w - 0.044f - left;
        if (on) rounded(c, tx, ty, tile * kAspect, tile, look::kRoundTile, shapecore::blend(kTint, kMint, 0.20f));
        else well(c, tx, ty, tile * kAspect, tile, look::kRoundTile);
        icon(c, ways[k].icon, tx + tile * kAspect / 2, ty + tile / 2, 0.040f, on ? kMint : kText2);
        label(c, ways[k].name, left, y + 0.052f, look::kTitle, kText, 0, wide);
        para(c, ways[k].text, left, y + 0.082f, wide, look::kSmall, kText2, 0, 2);
    }
    note(c, T(s, "Later: F4 > SETTINGS > Menu > Keys"), 0.5f, y0 + 2 * step + 0.030f, kText2, 0.76f);
    const int go = actions(c, in, s, T(s, "Continue"), false);
    footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    if (go > 0) {
        if (s.sel == 0) vhkeyset::undo(s.keys.model);
        turnTo(s, s.sel == 0 ? SETTINGS : KEYS_BOARD);
    } else if (go < 0) {
        s.tour = nextTour(s, static_cast<int>(s.mods.size()) - 1, -1);
        turnTo(s, s.tour >= 0 ? TOUR : MODS);
    }
}

// ---- the drawing --------------------------------------------------------------------------------------------------------------------
// A line round a shape with round corners. XY in the layout, R in screen heights; the corners may point inwards, too.
inline void outline(const Canvas& c, const float* xy, int count, float r, float thick, uint32_t rgba, int steps = 4) {
    if (!c.poly) return;
    float px = 0, py = 0, fx = 0, fy = 0;
    for (int i = 0; i < count; ++i) {
        const float* const a = xy + 2 * ((i + count - 1) % count), *const b = xy + 2 * i, *const d = xy + 2 * ((i + 1) % count);
        const auto towards = [&](const float* to, float& x, float& y) {
            const float dx = (to[0] - b[0]) / kAspect, dy = to[1] - b[1], len = std::max(1e-6f, std::hypot(dx, dy)), k = std::min(r, len / 2) / len;
            x = b[0] + dx * k * kAspect, y = b[1] + dy * k;
        };
        float x0, y0, x1, y1;
        towards(a, x0, y0), towards(d, x1, y1);
        if (i) line(c, px, py, x0, y0, thick, rgba);
        else fx = x0, fy = y0;
        float lx = x0, ly = y0;
        for (int k = 1; k <= steps; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(steps), u = 1.f - t;
            const float x = u * u * x0 + 2 * u * t * b[0] + t * t * x1, y = u * u * y0 + 2 * u * t * b[1] + t * t * y1;
            line(c, lx, ly, x, y, thick, rgba), lx = x, ly = y;
        }
        px = lx, py = ly;
    }
    line(c, px, py, fx, fy, thick, rgba);
}
struct KeyBox { float x, y, w, h; };
constexpr KeyBox kKeyboard{0.030f, 0.240f, 0.6357f, 0.3190f};           // the picture of the keyboard: 22.5 x 6.35 keys, each as wide as high
constexpr float kKeyW = kKeyboard.w / vhboard::kWide, kKeyH = kKeyW / kAspect;
constexpr float kMouseH = 0.0345f, kMouseW = kMouseH * kAspect;         // one of the mouse's units
constexpr KeyBox kMousePart{kKeyboard.x + kKeyboard.w - vhboard::kMouseWide * kMouseW, 0.577f, vhboard::kMouseWide * kMouseW, vhboard::kMouseHigh * kMouseH};
constexpr KeyBox kKeyCard{0.030f, 0.572f, 0.512f, 0.218f};              // what is said about the function that is chosen
constexpr KeyBox kKeyList{0.684f, 0.240f, 0.286f, 0.550f};
constexpr float kKeyRow = 0.0345f, kKeyTop = 0.094f;                   // kKeyTop: over the first line are the tabs and the search
constexpr int kKeyRows = 13;                                            // lines of the list that are seen at once

// Where a cap of the big picture lies on the page, without the gap to its neighbours.
inline KeyBox boxOf(const vhboard::Cap& k) {
    if (k.place >= vhboard::kMouse) return {kMousePart.x + k.x * kMouseW, kMousePart.y + k.y * kMouseH, k.w * kMouseW, k.h * kMouseH};
    const float g = 0.0024f;
    return {kKeyboard.x + k.x * kKeyW + g / 2 * kAspect, kKeyboard.y + k.y * kKeyH + g / 2, k.w * kKeyW - g * kAspect, k.h * kKeyH - g};
}
inline bool onCap(const Input& in, const vhboard::Cap& k) {
    const KeyBox b = boxOf(k);
    if (inside(in, b.x, b.y, b.w, b.h)) return true;
    return k.corner && inside(in, b.x - vhboard::kEnterLeft * kKeyW, b.y, b.w, kKeyH);
}
// The signs on the caps that have no word: thin lines, as on the keys themselves. R: half the height of the sign.
inline void capSign(const Canvas& c, int sign, float cx, float cy, float r, uint32_t rgba) {
    using namespace vhboard;
    const float t = 0.0017f;
    const auto L = [&](float u1, float v1, float u2, float v2) { line(c, cx + u1 * r * kAspect, cy + v1 * r, cx + u2 * r * kAspect, cy + v2 * r, t, rgba); };
    const auto arrow = [&](bool foot) {  // the hollow arrow of Shift, with a foot under it for Caps Lock
        const float low = foot ? 0.35f : 0.9f;
        L(0, -1, -0.9f, -0.05f), L(0, -1, 0.9f, -0.05f), L(-0.9f, -0.05f, -0.42f, -0.05f), L(0.9f, -0.05f, 0.42f, -0.05f);
        L(-0.42f, -0.05f, -0.42f, low), L(0.42f, -0.05f, 0.42f, low), L(-0.42f, low, 0.42f, low);
        if (foot) L(-0.42f, 0.9f, 0.42f, 0.9f);
    };
    const auto way = [&](float ux, float uy) {  // a plain arrow that points to UX, UY
        L(-ux * 0.8f, -uy * 0.8f, ux * 0.8f, uy * 0.8f);
        L(ux * 0.8f, uy * 0.8f, ux * 0.2f - uy * 0.55f, uy * 0.2f - ux * 0.55f), L(ux * 0.8f, uy * 0.8f, ux * 0.2f + uy * 0.55f, uy * 0.2f + ux * 0.55f);
    };
    switch (sign) {
        case S_UP: way(0, -1); break;
        case S_DOWN: way(0, 1); break;
        case S_LEFT: way(-1, 0); break;
        case S_RIGHT: way(1, 0); break;
        case S_SHIFT: arrow(false); break;
        case S_CAPS: arrow(true); break;
        case S_BACK: L(-1.5f, 0, 1.5f, 0), L(-1.5f, 0, -0.8f, -0.6f), L(-1.5f, 0, -0.8f, 0.6f); break;
        case S_ENTER: L(0.9f, -0.8f, 0.9f, 0.3f), L(0.9f, 0.3f, -1.0f, 0.3f), L(-1.0f, 0.3f, -0.4f, -0.25f), L(-1.0f, 0.3f, -0.4f, 0.85f); break;
        case S_TAB:
            L(-1.2f, -0.5f, 1.0f, -0.5f), L(-1.2f, -0.5f, -0.7f, -0.95f), L(-1.2f, -0.5f, -0.7f, -0.05f), L(-1.3f, -0.95f, -1.3f, -0.05f);
            L(-1.0f, 0.5f, 1.2f, 0.5f), L(1.2f, 0.5f, 0.7f, 0.05f), L(1.2f, 0.5f, 0.7f, 0.95f), L(1.3f, 0.05f, 1.3f, 0.95f);
            break;
        case S_WIN:
            for (const float u : {-0.46f, 0.46f}) for (const float v : {-0.46f, 0.46f}) L(u - 0.34f, v - 0.34f, u + 0.34f, v - 0.34f), L(u + 0.34f, v - 0.34f, u + 0.34f, v + 0.34f), L(u + 0.34f, v + 0.34f, u - 0.34f, v + 0.34f), L(u - 0.34f, v + 0.34f, u - 0.34f, v - 0.34f);
            break;
        case S_MENU: L(-0.8f, -0.9f, 0.8f, -0.9f), L(0.8f, -0.9f, 0.8f, 0.9f), L(0.8f, 0.9f, -0.8f, 0.9f), L(-0.8f, 0.9f, -0.8f, -0.9f), L(-0.35f, -0.3f, 0.35f, -0.3f), L(-0.35f, 0.3f, 0.35f, 0.3f); break;
        default: break;
    }
}
// How a cap looks: free, has a function, has two that get in each other's way, belongs to the chosen function, cannot be taken.
enum CapLook { C_FREE, C_USED, C_TWICE, C_MINE, C_SHUT };
struct CapInk { uint32_t line, fill, text; float thick; };
inline CapInk inkOf(int look, bool hot, bool cursor) {
    CapInk i{seen(kText3, 0xFF), 0, kQuiet, 0.0016f};
    if (look == C_USED) i = {kMintDim, seen(kMint, 0x1C), kText, 0.0018f};
    if (look == C_TWICE) i = {kAmber, seen(kAmber, 0x1C), kText, 0.0018f};
    if (look == C_MINE) i = {kMint, kMint, kInk, 0.0020f};
    if (look == C_SHUT) i = {kLine, 0, kQuiet, 0.0012f};
    if (hot && look != C_MINE) i.fill = look == C_SHUT ? seen(kText, 0x08) : seen(kText, 0x22), i.line = look == C_SHUT ? i.line : kText2, i.text = kText;
    if (cursor) i.line = kMint, i.thick = 0.0034f;
    if (i.fill) i.fill = shapecore::blend(kBg, i.fill | 0xFFu, static_cast<float>(i.fill & 0xFFu) / 255.f) | 0xFFu;  // solid: the tall Enter is two pieces that overlap
    return i;
}
inline void drawCap(const Canvas& c, const vhboard::Cap& k, const CapInk& ink) {
    const KeyBox b = boxOf(k);
    const float r = 0.0062f;
    if (k.corner) {
        const float in_ = vhboard::kEnterLeft * kKeyW, mid = b.y + kKeyH - 0.0024f;
        if (ink.fill) rounded(c, b.x - in_, b.y, b.w + in_, mid - b.y, r, ink.fill), rounded(c, b.x, mid - 2 * r, b.w, b.y + b.h - mid + 2 * r, r, ink.fill);
        const float p[12] = {b.x - in_, b.y, b.x + b.w, b.y, b.x + b.w, b.y + b.h, b.x, b.y + b.h, b.x, mid, b.x - in_, mid};
        outline(c, p, 6, r, ink.thick, ink.line);
    } else {
        if (ink.fill) rounded(c, b.x, b.y, b.w, b.h, r, ink.fill);
        ring(c, b.x, b.y, b.w, b.h, r, ink.thick, ink.line);
    }
    // Letters in the middle, two signs above each other, words and signs small in the lower left corner
    const float cx = b.x + b.w / 2, low = b.y + b.h - 0.0130f;
    if (k.sign) {
        const bool way = k.sign == vhboard::S_UP || k.sign == vhboard::S_DOWN || k.sign == vhboard::S_LEFT || k.sign == vhboard::S_RIGHT;
        const float half = 0.0072f, wide = k.sign == vhboard::S_BACK ? 1.5f : k.sign == vhboard::S_TAB ? 1.3f : 1.f;
        return way ? capSign(c, k.sign, cx, b.y + b.h / 2, half, ink.text) : capSign(c, k.sign, b.x + (0.0075f + wide * half) * kAspect, low, half, ink.text);
    }
    if (k.main.empty()) return;
    if (!k.top.empty()) {
        label(c, k.top.c_str(), cx, b.y + b.h * 0.29f, 0.0145f, ink.text, 1);
        label(c, k.main.c_str(), cx, b.y + b.h * 0.71f, 0.0145f, ink.text, 1);
        return;
    }
    const bool word = vhfont::width(k.main, 1.f) >= 1.25f && !(k.code >= VK_F1 && k.code <= VK_F12);
    if (word) label(c, k.main.c_str(), b.x + 0.0030f, low, 0.0130f, ink.text, 0, b.w - 0.0040f);
    else label(c, k.main.c_str(), cx, b.y + b.h / 2, 0.0185f, ink.text, 1);
}
// The mouse from above: its body in one line, the two buttons that follow the body's curve, the wheel with an arrow above and below, two side buttons.
template <class Ink> void drawMouse(const Canvas& c, const std::vector<vhboard::Cap>& parts, Ink&& inkFor) {
    const KeyBox& m = kMousePart;
    const float x = m.x + 0.9f * kMouseW, w = 4.2f * kMouseW, r = 1.9f * kMouseH, rx = r * kAspect, low = m.y + 2.45f * kMouseH, gap = 0.0016f;
    ring(c, x, m.y, w, m.h, r, 0.0018f, kText3);
    for (const vhboard::Cap& k : parts) {
        const CapInk ink = inkFor(k);
        const KeyBox b = boxOf(k);
        if (k.code == vhboard::kLeftButton || k.code == vhboard::kRightButton) {
            const bool left = k.code == vhboard::kLeftButton;
            const float outer = left ? x + gap : x + w - gap, inner = left ? b.x + b.w : b.x, top = m.y + gap * 1.6f, bend = left ? outer + rx : outer - rx;
            float p[32];
            int n = arc(p, bend, top + r, rx, r, left ? 180.f : 360.f, 270.f, 10);
            p[n++] = inner, p[n++] = top, p[n++] = inner, p[n++] = low, p[n++] = outer, p[n++] = low;
            if (ink.fill && c.poly) c.poly(p, n / 2, ink.fill);
            for (int i = 0; i < n / 2; ++i) line(c, p[2 * i], p[2 * i + 1], p[(2 * i + 2) % n], p[(2 * i + 3) % n], ink.thick, ink.line);
        } else {
            const float round = k.code == vhboard::kWheelButton ? b.h / 2 : 0.0055f;
            if (ink.fill) rounded(c, b.x, b.y, b.w, b.h, round, ink.fill);
            if (k.sign) {
                if (ink.thick > 0.003f) ring(c, b.x, b.y, b.w, b.h, round, 0.0022f, ink.line);
                capSign(c, k.sign, b.x + b.w / 2, b.y + b.h / 2, 0.0062f, ink.text);
            } else {
                ring(c, b.x, b.y, b.w, b.h, round, ink.thick, ink.line);
                if (!k.main.empty()) label(c, k.main.c_str(), b.x + b.w / 2, b.y + b.h / 2, 0.0130f, ink.text, 1);
                else for (int i = -1; i <= 1; ++i) line(c, b.x + b.w * 0.32f, b.y + b.h / 2 + static_cast<float>(i) * 0.0056f, b.x + b.w * 0.68f, b.y + b.h / 2 + static_cast<float>(i) * 0.0056f, 0.0014f, ink.text);
            }
        }
    }
}

// ---- which keyboard -----------------------------------------------------------------------------------------------------------------
inline Action pageKeysBoard(const Canvas& c, State& s, const Input& in) {
    using namespace vhboard;
    head(c, T(s, "Which keyboard do you have?"), T(s, "Is yours not among them? Take the one that looks most like it: a key is known by its place."));
    s.sel = std::clamp(s.sel, 0, kBoards - 1);
    if (in.left && s.sel % 3) --s.sel;
    if (in.right && s.sel % 3 < 2) ++s.sel;
    if (in.up && s.sel >= 3) s.sel -= 3;
    if (in.down && s.sel < 3) s.sel += 3;
    const float gap = look::kGap, w = (kR - kL - 2 * gap) / 3, h = 0.250f, y0 = 0.256f;
    for (int b = 0; b < kBoards; ++b) {
        const float x = kL + static_cast<float>(b % 3) * (w + gap), y = y0 + static_cast<float>(b / 3) * (h + gap);
        const bool on = s.sel == b, hot = card(c, in, x, y, w, h, on, on);
        if (hot && in.click) s.sel = b;
        // the letters' block, small: its shape tells ISO from ANSI, the first row the rest
        const float kw = (w - 2 * look::kPad) / 15.f, kh = kw / kAspect * 0.92f, bx = x + look::kPad, by = y + 0.082f, g = 0.0018f;
        const uint32_t ink = on ? kMintDim : kText3;
        for (const Cap& k : capsOf(b)) {
            if (k.x >= 15.f || k.y < 1.f || (k.y > 5.f && k.w < 3.f)) continue;  // the lowest row is the same on all: only its long key
            const float cx = bx + k.x * kw, cy = by + (k.y - 1.35f) * kh, cw = k.w * kw - g * kAspect, ch = k.h * kh - g;
            if (k.corner) {
                const float l = kEnterLeft * kw, mid = cy + kh - g;
                const float p[12] = {cx - l, cy, cx + cw, cy, cx + cw, cy + ch, cx, cy + ch, cx, mid, cx - l, mid};
                outline(c, p, 6, 0.003f, 0.0012f, ink, 1);
            } else {
                ring(c, cx, cy, cw, ch, 0.0036f, 0.0012f, ink);
            }
            if (k.place >= 0x10 && k.place <= 0x15) label(c, k.main.c_str(), cx + cw / 2, cy + ch / 2, 0.0120f, on ? kText : kText2, 1);
        }
        label(c, boardNames[b].name, x + look::kPad, y + 0.044f, look::kBody, kText, 0, w * 0.42f);
        if (b == s.keys.windows) {
            const char* const mark = T(s, "Set in Windows");
            const float mw = textWidth(mark, 0.0155f) + 0.026f;
            const float mx = x + w - (on ? 0.044f : 0.016f) - mw;  // a chip in light letters: the chosen card is too bright for mint on mint
            rounded(c, mx, y + 0.029f, mw, 0.030f, 0.015f, seen(kMint, 0x22));
            label(c, mark, mx + mw / 2, y + 0.044f, 0.0155f, kText, 1);
        } else {
            label(c, boardNames[b].tag, x + w - (on ? 0.048f : 0.022f), y + 0.044f, look::kCaption, on || hot ? kText2 : kQuiet, 2);
        }
    }
    const int go = actions(c, in, s, T(s, "Continue"), false);
    footer(c, {{"\xE2\x86\x90 \xE2\x86\x91 \xE2\x86\x93 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Continue")}, {"Esc", T(s, "Back")}});
    s.keys.board = s.sel;
    if (go > 0) turnTo(s, KEYS);
    else if (go < 0 && s.alone) return CLOSE;
    else if (go < 0) turnTo(s, KEYS_ASK);
    return NONE;
}

// ---- the list -----------------------------------------------------------------------------------------------------------------------
// A name of the menu or of a mod, translated as the menu itself does it: also in capitals ("FORGET") and with other numbers in it.
inline std::string word(const State& s, const std::string& english) {
    if (s.lang == EN || !s.dict || english.empty()) return english;
    const auto find = [&](const std::string& what, std::string& out) {
        const auto it = s.dict->find(what);
        if (it == s.dict->end() || it->second.empty()) return false;
        return out = it->second, true;
    };
    std::string out, form, numbers[16];
    if (find(english, out)) return out;
    if (vhlang::detail::hasLetter(english) && vhlang::detail::noSmallLetters(english)) {
        std::string lower = textcore::lowerLetters(english);
        if (find(lower, out)) return vhlang::detail::capitals(out);
        if (lower[0] >= 'a' && lower[0] <= 'z') lower[0] = static_cast<char>(lower[0] - 'a' + 'A');
        if (find(lower, out)) return vhlang::detail::capitals(out);
    }
    int count = 0, used = 0;
    if (!vhlang::detail::numberForm(english, form, numbers, count, 16) || !find(form, form)) return english;
    for (const char ch : form) out += ch == '#' && used < count ? numbers[used++] : std::string(1, ch);
    return out;
}
inline const char* modName(const State& s, const std::string& id) {
    for (const ModInfo& m : s.mods) if (m.id == id) return m.name.c_str();
    return id.c_str();
}
// Which functions count now: those of the mods that are ticked, of a bundle those of the parts that are on or that the interface needs.
inline void keysNow(State& s) {
    using namespace vhkeyset;
    const std::string needed = " " + vhiface::bundleParts(s.hud.choice) + " ";
    const Func* before = nullptr;
    for (Func& f : s.keys.model.all) {
        if (f.mod.empty()) continue;
        const bool same = before && before->mod == f.mod && before->part == f.part && before->from == f.from;
        const bool then = same && before->on;
        before = &f;
        if (same) { f.on = then; continue; }
        f.on = false;
        for (const ModInfo& m : s.mods) if (m.id == f.mod) f.on = m.on;
        if (!f.on || f.part.empty() || (f.from == ROW && s.keys.model.allRows)) continue;  // the running menu only names rows of parts that run
        const auto it = s.keys.model.parts.find(f.mod);
        f.on = f.mod == "better-life" && needed.find(" " + f.part + " ") != std::string::npos;
        if (it != s.keys.model.parts.end()) for (const Part& p : it->second) if (p.id == f.part) f.on = f.on || p.on;
    }
}
inline int keyTab(const vhkeyset::Func& f) { return f.from == vhkeyset::GAME ? KeyPage::OF_GAME : f.mod.empty() ? KeyPage::OF_MENU : KeyPage::OF_MODS; }
inline std::string keyGroup(const vhkeyset::Func& f) {  // the name of its group for the list, not for the player
    return f.from == vhkeyset::GAME ? "game" : !f.mod.empty() ? "m:" + f.mod + "/" + f.part : f.from == vhkeyset::MENU ? "menu" : "t:" + f.tab;
}
inline std::string groupTitle(const State& s, const vhkeyset::Func& f) {
    using namespace vhkeyset;
    if (f.from == GAME) return s.keys.model.layerName.empty() ? T(s, "Game") : std::string(T(s, "Game")) + " \xC2\xB7 " + s.keys.model.layerName;
    if (!f.mod.empty()) return f.part.empty() ? T(s, modName(s, f.mod)) : std::string(T(s, modName(s, f.mod))) + " \xE2\x80\xBA " + word(s, f.partName);
    if (f.from == MENU) return T(s, "Keys of the menu");
    const size_t cut = f.tab.find(" / ");
    return cut == std::string::npos ? T(s, f.tab.c_str()) : std::string(T(s, f.tab.substr(0, cut).c_str())) + " / " + T(s, f.tab.substr(cut + 3).c_str());
}
inline std::string funcName(const State& s, const vhkeyset::Func& f) {  // "Revive › DOWNED"
    return f.sub.empty() ? word(s, f.name) : std::string(word(s, f.name)) + " \xE2\x80\xBA " + word(s, f.sub);
}
// The lines of the list as the tab, the search, the filter and the open groups want them. The search goes through all tabs, by every word that was
// typed, in the player's language and in English.
inline const std::vector<KeyPage::Line>& keyLines(State& s) {
    using namespace vhkeyset;
    KeyPage& k = s.keys;
    const auto& all = k.model.all;
    uint64_t sum = 1469598103934665603ull;
    for (const Func& f : all) sum = (sum ^ (f.on ? 1u + f.keys.size() : 0u)) * 1099511628211ull;
    std::string of = std::to_string(k.tab) + (k.given ? "g" : "-") + std::to_string(s.lang) + "/" + std::to_string(all.size()) + "/" + std::to_string(sum) + "/" + k.query + "/";
    for (const std::string& id : k.open) of += id + ";";
    if (of == k.linesOf) return k.lines;
    k.linesOf = std::move(of), k.lines.clear();
    std::vector<std::string> words;
    for (const std::string_view w : textcore::cells(k.query, ' ')) if (!w.empty()) words.push_back(textcore::lowerLetters(w));
    if (!words.empty() && (k.hayLang != s.lang || k.hay.size() != all.size())) {
        k.hay.clear(), k.hay.reserve(all.size()), k.hayLang = s.lang;
        for (const Func& f : all) k.hay.push_back(textcore::searchable(funcName(s, f) + "\n" + f.name + " " + f.sub + "\n" + groupTitle(s, f) + "\n" + f.tab + (f.mod.empty() ? std::string() : " " + f.section + " " + word(s, f.section))));
    }
    struct Group { std::string id; std::vector<int> funcs; int keyed = 0; };
    std::vector<Group> groups;
    std::map<std::string, size_t> place;
    std::string last;
    size_t at = 0;
    for (int i = 0; i < static_cast<int>(all.size()); ++i) {
        const Func& f = all[static_cast<size_t>(i)];
        if (!f.on || (words.empty() && keyTab(f) != k.tab) || (k.given && f.keys.empty())) continue;
        if (!std::all_of(words.begin(), words.end(), [&](const std::string& w) { return k.hay[static_cast<size_t>(i)].find(w) != std::string::npos; })) continue;
        if (std::string id = keyGroup(f); groups.empty() || id != last) {
            const auto [it, fresh] = place.emplace(id, groups.size());
            if (fresh) groups.push_back({id, {}, 0});
            at = it->second, last = std::move(id);
        }
        groups[at].funcs.push_back(i), groups[at].keyed += !f.keys.empty();
    }
    std::stable_sort(groups.begin(), groups.end(), [&](const Group& a, const Group& b) { return keyTab(all[static_cast<size_t>(a.funcs[0])]) < keyTab(all[static_cast<size_t>(b.funcs[0])]); });
    for (const Group& g : groups) {
        const bool plain = words.empty() && k.tab == KeyPage::OF_GAME, isOpen = plain || !words.empty() || k.given || k.open.count(g.id);
        if (!plain) k.lines.push_back({KeyPage::Line::GROUP, g.funcs[0], g.id, static_cast<int>(g.funcs.size()), g.keyed, isOpen});
        if (!isOpen) continue;
        std::string section;
        for (const int i : g.funcs) {
            const Func& f = all[static_cast<size_t>(i)];
            const std::string& now = f.section;
            if (now != section && !now.empty() && now != f.partName && (f.mod.empty() || now != modName(s, f.mod))) k.lines.push_back({KeyPage::Line::SECTION, i, {}, 0, 0, true});
            section = now;
            k.lines.push_back({KeyPage::Line::FUNC, i, {}, 0, 0, true});
        }
    }
    return k.lines;
}
inline std::string keyName(const State& s, int code, const std::vector<vhboard::Cap>& caps) {
    if (code == vhkeyset::kUnknownKey) return T(s, "the mod decides");
    std::string out;
    for (const auto& [bit, vk] : {std::pair<int, int>{vhkeyset::WITH_CTRL, VK_CONTROL}, {vhkeyset::WITH_ALT, VK_MENU}, {vhkeyset::WITH_SHIFT, VK_SHIFT}})
        if (code & bit) out += std::string(T(s, vhboard::nameOf(vk, caps).c_str())) + " + ";
    return out + T(s, vhboard::nameOf(vhkeyset::plainKey(code), caps).c_str());
}
inline std::string keyNames(const State& s, const vhkeyset::Func& f, const std::vector<vhboard::Cap>& caps) {
    std::string out;
    for (const int k : f.keys) out += (out.empty() ? "" : ", ") + keyName(s, k, caps);
    return out;
}
inline std::string ownerName(const State& s, const vhkeyset::Func& f) {  // "Horn (Game)"
    using namespace vhkeyset;
    return funcName(s, f) + " (" + (f.from == MENU ? T(s, "Menu") : f.from == GAME ? T(s, "Game") : !f.part.empty() ? std::string(word(s, f.partName)) : groupTitle(s, f)) + ")";
}
// All that lies on a key: for the line under the picture.
inline std::vector<int> onKey(const State& s, int code) {  // with Ctrl, Alt or Shift as well
    std::vector<int> out;
    const auto& all = s.keys.model.all;
    for (int i = 0; i < static_cast<int>(all.size()); ++i) if (all[static_cast<size_t>(i)].on)
        for (const int key : all[static_cast<size_t>(i)].keys) if (key > 0 && vhkeyset::plainKey(key) == code) { out.push_back(i); break; }
    return out;
}
inline const char* builtInName(int code) {  // the menu's own key, which is not in the list as a key of its own
    const vhmenukeys::Act does = vhmenukeys::builtIn(code);
    for (const vhmenukeys::MenuKey& k : vhmenukeys::kMenuKeys) if (does != vhmenukeys::actNone && k.does == does) return k.name;
    return nullptr;
}

// ---- what a click or a key does -------------------------------------------------------------------------------------------------------
inline void keySay(State& s, std::string text, int kind) { s.keys.note = std::move(text), s.keys.noteKind = kind; }
inline void keyGive(State& s, const vhkeyset::Change& change) {  // done at once when nobody is in the way, else asked
    KeyPage& k = s.keys;
    k.change = change;
    if (vhkeyset::look(k.model, k.change)) return void((k.phase = KeyPage::ASKING, k.answer = 2));  // the focus is on "Cancel": Enter twice changes nothing
    vhkeyset::apply(k.model, k.change, false);
    k.phase = KeyPage::LOOKING;
    k.slot = std::clamp(k.slot, 0, std::max(0, static_cast<int>(change.keys.size()) - 1));
}
inline void keyTake(State& s, int code, const std::vector<vhboard::Cap>& caps) {  // the key for the function that waits for one
    KeyPage& k = s.keys;
    if (k.func < 0) return;
    const vhkeyset::Func& f = k.model.all[static_cast<size_t>(k.func)];
    const std::string name = keyName(s, code, caps);
    if (const char* const why = vhkeyset::refusal(k.model, f, code)) return keySay(s, name + ": " + T(s, "not possible") + ", " + T(s, why) + ".", 2);
    const vhkeyset::Change change = vhkeyset::changeTo(k.model, k.func, k.slot, code);
    const bool same = change.keys == f.keys;
    keyGive(s, change);
    if (k.phase != KeyPage::ASKING) keySay(s, same ? std::string(T(s, "It has this key already.")) : funcName(s, f) + ": " + name, same ? 0 : 1);
    if (!same && k.phase != KeyPage::ASKING && f.from == vhkeyset::GAME && vhboard::liesElsewhere(code, caps))
        keySay(s, name + ": " + T(s, "please try it in the game. Whether the layer goes by the letter or by its place on a US keyboard has not been measured."), 2);
}
inline void keyWait(State& s, int func, int slot) {  // the next key is for it
    KeyPage& k = s.keys;
    if (func < 0 || static_cast<size_t>(func) >= k.model.all.size()) return;
    const vhkeyset::Func& f = k.model.all[static_cast<size_t>(func)];
    k.func = func, k.slot = slot, k.zone = 0, k.held = 0, k.head.clear();
    if (f.locked) return k.phase = KeyPage::LOOKING, keySay(s, T(s, f.locked), 2);
    if (const char* const full = vhkeyset::noRoom(k.model, f)) return k.phase = KeyPage::LOOKING, keySay(s, T(s, full), 2);
    k.phase = KeyPage::WAITING, k.note.clear();
}
// A key or a click for the function that waits. A row takes Ctrl, Alt and Shift together with a key: alone they only count as held down, and a click
// on them in the picture holds them, for those who have one hand on the mouse or none on the keyboard.
inline int heldBit(int code) { return code == VK_CONTROL ? vhkeyset::WITH_CTRL : code == VK_MENU ? vhkeyset::WITH_ALT : code == VK_SHIFT ? vhkeyset::WITH_SHIFT : 0; }
inline void keyHit(State& s, int code, int mods, bool inPicture, const std::vector<vhboard::Cap>& caps) {
    KeyPage& k = s.keys;
    if (k.func < 0) return;
    if (k.model.all[static_cast<size_t>(k.func)].from != vhkeyset::ROW) return keyTake(s, code, caps);
    if (const int bit = heldBit(code)) return void(inPicture ? k.held ^= bit : 0);
    if (code == VK_RMENU && !inPicture) return;
    keyTake(s, code > 0 && code < 0x100 ? code | k.held | mods : code, caps);
}
// What a press types into the search: the sign of its key on the board that was chosen.
inline bool keyTypes(State& s, int code, const std::vector<vhboard::Cap>& caps, bool begins) {
    std::string sign;
    for (const vhboard::Cap& cap : caps) if (cap.code == code && cap.main.size() == 2 && cap.sign == 0) sign = textcore::lowerLetters(cap.main);
    const bool letter = (code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9') || !vhmenukeys::typedLetter(sign).empty();
    if (begins && !letter) return false;
    const vhmenukeys::Typed t = vhmenukeys::searchTyped(s.keys.query, code, sign);
    if (t.changed) s.keys.top = 0;
    if (t.ends) s.keys.phase = KeyPage::LOOKING;
    return t.used;
}
inline void keyAnswer(State& s, int answer) {  // 0 swap, 1 both, 2 cancel
    KeyPage& k = s.keys;
    if ((answer == 0 && !k.change.swap) || (answer == 1 && !k.change.share)) return;
    if (answer < 2) vhkeyset::apply(k.model, k.change, answer == 0), keySay(s, T(s, "Changed."), 1);
    else keySay(s, T(s, "Nothing was changed."), 0);
    k.phase = KeyPage::LOOKING;
}
// The next cap from CAP on into a direction, for the pad: the nearest one whose middle lies there.
inline int capBeside(const std::vector<vhboard::Cap>& caps, int cap, int dx, int dy) {
    if (cap < 0 || cap >= static_cast<int>(caps.size())) return 0;
    const auto middle = [&](int i) { const KeyBox b = boxOf(caps[static_cast<size_t>(i)]); return std::pair<float, float>{(b.x + b.w / 2) / kAspect, b.y + b.h / 2}; };
    const auto [x, y] = middle(cap);
    int best = cap;
    float least = 1e9f;
    for (int i = 0; i < static_cast<int>(caps.size()); ++i) {
        const auto [ox, oy] = middle(i);
        const float along = (ox - x) * static_cast<float>(dx) + (oy - y) * static_cast<float>(dy), aside = std::fabs((ox - x) * static_cast<float>(dy)) + std::fabs((oy - y) * static_cast<float>(dx));
        if (i == cap || along < 0.008f) continue;
        if (const float way = along + aside * 2.5f; way < least) least = way, best = i;
    }
    return best;
}

// ---- the big page -------------------------------------------------------------------------------------------------------------------
inline Action pageKeys(const Canvas& c, State& s, const Input& in) {
    using namespace vhkeyset;
    KeyPage& k = s.keys;
    Model& m = k.model;
    keysNow(s);
    std::vector<vhboard::Cap> caps = vhboard::capsOf(k.board, k.codes);
    const std::vector<vhboard::Cap> mouse = vhboard::mouseParts();
    caps.insert(caps.end(), mouse.begin(), mouse.end());
    const bool lateKey = k.phase == KeyPage::WAITING;  // what is pressed in this frame belongs to it, also when it is over at its end

    if (k.linesOf.empty() && k.tab == KeyPage::OF_GAME && m.layer == NO_FILE) k.tab = KeyPage::OF_MENU;  // it begins where there is something

    // ---- the keys that move through the page
    using Line = KeyPage::Line;
    const std::vector<Line>& lines = keyLines(s);  // always that one place: called again it holds the new lines
    const auto total = [&] { return static_cast<int>(lines.size()); };
    const auto lineOf = [&](int func, const std::string& head) {
        for (int i = 0; i < total(); ++i)
            if (const Line& l = lines[static_cast<size_t>(i)]; head.empty() ? l.kind == Line::FUNC && l.func == func : l.kind == Line::GROUP && l.id == head) return i;
        return -1;
    };
    const auto choose = [&](int line) {
        const Line& l = lines[static_cast<size_t>(line)];
        k.func = l.kind == Line::FUNC ? l.func : -1, k.head = l.kind == Line::GROUP ? l.id : std::string(), k.slot = 0;
    };
    const auto toFirst = [&] {  // the first function that is seen, else the first heading
        k.func = -1, k.head.clear(), k.slot = 0, k.top = 0;
        for (int i = 0; i < std::min(total(), kKeyRows); ++i) if (lines[static_cast<size_t>(i)].kind == Line::FUNC) return choose(i);
        if (total()) choose(0);
    };
    const auto intoView = [&] {
        const int at = lineOf(k.func, k.head);
        if (at < 0) return;
        int over = at;  // with the headings right above it
        while (over > 0 && lines[static_cast<size_t>(at)].kind == Line::FUNC && lines[static_cast<size_t>(over) - 1].kind != Line::FUNC) --over;
        k.top = std::clamp(k.top, std::max(0, at - kKeyRows + 1), over);
    };
    const auto toTab = [&](int tab) { k.tab = (tab + 3) % 3, k.query.clear(), k.note.clear(), keyLines(s), toFirst(); };
    const auto toFunc = [&](int func) {  // shows it, wherever it is
        const Func& f = m.all[static_cast<size_t>(func)];
        k.tab = keyTab(f), k.query.clear(), k.note.clear(), k.open.insert(keyGroup(f)), k.func = func, k.head.clear(), k.slot = 0;
        keyLines(s), intoView();
    };
    const auto turn = [&](const std::string& id) {  // a group opens or closes; the focus stays on its heading
        if (k.query.empty() && !k.given && !k.open.erase(id)) k.open.insert(id);
        k.func = -1, k.head = id, k.note.clear(), keyLines(s), intoView();
        const int at = lineOf(-1, id);
        int end = at + 1;  // what was opened is seen, not only its heading at the lower end
        while (at >= 0 && end < total() && lines[static_cast<size_t>(end)].kind != Line::GROUP) ++end;
        if (at >= 0) k.top = std::min(at, std::max(k.top, end - kKeyRows));
    };
    if (lineOf(k.func, k.head) < 0) toFirst();
    const auto func = [&]() -> Func* { return k.func < 0 ? nullptr : &m.all[static_cast<size_t>(k.func)]; };
    const auto slots = [&] {  // the places a key can be put into: those there are, and for the game one more
        const Func* const f = func();
        return !f ? 0 : f->from == GAME ? static_cast<int>(std::min(f->keys.size() + 1, kMostKeys)) : std::max(1, static_cast<int>(f->keys.size()));
    };
    const auto ways = [&] { const Func* const f = func(); return !f ? 0 : f->from == ROW ? 2 : 3; };  // the buttons under it: a row has no key of the factory
    int go = 0;               // -1 back, 1 on
    bool wantsReset = false, wantsNone = false, wantsWait = false, wantsAll = false;
    if (k.phase == KeyPage::WAITING && k.func < 0) k.phase = KeyPage::LOOKING;
    if (k.phase == KeyPage::WAITING) {
        if (in.esc) {
            k.phase = KeyPage::LOOKING, keySay(s, T(s, "Nothing was changed."), 0);
        } else if (in.pad) {
            if (in.left || in.right || in.up || in.down) k.cap = capBeside(caps, k.cap < 0 ? 0 : k.cap, in.right - in.left, in.down - in.up);
            if (k.cap < 0) k.cap = 0;
            if (in.enter) keyHit(s, caps[static_cast<size_t>(k.cap)].code, 0, true, caps);
        } else if (in.key) {
            keyHit(s, in.key, in.mods, false, caps);
        }
    } else if (k.phase == KeyPage::ASKING || k.phase == KeyPage::SURE) {
        const bool sure = k.phase == KeyPage::SURE;
        const auto open = [&](int a) { return a == 2 || (sure ? a == 0 : a == 0 ? k.change.swap : k.change.share); };
        const int step = (in.right || in.down) - (in.left || in.up);
        for (int i = 0; step && i < 3; ++i) if (k.answer = (k.answer + 3 + step) % 3; open(k.answer)) break;
        const int answer = in.esc ? 2 : in.enter || in.space ? k.answer : -1;
        if (answer >= 0 && sure) {
            if (answer == 0) allBack(m), keySay(s, T(s, "All keys are the factory ones again."), 1);
            k.phase = KeyPage::LOOKING;
        } else if (answer >= 0) {
            keyAnswer(s, answer);
        }
    } else if (k.phase == KeyPage::TYPING) {
        k.zone = 3, k.button = 0;
        const std::string before = k.query;
        const bool out = in.up || in.down || (in.pad && (in.enter || in.next)) || in.key == VK_TAB;
        if (in.pad && in.esc) k.query.clear(), k.phase = KeyPage::LOOKING;
        else if (out) k.phase = KeyPage::LOOKING;
        else if (in.key) keyTypes(s, in.key, caps, false);
        else if (in.esc) k.query.clear(), k.phase = KeyPage::LOOKING;
        else if (in.enter) k.phase = KeyPage::LOOKING;
        if (k.query != before) keyLines(s), toFirst();
        if (k.phase == KeyPage::LOOKING) k.zone = 0;
    } else {
        if (in.key == VK_TAB || in.next) k.zone = (k.zone + 1) % 4, k.button = k.zone == 2 ? 2 : 0;
        if (k.zone == 1 && !func()) k.zone = 2, k.button = 2;
        if (k.zone == 0 || k.zone == 3) {
            const int step = in.down - in.up;
            if (k.zone == 3) {
                if (in.down) k.zone = 0;
                k.button = std::clamp(k.button + in.right - in.left, 0, 1);
                if ((in.enter || in.space) && k.button == 0) k.phase = KeyPage::TYPING, k.note.clear();
                else if (in.enter || in.space) k.given = !k.given, keyLines(s), toFirst();
            } else {
                if (step) {
                    int at = lineOf(k.func, k.head) + step;
                    while (at >= 0 && at < total() && lines[static_cast<size_t>(at)].kind == Line::SECTION) at += step;
                    if (at >= 0 && at < total()) choose(at), k.note.clear();
                    else if (at < 0) k.zone = 3, k.button = 0;
                    intoView();
                }
                if (in.right || in.left) toTab(k.tab + in.right - in.left);
                if (in.enter && !k.head.empty()) turn(std::string(k.head));
                else if (in.enter) wantsWait = true;
                if (in.key == VK_DELETE || in.key == VK_BACK) wantsNone = true;
            }
            if (in.key && !in.pad && k.phase == KeyPage::LOOKING && !(in.mods & ~WITH_SHIFT) && keyTypes(s, in.key, caps, true)) k.phase = KeyPage::TYPING, k.zone = 3, k.button = 0, k.note.clear(), keyLines(s), toFirst();
        } else {
            const int most = k.zone == 1 ? slots() + ways() : 3;
            if (in.up || in.down) k.zone = in.up ? (k.zone == 2 && !func() ? 0 : k.zone - 1) : std::min(2, k.zone + 1), k.button = k.zone == 2 ? 2 : 0;
            else k.button = std::clamp(k.button + in.right - in.left, 0, most - 1);
            if ((in.enter || in.space) && k.zone == 1) {
                const int n = slots();
                if (k.button < n) k.slot = k.button, wantsWait = true;
                else (k.button == n ? wantsWait : k.button == n + 1 ? wantsNone : wantsReset) = true;
            } else if (in.enter && k.zone == 2) {
                if (k.button == 1) wantsAll = true;
                else go = k.button == 0 ? -1 : 1;
            }
        }
        if (in.esc && !k.query.empty()) k.query.clear(), keyLines(s), toFirst();  // first out of the search, then out of the page
        else if (in.esc) go = -1;
    }

    // ---- the picture
    head(c, T(s, "Your keys"), T(s, "Click a function, then its key in the picture, or press the real one."));
    const bool asks = k.phase == KeyPage::ASKING || k.phase == KeyPage::SURE;
    const Func* const now = func();
    int hot = -1;
    for (int i = 0; i < static_cast<int>(caps.size()); ++i) if (onCap(in, caps[static_cast<size_t>(i)])) hot = i;
    std::map<int, std::vector<int>> held;  // the functions each key has, for the colours
    for (int i = 0; i < static_cast<int>(m.all.size()); ++i)
        if (const Func& f = m.all[static_cast<size_t>(i)]; f.on)
            for (const int code : f.keys) if (code > 0) held[plainKey(code)].push_back(i);
    std::set<int> doubled;  // two that count at the same time. The game's own share keys on purpose: on foot, in the car, in the air
    for (const auto& [code, all] : held)
        for (size_t a = 0; a < all.size(); ++a)
            for (size_t b = a + 1; b < all.size(); ++b) {
                const Func &x = m.all[static_cast<size_t>(all[a])], &y = m.all[static_cast<size_t>(all[b])];
                if (&x == &y || !clash(x, y) || (x.from == GAME && y.from == GAME)) continue;
                for (const int mine : x.keys) if (plainKey(mine) == code && onKeyOf(x, mine, y)) doubled.insert(code);
            }
    const auto twice = [&](int code) { return doubled.count(plainKey(code)) != 0; };
    const bool rowWaits = k.phase == KeyPage::WAITING && now && now->from == ROW;
    const auto lookOf = [&](const vhboard::Cap& cap) {
        if (rowWaits && heldBit(cap.code)) return (k.held | in.mods) & heldBit(cap.code) ? C_MINE : C_USED;
        if (now && std::any_of(now->keys.begin(), now->keys.end(), [&](int code) { return cap.code && (plainKey(code) == cap.code || (code > 0 && (code & ~0xFFF & heldBit(cap.code)))); })) return C_MINE;
        if (k.phase == KeyPage::WAITING && now && refusal(m, *now, cap.code)) return C_SHUT;
        if (held.count(cap.code)) return twice(cap.code) ? C_TWICE : C_USED;
        return builtInName(cap.code) ? C_USED : cap.code ? C_FREE : C_SHUT;
    };
    const bool cursor = k.phase == KeyPage::WAITING && k.cap >= 0;
    const auto inkFor = [&](int i) { return inkOf(lookOf(caps[static_cast<size_t>(i)]), hot == i && !asks, cursor && k.cap == i); };
    const int keyCount = static_cast<int>(caps.size() - mouse.size());
    {   // the body round the keys
        const float g = 0.0085f, gx = g * kAspect;
        ring(c, kKeyboard.x - gx, kKeyboard.y - g, kKeyboard.w + 2 * gx, kKeyboard.h + 2 * g, 0.016f, 0.0018f, kText3);
    }
    for (int i = 0; i < keyCount; ++i) drawCap(c, caps[static_cast<size_t>(i)], inkFor(i));
    drawMouse(c, mouse, [&](const vhboard::Cap& part) { return inkFor(keyCount + static_cast<int>(&part - mouse.data())); });
    if (hot >= 0 && in.click && !asks) {
        const int code = caps[static_cast<size_t>(hot)].code;
        if (lateKey && k.phase == KeyPage::WAITING) {
            keyHit(s, code, in.mods, true, caps);
        } else if (const std::vector<int> has = onKey(s, code); !has.empty() && !lateKey) {  // to whoever has it, one after the other
            const auto it = std::find(has.begin(), has.end(), k.func);
            const int next = it == has.end() || it + 1 == has.end() ? has.front() : *(it + 1);
            k.phase = KeyPage::LOOKING, k.zone = 0;
            toFunc(next);
        }
    }

    // ---- the list
    {
        const KeyBox& l = kKeyList;
        panel(c, l.x, l.y, l.w, l.h);
        // the tabs
        const std::string tabs[3] = {T(s, "Game") + (m.layer == NO_FILE || m.layerName.empty() ? std::string() : " \xC2\xB7 " + m.layerName), T(s, "Menu"), T(s, "Mods")};
        const float tw = (l.w - 0.012f) / 3.f, ty = l.y + 0.008f, th = 0.038f;
        rounded(c, l.x + 0.006f, ty, l.w - 0.012f, th, look::kRoundRow, kDeep);
        for (int i = 0; i < 3; ++i) {
            const float x = l.x + 0.006f + static_cast<float>(i) * tw;
            const bool on = k.tab == i && k.query.empty(), over = inside(in, x, ty, tw, th) && !asks;
            if (on || over) rounded(c, x, ty, tw, th, look::kRoundRow, on ? kTint : kRaised);
            if (on) ring(c, x, ty, tw, th, look::kRoundRow, 0.0014f, kMintDim);
            label(c, shortened(tabs[i], tw - 0.012f, look::kSmall).c_str(), x + tw / 2, ty + th / 2, look::kSmall, on || over ? kText : kText2, 1);
            if (over && in.click) k.phase = KeyPage::LOOKING, k.zone = 0, toTab(i);
        }
        // the search and the filter
        const char* const only = T(s, "With a key");
        const float sy = l.y + 0.053f, sh = 0.034f, fw = textWidth(only, 0.0155f) + 0.018f, fx = l.x + l.w - 0.006f - fw, sx = l.x + 0.006f, sw = fx - sx - 0.006f;
        const bool typing = k.phase == KeyPage::TYPING, overS = inside(in, sx, sy, sw, sh) && !asks, overF = inside(in, fx, sy, fw, sh) && !asks;
        rounded(c, sx, sy, sw, sh, look::kRoundRow, overS ? kRaised : kDeep);
        ring(c, sx, sy, sw, sh, look::kRoundRow, typing || (k.zone == 3 && k.button == 0 && !asks) ? 0.0022f : 0.0012f, typing || (k.zone == 3 && k.button == 0 && !asks) ? kMint : kLine);
        {
            std::string shown = k.query;
            while (!shown.empty() && textWidth(shown.c_str(), 0.0160f) > sw - 0.034f) {  // its end is what one looks at
                size_t n = 1;
                while (n < shown.size() && (static_cast<unsigned char>(shown[n]) & 0xC0) == 0x80) ++n;
                shown.erase(0, n);
            }
            if (shown.empty() && !typing) label(c, shortened(T(s, "Search: just type"), sw - 0.020f, 0.0160f).c_str(), sx + 0.010f, sy + sh / 2, 0.0160f, kText2, 0);
            else label(c, shown.c_str(), sx + 0.010f, sy + sh / 2, 0.0160f, kText, 0);
            if (typing) c.rect(sx + 0.0112f + textWidth(shown.c_str(), 0.0160f), sy + 0.008f, 0.0011f, sh - 0.016f, kMint);
            const float qx = sx + sw - 0.018f;
            const bool overX = !k.query.empty() && inside(in, qx - 0.002f, sy, 0.018f, sh) && !asks;
            if (!k.query.empty())
                for (const float way : {-1.f, 1.f}) line(c, qx + 0.003f, sy + sh / 2 - way * 0.0055f, qx + 0.003f + 0.011f * kAspect, sy + sh / 2 + way * 0.0055f, 0.0018f, overX ? kText : kText2);
            if (overX && in.click) k.query.clear(), k.phase = KeyPage::LOOKING, keyLines(s), toFirst();
            else if (overS && in.click) k.phase = KeyPage::TYPING, k.zone = 3, k.button = 0, k.note.clear();
        }
        rounded(c, fx, sy, fw, sh, look::kRoundRow, k.given ? kTint : overF ? kRaised : kDeep);
        ring(c, fx, sy, fw, sh, look::kRoundRow, k.zone == 3 && k.button == 1 && !asks ? 0.0022f : 0.0012f, (k.zone == 3 && k.button == 1 && !asks) || k.given ? kMint : kLine);
        label(c, only, fx + fw / 2, sy + sh / 2, 0.0155f, k.given || overF ? kText : kText2, 1);
        if (overF && in.click) k.given = !k.given, k.phase = KeyPage::LOOKING, k.zone = 0, keyLines(s), toFirst();
        // the lines
        if (in.wheel && inside(in, l.x, l.y, l.w, l.h)) k.top -= in.wheel > 0 ? 3 : -3;
        k.top = std::clamp(k.top, 0, std::max(0, total() - kKeyRows));
        const bool long_ = total() > kKeyRows;
        const float y0 = l.y + kKeyTop, rx = l.x + 0.006f, rw = l.w - 0.012f - (long_ ? 0.008f : 0.f);
        int clicked = -1;  // dealt with behind the loop: it changes the lines
        for (int i = k.top; i < std::min(total(), k.top + kKeyRows); ++i) {
            const Line& ln = lines[static_cast<size_t>(i)];
            const Func& f = m.all[static_cast<size_t>(ln.func)];
            const float y = y0 + static_cast<float>(i - k.top) * kKeyRow, mid = y + kKeyRow / 2;
            if (ln.kind == Line::SECTION) {
                label(c, shortened(word(s, f.section), rw - 0.02f, 0.0150f).c_str(), rx + 0.010f, mid + 0.003f, 0.0150f, kMint, 0);
                continue;
            }
            const bool chosen = ln.kind == Line::FUNC ? k.func == ln.func : k.head == ln.id, over = inside(in, rx, y, rw, kKeyRow) && !asks, focus = k.zone == 0 && !asks;
            if (over && in.click) clicked = i;
            if (chosen || over) rounded(c, rx, y + 0.0012f, rw, kKeyRow - 0.0024f, look::kRoundRow, chosen ? kTint : kRaised);
            else if (ln.kind == Line::GROUP) rounded(c, rx, y + 0.0012f, rw, kKeyRow - 0.0024f, look::kRoundRow, kDeep);
            if (chosen) ring(c, rx, y + 0.0012f, rw, kKeyRow - 0.0024f, look::kRoundRow, focus ? vhslate::kFocus : 0.0014f, focus ? kMint : kMintDim);
            if (ln.kind == Line::GROUP) {
                const float ax = rx + 0.013f, a = 0.0050f, ak = a * kAspect;
                if (ln.open) line(c, ax - ak, mid - a / 2, ax, mid + a / 2, 0.0018f, kText2), line(c, ax, mid + a / 2, ax + ak, mid - a / 2, 0.0018f, kText2);
                else line(c, ax - ak / 2, mid - a, ax + ak / 2, mid, 0.0018f, kText2), line(c, ax + ak / 2, mid, ax - ak / 2, mid + a, 0.0018f, kText2);
                const std::string count = ln.keyed && !k.given ? std::to_string(ln.keyed) + " / " + std::to_string(ln.count) : std::to_string(ln.count);
                label(c, count.c_str(), rx + rw - 0.010f, mid, 0.0150f, chosen || over ? kText2 : kQuiet, 2);
                label(c, shortened(groupTitle(s, f), rw - 0.046f - textWidth(count.c_str(), 0.0150f), 0.0170f).c_str(), rx + 0.022f, mid, 0.0170f, kText, 0);
                continue;
            }
            const std::string keys = f.keys.empty() ? std::string(T(s, f.tag == ASKS ? "asks first" : "none")) : keyNames(s, f, caps);
            const std::string shown = shortened(keys, rw * 0.42f, 0.0160f);
            const float kw = textWidth(shown.c_str(), 0.0160f), lab = f.tag == LAB ? textWidth("LAB", 0.0120f) + 0.014f : 0.f, room = rw - 0.030f - kw - lab - (f.changed() ? 0.010f : 0.f);
            const bool bad = std::any_of(f.keys.begin(), f.keys.end(), [&](int code) { return code > 0 && twice(code); });
            label(c, shortened(funcName(s, f), room, 0.0170f).c_str(), rx + 0.010f, mid, 0.0170f, chosen ? kText : f.locked ? kQuiet : kText2, 0);
            label(c, shown.c_str(), rx + rw - 0.010f, mid, 0.0160f, bad ? kAmber : f.keys.empty() ? (chosen || over ? kText2 : kQuiet) : chosen ? kMint : kText, 2);
            if (f.changed()) disc(c, rx + rw - 0.018f - kw, mid, 0.0032f, kMint);  // not saved yet
            if (lab > 0.f) label(c, "LAB", rx + rw - 0.016f - kw - (f.changed() ? 0.010f : 0.f), mid, 0.0120f, kAmber, 2);
        }
        if (clicked >= 0) {
            const Line hit = lines[static_cast<size_t>(clicked)];
            k.phase = KeyPage::LOOKING, k.zone = 0;
            if (hit.kind == Line::GROUP) turn(hit.id);
            else keyWait(s, hit.func, 0);
        }
        if (long_ && total() > kKeyRows) {
            const float bx = l.x + l.w - 0.010f, bh = static_cast<float>(kKeyRows) * kKeyRow, part = static_cast<float>(kKeyRows) / static_cast<float>(total());
            const float knob = std::max(0.020f, bh * part), way = static_cast<float>(k.top) / static_cast<float>(total() - kKeyRows);
            rounded(c, bx, y0, 0.0030f, bh, 0.003f, kDeep);
            rounded(c, bx, y0 + (bh - knob) * std::min(1.f, way), 0.0030f, knob, 0.003f, kText3);
        }
        if (!total())
            para(c, !k.query.empty() ? T(s, "Nothing is called like that.") : k.given ? T(s, "Nothing here has a key.")
                    : k.tab == KeyPage::OF_GAME ? T(s, "No key file of the game's layer was found, or none that we can read. Change these keys in the layer's own settings.") : T(s, "No mod is switched on."),
                 l.x + 0.020f, l.y + 0.128f, l.w - 0.040f, look::kSmall, kText2, 1, 6);
    }

    // ---- what is said about the function, and what can be done with it
    const Func* const f = func();
    const KeyBox& b = kKeyCard;
    panel(c, b.x, b.y, b.w, b.h);
    const float left = b.x + 0.018f, right = b.x + b.w - 0.018f, bh = 0.040f, by = b.y + b.h - bh - 0.014f;
    if (asks) {
        ring(c, b.x, b.y, b.w, b.h, look::kRoundCard, 0.0022f, kAmber);
        const bool sure = k.phase == KeyPage::SURE;
        std::string text;
        if (sure) {
            text = T(s, "Every key that is shown here goes back to what it was from the start: menu, game and mods. The keys you gave to rows stay.");
        } else {
            for (const int o : k.change.others) text += (text.empty() ? "" : ", ") + ownerName(s, m.all[static_cast<size_t>(o)]);
            std::string which;
            for (const int code : k.change.keys)
                for (const int o : k.change.others)
                    if (onKeyOf(m.all[static_cast<size_t>(k.change.func)], code, m.all[static_cast<size_t>(o)]) && which.find(keyName(s, code, caps)) == std::string::npos) which += (which.empty() ? "" : ", ") + keyName(s, code, caps);
            text = which + " " + T(s, "already belongs to:") + " " + shortened(text, (right - left) * 1.55f, look::kSmall);
        }
        label(c, sure ? T(s, "All keys back?") : T(s, "This key is taken"), left, b.y + 0.032f, look::kTitle, kAmber, 0, right - left);
        para(c, text, left, b.y + 0.058f, right - left, look::kSmall, kText, 0, 3);
        const bool takes = k.change.gives > 0;
        const char* const names[3] = {sure ? T(s, "Yes, all of them") : takes ? T(s, "Swap the two") : T(s, "Take it away there"), T(s, "Keep both"), T(s, "Cancel")};
        float x = left;
        for (int i = 0; i < 3; ++i) {
            if (i == 0 ? !sure && !k.change.swap : i == 1 && (sure || !k.change.share)) continue;
            const float w = buttonWidth(names[i], bh, 0.100f);
            if (button(c, in, x, by, w, bh, names[i], SECONDARY, k.answer == i, kSurface)) {
                if (!sure) keyAnswer(s, i);
                else if (k.phase = KeyPage::LOOKING; i == 0) allBack(m), keySay(s, T(s, "All keys are the factory ones again."), 1);
            }
            x += w + 0.012f;
        }
    } else if (f) {
        label(c, shortened(funcName(s, *f), 0.270f, look::kTitle).c_str(), left, b.y + 0.032f, look::kTitle, kText, 0);
        // its keys, a cap each; the menu's built-in one stands before them and cannot be chosen
        float x = right;
        const int n = slots();
        const bool shut = f->locked != nullptr;
        for (int i = n - 1; i >= 0; --i) {
            const bool there = i < static_cast<int>(f->keys.size());
            const std::string text = there ? keyName(s, f->keys[static_cast<size_t>(i)], caps) : f->from == GAME ? "+" : "\xC2\xB7";
            const float w = std::max(0.030f, textWidth(text.c_str(), look::kSmall) + 0.020f), y = b.y + 0.014f, h = 0.036f;
            x -= w;
            if (shut && !there) { x += w; continue; }
            const bool over = inside(in, x, y, w, h) && !shut, mine = k.slot == i && k.phase == KeyPage::WAITING;
            rounded(c, x, y, w, h, look::kRoundRow, mine ? kTint : over ? kLift : there ? kRaised : kDeep);
            if (mine) ring(c, x, y, w, h, look::kRoundRow, 0.0020f, kMint);
            if (k.zone == 1 && k.button == i) focusRing(c, x, y, w, h, look::kRoundRow);
            label(c, text.c_str(), x + w / 2, y + h / 2, look::kSmall, there ? kText : kText2, 1);
            if (over && in.click) keyWait(s, k.func, i);
            x -= 0.009f;
        }
        if (!f->always.empty()) label(c, (std::string(T(s, f->always.c_str())) + "  /").c_str(), x, b.y + 0.032f, look::kSmall, kQuiet, 2);
        // one or two lines: what lies on the key under the pointer, what the page waits for, what came of the last change
        std::string text;
        uint32_t ink = kText2;
        const int pointed = hot >= 0 ? hot : cursor ? k.cap : -1;
        const char* const why = pointed >= 0 && k.phase == KeyPage::WAITING ? refusal(m, *f, caps[static_cast<size_t>(pointed)].code) : nullptr;
        if (pointed >= 0) {
            const int code = caps[static_cast<size_t>(pointed)].code;
            for (const int o : onKey(s, code)) text += (text.empty() ? "" : ", ") + ownerName(s, m.all[static_cast<size_t>(o)]);
            if (const char* const own = builtInName(code); own && text.empty()) text = std::string(T(s, own)) + " (" + T(s, "Menu") + ")";
            text = keyName(s, code, caps) + ": " + (why ? std::string(T(s, "not possible")) + ", " + T(s, why) + "." : text.empty() ? T(s, "not used") : text);
            ink = why ? kAmber : kText;
        } else if (!k.note.empty()) {
            text = k.note, ink = k.noteKind == 1 ? kMint : k.noteKind == 2 ? kAmber : kText2;
        } else if (k.phase == KeyPage::WAITING) {
            text = f->from == ROW ? T(s, "Now press the new key, or click it in the picture, also together with Ctrl, Alt or Shift. Esc cancels.") : T(s, "Now press the new key, or click it in the picture. Esc cancels."), ink = kMint;
            if (k.numLockOff) text += std::string(" ") + T(s, "Num Lock is off: the number pad then types arrows.");
        } else if (f->locked) {
            text = T(s, f->locked);
        } else {
            text = f->from == GAME ? m.layer == VODKA ? s.alone ? T(s, "Counts as soon as you save.") : T(s, "Counts as soon as the setup is saved.") : T(s, "Counts from the next start of the game on.")
                 : f->from == MENU ? f->opens ? T(s, "It opens the menu. One of the two keys always stays: without both it is F4 again.") : T(s, "Only counts while the menu is open. The second key is yours.")
                 : f->from == MOD ? T(s, "Counts as soon as the mod runs.")
                 : f->tag == LAB  ? T(s, "A Lab row: the key only runs it while SETTINGS > Labs is ON and the menu is closed.")
                                  : T(s, "Runs while the menu is closed: a switch turns on or off, a value goes to the next one, a button is pressed.");
        }
        const float ty = b.y + 0.062f;
        const auto two = wrap(text, right - left, look::kSmall);
        para(c, two.size() <= 3 ? text : shortened(text, (right - left) * 2.6f, look::kSmall), left, ty, right - left, look::kSmall, ink, 0, 0);
        // the buttons
        const char* const names[3] = {T(s, "Set a key"), T(s, "No key"), T(s, "Factory key")};
        x = left;
        for (int i = 0; i < ways(); ++i) {
            const float w = buttonWidth(names[i], bh, 0.090f);
            if (button(c, in, x, by, w, bh, names[i], i ? GHOST : SECONDARY, k.zone == 1 && k.button == n + i, kSurface)) (i == 0 ? wantsWait : i == 1 ? wantsNone : wantsReset) = true;
            x += w + 0.010f;
        }
    } else {
        para(c, T(s, "Open a group, or type what you look for: the search goes through the game, the menu and your mods."), left, b.y + 0.030f, right - left, look::kSmall, kText2, 0, 3);
    }

    // ---- what was asked for above
    if (Func* const g = func(); g && !asks && (wantsWait || wantsNone || wantsReset)) {
        if (g->locked) {
            keySay(s, T(s, g->locked), 2);
        } else if (wantsWait) {
            k.slot = std::clamp(k.slot, 0, std::max(0, slots() - 1));
            keyWait(s, k.func, k.slot);
            if (in.pad && k.cap < 0) k.cap = 0;
        } else if (wantsNone) {
            k.phase = KeyPage::LOOKING;
            if (g->keys.empty()) keySay(s, T(s, "It has no key."), 0);
            else if (!g->empties && g->keys.size() == 1) keySay(s, T(s, "The game's layer needs one key here: give it another one instead."), 2);
            else k.slot = std::min(k.slot, static_cast<int>(g->keys.size()) - 1), keyGive(s, changeTo(m, k.func, k.slot, 0)), keySay(s, T(s, "The key is gone."), 1);
        } else {
            k.phase = KeyPage::LOOKING;
            const bool same = g->keys == g->factory;
            keyGive(s, changeBack(m, k.func));
            if (k.phase == KeyPage::LOOKING) keySay(s, same ? T(s, "It is the factory key already.") : T(s, "The factory key is back."), same ? 0 : 1);
        }
        k.zone = wantsWait ? 0 : k.zone;
    }
    const char* const on = s.alone ? T(s, "Save") : T(s, "Continue");
    if (!asks) {
        const float mid = 0.5f;
        const char* const all = T(s, "All keys to factory");
        const float aw = buttonWidth(all, vhslate::kButton, 0.16f);
        if (button(c, in, mid - aw / 2, kActY, aw, vhslate::kButton, all, GHOST, k.zone == 2 && k.button == 1)) wantsAll = true;
        if (k.zone == 2 && k.button == 0) focusRing(c, kL, kActY, 0.125f, vhslate::kButton, vhslate::kButton / 2);
        Input rest = in;
        rest.enter = rest.esc = false;  // both were dealt with above
        if (const int by_ = actions(c, rest, s, on, k.zone == 2 && k.button == 2, false)) go = by_;
        if (wantsAll) k.phase = KeyPage::SURE, k.answer = 2, k.change = {};
    } else {
        Input none = in;
        none.enter = none.esc = none.click = false;
        actions(c, none, s, on, false, false);
    }
    if (k.phase == KeyPage::WAITING && cursor) footer(c, {{"A", T(s, "Set a key")}, {"B", T(s, "Cancel")}});
    else if (k.phase == KeyPage::WAITING) footer(c, {{"Esc", T(s, "Cancel")}});
    else if (asks) footer(c, {{"\xE2\x86\x90 \xE2\x86\x92", T(s, "Navigate")}, {"Enter", T(s, "Select")}, {"Esc", T(s, "Cancel")}});
    else if (k.phase == KeyPage::TYPING) footer(c, {{"\xE2\x86\x93", T(s, "To the list")}, {"Enter", T(s, "Done")}, {"Esc", T(s, "Clear the search")}});
    else footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", T(s, "Navigate")}, {"\xE2\x86\x90 \xE2\x86\x92", T(s, "Tabs")}, {"A-Z", T(s, "Search")}, {"Enter", T(s, k.zone == 0 && k.head.empty() ? "Set a key" : "Select")}, {"Tab", T(s, "Buttons")}, {"Esc", T(s, "Back")}});
    if (!go) return NONE;
    k.phase = KeyPage::LOOKING, k.zone = 0, k.note.clear();
    if (go > 0 && s.alone) return SAVE;
    turnTo(s, go > 0 ? SETTINGS : KEYS_BOARD);
    return NONE;
}
}  // namespace vhlaunchui
