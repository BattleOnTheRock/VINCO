// Which gun has fire modes, their order, and what is remembered (menu/firemode_core.h).
#include "../menu/firemode_core.h"

#include <sstream>

#include "support/check.h"

using namespace vinco::firemode;

int main() {
    check("the order goes round", nextOf(Mode::automatic) == Mode::burst && nextOf(Mode::burst) == Mode::single && nextOf(Mode::single) == Mode::automatic);
    check("shots a pull", shotsOf(Mode::automatic) == 0 && shotsOf(Mode::burst) == 3 && shotsOf(Mode::single) == 1);

    check("what most submachine guns and machine guns say", automaticText({{true, 7}, {true, 7}, {true, 9}, {true, 7}, {false, 9}, {false, 9}, {false, 9}, {false, 9}}) == 7);
    check("no majority: not certain", !automaticText({{true, 7}, {true, 7}, {true, 9}, {true, 9}}));
    check("too few that say anything: not certain", !automaticText({{true, 7}, {true, 7}, {true, 0}, {true, 0}}) && !automaticText({}));

    Memory m;
    check("a gun that was never switched", m.of(0x9B877501) == Mode::automatic);
    m.set(0x9B877501, Mode::burst), m.set(0xEDDA1BF8, Mode::single), m.set(0x1, Mode::single), m.set(0x1, Mode::automatic);
    Memory again;
    std::istringstream file(m.text());
    for (std::string l; std::getline(file, l);) again.line(l);
    check("each gun comes back from the file", again.of(0x9B877501) == Mode::burst && again.of(0xEDDA1BF8) == Mode::single && again.of(0x1) == Mode::automatic, m.text());
    check("the same text again", again.text() == m.text());
    for (const char* bad : {"", "=", "0=single", "nonsense=burst", "0x12=often", "0x12=", "0x1234567890123=single", "# 0x12"}) again.line(bad);
    check("lines that are none", again.text() == m.text(), again.text());
    return vtest::finish("firemodetest");
}
