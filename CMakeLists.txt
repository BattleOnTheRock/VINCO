# VINCO: VINCO.asi (the menu), VINCOHook.dll (what the game layer loads), their tests, and the package a player copies.
#   cmake -S . -B build
#   cmake --build build --config Release --parallel
#   ctest --test-dir build -C Release --output-on-failure
#   cmake --install build --config Release --prefix package
# The test version, with the Release test and all tests of the mods, in a build folder of its own (tests-in-game/README.md):
#   cmake -S . -B build-test -DVINCO_TEST_VERSION=ON, or tools/build-test-version.ps1 behind the normal build
# Without a network: -DFETCHCONTENT_SOURCE_DIR_MINHOOK=<folder> -DFETCHCONTENT_SOURCE_DIR_LUA=<folder>
# The 3D module VincoStudio.dll is a project of its own in studio/.
cmake_minimum_required(VERSION 3.21)
project(VINCO VERSION 1.1.0 LANGUAGES C CXX)
if(NOT MSVC)
  message(FATAL_ERROR "VINCO needs Visual C++ (Visual Studio or its Build Tools with \"Desktop development with C++\"). Found: ${CMAKE_CXX_COMPILER_ID}")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "VINCO is 64 bit only, like the game. Configure again in a new folder with -A x64")
endif()
enable_language(ASM_MASM)

option(VINCO_TEST_VERSION "The Release test in the menu, and the tests of the mods in the package. OFF: the normal version for players" OFF)

set(S ${CMAKE_CURRENT_SOURCE_DIR})
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # a player has no package to install
string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")           # every target says its own
# Written with an empty value, so that a file which defines one of them itself says the same.
add_compile_definitions(NOMINMAX= WIN32_LEAN_AND_MEAN= _CRT_SECURE_NO_WARNINGS=)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
# The same source gives the same file: no time of building in it. Where Windows keeps that time stands a number made from the content.
add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/Brepro>)
add_link_options(/Brepro)
include(${S}/cmake/vinco_version.cmake)

# ---- libraries by others, fixed by commit and by checksum --------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG c3fcafdc10146beb5919319d0683e44e3c30d537  # 1.3.4
  SOURCE_SUBDIR nothing-to-build-there)
FetchContent_MakeAvailable(minhook)
include(${S}/cmake/vinco_lua.cmake)

# Detours. Behind hook/detour.h: nothing else includes its header.
set(M ${minhook_SOURCE_DIR})
add_library(vinco_minhook STATIC EXCLUDE_FROM_ALL ${M}/src/buffer.c ${M}/src/hook.c ${M}/src/trampoline.c ${M}/src/hde/hde64.c)
target_include_directories(vinco_minhook PUBLIC ${M}/include)

