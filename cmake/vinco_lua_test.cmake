# vinco_lua_test(<name> [arguments]): tests/<name>.lua, run by a plain Lua 5.4 with a stand-in "vh" of its own.
include_guard(DIRECTORY)
if(NOT TARGET lua)  # the whole program has one already
  set_source_files_properties(${U}/libs/lua-src/src/lua.c PROPERTIES LANGUAGE CXX)
  vinco_test(lua SOURCES ${U}/libs/lua-src/src/lua.c LIBS vinco_lua54 NOT_A_TEST)
endif()
function(vinco_lua_test name)
  if(NOT TEST ${name})
    add_test(NAME ${name} COMMAND lua ${S}/tests/${name}.lua ${ARGN})
  endif()
endfunction()
