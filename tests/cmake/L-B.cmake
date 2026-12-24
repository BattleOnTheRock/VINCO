# vh.native, models and spawning of the Lua host. The library with menu/lua, luabasetest and modtest come from L-A.cmake.
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)
vinco_test(luanativestest SOURCES tests/luanativestest.cpp LIBS ${LUA_HOST} EHA)
