// Somebody at the setup assistant's two pages about the interface, by keys and by the pointer, on a data folder and a mods folder: it begins
// as the launch screen does (launch_files.h: findMods, readIni, beginInterface) and saves the same two files. The menu's side is played by
// tests/interface_walk_test.py, which reads what is printed here:
//   begins <there 0/1> <set or own> <displays> <by hand>
//   copy <display> <x> <y> <w> <h> <mid|own|self>    where each copy stands on the ground at the end, in parts of the screen
//   wrote <0/1>                                      whether anything about the interface was written
//   setupwalk <data> <scripts> [wide=1.7778] step ...
//     set=help      the card of a set           flip=minimap        a display on or off, by a click on its line
//     back          the button for the step back                    ground / choice   to the second page, to the first
//     drag=money:0.30,0.50   its middle to there      keys=compass:left,3        order    the button "Put in order"
//     save
#include "../menu/launch_files.h"

#include <cstdio>
#include <cstring>

using namespace vhlaunchui;
namespace files = vhlaunchfiles;
namespace fs = std::filesystem;

static void cRect(float, float, float, float, uint32_t) {}
static void cPoly(const float*, int, uint32_t) {}
static void cText(const char*, float, float, float, uint32_t, int) {}
static void cImage(int, float, float, float, float, float) {}
static const Canvas kCanvas{cRect, cPoly, cText, cImage, false, nullptr};
// A point of the pages is a point of the 16:9 layout; on another window the look puts it elsewhere (launch_look.h), and there the pointer goes.
static Action run(State& s, const Input& in = Input{}) { return frame(kCanvas, s, onWindow(in, s.wide)); }
static void click(State& s, float x, float y) {
    Input in;
    in.mouse = true, in.mx = x, in.my = y, in.click = in.held = true;
    run(s, in);
    in.click = in.held = false;
    run(s, in);
}
static bool step(State& s, const std::string& name, const std::string& value) {
    using namespace vhlayout;
    const auto widgetOf = [](const std::string& key) { const int p = partOf(key.c_str()); return p < 0 ? -1 : kParts[p].widget; };
    if (name == "set") {
        for (int k = 0; k < OWN; ++k) {
            if (value != kSets[k].key) continue;
            click(s, hudCard(k).x + 0.02f, hudCard(k).y + 0.03f);
            return setOf(s.hud.choice) == k;
        }
        return false;
    }
    if (name == "flip") {
        const int part = partOf(value.c_str());
        if (part < 0) return false;
        const HudBox line = hudLineOf(part);
        const bool was = s.hud.choice[static_cast<size_t>(part)];
        click(s, line.x + 0.10f, line.y + line.h / 2);
        return s.hud.choice[static_cast<size_t>(part)] != was;
    }
    if (name == "back") {
        const bool there = hudBackName(s) != nullptr;
        click(s, 0.5f, kActY + 0.02f);
        return there;
    }
    if (name == "ground" || name == "choice") {
        for (int k = 0; k < 2 && s.page != (name == "ground" ? PLACE : SEE); ++k) {  // the page of the designs lies between the two
            Input in;
            (name == "ground" ? in.enter : in.esc) = true;
            run(s, in), run(s);
        }
        return s.page == (name == "ground" ? PLACE : SEE);
    }
    if (name == "order") return click(s, 0.5f, kActY + 0.02f), hudMovedCount(s) == 0;
    const size_t colon = value.find(':'), comma = value.find(',');
    if (colon == std::string::npos || comma == std::string::npos) return false;
    const int widget = widgetOf(value.substr(0, colon));
    if (widget < 0) return false;
    const std::string first = value.substr(colon + 1, comma - colon - 1), second = value.substr(comma + 1);
    if (name == "drag") {
        const HudGround g = hudGround(s.wide);
        const Spot p = hudSpots(s)[static_cast<size_t>(widget)];
        const Size z = s.hudNow.size[static_cast<size_t>(widget)];
        const float x = g.x + (p.x + z.w / 2) * g.w, y = g.y + (p.y + z.h / 2) * g.h, tx = g.x + std::strtof(first.c_str(), nullptr) * g.w, ty = g.y + std::strtof(second.c_str(), nullptr) * g.h;
        Input in;
        in.mouse = true, in.mx = x, in.my = y, in.click = in.held = true;
        run(s, in);
        in.click = false;
        for (int i = 1; i <= 5; ++i) in.mx = x + (tx - x) * static_cast<float>(i) / 5, in.my = y + (ty - y) * static_cast<float>(i) / 5, run(s, in);
        in.held = false;
        run(s, in);
        return s.hud.moved[static_cast<size_t>(widget)] && !s.hudNote;
    }
    if (name == "keys") {
        s.hudPick = widget;
        for (int i = std::atoi(second.c_str()); i > 0; --i) {
            Input in;
            (first == "left" ? in.left : first == "right" ? in.right : first == "up" ? in.up : in.down) = true;
            run(s, in);
        }
        return s.hud.moved[static_cast<size_t>(widget)];
    }
    return false;
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const fs::path data = argv[1], scripts = argv[2];
    State s;
    s.hud = vhiface::read(files::readIni(data / "VINCO_Launch.ini"));
    s.mods = files::findMods(data / "VINCO_LuaMods.ini", scripts);
    files::beginInterface(s, data, scripts);
    s.page = SEE;
    const auto words = [&] { const int set = vhlayout::setOf(s.hud.choice); return set < vhlayout::OWN ? vhlayout::kSets[set].key : "own"; };
    std::printf("begins %d %s %d %d\n", s.hudNow.there, words(), hudCount(s.hud.choice), hudMovedCount(s));
    run(s);
    for (int i = 3; i < argc; ++i) {
        const std::string word = argv[i], name = word.substr(0, word.find('=')), value = name.size() < word.size() ? word.substr(name.size() + 1) : "";
        if (name == "wide") {
            s.wide = std::strtof(value.c_str(), nullptr);
        } else if (name == "save") {
            const vhiface::Ini lines = hudToWrite(s, vhiface::count(files::readIni(data / "VINCO_Launch.ini"), "hud_apply"));
            files::Ini all{{"lang", "en"}, {"show", "0"}, {"setup", "1"}};
            for (const auto& [key, text] : lines) all[key] = text;
            if (files::changeIni(data / "VINCO_Launch.ini", all) == files::FAILED || files::writeMods(data / "VINCO_LuaMods.ini", s.mods) == files::FAILED) return 3;
            if (!lines.empty()) hudWritten(s);
            std::printf("wrote %d\n", !lines.empty());
        } else if (!step(s, name, value)) {
            std::printf("NOT DONE: %s\n", argv[i]);
            return 4;
        }
    }
    const vhlayout::On on = vhlayout::widgetsOf(s.hud.choice);
    const vhlayout::Spots at = hudSpots(s);
    for (size_t k = 0; k < on.size(); ++k)
        if (on[k])
            std::printf("copy %s %.4f %.4f %.4f %.4f %s\n", vhplaces::kKeys[k], at[k].x, at[k].y, s.hudNow.size[k].w, s.hudNow.size[k].h, at[k].mid ? "mid" : s.hud.moved[k] && vhiface::samePlace(at[k], hudInside(s.hud.spots[k], s.hudNow.size[k])) ? "own" : "self");
    return 0;
}
