# The licence pages, the table of licences and the check for them. Python only.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(NOT Python3_FOUND)
  message(STATUS "left out: licence_pages_test (no Python 3)")
elseif(NOT TEST licence_pages_test)
  add_test(NAME licence_pages_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/licence_pages_test.py)
endif()
