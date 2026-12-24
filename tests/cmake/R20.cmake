# The pages against the finished program: numbers, licences, links, names, texts. seen_in_game_test belongs to this part.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
  add_test(NAME seen_in_game_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/seen_in_game_test.py)
else()
  message(STATUS "left out: seen_in_game_test (no Python 3)")
endif()
# Built alone, this part also runs all other tests that look at a page; in the whole program they come by themselves.
if(NOT TARGET VINCO)
  include(${CMAKE_CURRENT_LIST_DIR}/T5.cmake)   # brings modtest, whose last line has numbers of the pages
  include(${CMAKE_CURRENT_LIST_DIR}/L-H.cmake)  # what authors get: examples, docs/lua-api.md, the tools for natives
  vinco_test(langtest SOURCES tests/langtest.cpp ARGS ${S})
  if(Python3_FOUND)
    foreach(name public_copy_test lang_test other_names_test release_gate_test open_data_test)
      if(NOT TEST ${name})
        add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/${name}.py)
      endif()
    endforeach()
  endif()
endif()
