cmake_minimum_required(VERSION 3.28)
project(FabNote LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
if(WIN32 AND NOT (MSVC AND MSVC_CXX_ARCHITECTURE_ID STREQUAL "ARM64"))
    message(FATAL_ERROR "Use an MSVC ARM64 developer prompt")
endif()

include(CTest)
option(FABNOTE_BUILD_APP "Build the FabNote desktop application" ON)
if(FABNOTE_BUILD_APP)
    include(cmake/Dependencies.cmake)
    include(cmake/MicroTeX.cmake)
endif()

add_subdirectory(src)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
    add_custom_target(lint
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/lint.py"
            --build-dir "${PROJECT_BINARY_DIR}"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        USES_TERMINAL
        COMMENT "Running clang-tidy on FabNote sources"
    )
    add_custom_target(lint-fix
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/lint.py"
            --build-dir "${PROJECT_BINARY_DIR}" --fix
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        USES_TERMINAL
        COMMENT "Running clang-tidy --fix on FabNote sources"
    )
endif()
