// The licence window without the game: when it comes up, both answers, a changed licence, a test run, every button by
// keyboard and by mouse, the three languages, the text of the licence, and the file with the answer on a folder of its own.
// The argument is the source folder (lang/, LICENSE.md). What it cannot see: the game and the real overlay.
#include "../menu/launch_files.h"
#include "../menu/lang.h"
#include "../menu/licence_gate.h"
#include "../menu/util/windows_help.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/temp_folder.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <iterator>
#include <memory>
#include <set>
#include <sstream>
#include <utility>

namespace lic = vhlicence;
namespace ui = vhlaunchui;
namespace files = vhlaunchfiles;
namespace fs = std::filesystem;
using lic::Input;

// ---- a canvas that records ----------------------------------------------------------------------------------------
struct Drawn { std::string text; float left, right, y, size; uint32_t rgba; };
struct Box { float x, y, w, h; uint32_t rgba; };
static std::vector<Drawn> g_texts;
static std::vector<Box> g_boxes;
static int g_cuts = 0, g_outside = 0;
static std::string g_firstOutside;
static void cRect(float x, float y, float w, float h, uint32_t rgba) { g_boxes.push_back({x, y, w, h, rgba}); }
static void cPoly(const float* xy, int n, uint32_t rgba) {
    float x0 = 9, y0 = 9, x1 = -9, y1 = -9;
    for (int i = 0; i < n; ++i) x0 = std::min(x0, xy[2 * i]), x1 = std::max(x1, xy[2 * i]), y0 = std::min(y0, xy[2 * i + 1]), y1 = std::max(y1, xy[2 * i + 1]);
    g_boxes.push_back({x0, y0, x1 - x0, y1 - y0, rgba});
}
static void cImage(int, float, float, float, float, float) {}
static void cText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    const float w = ui::textWidth(utf8, size), left = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
    g_texts.push_back({utf8, left, left + w, y, size, rgba});
    if ((left < 0.004f || left + w > 0.996f || y < 0.f || y + size * 1.33f > 1.f) && !g_outside++) g_firstOutside = utf8;
}
static const ui::Canvas kCanvas{cRect, cPoly, cText, cImage, false, &g_cuts};

struct Window {
    ui::State s;
    lic::View v;
    explicit Window(int lang = ui::EN, const std::map<std::string, std::string>* dict = nullptr) { s.lang = lang, s.dict = dict, s.version = "1.0", s.t = 5.f; }
    lic::Act run(const Input& in = Input{}) {
        g_texts.clear(), g_boxes.clear();
        return lic::frame(kCanvas, s, v, in);
    }
    lic::Act key(bool ui::Input::* k, int times = 1) {
        lic::Act a = lic::NOTHING;
        for (int i = 0; i < times; ++i) {
            Input in;
            in.*k = true;
            a = run(in);
        }
        return a;
    }
    lic::Act own(bool Input::* k) {
        Input in;
        in.*k = true;
        return run(in);
    }
    lic::Act click(float x, float y) {
        Input in;
        in.mouse = in.click = in.held = true, in.mx = x, in.my = y;
        return run(in);
    }
    lic::Act click(const std::string& text) {  // on the middle of a text that is drawn
        run();
        for (const auto& t : g_texts)
            if (t.text == text) return click((t.left + t.right) / 2, t.y + ui::kCapMid * t.size);
        check("there is something to click: " + text, false);
        return lic::NOTHING;
    }
    bool shows(const std::string& part) {
        run();
        return std::any_of(g_texts.begin(), g_texts.end(), [&](const Drawn& t) { return t.text.find(part) != std::string::npos; });
    }
};
static std::string readAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::string s(std::istreambuf_iterator<char>(in), {});
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}
static lic::Kept kept(lic::Answer a, bool changed = false) {
    lic::Kept k;
    k.answer = a, k.changed = changed;
    return k;
}
static const char* const kYes = "I have read and accept the licence";
static const char* const kNo = "Do not accept";
static const char* const kRead = "Read the licence";

// ---- when it asks ---------------------------------------------------------------------------------------------------
static void gate() {
    {
        lic::Gate g;
        check("before anything is known the menu is off and no window is up", !g.open() && !g.window());
        g.begin(kept(lic::NOT_ASKED), false, true);
        check("first start: the window is up over the start screen, the menu is off", g.window() && !g.open());
        g.round(true, false);
        check("... and stays up while nobody answers", g.window() && !g.open());
        g.given(lic::NOTHING), g.given(lic::LANGUAGE);
        check("... another language is no answer", g.window() && !g.open());
        g.given(lic::ACCEPT);
        check("accepted: the menu runs in this very start, the window goes", g.open() && !g.window());
        g.round(true, true);
        g.given(lic::REFUSE);
        check("... the menu key belongs to the menu from then on, and nothing takes the yes back", g.open() && !g.window());
    }
    {
        lic::Gate g;
        g.begin(kept(lic::NOT_ASKED), false, true);
        g.given(lic::REFUSE);
        check("not accepted: window gone, menu off", !g.open() && !g.window());
        for (int i = 0; i < 1000; ++i) g.round(i < 500, false);
        check("... it stays away by itself, also when the game goes on", !g.open() && !g.window());
        g.round(false, true);
        check("... the menu key shows it again, in the middle of the game", g.window() && !g.open());
        g.round(false, false);
        check("... and there it stays until it is answered", g.window());
        g.round(false, true);
        check("... the same key closes it", !g.window() && !g.open());
        g.round(false, true);
        g.given(lic::ACCEPT);
        check("... accepted there: the menu runs without a restart", g.open() && !g.window());
    }
    {
        lic::Gate g;
        g.begin(kept(lic::NOT_ASKED), false, true);
        g.given(lic::CLOSE);
        check("closed without an answer: menu off", !g.open() && !g.window());
        g.given(lic::ACCEPT);
        check("... an answer counts only while the window is up", !g.open());
        g.round(true, true);
        check("... the menu key works over the start screen as well", g.window());
        g.round(false, false);
        check("the game goes on by itself: the window makes room, the menu stays off", !g.window() && !g.open());
    }
    {
        lic::Gate g;
        g.begin(kept(lic::ACCEPTED), false, true);
        check("accepted at an earlier start: no window, the menu runs", g.open() && !g.window());
        lic::Gate r;
        r.begin(kept(lic::REFUSED), false, true);
        check("not accepted at an earlier start: no window by itself, the menu stays off", !r.open() && !r.window());
        r.round(true, true);
        check("... the menu key shows it", r.window());
        lic::Gate c;
        c.begin(kept(lic::NOT_ASKED, true), false, true);
        check("the licence has changed: asked again, and the window says why", !c.open() && c.window() && c.changed());
        lic::Gate m;
        m.begin(kept(lic::NOT_ASKED), false, false);
        check("the menu comes into a game that is being played: no window over it, but the key shows it", !m.open() && !m.window());
        m.round(false, true);
        check("... it does", m.window());
    }
    for (const lic::Kept& k : {kept(lic::NOT_ASKED), kept(lic::REFUSED), kept(lic::NOT_ASKED, true), kept(lic::ACCEPTED)})
        for (const bool atStart : {true, false}) {
            lic::Gate g;
            g.begin(k, true, atStart);
            bool stopped = !g.open() || g.window();
            for (int i = 0; i < 100; ++i) g.round(i < 50 && atStart, i % 7 == 0), stopped = stopped || !g.open() || g.window();
            check("a test run is never stopped, whatever the file says", !stopped);
        }
}

