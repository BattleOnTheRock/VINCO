// Texts that are cut to a width (menu/text_fit.h over the font's own numbers in menu/font_widths.h), numbers and names as people read
// them (menu/shown_text.h), and the hints of a foot line (menu/foot_line.h), also with the German and Spanish texts.
//   textfittest <source folder>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "../menu/font_widths.h"
#include "../menu/foot_line.h"
#include "../menu/lang.h"
#include "../menu/mini_ui.h"
#include "../menu/shown_text.h"
#include "../menu/vinco_ui.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace {
const std::string kMark = "\xE2\x80\xA6";
void same(const std::string& what, const std::string& got, const std::string& want) { check(what, got == want, "\"" + got + "\", wanted \"" + want + "\""); }
bool wholeLetters(const std::string& s) {  // every character has all of its bytes
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const size_t n = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 0;
        if (!n || i + n > s.size()) return false;
        for (size_t k = 1; k < n; ++k)
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        i += n;
    }
    return true;
}

// The slow way, to compare with: every length is tried from the longest on.
std::string slowly(const std::string& s, float px, float most, const std::string& mark) {
    if (vhfont::width(s, px) <= most) return s;
    for (size_t n = s.size(); n > 0; --n) {
        const std::string part = s.substr(0, n);
        const bool blank = part.back() == ' ' || (n > 1 && part.compare(n - 2, 2, "\xC2\xA0") == 0);
        if (!blank && wholeLetters(part) && vhfont::width(part + mark, px) <= most) return part + mark;
    }
    return mark;
}

void cutting() {
    using vhfont::cut;
    using vhfont::width;
    const std::string texts[] = {"", "W", "SAVE", "Vehicle Hangar", "CONFIGURACI\xC3\x93N DEL MEN\xC3\x9A", "Fahrzeug-Werkstatt \xC3\xB6""ffnen",
                                 "a   b   c   d", "   ", "\xE2\x82\xAC\xE2\x82\xAC\xE2\x82\xAC\xE2\x82\xAC", "ab\xF0\x9F\x9A\x97\xF0\x9F\x9A\x97""cd",
                                 "10\xC2\xA0""000\xC2\xA0""km entfernt", "Aktiv  \xC2\xB7  gesperrt"};
    bool fits = true, whole = true, blanks = true, best = true, only = true;
    std::string bad;
    for (const std::string& s : texts)
        for (float most = 0.f; most < 260.f; most += 0.37f) {
            const std::string c = cut(s, 14.f, most);
            const bool same = c == s;
            if (c != slowly(s, 14.f, most, kMark)) best = false, bad = s + " at " + std::to_string(most) + ": " + c;
            only = only && same == (width(s, 14.f) <= most);
            whole = whole && wholeLetters(c);
            fits = fits && (width(c, 14.f) <= most || c == kMark || c.empty());
            if (!same && c.size() > kMark.size()) blanks = blanks && c[c.size() - kMark.size() - 1] != ' ' && c[c.size() - kMark.size() - 1] != '\xA0';
        }
    check("cut: as many characters as possible, tried against the slow way", best, bad);
    check("cut: it is as wide as its place at most, the mark counted", fits);
    check("cut: a text that fits comes back as it is, only a wider one is cut", only);
    check("cut: never half a character", whole);
    check("cut: no blank before the mark", blanks);
    same("cut: not one letter fits, only the mark is left", cut("Weather", 14.f, 12.f), kMark);
    same("cut: no room at all", cut("Weather", 14.f, -5.f), kMark);
    same("cut: a width that is no number", cut("Weather", 14.f, std::numeric_limits<float>::quiet_NaN()), kMark);
    same("cut: an empty text stays empty", cut("", 14.f, -1.f), "");
    const float exact = width("Garage", 14.f);
    same("cut: exactly as wide as its place", cut("Garage", 14.f, exact), "Garage");
    const std::string dots = cut("Garage with ten places", 14.f, 70.f, "...");
    check("cut: another mark, its own width counts", dots.size() > 3 && dots.compare(dots.size() - 3, 3, "...") == 0 && width(dots, 14.f) <= 70.01f, dots);
    same("cut: without a mark", cut("iiii", 200.f, 2.5f * width("i", 200.f), ""), "ii");
    same("cut: the last bytes are half a character", cut("ab\xC3", 14.f, 1000.f), "ab\xC3");
    // the width a screen gives in its own unit: the launch screen measures in shares of the screen
    const float share = 9.f / 16.f * 0.0175f;
    check("cut: any unit", width(cut("Penthouse in Vice Beach, zweiter Stock", share, 0.12f), share) <= 0.12f);
    // a text that goes on although this line of it fits
    same("open: it fits, the mark says that it goes on", vhfont::cutOpen("first line", 14.f, 400.f), "first line" + kMark);
    same("open: the blank at the end goes", vhfont::cutOpen("first line ", 14.f, 400.f), "first line" + kMark);
    const std::string tight = vhfont::cutOpen("first line", 14.f, width("first line", 14.f));
    check("open: the mark needs room, so letters go", tight == slowly("first linexx", 14.f, width("first line", 14.f), kMark), tight);
    same("open: an empty line", vhfont::cutOpen("", 14.f, 400.f), kMark);
    // each character is measured once, and nothing behind the end of the place
    int asked = 0;
    const std::string longText(5000, 'x');
    const auto at = vhfit::cutAt(longText.c_str(), 1.f, [&](const char*& p) { return ++asked, ++p, 1.f; }, [](float w) { return w <= 10.f; });
    check("cut: one pass that ends at the place's end", asked == 11 && !at.whole && at.keep == 9, std::to_string(asked) + " asked, " + std::to_string(at.keep) + " kept");
}

