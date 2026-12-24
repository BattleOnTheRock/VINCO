# Small pieces of the Lua host. Their tests stand in the programs of the host (luabasetest, luastoretest, luanativestest, luapagestest,
# luatest) and in tests/lua-contract. Built alone, this part runs all of them, and the tests of the mods as well.
if(NOT TARGET VINCO)
  foreach(part L-A L-B L-C L-D L-E L-G R7)
    include(${CMAKE_CURRENT_LIST_DIR}/${part}.cmake)
  endforeach()
endif()
