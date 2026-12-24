// Faults that need no eyes (2026-12-22): a text that is wider than its box, a hash where a person's name belongs, a widget
// that lies on another one, a name on the "Arrange widgets" screen that covers a widget or another name.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "../menu/font_widths.h"
#include "../menu/person_name.h"
#include "../menu/widget_places.h"

static int g_bad = 0;
static void check(bool ok, const char* what) {
    if (!ok) ++g_bad, printf("FAIL: %s\n", what);
}

int main() {
    // Text widths
    check(vhfont::width("", 14.f) == 0.f, "nothing is no wide");
    check(std::fabs(vhfont::width("MENU", 28.f) - 2.f * vhfont::width("MENU", 14.f)) < 0.01f, "twice the size, twice the width");
    check(vhfont::width("W", 14.f) > vhfont::width("i", 14.f), "a W is wider than an i");
    check(vhfont::width("\xC3\x91", 14.f) < vhfont::width("NN", 14.f), "an accented letter is one letter");
    for (const char* s : {"CONFIGURACI\xC3\x93N", "Fahrzeug-Werkstatt \xC3\xB6""ffnen", "SAVE"})
        for (const float most : {30.f, 60.f, 90.f}) {
            const std::string c = vhfont::cut(s, 14.f, most);
            check(vhfont::width(c, 14.f) <= most, "a cut text fits its box");
            check((c == s) == (vhfont::width(s, 14.f) <= most), "only a text that is too wide is cut");
            check(c.empty() || (static_cast<unsigned char>(c[0]) & 0xC0) != 0x80, "it is cut between letters");
        }
    // Names of people
    check(vhperson::shown("Unresolved model 0x0087ABCD") == "Stranger", "no hash as a person's name");
    check(vhperson::shown("") == "Stranger" && vhperson::shown("0x12AB") == "Stranger", "no empty name either");
    check(vhperson::shown("Unresolved model 0x1", true) == "Animal", "an animal is no stranger");
    check(vhperson::shown("Cal Hampton") == "Cal Hampton", "a known name stays");
    check(vhperson::ofStory("cs_royce", "story") && vhperson::ofStory("u_f_y_somebody", "story"), "story people are the game's to talk to");
    check(vhperson::ofStory("csc_eco_01", "") && vhperson::ofStory("m_bil_guard", "worker") && vhperson::ofStory("player_one", ""), "so are people made for a mission");
    check(!vhperson::ofStory("a_f_y_beach_01", "civilian") && !vhperson::ofStory("s_m_x_ca_policeambient_00", "police") && !vhperson::ofStory("g_m_y_gang", "gang"), "the street is ours");
    check(!vhperson::ofStory("", "") && !vhperson::ofStory("0x12AB", ""), "a model without a name: only the game's flags count");
    // Places
    using vhplaces::Box;
    check(vhplaces::meet({0.1f, 0.1f, 0.2f, 0.2f}, {0.2f, 0.2f, 0.2f, 0.2f}), "two boxes that overlap");
    check(!vhplaces::meet({0.1f, 0.1f, 0.1f, 0.1f}, {0.21f, 0.1f, 0.1f, 0.1f}), "two boxes side by side");
    check(vhplaces::below(true, 0.02f, 0.2f, 0.15f) > 0.22f, "under a large widget there is room for the name");
    check(vhplaces::below(false, 0.02f, 0.2f, 0.15f) == 0.15f, "without the widget above, its own place");
    // The names of widgets that stand close together: each finds a free place, on 16:9 and on 21:9.
    const std::vector<Box> boxes{{0.853f, 0.021f, 0.135f, 0.108f}, {0.867f, 0.764f, 0.121f, 0.215f}, {0.3825f, 0.142f, 0.235f, 0.077f},
                                 {0.012f, 0.240f, 0.150f, 0.098f}, {0.012f, 0.3645f, 0.128f, 0.110f}, {0.012f, 0.520f, 0.150f, 0.170f},
                                 {0.870f, 0.156f, 0.118f, 0.058f}, {0.727f, 0.905f, 0.132f, 0.074f}, {0.880f, 0.241f, 0.108f, 0.0685f},
                                 {0.350f, 0.010f, 0.300f, 0.040f}, {0.382f, 0.054f, 0.236f, 0.070f}};
    for (const float aspect : {16.f / 9.f, 21.f / 9.f}) {
        std::vector<Box> taken{{0.30f, 0.455f, 0.40f, 0.074f}};
        for (size_t i = 0; i < boxes.size(); ++i) {
            bool useShort = false;
            const float shortW = vhfont::width("Reversing camera", 0.014f) / aspect, full = vhfont::width("Reversing camera  \xC2\xB7  default place", 0.014f) / aspect;
            const Box at = vhplaces::nameSpot(boxes, i, taken, full, shortW, &useShort);
            check(vhplaces::onScreen(at), "a name stays on the screen");
            for (size_t k = 0; k < boxes.size(); ++k) check(k == i || !vhplaces::meet(at, boxes[k]), "a name covers no other widget");
            for (const Box& t : taken) check(!vhplaces::meet(at, t), "a name covers no other name");
            taken.push_back(at);
        }
        for (size_t a = 0; a < boxes.size(); ++a)
            for (size_t b = 0; b < a; ++b) check(!vhplaces::meet(boxes[a], boxes[b]), "no widget lies on another one");
    }
    {   // the road in the drawn rear view: where the game has it, not under the car (reported 2026-12-22)
        float bend = 9.f;
        const float left = vhplaces::roadBeside(-1.8f, -9.f, -1.8f, 1.f, &bend);
        check(std::fabs(left + 1.8f) < 0.001f && std::fabs(bend) < 0.001f, "in the right lane the middle of the road is at your left");
        check(std::fabs(vhplaces::roadBeside(-1.8f, 1.f, -1.8f, -9.f, &bend) + 1.8f) < 0.001f, "the other way round: the same road");
        const float mid = vhplaces::roadBeside(-3.f, -20.f, -2.f, -10.f, &bend);
        check(std::fabs(mid + 1.f) < 0.001f && std::fabs(mid + bend * 20.f + 3.f) < 0.001f, "at an angle: it goes away to the left behind you");
        check(std::isnan(vhplaces::roadBeside(0.f, 0.f, 10.f, 1.f, &bend)) && std::isnan(vhplaces::roadBeside(30.f, 0.f, 30.f, 10.f, &bend)) && std::isnan(vhplaces::roadBeside(1.f, 1.f, 1.f, 1.f, &bend)), "a cross street, another road, nothing: no road is drawn");
    }
    printf("fittest: %s\n", g_bad ? "FAILED" : "PASS");
    return g_bad ? 1 : 0;
}
