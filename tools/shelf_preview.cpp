// Draws the mod manager (menu/mod_shelf.h) without the game: prints what it draws, tools/launch_preview.py turns that into a picture.
//   shelf_preview <lang 0|1|2> <source folder> [list|grid|more|empty|links|askoff|askon] [mode look skin]
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <fstream>
#include <iterator>

#include "../menu/mod_links_view.h"
#include "../menu/mod_shelf.h"
#include "../tests/support/hook_table.h"
#include "preview_records.h"

int main(int argc, char** argv) {
    static VincoHook table = vtest::makeHook();
    table.fill = [](const VincoArea* a, uint32_t c) { preview::rect(a->x, a->y, a->w, a->h, c); };
    table.text = [](const char* s, float x, float y, const VincoTextLook* l) { preview::text(s, x, y, l->height, l->rgba, l->side); };
    table.polygon = [](const float* p, int n, uint32_t c) { preview::shape(p, n, c); };
    table.polygonBlend = [](const float* p, int n, uint32_t a, uint32_t b, float x0, float y0, float x1, float y1) { preview::blend(p, n, a, b, x0, y0, x1, y1); };
    vinco::hook = &table;
    if (argc > 2) vhlang::load(argv[2]);
    vhlang::current() = argc > 1 ? std::atoi(argv[1]) : 0;
    const std::string how = argc > 3 ? argv[3] : "list";
    vhtheme::mode() = argc > 4 ? std::atoi(argv[4]) : 0, vhtheme::look() = argc > 5 ? std::atoi(argv[5]) : 0, vhtheme::skin() = argc > 6 ? std::atoi(argv[6]) : 0;
    {
        const preview::StandIn mark;
        preview::rect(0, 0, 1, 0.6f, 0x6B5C8CFF), preview::rect(0, 0.6f, 1, 0.4f, 0x4A4550FF);
    }
    using namespace vhshelf;
    View v;
    v.tabs = {"My mods", "Order of loading", "Profiles", "Other loaders", "Check mods"};
    v.on = 7, v.off = 12, v.errors = 1, v.parts = 45, v.partsOn = 41, v.home = "Better Life", v.hasParts = true;
    v.categories = {{"All mods", 20, true}, {"Bundles", 1}, {"Life", 4}, {"Driving", 2}, {"Jobs", 6}, {"World", 4}, {"Tools", 2}, {"From others", 1}};
    v.filters = {0, 1, 2, 3, 4}, v.filterNames = {"All mods", "On", "Off", "Problems", "Favourites"};
    v.sort = "Category", v.origin = "All", v.grid = how == "grid";
    v.hints = {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Off / on"}, {"NUM 5", "Open"}, {"NUM 7/9", "View"}, {"ESC", "Back"}};
    v.state = "No problems found", v.total = 20, v.chosen = 0;
    const Tag running{"In testing", vhui::kMuted};
    v.mods = {{"Better Life", "Needs, homes, work, police and hospitals: a life in the city.", "1.1.0", "Bundles", {{"Bundles", categoryColour("Bundles")}, {"41 of 45 parts on", vhui::kBlue}, running}, true, false, false, true, true},
              {"Come back", "Missions, stores and people you can play again.", "1.0.2", "World", {{"World", categoryColour("World")}, running}, true, false, false, false, true},
              {"Courier", "Parcels from door to door, against the clock.", "1.0.0", "Jobs", {{"Jobs", categoryColour("Jobs")}, running}, false, false, false, false, true},
              {"Train driver", "Drive the trains of Leonida, with stops and passengers.", "1.0.0", "Driving", {{"Driving", categoryColour("Driving")}, {"Needs Labs", vhui::kAmber}}, false, false, false, false, true},
              {"Dog at your side", "A dog that walks with you, fetches and guards.", "1.0.1", "Life", {{"Life", categoryColour("Life")}, running}, true, false, false, true, true},
              {"My test mod", "Off: main.lua:12: attempt to call a nil value", "0.1", "From others", {{"From others", categoryColour("From others")}}, false, false, true},
              {"Photo mode", "A free camera with looks and depth.", "1.0.0", "Tools", {{"Tools", categoryColour("Tools")}}, true, false, false, false, true},
              {"City jobs", "Rubbish, buses, tow truck.", "1.0.0", "Jobs", {{"Jobs", categoryColour("Jobs")}}, false, false, false, false, true},
              {"Speed records", "Your fastest runs on marked roads.", "1.0.0", "Driving", {{"Driving", categoryColour("Driving")}}, true, false, false, false, true}};
    if (how == "empty") v.mods.clear(), v.total = 0, v.search = "helicopter", v.empty = "No mod matches. Clear the search, or choose All mods on the left.";
    const Hit none = [](const Rect&, int, int) {};
    drawFrame(v, none), drawOverview(v, none), drawMods(v, none);
    if (!v.mods.empty()) {
        Detail d;
        d.mod = v.mods[0], d.about = "Your life in the city: eat and sleep, buy a home, work, get hurt and get well again. Every part can be switched on by itself.";
        d.facts = {{S_BOX, "Version", "1.1.0"}, {S_USER, "Author", "VINC\xC3\x98"}, {S_GRID, "Category", "Bundles"}, {S_CHECK, "Maturity", "In testing"}};
        d.guide = true, d.more = how == "more";
        const auto [y, bottom] = drawDetail(v, d, none);
        drawAbilities({"Homes to buy, with a bed, a safe and a garage", "Police that writes reports, arrests and drives you to the station", "Ambulance, hospital and wounds that heal"}, kRightX + 22, y, kRightW - 44, bottom);
    } else panel(kDetailPanel);
    if (how == "links" || how.rfind("ask", 0) == 0) {  // the real links, with Market apps and a few others off
        std::ifstream in(std::string(argv[2]) + "/mods-builtin/scripts/better-life/links.txt", std::ios::binary);
        const vhlinks::Book book{vhlinks::parse(std::string((std::istreambuf_iterator<char>(in)), {}))};
        const auto ask = [&](const std::string& id) {
            std::string name = id == "licence" ? "Licence and wallet" : id == "economy" ? "Economy & money balancer" : id == "phone" ? "Phone apps" : id == "market" ? "Market apps" : id == "car-dealer" ? "Car dealers" : id;
            std::replace(name.begin(), name.end(), '-', ' '), name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
            const bool off = how == "askoff" ? false : how == "askon" ? id == "market" || id == "car-dealer" : id == "licence" || id == "court" || id == "prison";
            return vhlinks::Is{name, off ? vhlinks::OFF : vhlinks::ON};
        };
        const vhlinks::HitAt nobody = [](const Rect&, int, int) {};
        if (how == "links") {
            panel(kDetailPanel);
            T("Police Supremacy", kRightX + 22, kTop + 20, 23, vhui::kText);
            vhlinks::drawCard(vhlinks::cardOf(book, "police-supremacy", ask), kRightX + 22, kTop + 66, kRightW - 44, kBottom - 200, nobody);
            vhlinks::drawShort(vhlinks::cardOf(book, "police-supremacy", ask), kRightX + 22, kBottom - 120, kRightW - 44, kBottom, nobody);
        } else {
            const bool on = how == "askon";
            const vhlinks::Question q = vhlinks::before(book, on ? "car-dealer" : "market", on, ask);
            vhlinks::drawAsk({q, on ? 2 : 0, false}, nobody);
        }
    }
    return 0;
}
