# VINCO's own mods, known by what is in them: the list the build writes (cmake/vinco_own_mods.cmake) against the mods of the source and
# against changed copies. The Lua host of L-A.cmake is taken, which is read before this file.
if(DEFINED LUA_HOST)
  vinco_test(ownmodstest SOURCES tests/ownmodstest.cpp ARGS ${S} LIBS ${LUA_HOST} EHA)
  # ... and by the list signed by us that newer mods bring (menu/mod_signed.h); its key is made at run time
  vinco_test(modsignedtest SOURCES tests/modsignedtest.cpp LIBS ${LUA_HOST} EHA)
endif()
# Are our own files as we made them: the list of a release, the comparing, what stops it (menu/files_check.h)
vinco_test(filechecktest SOURCES tests/filechecktest.cpp)
vinco_test(filecheckruntest SOURCES tests/filecheckruntest.cpp)
if(NOT TARGET VINCO)  # built alone; in the whole program every tests/*_test.py runs anyway
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND AND NOT TEST own_mods_test)
    add_test(NAME own_mods_test COMMAND Python3::Interpreter -I -B ${S}/tests/own_mods_test.py ${S})
  endif()
endif()
