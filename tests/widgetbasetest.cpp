// What all displays share (menu/widget_base.h): small words, numbers that stand still, breathing in steps. No game, no drawing.
#include "../menu/font_widths.h"
#include "../menu/widget_base.h"

#include <set>

#include "support/check.h"

using vtest::check;
using namespace vhwbase;

int main() {
    // ---- words
    check("a word is never below 12.5 pixels at 1080 lines", readable(0.5f, 0.0090f).size * 1080.f >= 12.5f && readable(0.5f, 0.0100f).size == kLeast);
    check("... its middle stays", std::fabs((readable(0.5f, 0.0100f).y + kLeast * 0.6f) - (0.5f + 0.0100f * 0.6f)) < 1e-6f);
    check("... larger ones are left alone", readable(0.5f, 0.0135f).size == 0.0135f && readable(0.5f, 0.0135f).y == 0.5f && readable(0.5f, 0.f).size == 0.f);
    check("a text that fits keeps its size", fitted(0.0125f, 0.05f, 0.06f) == 0.0125f && fitted(0.0125f, 0.f, 0.f) == 0.0125f);
    check("... a little too long: smaller, as wide as the room", std::fabs(fitted(0.0200f, 0.10f, 0.09f) - 0.0180f) < 1e-6f);
    check("... far too long: not below what can be read", fitted(0.0200f, 0.10f, 0.01f) >= 0.0200f * 0.82f - 1e-6f && fitted(0.0118f, 0.10f, 0.01f) >= kTightest - 1e-6f);
    check("dark ink gets no dark edge", bright(0xF2F5F8FF) && bright(0xFFC45AFF) && bright(0xFF6B6BFF) && !bright(0x0A1420FF) && !bright(0x2B2838FF));
    check("the quiet greys are lighter on glass, nothing else is", onGlass(0xAEB6C280) == 0xCDD4DD80 && onGlass(0x8C95A3FF) == 0xB9C1CCFF && onGlass(0xF2F5F8FF) == 0xF2F5F8FF);

    // ---- numbers: every number of three digits is as wide as every other, to a hair
    const auto width = [](const std::string& s, float size) { return vhfont::width(s, size); };
    float least = 9.f, most = 0.f, plain = 9.f;
    for (int n = 100; n < 1000; ++n) {
        float wide = 0.f;
        std::string joined;
        for (const Piece& p : piecesOf(std::to_string(n), 1.f, width, &wide)) joined += p.text;
        if (joined != std::to_string(n)) check("nothing is lost", false, joined);
        least = std::min(least, wide), most = std::max(most, wide), plain = std::min(plain, width(std::to_string(n), 1.f));
    }
    check("three digits stand still", most - least < 0.13f, std::to_string(most - least));
    check("... and did not without this", most - plain > 0.4f, std::to_string(most - plain));
    float wide = 0.f;
    const auto p = piecesOf("1,120 m", 2.f, width, &wide);
    check("a piece begins where the one before it ends", p.size() == 4 && p[0].one && p[1].text == "," && p[2].one && p[3].text == "20 m" && std::fabs(p[1].at - 2.f * kDigit) < 1e-5f &&
                                                             std::fabs(p[3].at + p[3].wide - wide) < 1e-5f);
    check("nothing to write", piecesOf("", 1.f, width, &wide).empty() && wide == 0.f);
    int shown = 49, changes = 0;
    for (int i = 0; i < 200; ++i) {
        const int next = steady(shown, 49.5f + (i % 2 ? 0.08f : -0.08f));
        changes += next != shown, shown = next;
    }
    check("between two numbers it does not flicker", changes == 0);
    check("... but it follows", steady(49, 49.7f) == 50 && steady(49, 112.f) == 112 && steady(3, 0.f) == 0 && steady(7, NAN) == 7);

    // ---- money in short
    check("money in short", shortAmount("+$", 0) == "+$0" && shortAmount("-$", 999) == "-$999" && shortAmount("+$", 1000) == "+$1K" && shortAmount("+$", 12499) == "+$12K" && shortAmount("+$", 12500) == "+$13K");
    check("... it never says 1000K", shortAmount("+$", 999999) == "+$999K" && shortAmount("+$", 1000000) == "+$1M" && shortAmount("-$", 1250000) == "-$1.3M" && shortAmount("+$", 2000000000) == "+$2000M",
          shortAmount("+$", 999999) + " " + shortAmount("-$", 1250000));

    // ---- a shape that fills up from its foot
    const float square[8] = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    float part[10];
    const auto area = [&part](int n) {
        float twice = 0.f;
        for (int i = 0; i < n; ++i) twice += part[i * 2] * part[(i + 1) % n * 2 + 1] - part[(i + 1) % n * 2] * part[i * 2 + 1];
        return std::fabs(twice) / 2;
    };
    check("below the top of it: all of it", std::fabs(area(below(square, 4, 0.f, part)) - 1.f) < 1e-5f);
    check("... a quarter", std::fabs(area(below(square, 4, 0.75f, part)) - 0.25f) < 1e-5f);
    check("... nothing", below(square, 4, 1.5f, part) == 0);
    static constexpr float kStar[20] = {0.50f, 0.04f, 0.62f, 0.36f, 0.96f, 0.38f, 0.69f, 0.60f, 0.79f, 0.94f, 0.50f, 0.74f, 0.21f, 0.94f, 0.31f, 0.60f, 0.04f, 0.38f, 0.38f, 0.36f};
    int mostPoints = 0;
    for (int i = 0; i <= 100; ++i) {
        float star[2 * 22];
        const int n = below(kStar, 10, static_cast<float>(i) / 100.f, star);
        mostPoints = std::max(mostPoints, n);
        for (int k = 0; k < n; ++k)
            if (star[k * 2 + 1] < static_cast<float>(i) / 100.f - 1e-5f) check("nothing of the star is above", false, std::to_string(i));
    }
    check("a star has room for its points", mostPoints >= 10 && mostPoints <= 22, std::to_string(mostPoints));

    // ---- breathing
    std::set<float> seen;
    int painted = 0;
    float before = -1.f;
    for (uint64_t ms = 0; ms < 2400; ms += 8) {
        const float b = breath(ms, 2400, 0.65f, true);
        if (b < 0.65f - 1e-5f || b > 1.f) check("inside its limits", false, std::to_string(b));
        seen.insert(b), painted += b != before, before = b;
    }
    check("it goes from low to full", *seen.begin() < 0.66f && *seen.rbegin() == 1.f);
    check("... in a few steps, not in every one of 300 frames", painted <= 2 * kSteps + 1, std::to_string(painted));
    check("Widget motion off: it stands", breath(1200, 2400, 0.65f, false) == 1.f && breath(1200, 0, 0.65f, true) == 1.f);
    return vtest::finish("widgetbasetest");
}