// ---- the answer's file ------------------------------------------------------------------------------------------------
static void file() {
    vtest::TempFolder folder("licencetest");
    const fs::path p = folder.path() / "VINCO_Licence.ini";
    check("no file: not asked yet, and not \"changed\"", lic::fromIni(files::readIni(p)).answer == lic::NOT_ASKED && !lic::fromIni(files::readIni(p)).changed);
    check("a yes is written", files::writeWhole(p, lic::toFile(true, "2026-12-23")));
    auto k = lic::fromIni(files::readIni(p));
    check("... and read back with its date", k.answer == lic::ACCEPTED && !k.changed && k.date == "2026-12-23");
    const std::string text = folder.read("VINCO_Licence.ini");
    check("the file holds the licence's name, its version and the date",
          text.find("licence=PolyForm Noncommercial License\n") != std::string::npos && text.find("version=1.0.0\n") != std::string::npos && text.find("date=2026-12-23\n") != std::string::npos, text);
    check("a no is written over it", files::writeWhole(p, lic::toFile(false, "2026-12-24")));
    k = lic::fromIni(files::readIni(p));
    check("... and read back", k.answer == lic::REFUSED && !k.changed && k.date == "2026-12-24");
    check("no second file is left behind", std::distance(fs::directory_iterator(folder.path()), fs::directory_iterator()) == 1);

    files::writeWhole(p, lic::toFile(true, "2026-12-23"));
    const auto ini = files::readIni(p);
    k = lic::fromIni(ini, lic::kName, "1.0.1");
    check("another version: the yes no longer counts, and the window says that it has changed", k.answer == lic::NOT_ASKED && k.changed);
    k = lic::fromIni(ini, "Another License", lic::kVersion);
    check("another licence: the same", k.answer == lic::NOT_ASKED && k.changed);
    files::writeWhole(p, lic::toFile(false, "2026-12-23"));
    k = lic::fromIni(files::readIni(p), lic::kName, "2.0.0");
    check("a no to the old version is no answer to the new one either", k.answer == lic::NOT_ASKED && k.changed);

    folder.put("VINCO_Licence.ini", "\xEF\xBB\xBF# mine\r\nanswer= accepted \r\nlicence=PolyForm Noncommercial License\r\nversion=1.0.0 \r\n");
    check("a file saved with a Windows editor is read", lic::fromIni(files::readIni(p)).answer == lic::ACCEPTED);
    for (const char* bad : {"", "accepted", "answer=\n", "answer=yes\nlicence=PolyForm Noncommercial License\nversion=1.0.0\n", "\0\0\xFF\xFE", "answer=ACCEPTED"}) {
        folder.put("VINCO_Licence.ini", bad);
        const auto b = lic::fromIni(files::readIni(p));
        check("a file that says nothing clear is no yes", b.answer == lic::NOT_ASKED && !b.changed, bad);
    }
    folder.put("VINCO_Licence.ini", "answer=accepted\n");
    check("a yes without the licence's name is none", lic::fromIni(files::readIni(p)).answer == lic::NOT_ASKED);
    check("a folder that is not there: the answer cannot be kept, and that is said", !files::writeWhole(folder.path() / "gone" / "VINCO_Licence.ini", lic::toFile(true, "2026-12-23")));
}

