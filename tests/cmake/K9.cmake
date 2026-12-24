# Auto-drive and moving: the decisions of the driver, the push of the runner, the teleport against a made-up world, health.
vinco_test(movingtest SOURCES tests/movingtest.cpp menu/features/moving.cpp menu/game/image.cpp)
vinco_test(autodrivetest SOURCES tests/autodrivetest.cpp menu/features/autodrive.cpp menu/features/moving.cpp menu/game/image.cpp)
vinco_test(langtest SOURCES tests/langtest.cpp ARGS ${S})
if(PROJECT_NAME STREQUAL "pkg")  # the whole program registers every tests/*_test.py by itself
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_test(NAME labs_off_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/labs_off_test.py)
endif()
