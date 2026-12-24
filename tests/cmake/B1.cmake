# The menu on its border to the hook: where our files are, and what is read out of the game's lists of people and vehicles.
# mapnamestest, launchtest and discoverytest belong here as well; they need pieces of other parts (the drawing of the launch
# screen, the candidate store), so they stand in CMakeLists.txt, where everything is together.
vinco_test(folderstest SOURCES tests/folderstest.cpp ARGS ${S})
vinco_test(nearbybuffertest SOURCES tests/nearbybuffertest.cpp INCLUDES ${S}/menu)
# The real menu in folders of other languages. Only in the whole program; the page renderer comes from O-A.cmake.
if(TARGET VINCO)
  vinco_test(startfoldertest SOURCES tests/startfoldertest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> ${S} @WORK@)
  add_dependencies(startfoldertest pagerender VINCO)
endif()
