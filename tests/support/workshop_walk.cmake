# cmake -DRENDERER=clockrun.exe -DMENU=VINCO.asi -DNAMES=VINCO_ModelNames.tsv -DWORK=folder -P workshop_walk.cmake
# The page renderer walks through the vehicle workshop with the stand-in car (VH_RENDER_VEHICLE in tests/pagerender_hook.cpp). The menu
# starts in an empty folder of its own, so no settings of another run count. Says what was not as expected; the pictures stay in WORK/out.
file(REMOVE_RECURSE "${WORK}")
file(COPY "${MENU}" "${NAMES}" DESTINATION "${WORK}/menu")
set(ENV{VH_RENDER_VEHICLE} 0x1E4C5B339626C217)
execute_process(COMMAND "${RENDERER}" "${WORK}/menu" "${WORK}/out" RESULT_VARIABLE result)
set(steps "")
if(EXISTS "${WORK}/out/render.log")
  file(STRINGS "${WORK}/out/render.log" steps REGEX "^vehicle studio|script exception|did not read the lists")
endif()
foreach(line IN LISTS steps)
  message("${line}")
endforeach()
if(NOT result EQUAL 0 OR NOT "${steps}" MATCHES "vehicle studio test: PASS")
  message(FATAL_ERROR "the walk through the vehicle workshop: exit ${result}")
endif()
