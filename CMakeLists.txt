cmake_minimum_required(VERSION 3.20)

project(third_age_recomp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Common definitions
add_compile_definitions(
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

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
    set(renderer "${CMAKE_CURRENT_SOURCE_DIR}/research/d3d12")
    list(REMOVE_ITEM RECOMP_GEN_SOURCES "${THIRDAGE_RECOMP_DIR}/gen/recomp_0011.c")
    list(APPEND RECOMP_GEN_SOURCES "${gp}/recomp_0011.c")
    set_source_files_properties("${gp}/recomp_0011.c" PROPERTIES
        INCLUDE_DIRECTORIES "${THIRDAGE_RECOMP_DIR}/gen")
    get_target_property(kernel_sources xbox_kernel SOURCES)
    foreach(unit nv2a_pb_exec.c nv2a_pb_scan.c kernel_bridge.c kernel_file.c)
        if(NOT unit IN_LIST kernel_sources)
            message(FATAL_ERROR "Unexpected pinned kernel source list for ${unit}")
        endif()
        list(REMOVE_ITEM kernel_sources "${unit}")
    endforeach()
    set_property(TARGET xbox_kernel PROPERTY SOURCES "${kernel_sources}")
    set(gameplay_sources "${gpu}/forest.c" "${gpu}/indexed_scan.c" "${renderer}/bridge.cpp")
    target_sources(xbox_kernel PRIVATE ${gameplay_sources} "${gp}/kernel_bridge.c" "${gp}/kernel_file.c")
    set_source_files_properties(${gameplay_sources} TARGET_DIRECTORY xbox_kernel PROPERTIES
        INCLUDE_DIRECTORIES "${gpu};${renderer};${XBOXRECOMP_DIR}/src/nv2a"
        COMPILE_DEFINITIONS "TA_STEADY=1;TA_CHAIN=3;THIRDAGE_STANDARD_RENDERER=1"
        COMPILE_OPTIONS "/Ob3")
    # One profile controls the combat macros, so cached individual flags
    # cannot accidentally combine reference and verification behavior.
    set(THIRDAGE_RENDER_PROFILE "Standard" CACHE STRING "Third Age gameplay renderer")
    set(profiles STANDARD REFERENCE GEOMETRY VERIFY COMBINED)
    set_property(CACHE THIRDAGE_RENDER_PROFILE PROPERTY STRINGS Standard Reference Geometry Verify Combined)
    string(TOUPPER "${THIRDAGE_RENDER_PROFILE}" profile)
    if(NOT profile IN_LIST profiles)
        message(FATAL_ERROR "Unknown THIRDAGE_RENDER_PROFILE: ${THIRDAGE_RENDER_PROFILE}")
    endif()
    if(THIRDAGE_COMBAT_EFFECTS OR THIRDAGE_COMBAT_STRIPS OR THIRDAGE_COMBAT_REUSE OR THIRDAGE_COMBAT_VALIDATE)
        message(FATAL_ERROR "Old combat flags found. Reconfigure with scripts/build.ps1 -CombatCandidate -SkipAnalysis.")
    endif()

    # Retained for isolated replay of the earlier camera and cache experiments.
    option(THIRDAGE_GPU_P8 "Test the D3D12 paletted camera path in isolation" OFF)
    option(THIRDAGE_GPU_EFFECTS "Test the earlier camera and material path" OFF)
    option(THIRDAGE_DRAW_VERTEX_CACHE "Test per-draw vertex reuse in isolation" OFF)
    if(NOT profile STREQUAL "STANDARD")
        set_property(SOURCE ${gameplay_sources} TARGET_DIRECTORY xbox_kernel APPEND PROPERTY
            COMPILE_DEFINITIONS TA_COMBAT_EFFECTS=1)
        set(forest_defines TA_DRAW_VERTEX_CACHE=1)
        if(NOT profile STREQUAL "REFERENCE")
            list(APPEND forest_defines TA_COMBAT_STRIPS=1)
        endif()
        if(profile STREQUAL "COMBINED" OR profile STREQUAL "VERIFY")
            list(APPEND forest_defines TA_BATCH_LOCAL=1)
        endif()
        if(profile STREQUAL "VERIFY")
            list(APPEND forest_defines TA_COMBAT_VALIDATE=1)
        endif()
        set_property(SOURCE "${gpu}/forest.c" TARGET_DIRECTORY xbox_kernel APPEND PROPERTY
            COMPILE_DEFINITIONS ${forest_defines})
    elseif(THIRDAGE_DRAW_VERTEX_CACHE)
        set_property(SOURCE "${gpu}/forest.c" TARGET_DIRECTORY xbox_kernel APPEND PROPERTY
            COMPILE_DEFINITIONS TA_DRAW_VERTEX_CACHE=1)
    endif()
    if(THIRDAGE_GPU_EFFECTS OR NOT profile STREQUAL "STANDARD")
        set_property(SOURCE ${gameplay_sources} TARGET_DIRECTORY xbox_kernel APPEND PROPERTY
            COMPILE_DEFINITIONS TA_CAMERA_BLEND=1 TA_FOREST_EE=1 TA_EE_MATERIALS=1
                TA_CAMERA_Z=1 TA_INTEGER_FOG=1 TA_TRANSFER_CACHE=1 TA_REUSE_SLOT=1 TA_JOIN_MATERIALS=1
                TA_SYNC_CHAINS=1 TA_RESIDENT_CHECK=1)
    elseif(THIRDAGE_GPU_P8)
        set_property(SOURCE ${gameplay_sources} TARGET_DIRECTORY xbox_kernel APPEND PROPERTY
            COMPILE_DEFINITIONS TA_CAMERA_BLEND=1 TA_CAMERA_P8_ONLY=1 TA_SPLIT_UPLOADS=1)
    endif()
    target_compile_features(xbox_kernel PRIVATE cxx_std_17)
    target_link_libraries(xbox_kernel PUBLIC d3d12 d3dcompiler)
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
