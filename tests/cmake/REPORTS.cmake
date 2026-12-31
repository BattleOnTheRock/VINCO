# Test reports: the rules alone, what a fault report may say, then the sending on folders of the test's own and against servers on this PC (127.0.0.1), one of them the
# real server program. That one needs Node; without it that part is left out and says so.
vinco_test(reportstest SOURCES tests/reportstest.cpp)
vinco_test(faultstest SOURCES tests/faultstest.cpp)
vinco_test(reportsruntest SOURCES tests/reportsruntest.cpp ARGS ${S} @WORK@ LIBS ws2_32)
find_program(VINCO_NODE node)
if(VINCO_NODE)
  add_test(NAME reports_server_test COMMAND ${VINCO_NODE} ${S}/server/test-reports/test.mjs)
endif()
# The tools of the server and the list of everything in the source that reaches out of the PC: in the whole program every tests/*_test.py
# runs anyway, a part built alone names them here. Neither opens a connection.
if(NOT TARGET VINCO)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    foreach(name report_tools_test net_outside_test)
      if(NOT TEST ${name})
        add_test(NAME ${name} COMMAND Python3::Interpreter -I -B ${S}/tests/${name}.py)
      endif()
    endforeach()
  endif()
endif()
