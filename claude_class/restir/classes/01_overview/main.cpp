// =============================================================================
//  Class 1 — Why ReSTIR?  The 1-Sample Miracle
// =============================================================================
//
//  GOAL OF THIS CLASS
//  ------------------
//  After ~1 hour of study you should be able to *explain in one sentence*
//  what ReSTIR GI does, name the paper it comes from, and describe *why*
//  one ray per pixel can converge to a smooth image.
//
//  WHAT THIS BINARY DOES
//  ---------------------
//  This program does NO new shader or C++ work. It only prints the mental
//  context that the next 5 classes will build on. The foundation's Gfx
//  stubs are no-ops by design — the educational build is for *reading*
//  the code, not running the GPU pipeline.
//
//  A SIMPLIFIED EXAMPLE — WHY ONE RAY CAN CONVERGE
//  -----------------------------------------------
//  Imagine a single pixel of a video frame, shown over 60 frames:
//
//      Plain path tracing, 1 ray/frame:
//        frame 1:   *                  (1 sample at this pixel)
//        frame 2:   .                  (1 more sample, still noisy)
//        ...
//        frame 60:  .                  (60 samples total, but each is independent)
//
//      ReSTIR, 1 ray/frame, but with temporal merge + 2 spatial passes:
//        frame 1:   * + 8 neighbours + 5 neighbours  = 14 effective samples
//        frame 2:   (1 new + 14 kept from F1) + 8 + 5  = 28
//        frame 3:   1 + 28 + 8 + 5   = 42
//        ...
//        frame 10:  ~140 effective samples per pixel
//
//      After 10 frames, ReSTIR has seen ~140 *independent-looking* samples
//      at a pixel that was only ever traced ONCE per frame. That's the
//      "1-sample miracle" the class is named after.
//
//  HOW TO READ THE REST OF THIS FILE
//  ---------------------------------
//  Below are 4 small print functions, one per mental-model piece. Read
//  them top-to-bottom — each builds on the previous.
//
// =============================================================================

#include "renderer/lighting/restir_gi.h"
#include "renderer/lighting/restir_di.h"
#include "renderer/renderer.h"
#include "renderer/render_graph.h"

#include <cstdio>

// -----------------------------------------------------------------------------
//  Step 1 — Print the banner so the user knows which class they just ran.
// -----------------------------------------------------------------------------
static void print_banner()
{
    std::printf("=============================================================\n");
    std::printf("  Class 1 -- Why ReSTIR?  The 1-Sample Miracle\n");
    std::printf("=============================================================\n\n");
}

// -----------------------------------------------------------------------------
//  Step 2 — Cite the source paper.
// -----------------------------------------------------------------------------
//  Paper:
//    "Spatiotemporal Reservoir Resampling for Real-Time Ray Tracing
//     with Global Illumination"
//    Ouyang, Liu, Pharr et al., NVIDIA, 2021
//  (A free PDF is on research.nvidia.com. The follow-up "GRIS" paper,
//  2023, adds the unbiased variant that RealEngine approximates.)
// -----------------------------------------------------------------------------
static void print_paper()
{
    std::printf("[1] Source paper\n");
    std::printf("    \"Spatiotemporal Reservoir Resampling for Real-Time Ray Tracing\n");
    std::printf("     with Global Illumination\" -- Ouyang, Liu, Pharr et al., NVIDIA, 2021.\n\n");
}

// -----------------------------------------------------------------------------
//  Step 3 — Print the 5-stage pipeline. Each stage is one class later.
// -----------------------------------------------------------------------------
//  Simplified example of the data flow:
//
//       G-buffer inputs              Stage 1   Stage 2   Stage 3,4   Stage 5
//       (depth/normal/       ---->   initial - temporal - spatial - resolve --->  final
//        velocity)                   sampling  resampling  x2         2x2        image
//
//       1 ray/pixel/frame          half-res   M = 2     M = ~40    full-res
// -----------------------------------------------------------------------------
static void print_pipeline()
{
    std::printf("[2] The 5-stage pipeline built up across the curriculum\n");
    std::printf("    1. Initial sampling    (Class 3) -- 1 hemisphere ray per half-res pixel\n");
    std::printf("    2. Temporal resampling (Class 4) -- WRS-merge with last frame's reservoir\n");
    std::printf("    3. Spatial resampling  (Class 5) -- 2 passes: 8 nb r=16, then 5 nb r=8\n");
    std::printf("    4. (still Class 5)     (Class 5) -- second spatial pass refines with close nb\n");
    std::printf("    5. Resolve + handoff   (Class 6) -- 2x2 bilinear + SH or NRD ReBLUR\n\n");
}

// -----------------------------------------------------------------------------
//  Step 4 — Print the mnemonic verse (中文口诀) for Class 1.
// -----------------------------------------------------------------------------
//  The Chinese characters translate to:
//    "One sample, one ray of light,
//     Space and time reuse, a hundredfold strong.
//     One pool, one pixel,
//     Ten thousand lights gather in one store."
// -----------------------------------------------------------------------------
static void print_zh()
{
    std::printf("[3] zhuan ji (Class 1)\n");
    std::printf("    yi ci cai yang yi ke guang,\n");
    std::printf("    shi kong fu yong bai bei qiang,\n");
    std::printf("    yi chi yi xiang su,\n");
    std::printf("    wan guang gui yi cang.\n\n");
}

// -----------------------------------------------------------------------------
//  Step 5 — Show the public surface of the C++ class.
// -----------------------------------------------------------------------------
//  The class material says "open restir_gi.h and locate the AddPass method".
//  In this build, restir_gi.h is in foundation/include/renderer/lighting/.
//
//  Simplified example of what AddPass does at runtime:
//      ReSTIRGI gi(&renderer);          // constructor creates 3 PSOs
//      RGHandle out = gi.AddPass(       // 5 render-graph passes
//          &rg, halfDepthNormal, depth, linearDepth,
//          normal, velocity, 1920, 1080);
//      // out is now a half-res GI texture, ready for the denoiser
// -----------------------------------------------------------------------------
static void print_public_surface()
{
    std::printf("[4] Public surface (ReSTIRGI from foundation/include/renderer/lighting/restir_gi.h)\n");
    Renderer renderer;
    ReSTIRGI  restirGI(&renderer);
    ReSTIRDI  restirDI(&renderer);
    std::printf("    ReSTIRGI::AddPass(...)  -- sets up all 5 render-graph passes\n");
    std::printf("    ReSTIRGI::OnGui()       -- ImGui toggles (Enable / ReSTIR / Denoiser)\n");
    std::printf("    ReSTIRGI::GetOutputIrradianceSRV() -- handoff to the next pass\n");
    std::printf("\n    No GPU work is performed -- the foundation's Gfx stubs are no-ops.\n\n");
}

// -----------------------------------------------------------------------------
//  Main — call each step in order.
// -----------------------------------------------------------------------------
int main()
{
    print_banner();
    print_paper();
    print_pipeline();
    print_zh();
    print_public_surface();

    std::printf("[done] Class 1 -- read classes/01_overview.md to continue.\n");
    return 0;
}
