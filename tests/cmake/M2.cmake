# The menu's keys, its lists and the steps of the garage: pure logic.
vinco_test(menukeytest SOURCES tests/menukeytest.cpp)
vinco_test(listtest SOURCES tests/listtest.cpp)
vinco_test(garagetest SOURCES tests/garagetest.cpp)
# The files the menu keeps: one that another program holds is never taken for an empty one.
vinco_test(settingsfiletest SOURCES tests/settingsfiletest.cpp ARGS ${S})
vinco_test(keptfiletest SOURCES tests/keptfiletest.cpp ARGS ${S}/menu)
# The same at the start of the real menu, only in the whole program.
if(TARGET VINCO)
  vinco_test(settingsstarttest SOURCES tests/settingsstarttest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> ${S} @WORK@)
  add_dependencies(settingsstarttest pagerender VINCO)
  vinco_test(settingslabstest SOURCES tests/settingslabstest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> @WORK@)
  add_dependencies(settingslabstest pagerender VINCO)
  vinco_test(settingsforgettest SOURCES tests/settingsforgettest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> @WORK@)
  add_dependencies(settingsforgettest pagerender VINCO)
  vinco_test(settingsendtest SOURCES tests/settingsendtest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> @WORK@)
  add_dependencies(settingsendtest pagerender VINCO)
endif()
