# The 3D module (VincoStudio.dll) and its tests.
include(${S}/studio/targets.cmake)
if(PROJECT_NAME STREQUAL "pkg")  # the whole program registers every tests/*_test.py by itself
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_test(NAME model_index_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/model_index_test.py ${S})
endif()
