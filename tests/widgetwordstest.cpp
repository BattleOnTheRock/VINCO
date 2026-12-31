// Words beside a value on the displays (menu/widget_words.h) in English, German and Spanish: the value always keeps its place, a word that
// fits is left as it was, an amount is never cut, and the compass speaks the player's language. No game, no drawing.
//   widgetwordstest <source folder>
#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include "../menu/lang.h"
#include "../menu/widget_words.h"

#include "support/check.h"

using vtest::check;

namespace {
// A word at the left and its value at the right of WHOLE, as the displays draw them (widget_same.inc, status_widget.inc, more_widgets.inc ...).
struct Pair { const char* where; const char* word; float size; const char* value; float valueSize, whole; };
const Pair kPairs[] = {
    {"speedometer", "Fuel", 0.0110f, "100 %", 0.0110f, 0.0489f}, {"speedometer", "Car", 0.0110f, "100 %", 0.0110f, 0.0489f},
    {"status", "Health", 0.0125f, "100", 0.0125f, 0.1025f}, {"status", "Stamina", 0.0125f, "100", 0.0125f, 0.1025f},
    {"story values", "Together", 0.0125f, "100", 0.0115f, 0.1310f}, {"story values", "Jason", 0.0125f, "Professional", 0.0115f, 0.1310f},
    {"story values", "Lucia", 0.0125f, "Violent", 0.0115f, 0.1310f}, {"story values", "Lucia", 0.0125f, "Hardened", 0.0115f, 0.1310f},
    {"story values", "Lucia", 0.0125f, "Psycho", 0.0115f, 0.1310f},
    {"weapon", "Semi-automatic", 0.0100f, "14", 0.0285f, 0.0849f}, {"weapon", "Reloading", 0.0100f, "14", 0.0285f, 0.0849f},
    {"money", "Wallet", 0.0115f, "$12,450", 0.0205f, 0.0930f}, {"money", "Bank", 0.0115f, "$86,300", 0.0135f, 0.0930f},
    {"money", "In the bag", 0.0115f, "$1,840", 0.0135f, 0.0930f}, {"money", "Loot, safe", 0.0115f, "$1,840", 0.0135f, 0.0930f},
    {"flight", "Above the ground", 0.0110f, "247\xC2\xB0 SW", 0.0110f, 0.1035f}, {"flight", "Above the water", 0.0110f, "247\xC2\xB0 SW", 0.0110f, 0.1035f},
    {"flight", "Gear up", 0.0115f, "+4.5 m/s", 0.0130f, 0.0955f}, {"flight", "Gear moving", 0.0115f, "+4.5 m/s", 0.0130f, 0.0955f},
    {"flight", "Engine", 0.0105f, "100 %", 0.0105f, 0.0487f}, {"flight", "Hull", 0.0105f, "100 %", 0.0105f, 0.0487f},
    {"swim and fall", "Swimming", 0.0130f, "100 %", 0.0165f, 0.1140f}, {"swim and fall", "Parachute", 0.0130f, "1,110 m", 0.0165f, 0.1140f},
    {"clock", "Wednesday", 0.0120f, "00:00", 0.0235f, 0.0848f}, {"clock", "Thursday", 0.0120f, "00:00", 0.0235f, 0.0848f},
};
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("usage: widgetwordstest <source folder>"), 2;
    using namespace vhwords;
    vhlang::load(std::filesystem::path(argv[1]));
    const auto tr = [](const std::string& s) { return vhlang::tr(s); };

