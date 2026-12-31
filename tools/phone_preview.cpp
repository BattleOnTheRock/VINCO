// Draws the apps on the phone (menu/phone_core.h) without the game: prints what it draws (preview_records.h); tools/launch_preview.py
// turns that into a picture. Usage: phone_preview <scene> <lang 0|1|2> <source folder> [width of the glass] [size of the words]
// With a size of the words (1 = normal) it is the larger phone of 2026-12-26, at its place; without one the phone as before.
// With tabs (2026-12-30): scene house, house:<house>[:<tab>[:<rows down>[:<enter>]]] with the real pages of the folder VINCO_PHONE_PAGES (phonepagestest -pages), and any
// scene with VINCO_PHONE_LOOK = tabs, tabs-light or tabs-strong (High contrast). VINCO_PHONE_SKY = <hour>,<weather 0 to 7> for the home screen.
// More scenes: input, number (writing), call, rings (somebody on the line), strip, strip-long (a message of the app).
// A width of 0, 1 or 2: the size of the settings, at the place beside a slanted handset (spotOf), over the picture given to launch_preview.py; scene hint: only the line with our key.
// scene: home, bank, bill, ask, invest, stock, papers, mail, or file:<page>, a real page of a mod written by tests/phone_dump.lua:
// first line the title, then a line for each item, with tabs: kind, tone, text, sub, right, act, danger, value, points, fields, open, picture, face
// Pictures of the libraries come from the index of the source folder; launch_preview.py finds their pages in the folder VINCO_PICTURES (else they
// stay a grey field). scene cards, ads, garage: with pictures; garage-half: scrolled so that one is half out of view.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../menu/phone_core.h"
#include "../menu/theme.h"
#include "../menu/thumb_atlas.h"
#include "preview_records.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace vhphone;
static int g_cuts = 0;
static Item make(int kind, const char* t, const char* right = "", const char* sub = "", int tone = 0, int act = -1, const char* open = "") {
    Item i;
    i.kind = kind, i.text = t, i.right = right, i.sub = sub, i.tone = tone, i.act = act, i.open = open;
    return i;
}
static std::string g_scene;
static char g_clock[8] = "14:32";
static std::vector<std::string> cut(const std::string& s, char by) {
    std::vector<std::string> out(1);
    for (const char ch : s) if (ch == by) out.emplace_back(); else out.back() += ch;
    return out;
}
static bool fromFile(const std::string& name, Page& p) {
    std::ifstream in(name, std::ios::binary);
    std::string line;
    if (!std::getline(in, p.title)) return false;
    static const char* const kKinds[] = {"row", "head", "section", "text", "button", "step", "bar", "chart", "card", "photo", "input", "switch", "choice", "notice"};
    static const char* const kTones[] = {"plain", "good", "warn", "bad", "quiet"};
    static const int kTone[] = {vhnote::T_PLAIN, vhnote::T_GOOD, vhnote::T_WARN, vhnote::T_BAD, vhnote::T_QUIET};
    while (std::getline(in, line)) {
        const auto f = cut(line, '\t');
        if (f.size() < 11) continue;
        Item i = make(0, f[2].c_str(), f[4].c_str(), f[3].c_str(), 0, f[5] == "1" ? 1 : -1, f[10].c_str());
        for (int k = 0; k < static_cast<int>(std::size(kKinds)); ++k) if (f[0] == kKinds[k]) i.kind = k;
        for (int k = 0; k < 5; ++k) if (f[1] == kTones[k]) i.tone = kTone[k];
        i.danger = f[6] == "1", i.value = static_cast<float>(std::atof(f[7].c_str()));
        if (f.size() > 12) i.picture = f[11], i.face = f[12] == "1";
        if (f.size() > 13) i.typed = f[13];
        if (f.size() > 16) {
            for (const char m : f[14]) i.half |= m == 'h', i.top |= m == 't', i.paper |= m == 'p', i.search |= m == 's';
            i.chosen = std::atoi(f[15].c_str()), i.why = f[16];
        }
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
    } else if (g_scene == "cards") {
        p.title = "Documents";
        Item c = make(Item::CARD, "Driving licence", "valid", "Lucia", T_GOOD);
        c.face = true, c.fields = {{"Number", "L3F2-D1084"}, {"Since", "day 12"}, {"Allows", "Cars, motorcycles"}, {"Points", "3 of 12"}}, put(c);
        c = make(Item::CARD, "Purchase contract", "signed", "Vapid Stanier", T_GOOD);
        c.picture = "stanier", c.fields = {{"Price", "$9,400"}, {"Seller", "Kim"}, {"Mileage", "84,000 mi"}}, put(c);
        c = make(Item::CARD, "Day pass", "valid", "Bus and rail", T_GOOD), c.fields = {{"Runs out", "midnight"}}, put(c);
        put(make(Item::ROW, "Lead me there", "", "", 0, 1));
    } else if (g_scene == "ads") {
        p.title = "Small ads";
        put(make(Item::SECTION, "Cars"));
        const char* const cars[][4] = {{"Bravado Banshee", "banshee", "$24,500", "Kim \xC2\xB7 One owner"}, {"Vapid Stanier", "stanier", "$9,400", "Rosa \xC2\xB7 Smells of dog"}, {"Something new", "no_such_model", "$1,200", "Without a picture"}};
        for (const auto& k : cars) { Item i = make(Item::ROW, k[0], k[2], k[3], 0, -1, "a"); i.picture = k[1], put(i); }
        Item i = make(Item::ROW, "Pistol", "sold", "Private", T_QUIET, 3);
        i.picture = "weapon_pistol_service", i.why = "Somebody was faster", put(i);
        i = make(Item::STEP, "How many", "2", "Boxes", 0, 1), i.picture = "weapon_pistol_service", put(i);
    } else if (g_scene.rfind("garage", 0) == 0) {
        p.title = "Garage";
        Item c = make(Item::PHOTO, "Bravado Banshee", "120 m", "Left at 14:00, Ocean Beach");
        c.picture = "banshee", put(c);
        put(make(Item::TEXT, "The way leads to where you got out. The game clears cars away that nobody owns.", "", "", T_QUIET));
        put(make(Item::BUTTON, "Lead me there", "", "", 0, 1));
        put(make(Item::SECTION, "Papers"));
        for (int n = 0; n < 4; ++n) put(make(Item::ROW, "Purchase contract", "", "signed", 0, 2 + n));
        c.picture = "no_such_model", c.act = 9, put(c);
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
// The pages of the folder: "economy.bank__bills.txt" is the page "bills" of that app.
static std::string pageFile(const std::string& folder, const std::string& app, const std::string& path) {
    std::string name = app + " /" + path;
    for (char& ch : name) if (std::strchr("/:|#*?<>\"\\ ", ch)) ch = '_';
    for (int n = 99; n > 1; --n) if (const std::string late = folder + "/" + name + "~" + std::to_string(n) + ".txt"; std::filesystem::exists(late)) return late;  // as it was last
    return folder + "/" + name + ".txt";
}
int main(int argc, char** argv) {
    g_scene = argc > 1 ? argv[1] : "home";
    if (argc > 3) vhlang::load(argv[3]);
    vhlang::current() = argc > 2 ? std::atoi(argv[2]) : 0;
    const float w = argc > 4 ? static_cast<float>(std::atof(argv[4])) : 437.f, h = w * 1.56f;
    Canvas c{preview::rect, preview::shape, preview::text, nullptr, false, &g_cuts};
    c.blend = preview::blend;
    const auto env = [](const char* name) { const char* v = std::getenv(name); return std::string(v ? v : ""); };
    const std::string look = env("VINCO_PHONE_LOOK"), pages = env("VINCO_PHONE_PAGES");
    const bool large = argc > 5, beside = w < 3.f || large;
    {
        const preview::StandIn mark;
        if (beside) preview::picture(0, 0, 0, 1, 1, 1);
        else preview::rect(0, 0, 1, 1, 0x8296A4FF), preview::rect(0, 0.6f, 1, 0.4f, 0x66645CFF);
    }
    const float nothing[4] = {};
    const Spot spot = spotOf(false, nothing, nothing, !large, static_cast<int>(w), large, large);
    const Box glass = beside ? spot.glass : Box{(kW - w) / 2, (kH - h) / 2, w, h};
    if (g_scene == "hint") return hint(c, spot.hintX, spot.hintY, "K", vhlang::tr("More apps"), 5, spot.hintLeft), 0;
    Phone p;
    p.style({large, large ? static_cast<float>(std::atof(argv[5])) : 1.f, true, !look.empty(), 0.3f});
    if (look == "tabs-light" || look == "tabs-strong") {
        const auto mode = look == "tabs-light" ? vhtheme::LIGHT : vhtheme::HIGH_CONTRAST;
        p.skin(vhpanel::panelSkin(false, [mode](uint32_t rgba) { return vhtheme::detail::convert(mode, rgba); }));
    }
    if (!look.empty()) {
        const std::string sky = env("VINCO_PHONE_SKY");
        static const char* const kWords[] = {"", "Clear", "Partly cloudy", "Overcast", "Rain", "Thunderstorm", "Fog", "Snowfall"};
        const float hour = sky.empty() ? 18.78f : static_cast<float>(std::atof(sky.c_str()));
        const int kind = sky.find(',') == std::string::npos ? 1 : std::clamp(std::atoi(sky.c_str() + sky.find(',') + 1), 0, 7);
        p.around({dateText(1, 21, 4, 2025, vhlang::current()), kWords[kind], "Ocean Beach", kind, hour});
        std::snprintf(g_clock, sizeof g_clock, "%02d:%02d", static_cast<int>(hour), static_cast<int>((hour - std::floor(hour)) * 60.f + 0.5f));
    }
    struct Sign { const char* key; const char* name; int icon, badge; uint32_t colour; };
    for (const Sign& s : {Sign{"contacts", "Contacts", I_CALL, 0, 0x3B8B6E}, Sign{"mail", "Mail", I_MAIL, 2, 0x9A4F5C}, Sign{"web", "Browser", I_GLOBE, 0, 0x44617F}, Sign{"bank", "Bank", I_BANK, 3, 0x2F6F8F},
                          Sign{"invest", "Invest", I_CHART, 0, 0x3E7F5B}, Sign{"taxes", "Taxes", I_TAX, 0, 0x8A6A2F}, Sign{"papers", "Licences", I_CARD, 0, 0x5A5F9E},
                          Sign{"docs", "Documents", I_NOTE, 0, 0x7A6A55}, Sign{"rides", "Rides", I_CAR, 0, 0xB8892B}, Sign{"market", "Backroom", I_BAG, 0, 0x4A3B57}, Sign{"city", "City", I_SHIELD, 0, 0x2F7A7A}}) {
        App a;
        a.key = s.key, a.name = s.name, a.icon = s.icon, a.badge = s.badge, a.colour = s.colour, a.fill = fill;
        p.add(a);
    }
    if (g_scene.rfind("house", 0) == 0 || g_scene.rfind("at|", 0) == 0) {
        for (const char* key : {"contacts", "mail", "web", "bank", "invest", "taxes", "papers", "docs", "rides", "market", "city"}) p.remove(key);
        const std::map<std::string, int> numbers = {{"phone.mail", 3}, {"economy.bank", 2}, {"phone.contacts", 1}, {"backroom.market", 1}};
        std::set<std::string> apps;
        for (const auto& e : std::filesystem::directory_iterator(pages)) if (e.path().extension() == ".txt") apps.insert(e.path().stem().string().substr(0, e.path().stem().string().find("__")));
        apps.insert("vinco:notes");
        for (const std::string& key : apps) {
            App a;
            a.key = key == "vinco:notes" ? key : key == "my-plane.hangar" ? "my-plane:hangar" : "better-life:" + key, a.name = key, a.inside = key == "vinco:notes", a.icon = I_NOTE;
            if (const auto n = numbers.find(key); n != numbers.end()) a.badge = n->second;
            a.fill = [pages, key](const std::string& path, Page& out) { return fromFile(pageFile(pages, key, path), out); };
            p.add(a);
        }
    }
    // the pictures: by name from the lists of the source, as library_pictures.inc finds them in the menu
    vhthumbs::AtlasIndex index;
    std::map<std::string, std::string> keys;
    if (argc > 3) {
        const std::filesystem::path folder = std::filesystem::u8path(argv[3]);
        const auto whole = [&](const char* name) { std::ifstream in(folder / name, std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), {}); };
        index.Parse(whole("VINCO_Thumbs.tsv"));
        const std::string all = whole("VINCO_ModelNames.tsv");
        textcore::Lines lines = textcore::Lines::of(all);
        for (std::string_view line; lines.next(line);) {  // "Banshee (banshee)": the name in brackets
            const auto cell = textcore::cells(line, '\t');
            if (cell.size() < 4) continue;
            const std::string name(cell[3]);
            const size_t at = name.rfind('(');
            keys.emplace(at == std::string::npos ? name : name.substr(at + 1, name.size() - at - 2), std::string(cell[2]));
        }
    }
    p.pictures([&](const std::string& what, float x, float y, float w2, float h2, float from, float to) {
        vhthumbs::TileRef ref;
        const auto key = keys.find(what);
        char hash[16];
        std::snprintf(hash, sizeof hash, "0x%08X", textcore::nameHash(what));
        const auto found = [&](const char* type, const char* kind, const std::string& id) {
            if (!index.Find(type, kind, id, ref)) return false;
            const vhthumbs::SourceRect part = vhthumbs::partOf(vhthumbs::tileRect(ref.tile), from, to);
            preview::tile(vhthumbs::AtlasIndex::PageFile(type, ref.page).c_str(), part.x, part.y, part.w, part.h, x, y, w2, h2);
            return true;
        };
        for (const char* type : {"vehicle", "ped", "animal", "object"}) if (found(type, "spawn_key64", key == keys.end() ? what : key->second)) return true;
        return found("weapon", "native_hash32", hash) || found("clothing", "native_hash32", what);
    });
    p.open();
    const auto wait = [&] { for (int i = 0; i < 10; ++i) p.tick(0.05f, {}, glass); };
    const auto press = [&](int k) { wait(); Input in; in.keys = {k}; p.tick(0.01f, in, glass); };
    wait();
    if (g_scene.rfind("at|", 0) == 0) {  // at|<app>|<page as its file is named>: any page of the folder
        const size_t bar = g_scene.find('|', 3);
        if (!p.openApp("better-life:" + g_scene.substr(3, bar - 3), g_scene.substr(bar + 1))) return std::fprintf(stderr, "no such page: %s\n", g_scene.c_str()), 1;
        wait();
    } else if (const auto want = cut(g_scene, ':'); want[0] == "house") {
        if (want.size() > 1 && !p.openHouse(want[1], want.size() > 2 ? want[2] : "")) return std::fprintf(stderr, "no such house or tab: %s\n", g_scene.c_str()), 1;
        if (want.size() > 3) for (int i = 0; i < std::atoi(want[3].c_str()); ++i) press(K_DOWN);
        if (want.size() > 4) press(K_ENTER);
        wait();
    } else if (g_scene != "home") p.openApp("bank"), wait();
    if (g_scene == "ask") press(K_DOWN), press(K_ENTER), wait();
    if (g_scene == "papers") press(K_DOWN);
    if (g_scene == "garage-half") { wait(); Input in; in.wheel = -1; p.tick(0.01f, in, glass); }
    if (g_scene == "input" || g_scene == "number") {
        Writing word;
        const bool number = g_scene == "number";
        word.title = number ? "Bank" : "Licences", word.text = number ? "How much" : "The name on your papers", word.typed = number ? "250" : "Lucia Cam", word.most = number ? 6 : 24, word.number = number;
        p.write(std::move(word)), wait(), press(K_CHAR + (number ? '0' : 'i')), wait();
    }
    if (g_scene == "call" || g_scene == "rings") {
        vhnote::Ask a;
        a.kind = vhnote::CALL, a.name = g_scene == "call" ? "Control room" : "Taxi office", a.seconds = 25.f;
        a.text = g_scene == "call" ? "Emergency control room. What happened?" : "Your cab is here.";
        if (g_scene == "call") a.options = {{"crash", "There was an accident", "", "", false}, {"fire", "Something is burning", "", "", false}, {"collapse", "Somebody is lying here", "", "", false}, {"violence", "Somebody was attacked", "", "", false}};
        else a.yes = "I am coming", a.no = "Not now";
        p.ring(std::move(a), g_scene == "call" ? I_SHIELD : I_CAR, g_scene == "call"), wait();
    }
    if (g_scene.rfind("strip", 0) == 0) {
        vhnote::Note n;
        n.kind = g_scene == "strip" ? vhnote::RECEIPT : vhnote::ALARM;
        n.text = vhlang::tr(g_scene == "strip" ? "Bank: $1,250 is back in your account. Save the game" : "Bank: where does all this money come from? Your account is frozen for 5 days while we look into it");  // as told() of menu/phone.inc
        whoAbove(n);
        p.strip(n), wait();
    }
    if (g_scene == "home" && !large) hint(c, glass.x + glass.w, glass.y - 34.f, "K", vhlang::tr("More apps"), 5);
    rim(c, glass, large, look.empty() ? 1.f : 0.72f);
    p.draw(c, glass, g_clock, "VINC\xC3\x98");
    std::fprintf(stderr, "%s: %d shortened\n", g_scene.c_str(), g_cuts);
    return 0;
}
