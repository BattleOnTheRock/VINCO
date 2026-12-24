# The menu's base parts: money, angles, texts, quit (small), the game's image and its words (image, texts), camera, ray, lens (viewing).
vinco_test(smalltest SOURCES tests/smalltest.cpp menu/features/small.cpp ARGS ${S}/menu LIBS user32)
vinco_test(imagetest SOURCES tests/imagetest.cpp menu/game/image.cpp menu/game/texts.cpp EHA)
if(CMAKE_ASM_MASM_COMPILER)
  vinco_test(viewingtest SOURCES tests/viewingtest.cpp menu/features/viewing.cpp menu/features/small.cpp menu/game/image.cpp menu/fov_stub.asm LIBS user32)
else()
  message(STATUS "left out: viewingtest (no assembler)")
endif()
