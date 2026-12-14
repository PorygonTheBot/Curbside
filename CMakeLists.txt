# Curbside / Hudson Run -- Windows (MSVC) and macOS (Apple clang) builds.
# Linux uses the Makefile.
#
# Windows, easiest: run build.bat (finds Visual Studio, configures and builds).
#   cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/windows
#
# macOS, easiest: run build.sh.
#   cmake -S . -B build/macos -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/macos
#
# Outputs, in the repository root (Windows) or build/macos/Curbside.app (macOS):
#   Curbside.exe / Curbside.app   the game
#   CurbsideCLI[.exe]             same program for --test and --smoke
#
#   cmake --build <dir> --target check    run the simulation checks
#   cmake --build <dir> --target smoke    GPU integration check

cmake_minimum_required(VERSION 3.20)

if(APPLE)
    project(Curbside LANGUAGES CXX OBJCXX)
else()
    project(Curbside LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Static MSVC runtime: the .exe runs on a machine without the VC++
# redistributable. Set before any target is created so single-config
# generators (Ninja) apply it to every object, not just later targets.
if(WIN32 AND MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

file(GLOB_RECURSE CURBSIDE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
if(APPLE)
    file(GLOB CURBSIDE_OBJC_SOURCES CONFIGURE_DEPENDS src/platform/*.mm)
    list(APPEND CURBSIDE_SOURCES ${CURBSIDE_OBJC_SOURCES})
    set_source_files_properties(${CURBSIDE_OBJC_SOURCES} PROPERTIES LANGUAGE OBJCXX)
endif()
list(REMOVE_ITEM CURBSIDE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

# Everything except main() is compiled once and linked into both executables.
add_library(curbside_core OBJECT ${CURBSIDE_SOURCES})
target_include_directories(curbside_core PUBLIC src third_party/glad/include)

if(WIN32)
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
    set(CURBSIDE_LIBS opengl32 gdi32 user32 winmm psapi ws2_32)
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
elseif(APPLE)
    # macOS: a universal .app bundle (arm64 + x86_64) plus a CLI twin.
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version" FORCE)
    endif()

    # /fp:precise equivalent: Apple clang defaults to precise IEEE math.
    target_compile_options(curbside_core PUBLIC
        -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
    target_link_libraries(curbside_core PUBLIC
        "-framework Cocoa" "-framework OpenGL" "-framework AudioToolbox" "-framework Carbon")

    # The CLI twin: terminal launches get no app menu, so window_cocoa.mm
    # promotes the process to a foreground app itself.
    add_executable(CurbsideCLI src/main.cpp $<TARGET_OBJECTS:curbside_core>)
    target_link_libraries(CurbsideCLI PRIVATE curbside_core)
    set_target_properties(CurbsideCLI PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})


    # Bundle version: a downloaded app must report the release it came from, so
    # default to the git tag (CI passes the tag explicitly because it checks out
    # without tags) and fall back to a -dev marker rather than a stale number.
    set(CURBSIDE_VERSION "" CACHE STRING "Bundle marketing version (defaults to the git tag)")
    if (NOT CURBSIDE_VERSION)
        find_package(Git QUIET)
        if (GIT_FOUND)
            execute_process(COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0
                            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                            OUTPUT_VARIABLE CURBSIDE_TAG
                            OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        endif()
        if (CURBSIDE_TAG)
            string(REGEX REPLACE "^v" "" CURBSIDE_VERSION "${CURBSIDE_TAG}")
        else()
            set(CURBSIDE_VERSION "0.0.0-dev")
        endif()
        message(STATUS "Curbside bundle version: ${CURBSIDE_VERSION}")
    endif()

    set_source_files_properties(res/Curbside.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    add_executable(Curbside MACOSX_BUNDLE src/main.cpp res/Curbside.icns $<TARGET_OBJECTS:curbside_core>)
    target_link_libraries(Curbside PRIVATE curbside_core)
    set_target_properties(Curbside PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "Curbside"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.porygonthebot.curbside"
        MACOSX_BUNDLE_BUNDLE_VERSION ${CURBSIDE_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${CURBSIDE_VERSION}
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/res/Info.plist
        MACOSX_BUNDLE_ICON_FILE "Curbside.icns"
        XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "@executable_path/../Frameworks")

    add_custom_target(check COMMAND CurbsideCLI --test DEPENDS CurbsideCLI
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} USES_TERMINAL)
    add_custom_target(smoke COMMAND CurbsideCLI --smoke DEPENDS CurbsideCLI
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} USES_TERMINAL)

    # Zip the bundle for the release page; ad-hoc signed, Gatekeeper users
    # right-click > Open once. Notarization needs a paid developer account.
    add_custom_target(package
        COMMAND ${CMAKE_COMMAND} -E rm -f Curbside-${CURBSIDE_VERSION}-macos-universal.zip
        COMMAND ${CMAKE_COMMAND} -E tar --format=gzip -cf
                ${CMAKE_CURRENT_SOURCE_DIR}/Curbside-${CURBSIDE_VERSION}-macos-universal.zip
                --options compression-level=9 Curbside.app
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        DEPENDS Curbside
        COMMENT "Zipping Curbside.app -> Curbside-${CURBSIDE_VERSION}-macos-universal.zip")
else()
    message(FATAL_ERROR "CMake builds Curbside for Windows and macOS. On Linux, run make.")
endif()
