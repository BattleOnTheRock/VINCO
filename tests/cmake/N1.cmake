# Installer, release zip and build scripts, tried on made-up folders below the temp folder.
# Four tests, so that they run beside each other.
foreach(part update by-hand cut-off release)
  add_test(NAME installtest-${part} COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File ${CMAKE_CURRENT_LIST_DIR}/../installtest.ps1
                                            -Root ${CMAKE_CURRENT_LIST_DIR}/../.. -Only ${part})
  set_tests_properties(installtest-${part} PROPERTIES TIMEOUT 1800)  # hundreds of small programs; a few minutes on a busy PC
endforeach()
# No name of the time before 1.0.0 comes back into a published file; and the tests pass in the public repository, too.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
  add_test(NAME old_names_test COMMAND ${Python3_EXECUTABLE} -I -B ${CMAKE_CURRENT_LIST_DIR}/../old_names_test.py)
  add_test(NAME public_copy_test COMMAND ${Python3_EXECUTABLE} -I -B ${CMAKE_CURRENT_LIST_DIR}/../public_copy_test.py)
  set_tests_properties(public_copy_test PROPERTIES TIMEOUT 1200)  # a copy of the source and fifteen other tests in it
else()
  message(STATUS "left out: old_names_test, public_copy_test (no Python 3)")
endif()
