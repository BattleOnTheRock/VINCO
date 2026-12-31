# The mods' stores follow the saves of the game; the protection of the saves; switching mods on and off.
vinco_test(savecoretest SOURCES tests/savecoretest.cpp)
vinco_test(modsplittest SOURCES tests/modsplittest.cpp ARGS @WORK@)  # the parts that left Better Life take along what the player had
vinco_test(startplacetest SOURCES tests/startplacetest.cpp)  # where you start after a load
vinco_test(wholescenetest SOURCES tests/wholescenetest.cpp)  # the vehicles and people round you, staged again
vinco_test(savestatestest SOURCES tests/savestatestest.cpp menu/save_states.cpp menu/late_writer.cpp LIBS ${LUA_HOST} EHA)
# The account book of all mods, alone and in the host with saves that come and go
vinco_test(accountbooktest SOURCES tests/accountbooktest.cpp menu/save_states.cpp LIBS ${LUA_HOST} EHA)
vinco_test(saveguardtest SOURCES tests/saveguardtest.cpp)
vinco_test(modlinkstest SOURCES tests/modlinkstest.cpp ARGS ${S}/mods-builtin/scripts/better-life/links.txt)  # what needs what
vinco_test(lifecycletest SOURCES tests/lifecycletest.cpp menu/game/goods.cpp menu/game/goods_memory.cpp menu/game/image.cpp menu/game/texts.cpp menu/features/weather_names.cpp
  ARGS ${S}/mods-builtin/scripts @WORK@ LIBS ${LUA_HOST} EHA)
if(TARGET VINCO)  # the real menu, only in the whole program
  vinco_test(saveprotectionwalk SOURCES tests/saveprotectionwalk.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> @WORK@)
  add_dependencies(saveprotectionwalk pagerender VINCO)
endif()
