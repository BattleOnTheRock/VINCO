# Lua: the library vinco_lua54 for the host of the mods, and the programs lua and luac for the mods' own tests.
# Everything is compiled as C++: an error in a script then runs the destructors of our C++ on its way.
# Another version: change the address, the checksum and the count here, and the row +lua in licences.tsv with its text in NOTICE.md.
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)  # files out of an archive get the time of unpacking: a changed library is built again
endif()
FetchContent_Declare(lua
  URL https://www.lua.org/ftp/lua-5.4.7.tar.gz
  URL_HASH SHA256=9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30
  SOURCE_SUBDIR nothing-to-build-there)
FetchContent_MakeAvailable(lua)

# The files of the library: all of the folder but the two that have a main of their own. 5.4.7 has 34 with these two.
function(vinco_lua_files folder result)
  file(GLOB files "${folder}/*.c")
  list(LENGTH files count)
  if(NOT count EQUAL 34)
    message(FATAL_ERROR "Lua: ${count} C files in ${folder}, version 5.4.7 has 34. The archive is damaged, or it is another version: see cmake/vinco_lua.cmake.")
  endif()
  foreach(program lua luac)
    if(NOT EXISTS "${folder}/${program}.c")
      message(FATAL_ERROR "Lua: ${program}.c is not in ${folder}.")
    endif()
    list(REMOVE_ITEM files "${folder}/${program}.c")
  endforeach()
  set(${result} "${files}" PARENT_SCOPE)
endfunction()

set(lua_folder "${lua_SOURCE_DIR}/src")
vinco_lua_files("${lua_folder}" lua_files)
set_source_files_properties(${lua_files} "${lua_folder}/lua.c" "${lua_folder}/luac.c" PROPERTIES LANGUAGE CXX)
add_library(vinco_lua54 STATIC ${lua_files})
target_include_directories(vinco_lua54 PUBLIC "${lua_folder}")
target_compile_options(vinco_lua54 PRIVATE /EHsc)
foreach(program lua luac)
  add_executable(${program} "${lua_folder}/${program}.c")
  target_link_libraries(${program} PRIVATE vinco_lua54)
  target_compile_options(${program} PRIVATE /EHsc)
endforeach()
