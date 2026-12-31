# What the built files ask of Windows (tests/imports_test.py): each watched function has its reason there. VincoStudio.dll is a project of
# its own and is looked at in the finished package, by tools/release_gate.py.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND AND NOT TEST imports_test)
  set(files)
  foreach(product VINCO VINCOHook VINCOForeign)
    if(TARGET ${product})
      list(APPEND files $<TARGET_FILE:${product}>)
    endif()
  endforeach()
  add_test(NAME imports_test COMMAND Python3::Interpreter -I -B ${S}/tests/imports_test.py ${files})
endif()
