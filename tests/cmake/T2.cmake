# The menu's drawing without the game: what decides (navtest) and how the pages look (uitest; with a folder it saves the pictures)
vinco_test(navtest SOURCES tests/navtest.cpp)
vinco_test(uitest SOURCES tests/uitest.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite)

# The made-up game of the page renderer, read by the menu's own readers. With the whole menu, as in the whole program: the walk through the
# vehicle workshop, about a minute and a half. It fits parts of that game and looks whether the car, the counters and the search follow.
vinco_test(sampleimagetest SOURCES tests/sampleimagetest.cpp menu/game/image.cpp menu/game/texts.cpp menu/game/goods.cpp menu/game/goods_memory.cpp menu/game/carparts.cpp menu/features/carcare.cpp
  ARGS ${S}/tests/pagerender_hook.cpp EHA)
if(TARGET VINCO AND TARGET clockrun)
  add_test(NAME workshopwalk COMMAND ${CMAKE_COMMAND} -DRENDERER=$<TARGET_FILE:clockrun> -DMENU=$<TARGET_FILE:VINCO> -DNAMES=${S}/VINCO_ModelNames.tsv
    -DWORK=${CMAKE_BINARY_DIR}/work/workshopwalk -P ${S}/tests/support/workshop_walk.cmake)
  set_tests_properties(workshopwalk PROPERTIES TIMEOUT 600)
endif()
