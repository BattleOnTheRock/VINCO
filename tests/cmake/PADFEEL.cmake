# The light bar and the triggers of a DualSense: what goes to the pad and when (hook/pad_feel.h), and for what (menu/pad_feel_core.h). No pad.
vinco_test(padfeeltest SOURCES tests/padfeeltest.cpp)

# The hook's side with its thread and its detours, on an SDL3.dll of the test in a folder of its own.
vinco_test(padfeelsdl SHARED SOURCES tests/padfeelhooktest.cpp)
if(TARGET padfeelsdl)
  target_compile_definitions(padfeelsdl PRIVATE PADFEELTEST_SDL)
  set_target_properties(padfeelsdl PROPERTIES OUTPUT_NAME SDL3 RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/padfeel/sdl")
  vinco_test(padfeelhooktest SOURCES tests/padfeelhooktest.cpp hook/pad_feel.cpp hook/detour.cpp hook/image.cpp LIBS vinco_minhook EHA ARGS $<TARGET_FILE:padfeelsdl> @WORK@)
  if(TARGET padfeelhooktest)
    add_dependencies(padfeelhooktest padfeelsdl)
  endif()
endif()
