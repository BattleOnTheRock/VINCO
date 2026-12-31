// The interface as it is now, read from the files the menu keeps itself (2026-12-24): for the setup assistant, which runs before the game and
// cannot ask the menu. No game: tests/interfacefiletest.cpp includes this file, and tests/interface_walk_test.py compares it with the menu.
//   VINCO_Settings.ini       which displays are on (the rows under ME > View and one of WORLD > Weather)
//   VINCO_Widgets.ini        where those stand that were put by hand, and how large they are
//   better-life/store.json   which of its parts are on, as far as they belong to the interface
#pragma once
#include <string>

#include "interface_file.h"
#include "settings_file.h"
#include "widget_file.h"

namespace vhiface {
struct NowRow {
    const char *part, *page, *row;
    int from;  // how the row stands in a menu nobody has touched
};
constexpr NowRow kNowRows[] = {
    {"status", "Display", "Status widget", 0}, {"wanted", "Display", "Wanted widget", 0}, {"weapon", "Display", "Weapon widget", 0},
    {"money", "Display", "Money widget", 0}, {"compass", "Display", "Compass widget", 0}, {"navigation", "Display", "Navigation widget", 1},
    {"speedometer", "Display", "Speedometer", 0}, {"flight", "Display", "Flight and boat widget", 0}, {"action", "Display", "Swim, climb and fall widget", 0},
    {"finds", "Display", "Finds widget", 0}, {"radio", "Display", "Radio widget", 1}, {"minimap", "Display", "Minimap", 0},
    {"mirror", "Display", "Rear-view widget", 0}, {"weather", "Weather", "Weather widget", 0}, {"clock", "Display", "Clock widget", 0},
    {"carried", "Display", "Carried weapons widget", 0}, {"cabin", "Display", "Cabin widget", 0},
};
// A part of Better Life and whether it is on from the start, as its main.lua has it.
struct NowMod {
    const char *part, *id;
    bool from;
};
constexpr NowMod kNowMods[] = {{"arrows", "route-arrows", false}, {"markers", "map-markers", false}, {"threats", "threat-arrows", true}, {"bars", "enemy-bars", true}, {"gamehud", "gamehud", true}};

// SETTINGS, WIDGETS: the lines of the two files. LIFE: is the mod Better Life on, and STORE what it has saved. LAST: what the assistant
// wrote; as long as the menu has not taken that over, it counts more than what the menu still has.
inline Present present(textcore::Lines settings, textcore::Lines widgets, bool life, const std::string& store, const Interface& last) {
    Present out;
    const vhsettings::Values rows = vhsettings::valuesIn(settings);
    const auto row = [&rows](const char* page, const char* name, int from) {
        const auto it = rows.find(std::string(page) + '\x1f' + name);
        return it == rows.end() ? from : it->second.value;
    };
    bool touched = false;  // a display is on or off that is not so from the start
    for (const NowRow& r : kNowRows) {
        const int value = row(r.page, r.row, r.from);
        const bool on = std::strcmp(r.part, "weather") == 0 ? (value & 1) != 0 : value != 0;  // of the weather: in the game, not only in the menu
        out.is.choice[static_cast<size_t>(vhlayout::partOf(r.part))] = on;
        touched = touched || on != (r.from != 0);
    }
    for (const NowMod& m : kNowMods) {
        const std::string key = std::string("\"on.") + m.id + "\":";
        const size_t at = store.find(key);
        const bool on = at == std::string::npos ? m.from : store.compare(at + key.size(), 4, "true") == 0;
        out.is.choice[static_cast<size_t>(vhlayout::partOf(m.part))] = life && on;
    }
    out.story = row("Display", "Story meters widget", 0) != 0;
    out.storyOwn = row("Display", "Status widget: story values", 0) == 5;
    out.modMeters = row("Display", "Mod meters widget", 0) != 0;
    const int trip = row("Display", "Trip computer widget", 0);
    out.trip = trip != 0;
    touched = touched || out.story || out.modMeters || out.trip;
    out.dial = std::clamp(row("Display", "Speedometer position", 0), 0, 2);
    out.nav = std::clamp(row("Display", "Navigation look", 0), 0, 2);
    out.size[vhlayout::NAV] = vhlayout::kNavSizes[out.nav], out.size[vhlayout::TRIP] = vhlayout::kTripSizes[trip == 1 ? 0 : 1];

    vhplaces::File file;
    vhplaces::readFile(widgets, file, 99);
    static_assert(vhplaces::kKept == vhlayout::kCount, "a place for each display");
    for (int i = 0; i < vhplaces::kKept; ++i) {
        const size_t k = static_cast<size_t>(i);
        const vhplaces::Widget& w = file.widget[i];
        const float scale = static_cast<float>(w.size) / 100.f;
        out.size[k].w *= scale, out.size[k].h *= scale;
        if (w.x < 0.f || w.y < 0.f) continue;
        vhlayout::Spot at{w.x, w.y, w.mid};
        // A file from before the middle was one: the menu centres once what stands almost there (centreOnce), so the page shows it like that.
        if (!file.centred && !w.mid && vhlayout::nearMid(w.x, out.size[k].w) && vhlayout::spotOf(i, vhlayout::On{}, out.size, {false, vhlayout::BY_ITSELF, out.dial, false, false, out.nav}).mid)
            at.x = vhlayout::midX(out.size[k].w), at.mid = true;
        touched = true;
        if (partOfWidget(i) >= 0) out.is.spots[k] = at, out.is.moved[k] = true;
        else out.putAt[k] = at, out.put[k] = true;
    }
    // "Widget position", an older row, puts the weather into a corner: on the ground that is a place like any other.
    constexpr size_t kSky = vhlayout::WEATHER;
    const int corner = row("Weather", "Widget position", vhlayout::BY_ITSELF);
    vhlayout::On on = vhlayout::widgetsOf(out.is.choice);
    if (on[kSky] && !out.is.moved[kSky] && corner >= 0 && corner < vhlayout::BY_ITSELF) {
        for (size_t k = 0; k < on.size(); ++k) on[k] = on[k] && !out.is.moved[k];  // those are in no stack
        const vhlayout::Ground around{!out.is.choice[static_cast<size_t>(vhlayout::partOf("gamehud"))], corner, out.dial, false, false, out.nav};
        out.is.spots[kSky] = vhlayout::spotOf(vhlayout::WEATHER, on, out.size, around), out.is.moved[kSky] = true;
    }
    out.is.set = vhlayout::setOf(out.is.choice);
    out.there = touched || (last.known && !rows.empty());
    out.is.known = out.is.kept = out.there;
    if (pending(last)) out.there = true, out.is = last;
    return out;
}
}  // namespace vhiface
