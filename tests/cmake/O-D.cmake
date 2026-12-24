# The overlay's thread and window, and the detours of the input side: the parts of the hook that touch Windows.
# windowtest makes a desktop of its own for its windows, so it may run at any time and nobody sees it.
vinco_test(windowtest SOURCES tests/windowtest.cpp hook/overlay.cpp hook/notices.cpp hook/pointer.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp
  LIBS dwrite d2d1 EHA)

# The two DLLs the test loads as those of the game's layer: an SDL3.dll and an xinput1_4.dll, each in a folder of its own.
vinco_test(inputhooksdl SHARED SOURCES tests/inputhooktest.cpp)
vinco_test(inputhookpad SHARED SOURCES tests/inputhooktest.cpp)
if(TARGET inputhooksdl AND TARGET inputhookpad)
  target_compile_definitions(inputhooksdl PRIVATE INPUTHOOKTEST_SDL)
  target_compile_definitions(inputhookpad PRIVATE INPUTHOOKTEST_PAD)
  set_target_properties(inputhooksdl PROPERTIES OUTPUT_NAME SDL3 RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/inputhook/sdl")
  set_target_properties(inputhookpad PROPERTIES OUTPUT_NAME xinput1_4 RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/inputhook/pad")
  vinco_test(inputhooktest SOURCES tests/inputhooktest.cpp hook/input.cpp hook/blocks.cpp hook/pads.cpp hook/detour.cpp hook/image.cpp
    LIBS vinco_minhook EHA ARGS $<TARGET_FILE:inputhooksdl> $<TARGET_FILE:inputhookpad> @WORK@)
  if(TARGET inputhooktest)
    add_dependencies(inputhooktest inputhooksdl inputhookpad)
  endif()
endif()
