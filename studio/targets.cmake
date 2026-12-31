# The 3D module and its tests. studio/CMakeLists.txt builds them alone, tests/cmake/S-A.cmake inside the whole program. ${S} is the source folder.
set(studio_core studio/src/assemble.cpp studio/src/draw.cpp studio/src/game_files.cpp studio/src/looks.cpp studio/src/memory.cpp studio/src/model.cpp studio/src/model_index.cpp
  studio/src/together.cpp studio/third_party/miniz/miniz_tinfl.c)
set(studio_folders ${S}/studio/src ${S}/studio/third_party/miniz)

# small instead of fast where the time does not count: the DLL has to stay below 400 KB. draw.cpp, model.cpp and the unpacking are the ones that count
foreach(file vinco_studio assemble game_files looks memory model_index together)
  set_source_files_properties(${S}/studio/src/${file}.cpp PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Release>:/O1>")
endforeach()

# /EHa: a fault inside the module must never end the game
vinco_test(VincoStudio SHARED EHA SOURCES studio/src/vinco_studio.cpp studio/src/built_index.cpp ${studio_core} INCLUDES ${studio_folders})
if(TARGET VincoStudio)
  target_compile_definitions(VincoStudio PRIVATE _USE_STD_VECTOR_ALGORITHMS=0)  # the library's SSE and AVX tables are 18 KB for nothing here
  set_target_properties(VincoStudio PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  vinco_product(VincoStudio VincoStudio.dll "VINC\\x00D8, the 3D models of the studios")
endif()

# without the game: made files, damaged files, the rules of assembling, light and picture; then the exports on made files
vinco_test(madetest SOURCES studio/tests/madetest.cpp ${studio_core} INCLUDES ${studio_folders})
vinco_test(workertest EHA SOURCES studio/tests/workertest.cpp studio/src/vinco_studio.cpp ${studio_core} INCLUDES ${studio_folders})
# with the game's files (VINCO_GAME_EXE or --game-dir), else they say that they were skipped
vinco_test(studiotest SOURCES studio/tests/studiotest.cpp ARGS $<TARGET_FILE:VincoStudio> INCLUDES ${studio_folders})
vinco_test(modeltest SOURCES studio/tests/modeltest.cpp studio/src/built_index.cpp ${studio_core} ARGS --expected ${S}/studio/tests/expected
  INCLUDES ${studio_folders} LIBS windowscodecs ole32)
# the menu's tables of parts and what the module makes of them; without the game's files only the tables
vinco_test(partstest SOURCES studio/tests/partstest.cpp menu/features/studio_parts.cpp studio/src/built_index.cpp ${studio_core} INCLUDES ${studio_folders} LIBS windowscodecs ole32)
if(TARGET studiotest AND TARGET VincoStudio)
  add_dependencies(studiotest VincoStudio)
endif()
foreach(name studiotest modeltest partstest)  # they measure times
  if(TEST ${name})
    set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE)
  endif()
endforeach()
