// The licence of VINCO at the first start: its text, the player's answer, when to ask, and the two pages of the window.
// Before the menu can be used the player reads a short notice and accepts the licence or not. Until then the menu and
// the mods stay off and the game is left alone; the menu's key (F4, or the second one) shows the window at any time. The answer is kept with the licence's
// name, its version and the date, so it is asked again only when the licence changes. Nothing is sent anywhere.
//
// No game, no Windows and no file access in here: tests/licencetest.cpp walks through all of it. menu/licence_gate.inc
// runs it. The look and its parts come from the launch screen (launch_ui.h); texts are looked up with T() like there.
// The licence's own text is English in every language: only that text counts.
//
// The licence has changed? Put the new LICENSE.md in here and raise kVersion (or kName): then everybody is asked again.
// The test compares the text with LICENSE.md and holds the pair of text and version together.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "launch_ui.h"

namespace vhlicence {
namespace ui = vhlaunchui;

inline const char* const kName = "PolyForm Noncommercial License";
inline const char* const kVersion = "1.0.0";
inline const char kText[] = R"LICENCE(# Licence of VINCØ

Copyright (c) 2026 BattleOnTheRock

Required Notice: Copyright (c) 2026 BattleOnTheRock (https://github.com/BattleOnTheRock/VINCO)

VINCØ from version 1.0.0 on (code, Lua mods, tables, texts and pictures) is offered under the PolyForm Noncommercial License 1.0.0,
whose text follows unchanged. In short: use it, change it, fork it, share it, free of charge, but not to earn money.
[LICENSE-EXPLAINED.md](LICENSE-EXPLAINED.md) says what that means for VINCØ and gives some permissions beyond it.
Not covered: parts, data and pictures by others, named in [NOTICE.md](NOTICE.md), above all the picture libraries in `thumbs/`, the pictures of them in our galleries, and the tables listed there. They belong to
their makers; this licence gives no rights in them. Also not covered: the name and logo of VINCØ. Versions 0.3.4 to 0.10.0 stay under the MIT licence they came with.

---

# PolyForm Noncommercial License 1.0.0

<https://polyformproject.org/licenses/noncommercial/1.0.0>

## Acceptance

In order to get any license under these terms, you must agree to them as both strict obligations and conditions to all your licenses.

## Copyright License

The licensor grants you a copyright license for the software to do everything you might do with the software that would otherwise infringe the licensor's copyright in it for any permitted purpose.  However, you may only distribute the software according to [Distribution License](#distribution-license) and make changes or new works based on the software according to [Changes and New Works License](#changes-and-new-works-license).

## Distribution License

The licensor grants you an additional copyright license to distribute copies of the software.  Your license to distribute covers distributing the software with changes and new works permitted by [Changes and New Works License](#changes-and-new-works-license).

## Notices

You must ensure that anyone who gets a copy of any part of the software from you also gets a copy of these terms or the URL for them above, as well as copies of any plain-text lines beginning with `Required Notice:` that the licensor provided with the software.  For example:

> Required Notice: Copyright Yoyodyne, Inc. (http://example.com)

## Changes and New Works License

The licensor grants you an additional copyright license to make changes and new works based on the software for any permitted purpose.

## Patent License

The licensor grants you a patent license for the software that covers patent claims the licensor can license, or becomes able to license, that you would infringe by using the software.

## Noncommercial Purposes

Any noncommercial purpose is a permitted purpose.

## Personal Uses

Personal use for research, experiment, and testing for the benefit of public knowledge, personal study, private entertainment, hobby projects, amateur pursuits, or religious observance, without any anticipated commercial application, is use for a permitted purpose.

## Noncommercial Organizations

Use by any charitable organization, educational institution, public research organization, public safety or health organization, environmental protection organization, or government institution is use for a permitted purpose regardless of the source of funding or obligations resulting from the funding.

## Fair Use

You may have "fair use" rights for the software under the law. These terms do not limit them.

## No Other Rights

These terms do not allow you to sublicense or transfer any of your licenses to anyone else, or prevent the licensor from granting licenses to anyone else.  These terms do not imply any other licenses.

## Patent Defense

If you make any written claim that the software infringes or contributes to infringement of any patent, your patent license for the software granted under these terms ends immediately. If your company makes such a claim, your patent license ends immediately for work on behalf of your company.

## Violations

The first time you are notified in writing that you have violated any of these terms, or done anything with the software not covered by your licenses, your licenses can nonetheless continue if you come into full compliance with these terms, and take practical steps to correct past violations, within 32 days of receiving notice.  Otherwise, all your licenses end immediately.

## No Liability

***As far as the law allows, the software comes as is, without any warranty or condition, and the licensor will not be liable to you for any damages arising out of these terms or the use or nature of the software, under any kind of legal claim.***

## Definitions

The **licensor** is the individual or entity offering these terms, and the **software** is the software the licensor makes available under these terms.

**You** refers to the individual or entity agreeing to these terms.

**Your company** is any legal entity, sole proprietorship, or other kind of organization that you work for, plus all organizations that have control over, are under the control of, or are under common control with that organization.  **Control** means ownership of substantially all the assets of an entity, or the power to direct its management and policies by vote, contract, or otherwise.  Control can be direct or indirect.

**Your licenses** are all the licenses granted to you for the software under these terms.

**Use** means anything you do with the software requiring one of your licenses.
)LICENCE";  // LICENSE.md, word for word

// ---- the answer and its file (VINCO_Licence.ini) -----------------------------------------------------------------
enum Answer { NOT_ASKED, ACCEPTED, REFUSED };
struct Kept {
    Answer answer = NOT_ASKED;
    bool changed = false;  // there is an answer, but to another licence or another version of it
    std::string date;
};
inline std::string bare(const std::string& s) {  // without blanks at both ends: people edit such files
    const auto a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
inline Kept fromIni(const std::map<std::string, std::string>& ini, const std::string& name = kName, const std::string& version = kVersion) {
    const auto get = [&](const char* key) {
        const auto it = ini.find(key);
        return it == ini.end() ? std::string() : bare(it->second);
    };
    const std::string word = get("answer");
    Kept k;
    if (word != "accepted" && word != "refused") return k;  // no file, or one that says nothing: ask
    k.date = get("date");
    k.changed = get("licence") != name || get("version") != version;
    if (!k.changed) k.answer = word == "accepted" ? ACCEPTED : REFUSED;
    return k;
}
inline std::string toFile(bool accepted, const std::string& date) {
    return std::string("# VINCO: your answer to the licence. It stays in this file, nothing is sent anywhere.\n") +
           "# Delete the file to be asked again.\n"
           "answer=" + (accepted ? "accepted" : "refused") + "\nlicence=" + kName + "\nversion=" + kVersion + "\ndate=" + date + "\n";
}

// ---- when the window is up, and when the menu may start -----------------------------------------------------------
enum Act { NOTHING, ACCEPT, REFUSE, CLOSE, LANGUAGE };  // what the player did in the window
class Gate {
public:
    // AT_START: the game shows its start screen, nobody plays yet. TEST_RUN: nobody is at the keyboard, nothing is asked.
    void begin(const Kept& kept, bool testRun, bool atStart) {
        changed_ = kept.changed, atStart_ = atStart;
        open_ = testRun || kept.answer == ACCEPTED;
        why_ = testRun ? "a test run, nothing is asked" : open_ ? "accepted" : kept.answer == REFUSED ? "not accepted at an earlier start" : changed_ ? "the licence has changed" : "not asked yet";
        window_ = !open_ && atStart && kept.answer == NOT_ASKED;  // never by itself over a game that is being played
    }
    // Once a round. KEY: the menu's key went down.
    void round(bool atStart, bool key) {
        if (open_) return;
        if (window_ && atStart_ && !atStart) window_ = false, why_ = "the game went on by itself";  // the player must have the controls then
        else if (key) window_ = !window_, why_ = window_ ? "the menu key" : "closed with the menu key";
        atStart_ = atStart;
    }
    void given(Act act) {
        if (open_ || !window_) return;
        if (act == ACCEPT) open_ = true, window_ = false, why_ = "accepted";
        else if (act == REFUSE) window_ = false, why_ = "not accepted";
        else if (act == CLOSE) window_ = false, why_ = "closed without an answer";
    }
    bool open() const { return open_; }        // the menu and the mods may run
    bool window() const { return window_; }    // the window is to be drawn, and the game gets no input
    bool changed() const { return changed_; }
    const char* why() const { return why_; }

private:
    bool open_ = false, window_ = false, changed_ = false, atStart_ = false;
    const char* why_ = "not asked yet";
};

// ---- the licence's text as lines that fit ---------------------------------------------------------------------------
enum Style { BODY, TITLE, HEADING, QUOTE, RULE, GAP };
struct Line {
    std::string text;
    Style style = BODY;
};
constexpr float kTextSize = 0.0190f, kRow = 0.0272f;  // every line takes one row, so the text can be moved line by line
constexpr int kRows = 21;                             // rows in the frame
constexpr float kTextX = ui::kL + 0.030f, kTextW = ui::kR - ui::kL - 0.080f, kQuoteIn = 0.022f;
inline float sizeOf(Style s) { return s == TITLE ? 0.0250f : s == HEADING ? 0.0215f : kTextSize; }

// Words into lines of at most WIDTH; a word that is wider than a line is broken.
inline std::vector<std::string> fitted(const std::string& text, float width, float size) {
    std::vector<std::string> out;
    std::string line;
    const auto fits = [&](const std::string& s) { return ui::textWidth(s.c_str(), size) <= width; };
    for (size_t at = 0; at < text.size();) {
        if (text[at] == ' ') { ++at; continue; }
        const size_t end = std::min(text.find(' ', at), text.size());
        std::string word = text.substr(at, end - at);
        at = end;
        if (!line.empty() && fits(line + " " + word)) { line += " " + word; continue; }
        if (!line.empty()) out.push_back(std::move(line)), line.clear();
        while (!fits(word)) {
            size_t n = 0;
            for (const char* p = word.c_str(); *p;) {
                ui::nextChar(p);
                const size_t to = static_cast<size_t>(p - word.c_str());
                if (n && !fits(word.substr(0, to))) break;
                n = to;  // at least one character, or this would never end
            }
            if (n >= word.size()) break;
            out.push_back(word.substr(0, n));
            word.erase(0, n);
        }
        line = std::move(word);
    }
    if (!line.empty()) out.push_back(std::move(line));
    return out;
}
// A line of LICENSE.md without its marks: [words](place) and <address> keep the words, stars and backticks go.
inline std::string withoutMarks(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const char ch = s[i];
        if (ch == '*' || ch == '`' || ch == '<' || ch == '>') continue;
        if (ch == '[') {
            const size_t mid = s.find("](", i), end = mid == std::string::npos ? mid : s.find(')', mid);
            if (end != std::string::npos) {
                out += withoutMarks(s.substr(i + 1, mid - i - 1));
                i = end;
                continue;
            }
        }
        out += ch;
    }
    return out;
}
inline std::vector<Line> laidOut(const std::string& markdown) {
    std::vector<Line> out;
    std::string open;  // the paragraph that is being read: its lines are one text
    const auto put = [&](const std::string& text, Style style) {
        if (!out.empty() && out.back().style != GAP) out.push_back({"", GAP});
        const float width = style == QUOTE ? kTextW - kQuoteIn : kTextW;
        for (auto& l : fitted(withoutMarks(text), width, sizeOf(style))) out.push_back({std::move(l), style});
    };
    const auto close = [&] {
        if (!open.empty()) put(open, BODY), open.clear();
    };
    for (size_t at = 0; at <= markdown.size();) {
        const size_t end = std::min(markdown.find('\n', at), markdown.size());
        std::string line = bare(markdown.substr(at, end - at));
        at = end + 1;
        if (line.empty()) {
            close();
        } else if (line == "---") {
            close();
            if (!out.empty()) out.push_back({"", GAP});
            out.push_back({"", RULE});
        } else if (line[0] == '#') {
            close();
            const size_t marks = line.find_first_not_of('#');
            if (marks != std::string::npos) put(bare(line.substr(marks)), marks == 1 ? TITLE : HEADING);
        } else if (line.rfind("> ", 0) == 0) {
            close(), put(line.substr(2), QUOTE);
        } else {
            open += (open.empty() ? "" : " ") + line;
        }
    }
    close();
    return out;
}
inline const std::vector<Line>& lines() {
    static const std::vector<Line> all = laidOut(kText);
    return all;
}

// ---- the window -----------------------------------------------------------------------------------------------------
struct Input : ui::Input {
    int wheel = 0;  // notches, up is positive
    bool held = false;  // the left button is down
    bool pageUp = false, pageDown = false, home = false, end = false;
};
// The menu has two keys that open it: F4, and one the player chooses, B at first, for keyboards without F keys. Both show the
// window too: somebody without F4 would never get in otherwise. INI is VINCO_Keys.ini, read like the menu reads it
// (readSecondKeys in platform_pages.inc: name=virtual key code, 0 = none).
inline int secondMenuKey(const std::map<std::string, std::string>& ini) {
    const auto it = ini.find("Open / close menu");
    const int vk = it == ini.end() ? 'B' : std::atoi(it->second.c_str());
    return vk >= 0 && vk < 256 ? vk : 'B';
}
// The texts name F4. KEYS is what stands there for this player: "F4 / B".
inline std::string withKeys(std::string text, const std::string& keys) {
    if (const size_t at = text.find("F4"); at != std::string::npos) text.replace(at, 2, keys);
    return text;
}

enum Page { NOTICE, TEXT };
struct View {
    int page = NOTICE;
    int sel = 1;  // the button the keyboard is on: 0 to 2 from the left. Never on "accept" by itself
    int top = 0;  // first line of the text in the frame
    bool changed = false;
    bool drags = false;  // the bar beside the text is being moved
    std::string keys = "F4";  // what shows the window again, withKeys()
};
constexpr float kQuiet = 0.6f;  // seconds a new window takes no input: a click meant for the game is no answer
inline int lastTop() { return std::max(0, static_cast<int>(lines().size()) - kRows); }

// Three buttons in the action row. Returns the one that was used, or -1. The third is the one mint button.
inline int buttons(const ui::Canvas& c, View& v, const Input& in, const char* const (&text)[3]) {
    if (in.left) --v.sel;
    if (in.right) ++v.sel;
    v.sel = std::clamp(v.sel, 0, 2);
    float w[3];
    for (int i = 0; i < 3; ++i) w[i] = ui::buttonWidth(text[i], vhslate::kButton, 0.125f);
    const float left = ui::kL + w[0], right = ui::kR - w[2];
    const float x[3] = {ui::kL, (left + right - w[1]) / 2, right};
    int used = in.enter || in.space ? v.sel : -1;
    for (int i = 0; i < 3; ++i)
        if (ui::button(c, in, x[i], ui::kActY, w[i], vhslate::kButton, text[i], i == 2 ? ui::PRIMARY : ui::SECONDARY, v.sel == i)) used = i;
    return used;
}
inline float centred(const ui::Canvas& c, const char* text, float y, float width, float size, uint32_t rgba) {
    for (const auto& l : fitted(text, width, size)) {
        c.text(l.c_str(), 0.5f, y, size, rgba, 1);
        y += size * 1.42f;
    }
    return y;
}

inline Act pageNotice(const ui::Canvas& c, const ui::State& s, View& v, const Input& in) {
    ui::head(c, ui::T(s, "The licence of VINC\xC3\x98"), nullptr);
    if (v.changed) ui::note(c, ui::T(s, "The licence has changed since your last answer. Please read it again."), 0.5f, 0.200f, ui::kAmber, 0.80f);
    const float y = 0.248f, h = 0.462f, w = 0.63f;
    ui::panel(c, ui::kL, y, ui::kR - ui::kL, h);
    ui::label(c, ui::T(s, "Free to use, not for sale."), 0.5f, y + 0.066f, 0.0370f, ui::kMint, 1, 0.66f);
    float at = centred(c, ui::T(s, "By downloading or using VINC\xC3\x98 you accept the licence: no commercial use, neither of all of it nor of parts. This includes servers "
                                   "that sell anything. If you do not agree, please do not download or use it."),
                       y + 0.118f, w, 0.0240f, ui::kText) + 0.018f;
    ui::label(c, (std::string(kName) + " " + kVersion).c_str(), 0.5f, at + 0.010f, 0.0185f, ui::kText2, 1, w);
    at += 0.044f;
    c.rect(ui::kL + 0.014f, at, ui::kR - ui::kL - 0.028f, vhslate::kHair, ui::kLine);
    centred(c, withKeys(ui::T(s, "If you do not accept, the menu and the mods stay off and your game goes on as usual. F4 shows this window again."), v.keys).c_str(), at + 0.024f, w, 0.0205f, ui::kText2);
    ui::note(c, ui::T(s, "Your answer is kept in a file beside the menu. Nothing is sent anywhere."), 0.5f, y + h - 0.040f, ui::kText2, 0.68f);
    const char* const row[3] = {ui::T(s, "Do not accept"), ui::T(s, "Read the licence"), ui::T(s, "I have read and accept the licence")};
    const int used = buttons(c, v, in, row);
    ui::footer(c, {{"\xE2\x86\x90 \xE2\x86\x92", ui::T(s, "Navigate")}, {"\xE2\x86\x91 \xE2\x86\x93", ui::T(s, "Language")}, {"Enter", ui::T(s, "Select")}, {"Esc", ui::T(s, "Close")}});
    if (used == 1) v.page = TEXT, v.sel = 0, v.top = 0, v.drags = false;
    return used == 0 ? REFUSE : used == 2 ? ACCEPT : in.esc ? CLOSE : NOTHING;
}

inline Act pageText(const ui::Canvas& c, const ui::State& s, View& v, const Input& in) {
    ui::label(c, (std::string(kName) + " " + kVersion).c_str(), 0.5f, 0.110f, 0.0270f, ui::kText, 1, 0.84f);
    ui::label(c, ui::T(s, "The text is in English in every language: only this version counts. The same text lies beside the menu as LICENSE.md."), 0.5f, 0.145f, 0.0165f,
              ui::kText2, 1, 0.84f);
    const float y = 0.168f, h = kRows * kRow + 0.022f, y0 = y + 0.011f;
    ui::panel(c, ui::kL, y, ui::kR - ui::kL, h);
    // where the text stands
    const int most = lastTop(), all = static_cast<int>(lines().size());
    if (in.down) ++v.top;
    if (in.up) --v.top;
    if (in.pageDown) v.top += kRows - 1;
    if (in.pageUp) v.top -= kRows - 1;
    if (in.home) v.top = 0;
    if (in.end) v.top = most;
    v.top = std::clamp(v.top - 3 * std::clamp(in.wheel, -100, 100), 0, most);
    const float bx = ui::kR - 0.020f, bw = 0.0050f, bar = h - 0.022f, thumb = bar * kRows / std::max(all, kRows);
    if (in.click && ui::inside(in, bx - 0.010f, y0, bw + 0.020f, bar)) v.drags = true;
    if (!in.held && !in.click) v.drags = false;
    if (v.drags && in.mouse && bar > thumb) v.top = std::clamp(static_cast<int>((in.my - y0 - thumb / 2) / (bar - thumb) * most + 0.5f), 0, most);
    ui::box(c, bx, y0, bw, bar, 0.002f, ui::kLine);
    ui::box(c, bx, y0 + (most ? (bar - thumb) * v.top / most : 0.f), bw, thumb, 0.002f, v.drags || ui::inside(in, bx - 0.010f, y0, bw + 0.020f, bar) ? ui::kMint : ui::kText3);
    for (int i = 0; i < kRows && v.top + i < all; ++i) {
        const Line& l = lines()[static_cast<size_t>(v.top + i)];
        const float mid = y0 + (i + 0.5f) * kRow;
        if (l.style == RULE) c.rect(kTextX, mid, kTextW, vhslate::kHair, ui::kLineHot);
        else if (l.style != GAP) ui::label(c, l.text.c_str(), kTextX + (l.style == QUOTE ? kQuoteIn : 0.f), mid, sizeOf(l.style), l.style == BODY || l.style == QUOTE ? ui::kText : ui::kMint);
    }
    const char* const row[3] = {ui::T(s, "Back"), ui::T(s, "Do not accept"), ui::T(s, "I have read and accept the licence")};
    const int used = buttons(c, v, in, row);
    ui::footer(c, {{"\xE2\x86\x91 \xE2\x86\x93", ui::T(s, "Scroll")}, {"\xE2\x86\x90 \xE2\x86\x92", ui::T(s, "Navigate")}, {"Enter", ui::T(s, "Select")}, {"Esc", ui::T(s, "Back")}});
    if (used == 0 || (used < 0 && in.esc)) v.page = NOTICE, v.sel = 1, v.drags = false;
    return used == 1 ? REFUSE : used == 2 ? ACCEPT : NOTHING;
}

// One frame of the window: draws it and says what the player did. S holds the language and its table; S.t counts the
// seconds since the window came up.
inline Act frame(const ui::Canvas& c, ui::State& s, View& v, const Input& real) {
    Input in = real;
    if (s.t < kQuiet) {
        in = Input{};
        in.mouse = real.mouse, in.mx = real.mx, in.my = real.my;
    }
    s.page = ui::HOME;  // the top bar without the assistant's steps, and the coast behind the notice
    if (v.page == TEXT) c.rect(0.f, 0.f, 1.f, 1.f, ui::kBg);
    else ui::background(c, s);
    const int before = s.lang;
    ui::topBar(c, s, in);
    if (v.page == NOTICE && s.lang == before && (in.up || in.down)) {
        const size_t all = s.tongues.size();
        s.lang = s.tongues[(static_cast<size_t>(ui::tongueAt(s)) + (in.down ? 1 : all - 1)) % all].lang;
    }
    // A click on a language draws this frame in the old words still: the new table is loaded by whoever is told.
    const int now = s.lang;
    s.lang = before;
    const Act act = v.page == TEXT ? pageText(c, s, v, in) : pageNotice(c, s, v, in);
    s.lang = now;
    ui::pointer(c, in);
    return act != NOTHING ? act : now != before ? LANGUAGE : NOTHING;
}

// The language before anybody has chosen one: the one Windows speaks, if the menu speaks it. ID is a LANGID.
inline int languageOf(unsigned id) { return (id & 0x3FF) == 0x07 ? ui::DE : (id & 0x3FF) == 0x0A ? ui::ES : ui::EN; }

inline const char* const kOff = "VINC\xC3\x98 is off until you accept its licence. F4 shows it.";
inline const char* const kNotKept = "VINC\xC3\x98: your answer could not be saved, so the licence is shown again at the next start.";
}  // namespace vhlicence
