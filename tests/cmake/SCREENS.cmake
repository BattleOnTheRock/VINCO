# The screens of the mods over the game's shops and cash machines: their logic, their five looks in every colour and at every size.
vinco_test(screenstest SOURCES tests/screenstest.cpp ARGS "${S}")
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # LUA_HOST: the library to link
vinco_test(screens_preview SOURCES tools/screens_preview.cpp LIBS ${LUA_HOST} EHA NOT_A_TEST)
vinco_test(luascreentest SOURCES tests/luascreentest.cpp LIBS ${LUA_HOST} EHA)
vinco_test(mod_screens SOURCES tools/mod_screens.cpp menu/game/goods.cpp menu/game/goods_memory.cpp menu/game/image.cpp menu/game/texts.cpp menu/features/weather_names.cpp LIBS ${LUA_HOST} EHA NOT_A_TEST)
vinco_test(scenedrawtest SOURCES tests/scenedrawtest.cpp)
# The inventory: its window without the game and without a mod, then the same with every language, size and colour.
vinco_test(inventorytest SOURCES tests/inventorytest.cpp ARGS "${S}")
vinco_test(inventory_preview SOURCES tools/inventory_preview.cpp NOT_A_TEST)
