include(FetchContent)
find_package(Git REQUIRED)
set(QT ON CACHE BOOL "Build MicroTeX with Qt")
set(GRAPHICS_DEBUG OFF CACHE BOOL "Disable MicroTeX debug outlines")
FetchContent_Declare(microtex
    URL https://codeload.github.com/NanoMichael/MicroTeX/tar.gz/0e3707f6dafebb121d98b53c64364d16fefe481d
    URL_HASH SHA256=47476269d29c41df322bce6bdd2daa7017cc50b9eda841b2bec1767dba28daa6
    # Prevent git apply from treating the extracted tree as a FabNote subdirectory.
    PATCH_COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${FETCHCONTENT_BASE_DIR}"
        "${GIT_EXECUTABLE}" apply "${CMAKE_CURRENT_LIST_DIR}/patches/microtex.patch"
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(microtex)

function(fabnote_stage_microtex target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${microtex_SOURCE_DIR}/res" "$<TARGET_FILE_DIR:${target}>/res"
        VERBATIM)
endfunction()
