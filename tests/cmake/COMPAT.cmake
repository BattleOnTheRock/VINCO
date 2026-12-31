# Mods made for other loaders: recognising them, running those we can serve (docs/COMPATIBILITY.md).
vinco_test(testplugin SHARED SOURCES tests/testplugin.cpp)  # also in H-B.cmake
vinco_test(foreignfilestest SOURCES tests/foreignfilestest.cpp menu/lua/foreign_files.cpp ARGS $<TARGET_FILE:testplugin>)
if(TARGET foreignfilestest)
  add_dependencies(foreignfilestest testplugin)
endif()
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # LUA_HOST
vinco_test(foreignscripttest SOURCES tests/foreignscripttest.cpp LIBS ${LUA_HOST} EHA)

# The engine for native plugins, with plugins of ours in every kind and in every kind of trouble.
include(${S}/hook/foreign/engine.cmake)
set(foreign_plugins)
foreach(role GOOD THREAD CRASH_ATTACH CRASH_START REFUSES FAULTS ONLINE CLINGS VISE SHVI)
  vinco_test(foreignplugin_${role} SHARED SOURCES tests/foreignplugin.cpp LIBS VINCOForeign)
  target_compile_definitions(foreignplugin_${role} PRIVATE ROLE_${role} SHVI_HASH=0xFA92E226ull ONLINE_NATIVE=0xD050042F598F4C99ull)
  target_compile_options(foreignplugin_${role} PRIVATE /GT)
  list(APPEND foreign_plugins "${role}=$<TARGET_FILE:foreignplugin_${role}>")
endforeach()
vinco_test(foreignenginetest SOURCES tests/foreignenginetest.cpp menu/lua/foreign_files.cpp ARGS $<TARGET_FILE:VINCOForeign> @WORK@ ${foreign_plugins} EHA)
target_compile_options(foreignenginetest PRIVATE /GT)
vinco_test(foreignhosttest SOURCES tests/foreignhosttest.cpp menu/foreign_host.cpp menu/lua/foreign_files.cpp ARGS $<TARGET_FILE:VINCOForeign> @WORK@ ${foreign_plugins} EHA)
target_compile_options(foreignhosttest PRIVATE /GT)
