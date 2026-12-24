# VincoStudio.dll alone, the optional 3D module, and its tests:
#   cmake -S studio -B studio/build -A x64
#   cmake --build studio/build --config Release
#   ctest --test-dir studio/build -C Release
cmake_minimum_required(VERSION 3.21)
project(VincoStudio LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no Visual C++ package needed on the player's computer
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
# What a PC may lack although it has just built the menu. tools/build-windows.ps1 goes on without the module when it reads
# "missing on this PC: ..."; every other error stops the build.
include(CheckIncludeFileCXX)
unset(VINCO_HAS_WINCODEC CACHE)  # looked for anew each time: it may have been installed since
check_include_file_cxx(wincodec.h VINCO_HAS_WINCODEC)
if(NOT VINCO_HAS_WINCODEC)
  message(FATAL_ERROR "missing on this PC: wincodec.h, a part of the Windows SDK")
endif()
enable_testing()
get_filename_component(S "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
include(${S}/cmake/vinco_test.cmake)
include(targets.cmake)
