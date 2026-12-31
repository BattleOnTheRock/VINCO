# The recorder: a program of its own, built by hand only. It belongs to no package and to no other build script.
#   cmake -S tools/recorder -B <folder> && cmake --build <folder> --config Release -- -m:2
cmake_minimum_required(VERSION 3.24)
project(vinco_recorder CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A00000B)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/permissive-> $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/Brepro>)   # the same source gives the same file
add_link_options(/Brepro)
# Windows ends the program when a jump or a return goes where none belongs (Control Flow Guard, shadow stack).
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/guard:cf>)
add_link_options(/guard:cf /CETCOMPAT)
# Name, version and maker, as Windows shows them. The version stands in the mod's manifest, once.
file(STRINGS mod/recorder/manifest.ini line REGEX "^version = [0-9]+\\.[0-9]+\\.[0-9]+")
if(NOT line MATCHES "([0-9]+)\\.([0-9]+)\\.([0-9]+)")
  message(FATAL_ERROR "no version in mod/recorder/manifest.ini")
endif()
set(REC_VERSION ${CMAKE_MATCH_0})
set(REC_MAJOR ${CMAKE_MATCH_1})
set(REC_MINOR ${CMAKE_MATCH_2})
set(REC_PATCH ${CMAKE_MATCH_3})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS mod/recorder/manifest.ini)
configure_file(recorder.rc.in ${CMAKE_BINARY_DIR}/recorder.rc @ONLY)
add_executable(vinco-recorder recorder.cpp cut.cpp ${CMAKE_BINARY_DIR}/recorder.rc recorder.manifest)
add_executable(recorder-testwindow testwindow.cpp)
add_executable(recorder-tests tests.cpp cut.cpp)   # numbers and files only: no window, no game
target_link_options(vinco-recorder PRIVATE /DEPENDENTLOADFLAG:0x800)   # the DLLs it names come out of System32, not out of its own folder
foreach(program vinco-recorder recorder-testwindow recorder-tests)
  target_link_libraries(${program} PRIVATE d3d11 dxgi d3dcompiler d2d1 dwrite windowscodecs mf mfplat mfreadwrite mfuuid mmdevapi ole32 user32 gdi32 shell32 winmm runtimeobject)
endforeach()
