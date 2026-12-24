# The guard for natives that fault (compiled as the hook is, /EHa), the pads, and the switch for the game's sound.
vinco_test(nativeguardtest SOURCES tests/nativeguardtest.cpp EHA)
vinco_test(inputtest SOURCES tests/inputtest.cpp hook/blocks.cpp hook/pads.cpp)
vinco_test(soundtest SOURCES tests/soundtest.cpp LIBS ole32)
# The symbols of places; with a file name it writes a sheet in the form of tools/preview_records.h.
vinco_test(placeiconstest SOURCES tests/placeiconstest.cpp)
