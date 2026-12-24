# vh.json, vh.store and the files of a mod: a program of their own, their contract in Lua under the real host, and files that another
# program holds at the wrong moment.
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # the library of the host and modtest
vinco_test(luastoretest SOURCES tests/luastoretest.cpp LIBS ${LUA_HOST} EHA)

# The contract lies in tests/lua-contract, or, while the parts are built alone, beside the specification.
set(contract ${S}/tests/lua-contract)
if(NOT EXISTS ${contract}/mods/c-json AND DEFINED U)
  set(contract ${U}/spec/lua-host/contract)
endif()
foreach(one mods/c-json mods/c-store mods-new/n-store)
  if(EXISTS ${contract}/${one}/test.lua)
    get_filename_component(mod ${one} NAME)
    get_filename_component(among ${one} DIRECTORY)
    set(work ${CMAKE_BINARY_DIR}/work/lua-${mod})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME lua-${mod} COMMAND modtest ${contract}/${among} ${work} ${mod})
  endif()
endforeach()
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND AND EXISTS ${contract}/locked_files.py)
  set(work ${CMAKE_BINARY_DIR}/work/lua-locked-files)
  add_test(NAME lua-locked-files-clean COMMAND ${CMAKE_COMMAND} -E rm -rf ${work})  # it wants a folder that is new
  add_test(NAME lua-locked-files COMMAND ${Python3_EXECUTABLE} -I -B ${contract}/locked_files.py $<TARGET_FILE:modtest> ${work})
  set_tests_properties(lua-locked-files-clean PROPERTIES FIXTURES_SETUP lua-locked-files)
  set_tests_properties(lua-locked-files PROPERTIES FIXTURES_REQUIRED lua-locked-files)
endif()
