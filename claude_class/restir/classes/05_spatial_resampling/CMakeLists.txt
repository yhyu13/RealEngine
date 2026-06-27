# =============================================================================
# Class 5 — Spatial resampling (Stages 3 & 4)
# -----------------------------------------------------------------------------
# New HLSL introduced: shaders/spatial_resampling.hlsl
#   (the 2 passes with their radii and iteration counts; the 2 shortcuts:
#    drop jacobian, drop visibility)
# =============================================================================

add_executable(Class5_ReSTIR_Edu
    main.cpp
    shaders/spatial_resampling.hlsl
)

set_source_files_properties(shaders/spatial_resampling.hlsl
    PROPERTIES HEADER_FILE_ONLY TRUE)

target_link_libraries(Class5_ReSTIR_Edu PRIVATE restir_foundation)