void numbers() {
    using vhshown::grouped;
    same("number: 0", grouped(0, ','), "0");
    same("number: three digits", grouped(999, ','), "999");
    same("number: four", grouped(1000, ','), "1,000");
    same("number: five, German and Spanish", grouped(27114, '.'), "27.114");
    same("number: zeros inside a group stay", grouped(1002030, ','), "1,002,030");
    same("number: a thousand millions", grouped(1000000000, '.'), "1.000.000.000");
    same("number: just below a new group", grouped(999999, ','), "999,999");
    same("number: six", grouped(100000, ','), "100,000");
    same("number: the largest", grouped(18446744073709551615ull, ','), "18,446,744,073,709,551,615");
}

void things(const std::string& source) {
    using vhshown::propTitle;
    same("thing: the kind and the group go", propTitle("prop_am_barrier_hut_02a"), "Barrier hut 02a");
    same("thing: small, medium, large", propTitle("veg_pot_saw_palmetto_med_01"), "Pot saw palmetto medium 01");
    same("thing: sml", propTitle("veg_pot_dead_sml_02"), "Pot dead small 02");
    same("thing: lrg", propTitle("veg_bush_agave_lrg_01"), "Bush agave large 01");
    same("thing: sm, md, lg behind a group", propTitle("mint_wh_md_pillar_01a"), "Medium pillar 01a");
    same("thing: 3d is no group", propTitle("mint_3d_printer_01"), "3d printer 01");
    same("thing: a short word further on stays", propTitle("prop_am_tv_01a"), "Tv 01a");
    same("thing: without a kind in front", propTitle("dn28_law_desk"), "Dn28 law desk");
    same("thing: only one group goes", propTitle("prop_am_tv_box"), "Tv box");
    same("thing: a group of three letters is a word", propTitle("prop_bar_stool"), "Bar stool");
    same("thing: numbers alone are no word", propTitle("prop_3d_01a"), "prop_3d_01a");
    same("thing: a size counts as a word", propTitle("veg_am_lg_01"), "Large 01");
    same("thing: a kind only in the middle", propTitle("rock_prop_am_01"), "Rock prop am 01");
    same("thing: nothing sensible left", propTitle("prop_am_01a"), "prop_am_01a");
    same("thing: only the kind", propTitle("prop"), "prop");
    same("thing: empty", propTitle(""), "");
    same("thing: lines in a row", propTitle("prop__am__box_"), "Am box");
    same("thing: a name that is none", propTitle("0x12AB34CD"), "0x12AB34CD");
    // every thing of the lists that come with the menu gets a title a person can read
    int all = 0, bad = 0;
    std::string first;
    std::ifstream in(source + "/VINCO_ModelNames.tsv", std::ios::binary);
    for (std::string line; std::getline(in, line);) {
        const auto cell = textcore::cells(line, '\t');
        if (cell.size() < 4 || cell[0] != "object") continue;
        const std::string name(cell[3]), title = propTitle(name);
        const bool good = !title.empty() && title.find('_') == std::string::npos && title.find("  ") == std::string::npos && title.back() != ' ' && !(title[0] >= 'a' && title[0] <= 'z');
        ++all;
        if (!good && title != name && !bad++) first = name + " -> " + title;
        if (title == name && name.find('_') != std::string::npos && name.find_first_of("abcdefghijklmnopqrstuvwxyz") == std::string::npos) ++bad;
    }
    check("thing: " + std::to_string(all) + " names of the list", all > 10000 && bad == 0, std::to_string(bad) + " bad, first " + first);
}

