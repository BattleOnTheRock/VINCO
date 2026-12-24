# The setup assistant's two pages about the interface and what the menu makes of them: somebody at the pages (setupwalk), then the real
# menu in the page renderer. Without a build of all three it is skipped, so it is told where the build is.
vinco_test(setupwalk SOURCES tests/setupwalk.cpp NOT_A_TEST)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(TARGET pagerender AND TARGET VINCO AND Python3_FOUND AND EXISTS ${S}/tests/interface_walk_test.py)
  add_test(NAME interface_walk_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/interface_walk_test.py --build ${CMAKE_BINARY_DIR})
endif()
