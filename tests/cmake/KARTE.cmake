# The menu's own minimap: how points of roads become roads, the edge, the names, the loan of the game's own map, and how it looks
# (with a folder as its argument it saves the pictures).
vinco_test(minimaptest SOURCES tests/minimaptest.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite)
# The places of the mods on the map of the pause menu (a folder as third argument: it saves the pictures).
vinco_test(mapplacestest SOURCES tests/mapplacestest.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite
  ARGS ${S}/mods-builtin/scripts/better-life/parts/map-markers/places.txt ${S}/mods-builtin/scripts/better-life/parts/map-markers/main.lua)
