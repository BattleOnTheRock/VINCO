# The small plugin, and a program that tries it on a stand-in table: tests/plugintest.cpp with PLUGIN_ALONE.
# Package H-B registers the same source without PLUGIN_ALONE as plugintest, with hook/plugins.cpp, table.cpp, crash.cpp and detour.cpp and
# what they need. Until these are there the source is only compiled here, so that it keeps up with hook/inner.h.
vinco_test(testplugin SHARED SOURCES tests/testplugin.cpp)
vinco_test(testplugintest SOURCES tests/plugintest.cpp ARGS $<TARGET_FILE:testplugin>)
if(TARGET testplugintest AND TARGET testplugin)
  target_compile_definitions(testplugintest PRIVATE PLUGIN_ALONE)
  add_dependencies(testplugintest testplugin)
endif()
if(NOT EXISTS ${S}/hook/plugins.cpp AND EXISTS ${S}/tests/plugintest.cpp)
  add_library(plugintest_compiles OBJECT ${S}/tests/plugintest.cpp)
  target_include_directories(plugintest_compiles PRIVATE ${S}/sdk ${S}/tests)
  target_compile_options(plugintest_compiles PRIVATE /W4 /utf-8 /EHsc)
endif()
