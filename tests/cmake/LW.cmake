vinco_test(licencetest SOURCES tests/licencetest.cpp ARGS ${S})
# While vhlaunchui::wrap is an empty body (another package writes it) the compiler calls it an error; nothing here uses it.
file(STRINGS ${S}/menu/launch_ui.h LW_wrap_missing REGEX "^// CUT m20-02")
if(LW_wrap_missing AND TARGET licencetest)
  target_compile_options(licencetest PRIVATE /wd4716 /wd4100)
endif()
# The same at the start of the real menu. Only in the whole program; the page renderer comes from O-A.cmake.
if(TARGET VINCO)
  vinco_test(licencestarttest SOURCES tests/licencestarttest.cpp ARGS $<TARGET_FILE:pagerender> $<TARGET_FILE:VINCO> ${S} @WORK@)
  add_dependencies(licencestarttest pagerender VINCO)
endif()
