cmake_minimum_required(VERSION 3.16)

# ============================================================================
# ReSTIR_Kimi — standalone educational copy of the ReSTIR GI subsystem
# ----------------------------------------------------------------------------
# Builds the copied source files in kimi_class/source/renderer/lighting/ as a
# static library using the engine's include paths, link libs, and compile flags.
#
# This target is intended for:
#   1. Students who want to compile ReSTIR GI without linking the full engine.
#   2. CI that validates the educational copy still compiles against master.
#   3. A stepping stone toward isolating ReSTIR GI from the monolithic binary.
#
# Two usage modes:
#   A. Standalone: run cmake directly inside kimi_class/; REAL_ENGINE_ROOT is
#      auto-detected as the parent directory.
#   B. Subdirectory: the master RealEngine CMakeLists.txt adds this directory
#      via add_subdirectory(kimi_class). In that case REAL_ENGINE_ROOT is
#      inherited from the parent scope.
#
# Default behaviour:
#   The static library is compiled but NOT linked into RealEngine, so it serves
#   as a compile-time smoke test of the educational copy.
# ============================================================================

project(ReSTIR_Kimi CXX)

if(NOT DEFINED REAL_ENGINE_ROOT)
    # Standalone mode: this CMakeLists.txt is at RealEngine/kimi_class/
    get_filename_component(REAL_ENGINE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)
    message(STATUS "ReSTIR_Kimi: standalone mode, REAL_ENGINE_ROOT = ${REAL_ENGINE_ROOT}")
else()
    message(STATUS "ReSTIR_Kimi: subdirectory mode, REAL_ENGINE_ROOT = ${REAL_ENGINE_ROOT}")
endif()

set(RE_KIMI_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(RE_KIMI_SRC
    ${RE_KIMI_ROOT}/source/renderer/lighting/restir_gi.h
    ${RE_KIMI_ROOT}/source/renderer/lighting/restir_gi.cpp
    ${RE_KIMI_ROOT}/source/renderer/lighting/restir_di.h
    ${RE_KIMI_ROOT}/source/renderer/lighting/restir_di.cpp
    ${RE_KIMI_ROOT}/source/renderer/lighting/gi_denoiser.h
    ${RE_KIMI_ROOT}/source/renderer/lighting/gi_denoiser.cpp
    ${RE_KIMI_ROOT}/source/renderer/lighting/gi_denoiser_nrd.h
    ${RE_KIMI_ROOT}/source/renderer/lighting/gi_denoiser_nrd.cpp
    ${RE_KIMI_ROOT}/source/renderer/lighting/lighting_processor.h
    ${RE_KIMI_ROOT}/source/renderer/lighting/lighting_processor.cpp
)

add_library(ReSTIR_Kimi STATIC ${RE_KIMI_SRC})
set_target_properties(ReSTIR_Kimi PROPERTIES FOLDER "kimi_class")

# ReSTIR GI's include paths reference "../render_graph.h", "../renderer.h",
# etc. relative to the original lighting/ location. Point its include dirs
# at the engine's source tree so those relative paths resolve.
# The copied files live under kimi_class/source/renderer/lighting/, so we also
# add the engine's source/renderer path first to satisfy "../" includes.
target_include_directories(ReSTIR_Kimi PUBLIC
    ${REAL_ENGINE_ROOT}/source
    ${REAL_ENGINE_ROOT}/source/renderer
    ${REAL_ENGINE_ROOT}/source/renderer/lighting
    ${REAL_ENGINE_ROOT}/source/renderer/resource
    ${REAL_ENGINE_ROOT}/source/renderer/post_processing
    ${REAL_ENGINE_ROOT}/shaders
    ${REAL_ENGINE_ROOT}/external
    ${REAL_ENGINE_ROOT}/external/EASTL/include
    ${REAL_ENGINE_ROOT}/external/fmt/include
    ${REAL_ENGINE_ROOT}/external/stb
    ${REAL_ENGINE_ROOT}/external/imgui
    ${REAL_ENGINE_ROOT}/external/rpmalloc
    ${REAL_ENGINE_ROOT}/external/DLSS/include
    ${REAL_ENGINE_ROOT}/external/xess/inc
    ${REAL_ENGINE_ROOT}/external/RayTracingDenoiser/Include
    ${REAL_ENGINE_ROOT}/external/FidelityFX-FSR2/src/ffx-fsr2-api
)

# Match the master engine's compile definitions so the copy is ABI-compatible.
target_compile_definitions(ReSTIR_Kimi PUBLIC
    TRACY_ENABLE
    EASTL_EASTDC_VSNPRINTF=0
    EASTL_USER_DEFINED_ALLOCATOR=1
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
    _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING
)

# Match C++ standard / MSVC settings.
set_target_properties(ReSTIR_Kimi PROPERTIES CXX_STANDARD 17)
if(MSVC)
    target_compile_options(ReSTIR_Kimi PUBLIC /EHsc /arch:AVX2)
else()
    target_compile_options(ReSTIR_Kimi PUBLIC
        -fms-extensions
        -Wno-deprecated-builtins
        -Wno-nullability-completeness
    )
endif()

# ============================================================================
# Standalone executable: engine-free CPU demo of reservoir sampling / ReSTIR GI
# ============================================================================
set(RE_KIMI_STANDALONE_SRC
    ${RE_KIMI_ROOT}/standalone/source/main.cpp
)

add_executable(ReSTIR_Kimi_Standalone ${RE_KIMI_STANDALONE_SRC})
set_target_properties(ReSTIR_Kimi_Standalone PROPERTIES
    FOLDER "kimi_class"
    CXX_STANDARD 17
)

if(MSVC)
    target_compile_options(ReSTIR_Kimi_Standalone PUBLIC /EHsc /utf-8)
endif()

message(STATUS "ReSTIR_Kimi: built as standalone static library + ReSTIR_Kimi_Standalone executable")