// ---- the window by keyboard and by mouse -------------------------------------------------------------------------------
static void keyboard() {
    Window w;
    check("the notice shows title, short notice, licence and version, and the three buttons",
          w.shows("The licence of VINC\xC3\x98") && w.shows("Free to use, not for sale.") && w.shows("no commercial use") && w.shows("PolyForm Noncommercial License 1.0.0") && w.shows(kRead) && w.shows(kYes) &&
              w.shows(kNo));
    check("... and that a no costs nothing and nothing is sent", w.shows("your game goes on as usual") && w.shows("Nothing is sent anywhere."));
    check("no steps of the assistant in the top bar", !w.shows("Step"));
    check("Enter by itself reads the licence, it never accepts", w.key(&ui::Input::enter) == lic::NOTHING && w.v.page == lic::TEXT);
    check("... and once more goes back", w.key(&ui::Input::enter) == lic::NOTHING && w.v.page == lic::NOTICE);
    lic::Act any = lic::NOTHING;
    for (int i = 0; i < 40; ++i) any = std::max(any, w.key(&ui::Input::enter));
    check("hammering Enter answers nothing", any == lic::NOTHING);
    w.v.page = lic::NOTICE, w.v.sel = 1;
    w.key(&ui::Input::right);
    check("right and Enter accept", w.key(&ui::Input::enter) == lic::ACCEPT);
    check("Space does the same", w.key(&ui::Input::space) == lic::ACCEPT);
    w.key(&ui::Input::left, 9);
    check("left and Enter do not accept", w.key(&ui::Input::enter) == lic::REFUSE && w.v.sel == 0);
    check("Esc closes the notice without an answer", w.key(&ui::Input::esc) == lic::CLOSE);
    w.v.sel = 1;
    w.key(&ui::Input::enter);
    check("Esc on the text goes back, it does not close", w.key(&ui::Input::esc) == lic::NOTHING && w.v.page == lic::NOTICE);
    w.key(&ui::Input::enter);
    w.key(&ui::Input::right);
    check("on the text: right and Enter do not accept", w.key(&ui::Input::enter) == lic::REFUSE);
    w.key(&ui::Input::right);
    check("on the text: right again and Enter accept", w.key(&ui::Input::enter) == lic::ACCEPT);

    Window l;
    check("down changes the language", l.key(&ui::Input::down) == lic::LANGUAGE && l.s.lang == ui::DE);
    check("... again", l.key(&ui::Input::down) == lic::LANGUAGE && l.s.lang == ui::ES);
    check("... and round", l.key(&ui::Input::down) == lic::LANGUAGE && l.s.lang == ui::EN);
    check("up goes the other way", l.key(&ui::Input::up) == lic::LANGUAGE && l.s.lang == ui::ES);

    Window q;
    q.s.t = 0.2f, q.v.sel = 2;
    check("in its first moment the window takes no key", q.key(&ui::Input::enter) == lic::NOTHING && q.key(&ui::Input::esc) == lic::NOTHING && q.v.page == lic::NOTICE);
}
static void mouse() {
    Window w;
    check("click: accept", w.click(kYes) == lic::ACCEPT);
    check("click: do not accept", w.click(kNo) == lic::REFUSE);
    check("click: read", w.click(kRead) == lic::NOTHING && w.v.page == lic::TEXT);
    check("click on the text page: accept", w.click(kYes) == lic::ACCEPT);
    check("click on the text page: do not accept", w.click(kNo) == lic::REFUSE);
    check("click on the text page: back", w.click("Back") == lic::NOTHING && w.v.page == lic::NOTICE);
    check("click beside everything: nothing", w.click(0.5f, 0.5f) == lic::NOTHING && w.click(0.01f, 0.99f) == lic::NOTHING && w.v.page == lic::NOTICE);
    check("click: German in the top bar", w.click("DE") == lic::LANGUAGE && w.s.lang == ui::DE);
    check("click: the language that is on already", w.click("DE") == lic::NOTHING);
    check("click: Spanish on the text page, and it stays there", (w.v.page = lic::TEXT, w.click("ES") == lic::LANGUAGE) && w.s.lang == ui::ES && w.v.page == lic::TEXT);
    Window q;
    q.s.t = 0.1f;
    check("a click in the first moment is no answer", q.click(kYes) == lic::NOTHING && q.click(kNo) == lic::NOTHING);
    Window m;
    Input in;
    in.click = true, in.mx = 0.75f, in.my = 0.83f;  // where the button is, but the pointer's place is not known
    check("a click without a place is none", m.run(in) == lic::NOTHING);
}

// ---- the text ---------------------------------------------------------------------------------------------------------
static std::string words(const std::string& s) {  // the same words, whatever stands between them
    std::istringstream in(s);
    std::string out, w;
    while (in >> w) out += w + " ";
    return out;
}
static uint32_t fnv(const std::string& s) {
    uint32_t h = 2166136261u;
    for (const unsigned char ch : s) h = (h ^ ch) * 16777619u;
    return h;
}
static void text(const fs::path& source) {
    const std::string own = lic::kText;
    // The pair of text and version. This fails when the text was changed: is it another licence now? Then raise kVersion,
    // so that everybody is asked again; put the new number here in any case.
    char h[16];
    std::snprintf(h, sizeof(h), "0x%08X", fnv(own));
    check("the text of the licence belongs to version 1.0.0", std::string(lic::kVersion) == "1.0.0" && fnv(own) == 0x97A16B0Fu, h);
    const std::string beside = readAll(source / "LICENSE.md");
    if (beside.find("PolyForm") != std::string::npos) check("it is LICENSE.md word for word", beside == own);
    else std::puts("note  LICENSE.md with the new licence is not in the source yet: not compared");

    const auto& all = lic::lines();
    std::string joined;
    float widest = 0;
    for (const auto& l : all) {
        joined += l.text + " ";
        widest = std::max(widest, ui::textWidth(l.text.c_str(), lic::sizeOf(l.style)) + (l.style == lic::QUOTE ? lic::kQuoteIn : 0.f));
    }
    std::string plain;
    std::istringstream in(own);
    for (std::string line; std::getline(in, line);) {
        if (line == "---") continue;
        while (!line.empty() && (line[0] == '#' || line[0] == '>')) line.erase(0, 1);
        plain += lic::withoutMarks(line) + "\n";
    }
    check("every word of it is on the page, in its order", words(joined) == words(plain));
    check("no line is wider than its place", widest <= lic::kTextW + 1e-4f, std::to_string(widest));
    check("no marks are left", joined.find("](") == std::string::npos && joined.find('*') == std::string::npos && joined.find('#') == std::string::npos && joined.find('`') == std::string::npos);
    for (const char* part : {"Required Notice: Copyright (c) 2026 BattleOnTheRock (https://github.com/BattleOnTheRock/VINCO)", "Noncommercial Purposes", "No Liability", "requiring one of your licenses.",
                             "https://polyformproject.org/licenses/noncommercial/1.0.0"})
        check(std::string("it holds: ") + part, words(joined).find(part) != std::string::npos);
    check("the text begins with its title and is longer than the frame", !all.empty() && all[0].style == lic::TITLE && lic::lastTop() > 0);

    // moving through it
    Window w;
    w.key(&ui::Input::enter);
    check("the text page starts at the top", w.v.top == 0 && w.shows("Licence of VINC\xC3\x98"));
    std::set<int> seen;
    const auto look = [&] {
        w.run();
        for (int i = 0; i < lic::kRows && w.v.top + i < static_cast<int>(all.size()); ++i) seen.insert(w.v.top + i);
    };
    look();
    for (int i = 0; i < 50; ++i) w.own(&Input::pageDown), look();
    check("page down leads through every line to the end", seen.size() == all.size() && w.v.top == lic::lastTop() && w.shows(all.back().text));
    w.own(&Input::home);
    check("Home", w.v.top == 0);
    w.own(&Input::pageUp), w.key(&ui::Input::up);
    check("... and not above it", w.v.top == 0);
    w.own(&Input::end);
    check("End", w.v.top == lic::lastTop());
    w.key(&ui::Input::down);
    check("... and not below it", w.v.top == lic::lastTop());
    w.key(&ui::Input::up);
    check("up: one line", w.v.top == lic::lastTop() - 1);
    Input turn;
    turn.wheel = 1;
    w.run(turn);
    check("the wheel: three lines a notch", w.v.top == lic::lastTop() - 4);
    turn.wheel = -1000000;
    w.run(turn);
    check("... a wild one stops at the end", w.v.top == lic::lastTop());
    // the bar beside the text
    const float bx = ui::kR - 0.0175f;
    w.click(bx, 0.185f);
    check("a click on the bar's top shows the top", w.v.top == 0 && w.v.drags);
    Input drag;
    drag.mouse = drag.held = true, drag.mx = 0.3f, drag.my = 0.95f;
    w.run(drag);
    check("dragged down, also beside the bar: the end", w.v.top == lic::lastTop());
    drag.my = 0.179f + lic::kRows * lic::kRow / 2;
    w.run(drag);
    check("dragged to the middle: the middle", std::abs(w.v.top - lic::lastTop() / 2) <= 2, std::to_string(w.v.top));
    drag.held = false, drag.my = 0.2f;
    const int stays = w.v.top;
    w.run(drag);
    check("let go: it stays", w.v.top == stays && !w.v.drags);
    w.click("Back");
    w.click(kRead);
    check("read again: from the top", w.v.top == 0);

    check("a word wider than the line is broken, nothing is lost", [] {
        std::string back;
        const auto parts = lic::fitted(std::string(400, 'W') + "\xC3\x98\xC3\x98", 0.1f, 0.02f);
        for (const auto& l : parts) {
            if (ui::textWidth(l.c_str(), 0.02f) > 0.1f || (static_cast<unsigned char>(l[0]) & 0xC0) == 0x80) return false;
            back += l;
        }
        return parts.size() > 10 && back == std::string(400, 'W') + "\xC3\x98\xC3\x98";
    }());
    check("a line too narrow for one letter still ends", lic::fitted("ab c", 0.f, 0.02f).size() == 3);
    check("marks that are not closed stay as they are", lic::withoutMarks("a [b](c") == "a [b](c" && lic::withoutMarks("[b] c") == "[b] c");
}

