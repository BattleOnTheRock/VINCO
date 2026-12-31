# VINCO's own mods are known by what is in them, not by the name of their folder: this writes ${VINCO_GENERATED}/own_mods_list.h, the list
# menu/lua/own_mods.cpp compares a mod with. It is written when the build is set up and again at every build of the Lua host, so it is never
# older than the mods; no file of the mods folder or the package can add to it. Pulled in by cmake/vinco_version.cmake, also where a part
# is built alone with its tests.
#   -DVINCO_OWN_MODS_FROM=<folder>   the mods that go into the package of this build, when they are not the source's own: a package for
#                                    tests with mods of its own. Such a program is no release (kOfTheSource, tests/own_mods_test.py).
if(TARGET vinco_own_mods)
  return()
endif()
set(VINCO_OWN_MODS_FROM "${S}/mods-builtin/scripts" CACHE PATH "The folder with the mods that count as VINCO's own: the ones that go into the package of this build")
set(vinco_own_mods_call ${CMAKE_COMMAND} "-DFROM=${VINCO_OWN_MODS_FROM}" "-DOUT=${VINCO_GENERATED}/own_mods_list.h" "-DSOURCE=${S}" -P "${CMAKE_CURRENT_LIST_DIR}/own_mods_list.cmake")
execute_process(COMMAND ${vinco_own_mods_call} RESULT_VARIABLE vinco_own_mods_fault)
if(vinco_own_mods_fault)
  message(FATAL_ERROR "the list of VINCO's own mods could not be written from ${VINCO_OWN_MODS_FROM}")
endif()
add_custom_target(vinco_own_mods COMMAND ${vinco_own_mods_call} BYPRODUCTS "${VINCO_GENERATED}/own_mods_list.h" COMMENT "VINCO's own mods: their list for this build" VERBATIM)
# Whatever compiles menu/lua waits for it. The targets are made after this file is read, so they are tied to it when the build is set up whole.
function(vinco_own_mods_tie)
  foreach(target vinco_lua vinco_lua_tests)
    if(TARGET ${target})
      add_dependencies(${target} vinco_own_mods)
    endif()
  endforeach()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL vinco_own_mods_tie)
