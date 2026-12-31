# Texts, keys and small files of the menu: one helper for each thing.
vinco_test(textfittest SOURCES tests/textfittest.cpp ARGS ${S})
vinco_test(keywordstest SOURCES tests/keywordstest.cpp ARGS @WORK@ ${S})
vinco_test(uitest SOURCES tests/uitest.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite)  # also in CMakeLists.txt
vinco_test(launchkeystest SOURCES tests/launchkeystest.cpp ARGS @WORK@ ${S})  # the keys in the setup: boards, conflicts, files
vinco_test(setuprowstest SOURCES tests/setuprowstest.cpp ARGS ${S} LIBS vinco_lua)  # ... and the rows of the mods against the mods running
vinco_test(keptfiletest SOURCES tests/keptfiletest.cpp ARGS ${S}/menu)
