# The weapon list, its headings, sets and marks, and the tiles of the workshop. The tests stand in the lists of the packages that made them;
# built alone, this part runs them. In the whole program they come by themselves.
if(PROJECT_NAME STREQUAL "pkg")
  foreach(part T4 MD K3 K8 M1)
    include(${CMAKE_CURRENT_LIST_DIR}/${part}.cmake)
  endforeach()
  vinco_test(langtest SOURCES tests/langtest.cpp ARGS ${S})
  vinco_test(uitest SOURCES tests/uitest.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite)
  add_test(NAME release_studio_pics_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/release_studio_pics_test.py)
  add_test(NAME langfiles COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/lang_test.py)
endif()
