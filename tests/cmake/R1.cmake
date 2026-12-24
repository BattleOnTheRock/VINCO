# Texts, keys and small files of the menu: one helper for each thing.
vinco_test(textfittest SOURCES tests/textfittest.cpp ARGS ${S})
vinco_test(keywordstest SOURCES tests/keywordstest.cpp ARGS @WORK@ ${S})
vinco_test(uitest SOURCES tests/uitest.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite)  # also in CMakeLists.txt
vinco_test(keptfiletest SOURCES tests/keptfiletest.cpp ARGS ${S}/menu)
