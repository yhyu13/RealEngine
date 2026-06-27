# =============================================================================
# Class 2 — The Reservoir Data Model
# -----------------------------------------------------------------------------
# New HLSL introduced: shaders/reservoir.hlsli
#   - struct Sample, struct Reservoir
#   - bool Update(Sample, float w, float random)
#   - bool Merge(Reservoir r, float target_pdf, float random)
#   - float TargetFunction(float3 radiance)
#
# The class demo runs the same WRS Update/Merge logic on the CPU so you can
# see "what does the shader do, in numbers" without a GPU.
# =============================================================================

add_executable(Class2_ReSTIR_Edu
    main.cpp
    shaders/reservoir.hlsli
)

# HLSL is part of the source tree for reading; it is not compiled by the
# educational build unless RE_EDU_COMPILE_SHADERS=ON.
set_source_files_properties(shaders/reservoir.hlsli
    PROPERTIES HEADER_FILE_ONLY TRUE)

target_link_libraries(Class2_ReSTIR_Edu PRIVATE restir_foundation)
