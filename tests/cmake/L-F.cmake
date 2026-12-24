# The game side of the Lua mods: menu/lua/game_side.inc and menu/forward/L-F.*.inc in a small stand-in for the menu.
if(NOT TARGET VINCO)  # a part built alone: the tests of the host as well. In the whole program L-G.cmake comes by itself.
  include(${CMAKE_CURRENT_LIST_DIR}/L-E.cmake)
  include(${CMAKE_CURRENT_LIST_DIR}/L-G.cmake)
  vinco_test(luamodpagetest SOURCES tests/luamodpagetest.cpp)  # of M4.cmake: the page and what stands on it (L-F.wishes.inc)
endif()
vinco_test(luagametest SOURCES tests/luagametest.cpp)
# vh.row on the menu's own rows (menu/lua/menu_rows.inc), the switch of a mod and its first guide (menu/lua/mod_switch.inc), with the real host.
if(NOT LUA_HOST)
  include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)
endif()
vinco_test(luarowstest SOURCES tests/luarowstest.cpp LIBS ${LUA_HOST} EHA)
