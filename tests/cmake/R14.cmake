# The drawing calls between hook and plugins: records of sdk/vinco/hook.h, vinco::draw, and the way into a list.
vinco_test(drawtest SOURCES tests/drawtest.cpp hook/draw_list.cpp)
# What the pages say to authors of plugins has to be in the SDK.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
  add_test(NAME plugin_names_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/plugin_names_test.py)
else()
  message(STATUS "left out: plugin_names_test (no Python 3)")
endif()
if(NOT TARGET VINCO)  # built alone: the tests of the other parts that a drawing call passes through. In the whole program they are there already
  foreach(part H0 H-A H-B O-A O-D T1 T2 S-B S0 HX)
    include(${S}/tests/cmake/${part}.cmake)
  endforeach()
  vinco_test(mapnamestest SOURCES tests/mapnamestest.cpp ARGS ${S}/mapnames/10-leonida.tsv)
endif()
