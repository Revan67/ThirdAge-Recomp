cmake_minimum_required(VERSION 3.20)

project(third_age_recomp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Common definitions
add_compile_definitions(
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if(NOT THIRDAGE_GAMEPLAY_DIR OR NOT THIRDAGE_GP_CHUNK OR NOT THIRDAGE_APU_RESEARCH_SOURCE)
    message(FATAL_ERROR "Run scripts/build.ps1 to stage the patched XboxRecomp runtime and game sources.")
endif()

# scripts/build.ps1 supplies a private, patched copy of the pinned tools.
set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/xboxrecomp" CACHE PATH
    "Path to the xboxrecomp toolkit root directory")

# Add xboxrecomp as a subdirectory -- this builds all 6 runtime libraries
# and provides the 'xboxrecomp' umbrella target to link against.
if(THIRDAGE_GAMEPLAY_DIR)
    enable_language(CXX)
endif()
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

# Include added or removed translation units when regenerating the XBE.
set(THIRDAGE_RECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/recomp" CACHE PATH "Generated Third Age source root")
file(GLOB RECOMP_GEN_SOURCES CONFIGURE_DEPENDS "${THIRDAGE_RECOMP_DIR}/gen/*.c")
if(THIRDAGE_GAMEPLAY_DIR)
    set(shared "${THIRDAGE_GAMEPLAY_DIR}/shared")
    file(STRINGS "${shared}/sources.txt" replacements)
    foreach(unit IN LISTS replacements)
        if(NOT "${THIRDAGE_RECOMP_DIR}/gen/${unit}" IN_LIST RECOMP_GEN_SOURCES)
            message(FATAL_ERROR "Unexpected shared entry source ${unit}")
        endif()
        list(REMOVE_ITEM RECOMP_GEN_SOURCES "${THIRDAGE_RECOMP_DIR}/gen/${unit}")
        list(APPEND RECOMP_GEN_SOURCES "${shared}/${unit}")
        set_source_files_properties("${shared}/${unit}" PROPERTIES
            INCLUDE_DIRECTORIES "${THIRDAGE_RECOMP_DIR}/gen")
    endforeach()
    set(gp "${THIRDAGE_GAMEPLAY_DIR}/gp")
    set(gpu "${THIRDAGE_GAMEPLAY_DIR}/gpu")
    set(renderer "${CMAKE_CURRENT_SOURCE_DIR}/src/d3d12")
    list(REMOVE_ITEM RECOMP_GEN_SOURCES "${THIRDAGE_RECOMP_DIR}/gen/recomp_0011.c")
    list(APPEND RECOMP_GEN_SOURCES "${gp}/recomp_0011.c")
    set_source_files_properties("${gp}/recomp_0011.c" PROPERTIES
        INCLUDE_DIRECTORIES "${THIRDAGE_RECOMP_DIR}/gen")
    get_target_property(kernel_sources xbox_kernel SOURCES)
    foreach(unit nv2a_pb_exec.c nv2a_pb_scan.c kernel_bridge.c kernel_file.c xbox_memory_layout.c)
        if(NOT unit IN_LIST kernel_sources)
            message(FATAL_ERROR "Unexpected pinned kernel source list for ${unit}")
        endif()
        list(REMOVE_ITEM kernel_sources "${unit}")
    endforeach()
    set_property(TARGET xbox_kernel PROPERTY SOURCES "${kernel_sources}")
    set(gameplay_sources "${gpu}/forest.c" "${gpu}/indexed_scan.c" "${renderer}/bridge.cpp")
    # Patch only the private gameplay copies. Preserve the pinned runtime
    # and the guarded vblank delivery added to the staged bridge.
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    # Replace only the shared gameplay unit. Keep both generated inputs intact.
    set(camera_input "${shared}/recomp_0010.c")
    if(NOT camera_input IN_LIST RECOMP_GEN_SOURCES)
        message(FATAL_ERROR "Expected the shared gameplay camera unit")
    endif()
    set(camera_unit "${CMAKE_CURRENT_BINARY_DIR}/camera/recomp_0010.c")
    set(camera_stage "${CMAKE_CURRENT_SOURCE_DIR}/scripts/prepare_battle_camera.py")
    add_custom_command(OUTPUT "${camera_unit}"
        COMMAND "${Python3_EXECUTABLE}" -B "${camera_stage}" "${camera_input}" "${camera_unit}"
        DEPENDS "${camera_stage}" "${camera_input}" VERBATIM)
    list(REMOVE_ITEM RECOMP_GEN_SOURCES "${camera_input}")
    list(APPEND RECOMP_GEN_SOURCES "${camera_unit}")
    set_source_files_properties("${camera_unit}" PROPERTIES
        INCLUDE_DIRECTORIES "${THIRDAGE_RECOMP_DIR}/gen")
    add_executable(test_battle_camera EXCLUDE_FROM_ALL tests/test_battle_camera.c)
    target_include_directories(test_battle_camera PRIVATE src)

    set(memdir "${CMAKE_CURRENT_BINARY_DIR}/contiguous")
    set(layout "${XBOXRECOMP_DIR}/src/kernel/xbox_memory_layout.c")
    set(memstage "${CMAKE_CURRENT_SOURCE_DIR}/scripts/prepare_contiguous.py")
    set(memsources "${memdir}/xbox_memory_layout.c" "${memdir}/kernel_bridge.c")
    add_custom_command(OUTPUT ${memsources}
        COMMAND "${Python3_EXECUTABLE}" -B "${memstage}" "${layout}" "${gp}/kernel_bridge.c" "${memdir}"
        DEPENDS "${memstage}" "${layout}" "${gp}/kernel_bridge.c" VERBATIM)
    add_custom_target(stage_contiguous DEPENDS ${memsources})
    add_dependencies(xbox_kernel stage_contiguous)
    set_source_files_properties(${memsources} TARGET_DIRECTORY xbox_kernel PROPERTIES
        GENERATED TRUE INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_sources(xbox_kernel PRIVATE ${gameplay_sources} ${memsources}
        "${CMAKE_CURRENT_SOURCE_DIR}/src/ta_contiguous.c" "${gp}/kernel_file.c")
    set_source_files_properties(${gameplay_sources} TARGET_DIRECTORY xbox_kernel PROPERTIES
        INCLUDE_DIRECTORIES "${gpu};${renderer};${XBOXRECOMP_DIR}/src/nv2a"
        COMPILE_DEFINITIONS "TA_STEADY=1;TA_CHAIN=3;THIRDAGE_STANDARD_RENDERER=1"
        COMPILE_OPTIONS "/Ob3")
    add_executable(test_contiguous EXCLUDE_FROM_ALL tests/test_contiguous.c src/ta_contiguous.c)
    target_include_directories(test_contiguous PRIVATE src
        "${XBOXRECOMP_DIR}/src" "${XBOXRECOMP_DIR}/src/kernel")
    target_compile_definitions(test_contiguous PRIVATE _CRT_SECURE_NO_WARNINGS)

    # Both the local game and portable player use the full Combined path.
    set(THIRDAGE_RENDER_PROFILE "Combined" CACHE STRING "Third Age gameplay renderer")
    if(NOT THIRDAGE_RENDER_PROFILE STREQUAL "Combined")
        message(FATAL_ERROR "Obsolete gameplay profile. Reconfigure with scripts/build.ps1 -SkipAnalysis.")
    endif()
    set_property(SOURCE "${gpu}/forest.c" TARGET_DIRECTORY xbox_kernel APPEND PROPERTY
        COMPILE_DEFINITIONS TA_DRAW_VERTEX_CACHE=1 TA_COMBAT_STRIPS=1 TA_BATCH_LOCAL=1)
    set_property(SOURCE ${gameplay_sources} TARGET_DIRECTORY xbox_kernel APPEND PROPERTY
        COMPILE_DEFINITIONS TA_COMBAT_EFFECTS=1 TA_CAMERA_BLEND=1 TA_FOREST_EE=1 TA_EE_MATERIALS=1
            TA_CAMERA_Z=1 TA_INTEGER_FOG=1 TA_TRANSFER_CACHE=1 TA_REUSE_SLOT=1 TA_JOIN_MATERIALS=1
            TA_SYNC_CHAINS=1 TA_RESIDENT_CHECK=1)
    target_compile_features(xbox_kernel PRIVATE cxx_std_17)
    target_link_libraries(xbox_kernel PUBLIC d3d12 d3dcompiler)

    # Compile a separate WARP-only bridge against the same generated rasterizer.
    # This target has no guest executable, window, or physical adapter fallback.
    get_source_file_property(depth_test_defines "${gpu}/forest.c"
        TARGET_DIRECTORY xbox_kernel COMPILE_DEFINITIONS)
    add_executable(test_depth_only EXCLUDE_FROM_ALL
        "tests/test_depth_only.c" "${renderer}/bridge.cpp")
    add_executable(test_projective_bounds EXCLUDE_FROM_ALL tests/test_projective_bounds.cpp)
    foreach(check IN ITEMS test_depth_only test_projective_bounds)
        target_compile_features(${check} PRIVATE cxx_std_17)
        target_compile_definitions(${check} PRIVATE ${depth_test_defines}
            TA_TEST_WARP=1 _CRT_SECURE_NO_WARNINGS)
        target_include_directories(${check} PRIVATE "${gpu}" "${renderer}"
            "${XBOXRECOMP_DIR}/src" "${XBOXRECOMP_DIR}/src/kernel" "${XBOXRECOMP_DIR}/src/nv2a")
        target_link_libraries(${check} PRIVATE d3d12 d3dcompiler dxgi)
    endforeach()

    add_executable(test_vblank_delivery EXCLUDE_FROM_ALL tests/test_vblank_delivery.c src/vblank_delivery.c)
    target_include_directories(test_vblank_delivery PRIVATE src)
    add_executable(test_short_strips EXCLUDE_FROM_ALL tests/test_short_strips.c)
    add_executable(test_group_material EXCLUDE_FROM_ALL tests/test_group_material.c)
    foreach(check IN ITEMS test_short_strips test_group_material)
        target_include_directories(${check} PRIVATE "${renderer}" "${XBOXRECOMP_DIR}/src/kernel")
        # These two checks use assert even in the Release configuration.
        target_compile_options(${check} PRIVATE /UNDEBUG)
    endforeach()
    enable_testing()
    foreach(check IN ITEMS test_battle_camera test_contiguous test_depth_only test_projective_bounds
                           test_short_strips test_group_material test_vblank_delivery)
        add_test(NAME ${check} COMMAND ${check})
    endforeach()
    add_test(NAME test_projective_packed COMMAND test_projective_bounds)
    set_tests_properties(test_projective_packed PROPERTIES ENVIRONMENT "TA_PAIR=1")
endif()
if(THIRDAGE_GP_CHUNK)
    if(NOT THIRDAGE_APU_RESEARCH_SOURCE)
        message(FATAL_ERROR "GP publication requires the matching APU service")
    endif()
    list(REMOVE_ITEM RECOMP_GEN_SOURCES "${THIRDAGE_RECOMP_DIR}/gen/recomp_0013.c")
    list(APPEND RECOMP_GEN_SOURCES "${THIRDAGE_GP_CHUNK}")
    set_source_files_properties("${THIRDAGE_GP_CHUNK}" PROPERTIES
        INCLUDE_DIRECTORIES "${THIRDAGE_RECOMP_DIR}/gen")
    set_source_files_properties(src/main.c PROPERTIES COMPILE_DEFINITIONS THIRDAGE_CLEAN_GP=1)
endif()


# Core game sources
set(GAME_SOURCES
    src/main.c
    src/recomp_manual.c
)

add_executable(${PROJECT_NAME} WIN32
    ${GAME_SOURCES}
    ${RECOMP_GEN_SOURCES}
)

if(THIRDAGE_GAMEPLAY_DIR OR THIRDAGE_GP_CHUNK)
    target_sources(${PROJECT_NAME} PRIVATE src/vblank_delivery.c)
endif()

# Link against the xboxrecomp umbrella target (all 6 runtime libraries)
target_link_libraries(${PROJECT_NAME} PRIVATE xboxrecomp)

# Include paths for generated recomp headers
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    "${THIRDAGE_RECOMP_DIR}"
    ${XBOXRECOMP_DIR}/include
)

# Windows SDK libraries needed at link time
target_link_libraries(${PROJECT_NAME} PRIVATE
    d3d11
    dxgi
    dxguid
    xinput
    winmm
    # Lets the fault handler resolve the host RIP back to the generated
    # function's symbol, i.e. to the guest function that faulted.
    dbghelp
)

# MSVC-specific: large address aware, increase section limit for big generated files
if(MSVC)
    target_link_options(${PROJECT_NAME} PRIVATE
        /LARGEADDRESSAWARE
    )
    # The generated code files can be very large. Increase object file section limit.
    target_compile_options(${PROJECT_NAME} PRIVATE /bigobj)
endif()
