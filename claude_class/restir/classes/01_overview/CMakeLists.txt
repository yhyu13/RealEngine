# =============================================================================
# Class 1 — Why ReSTIR? The 1-Sample Miracle
# -----------------------------------------------------------------------------
# No new HLSL is introduced in this class. The executable just prints the
# mental map that the next 5 classes will build on.
# =============================================================================

add_executable(Class1_ReSTIR_Edu
    main.cpp
)

target_link_libraries(Class1_ReSTIR_Edu PRIVATE restir_foundation)
