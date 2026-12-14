if(WIN32 AND (NOT QT_HOST_PATH OR NOT CMAKE_PREFIX_PATH))
    message(FATAL_ERROR "Set the Qt SDK environment variables described in BUILDING.md")
endif()

find_package(Qt6 6.12.1 EXACT REQUIRED COMPONENTS Widgets GuiPrivate PrintSupport ShaderTools)

include(FetchContent)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

set(tinyxml2_BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_Declare(tinyxml2
    URL https://codeload.github.com/leethomason/tinyxml2/tar.gz/refs/tags/11.0.0
    URL_HASH SHA256=5556deb5081fb246ee92afae73efd943c889cef0cafea92b0b82422d6a18f289
    EXCLUDE_FROM_ALL
)

set(CMARK_TESTS OFF CACHE BOOL "" FORCE)
set(CMARK_SHARED OFF CACHE BOOL "" FORCE)
set(CMARK_STATIC ON CACHE BOOL "" FORCE)
FetchContent_Declare(cmark-gfm
    URL https://codeload.github.com/github/cmark-gfm/tar.gz/refs/tags/0.29.0.gfm.13
    URL_HASH SHA256=5abc61798ebd9de5660bc076443c07abad2b8d15dbc11094a3a79644b8ad243a
    EXCLUDE_FROM_ALL
)

FetchContent_MakeAvailable(tinyxml2 cmark-gfm)

target_include_directories(libcmark-gfm_static PUBLIC
    "$<BUILD_INTERFACE:${cmark-gfm_SOURCE_DIR}/src>"
    "$<BUILD_INTERFACE:${cmark-gfm_BINARY_DIR}/src>"
)
target_include_directories(libcmark-gfm-extensions_static PUBLIC
    "$<BUILD_INTERFACE:${cmark-gfm_SOURCE_DIR}/extensions>"
    "$<BUILD_INTERFACE:${cmark-gfm_BINARY_DIR}/extensions>"
)

set(cmark_suffix "_static")
