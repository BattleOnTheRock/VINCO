# The library of clothes read from the running game, and the lists of the bodyguards.
vinco_test(clotheslivetest SOURCES tests/clotheslivetest.cpp menu/clothes_live.cpp menu/game/goods.cpp menu/game/goods_memory.cpp menu/game/image.cpp menu/game/texts.cpp
           ARGS ${S}/menu/wardrobe_studio.inc EHA)
vinco_test(guardlisttest SOURCES tests/guardlisttest.cpp)
vinco_test(gridpicktest SOURCES tests/gridpicktest.cpp)
vinco_test(weaponcatalogtest SOURCES tests/weaponcatalogtest.cpp menu/game/goods.cpp menu/game/goods_memory.cpp menu/game/image.cpp menu/game/texts.cpp ARGS ${S}/VINCO_Thumbs.tsv EHA)
# The row that says how many clothes the running game has, in the real menu. Only in the whole program, as licencestarttest (LW.cmake).
if(TARGET VINCO)
  vinco_test(clothesrowtest SOURCES tests/clothesrowtest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> @WORK@)
  add_dependencies(clothesrowtest pagerender VINCO)
  # Parts from any weapon: the places without a known kind have their own tabs and names, on the page and in the studio.
  vinco_test(weaponplacestest SOURCES tests/weaponplacestest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> @WORK@)
  add_dependencies(weaponplacestest pagerender VINCO)
endif()
