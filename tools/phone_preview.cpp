// Draws the apps on the phone (menu/phone_core.h) without the game: prints what it draws (preview_records.h); tools/launch_preview.py
// turns that into a picture. Usage: phone_preview <scene> <lang 0|1|2> <source folder> [width of the glass]
// A width of 0, 1 or 2: the size of the settings, at the place beside a slanted handset (spotOf), over the picture given to launch_preview.py; scene hint: only the line with our key.
// scene: home, bank, bill, ask, invest, stock, papers, mail, or file:<page>, a real page of a mod written by tests/phone_dump.lua:
// first line the title, then a line for each item, with tabs: kind, tone, text, sub, right, act, danger, value, points, fields, open
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/phone_core.h"
#include "preview_records.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>

using namespace vhphone;
static int g_cuts = 0;
static Item make(int kind, const char* t, const char* right = "", const char* sub = "", int tone = 0, int act = -1, const char* open = "") {
    Item i;
    i.kind = kind, i.text = t, i.right = right, i.sub = sub, i.tone = tone, i.act = act, i.open = open;
    return i;
}
static std::string g_scene;
static std::vector<std::string> cut(const std::string& s, char by) {
    std::vector<std::string> out(1);
    for (const char ch : s) if (ch == by) out.emplace_back(); else out.back() += ch;
    return out;
}
static bool fromFile(const std::string& name, Page& p) {
    std::ifstream in(name, std::ios::binary);
    std::string line;
    if (!std::getline(in, p.title)) return false;
    static const char* const kKinds[] = {"row", "head", "section", "text", "button", "step", "bar", "chart", "card"};
    static const char* const kTones[] = {"plain", "good", "warn", "bad", "quiet"};
    static const int kTone[] = {vhnote::T_PLAIN, vhnote::T_GOOD, vhnote::T_WARN, vhnote::T_BAD, vhnote::T_QUIET};
    while (std::getline(in, line)) {
        const auto f = cut(line, '\t');
        if (f.size() < 11) continue;
        Item i = make(0, f[2].c_str(), f[4].c_str(), f[3].c_str(), 0, f[5] == "1" ? 1 : -1, f[10].c_str());
        for (int k = 0; k < 9; ++k) if (f[0] == kKinds[k]) i.kind = k;
        for (int k = 0; k < 5; ++k) if (f[1] == kTones[k]) i.tone = kTone[k];
        i.danger = f[6] == "1", i.value = static_cast<float>(std::atof(f[7].c_str()));
        if (!f[8].empty()) for (const auto& v : cut(f[8], ',')) i.points.push_back(static_cast<float>(std::atof(v.c_str())));
        if (!f[9].empty()) for (const auto& v : cut(f[9], '|')) if (const auto kv = cut(v, '='); kv.size() == 2) i.fields.emplace_back(kv[0], kv[1]);
        p.items.push_back(std::move(i));
    }
    return true;
}
static bool fill(const std::string&, Page& p) {
    using vhnote::T_GOOD;
    using vhnote::T_WARN;
    using vhnote::T_BAD;
    using vhnote::T_QUIET;
    const auto put = [&](Item i) { p.items.push_back(std::move(i)); };
    if (g_scene.rfind("file:", 0) == 0) return fromFile(g_scene.substr(5), p);
    if (g_scene == "bill" || g_scene == "ask") {
        p.title = "Loan and credit";
        Item b = make(Item::BAR, "Credit score 684", "good", "", T_GOOD);
        b.value = 0.7f, put(b);
        put(make(Item::TEXT, "Paying in time lifts it, a late bill costs fifteen points. It decides what you can borrow and at what rate."));
        put(make(Item::STEP, "How much", "$1,000", "Up to $2,500", 0, 1));
        b = make(Item::BUTTON, "Take the loan", "", "", 0, 2), b.confirm = "Borrow $1,000 for 10 days at 2.0 % a day? The first instalment comes tomorrow.", put(b);
        put(make(Item::SECTION, "The last way out"));
        b = make(Item::BUTTON, "Declare bankruptcy", "", "", 0, 3), b.danger = true, put(b);
    } else if (g_scene == "invest") {
        p.title = "Invest";
        put(make(Item::HEAD, "All of it", "$14,380", "Account $8,420, wallet $310"));
        put(make(Item::SECTION, "Deposits"));
        put(make(Item::ROW, "Savings", "$5,000", "0.2 % a day, safe", 0, -1, "a"));
        put(make(Item::ROW, "Index fund", "$2,480", "0.4 % a day on average, small ups and downs", 0, -1, "a"));
        put(make(Item::ROW, "Fixed deposits", "$2,030", "More interest, but it is locked", 0, -1, "a"));
        put(make(Item::SECTION, "Shares"));
        put(make(Item::ROW, "Palmline Rail", "$1,240", "$43.10, a day +1.4 %", T_GOOD, -1, "a"));
        put(make(Item::ROW, "Neon Coast Pictures", "", "$58.72, a day -3.1 %", T_BAD, -1, "a"));
    } else if (g_scene == "stock") {
        p.title = "Neon Coast Pictures";
        Item c = make(Item::CHART, "Films, up and down", "$58.72", "", T_BAD);
        for (int i = 0; i < 48; ++i) c.points.push_back(61.f + 3.f * std::sin(static_cast<float>(i) * 0.4f) - static_cast<float>(i) * 0.06f + static_cast<float>((i * 7) % 5) * 0.4f);
        put(c);
        put(make(Item::ROW, "Yours", "$587", "10.00 shares, bought for $610", T_BAD));
        put(make(Item::STEP, "How much", "$1,000", "", 0, 1)), put(make(Item::STEP, "From", "Account", "", 0, 2));
        put(make(Item::BUTTON, "Buy", "", "", 0, 3)), put(make(Item::ROW, "Sell half", "$294", "", 0, 4)), put(make(Item::ROW, "Sell all", "$587", "", 0, 5));
    } else if (g_scene == "papers") {
        p.title = "Licences";
        Item c = make(Item::CARD, "Driving licence", "valid", "Lucia", T_GOOD);
        c.fields = {{"Number", "L3F2-D1084"}, {"Since", "day 12"}, {"Allows", "Cars, motorcycles"}, {"Points", "3 of 12"}}, put(c);
        put(make(Item::ROW, "Driving licence", "valid", "", T_GOOD, -1, "a"));
        put(make(Item::ROW, "Gun permit", "being checked", "", T_WARN, -1, "a"));
        put(make(Item::ROW, "Boating licence", "none", "", T_QUIET, -1, "a")), put(make(Item::ROW, "Pilot licence", "none", "", T_QUIET, -1, "a"));
        put(make(Item::ROW, "Vehicle papers", "2 cars", "", 0, -1, "a"));
        put(make(Item::ROW, "If the police stop you now", "trouble", "Missing: insurance", T_BAD));
    } else if (g_scene == "mail") {
        p.title = "Mail";
        put(make(Item::ROW, "Leonida tax office", "new", "Your bill, $214", T_GOOD, -1, "a")), put(make(Item::ROW, "Motor vehicle office", "new", "Congratulations", T_GOOD, -1, "a"));
        put(make(Item::ROW, "Bank", "14:20", "Your fixed deposit is ready", T_QUIET, -1, "a")), put(make(Item::ROW, "Landlord", "09:05", "Last reminder", T_QUIET, -1, "a"));
        Item d = make(Item::ROW, "Delete all letters", "", "", 0, 1);
        d.danger = true, put(d);
    } else {
        p.title = "Bank";
        put(make(Item::HEAD, "Account", "$8,420", "Wallet $310"));
        put(make(Item::ROW, "Bills", "$364", "", T_WARN, -1, "a")), put(make(Item::ROW, "Loan and credit", "684", "", 0, -1, "a"));
        put(make(Item::ROW, "Insurance", "car", "", 0, -1, "a")), put(make(Item::ROW, "Bookings", "", "", 0, -1, "a"));
        put(make(Item::SECTION, "Today")), put(make(Item::ROW, "Came in", "$1,250", "", T_GOOD)), put(make(Item::ROW, "Went out", "$96", "", T_QUIET));
        put(make(Item::ROW, "Next accounting", "in 7 hours", "", T_QUIET));
    }
    return true;
}
int main(int argc, char** argv) {
    g_scene = argc > 1 ? argv[1] : "home";
    if (argc > 3) vhlang::load(argv[3]);
    vhlang::current() = argc > 2 ? std::atoi(argv[2]) : 0;
    const float w = argc > 4 ? static_cast<float>(std::atof(argv[4])) : 437.f, h = w * 1.56f;
    const Canvas c{preview::rect, preview::shape, preview::text, nullptr, false, &g_cuts};
    const bool beside = w < 3.f;
    {
        const preview::StandIn mark;
        if (beside) preview::picture(0, 0, 0, 1, 1, 1);
        else preview::rect(0, 0, 1, 1, 0x8296A4FF), preview::rect(0, 0.6f, 1, 0.4f, 0x66645CFF);
    }
    const float nothing[4] = {};
    const Spot spot = spotOf(false, nothing, nothing, true, static_cast<int>(w));
    const Box glass = beside ? spot.glass : Box{(kW - w) / 2, (kH - h) / 2, w, h};
    if (g_scene == "hint") return hint(c, spot.hintX, spot.hintY, "K", vhlang::tr("More apps"), 5, spot.hintLeft), 0;
    Phone p;
    struct Sign { const char* key; const char* name; int icon, badge; uint32_t colour; };
    for (const Sign& s : {Sign{"contacts", "Contacts", I_CALL, 0, 0x3B8B6E}, Sign{"mail", "Mail", I_MAIL, 2, 0x9A4F5C}, Sign{"web", "Browser", I_GLOBE, 0, 0x44617F}, Sign{"bank", "Bank", I_BANK, 3, 0x2F6F8F},
                          Sign{"invest", "Invest", I_CHART, 0, 0x3E7F5B}, Sign{"taxes", "Taxes", I_TAX, 0, 0x8A6A2F}, Sign{"papers", "Licences", I_CARD, 0, 0x5A5F9E},
                          Sign{"docs", "Documents", I_NOTE, 0, 0x7A6A55}, Sign{"rides", "Rides", I_CAR, 0, 0xB8892B}, Sign{"market", "Backroom", I_BAG, 0, 0x4A3B57}, Sign{"city", "City", I_SHIELD, 0, 0x2F7A7A}}) {
        App a;
        a.key = s.key, a.name = s.name, a.icon = s.icon, a.badge = s.badge, a.colour = s.colour, a.fill = fill;
        p.add(a);
    }
    p.open();
    const auto wait = [&] { for (int i = 0; i < 10; ++i) p.tick(0.05f, {}, glass); };
    const auto press = [&](int k) { wait(); Input in; in.keys = {k}; p.tick(0.01f, in, glass); };
    wait();
    if (g_scene != "home") p.openApp("bank"), wait();
    if (g_scene == "ask") press(K_DOWN), press(K_ENTER), wait();
    if (g_scene == "papers") press(K_DOWN);
    if (g_scene == "home") hint(c, glass.x + glass.w, glass.y - 34.f, "K", vhlang::tr("More apps"), 5);
    rim(c, glass);
    p.draw(c, glass, "14:32", "VINC\xC3\x98");
    std::fprintf(stderr, "%s: %d shortened\n", g_scene.c_str(), g_cuts);
    return 0;
}
