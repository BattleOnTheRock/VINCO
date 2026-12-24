# The pages for players: links, the main page in three languages, words of old versions; ways through the menu and numbers.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
  add_test(NAME page_links_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/page_links_test.py)
  add_test(NAME page_menu_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/page_menu_test.py)
else()
  message(STATUS "left out: page_links_test, page_menu_test (no Python 3)")
endif()
