# The hook's ticks, scripts, keys, clock, plugins, table and start. Compiled as the hook is: /EHa and, because of the fibers, /GT.
function(hb_test name)
  vinco_test(${name} ${ARGN} EHA)
  if(TARGET ${name})
    target_compile_options(${name} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/GT>)
  endif()
endfunction()

hb_test(gatetest SOURCES tests/gatetest.cpp hook/ticks.cpp hook/held.cpp)
hb_test(scripttest SOURCES tests/scripttest.cpp hook/ticks.cpp hook/held.cpp hook/scripts.cpp hook/clock.cpp)
hb_test(keytest SOURCES tests/keytest.cpp hook/keys.cpp)
# testplugin: also in T1.cmake, which tries it alone
vinco_test(testplugin SHARED SOURCES tests/testplugin.cpp)
hb_test(plugintest SOURCES tests/plugintest.cpp hook/plugins.cpp hook/table.cpp hook/guard_start.cpp hook/crash.cpp hook/detour.cpp
  ARGS $<TARGET_FILE:testplugin> LIBS vinco_minhook)
if(TARGET plugintest)
  add_dependencies(plugintest testplugin)
endif()
vinco_test(takeovertest SOURCES tests/takeovertest.cpp hook/takeover.cpp)

# The start: startguardtest.cpp is the test and, by a definition, each DLL it works with. Old names on purpose.
function(hb_startguard target role)
  if(TARGET ${target})
    target_compile_definitions(${target} PRIVATE ${role})
    set_target_properties(${target} PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS OFF)
  endif()
endfunction()
vinco_test(startguard_oldhook SHARED SOURCES tests/startguardtest.cpp)
hb_startguard(startguard_oldhook OLD_HOOK)
if(TARGET startguard_oldhook)
  set_target_properties(startguard_oldhook PROPERTIES OUTPUT_NAME ViceHook  # the old menu asks for this name
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/startguard ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/startguard)
endif()
vinco_test(startguard_oldmenu SHARED SOURCES tests/startguardtest.cpp LIBS startguard_oldhook)
hb_startguard(startguard_oldmenu OLD_MENU)
vinco_test(startguard_otherhook SHARED SOURCES tests/startguardtest.cpp)
hb_startguard(startguard_otherhook OTHER_HOOK)
vinco_test(startguard_game SHARED SOURCES tests/startguardtest.cpp)
hb_startguard(startguard_game GAME)
# The core of the hook as a DLL, with stand-ins for the parts that the player sees and that touch the game.
hb_test(startguard_hook SHARED SOURCES tests/startguardtest.cpp hook/entry.cpp hook/ticks.cpp hook/held.cpp hook/scripts.cpp hook/clock.cpp hook/keys.cpp hook/plugins.cpp
  hook/table.cpp hook/pad_feel.cpp hook/guard_start.cpp hook/takeover.cpp hook/image.cpp hook/natives.cpp hook/log.cpp hook/crash.cpp hook/detour.cpp LIBS vinco_minhook)
hb_startguard(startguard_hook HOOK_PARTS)
hb_test(startguardtest SOURCES tests/startguardtest.cpp hook/guard_start.cpp
  ARGS $<TARGET_FILE:startguard_hook> $<TARGET_FILE:startguard_oldhook> $<TARGET_FILE:startguard_oldmenu> $<TARGET_FILE:startguard_otherhook> $<TARGET_FILE:startguard_game>
  $<TARGET_FILE:testplugin>)
if(TARGET startguardtest)
  add_dependencies(startguardtest startguard_hook startguard_oldhook startguard_oldmenu startguard_otherhook startguard_game testplugin)
endif()
