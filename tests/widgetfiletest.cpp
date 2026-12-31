// The text of VINCO_Widgets.ini (menu/widget_file.h): written, read, and what an older or a damaged file does. No game.
#include <algorithm>
#include <string>
#include <vector>

#include "../menu/widget_file.h"

#include "support/check.h"

using namespace vhplaces;

namespace {
File read(const std::string& text, File f = {}) {
    auto lines = textcore::Lines::of(text);
    readFile(lines, f, 8);  // as many designs as the menu has
    return f;
}
}  // namespace

int main() {
    File f;
    for (int i = 0; i < kKept; ++i) f.widget[i] = {0.05f * static_cast<float>(i), 1.f - 0.05f * static_cast<float>(i), 60 + 10 * (i % 11), i % 7, 20 + 8 * (i % 11)};
    f.widget[3].x = f.widget[3].y = -1.f;
    f.who[1] = {true, -42.5f};
    const std::string text = fileText(f);
    check("written, read and written again: the same", fileText(read(text)) == text, fileText(read(text)));
    check("the lines are those of 0.10.0", text.rfind("; VINCO widget places", 0) == 0 && text.find("\n[places]\nweather=0.0000,1.0000\nspeedometer=0.0500,0.9500\n") != std::string::npos &&
                                               text.find("\nmeters=-1.0000,-1.0000\n") != std::string::npos && text.find("\n[sizes]\nweather_size=60\n") != std::string::npos &&
                                               text.find("\n[looks]\nweather_design=0\nweather_opacity=20\nspeedometer_design=1\n") != std::string::npos &&
                                               text.find("\n[story meters]\nlucia_criminal=-42.5\n") != std::string::npos && text.find("jason") == std::string::npos, text);
    const File back = read(text);
    check("a widget that stands by itself goes on doing so", back.widget[3].x == -1.f && back.widget[3].y == -1.f && back.widget[4].size == 100);
    check("the criminal value", !back.who[0].known && back.who[1].known && back.who[1].value == -42.5f);
    const std::string crlf = "\xEF\xBB\xBF; note\r\n[places]\r\nmeters=0.25,0.5\r\nmodmeters=0.75,0.125\r\n";
    check("line ends of Windows and names that end alike", read(crlf).widget[3].x == 0.25f && read(crlf).widget[3].y == 0.5f && read(crlf).widget[4].x == 0.75f);
    const std::string same = fileText(f);
    check("what is outside its range or no number changes nothing",
          fileText(read("weather=2,0.5\nweather=0.5\nweather=a,b\nweather=nan,0.5\nweather_size=59\nweather_size=161\nweather_size=x\nweather_design=8\nweather_design=-1\nweather_opacity=19\n"
                        "weather_opacity=101\nweather_colour=3\njason_criminal=11\njason_criminal=\n=\nweather\n\n", f)) == same);
    f.widget[2].when = 1, f.widget[10].when = 2;
    const File kept = read(fileText(f));
    check("when a widget is shown: only a choice of its own is written", text.find("_when") == std::string::npos && fileText(f).find("\nnavigation_when=1\nmirror_when=2\n") != std::string::npos &&
                                                                              kept.widget[2].when == 1 && kept.widget[10].when == 2 && kept.widget[0].when == 0, fileText(f));
    check("... and nothing else is taken", read("mirror_when=3\nmirror_when=-1\nmirror_when=x\n").widget[10].when == 0);
    // One in the middle is kept as that. A menu from before it reads "%f,%f" there, finds no two numbers and lets the widget stand by itself.
    f.widget[9] = {0.35f, 0.01f, 100, 0, 100, 0, true}, f.centred = f.homes = true;
    const std::string mid = fileText(f);
    const File in = read(mid);
    float a = -1.f, b = -1.f;
    check("in the middle", mid.find("\ncompass=mid,0.0100\n") != std::string::npos && in.widget[9].mid && in.widget[9].y == 0.01f && in.widget[9].x >= 0.f && !in.widget[8].mid && fileText(in) == mid, mid);
    check("... and nothing an older menu takes for a place", sscanf_s("mid,0.0100", "%f,%f", &a, &b) == 0);
    check("a place of numbers takes it out of the middle again", !read("compass=0.2,0.3\n", in).widget[9].mid && read("compass=mid,1.5\ncompass=mid,\ncompass=middle,0.2\n").widget[9].y == -1.f);
    check("what an older file does not know", in.centred && in.homes && !back.centred && !back.homes && text.find("[known]") == std::string::npos && !read("centred=0\nhomes=x\n").centred);
    f.widget[9].mid = f.centred = f.homes = false;
    // 1.1: weather, speedometer, navigation and story meters look like the others; the look from before is a choice of its own
    const std::string of100 = "[places]\nweather=0.0200,0.0300\nspeedometer=0.7000,0.6000\nnavigation=mid,0.8000\n[sizes]\nweather_size=80\nspeedometer_size=130\n[looks]\nweather_design=4\n"
                              "weather_opacity=70\nspeedometer_design=2\n[known]\ncentred=1\n";
    const File old = read(of100);
    check("a file of 1.0.0: places, sizes, colours and opacity stay", old.widget[0].x == 0.02f && old.widget[0].size == 80 && old.widget[0].design == 4 && old.widget[0].opacity == 70 &&
                                                                          old.widget[1].x == 0.7f && old.widget[1].size == 130 && old.widget[1].design == 2 && old.widget[2].mid && !old.widget[0].earlier);
    check("the look from before: only written when it is chosen", fileText(old).find("_earlier") == std::string::npos);
    check("... and the trip computer it does not know stands by itself, at its full size", kKept == 20 && std::string(kKeys[19]) == "trip" && old.widget[19].x == -1.f && !old.widget[19].mid &&
                                                                                              old.widget[19].size == 100 && old.widget[19].opacity == 100);
    check("the trip computer keeps its place", read("trip=0.3000,0.4000\ntrip_size=80\n").widget[19].x == 0.3f && read("trip=0.3000,0.4000\ntrip_size=80\n").widget[19].size == 80);
    File chosen = old;
    chosen.widget[1].earlier = true;
    check("... and read again, with everything else as it was", fileText(chosen).find("\nspeedometer_earlier=1\n") != std::string::npos && read(fileText(chosen)).widget[1].earlier &&
                                                                   !read(fileText(chosen)).widget[0].earlier && fileText(read(fileText(chosen))) == fileText(chosen));
    check("... and off again, and nothing else is taken", !read("speedometer_earlier=0\n", chosen).widget[1].earlier && read("speedometer_earlier=2\nspeedometer_earlier=x\n", chosen).widget[1].earlier);
    check("half a file: what is there counts, the rest stays", read(text.substr(0, text.find("navigation=") + 14)).widget[1].x == 0.05f);
    // Modern is the first look since 2026-12-31 (number 7): for new players and for whoever never chose one. Whoever did keeps it.
    const auto looksLike = [](const File& is, const std::vector<int>& want) {  // the first ones, and the last of WANT for all the others
        for (int i = 0; i < kKept; ++i)
            if (is.widget[i].design != want[std::min(static_cast<std::size_t>(i), want.size() - 1)]) return false;
        return true;
    };
    const auto designs = [](const std::vector<int>& of) {
        std::string out = "[looks]\n";
        for (std::size_t i = 0; i < of.size(); ++i) out += std::string(kKeys[i]) + "_design=" + std::to_string(of[i]) + "\n";
        return out;
    };
    const std::vector<int> zeros(kKept, 0), glass(kKept, 4);
    std::vector<int> one = zeros;
    one[5] = 5;
    check("looks: a new player has Modern", kStart == 7 && looksLike(File{}, {7}) && looksLike(read(""), {7}));
    check("... and so has who only moved something", looksLike(read("[places]\nmoney=0.05,0.65\n[known]\ncentred=1\n"), {7}));
    check("... and who has a file in which no look was ever chosen", looksLike(read(designs(zeros)), {7}));
    check("one chosen: that one and all the others stay", looksLike(read(designs(one)), one));
    check("one for all chosen: it stays", looksLike(read(designs(glass)), {4}));
    check("the look from before 1.1 chosen: it stays, with VINCO", looksLike(read(designs(zeros) + "speedometer_earlier=1\n"), {0}) && read(designs(zeros) + "speedometer_earlier=1\n").widget[1].earlier);
    check("VINCO chosen since: it stays", looksLike(read(designs(zeros) + "[known]\nlooks=1\n"), {0}));
    check("an older file without the newest displays: they get the look all have", looksLike(read(designs({4, 4, 4})), {4}));
    check("... VINCO where the others differ", looksLike(read(designs({4, 5, 4})), {4, 5, 4, 0}));
    check("... and Modern where that was the first look already", looksLike(read(designs({4, 5, 4}) + "[known]\nlooks=1\n"), {4, 5, 4, 7}));
    File since;
    since.looks = true, since.widget[2].design = 0, since.widget[3].design = 6;
    check("written since, read again: the same", fileText(since).find("\nlooks=1\n") != std::string::npos && fileText(read(fileText(since))) == fileText(since) && read(fileText(since)).widget[2].design == 0);
    check("a number no version has: the first look", looksLike(read(designs({99, -3})), {7}));
    return vtest::finish("widgetfiletest");
}