// ---- three languages ----------------------------------------------------------------------------------------------------
static void languages(const fs::path& source) {
    std::map<std::string, std::string> dict[3];
    for (int l = ui::DE; l <= ui::ES; ++l) vhlang::loadFile((source / "lang" / (std::string(vhlang::kCode[l]) + ".txt")).string(), dict[l]);
    std::istringstream own(readAll(source / "menu" / "forward" / "LW.lang.tsv"));  // the new texts, until they are in lang/
    for (std::string line; std::getline(own, line);) {
        const auto a = line.find('\t'), b = line.find('\t', a + 1);
        if (b != std::string::npos) dict[ui::DE][line.substr(0, a)] = line.substr(a + 1, b - a - 1), dict[ui::ES][line.substr(0, a)] = line.substr(b + 1);
    }
    for (int l = 0; l < 3; ++l) {
        const std::string name = std::string(" (") + vhlang::kCode[l] + ")";
        // what of the English texts is left on the screen in another language
        std::set<std::string> english;
        for (int page = 0; page < 2; ++page)
            for (int changed = 0; changed < 2; ++changed) {
                Window e;
                e.v.page = page, e.v.changed = changed != 0;
                e.run();
                for (const auto& t : g_texts)
                    if (vhlang::detail::hasLetter(t.text.substr(0, 3)) && t.text.size() > 5 && t.text[0] > 0) english.insert(t.text);
            }
        for (const auto& line : lic::lines()) english.erase(line.text);
        for (const char* same : {"1.0 PARTLY STABLE", "PolyForm Noncommercial License 1.0.0", "Enter"}) english.erase(same);
        std::string left;
        const int cuts = g_cuts, outside = g_outside;
        for (int page = 0; page < 2; ++page)
            for (int changed = 0; changed < 2; ++changed)
                for (int sel = 0; sel < 3; ++sel)
                    for (int top = 0; top <= (page ? lic::lastTop() : 0); ++top) {
                        Window w(l, l ? &dict[l] : nullptr);
                        w.v.page = page, w.v.changed = changed != 0, w.v.sel = sel, w.v.top = top;
                        if (sel == 1) w.v.keys = "F4 / B";
                        if (sel == 2) w.v.keys = "F4 / Pause/Unterbr";  // a long name of a key
                        w.run();
                        if (l)
                            for (const auto& t : g_texts)
                                if (english.count(t.text)) left += "[" + t.text + "] ";
                        if (page) continue;
                        // no line of the notice lies on another one, and all of it is inside the panel (0.248 to 0.710)
                        float below = 0;
                        for (const auto& t : g_texts) {
                            if (t.y < 0.25f || t.y > 0.75f) continue;
                            if (t.y + 0.30f * t.size < below || t.y + 1.33f * t.size > 0.712f) left += "[\"" + t.text + "\" lies on something] ";
                            below = t.y + 1.33f * t.size;
                        }
                    }
        check("every text is there in this language" + name, left.empty(), left.substr(0, 400));
        check("no text had to be cut" + name, g_cuts == cuts, std::to_string(g_cuts - cuts));
        check("no text leaves the screen" + name, g_outside == outside, g_firstOutside);
        // the three buttons lie side by side and each one answers over all of its width
        for (int page = 0; page < 2; ++page) {
            Window w(l, l ? &dict[l] : nullptr);
            std::string row;  // what answers from left to right, "-" where nothing does
            for (float x = ui::kL - 0.005f; x < ui::kR + 0.005f; x += 0.001f) {
                w.v = lic::View{}, w.v.page = page;
                const lic::Act a = w.click(x, ui::kActY + 0.03f);
                const char hit = a == lic::ACCEPT ? 'Y' : a == lic::REFUSE ? 'N' : w.v.page != page ? 'P' : '-';
                if (row.empty() || row.back() != hit) row += hit;
            }
            check(std::string("the buttons lie apart, page ") + std::to_string(page) + name, row == (page ? "-P-N-Y-" : "-N-P-Y-"), row);
        }
        const char* const again = "If you do not accept, the menu and the mods stay off and your game goes on as usual. F4 shows this window again.";
        for (const char* text : {lic::kOff, again}) {
            const std::string there = l && dict[l].count(text) ? dict[l][text] : text;
            check("the text has a place for the keys" + name, lic::withKeys(there, "F4 / B").find("F4 / B") != std::string::npos, there);
        }
        if (l) check("both notifications are translated" + name, dict[l].count(lic::kOff) && dict[l].count(lic::kNotKept));
    }
    Window de(ui::DE, &dict[ui::DE]);
    check("German", de.shows("Kostenlos nutzbar, nicht zum Verkaufen.") && de.shows("Nicht akzeptieren") && de.click("Ich habe die Lizenz gelesen und akzeptiere sie") == lic::ACCEPT);
    Window es(ui::ES, &dict[ui::ES]);
    check("Spanish", es.shows("Uso gratuito, no para vender.") && es.shows("No aceptar") && es.click("He le\xC3\xAD" "do la licencia y la acepto") == lic::ACCEPT);
    Window none(ui::DE, nullptr);
    check("without the language file the window is there in English", none.shows(kYes));
    Window changed;
    check("a changed licence is said, and only then", !changed.shows("has changed") && (changed.v.changed = true, changed.shows("The licence has changed since your last answer.")));
    check("the first language is the one of Windows", lic::languageOf(0x0407) == ui::DE && lic::languageOf(0x0C07) == ui::DE && lic::languageOf(0x0C0A) == ui::ES && lic::languageOf(0x080A) == ui::ES &&
                                                          lic::languageOf(0x0409) == ui::EN && lic::languageOf(0x040C) == ui::EN && lic::languageOf(0) == ui::EN);
}

