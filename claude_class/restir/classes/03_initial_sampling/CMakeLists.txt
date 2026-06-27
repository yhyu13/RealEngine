# =============================================================================
# Class 3 — Initial sampling
# -----------------------------------------------------------------------------
# New HLSL introduced: shaders/initial_sampling.hlsl
#   (the 6-step pipeline that produces the "candidate" for the temporal stage)
# =============================================================================

add_executable(Class3_ReSTIR_Edu
    main.cpp
    shaders/initial_sampling.hlsl
)

set_source_files_properties(shaders/initial_sampling.hlsl
    PROPERTIES HEADER_FILE_ONLY TRUE)

target_link_libraries(Class3_ReSTIR_Edu PRIVATE restir_foundation)
