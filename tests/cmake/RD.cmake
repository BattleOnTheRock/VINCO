# Your own radio station (menu/radio_*.h, menu/features/radio_*.cpp).
vinco_test(radiotest SOURCES tests/radiotest.cpp)
vinco_test(radioplaytest SOURCES tests/radioplaytest.cpp menu/features/radio_play.cpp menu/features/radio_apps.cpp EHA)
vinco_test(radioappstest SOURCES tests/radioappstest.cpp menu/features/radio_play.cpp menu/features/radio_apps.cpp EHA)