# ---- the Lua host ------------------------------------------------------------------------------------------------------
# The parts in menu/lua/, compiled once for the menu and for the tests.
file(GLOB luaParts CONFIGURE_DEPENDS ${S}/menu/lua/*.cpp)
add_library(vinco_lua STATIC ${luaParts})
target_compile_options(vinco_lua PRIVATE /W4 /EHa /bigobj /GT)  # /GT: it runs in the menu's script, and fibers change their thread
target_link_libraries(vinco_lua PUBLIC vinco_lua54)

# ---- the menu: VINCO.asi -----------------------------------------------------------------------------------------------
# No link to the hook: it hands its table to vincoStart (sdk/vinco/hook.h).
file(GLOB menuFiles CONFIGURE_DEPENDS ${S}/menu/*.cpp ${S}/menu/game/*.cpp ${S}/menu/features/*.cpp ${S}/menu/util/*.cpp)
add_library(VINCO SHARED ${menuFiles} ${S}/menu/fov_stub.asm)
target_compile_options(VINCO PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /EHa /bigobj /GT>)
target_link_libraries(VINCO PRIVATE vinco_lua)
set_target_properties(VINCO PROPERTIES SUFFIX .asi)
if(VINCO_TEST_VERSION)  # the same file name: the hook loads this one. Windows' details page and the log say which it is
  target_compile_definitions(VINCO PRIVATE VINCO_RELEASE_TEST=1)
  vinco_product(VINCO VINCO.asi "VINC\\x00D8, the menu, test version")
  message(STATUS "VINCO.asi: the test version, with the Release test (VINCO_TEST_VERSION)")
else()
  target_compile_definitions(VINCO PRIVATE VINCO_RELEASE_TEST=0)
  vinco_product(VINCO VINCO.asi "VINC\\x00D8, the menu")
endif()

# ---- the hook: VINCOHook.dll -------------------------------------------------------------------------------------------
file(GLOB hookFiles CONFIGURE_DEPENDS ${S}/hook/*.cpp ${S}/hook/*.asm)
add_library(VINCOHook SHARED ${hookFiles})
target_include_directories(VINCOHook PRIVATE ${S}/sdk)
target_compile_options(VINCOHook PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /EHa /GT>)
target_link_libraries(VINCOHook PRIVATE vinco_minhook psapi)
vinco_product(VINCOHook VINCOHook.dll "VINC\\x00D8, the hook")
option(VINCO_HOOK_GUARD "Control Flow Guard in the hook. OFF until a game with it has been played" OFF)
if(VINCO_HOOK_GUARD)
  target_compile_options(VINCOHook PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/guard:cf>)
  target_link_options(VINCOHook PRIVATE /guard:cf)
endif()

# ---- the engine for plugins made for other loaders, in VINCO/foreign -------------------------------------------
# old names on purpose: the name is the one those plugins ask Windows for. The menu loads it when the player switches such a plugin on.
include(${S}/hook/foreign/engine.cmake)
vinco_product(VINCOForeign ViceHook.dll "VINC\\x00D8, plugins made for other loaders")

# ---- tests -------------------------------------------------------------------------------------------------------------
enable_testing()
include(${S}/cmake/vinco_test.cmake)
# First the tests of the rebuilt parts, a file for each part. The first one to define a name wins, and a test whose source is
# gone is left out with a message: so the list below stays as it is while parts are exchanged.
file(GLOB testLists CONFIGURE_DEPENDS ${S}/tests/cmake/*.cmake)
foreach(list ${testLists})
  include(${list})
endforeach()

# Collecting and looking for models, without the game
vinco_test(catalogtest SOURCES tests/catalogtest.cpp menu/catalog_logger.cpp INCLUDES ${S}/menu)
vinco_test(nearbybuffertest SOURCES tests/nearbybuffertest.cpp INCLUDES ${S}/menu)
vinco_test(discoverytest SOURCES tests/discoverytest.cpp menu/candidate_store.cpp INCLUDES ${S}/menu)
vinco_test(nativeguardtest SOURCES tests/nativeguardtest.cpp EHA)
# The Lua host, and every built-in mod with its own test.lua (docs/mod-tests.md)
vinco_test(luatest SOURCES tests/luatest.cpp ARGS ${S} LIBS vinco_lua EHA)
vinco_test(modtest SOURCES tests/modtest.cpp ARGS ${S}/mods-builtin/scripts @WORK@ LIBS vinco_lua EHA)
if(TARGET modtest)  # the same mods for a player with yards and miles: a test that waits for "8 m" fails in that game
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/work/modtest_imperial")
  add_test(NAME modtest_imperial COMMAND modtest ${S}/mods-builtin/scripts ${CMAKE_BINARY_DIR}/work/modtest_imperial -imperial)
endif()
vinco_test(phonepagestest SOURCES tests/phonepagestest.cpp ARGS ${S} LIBS vinco_lua)
vinco_test(modindextest SOURCES tests/modindextest.cpp ARGS ${S})
# Pages, panels and widgets: pictures by their draw commands, keys and clicks, three languages
vinco_test(launchtest SOURCES tests/launchtest.cpp ARGS ${S})
vinco_test(launchlooktest SOURCES tests/launchlooktest.cpp)
vinco_test(interfacefiletest SOURCES tests/interfacefiletest.cpp)
vinco_test(designstest SOURCES tests/designstest.cpp ARGS ${S})
vinco_test(escmenutest SOURCES tests/escmenutest.cpp ARGS ${S})
vinco_test(notestest SOURCES tests/notestest.cpp ARGS ${S})
vinco_test(notesrulestest SOURCES tests/notesrulestest.cpp)  # how much of it stands on the screen at once, and who goes first
vinco_test(phonetest SOURCES tests/phonetest.cpp)
vinco_test(langtest SOURCES tests/langtest.cpp ARGS ${S})
vinco_test(partmemorytest SOURCES tests/partmemorytest.cpp)
vinco_test(langfilestest SOURCES tests/langfilestest.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite ARGS ${S} @WORK@)  # languages from files
vinco_test(fittest SOURCES tests/fittest.cpp)
vinco_test(widgetmotiontest SOURCES tests/widgetmotiontest.cpp)
vinco_test(scenetest SOURCES tests/scenetest.cpp)  # what stands on the screen when
vinco_test(thumbtest SOURCES tests/thumbtest.cpp)
vinco_test(placeiconstest SOURCES tests/placeiconstest.cpp)
vinco_test(mapnamestest SOURCES tests/mapnamestest.cpp ARGS ${S}/mapnames/10-leonida.tsv)
vinco_test(streettest SOURCES tests/streettest.cpp)
vinco_test(worldsignstest SOURCES tests/worldsignstest.cpp)  # signs over places, between two ticks of the scripts
vinco_test(soundtest SOURCES tests/soundtest.cpp LIBS ole32)  # through Windows' own mixer, on a session of its own
# Rules and numbers of single functions, in a made-up memory of the game where they read it
vinco_test(garagetest SOURCES tests/garagetest.cpp)
vinco_test(garagelotstest SOURCES tests/garagelotstest.cpp)  # the longer place lists: the game's own again when the menu goes
vinco_test(wallettest SOURCES tests/wallettest.cpp)
vinco_test(banklatertest SOURCES tests/banklatertest.cpp)
vinco_test(estatetest SOURCES tests/estatetest.cpp ARGS ${S})
vinco_test(doorstest SOURCES tests/doorstest.cpp)
vinco_test(placestest SOURCES tests/placestest.cpp)
vinco_test(layerstest SOURCES tests/layerstest.cpp ARGS ${S})  # which game layer, where its saves are
vinco_test(bridgetest SOURCES tests/bridgetest.cpp)
vinco_test(tipstest SOURCES tests/tipstest.cpp)  # the game's tips in our look
vinco_test(pedtaskstest SOURCES tests/pedtaskstest.cpp)
vinco_test(footfalltest SOURCES tests/footfalltest.cpp)
vinco_test(setdowntest SOURCES tests/setdowntest.cpp)  # what the menu made comes down onto the ground
vinco_test(gamewritetest SOURCES tests/gamewritetest.cpp)  # checked writes into the game's memory
vinco_test(bodysavetest SOURCES tests/bodysavetest.cpp)  # a borrowed body and the save
vinco_test(nearestvehicletest SOURCES tests/nearestvehicletest.cpp)  # into the closest vehicle
vinco_test(mirrortest SOURCES tests/mirrortest.cpp)
vinco_test(cityprobetest SOURCES tests/cityprobetest.cpp)
vinco_test(weaponcatalogtest SOURCES tests/weaponcatalogtest.cpp INCLUDES ${S}/menu)
vinco_test(signaltest SOURCES tests/signaltest.cpp)
vinco_test(updatetest SOURCES tests/updatetest.cpp)
# Tools, not tests: they print what a page draws, as records (tools/preview_records.h), for tools/launch_preview.py, launch_sheets.py and make_gallery.py
vinco_test(launch_preview SOURCES tools/launch_preview.cpp NOT_A_TEST)
vinco_test(launch_bench SOURCES tools/launch_bench.cpp NOT_A_TEST)
vinco_test(notes_preview SOURCES tools/notes_preview.cpp NOT_A_TEST)
vinco_test(phone_preview SOURCES tools/phone_preview.cpp NOT_A_TEST)
vinco_test(shelf_preview SOURCES tools/shelf_preview.cpp NOT_A_TEST)
# The tests written in Python: every tests/*_test.py and source_sanity.py
find_package(Python3 COMPONENTS Interpreter QUIET)
file(GLOB scripts CONFIGURE_DEPENDS ${S}/tests/*_test.py ${S}/tests/source_sanity.py)
if(NOT Python3_Interpreter_FOUND)
  list(LENGTH scripts count)
  message(WARNING "Python 3 was not found: ${count} tests are left out. Install it from python.org and configure again.")
  set(scripts)
endif()
foreach(script ${scripts})
  get_filename_component(name ${script} NAME_WE)
  file(READ ${script} text)
  if(text MATCHES "\"package\"")  # reads the finished package, which is not there before the install: tools/release_gate.py runs it
    message(STATUS "to be run after the install: tests/${name}.py")
    continue()
  endif()
  set(args)
  if(text MATCHES "argv\\[1\\]")
    set(args ${S})
  elseif(name STREQUAL "mod_sim_test")
    set(args --lua $<TARGET_FILE:lua>)
  elseif(name STREQUAL "mod_lint_test")
    set(args --luac $<TARGET_FILE:luac>)
  endif()
  set(known_lang_test langfiles)  # the names two of them have had so far
  set(known_talk_lines_test talklines)
  if(DEFINED known_${name})
    set(name ${known_${name}})
  endif()
  if(TEST ${name})  # a file of tests/cmake runs it already, in its own way
    continue()
  endif()
  add_test(NAME ${name} COMMAND Python3::Interpreter -I -B ${script} ${args})
endforeach()

# ---- the package: bin/ is what a player copies into the mods folder of the layer -----------------------------------------
install(TARGETS VINCOHook RUNTIME DESTINATION bin)
install(TARGETS VINCO RUNTIME DESTINATION bin/VINCO)
install(TARGETS VINCOForeign RUNTIME DESTINATION bin/VINCO/foreign OPTIONAL)  # a download of its own; a virus scanner may have taken it (31 December 2026)
# Files that may be missing in a public copy: the menu then shows keys in place of names, or English.
function(vinco_install folder)
  foreach(file ${ARGN})
    if(EXISTS ${S}/${file})
      install(FILES ${S}/${file} DESTINATION ${folder})
    else()
      message(STATUS "not in the package: ${file} is not there")
    endif()
  endforeach()
endfunction()
vinco_install(bin/VINCO VINCO_BaseCatalog.tsv VINCO_ModelNames.tsv VINCO_Workshop.tsv VINCO_Clothing.tsv VINCO_Thumbs.tsv
  assets/brand/VINCO_Logo.png assets/brand/VINCO_Speedo.png docs/lua-api.md)
install(DIRECTORY lang/ DESTINATION bin/VINCO/lang FILES_MATCHING PATTERN "*.txt")
install(DIRECTORY mapnames/ DESTINATION bin/VINCO/mapnames FILES_MATCHING PATTERN "*.tsv")
if(IS_DIRECTORY ${S}/thumbs)  # the pictures of the libraries (tools/build_thumb_atlas.py)
  install(DIRECTORY thumbs/ DESTINATION bin/VINCO/thumbs)
endif()
# The Lua mods that come with VINCO. A mod's saved settings are the player's, they are never in the package.
# Their tests go into the test version only. The same rule: cmake/own_mods_list.cmake, testPath in menu/lua/own_mods.cpp, TESTS in tools/own_mods.py.
set(no_tests PATTERN "test.lua" EXCLUDE PATTERN "*_test.lua" EXCLUDE REGEX "/scripts/probe$" EXCLUDE)
if(VINCO_TEST_VERSION)
  set(no_tests)
endif()
install(DIRECTORY mods-builtin/scripts/ DESTINATION bin/scripts PATTERN "store.json*" EXCLUDE PATTERN "settings.json*" EXCLUDE PATTERN "*.before-*" EXCLUDE ${no_tests})
install(DIRECTORY sdk/vinco/ DESTINATION SDK/vinco FILES_MATCHING PATTERN "*.h")
# The licence goes with every copy, and so do the licence texts of what others made (NOTICE.md) and the thanks to them.
foreach(folder . bin/VINCO)
  foreach(file LICENSE.md LICENSE-EXPLAINED.md NOTICE.md CREDITS.md)
    install(FILES ${S}/${file} DESTINATION ${folder})
  endforeach()
endforeach()
vinco_install(. README.md docs/lua-api.md docs/DISCOVERY-LOGGER.md docs/FEATURES.md docs/map-names.md docs/map-places.md docs/radio.md)
vinco_install(data data/LICENSE-nativedb)
