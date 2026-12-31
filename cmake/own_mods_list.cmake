# Writes own_mods_list.h: for each mod that comes with this build its files and one SHA-256 over all of them. The menu compares a mod in the
# mods folder with it before it treats the mod as VINCO's own (menu/lua/own_mods.cpp): the name of a folder and a line "author" prove nothing.
#   cmake -DFROM=<folder with the mods> -DOUT=<own_mods_list.h> [-DSOURCE=<folder of the source>] -P cmake/own_mods_list.cmake
# Run at every build (cmake/vinco_own_mods.cmake), so the list is never older than the mods; the file is only written when it differs.
# What counts: every file of a mod but what a player or the mod writes while playing (store.json*, settings.json*, *.before-*), as the
# package leaves them out (CMakeLists.txt, install of mods-builtin/scripts). A line end counts as LF, also when a checkout made CRLF of it.
# The sum of a mod is the SHA-256 of the lines "<path>\n<SHA-256 of the file>\n" in the order of the paths. tools/own_mods.py does the same
# in Python, and tests/own_mods_test.py compares the two: change them together.
cmake_minimum_required(VERSION 3.21)
if(NOT FROM OR NOT OUT)
  message(FATAL_ERROR "own_mods_list.cmake: -DFROM=<folder with the mods> -DOUT=<file> are needed")
endif()
get_filename_component(FROM "${FROM}" ABSOLUTE)
set(files_text "")
set(mods_text "")
set(all_sums "")
set(play_sums "")
set(first 0)
set(mods 0)
file(GLOB folders LIST_DIRECTORIES true RELATIVE "${FROM}" "${FROM}/*")
list(SORT folders COMPARE STRING)
foreach(mod ${folders})
  if(NOT EXISTS "${FROM}/${mod}/main.lua" OR NOT EXISTS "${FROM}/${mod}/manifest.ini")
    continue()  # a single file, the folder lib, something else: no mod of ours
  endif()
  if(NOT mod MATCHES "^[a-z0-9][a-z0-9-]*$")
    message(FATAL_ERROR "own_mods_list.cmake: the folder \"${mod}\" is no name of a mod (small letters, digits, -)")
  endif()
  file(GLOB_RECURSE files LIST_DIRECTORIES false RELATIVE "${FROM}/${mod}" "${FROM}/${mod}/*")
  list(SORT files COMPARE STRING)
  set(listing "")
  set(play_listing "")
  set(count 0)
  foreach(file ${files})
    get_filename_component(name "${file}" NAME)
    if(name MATCHES "^(store|settings)\\.(json|before-)" OR name MATCHES "\\.before-" OR name MATCHES "\\.part$")
      continue()
    endif()
    if(NOT file MATCHES "^[A-Za-z0-9_.-]+(/[A-Za-z0-9_.-]+)*$")
      message(FATAL_ERROR "own_mods_list.cmake: ${mod}/${file}: a name with other signs than letters, digits, _ . - cannot be listed")
    endif()
    file(READ "${FROM}/${mod}/${file}" text)
    string(REPLACE "\r\n" "\n" text "${text}")
    string(SHA256 sum "${text}")
    string(APPEND listing "${file}\n${sum}\n")
    # The tests of a mod are not in the normal package (CMakeLists.txt, install): a second sum over the mods without them. The same rule:
    # testPath in menu/lua/own_mods.cpp, TESTS in tools/own_mods.py.
    if(NOT name MATCHES "^test\\.lua$|_test\\.lua$" AND NOT "${mod}/${file}" MATCHES "^probe/")
      string(APPEND play_listing "${file}\n${sum}\n")
    endif()
    string(APPEND files_text "    {\"${file}\", \"${sum}\"},\n")
    math(EXPR count "${count} + 1")
  endforeach()
  string(SHA256 sum "${listing}")
  string(APPEND mods_text "    {\"${mod}\", \"${sum}\", ${first}, ${count}},\n")
  string(APPEND all_sums "${mod} ${sum}\n")
  if(NOT play_listing STREQUAL "")  # the Game probe is all test: the normal package has no such mod
    string(SHA256 sum "${play_listing}")
    string(APPEND play_sums "${mod} ${sum}\n")
  endif()
  math(EXPR first "${first} + ${count}")
  math(EXPR mods "${mods} + 1")
endforeach()
if(mods EQUAL 0)
  message(FATAL_ERROR "own_mods_list.cmake: no mod in ${FROM}")
endif()
string(SHA256 mark "${all_sums}")
string(SHA256 play_mark "${play_sums}")
set(of_source false)
if(SOURCE)
  get_filename_component(own "${SOURCE}/mods-builtin/scripts" ABSOLUTE)
  if(own STREQUAL FROM)
    set(of_source true)
  endif()
endif()
set(text "// Written at every build by cmake/own_mods_list.cmake. Not by hand: change the mods and build.\n\
// ${mods} mods, ${first} files. Read by menu/lua/own_mods.cpp only, behind menu/mod_grants.h (OwnList).\n\
#pragma once\n\
namespace vhmods::built {\n\
inline constexpr OwnList::File kFiles[] = {\n${files_text}};\n\
inline constexpr OwnList::Mod kMods[] = {\n${mods_text}};\n\
// One sum over all of them. tests/own_mods_test.py finds it in the finished VINCO.asi and compares it with the mods of the package.\n\
inline constexpr char kMark[] = \"VINCO-OWN-MODS:${mark}\";\n\
// The same over the mods without their tests, as the normal package holds them.\n\
inline constexpr char kPlayMark[] = \"VINCO-OWN-PLAY:${play_mark}\";\n\
// false: made from another folder than the source's own mods (a package for tests with mods of its own). Never a release.\n\
inline constexpr bool kOfTheSource = ${of_source};\n\
}  // namespace vhmods::built\n")
set(old "")
if(EXISTS "${OUT}")
  file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL text)
  file(WRITE "${OUT}" "${text}")
  message(STATUS "own mods: ${mods} mods, ${first} files -> ${OUT}")
endif()
