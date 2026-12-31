# Fire modes: so many shots a pull (hook/shots.h), and how held.cpp asks a pretended game for it. menu/firemode_core.h: which gun has which.
vinco_test(shotstest SOURCES tests/shotstest.cpp)
vinco_test(shotgametest SOURCES tests/shotgametest.cpp hook/held.cpp EHA)
vinco_test(firemodetest SOURCES tests/firemodetest.cpp)
