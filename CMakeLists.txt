# Curbside / Hudson Run -- Windows build (MSVC). Linux uses the Makefile.
#
# Easiest: run build.bat (finds Visual Studio, configures and builds).
# By hand, from an "x64 Native Tools Command Prompt for VS 2022":
#
#   cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/windows
#
# Outputs, in the repository root:
#   Curbside.exe      the game (no console window)
#   CurbsideCLI.exe   same program with a console, for --test and --smoke
#
#   cmake --build build/windows --target check   run the 155 simulation checks
#   cmake --build build/windows --target smoke   GPU integration check

cmake_minimum_required(VERSION 3.20)
project(Curbside LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "CMake builds Curbside for Windows. On Linux, run make.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Static runtime: the .exe runs on a machine without the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

file(GLOB_RECURSE CURBSIDE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM CURBSIDE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

# Everything except main() is compiled once and linked into both executables.
add_library(curbside_core OBJECT ${CURBSIDE_SOURCES})
target_include_directories(curbside_core PUBLIC src third_party/glad/include)
target_compile_definitions(curbside_core PUBLIC
    NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES UNICODE _UNICODE)
if(MSVC)
    target_compile_options(curbside_core PUBLIC
        /utf-8 /permissive- /Zc:__cplusplus /Zc:preprocessor /EHsc /bigobj /W3
        /wd4244 /wd4267 /wd4305 /wd4146 /wd4018 /wd4551
        # /fp:precise, not /fp:fast: the simulation is frame-exact and the self-tests
        # expect the same IEEE results as the Linux build.
        /fp:precise
        $<$<CONFIG:Release>:/O2 /GL>)
endif()

set(CURBSIDE_LIBS opengl32 gdi32 user32 winmm psapi)
set(CURBSIDE_RC ${CMAKE_CURRENT_SOURCE_DIR}/res/curbside.rc)

add_executable(Curbside WIN32 src/main.cpp ${CURBSIDE_RC} $<TARGET_OBJECTS:curbside_core>)
add_executable(CurbsideCLI src/main.cpp ${CURBSIDE_RC} $<TARGET_OBJECTS:curbside_core>)
foreach(target Curbside CurbsideCLI)
    target_link_libraries(${target} PRIVATE curbside_core ${CURBSIDE_LIBS})
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_CURRENT_SOURCE_DIR}/build/windows-debug
        RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_CURRENT_SOURCE_DIR})
    if(MSVC)
        target_link_options(${target} PRIVATE $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)
    endif()
endforeach()
# A GUI-subsystem program still starts at main(), not WinMain().
if(MSVC)
    target_link_options(Curbside PRIVATE /ENTRY:mainCRTStartup)
endif()

add_custom_target(check COMMAND CurbsideCLI --test DEPENDS CurbsideCLI
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} USES_TERMINAL)
add_custom_target(smoke COMMAND CurbsideCLI --smoke DEPENDS CurbsideCLI
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} USES_TERMINAL)
