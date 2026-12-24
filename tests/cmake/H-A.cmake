# The core of the hook, compiled as the hook is (/EHa).
# The game's own file is read when VINCO_GAME_EXE names it. Beside the specification every single address is compared, elsewhere their checksum.
set(HA_ADDRESSES)
if(DEFINED U AND EXISTS "${U}/spec/hook-core/reference/natives-rva.tsv")
  set(HA_ADDRESSES --addresses "${U}/spec/hook-core/reference/natives-rva.tsv")
endif()
vinco_test(nativetest SOURCES tests/nativetest.cpp hook/natives.cpp hook/image.cpp ARGS ${HA_ADDRESSES} EHA)
vinco_test(crashtest SOURCES tests/crashtest.cpp hook/crash.cpp hook/log.cpp hook/image.cpp EHA)
vinco_test(detourtest SOURCES tests/detourtest.cpp hook/detour.cpp hook/natives.cpp hook/image.cpp LIBS vinco_minhook EHA)
