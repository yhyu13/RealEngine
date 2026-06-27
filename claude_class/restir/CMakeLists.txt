cmake_minimum_required(VERSION 3.16)
project(ReSTIR_Edu C CXX)

# =============================================================================
# ReSTIR GI — Educational Build (per-class binaries)
# -----------------------------------------------------------------------------
# This top-level CMakeLists.txt is a thin wrapper:
#   1. Adds the foundation/ (an INTERFACE library — no compile cost).
#   2. Iterates over classes/01..06, each of which adds its own executable.
#
# The result: 6 binaries, one per class, all sharing the same foundation.
# Per-class subfolders contribute their own main.cpp and (optionally) a
# new HLSL file. The foundation never changes between classes.
#
# Build:
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release
#
# Output (in bin/):
#   Class1_ReSTIR_Edu.exe  — Why ReSTIR? (banner + 5-stage pipeline)
#   Class2_ReSTIR_Edu.exe  — Reservoir data model (CPU WRS Update/Merge)
#   Class3_ReSTIR_Edu.exe  — Initial sampling (6-step walkthrough)
#   Class4_ReSTIR_Edu.exe  — Temporal resampling (validity + WRS)
#   Class5_ReSTIR_Edu.exe  — Spatial resampling (2 passes + 2 shortcuts)
#   Class6_ReSTIR_Edu.exe  — Resolve + denoiser handoff (2x2 gather)
# =============================================================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_definitions(/MP)
    add_definitions(/DUNICODE)
    add_definitions(/D_UNICODE)
    add_definitions(/EHsc)
    add_definitions(/arch:AVX2)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    add_definitions(-fms-extensions)
    add_definitions(-Wno-deprecated-builtins)
    add_definitions(-Wno-nullability-completeness)
endif()

# Output config — all per-class binaries go to bin/ next to the source tree.
set(CMAKE_CONFIGURATION_TYPES "Debug;Release")
set(RE_EDU_BIN_DIR ${CMAKE_SOURCE_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG   ${RE_EDU_BIN_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${RE_EDU_BIN_DIR})
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# The single shared, immutable core. INTERFACE library — no compile output.
add_subdirectory(foundation)

# Each per-class subfolder adds one executable that links to the foundation.
set(RE_EDU_CLASS_DIRS
    01_overview
    02_reservoir
    03_initial_sampling
    04_temporal_resampling
    05_spatial_resampling
    06_resolve
)
foreach(c ${RE_EDU_CLASS_DIRS})
    add_subdirectory(classes/${c})
endforeach()

# ----- Optional: compile each per-class HLSL file via DXC into bin/ -----
option(RE_EDU_COMPILE_SHADERS "Compile per-class .hlsl shaders via DXC at build time" OFF)
set(RE_EDU_DXC_PATH "dxc" CACHE FILEPATH "Path to dxc.exe (used when RE_EDU_COMPILE_SHADERS=ON)")

if(RE_EDU_COMPILE_SHADERS)
    find_program(DXC ${RE_EDU_DXC_PATH})
    if(NOT DXC)
        message(WARNING "RE_EDU_COMPILE_SHADERS=ON but DXC was not found at '${RE_EDU_DXC_PATH}'. Skipping HLSL compilation.")
    else()
        message(STATUS "DXC found at: ${DXC} — adding HLSL compile steps")
        foreach(c ${RE_EDU_CLASS_DIRS})
            file(GLOB_RECURSE CLS_HLSL
                "${CMAKE_SOURCE_DIR}/classes/${c}/shaders/*.hlsl"
                "${CMAKE_SOURCE_DIR}/classes/${c}/shaders/*.hlsli")
            foreach(SHADER ${CLS_HLSL})
                get_filename_component(SHADER_NAME ${SHADER} NAME)
                set(OUTPUT ${RE_EDU_BIN_DIR}/${c}_${SHADER_NAME}.dxil)
                add_custom_command(
                    OUTPUT  ${OUTPUT}
                    COMMAND ${DXC}
                            -T cs_6_0
                            -E main
                            -I ${CMAKE_SOURCE_DIR}/foundation/shaders
                            -Qstrip_debug
                            -Fo ${OUTPUT}
                            ${SHADER}
                    DEPENDS ${SHADER}
                    COMMENT "Compiling ${c}/${SHADER_NAME} via DXC"
                    VERBATIM)
            endforeach()
        endforeach()
    endif()
endif()

# ----- Sanity banner -----
message(STATUS "==========================================================")
message(STATUS " ReSTIR GI Educational Build (per-class binaries)")
message(STATUS "   Source root : ${CMAKE_SOURCE_DIR}")
message(STATUS "   Bin output  : ${RE_EDU_BIN_DIR}")
message(STATUS "   Classes     : ${RE_EDU_CLASS_DIRS}")
message(STATUS "   Compile HLSL: ${RE_EDU_COMPILE_SHADERS}")
message(STATUS "==========================================================")
