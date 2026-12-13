cmake_minimum_required(VERSION 3.28)
project(FabNote LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
if(WIN32 AND NOT (MSVC AND MSVC_CXX_ARCHITECTURE_ID STREQUAL "ARM64"))
    message(FATAL_ERROR "Use an MSVC ARM64 developer prompt")
endif()
if(NOT QT_HOST_PATH OR NOT CMAKE_PREFIX_PATH)
    message(FATAL_ERROR "Set the Qt SDK environment variables described in README.md")
endif()

find_package(Qt6 6.12.1 EXACT REQUIRED COMPONENTS Widgets GuiPrivate PrintSupport)
find_package(cmark-gfm CONFIG REQUIRED)
find_package(cmark-gfm-extensions CONFIG REQUIRED)
set(cmark_suffix "")
if(TARGET libcmark-gfm_static)
    set(cmark_suffix "_static")
endif()

include(FetchContent)
find_package(Git REQUIRED)
set(QT ON CACHE BOOL "Build MicroTeX with Qt")
set(GRAPHICS_DEBUG OFF CACHE BOOL "Disable MicroTeX debug outlines")
FetchContent_Declare(microtex
    URL https://codeload.github.com/NanoMichael/MicroTeX/tar.gz/0e3707f6dafebb121d98b53c64364d16fefe481d
    URL_HASH SHA256=47476269d29c41df322bce6bdd2daa7017cc50b9eda841b2bec1767dba28daa6
    # Prevent git apply from treating the extracted tree as a FabNote subdirectory.
    PATCH_COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${FETCHCONTENT_BASE_DIR}"
        "${GIT_EXECUTABLE}" apply "${CMAKE_CURRENT_SOURCE_DIR}/cmake/microtex.patch"
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(microtex)

add_library(renderer STATIC src/renderer.cpp)
target_link_libraries(renderer PUBLIC Qt6::Widgets PRIVATE Qt6::GuiPrivate)
add_executable(FabNote src/main.cpp src/samples.cpp)
target_link_libraries(FabNote PRIVATE renderer LaTeX
    libcmark-gfm-extensions${cmark_suffix} libcmark-gfm${cmark_suffix})
add_custom_command(TARGET FabNote POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${microtex_SOURCE_DIR}/res" "$<TARGET_FILE_DIR:FabNote>/res"
    VERBATIM)

enable_testing()
add_test(NAME dependencies COMMAND FabNote --check-samples)
set_tests_properties(dependencies PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

option(FABNOTE_GPU_TESTS "Run native window tests requiring both graphics APIs" OFF)
if(FABNOTE_GPU_TESTS)
    if(WIN32)
        set(primary d3d11)
        set(secondary d3d12)
    else()
        set(primary vulkan)
        set(secondary opengl)
    endif()
    add_test(NAME primary COMMAND FabNote --smoke --backend ${primary})
    add_test(NAME secondary COMMAND FabNote --smoke --backend ${secondary} --opaque)
    add_test(NAME fallback COMMAND FabNote --smoke --force-failure)
    set_tests_properties(primary secondary fallback PROPERTIES
        TIMEOUT 25 RUN_SERIAL TRUE WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    if(NOT WIN32)
        set_tests_properties(primary secondary fallback PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=wayland")
    endif()
endif()
