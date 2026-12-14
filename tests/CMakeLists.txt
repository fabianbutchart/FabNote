include("${PROJECT_SOURCE_DIR}/cmake/TestDependencies.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/FabNoteTests.cmake")
add_custom_target(unit_tests)

add_test(NAME include_boundaries
    COMMAND "${CMAKE_COMMAND}" "-Dsource_dir=${PROJECT_SOURCE_DIR}/src"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckIncludes.cmake")
set_tests_properties(include_boundaries PROPERTIES LABELS architecture)

if(NOT FABNOTE_BUILD_APP)
    return()
endif()

add_test(NAME dependencies COMMAND FabNote --check-samples)
set_tests_properties(dependencies PROPERTIES
    LABELS integration
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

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
        LABELS graphics
        TIMEOUT 25 RUN_SERIAL TRUE WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    if(NOT WIN32)
        set_tests_properties(primary secondary fallback PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=wayland")
    endif()
endif()
