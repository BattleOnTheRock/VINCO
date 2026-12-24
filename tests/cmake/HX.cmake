# The whole hook. In the whole program VINCOHook.dll and VINCO.asi are there already (CMakeLists.txt) and so are the tests of the hook's
# parts; built alone, this file makes them, with the same flags.
foreach(part H-A H-B H-C H-D O-D)
  include(${CMAKE_CURRENT_LIST_DIR}/${part}.cmake)
endforeach()
if(NOT TARGET VINCOHook)
  file(GLOB hookFiles CONFIGURE_DEPENDS ${S}/hook/*.cpp ${S}/hook/*.asm)
  add_library(VINCOHook SHARED ${hookFiles})
  target_include_directories(VINCOHook PRIVATE ${S}/sdk)
  target_compile_options(VINCOHook PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /EHa /GT /utf-8>)
  target_link_libraries(VINCOHook PRIVATE vinco_minhook psapi)
  vinco_product(VINCOHook VINCOHook.dll "VINC\\x00D8, the hook")
endif()

# In the whole program every tests/*_test.py runs anyway.
if(NOT TARGET VINCO)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_FOUND)
    add_test(NAME build_flags_test COMMAND ${Python3_EXECUTABLE} -I -B ${CMAKE_CURRENT_LIST_DIR}/../build_flags_test.py)
  endif()
endif()

# The thread that writes the menu's files.
vinco_test(latewritertest SOURCES tests/latewritertest.cpp menu/late_writer.cpp hook/detour.cpp hook/image.cpp LIBS vinco_minhook)

# The two as they are shipped, in a program that stands for the game. VINCO.asi is there only in the whole program.
vinco_test(wholetest_game SHARED SOURCES tests/wholetest.cpp)
vinco_test(wholetest_plugin SHARED SOURCES tests/wholetest.cpp)
if(TARGET wholetest_game AND TARGET wholetest_plugin AND TARGET testplugin AND TARGET VINCOHook)
  target_compile_definitions(wholetest_game PRIVATE WHOLE_GAME)
  target_compile_definitions(wholetest_plugin PRIVATE WHOLE_PLUGIN)
  set(menu -)
  if(TARGET VINCO)
    set(menu $<TARGET_FILE:VINCO>)
  endif()
  vinco_test(wholetest SOURCES tests/wholetest.cpp hook/detour.cpp hook/image.cpp LIBS vinco_minhook d3d12 dxgi EHA
    ARGS $<TARGET_FILE:VINCOHook> ${menu} $<TARGET_FILE:wholetest_game> $<TARGET_FILE:wholetest_plugin> $<TARGET_FILE:testplugin> ${S})
  add_dependencies(wholetest VINCOHook wholetest_game wholetest_plugin testplugin)
  if(TARGET VINCO)
    add_dependencies(wholetest VINCO)
  endif()
endif()
