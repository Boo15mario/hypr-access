# Verification tools for the announcer plugin. These are not part of
# the plugin: the harness replicates the checks Hyprland 0.57.2's
# plugin loader performs before calling pluginInit (see harness.cpp),
# and the probe recomposes the loader's client hash from the build
# headers (see probe.cpp). Both are built and run by the normal build
# when testing is enabled (the default); neither is installed.

find_program(NM_EXECUTABLE nm DOC "nm from binutils, for stub generation")
if(NOT NM_EXECUTABLE)
    message(WARNING "hypr-access: nm not found, loader harness test disabled")
    return()
endif()

add_executable(hypr-access-probe probe.cpp)
target_link_libraries(hypr-access-probe PRIVATE PkgConfig::HYPRLAND)

add_executable(hypr-access-harness harness.cpp)
target_link_libraries(hypr-access-harness PRIVATE ${CMAKE_DL_LIBS})

# The harness dlopens the plugin outside a live compositor, so the
# compositor-provided symbols the plugin leaves undefined (HyprlandAPI
# functions, the config value classes, Event::bus, ...) must come from
# somewhere. A generated stub of trivially returning functions covers
# them: load-time initializers may call a few (the headers' inline
# Log::logger runs its constructor at dlopen), but nothing on the
# harness path depends on what they do -- only pluginAPIVersion's
# result is checked. GenerateStub.cmake computes the set from the
# built plugin:
# its undefined dynamic symbols minus everything its own dependency
# tree (and the harness's) already provides.
set(HYPR_ACCESS_STUB_SO ${CMAKE_CURRENT_BINARY_DIR}/hypr-access-stub.so)
add_custom_command(
    OUTPUT ${HYPR_ACCESS_STUB_SO}
    COMMAND ${CMAKE_COMMAND}
        -DPLUGIN=$<TARGET_FILE:hypr-access-announcer>
        -DHARNESS=$<TARGET_FILE:hypr-access-harness>
        -DCC=${CMAKE_CXX_COMPILER}
        -DNM=${NM_EXECUTABLE}
        -DSTUB_ASM=${CMAKE_CURRENT_BINARY_DIR}/hypr-access-stub.s
        -DSTUB_SO=${HYPR_ACCESS_STUB_SO}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/GenerateStub.cmake
    DEPENDS hypr-access-announcer hypr-access-harness
    COMMENT "Generating compositor-symbol stub for the loader harness"
    VERBATIM)
add_custom_target(hypr-access-stub ALL DEPENDS ${HYPR_ACCESS_STUB_SO})

add_test(NAME probe COMMAND hypr-access-probe)
set_tests_properties(probe PROPERTIES
    PASS_REGULAR_EXPRESSION "_aq_")

add_test(NAME harness
    COMMAND hypr-access-harness $<TARGET_FILE:hypr-access-announcer>)
set_tests_properties(harness PROPERTIES
    ENVIRONMENT "LD_PRELOAD=${HYPR_ACCESS_STUB_SO}")
