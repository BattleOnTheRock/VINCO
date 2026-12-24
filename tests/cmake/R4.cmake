# The input step of the menu: who gets a press, a click, and what "back" takes away.
vinco_test(inputlayerstest SOURCES tests/inputlayerstest.cpp)
# The same with the real menu: the page renderer presses, the texts of its pictures say where the player stands.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(TARGET pagerender AND TARGET VINCO AND Python3_FOUND AND EXISTS ${S}/tests/input_walk_test.py)
  add_test(NAME input_walk_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/input_walk_test.py --build ${CMAKE_BINARY_DIR})
endif()
