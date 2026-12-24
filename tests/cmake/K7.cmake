# Training: the rules, the search in the story machine's memory, setting and freezing, all on a made-up game.
vinco_test(trainingtest SOURCES tests/trainingtest.cpp menu/features/training.cpp menu/game/story_memory.cpp menu/game/image.cpp ARGS ${S})
# What the menu does with its rows, read in its source.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
  add_test(NAME training_wiring_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/training_wiring_test.py ${S})
else()
  message(STATUS "left out: training_wiring_test (no Python 3)")
endif()
