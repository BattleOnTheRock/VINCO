// The text of VINCO_Widgets.ini (menu/widget_file.h): written, read, and what an older or a damaged file does. No game.
#include "../menu/widget_file.h"

#include "support/check.h"

using namespace vhplaces;

namespace {
File read(const std::string& text, File f = {}) {
    auto lines = textcore::Lines::of(text);
    readFile(lines, f, 6);
    return f;
}
}  // namespace

int main() {
    File f;
    for (int i = 0; i < kKept; ++i) f.widget[i] = {0.05f * static_cast<float>(i), 1.f - 0.05f * static_cast<float>(i), 60 + 10 * (i % 11), i % 6, 20 + 8 * (i % 11)};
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
          fileText(read("weather=2,0.5\nweather=0.5\nweather=a,b\nweather=nan,0.5\nweather_size=59\nweather_size=161\nweather_size=x\nweather_design=6\nweather_design=-1\nweather_opacity=19\n"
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
    check("half a file: what is there counts, the rest stays", read(text.substr(0, text.find("navigation=") + 14)).widget[1].x == 0.05f);
    return vtest::finish("widgetfiletest");
}
