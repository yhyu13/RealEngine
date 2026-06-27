# =============================================================================
# Class 6 — Resolve + handoff (Stage 5)
# -----------------------------------------------------------------------------
# New HLSL introduced: shaders/restir_resolve.hlsl
#   (the 2x2 half→full upsample, custom depth/normal weights, SH or NRD path)
# =============================================================================

add_executable(Class6_ReSTIR_Edu
    main.cpp
    shaders/restir_resolve.hlsl
)

set_source_files_properties(shaders/restir_resolve.hlsl
    PROPERTIES HEADER_FILE_ONLY TRUE)

target_link_libraries(Class6_ReSTIR_Edu PRIVATE restir_foundation)
