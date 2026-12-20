cmake_minimum_required(VERSION 3.21)
project(ViceHook VERSION 0.3.4 LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook is x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

include(FetchContent)
# MinHook v1.3.3 has no CMakeLists.txt; FetchContent_Populate is retained
# intentionally for this external project until its build layout changes.
if(POLICY CMP0169)
  cmake_policy(SET CMP0169 OLD)
endif()
FetchContent_Declare(minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG v1.3.3)
FetchContent_GetProperties(minhook)
if(NOT minhook_POPULATED)
  FetchContent_Populate(minhook)  # v1.3.3 has no CMake build of its own
endif()
add_library(minhook STATIC
  ${minhook_SOURCE_DIR}/src/buffer.c ${minhook_SOURCE_DIR}/src/hook.c ${minhook_SOURCE_DIR}/src/trampoline.c
  ${minhook_SOURCE_DIR}/src/hde/hde64.c)
target_include_directories(minhook PUBLIC ${minhook_SOURCE_DIR}/include)

# Lua 5.4 for Lua mods (docs/lua-api.md, ported from ViceHook 0.9.0 on 2026-12-13). Source only, pinned by hash,
# built here as C++ (a Lua error unwinds through the menu's C++ frames with their destructors); nothing extra to ship.
FetchContent_Declare(lua
  URL https://www.lua.org/ftp/lua-5.4.7.tar.gz
  URL_HASH SHA256=9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_GetProperties(lua)
if(NOT lua_POPULATED)
  FetchContent_Populate(lua)
endif()
set(LUA_SOURCES lapi lcode lctype ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring ltable
  ltm lundump lvm lzio lauxlib lbaselib lcorolib ldblib liolib lmathlib loadlib loslib lstrlib ltablib lutf8lib linit)
list(TRANSFORM LUA_SOURCES PREPEND ${lua_SOURCE_DIR}/src/)
list(TRANSFORM LUA_SOURCES APPEND .c)
set_source_files_properties(${LUA_SOURCES} PROPERTIES LANGUAGE CXX)
add_library(lua54 STATIC ${LUA_SOURCES})
target_include_directories(lua54 PUBLIC ${lua_SOURCE_DIR}/src)

# The loader: ViceHook.dll (+ ViceHook.lib, the import library plugins link to)
add_library(ViceHook SHARED src/core.cpp src/overlay.cpp src/console.cpp src/trace.cpp src/input.cpp src/spawn.cpp
            src/vehparts.cpp)
target_link_libraries(ViceHook PRIVATE minhook psapi)
target_compile_options(ViceHook PRIVATE /W4 /EHa)

# The bundled cheat menu: ViceMenu.asi
enable_language(ASM_MASM)  # menu/fov_stub.asm (2026-12-19)
add_library(ViceMenu SHARED menu/menu.cpp menu/catalog_logger.cpp menu/candidate_store.cpp menu/luahost.cpp menu/fov_stub.asm)
target_link_libraries(ViceMenu PRIVATE ViceHook lua54)
set_target_properties(ViceMenu PROPERTIES SUFFIX ".asi")
target_compile_options(ViceMenu PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/bigobj> $<$<COMPILE_LANGUAGE:CXX>:/EHa>)

# Release zip layout: bin/ (drop-in files) and SDK/ (headers + import library)
install(TARGETS ViceHook RUNTIME DESTINATION bin ARCHIVE DESTINATION SDK/lib)
install(TARGETS ViceMenu RUNTIME DESTINATION bin)
install(DIRECTORY sdk/inc/ DESTINATION SDK/inc)
install(FILES README.md LICENSE NOTICE.md DESTINATION .)
install(FILES third_party/LICENSE-MinHook.txt third_party/LICENSE-Lua.txt third_party/LICENSE-Kerosene.txt DESTINATION .)
# Model names and the VINCO header logo. The name list is local data (vi-data, SixStarMods, NotHGM) and may be absent
# in a public checkout: the menu then shows hashes instead of names.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ViceHook_ModelNames.tsv")
  install(FILES ViceHook_ModelNames.tsv DESTINATION bin)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ViceHook_Workshop.tsv")
  install(FILES ViceHook_Workshop.tsv DESTINATION bin)
endif()
install(FILES assets/brand/VINCO_Logo.png assets/brand/VINCO_Speedo.png DESTINATION bin)
# Built-in Lua mods: they ship switched off (manifest "default = off"); TOOLS > Lua Mods switches them on.
install(DIRECTORY mods-builtin/scripts/ DESTINATION bin/scripts)
# Thumbnail atlas (tools/build_thumb_atlas.py --out .): installed beside the menu when present.
# Clothing Library list (tools/build_clothing_catalog.py, local vi-data; read at runtime, not compiled in).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ViceHook_Clothing.tsv")
  install(FILES ViceHook_Clothing.tsv DESTINATION bin)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ViceHook_Thumbs.tsv")
  install(FILES ViceHook_Thumbs.tsv DESTINATION bin)
endif()
if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/thumbs")
  install(DIRECTORY thumbs/ DESTINATION bin/thumbs)
endif()
install(FILES docs/lua-api.md DESTINATION .)
install(FILES docs/DISCOVERY-LOGGER.md docs/FEATURES.md DESTINATION docs)

# Offline check against a game dump: build/Release/selftest.exe <game_scarlett_master.exe>
# (without an argument: the console's argument parser only)
add_executable(selftest tests/selftest.cpp src/overlay.cpp src/console.cpp src/trace.cpp src/input.cpp src/spawn.cpp)
target_link_libraries(selftest PRIVATE minhook psapi)
target_compile_options(selftest PRIVATE /EHa)

# Plugin loading and hot reload with a stand-in plugin: build/Release/reloadtest.exe build/Release/testplugin.asi
add_library(testplugin SHARED tests/testplugin.cpp)
set_target_properties(testplugin PROPERTIES SUFFIX ".asi")
add_executable(reloadtest tests/reloadtest.cpp src/overlay.cpp src/console.cpp src/trace.cpp src/input.cpp src/spawn.cpp)
target_link_libraries(reloadtest PRIVATE minhook psapi)
target_compile_options(reloadtest PRIVATE /EHa)

# Spawning experiments in game (docs/SPAWNING.md): copy build/Release/SpawnLab.asi into the mods folder, then reload
add_library(SpawnLab SHARED tests/spawnlab.cpp)
target_link_libraries(SpawnLab PRIVATE ViceHook)
set_target_properties(SpawnLab PROPERTIES SUFFIX ".asi")


# Portable persistence/concurrency test for the discovery catalog (no game needed).
find_package(Threads REQUIRED)
add_executable(catalogtest tests/catalogtest.cpp menu/catalog_logger.cpp)
target_include_directories(catalogtest PRIVATE menu)
target_link_libraries(catalogtest PRIVATE Threads::Threads)
enable_testing()
add_test(NAME catalogtest COMMAND catalogtest)

# Unit test for the nearby-entity native output buffer parser (no game needed).
add_executable(nearbybuffertest tests/nearbybuffertest.cpp)
target_include_directories(nearbybuffertest PRIVATE sdk/inc menu)
add_test(NAME nearbybuffertest COMMAND nearbybuffertest)

# Discovery pipeline logic: validation/classification, verdicts, candidate collector (no game needed).
add_executable(discoverytest tests/discoverytest.cpp menu/candidate_store.cpp)
target_include_directories(discoverytest PRIVATE sdk/inc menu)
add_test(NAME discoverytest COMMAND discoverytest)
# Lua mods host (ViceHook 0.9.0's tests/luatest.cpp, MIT): sandbox, pages, budget, hotkeys against a stand-in game.
add_executable(luatest tests/luatest.cpp menu/luahost.cpp)
target_link_libraries(luatest PRIVATE lua54)
target_compile_options(luatest PRIVATE /W4 /utf-8)
target_compile_definitions(luatest PRIVATE _CRT_SECURE_NO_WARNINGS)
add_test(NAME luatest COMMAND luatest)

# Verifies the curated single-weapon library has complete unique entries.
add_executable(weaponcatalogtest tests/weaponcatalogtest.cpp)
target_include_directories(weaponcatalogtest PRIVATE menu)
add_test(NAME weaponcatalogtest COMMAND weaponcatalogtest)

# Renders a sample draw list (rects, text, an image, notifications) to overlaytest.png
add_executable(overlaytest tests/overlaytest.cpp)
target_compile_options(overlaytest PRIVATE /EHa)

# Hub menu chrome: navigation, layout, hit regions, rendered focus/tabs (menu/hub_ui.h)
add_executable(hubtest tests/hubtest.cpp)
target_compile_options(hubtest PRIVATE /EHa /W4)
add_test(NAME hubtest COMMAND hubtest)

# Control Center UI (redesign): layout, dashboard focus, hit regions, rendered screens (menu/vice_ui.h)
add_executable(viceuitest tests/viceuitest.cpp)
target_compile_options(viceuitest PRIVATE /EHa /W4)
add_test(NAME viceuitest COMMAND viceuitest)

# Thumbnail atlas index and page cache (menu/thumb_atlas.h); no images involved
add_executable(thumbtest tests/thumbtest.cpp)
target_compile_options(thumbtest PRIVATE /EHsc /W4)
add_test(NAME thumbtest COMMAND thumbtest)

# Garage experiment (menu/garage_items.h): item name hashes, plan and undo list
add_executable(garagetest tests/garagetest.cpp)
target_compile_options(garagetest PRIVATE /EHsc /W4)
add_test(NAME garagetest COMMAND garagetest)

# Signal recorder (menu/signal_recorder.h): filter, bounded buffers, file writing and rotation
add_executable(signaltest tests/signaltest.cpp)
target_compile_options(signaltest PRIVATE /EHsc /W4)
add_test(NAME signaltest COMMAND signaltest)
add_executable(wallettest tests/wallettest.cpp)
target_compile_options(wallettest PRIVATE /EHsc /W4)
add_test(NAME wallettest COMMAND wallettest)
# 0.8.2: plugin reload, the hook register and the crash report (ROADMAP.md P0 stability)
add_test(NAME reloadtest COMMAND reloadtest $<TARGET_FILE:testplugin>)
# 0.9.0: the update check's parsing and version compare (ROADMAP.md P2), no network
add_executable(updatetest tests/updatetest.cpp)
target_compile_options(updatetest PRIVATE /EHsc /W4)
add_test(NAME updatetest COMMAND updatetest)

# GUI design templates (sample data) rendered through the overlay paint code; not a test.
add_executable(guimockup tests/guimockup.cpp)
target_compile_options(guimockup PRIVATE /EHa /utf-8)

# Offline page renderer for the README gallery (tools/render_gallery.py): a stand-in ViceHook.dll that loads the real
# ViceMenu.asi without the game and saves every menu page as a PNG. Own output folder, so its ViceHook.dll and
# ViceHook.lib never mix with the real ones; not installed and not a test.
add_library(pagerender_hook SHARED tests/pagerender_hook.cpp)
target_compile_options(pagerender_hook PRIVATE /EHa /utf-8)
target_link_libraries(pagerender_hook PRIVATE d2d1 dwrite windowscodecs ole32)
set_target_properties(pagerender_hook PROPERTIES OUTPUT_NAME ViceHook
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pagerender/$<CONFIG>"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pagerender/$<CONFIG>"
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pagerender/$<CONFIG>"
  PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pagerender/$<CONFIG>")
add_executable(pagerender tests/pagerender_main.cpp)
target_compile_options(pagerender PRIVATE /utf-8)
target_link_libraries(pagerender PRIVATE pagerender_hook)
set_target_properties(pagerender PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pagerender/$<CONFIG>"
  PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pagerender/$<CONFIG>")
