set(painting hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp)
vinco_test(overlaytest SOURCES tests/overlaytest.cpp hook/draw_list.cpp hook/damage.cpp)
vinco_test(paintertest SOURCES tests/paintertest.cpp ${painting} LIBS dwrite)

# The page renderer in build/pagerender/Release (tools/render_gallery.py, tools/make_gallery.py and tests/page_fit_test.py look there),
# the same with a clock of its own, and their test with a small plugin in the menu's place.
vinco_test(pagerender SOURCES tests/pagerender_main.cpp tests/pagerender_hook.cpp menu/game/image.cpp ${painting} LIBS dwrite user32 NOT_A_TEST)
vinco_test(clockrun SOURCES tests/clockrun.cpp tests/pagerender_hook.cpp menu/game/image.cpp ${painting} LIBS vinco_minhook dwrite user32 NOT_A_TEST)
vinco_test(pagerenderplugin SHARED SOURCES tests/pagerender_main.cpp LIBS user32)
vinco_test(pagerendertest SOURCES tests/pagerender_main.cpp ${painting} LIBS dwrite ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:clockrun> $<TARGET_FILE:pagerenderplugin> @WORK@)
if(TARGET pagerendertest AND TARGET pagerenderplugin)
  set_target_properties(pagerender PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pagerender")
  target_compile_definitions(pagerenderplugin PRIVATE PAGERENDER_PLUGIN)
  target_compile_definitions(pagerendertest PRIVATE PAGERENDER_TEST)
  add_dependencies(pagerendertest pagerender clockrun pagerenderplugin)
endif()
