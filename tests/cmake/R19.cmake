# Texts of the program and of the mods, and what authors of mods read. The tests of these files belong to other lists; built alone, this
# part runs all that look at a text. In the whole program they come by themselves.
if(NOT TARGET VINCO)
  foreach(part L-B L-C L-D L-E L-H K6 K12 LM R7 DL)  # K12 brings L-G, which leaves out what the chapters have named already
    include(${CMAKE_CURRENT_LIST_DIR}/${part}.cmake)
  endforeach()
  vinco_test(langtest SOURCES tests/langtest.cpp ARGS ${S})
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    foreach(name lang_test mod_lint_test talk_lines_test other_names_test old_names_test map_names_test ui_contract_test)
      if(NOT TEST ${name})
        add_test(NAME ${name} COMMAND Python3::Interpreter -I -B ${S}/tests/${name}.py)
      endif()
    endforeach()
  endif()
endif()
