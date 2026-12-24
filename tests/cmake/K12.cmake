# Goods and weather for mods. The mods that use them are tested by modtest, the host by the tests of L-G; built alone, this part runs them
# as well. In the whole program L-G.cmake comes by itself, a second time its tests would be there twice.
if(NOT TARGET VINCO)
  include(${CMAKE_CURRENT_LIST_DIR}/L-G.cmake)
endif()
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # LUA_HOST: the library to link
vinco_test(luagoodstest SOURCES tests/luagoodstest.cpp menu/game/goods.cpp menu/game/goods_memory.cpp menu/game/image.cpp menu/game/texts.cpp
           menu/features/weather_names.cpp LIBS ${LUA_HOST} EHA)
