# The pages of a Lua mod: rows, settings, keys, and what a mod asks of the menu. The library with menu/lua comes from the file of L-A.
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)
vinco_test(luapagestest SOURCES tests/luapagestest.cpp LIBS ${LUA_HOST} EHA)
