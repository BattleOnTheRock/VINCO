# Compiled as the hook is (/EHa): fault guards and C++ meet in both parts.
vinco_test(tasktest SOURCES tests/tasktest.cpp hook/tasks.cpp EHA)
# Reads the addresses out of the game's own file, too, when VINCO_GAME_EXE names it.
vinco_test(parttest SOURCES tests/parttest.cpp hook/parts.cpp EHA)
