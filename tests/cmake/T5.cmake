# The pages about the mods, the features and the release, against what they describe. In the whole program every tests/*_test.py runs
# anyway, and tools/release_gate.py asks the two tools below; so this list is for the part built alone.
if(NOT TARGET VINCO)
  include(${CMAKE_CURRENT_LIST_DIR}/L-A.cmake)  # modtest: its last line has the numbers of docs/MODS.md and docs/releases/1.0.0.md
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    foreach(name page_links_test page_menu_test release_page_test licence_pages_test mods_page_test old_names_test release_topics_test release_coverage_test source_sanity)
      if(NOT TEST ${name})
        add_test(NAME ${name} COMMAND Python3::Interpreter -I -B ${S}/tests/${name}.py)
      endif()
    endforeach()
    add_test(NAME release-page-numbers COMMAND Python3::Interpreter -I -B ${S}/tests/release_page_test.py --numbers)  # else only release_gate.py asks for them
    add_test(NAME wiki-is-current COMMAND Python3::Interpreter -I -B ${S}/tools/build_wiki.py --check)
    add_test(NAME licences-of-all-files COMMAND Python3::Interpreter -I -B ${S}/tools/check_licences.py)
  endif()
endif()
