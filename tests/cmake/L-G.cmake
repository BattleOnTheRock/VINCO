# The Lua host in C++ (luatest), what a mod may rely on (tests/lua-contract, run by modtest), and the pages of the phone apps.
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # modtest, and LUA_HOST: the library to link
vinco_test(luatest SOURCES tests/luatest.cpp ARGS ${S} LIBS ${LUA_HOST} EHA)
# Without the source beside it: every group fails or passes, the program itself goes on to its last line.
add_test(NAME luatest-no-source COMMAND luatest ${CMAKE_BINARY_DIR}/no-such-folder)
set_tests_properties(luatest-no-source PROPERTIES PASS_REGULAR_EXPRESSION "FAIL  built-in: there are mods.*pass  on_talk: a mod that is off takes nobody.*luatest: FAIL")
# It measures and translates with the menu's own headers. In a part built alone these may have places that others still fill.
set(phone_open "")
foreach(file font_widths.h lang.h launch_ui.h)
  file(STRINGS ${S}/menu/${file} rows REGEX "^// CUT ")
  list(APPEND phone_open ${rows})
endforeach()
if(phone_open)
  message(STATUS "left out: phonepagestest (headers of the menu have empty places)")
else()
  vinco_test(phonepagestest SOURCES tests/phonepagestest.cpp ARGS ${S} LIBS vinco_lua54)
endif()

set(contract ${S}/tests/lua-contract)
set(contract_work ${CMAKE_BINARY_DIR}/work/lua-contract)
foreach(group mods mods-new)  # one test for each mod, so that a failure has a name
  file(GLOB found LIST_DIRECTORIES true CONFIGURE_DEPENDS ${contract}/${group}/*)
  foreach(folder ${found})
    get_filename_component(mod ${folder} NAME)
    if(NOT TEST lua-${mod})  # the package of a chapter may have named it already
      add_test(NAME lua-${mod} COMMAND modtest ${contract}/${group} ${contract_work}/${mod} ${mod})
    endif()
  endforeach()
endforeach()
# A mod without memory in a timer's function: it is turned off. The program must not die of it.
add_test(NAME lua-crash-memtimer COMMAND modtest ${contract}/mods-crash ${contract_work}/memtimer memtimer -v)
set_tests_properties(lua-crash-memtimer PROPERTIES PASS_REGULAR_EXPRESSION "Lua mod memtimer turned off: [^\n]*not enough memory.*modtest: FAIL")
add_test(NAME lua-bundle-limits COMMAND ${CMAKE_COMMAND} -DWHAT=bundle -DMODTEST=$<TARGET_FILE:modtest> -DWORK=${contract_work}/bundle
         -DBUNDLE=${S}/mods-builtin/scripts/better-life -P ${contract}/run.cmake)
# What all parts ask of the game, once more at 60 pictures a second: the ordinary run of modtest has long frames, and what is done in every
# frame is dear only at short ones.
add_test(NAME lua-bundle-budget-16ms COMMAND modtest ${S}/mods-builtin/scripts ${contract_work}/budget better-life -frame 16 -case "every part on at once")
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND AND NOT TEST lua-locked-files)  # the same, from the package of the store
  add_test(NAME lua-held-files COMMAND ${CMAKE_COMMAND} -DWHAT=held -DMODTEST=$<TARGET_FILE:modtest> -DWORK=${contract_work}/held
           -DPYTHON=${Python3_EXECUTABLE} -P ${contract}/run.cmake)
endif()
# tests/lua-contract/bench is a measurement, not a test: modtest <contract>/bench <empty folder> bench -v, the best of three runs.
