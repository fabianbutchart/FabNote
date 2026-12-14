cmake_minimum_required(VERSION 3.28)
project(FabNote LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
if(WIN32 AND NOT (MSVC AND MSVC_CXX_ARCHITECTURE_ID STREQUAL "ARM64"))
    message(FATAL_ERROR "Use an MSVC ARM64 developer prompt")
endif()

include(CTest)
include(cmake/Dependencies.cmake)
include(cmake/MicroTeX.cmake)

add_subdirectory(src)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