// ---- the window in its thread and in the script, with a stand-in for the game and the overlay ------------------------------
// menu/licence_gate.inc as the menu compiles it, on a table of the test's own instead of the hook's.
struct Fake {
    ULONGLONG now = 1000;
    std::set<int> down;
    bool front = true, atStart = true, cannotWrite = false;
    float mx = -1, my = -1;
    int wheel = 0;
    // what the menu did
    bool mouseMode = false, drawing = false, picture = false;
    int frames = 0, steps = 0;
    ULONGLONG blockedUntil = 0;
    std::vector<std::string> cards, log;
    fs::path folder;
    std::function<void(Fake&)> step;  // once each time somebody waits: the player and the game
    bool blocked() const { return now < blockedUntil; }
} g_fake;
struct Stop {};  // the test has seen enough
void pass(uint32_t ms) {
    g_fake.now += std::max<uint32_t>(ms, 1);
    if (++g_fake.steps > 20000) throw Stop{};
    if (g_fake.step) g_fake.step(g_fake);
}
ULONGLONG fakeTicks() { return g_fake.now; }
LANGID g_windowsSpeaks = 0x0409;
LANGID fakeLanguage() { return g_windowsSpeaks; }
bool gameInFront() { return g_fake.front; }
VincoHook fakeHook() {
    VincoHook h{};
    h.size = sizeof(h), h.version = VINCO_VERSION;
    h.wait = pass;
    h.keyDown = [](int vk) { return static_cast<int>(g_fake.down.count(vk)); };
    h.blockInputFor = [](uint32_t what, uint32_t ms) { g_fake.blockedUntil = what ? g_fake.now + std::min(ms, 2000u) : 0; };
    h.mouseMode = [](int on) { g_fake.mouseMode = on != 0; };
    h.mousePosition = [](float* x, float* y) { return *x = g_fake.mx, *y = g_fake.my, g_fake.mouseMode && g_fake.mx >= 0 ? 1 : 0; };
    h.mouseWheel = [] { return std::exchange(g_fake.wheel, 0); };
    h.directBegin = [] { g_fake.drawing = true, g_texts.clear(), g_boxes.clear(); };
    h.directEnd = [] { g_fake.drawing = false, g_fake.picture = !g_texts.empty(), ++g_fake.frames; };
    h.notify = [](const char* text) { g_fake.cards.push_back(text); };
    h.log = [](const char* text) { g_fake.log.push_back(text); };
    return h;
}
VincoHook g_hook = fakeHook();
volatile LONG g_pressed[4] = {};
int g_rowKeys = 0, g_modKeys = 0;  // presses that wait for the row keys and for the mods' hotkeys
namespace vhkeys { void forget() { g_rowKeys = 0; } }
void luaForgetKeys() { g_modKeys = 0; }
namespace vhcompat { constexpr const char* kVersion = "1.0.0"; }
namespace vhlaunch {
using vhlaunchfiles::Ini;
namespace files = vhlaunchfiles;
std::atomic<bool> g_threadEnd{false};
constexpr uint32_t kHoldMs = 2000;
bool canDraw() { return vinco::has(&VincoHook::directBegin) && vinco::has(&VincoHook::directEnd) && vinco::has(&VincoHook::blockInputFor); }
using ::cImage;
inline auto blendFn() -> void (*)(const float*, int, uint32_t, uint32_t, float, float, float, float) { return nullptr; }  // the test has no blend
using ::cPoly;
inline bool systemArrow() { return false; }  // Windows shows no pointer over the test
using ::cRect;
using ::cText;
ULONGLONG since() { return g_fake.now; }
fs::path besideMenu(const wchar_t* name) { return g_fake.cannotWrite && !wcscmp(name, L"VINCO_Licence.ini") ? g_fake.folder / "gone" / name : g_fake.folder / name; }
Ini readIni() { return files::readIni(besideMenu(L"VINCO_Launch.ini")); }
bool changeIni(const Ini& changes) { return files::changeIni(besideMenu(L"VINCO_Launch.ini"), changes) != files::FAILED; }
int number(const Ini& ini, const char* key, int fallback, int lo, int hi) {
    const auto it = ini.find(key);
    const int v = it == ini.end() ? fallback : std::atoi(it->second.c_str());
    return v < lo || v > hi ? fallback : v;
}
}  // namespace vhlaunch
#define GetTickCount64 fakeTicks
#define GetUserDefaultUILanguage fakeLanguage
#define Sleep pass
#define VINCO_RELEASE_TEST 1
std::filesystem::path dataFolder() { return g_fake.folder; }
namespace vhtongues {  // languages.inc without files of a player
std::vector<vhlaunchui::Tongue> choicesNow() { return vhlaunchui::builtInTongues(); }
int ofWindows() { return vhlicence::languageOf(GetUserDefaultUILanguage()); }
}
#include "../menu/licence_gate.inc"
#undef GetTickCount64
#undef GetUserDefaultUILanguage
#undef Sleep

