# A plugin may be plain C: the second source is the same file once more, read by the C compiler.
file(WRITE ${CMAKE_BINARY_DIR}/bordertest_c.c "#include \"${S}/tests/bordertest.cpp\"\n")
set_source_files_properties(${CMAKE_BINARY_DIR}/bordertest_c.c PROPERTIES COMPILE_OPTIONS "/W4;/WX")
vinco_test(bordertest SOURCES tests/bordertest.cpp ${CMAKE_BINARY_DIR}/bordertest_c.c ARGS ${S}/sdk/vinco/hook.h)
