# The landing after a teleport, and what else is built with it (both also in K9.cmake).
vinco_test(movingtest SOURCES tests/movingtest.cpp menu/features/moving.cpp menu/game/image.cpp)
vinco_test(autodrivetest SOURCES tests/autodrivetest.cpp menu/features/autodrive.cpp menu/features/moving.cpp menu/game/image.cpp)
