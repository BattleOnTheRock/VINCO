# The Lua mods. Each has its test.lua, and modtest runs them all with the real host (docs/mod-tests.md).
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # modtest
# Some have a longer test outside the game as well, run by a plain Lua. Its one argument is the folder it is about.
include(${S}/cmake/vinco_lua_test.cmake)
set(life ${S}/mods-builtin/scripts/better-life)
vinco_lua_test(stage_test ${life}/parts/probe)
vinco_lua_test(life_test ${life})
vinco_lua_test(city_test ${life})
vinco_lua_test(phone_test ${life})
vinco_lua_test(economy_test ${life}/parts/economy)
vinco_lua_test(injuries_test ${life}/parts/injuries)
vinco_lua_test(rides_test ${life}/parts/rides)
vinco_lua_test(backroom_test ${life}/parts/backroom)
vinco_lua_test(street_race_test ${life}/parts/street-race)
vinco_lua_test(money_test ${S}/mods-builtin/scripts)
# What Courier jobs, Taxi fares and City rhythm say, in German and Spanish
vinco_test(modtextstest SOURCES tests/modtextstest.cpp ARGS ${S})
if(NOT TARGET VINCO)  # built alone; in the whole program every tests/*_test.py runs anyway
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    foreach(name lua_tests_run_test lang_test)
      add_test(NAME ${name} COMMAND Python3::Interpreter -I -B ${S}/tests/${name}.py)
    endforeach()
  endif()
endif()
