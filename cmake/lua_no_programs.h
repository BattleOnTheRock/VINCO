/* For Lua's loslib.c alone (cmake/vinco_lua.cmake), read before its first line. Lua starts programs in one place, os.execute; by itself that is
   system() of the C library, which brings cmd.exe and CreateProcess into VINCO.asi. No mod can reach it: the sandbox hands out only what tells
   the time (menu/lua/sandbox.cpp). So it is left out, with the answer Lua itself has for systems without a shell. Lua's files stay as they are. */
#define l_system(cmd) ((cmd) == NULL ? 0 : -1)
