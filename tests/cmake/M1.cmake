vinco_test(textcoretest SOURCES tests/textcoretest.cpp)
# The official list of old labels, once it is handed out, is compared with menu/row_names.h (standing alone, this package knows where it lies).
set(old_labels)
if(PROJECT_NAME STREQUAL "pkg" AND EXISTS "${U}/spec/menu/renamed_rows.tsv")
  set(old_labels "${U}/spec/menu/renamed_rows.tsv")
endif()
vinco_test(rownamestest SOURCES tests/rownamestest.cpp ARGS "${S}" ${old_labels})
vinco_test(helperstest SOURCES tests/helperstest.cpp)
