# Second part of the audit, the menu core and the Lua host: small tests of single headers.
vinco_test(moduniformtest SOURCES tests/moduniformtest.cpp)  # a uniform a mod put on comes off when that mod is off, also after "busy"
if(TARGET VINCO)
  vinco_test(drivelinetest SOURCES tests/drivelinetest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> @WORK@)  # the row "Auto-drive now"
  add_dependencies(drivelinetest pagerender VINCO)
endif()
vinco_test(heldononetest SOURCES tests/heldononetest.cpp ARGS ${S})  # zero damage, weapon factor, reserve ammo, engine power: not left on the body or car you leave
vinco_test(fileoncetest SOURCES tests/fileoncetest.cpp)  # a mod's guide.txt is read once, not with every rebuild of its page
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # LUA_HOST
vinco_test(luaeventstest SOURCES tests/luaeventstest.cpp LIBS ${LUA_HOST} EHA)  # the limit of listeners, a value for each, and what one event costs
vinco_test(testfindtest SOURCES tests/testfindtest.cpp LIBS ${LUA_HOST} EHA)  # T.need and T.set find the variable of the part under test