// A new start of the game in the same folder.
void newStart(const fs::path& folder) {
    g_fake = Fake{};
    g_fake.folder = folder;
    lic::g_open = false, lic::g_threadAsks = true, lic::g_scriptWaits = false;
    vhlaunch::g_threadEnd = false, g_hook = fakeHook(), vinco::hook = &g_hook;
    lic::window() = lic::Window{};
    for (auto& p : g_pressed) p = 3;
    g_rowKeys = g_modKeys = 3;
}
bool said(const std::vector<std::string>& in, const std::string& part) {
    return std::any_of(in.begin(), in.end(), [&](const std::string& s) { return s.find(part) != std::string::npos; });
}
// What the thread sees: the keys of KEYS one after the other, each held for some rounds, the first one after the window's quiet
// moment; then the thread is told to end after REST milliseconds.
struct Script {
    std::vector<int> keys;
    ULONGLONG rest = 3000;
    std::function<void(Fake&)> also;
    void operator()(Fake& f) {
        if (also) also(f);
        const ULONGLONG t = f.now - 1000;
        const size_t i = t < 1000 ? keys.size() + 1 : static_cast<size_t>((t - 1000) / 200);
        f.down.clear();
        if (i < keys.size() && (t - 1000) % 200 < 100) f.down.insert(keys[i]);
        if (t > 1000 + keys.size() * 200 + rest) vhlaunch::g_threadEnd = true;
    }
};
bool runThread(lic::Asked& out) {
    return lic::ask([] { return g_fake.atStart; }, out);
}
void whole(const fs::path& source) {
    vtest::TempFolder folder("licencetest-run");
    fs::create_directories(folder.path() / "lang");
    for (const char* f : {"de.txt", "es.txt"}) fs::copy_file(source / "lang" / f, folder.path() / "lang" / f);
    const auto fileSays = [&](const char* part) { return folder.read("VINCO_Licence.ini").find(part) != std::string::npos; };
    lic::Asked out;

    newStart(folder.path());
    g_fake.step = Script{{}, 5000, [](Fake& f) { if (f.now > 1500 && f.now < 5000 && !(f.picture && f.blocked() && f.mouseMode)) f.cards.push_back("GAP"); }};
    check("thread, first start: no answer, no menu", !runThread(out) && !lic::g_open);
    check("... the window stood there all the time, with the pointer, and the game got no input", !said(g_fake.cards, "GAP") && g_fake.frames > 50);
    check("... when the plugin goes, picture, block and pointer go too", !g_fake.picture && !g_fake.blocked() && !g_fake.mouseMode);
    check("... and nothing was written", !fs::exists(folder.path() / "VINCO_Licence.ini") && !fs::exists(folder.path() / "VINCO_Launch.ini"));

    newStart(folder.path());
    g_fake.step = Script{{VK_LEFT, VK_RETURN}, 60000, [](Fake& f) {
        if (f.now > 10000) f.atStart = false;
        if (f.now > 20000) lic::g_scriptWaits = true;
    }};
    check("thread: left and Enter: not accepted", !runThread(out) && !lic::g_open && fileSays("answer=refused\n"));
    check("... the game had its picture and its input back at once", !g_fake.picture && !g_fake.blocked() && !g_fake.mouseMode && g_fake.frames < 120);
    check("... the player is told once, in the game, that VINCO is off", g_fake.cards.size() == 1 && g_fake.cards[0] == lic::withKeys(lic::kOff, "F4 / B"));
    check("... the log knows it", said(g_fake.log, "not accepted"));

    newStart(folder.path());
    g_fake.step = Script{{}, 60000, [](Fake& f) { f.atStart = f.now < 10000, lic::g_scriptWaits = f.now > 20000; }};
    check("the start after that: no window by itself, no picture was drawn", !runThread(out) && g_fake.frames <= 1 && !out.over);

    newStart(folder.path());
    g_fake.atStart = false;
    lic::g_scriptWaits = true;
    g_fake.step = Script{{VK_F4, 0, 0, 0, VK_RIGHT, VK_RETURN}};
    check("F4 in the game, right, Enter: accepted without a restart", runThread(out) && lic::g_open && fileSays("answer=accepted\n") && fileSays("version=1.0.0\n"));
    check("... and whoever draws nothing over it is told to take it away", out.over);
    check("... until then no key gets through: the launch screen comes next", g_fake.blocked());
    lic::window().clear();
    check("... which gives the game its input back", !g_fake.picture && !g_fake.blocked() && !g_fake.mouseMode);

    // The game's scripts run already while the first window is up, or begin to while the key of the answer is down
    for (const ULONGLONG from : {0ull, 2250ull}) {
        fs::remove(folder.path() / "VINCO_Licence.ini");
        newStart(folder.path());
        g_fake.step = Script{{VK_RIGHT, VK_RETURN}, 3000, [from](Fake& f) { lic::g_scriptWaits = f.now > from; }};
        const bool yes = runThread(out);
        lic::window().clear();
        check("a yes: nobody is told that VINCO is off", yes && g_fake.cards.empty(), g_fake.cards.empty() ? "" : g_fake.cards[0]);
    }

    // The second key of the menu, for keyboards without F keys: B, or the one the player has chosen
    const auto again = [&](const char* keysIni, std::vector<int> keys) {  // a start after a no: does KEYS lead to the yes?
        folder.put("VINCO_Licence.ini", "answer=refused\nlicence=PolyForm Noncommercial License\nversion=1.0.0\n");
        fs::remove(folder.path() / "VINCO_Keys.ini");
        if (*keysIni) folder.put("VINCO_Keys.ini", keysIni);
        newStart(folder.path());
        g_fake.atStart = false, lic::g_scriptWaits = true;
        g_fake.step = Script{std::move(keys)};
        const bool yes = runThread(out);
        lic::window().clear();
        return yes;
    };
    check("B shows the window again after a no", again("", {'B', 0, 0, 0, VK_RIGHT, VK_RETURN}) && fileSays("answer=accepted\n"));
    check("... and the message in the game names both keys", !g_fake.cards.empty() && g_fake.cards[0].find("F4 / B shows it.") != std::string::npos, g_fake.cards.empty() ? "" : g_fake.cards[0]);
    check("... B closes it, too", !again("", {'B', 0, 0, 0, 'B'}) && said(g_fake.log, "closed with the menu key"));
    check("another second key: that one", again("# mine\nOpen / close menu=113\r\nUp=38\n", {VK_F2, 0, 0, 0, VK_RIGHT, VK_RETURN}) && said(g_fake.cards, "F4 / F2 shows it."));
    check("... and B no longer", !again("Open / close menu=113\n", {'B', 0, 0, 0, VK_RIGHT, VK_RETURN}));
    check("no second key: F4 alone, and only F4 is named", again("Open / close menu=0\n", {VK_F4, 0, 0, 0, VK_RIGHT, VK_RETURN}) && said(g_fake.cards, "F4 shows it."));
    check("... B does nothing then", !again("Open / close menu=0\n", {'B', 0, 0, 0, VK_RIGHT, VK_RETURN}));
    check("a second key that the window uses itself opens it and then chooses there", again("Open / close menu=32\n", {VK_SPACE, 0, 0, 0, VK_RIGHT, VK_SPACE}));
    check("... and does not bring it back when it was the answer", !again("Open / close menu=32\n", {VK_SPACE, 0, 0, 0, VK_LEFT, VK_SPACE}) && !lic::window().up());
    check("a value that is no key counts as B, as in the menu", lic::secondMenuKey({{"Open / close menu", "999"}}) == 'B' && lic::secondMenuKey({{"Open / close menu", "-1"}}) == 'B' && lic::secondMenuKey({}) == 'B');
    const std::string menuKeys = readAll(source / "menu" / "keys_core.h") + readAll(source / "menu" / "platform_pages.inc");
    check("the menu still calls the key like that, and keeps it in the same file", menuKeys.find("{actMenu, \"Open / close menu\", \"\", 'B'}") != std::string::npos && menuKeys.find("menuFile(L\"VINCO_Keys.ini\")") != std::string::npos);
    fs::remove(folder.path() / "VINCO_Keys.ini");
    folder.put("VINCO_Licence.ini", "answer=accepted\nlicence=PolyForm Noncommercial License\nversion=1.0.0\n");

    newStart(folder.path());
    g_fake.step = Script{{VK_F4}};
    check("the start after a yes: not asked, nothing drawn, no waiting", runThread(out) && lic::g_open && !out.over && g_fake.frames == 0 && g_fake.steps == 0);

    folder.put("VINCO_Licence.ini", "answer=accepted\nlicence=PolyForm Noncommercial License\nversion=0.9.0\ndate=2026-01-01\n");
    newStart(folder.path());
    bool why = false;
    g_fake.step = Script{{VK_RIGHT, VK_RETURN}, 3000, [&](Fake&) { why = why || said([] { std::vector<std::string> t; for (const auto& d : g_texts) t.push_back(d.text); return t; }(), "has changed"); }};
    check("a changed licence version: asked again, with the reason, and accepted anew", runThread(out) && why && fileSays("version=1.0.0\n") && !fileSays("0.9.0"));

    fs::remove(folder.path() / "VINCO_Licence.ini");
    for (const char* says : {"", "answer=refused\nlicence=PolyForm Noncommercial License\nversion=1.0.0\n", "answer=accepted\nlicence=PolyForm Noncommercial License\nversion=0.9.0\n"}) {
        fs::remove(folder.path() / "VINCO_Licence.ini");
        if (*says) folder.put("VINCO_Licence.ini", says);
        folder.put("VINCO_ReleaseTest.txt", "run\n");
        newStart(folder.path());
        check("a start of the automatic tests: open at once, no window, no wait", runThread(out) && lic::g_open && !out.over && g_fake.frames == 0 && g_fake.steps == 0, says);
        check("... no answer is left behind and an old one stays", *says ? fileSays(says) : !fs::exists(folder.path() / "VINCO_Licence.ini"), says);
        newStart(folder.path());
        lic::g_threadAsks = false;
        lic::waitUntilOpen();
        check("... and the same when the script has to ask", lic::g_open && g_fake.steps == 0 && g_fake.cards.empty() && !g_fake.blocked() && !g_fake.mouseMode, says);
    }
    fs::remove(folder.path() / "VINCO_ReleaseTest.txt"), fs::remove(folder.path() / "VINCO_Licence.ini");

    SetEnvironmentVariableW(L"VINCO_TEST_RUN", L"1");
    newStart(folder.path());
    lic::waitUntilOpen();
    check("the page renderer: the menu's script begins without a wait, also before the thread has looked", lic::g_open && g_fake.steps == 0 && g_fake.frames == 0);
    newStart(folder.path());
    check("... the thread asks nothing either, and nothing is written", runThread(out) && g_fake.steps == 0 && g_fake.frames == 0 && !fs::exists(folder.path() / "VINCO_Licence.ini"));
    SetEnvironmentVariableW(L"VINCO_TEST_RUN", nullptr);
    newStart(folder.path());
    g_fake.step = Script{{}, 500, {}};
    check("... only as long as the switch is there", !runThread(out) && !lic::g_open);

    newStart(folder.path());
    g_fake.mx = 0.80f, g_fake.my = ui::kActY + 0.03f;
    g_fake.step = Script{{VK_LBUTTON}};
    check("thread: a click on the yes", runThread(out) && fileSays("answer=accepted\n"));
    fs::remove(folder.path() / "VINCO_Licence.ini");

    // A round that takes long, as when a file waits for a busy disk: no key gets through meanwhile
    fs::remove(folder.path() / "VINCO_Licence.ini");
    newStart(folder.path());
    bool through = false, waited = false;
    g_fake.step = [&](Fake& f) {
        if (f.now > 2000 && !waited) f.now += 1900, waited = true, through = !f.blocked();
        if (f.now > 5000) vhlaunch::g_threadEnd = true;
    };
    check("a round of nearly two seconds lets no key through to the game", !runThread(out) && waited && !through);

    // Enter stays down for 700 ms after the answer: the game must not see it
    for (const bool yes : {false, true}) {
        fs::remove(folder.path() / "VINCO_Licence.ini");
        newStart(folder.path());
        bool leaked = false, upAgain = false;
        g_fake.step = [&, yes](Fake& f) {
            f.down.clear();
            if (f.now > 2000 && f.now < 2100) f.down.insert(yes ? VK_RIGHT : VK_LEFT);
            if (f.now > 2200 && f.now < 2900) f.down.insert(VK_RETURN), leaked = leaked || !f.blocked() || lic::g_open;
            if (f.now > 3000 && f.now < 3050) upAgain = !f.blocked();
            if (f.now > 4000) vhlaunch::g_threadEnd = true;
        };
        const bool opened = runThread(out);
        check("the key of the answer is kept from the game until it is up", opened == yes && !leaked && (yes || upAgain), yes ? "yes" : "no");
        lic::window().clear();
    }
    newStart(folder.path());
    fs::remove(folder.path() / "VINCO_Licence.ini");
    g_fake.step = [](Fake& f) {  // a key that never comes up (a stuck one)
        f.down.clear();
        if (f.now > 2000 && f.now < 2100) f.down.insert(VK_RIGHT);
        if (f.now > 2200) f.down.insert(VK_RETURN);
    };
    check("... but not for longer than two seconds", runThread(out) && g_fake.now < 5000);
    lic::window().clear();
    fs::remove(folder.path() / "VINCO_Licence.ini");

    newStart(folder.path());
    g_fake.step = Script{{}, 60000, [](Fake& f) { f.atStart = f.now < 4000; }};
    runThread(out);
    check("the game goes on by itself: window and block go", !g_fake.picture && !g_fake.blocked() && said(g_fake.log, "went on by itself") && !fs::exists(folder.path() / "VINCO_Licence.ini"));

    newStart(folder.path());
    g_fake.step = Script{{VK_RIGHT, VK_RETURN}, 3000, [](Fake& f) { f.front = false; }};
    check("keys typed into another window answer nothing", !runThread(out) && !fs::exists(folder.path() / "VINCO_Licence.ini"));
    newStart(folder.path());
    g_fake.step = Script{{VK_F4}, 3000, [](Fake&) {}};
    {
        Script s{{VK_F4}, 3000, {}};
        g_fake.step = [s](Fake& f) mutable { s(f), f.down.insert(VK_MENU); };
    }
    runThread(out);
    check("Alt+F4 is not the menu key", !said(g_fake.log, "closed with the menu key"));

    g_windowsSpeaks = 0x0407;
    newStart(folder.path());
    bool german = false;
    g_fake.step = Script{{VK_DOWN, VK_RIGHT, VK_RETURN}, 3000, [&](Fake& f) { german = german || (f.now < 1900 && std::any_of(g_texts.begin(), g_texts.end(), [](const Drawn& d) { return d.text == "Sprache"; })); }};
    check("nobody has chosen a language yet: the window speaks the one of Windows", runThread(out) && german);
    check("... another one is chosen in it: kept, so it is not asked for a second time", out.language == ui::ES && folder.read("VINCO_Launch.ini").find("lang=es\n") != std::string::npos);
    fs::remove(folder.path() / "VINCO_Licence.ini"), fs::remove(folder.path() / "VINCO_Launch.ini");
    newStart(folder.path());
    g_fake.step = Script{{VK_RIGHT, VK_RETURN}};
    check("... none is chosen: the language page still comes, with this one marked", runThread(out) && out.language == ui::DE && !fs::exists(folder.path() / "VINCO_Launch.ini"));
    fs::remove(folder.path() / "VINCO_Licence.ini");
    g_windowsSpeaks = 0x0409;

    newStart(folder.path());
    g_fake.cannotWrite = true;
    g_fake.step = Script{{VK_RIGHT, VK_RETURN}};
    check("the answer cannot be kept: it counts for this start, and the player is told", runThread(out) && lic::g_open && said(g_fake.cards, "could not be saved"));

    newStart(folder.path());
    fs::remove(folder.path() / "VINCO_Licence.ini");
    bool end = false, still = true;
    g_fake.step = [&](Fake& f) {  // Enter opens the text, then "down" is held
        f.down.clear();
        if (f.now > 2000 && f.now < 2100) f.down.insert(VK_RETURN);
        if (f.now > 2500) f.down.insert(VK_DOWN);
        const bool last = std::any_of(g_texts.begin(), g_texts.end(), [](const Drawn& d) { return d.text == lic::lines().back().text; });
        still = still && !(last && f.now < 6000), end = end || last;
        if (f.now > 60000) vhlaunch::g_threadEnd = true;
    };
    runThread(out);
    check("a held key leads on through the text, in a pace one can read", end && still);

    // the menu's script
    newStart(folder.path());
    lic::g_open = true;
    lic::waitUntilOpen();
    check("script, accepted: the menu starts without waiting a tick", g_fake.steps == 0);
    newStart(folder.path());
    g_fake.step = [](Fake& f) { if (f.now > 4000) lic::g_open = true; };
    lic::waitUntilOpen();
    check("script: waits for the thread's window, draws nothing itself, and forgets the keys of the meantime",
          g_fake.frames == 0 && !g_fake.mouseMode && g_fake.now > 4000 && g_pressed[0] == 0 && g_pressed[3] == 0 && !lic::g_scriptWaits);
    check("... also the ones that wait for a row key or a mod's hotkey", g_rowKeys == 0 && g_modKeys == 0);

    newStart(folder.path());
    g_hook.directBegin = nullptr;
    check("no frames for a thread: the script has to ask", !runThread(out) && !lic::g_threadAsks && !lic::g_open);
    g_fake.now = 1000, g_rowKeys = g_modKeys = 3;
    g_fake.step = Script{{VK_F4, 0, 0, 0, VK_LEFT, VK_RETURN, VK_F4, 0, 0, 0, VK_RIGHT, VK_RETURN}, 1000000, {}};
    lic::waitUntilOpen();
    check("... it does, with F4: first a no, then a yes", lic::g_open && fileSays("answer=accepted\n") && said(g_fake.log, "not accepted") && !g_fake.blocked() && !g_fake.mouseMode);
    check("... and the presses until then run no row key and no hotkey", g_rowKeys == 0 && g_modKeys == 0);
    check("... and it said how to get there", !g_fake.cards.empty() && g_fake.cards[0] == lic::withKeys(lic::kOff, "F4 / B"));
}

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("usage: licencetest <source folder>"), 2;
    const fs::path source = fs::u8path(argv[1]);
    gate();
    file();
    keyboard();
    mouse();
    text(source);
    languages(source);
    try {
        whole(source);
    } catch (const Stop&) {
        check("a run that comes to an end", false, g_fake.log.empty() ? "nothing in the log" : g_fake.log.back());
    }
    return vtest::finish("licencetest");
}
