# The tests that were mended last. In the whole program they are there already, from the parts they belong to; built alone they come from here.
if(NOT TARGET VINCO)
  set(people_parts menu/features/people.cpp menu/features/people.guards.cpp menu/features/people.throws.cpp)
  vinco_test(guardstest SOURCES tests/guardstest.cpp ${people_parts} ARGS ${S})
  vinco_test(worldhelperstest SOURCES tests/worldhelperstest.cpp ARGS ${S})
  vinco_test(mapnamestest SOURCES tests/mapnamestest.cpp ARGS ${S}/mapnames/10-leonida.tsv)
  include(${S}/tests/cmake/MD.cmake)  # clotheslivetest
  include(${S}/tests/cmake/S-A.cmake)  # madetest
  include(${S}/tests/cmake/S0.cmake)  # supporttest
  include(${S}/tests/cmake/H-B.cmake)  # scripttest, plugintest
  include(${S}/tests/cmake/O-A.cmake)  # pagerendertest
  include(${S}/tests/cmake/T0.cmake)  # native_lists_test
endif()
