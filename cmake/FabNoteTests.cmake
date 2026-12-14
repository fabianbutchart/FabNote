include(Catch)

function(fabnote_add_unit_tests module)
    cmake_parse_arguments(TEST "" "" "SOURCES;LIBRARIES" ${ARGN})
    if(TEST_UNPARSED_ARGUMENTS OR NOT TEST_SOURCES)
        message(FATAL_ERROR "Expected fabnote_add_unit_tests(${module} SOURCES ... LIBRARIES ...)")
    endif()
    foreach(lib IN LISTS TEST_LIBRARIES)
        if(NOT lib IN_LIST FABNOTE_CORE_TARGETS)
            message(FATAL_ERROR "Unit tests for ${module} cannot link ${lib}")
        endif()
    endforeach()

    set(target fabnote_${module}_tests)
    add_executable(${target} ${TEST_SOURCES})
    target_link_libraries(${target} PRIVATE Catch2::Catch2WithMain ${TEST_LIBRARIES})
    add_dependencies(unit_tests ${target})

    catch_discover_tests(${target}
        DISCOVERY_MODE PRE_TEST
        TEST_PREFIX "${module}."
        PROPERTIES TIMEOUT 30
    )
    # Set list-valued labels after discovery so Catch's argument parsing
    # doesn't flatten the second label into another property name.
    set(labels "${CMAKE_CURRENT_BINARY_DIR}/${target}_labels.cmake")
    file(WRITE "${labels}"
        "foreach(name IN LISTS ${target}_TESTS)\n"
        "    set_tests_properties(\"\${name}\" PROPERTIES LABELS \"unit;${module}\")\n"
        "endforeach()\n")
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${labels}")
endfunction()
