# =============================================================================
# restir_foundation — the immutable, shared core of the ReSTIR educational
# build. Built as an OBJECT library so the .cpp files compile ONCE and the
# resulting .obj files are linked into every per-class executable. Every
# per-class executable links to it via:
#   target_link_libraries(<class_target> PRIVATE restir_foundation)
#
# Why OBJECT (not INTERFACE)?
#   An INTERFACE library would force every per-class .vcxproj to compile
#   its own copy of restir_gi.cpp / restir_di.cpp. With 6 .vcxproj files
#   in parallel, MSBuild collides on intermediate files and the Class N
#   .exe can vanish between build and run. OBJECT compiles once and
#   shares the .obj, eliminating the race.
#
# What's in here:
#   - C++ stub layer (engine types: Renderer, RenderGraph, Gfx, ReSTIRGI, ...)
#   - EASTL aliasing (educational: routes eastl::* to std::*)
#   - The "library" HLSL files that every class shader #includes
#   - The C++ .cpp for the two ReSTIR classes (restir_gi.cpp, restir_di.cpp)
#
# Per-class subfolders in classes/0X_*/ provide the .cpp that actually has
# main(), plus the HLSL file(s) that class introduces.
# =============================================================================

add_library(restir_foundation OBJECT)

# ----- Public include path for C++ -----
# Every foundation .h lives under include/, and every per-class .cpp
# uses paths like #include "EASTL/algorithm.h" or #include "utils/fmt.h".
target_include_directories(restir_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# ----- Public include path for HLSL (#include "common.hlsli" etc.) -----
target_include_directories(restir_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders
)

# ----- Sources compiled ONCE into the foundation .obj -----
target_sources(restir_foundation PRIVATE
    # The two C++ translation units. They are byte-for-byte identical to
    # the engine's source/renderer/lighting/{restir_gi,restir_di}.cpp —
    # they just have all engine dependencies stubbed out.
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/restir_gi.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/restir_di.cpp
)

# ----- Mark all HLSL as header-only (no compile step by default) -----
file(GLOB_RECURSE RE_EDU_FOUNDATION_HLSL
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.hlsli"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.hlsl"
)
set_source_files_properties(${RE_EDU_FOUNDATION_HLSL}
    PROPERTIES HEADER_FILE_ONLY TRUE)

# ----- Compile definitions every consumer needs -----
target_compile_definitions(restir_foundation PUBLIC
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    EASTL_EASTDC_VSNPRINTF=0
)

# ----- Status banner -----
message(STATUS "==========================================================")
message(STATUS " restir_foundation (OBJECT)")
message(STATUS "   Include root : ${CMAKE_CURRENT_SOURCE_DIR}/include")
message(STATUS "   HLSL root    : ${CMAKE_CURRENT_SOURCE_DIR}/shaders")
message(STATUS "==========================================================")
