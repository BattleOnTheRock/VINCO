# The functions of vh for panels, the phone, the world, drawing and the map: a program of their own (it comes with G-L-E), and their
# contract in Lua under the real host. The library of the host and modtest come from L-A.cmake.
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)
if(EXISTS ${S}/tests/luaworldtest.cpp)
  vinco_test(luaworldtest SOURCES tests/luaworldtest.cpp tests/luaworldtest_other.cpp LIBS ${LUA_HOST} EHA)
endif()

# The contract lies in tests/lua-contract, or, while the parts are built alone, beside the specification.
set(contract ${S}/tests/lua-contract)
if(NOT EXISTS ${contract}/mods/c-world AND DEFINED U)
  set(contract ${U}/spec/lua-host/contract)
endif()
foreach(one mods/c-panels mods/c-world mods/c-denied mods-new/n-texts mods-new/n-phone)
  if(EXISTS ${contract}/${one}/test.lua)
    get_filename_component(mod ${one} NAME)
    get_filename_component(among ${one} DIRECTORY)
    set(work ${CMAKE_BINARY_DIR}/work/lua-${mod})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME lua-${mod} COMMAND modtest ${contract}/${among} ${work} ${mod})
  endif()
endforeach()
