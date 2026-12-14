# CMake permits cycles between static libraries. Restrict direct dependencies
# and prevent private implementation requirements from becoming public.
function(fabnote_check_links target public)
    get_property(direct TARGET ${target} PROPERTY LINK_LIBRARIES)
    get_target_property(exported ${target} INTERFACE_LINK_LIBRARIES)
    foreach(lib IN LISTS direct)
        if(NOT lib IN_LIST public AND NOT lib IN_LIST ARGN)
            message(FATAL_ERROR "${target} cannot depend on ${lib}")
        endif()
    endforeach()
    if(exported)
        foreach(lib IN LISTS exported)
            if(NOT lib IN_LIST public AND NOT lib MATCHES "^[$]<LINK_ONLY:.*>$")
                message(FATAL_ERROR "${target} cannot expose ${lib}")
            endif()
        endforeach()
    endif()
endfunction()

# Declare Qt-free modules and check their dependencies above this guard.
get_property(core_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
set(FABNOTE_CORE_TARGETS "${core_targets}" PARENT_SCOPE)
if(NOT FABNOTE_BUILD_APP)
    return()
endif()

add_library(fabnote_renderer STATIC
    renderer/backend.cpp
    renderer/backend.hpp
    renderer/viewport.cpp
    renderer/viewport.hpp
)
set_target_properties(fabnote_renderer PROPERTIES AUTOMOC ON)
target_include_directories(fabnote_renderer PUBLIC renderer)
qt_add_shaders(fabnote_renderer "fabnote_probe_shaders"
    PREFIX "/fabnote/shaders"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders"
    FILES renderer/shaders/probe.vert renderer/shaders/probe.frag
)
# Static Qt resources forward their initialization objects to the executable.
get_target_property(shader_links fabnote_renderer INTERFACE_LINK_LIBRARIES)
target_link_libraries(fabnote_renderer PUBLIC Qt6::Widgets PRIVATE Qt6::GuiPrivate)

# M0 probes only. Keep third-party headers and definitions out of the app.
add_library(fabnote_samples STATIC
    samples/samples.hpp
    samples/gfm_sample.cpp
    samples/equation_sample.cpp
)
target_include_directories(fabnote_samples PUBLIC samples)
target_link_libraries(fabnote_samples
    PUBLIC Qt6::Gui
    PRIVATE LaTeX libcmark-gfm-extensions${cmark_suffix} libcmark-gfm${cmark_suffix}
)

add_executable(FabNote
    app/main.cpp
    app/probe.cpp
    app/probe.hpp
    ui/probe_window.cpp
    ui/probe_window.hpp
)
set_target_properties(FabNote PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
target_include_directories(FabNote PRIVATE ui)
target_link_libraries(FabNote PRIVATE Qt6::Widgets fabnote_renderer fabnote_samples)
fabnote_stage_microtex(FabNote)

fabnote_check_links(fabnote_renderer "Qt6::Widgets;${shader_links}" Qt6::GuiPrivate)
fabnote_check_links(fabnote_samples Qt6::Gui
    LaTeX libcmark-gfm-extensions${cmark_suffix} libcmark-gfm${cmark_suffix})
fabnote_check_links(FabNote "" Qt6::Widgets fabnote_renderer fabnote_samples)