std::string shown(const std::vector<vhfoot::KeyHint>& h, const std::vector<vhfoot::Spot>& s) {
    std::string out;
    for (const auto& one : s) out += h[one.hint].key + " ";
    return out;
}
void footLine(const std::string& source) {
    using namespace vhfoot;
    const std::vector<KeyHint> h = {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 5", "Run"}, {"ESC", "Back"}, {"NUM /", "Search"}};
    const std::vector<float> w = {50, 60, 40, 30, 70};
    auto s = placed(h, w, {100, 500}, 10);
    check("foot: room for all, in the order of the list", s.size() == 5 && s[0].x == 100 && s[1].x == 160 && s[2].x == 230 && s[3].x == 280 && s[4].x == 320, shown(h, s));
    same("foot: exactly enough", shown(h, placed(h, w, {0, 290}, 10)), "CLICK NUM 8/2 NUM 5 ESC NUM / ");
    same("foot: too little for all, the mouse goes first", shown(h, placed(h, w, {0, 289}, 10)), "NUM 8/2 NUM 5 ESC NUM / ");
    same("foot: then the last keys, and a shorter one still finds room", shown(h, placed(h, w, {0, 175}, 10)), "NUM 8/2 NUM 5 ESC ");
    same("foot: the way back stays", shown(h, placed(h, w, {0, 35}, 10)), "ESC ");
    same("foot: even without room", shown(h, placed(h, w, {0, -20}, 10)), "ESC ");
    check("foot: nothing to show", placed({}, {}, {0, 100}).empty() && placed(h, {}, {0, 100}).empty());
    bool inside = true, apart = true;
    for (float to = 30; to < 320; to += 1) {
        float end = -10;
        for (const Spot& one : placed(h, w, {0, to}, 10)) apart = apart && one.x >= end + 10, end = one.x + w[one.hint];
        inside = inside && end <= to;
    }
    check("foot: at any width nothing sticks out and nothing touches", inside && apart);

    // The lists of the menu in its three languages, as wide as vhhub::keycapWidth makes them, on the free part of the line.
    const std::vector<std::vector<KeyHint>> lists = {
        {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Value"}, {"NUM 5", "Run"}, {"NUM .", "Control"}, {"NUM +", "Pin"}, {"PGUP/PGDN", "Group"}, {"NUM 7/9", "Tab"}, {"NUM /", "Search"}, {"ESC", "Back"}},
        {{"CLICK", "Select"}, {"WHEEL", "Scroll"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Value"}, {"NUM 5", "Apply"}, {"ESC", "Back"}, {"PGUP/PGDN", "Group"}, {"NUM 7/9", "Page"}, {"NUM *", "Workspaces"}, {"NUM /", "Search"}},
        {{"CLICK", "Select"}, {"NUM 4/6/8/2", "Move"}, {"PGUP/PGDN", "Category"}, {"NUM 7/9", "Class / tab"}, {"NUM 5", "Spawn (if enabled)"}, {"NUM .", "Name / class"}, {"NUM /", "Search"}, {"NUM *", "Quick switch"}, {"ESC", "Back"}},
        {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Off / on"}, {"NUM 5", "Open"}, {"NUM +", "Favourite"}, {"NUM 7/9", "View"}, {"NUM /", "Search mods"}, {"PGUP/PGDN", "Group"}, {"ESC", "Back"}}};
    vhlang::load(source);
    for (int lang = 0; lang < vhlang::kCount; ++lang) {
        vhlang::current() = lang;
        const auto wide = [](const std::string& s, float px) { return vhfont::width(vhlang::tr(s), px); };
        const Stretch room{276.f, 1920.f - 24.f - wide("CLOSE MENU", 12.5f) - 44.f - 16.f};
        for (size_t i = 0; i < lists.size(); ++i) {
            std::vector<float> widths;
            for (const KeyHint& one : lists[i]) widths.push_back(std::max(34.f, 18.f + wide(one.key, 12.5f)) + 8.f + wide(one.label, 13.f));
            const auto spots = placed(lists[i], widths, room);
            float all = -kAir;
            for (const float one : widths) all += one + kAir;
            const float end = spots.empty() ? 0.f : spots.back().x + widths[spots.back().hint];
            check(std::string("foot: ") + vhlang::kCode[lang] + ", list " + std::to_string(i + 1) + ": " + std::to_string(spots.size()) + " of " + std::to_string(widths.size()) + ", " +
                      std::to_string(static_cast<int>(all)) + " of " + std::to_string(static_cast<int>(room.to - room.from)) + " px",
                  end <= room.to && spots.size() == lists[i].size(), shown(lists[i], spots));
        }
    }
    vhlang::current() = vhlang::EN;
}

// The mini bar with real texts: what has room between its neighbours is shown whole, in each language.
std::vector<std::string> g_drawn;
void miniBar(const std::string& source) {
    VincoHook h = vtest::makeHook();
    h.fill = [](const VincoArea*, uint32_t) {};
    h.polygon = [](const float*, int, uint32_t) {};
    h.text = [](const char* s, float, float, const VincoTextLook*) { g_drawn.emplace_back(s); };
    const VincoHook* const before = vinco::hook;
    vinco::hook = &h;
    std::vector<std::string> places;
    std::ifstream in(source + "/menu/landmarks.h", std::ios::binary);
    const std::string code(std::istreambuf_iterator<char>(in), {});
    const std::regex quoted("\\{\"([^\"]{3,60})\"");
    for (std::sregex_iterator i(code.begin(), code.end(), quoted), end; i != end; ++i) places.push_back((*i)[1]);
    check("mini bar: the places are read", places.size() > 100, std::to_string(places.size()));
    for (int lang = 0; lang < vhlang::kCount; ++lang) {
        vhlang::current() = lang;
        const auto shown = [&](const std::string& label, const std::string& value, int kind) {
            g_drawn.clear();
            vhmini::View bar;
            bar.rows.push_back({label, value, kind, false});
            vhmini::draw(bar, {}, nullptr);
            const std::string& want = vhlang::tr(kind == 2 ? value : label);
            return std::find(g_drawn.begin(), g_drawn.end(), want) != g_drawn.end();
        };
        std::string cut;
        for (const std::string& p : places)
            if (vhfont::width(vhlang::tr(p), 12.5f) <= 112.f && !shown("Place", p, 2)) cut += p + ", ";
        for (const char* label : {"Never reload", "Dismiss all bodyguards", "Auto-drive to waypoint"})
            if (vhfont::width(vhlang::tr(label), 13.5f) <= 248.f && !shown(label, "", 1)) cut += std::string(vhlang::tr(label)) + ", ";
        check(std::string("mini bar: ") + vhlang::kCode[lang] + ": nothing is cut that fits", cut.empty(), cut);
    }
    vhlang::current() = vhlang::EN;
    vinco::hook = before;
}

// The way to the screen: the overlay asks vhlang::screenText for every text of the menu (hook/overlay.cpp). A text is translated once,
// and what the player types not at all, although its translation, its cut piece or the typed word may be an English text of the table.
std::string readAll(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
std::set<std::string> quotedIn(const std::string& code, size_t least) {
    std::set<std::string> all;
    static const std::regex quoted("\"((?:[^\"\\\\\n]|\\\\x[0-9A-F]{2}){1,120})\"");
    for (std::sregex_iterator i(code.begin(), code.end(), quoted), end; i != end; ++i) {
        std::string one;
        const std::string raw = (*i)[1];
        for (size_t at = 0; at < raw.size(); ++at)
            if (raw[at] == '\\') one += static_cast<char>(std::stoi(raw.substr(at + 2, 2), nullptr, 16)), at += 3;
            else one += raw[at];
        if (one.size() >= least) all.insert(one);
    }
    return all;
}
bool drawn(const std::string& text) { return std::find(g_drawn.begin(), g_drawn.end(), text) != g_drawn.end(); }
void once(const std::string& source) {
    VincoHook h = vtest::makeHook();
    h.fill = [](const VincoArea*, uint32_t) {};
    h.polygon = [](const float*, int, uint32_t) {};
    h.text = [](const char* s, float, float, const VincoTextLook*) { g_drawn.emplace_back(vhlang::screenText(s)); };
    const VincoHook* const before = vinco::hook;
    vinco::hook = &h;
    vhlang::load(source);

    const std::set<std::string> page = quotedIn(readAll(source + "/menu/redesign_layout.inc"), 1), all = [&] {
        std::string code;
        for (const char* file : {"menu.cpp", "vehicle_studio.inc", "weapon_studio.inc", "wardrobe_studio.inc", "inspect_studio.inc", "extra_rows.inc", "game_state.inc", "platform_pages.inc"}) code += readAll(source + "/menu/" + file);
        return quotedIn(code, 4);
    }();
    std::set<std::string> colours;
    textcore::Lines clothing(source + "/VINCO_Clothing.tsv");
    for (std::string_view line; clothing.next(line);)
        for (const std::string& cell : textcore::splitTabs(line))
            if (cell.size() > 1 && cell.size() < 80 && cell.compare(0, 2, "0x") != 0) colours.insert(cell);
    check("once: the texts are there", page.size() > 300 && all.size() > 3000 && colours.size() > 500 && page.count("DOWN") && colours.count("Teal"),
          std::to_string(page.size()) + ", " + std::to_string(all.size()) + ", " + std::to_string(colours.size()));
    for (int lang = vhlang::DE; lang < vhlang::kCount; ++lang) {
        vhlang::current() = lang;
        const std::string in = std::string("once: ") + vhlang::kCode[lang] + ": ";
        size_t twice = 0;  // so many of them would become another text the second time: else this test proves nothing
        std::string wrong;
        const auto draws = [&](const std::string& what, const std::string& want, auto draw) {
            g_drawn.clear();
            draw();
            twice += vhlang::tr(want) != want;
            if (!drawn(want) && wrong.size() < 400) wrong += "[" + what + "] is [" + (g_drawn.empty() ? "" : g_drawn[0]) + "], not [" + want + "]  ";
        };
        for (const std::string& t : page) draws(t, vhlang::tr(t), [&] { vhui::button({0, 0, 900, 32}, t, vhui::kQuiet, 12.f); });
        check(in + "buttons", wrong.empty() && (twice > 0 || lang != vhlang::DE), wrong + std::to_string(twice));
        twice = 0, wrong.clear();
        for (const std::string& t : colours) draws(t, vhlang::tr(t), [&] { vhhub::T(vhui::cutTo(t, 12.f, 400.f), 0, 0, 12, vhui::kMuted); });
        check(in + "names of colours and pieces of clothing", wrong.empty() && (twice > 0 || lang != vhlang::DE), wrong + std::to_string(twice));
        twice = 0, wrong.clear();
        for (const std::string& t : all) {
            const std::string piece = vhfont::cut(vhlang::tr(t), 12.5f, 112.f);
            draws(t, piece, [&] { vhhub::TC(vhui::cutTo(t, 12.5f, 112.f), 0, 0, 30, 12.5f, vhui::kText); });
        }
        check(in + "the piece that is left of a text", wrong.empty() && twice > 0, wrong + std::to_string(twice));
        twice = 0, wrong.clear();
        for (const std::string& t : all)
            for (const auto& lines : {vhhub::wrapText(t, 24, 3), vhhub::wrapTo(t, 12.f, 140.f, 3)})
                for (const vhlang::Shown& line : lines) draws(t, line.text, [&] { vhhub::T(line, 0, 0, 12, vhui::kText); });
        check(in + "the lines of a text", wrong.empty() && twice > 0, wrong + std::to_string(twice));

        // the search fields take small letters, digits, blanks, - and .
        twice = 0, wrong.clear();
        size_t words = 0;
        for (const auto& entry : vhlang::detail::store().table[lang]) {
            const std::string& t = entry.first;
            if (t.size() > 24 || t.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789 -.") != std::string::npos) continue;
            ++words;
            for (const bool caret : {true, false})
                draws(t, t + (caret ? "|" : ""), [&] { vhhub::TC(vhui::typedText(t, 15, 700, caret), 0, 0, 30, 15, vhui::kText); });
        }
        check(in + "what is typed stays what it is", wrong.empty() && twice > 500 && words > 500, wrong + std::to_string(twice) + " of " + std::to_string(words));
        wrong.clear();
        for (const std::string t : {"car", "police", "on", "weapon"}) {
            vhui::FrameView frame;
            frame.searchText = t, frame.searchActive = frame.caret = true;
            draws("header " + t, t + "|", [&] { vhui::drawFrame(frame, {}, nullptr); });
            frame.searchActive = frame.caret = false;
            draws("header, kept " + t, t, [&] { vhui::drawFrame(frame, {}, nullptr); });
            vhhub::NameDialogView name;
            name.text = t;
            for (const bool caret : {true, false}) name.caret = caret, draws("name of a model " + t, t + (caret ? "|" : ""), [&] { vhhub::drawNameDialog(name, nullptr, 0); });
            vhui::RowView row;
            row.label = "Name: " + t + "_", row.typing = true;
            draws("row " + t, (lang == vhlang::ES ? "Nombre: " : "Name: ") + t + "_", [&] { vhui::drawRow({0, 0, 900, 56}, row); });
            // the same row among the results of the search, and the title of the panel beside them
            const std::string typed = (lang == vhlang::ES ? "Nombre: " : "Name: ") + t + "_", arrow = "  \xE2\x80\xBA  ";
            for (const std::string path : {"VEHICLES" + arrow + "Driving", "TRAVEL" + arrow + "Places" + arrow + "Save this position"}) {
                row.path = path;
                if (vhlang::tr(path) == path) wrong += " [no translation of " + path + "]";
                draws("result " + t, vhlang::tr(path) + arrow + typed, [&] { vhui::drawRow({0, 0, 1100, 56}, row); });
            }
            vhui::InspectorView panel;
            panel.title = row.label, panel.typing = true;
            draws("panel " + t, typed, [&] { vhui::drawInspector(vhui::inspectorPanel(), panel); });
        }
        check(in + "the fields with it", wrong.empty(), wrong);

        // What is not translated yet still is, also after a text that was.
        g_drawn.clear();
        vhhub::T(vhlang::Shown{"DOWN"}, 0, 0, 12, vhui::kText), vhhub::T("DOWN", 0, 0, 12, vhui::kText);
        check(in + "an English text is translated on its way", g_drawn.size() == 2 && g_drawn[0] == "DOWN" && g_drawn[1] == vhlang::tr(std::string("DOWN")) && g_drawn[1] != "DOWN");
    }
    vhlang::current() = vhlang::DE;
    const std::string down = vhlang::tr(std::string("DOWN"));
    {
        const vhlang::AsItIs outer;
        { const vhlang::AsItIs inner; }
        same("once: the inner one leaves the outer one alone", vhlang::screenText("DOWN"), "DOWN");
        vhlang::screenTextBegin();
        same("once: a new tick begins with the language", vhlang::screenText("DOWN"), down);
    }
    same("once: and it ends with it", vhlang::screenText("DOWN"), down);
    vhlang::current() = vhlang::EN;
    vinco::hook = before;
    {  // the menu tells both of them that a name is being typed
        const std::string menu = readAll(source + "/menu/menu.cpp");
        for (const std::string view : {"vhui::RowView rowViewFor(", "vhui::InspectorView inspectorFor("}) {
            const size_t from = menu.find(view), end = menu.find("\n}", from);
            check("typing: " + view + "...)", from != std::string::npos && menu.substr(from, end - from).find("v.typing = takesName(item.caption);") != std::string::npos);
        }
    }
    check("once: the overlay asks for it", readAll(source + "/menu/launch_screen.inc").find("overlaySetTextFilter(&vhlang::screenText);") != std::string::npos &&
                                               readAll(source + "/menu/menu.cpp").find("vhlang::screenTextBegin();") != std::string::npos);
}

// The names on the tiles of the two workshops: two lines, as wide as the tile (drawTile in both files).
void tiles(const std::string& source) {
    size_t names = 0, whole = 0;
    std::string wide, lost;
    std::vector<std::string> all;
    textcore::Lines list(source + "/VINCO_Workshop.tsv");
    for (std::string_view line; list.next(line);)
        for (const std::string& cell : textcore::splitTabs(line))
            if (cell.find(' ') != std::string::npos) all.push_back(cell);
    for (const float most : {132.f, 160.f, 150.f})
        for (const std::string& name : all) {
            ++names;
            // How many lines the words need, one after the other.
            float at = 0.f;
            int lines = 1;
            bool longWord = false;
            for (const std::string& word : textcore::splitList(name, ' ')) {
                const float w = vhfont::width(word, 13.5f), blank = at > 0.f ? vhfont::width(" ", 13.5f) : 0.f;
                longWord = longWord || w > most;
                if (at > 0.f && at + blank + w > most) ++lines, at = w;
                else at += blank + w;
            }
            std::string joined;
            const auto got = vhhub::wrapTo(name, 13.5f, most, 2);
            for (const vhlang::Shown& line : got) {
                if (vhfont::width(line.text, 13.5f) > most + 0.01f || got.size() > 2) wide = line.text;
                joined += (joined.empty() ? "" : " ") + line.text;
            }
            if (longWord || lines > 2) continue;
            ++whole;
            std::string plain;
            for (const std::string& word : textcore::splitList(name, ' ')) plain += (plain.empty() ? "" : " ") + word;
            if (joined != plain) lost = name + " -> " + joined;
        }
    check("tiles: no line is wider than the tile", names > 20000 && wide.empty(), std::to_string(names) + " " + wide);
    check("tiles: a name that has room in two lines is all there", whole > 10000 && lost.empty(), std::to_string(whole) + " " + lost);
    const auto shown = vhhub::wrapTo("Aleutian livery lyr2 double stripe 001", 13.5f, 132.f, 2);
    check("tiles: with the number that tells one from the next", shown.size() == 2 && shown[0].text + " " + shown[1].text == "Aleutian livery lyr2 double stripe 001", shown.empty() ? "" : shown.back().text);
    const std::string cars = readAll(source + "/menu/vehicle_studio.inc"), guns = readAll(source + "/menu/weapon_studio.inc");
    check("tiles: the vehicle workshop does it that way", cars.find("wrapTo(n.name, 13.5f, r.w - 18, 2)") != std::string::npos && cars.find("wrapText(n.name") == std::string::npos);
    check("tiles: the weapon workshop, too", guns.find("px, r.w - 20, 2)") != std::string::npos && guns.find("wrapText(name") == std::string::npos);
    std::string counted;  // descriptions in a column of fixed width: measured as well, a line of narrow letters has room for more of them
    for (const char* const file : {"catalogue_view", "character_studio", "redesign_view", "session_stats", "vehicle_studio", "weapon_studio"})
        if (const std::string text = readAll(source + "/menu/" + file + ".inc"); text.empty() || text.find("wrapText(") != std::string::npos) counted += std::string(" ") + file;
    check("descriptions: no page or studio counts letters for its lines", counted.empty(), counted);
}

// The menu's own files: nobody guesses from the number of letters where a text ends, and nobody cuts a text for the screen by its bytes
// (a key in hex digits with its middle left out is none).
void oneHelper(const std::string& source) {
    const std::regex guessed(R"(\bclip\(|\b(T|TC|TCin|text|wText)\((vinco::)?shorten\()"), bytes(R"re(substr\(0, *\d+\) *\+ *"(\.\.\.|\\xE2\\x80\\xA6)" *[;)])re");
    const auto hits = [](const std::string& line, const std::regex& what) { return std::regex_search(line, what); };
    check("one helper: the search finds what it looks for", hits("    return vhui::clip(s, static_cast<size_t>(std::max(4.f, w / (px * 0.52f))));", guessed) &&
                                                               hits("if (name.size() > 26) name = name.substr(0, 25) + \"...\";", bytes) &&
                                                               hits("TC(clip(row.label, row.kind == 2 ? 21 : 34), r.x + 12,", guessed) && hits("vhhub::T(shorten(line, 170), x, y,", guessed) &&
                                                               !hits("notify(shorten(why, 80));", guessed) && !hits("vhui::cutTo(name, 13, w)", guessed));
    int files = 0;
    std::string guesses, halves, own, carets;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(source + "/menu")) {
        const std::string ending = entry.path().extension().string();
        if (ending != ".inc" && ending != ".h" && ending != ".cpp") continue;
        ++files;
        std::ifstream in(entry.path(), std::ios::binary);
        int number = 0;
        for (std::string line; std::getline(in, line);) {
            const std::string at = entry.path().filename().string() + " " + std::to_string(++number) + "  ";
            if ((line.find("clip(") != std::string::npos || line.find("shorten(") != std::string::npos) && hits(line, guessed)) guesses += at;
            if (line.find("substr(0") != std::string::npos && hits(line, bytes)) halves += at;
            if (line.find("? \"|\"") != std::string::npos && line.find("Shown{") == std::string::npos && line.find("shown.text +=") == std::string::npos && line.find("if (caret)") == std::string::npos) carets += at;
            if (line.find(" fit(const std::string& ") != std::string::npos && line.find("vhfont::cut(") == std::string::npos && line.find("vhui::cutTo(") == std::string::npos && line.find("return fitShown(") == std::string::npos) own += at;
        }
    }
    check("one helper: nobody guesses a width from the number of letters", files > 100 && guesses.empty(), guesses);
    check("one helper: no text for the screen is cut by its bytes", halves.empty(), halves);
    check("one helper: the screens' fit() is the shared cut", own.empty(), own);
    check("one helper: a typed text with its caret is never looked up", carets.empty(), carets);
}
}  // namespace

int main(int argc, char** argv) {
    const std::string source = argc > 1 ? argv[1] : ".";
    cutting(), numbers(), things(source), footLine(source), miniBar(source), once(source), tiles(source), oneHelper(source);
    return vtest::finish("textfittest");
}
