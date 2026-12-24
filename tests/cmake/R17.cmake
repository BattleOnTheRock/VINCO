# The lists of the studios as a file (menu/game_lists.h), and the made-up ones of the page renderer in the menu's own readers.
vinco_test(gameliststest SOURCES tests/gameliststest.cpp menu/clothes_live.cpp menu/game/goods.cpp menu/game/goods_memory.cpp menu/game/carparts.cpp menu/game/image.cpp menu/game/texts.cpp EHA)
# The page renderer with those lists and with a file of paints: what its pictures and its walk through the wardrobe say.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(TARGET pagerender AND TARGET VINCO AND Python3_FOUND AND EXISTS ${S}/tests/picture_walk_test.py)
  add_test(NAME picture_walk_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/picture_walk_test.py --build ${CMAKE_BINARY_DIR})
endif()
