# Used by CMakeLists.txt and by tests/cmake/COMPAT.cmake.
# old names on purpose, whole file: it names the loaders those mods were made for
if(NOT TARGET VINCOForeign)
  set(E ${CMAKE_CURRENT_LIST_DIR})
  add_library(VINCOForeign SHARED ${E}/engine.cpp ${E}/exports.cpp ${E}/hosts.cpp ${E}/rows.cpp ${E}/../../menu/lua/foreign_files.cpp)
  target_include_directories(VINCOForeign PRIVATE ${E}/../../sdk)
  target_compile_options(VINCOForeign PRIVATE /W4 /utf-8 /EHa /GT /bigobj)  # /GT: the plugins' scripts are fibers
  target_link_libraries(VINCOForeign PRIVATE user32)
  # In a folder of its own, as in the package, so that no program beside it takes it for the original.
  set_target_properties(VINCOForeign PROPERTIES OUTPUT_NAME ViceHook)
  foreach(kind RUNTIME LIBRARY ARCHIVE)
    set_target_properties(VINCOForeign PROPERTIES ${kind}_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/foreign)
  endforeach()
endif()