    // ---- the rule
    const Fit fits = beside("Fuel", 0.011f, 0.05f);
    check("a word that fits is left alone", fits.as_is && fits.text == "Fuel" && fits.size == 0.011f && fits.down == 0.f);
    const float whole = wide("Combustible", 0.011f);
    const Fit smaller = beside("Combustible", 0.011f, whole * 0.9f);
    check("a little too long: smaller, not cut", smaller.text == "Combustible" && smaller.size < 0.011f && smaller.size > 0.011f * kSmallest && smaller.down > 0.f && !smaller.as_is);
    const Fit cut = beside("Combustible", 0.011f, whole * 0.5f);
    check("far too long: smaller and cut", cut.text != "Combustible" && cut.text.size() > 3 && wide(cut.text, cut.size) <= whole * 0.5f + 1e-5f, cut.text);
    check("no room at all: nothing", beside("Fuel", 0.011f, 0.f).text.empty() && beside("Fuel", 0.011f, -0.1f).text.empty());
    bool never = true;
    for (float room = 0.f; room < 0.08f; room += 0.0005f) {
        const Fit f = beside("+$1,250,000", 0.0125f, room, true);
        never = never && (f.text.empty() || (f.text == "+$1,250,000" && wide(f.text, f.size) <= room * 1.002f));
    }
    check("an amount is whole or not there", never);
    const std::string tight = before("Under the surface", "3.0 m", 0.0100f, 0.045f), end = "  3.0 m";
    check("a word before its value: the word is cut, the value whole", tight.size() > end.size() && tight.compare(tight.size() - end.size(), end.size(), end) == 0 && wide(tight, 0.0100f) <= 0.0451f, tight);
    check("... and left alone where there is room", before("Under the surface", "3.0 m", 0.0100f, 0.2f) == "Under the surface  3.0 m");
    check("... and only the value where there is none", before("Under the surface", "3.0 m", 0.0100f, 0.001f) == "3.0 m");

    // ---- the displays
    for (const int lang : {vhlang::EN, vhlang::DE, vhlang::ES}) {
        vhlang::current() = lang;
        const std::string is = lang == vhlang::EN ? "English" : lang == vhlang::DE ? "German" : "Spanish";
        for (const Pair& p : kPairs) {
            const std::string value = tr(p.value), word = tr(p.word);
            const Fit f = beside(word, p.size, roomBeside(p.whole, value, p.valueSize));
            check(is + ", " + p.where + ": \"" + word + "\" and \"" + value + "\"", !f.text.empty() && wide(f.text, f.size) + wide(value, p.valueSize) < p.whole);
            if (lang == vhlang::EN) check("... as it was", f.as_is);
        }
        // the trip in the gap of the dial
        for (const char* line : {"TRIP  1112.4 km", "AVERAGE  141 kph", "TIME  11 h 08 min", "RANGE  ~311 km", "RANGE  measuring", "AVERAGE  \xE2\x80\x93"})
            check(is + ": " + tr(line) + " fits into the dial", wide(tr(line), 0.0115f) <= 0.1109f);
    }

    // ---- words that had no translation (found 2026-12-31)
    for (const int lang : {vhlang::DE, vhlang::ES}) {
        vhlang::current() = lang;
        for (const char* s : {"TRIP  12.4 km", "TRIP  7.7 mi", "TRIP RESET", "AVERAGE  41 kph", "AVERAGE  25 mph", "RANGE  ~311 km", "RANGE  ~193 mi", "RANGE  measuring", "Hardened", "Violent", "Psycho", "Reloading", "Semi-automatic"})
            check(std::string(lang == vhlang::DE ? "German: " : "Spanish: ") + s, tr(s) != s);
    }
    const auto all = [&](int lang) {
        vhlang::current() = lang;
        std::string out;
        for (const char* n : {"N", "NE", "E", "SE", "S", "SW", "W", "NW"}) out += point(n, tr) + " ";
        return out;
    };
    check("the compass in English", all(vhlang::EN) == "N NE E SE S SW W NW ", all(vhlang::EN));
    check("... in German", all(vhlang::DE) == "N NO O SO S SW W NW ", all(vhlang::DE));
    check("... in Spanish", all(vhlang::ES) == "N NE E SE S SO O NO ", all(vhlang::ES));
    vhlang::current() = vhlang::DE;
    check("the keys E and W keep their names", tr("E") == "E" && tr("W") == "W");
    vhlang::current() = vhlang::EN;
    return vtest::finish("widgetwordstest");
}
