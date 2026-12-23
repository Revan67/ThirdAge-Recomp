cmake_minimum_required(VERSION 3.20)

# ============================================================================
# YOUR_GAME_NAME - Static Recompilation
#
# Copy this template to your game project root and customize:
#   1. Change the project name below
#   2. Set XBOXRECOMP_DIR to where you cloned xboxrecomp
#   3. Adjust source file lists as you add game-specific code
#   4. Add any game-specific compile definitions or link libraries
# ============================================================================

project(third_age_recomp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Common definitions
add_compile_definitions(
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# ── xboxrecomp toolkit ──────────────────────────────────────────
#
# Option A: xboxrecomp as a subdirectory (simplest)
#   Place xboxrecomp/ next to your game project and use a relative path.
#
# Option B: find_package (if you install xboxrecomp system-wide)
#   find_package(xboxrecomp REQUIRED)
#
# Adjust this path to point to your xboxrecomp clone:
set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/xboxrecomp" CACHE PATH
    "Path to the xboxrecomp toolkit root directory")

# Add xboxrecomp as a subdirectory -- this builds all 6 runtime libraries
# and provides the 'xboxrecomp' umbrella target to link against.
if(THIRDAGE_GAMEPLAY_DIR)
    enable_language(CXX)
endif()
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

# ── Recompiled game executable ──────────────────────────────────

# Collect generated recompiled code.
# The recomp pipeline outputs files into src/recomp/gen/.
# With --split 1000, you get gen_0000.c, gen_0001.c, etc.
# CONFIGURE_DEPENDS so re-running the recompiler picks up added/removed files
# without a manual re-configure. A plain GLOB is evaluated once at configure
# time, so a newly generated file (an extra chunk, recomp_stubs_unresolved.c)
# is silently left out of the build and shows up as unresolved externals.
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
    foreach(unit nv2a_pb_exec.c nv2a_pb_scan.c kernel_bridge.c)
        if(NOT unit IN_LIST kernel_sources)
            message(FATAL_ERROR "Unexpected pinned kernel source list for ${unit}")
        endif()
        list(REMOVE_ITEM kernel_sources "${unit}")
    endforeach()
    set_property(TARGET xbox_kernel PROPERTY SOURCES "${kernel_sources}")
    set(gameplay_sources "${gpu}/forest.c" "${gpu}/indexed_scan.c" "${renderer}/bridge.cpp")
    target_sources(xbox_kernel PRIVATE ${gameplay_sources} "${gp}/kernel_bridge.c")
    set_source_files_properties(${gameplay_sources} TARGET_DIRECTORY xbox_kernel PROPERTIES
        INCLUDE_DIRECTORIES "${gpu};${renderer};${XBOXRECOMP_DIR}/src/nv2a"
        COMPILE_DEFINITIONS "TA_STEADY=1;TA_CHAIN=3;THIRDAGE_STANDARD_RENDERER=1"
        COMPILE_OPTIONS "/Ob3")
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
    # Add game-specific sources here, e.g.:
    # src/asset_loader.c
    # src/custom_renderer.c
)

# The recomp pipeline also generates a dispatch header and function declarations.
# These are included by the generated .c files:
#   src/recomp/gen/recomp_funcs.h    - extern declarations for all recompiled functions
#   src/recomp/recomp_dispatch.h     - binary search dispatch table
#   src/recomp/recomp_types.h        - register model, ICALL macros, MEM helpers

add_executable(${PROJECT_NAME} WIN32
    ${GAME_SOURCES}
    ${RECOMP_GEN_SOURCES}
)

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

# ── Game-specific additions ─────────────────────────────────────
#
# Add any game-specific libraries, loaders, or custom renderers below.
# Examples:
#
# # Custom texture loader for your game's format
# target_sources(${PROJECT_NAME} PRIVATE src/texture_loader.c)
#
# # If your game uses RenderWare, you may need a RW bridge layer
# target_sources(${PROJECT_NAME} PRIVATE src/rw_bridge.c)
#
# # Additional compile definitions for debugging
# target_compile_definitions(${PROJECT_NAME} PRIVATE
#     ENABLE_ICALL_TRACE=1
#     VERBOSE_KERNEL_LOG=1
# )
