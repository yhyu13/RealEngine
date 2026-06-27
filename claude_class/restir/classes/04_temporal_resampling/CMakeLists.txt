# =============================================================================
# Class 4 — Temporal resampling
# -----------------------------------------------------------------------------
# New HLSL introduced: shaders/temporal_resampling.hlsl
#   (WRS-merge with the reprojected previous-frame reservoir; the 2 history
#    validity checks; the M<=30 clamp; the ping-pong of m_temporalReservoir)
# =============================================================================

add_executable(Class4_ReSTIR_Edu
    main.cpp
    shaders/temporal_resampling.hlsl
)

set_source_files_properties(shaders/temporal_resampling.hlsl
    PROPERTIES HEADER_FILE_ONLY TRUE)

target_link_libraries(Class4_ReSTIR_Edu PRIVATE restir_foundation)
