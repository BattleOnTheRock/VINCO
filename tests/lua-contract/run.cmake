# The two contract tests that need something prepared each time. MODTEST: the program, WORK: a folder of their own, emptied first.
#   cmake -DWHAT=bundle -DMODTEST=... -DWORK=... -DBUNDLE=<better-life> -P run.cmake     its limits with all parts on
#   cmake -DWHAT=held -DMODTEST=... -DWORK=... -DPYTHON=... -P run.cmake                 files another program holds
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK})
if(WHAT STREQUAL "bundle")
  file(COPY ${BUNDLE}/ DESTINATION ${WORK}/mods/better-life)
  file(REMOVE ${WORK}/mods/better-life/test.lua)  # with the same time on both files CMake would keep the old one
  file(COPY ${CMAKE_CURRENT_LIST_DIR}/bundle-limits/test.lua DESTINATION ${WORK}/mods/better-life)
  execute_process(COMMAND ${MODTEST} ${WORK}/mods ${WORK}/work better-life -v RESULT_VARIABLE code OUTPUT_VARIABLE said ERROR_VARIABLE said)
  string(REGEX MATCHALL "[^\n]*(pass|FAIL|modtest)[^\n]*" said "${said}")
  list(JOIN said "\n" said)
  message("${said}")
else()
  execute_process(COMMAND ${PYTHON} -I ${CMAKE_CURRENT_LIST_DIR}/locked_files.py ${MODTEST} ${WORK}/run RESULT_VARIABLE code)
endif()
if(NOT code EQUAL 0)
  message(FATAL_ERROR "${WHAT}: exit code ${code}")
endif()
