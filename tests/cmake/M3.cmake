# What the game shows, its notices, the map's camera, real doors, the speedometer's cruise control. mapnamestest needs pieces of other parts
# (the drawing of the launch screen, the languages), so it stands in CMakeLists.txt, where everything is together.
vinco_test(screentest SOURCES tests/screentest.cpp menu/game/image.cpp EHA)
vinco_test(cruisetest SOURCES tests/cruisetest.cpp ARGS "${S}")
vinco_test(doorstest SOURCES tests/doorstest.cpp)
vinco_test(mapcameratest SOURCES tests/mapcameratest.cpp)
vinco_test(cityprobetest SOURCES tests/cityprobetest.cpp)
