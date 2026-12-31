# The mod loader, permissions, settings, bundles and profiles for mods from outside, and what their authors get.
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # LUA_HOST, modtest
vinco_test(modloadertest SOURCES tests/modloadertest.cpp ARGS ${S})
vinco_test(modprofiletest SOURCES tests/modprofiletest.cpp ARGS ${S})
vinco_test(modhosttest SOURCES tests/modhosttest.cpp LIBS ${LUA_HOST} EHA)
if(TARGET pagerender AND TARGET VINCO AND Python3_FOUND)  # MODS > Library > Order of loading in the real menu
  add_test(NAME mod_order_walk_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/mod_order_walk_test.py --build ${CMAKE_BINARY_DIR})
endif()
