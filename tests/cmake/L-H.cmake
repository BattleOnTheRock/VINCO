# What authors of mods get: the examples, the tools for them, the page with all functions.
include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # modtest
set(author_work ${CMAKE_BINARY_DIR}/work/authors)
foreach(example hello parking small-mission)  # each with its own test, as docs/mod-tests.md tells authors to run it
  add_test(NAME example-${example} COMMAND modtest ${S}/examples ${author_work}/${example} ${example} -v)
endforeach()
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
  add_test(NAME lua_api COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tools/lua_api.py --check)
  add_test(NAME lua_api-self-test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tools/lua_api.py --self-test)
  add_test(NAME natives-self-test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tools/natives.py self-test)
  add_test(NAME natives-stubs COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tools/natives.py stubs --check)
  add_test(NAME author_files_test COMMAND ${Python3_EXECUTABLE} -I -B ${S}/tests/author_files_test.py $<TARGET_FILE:modtest> ${author_work})
else()
  message(STATUS "left out: lua_api, natives, author_files_test (no Python 3)")
endif()
add_test(NAME pack-mod COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File ${S}/tools/pack-mod.ps1 -SelfTest ${author_work}/pack -Modtest $<TARGET_FILE:modtest>)
