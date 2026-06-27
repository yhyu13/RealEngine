// =============================================================================
//  Class 5 — Stages 3 & 4: Spatial Resampling
// =============================================================================
//
//  GOAL OF THIS CLASS
//  ------------------
//  After ~1 hour, you should be able to *explain why two spatial passes are
//  needed*, what the "ignore jacobian" and "ignore visibility" shortcuts
//  buy you, and what "M ~= 30 * 2 * 13" means in practice.
//
//  WHAT THIS BINARY DOES
//  ---------------------
//  Walks through the 2 spatial passes, the 2 deliberate shortcuts, and
//  prints a small worked example of the neighbour-sampling pattern at
//  radius=16 (8 neighbours) and radius=8 (5 neighbours).
//
//  THE 2 PASSES
//  ------------
//    Pass 0: 8 iterations, search radius 16  -- wide initial sharing
//    Pass 1: 5 iterations, search radius  8  -- refine with close neighbours
//
//  The pair is the canonical ReSTIR-GI recipe. Pass 0 picks up samples
//  from distant pixels that share the same material; pass 1 refines the
//  consensus with close neighbours.
//
//  SIMPLIFIED EXAMPLE — A 4x4 GRID OF FLAT WALLS
//  ---------------------------------------------
//  Imagine 16 half-res pixels, all on a flat white wall viewed from a
//  static camera. The temporal pass has left each pixel with M=30 and a
//  reservoir pointing at the wall's radiance. Now the spatial pass 0
//  runs:
//
//    For each pixel P at (i, j):
//      for k = 0..7:
//        qn = clamp(P + 16 * (rng.RandomFloat2() * 2 - 1), 0, halfScreenSize)
//        reject if too-far or wrong-facing
//        Rs.Merge(Rn, target_pdf, rng.RandomFloat())
//
//  On a 4x4 grid, the "radius 16" clamp means qn can be anywhere in the
//  grid, so every Rs typically merges with all 7 valid neighbours over
//  the 8 iterations. After pass 0: M ~= 30 + 7 = 37 per pixel.
//  After pass 1 (radius 8):  M ~= 37 + 5 = 42 per pixel.
//
// =============================================================================

#include <cstdio>
#include <cmath>
#include <random>
#include <vector>

static void print_banner()
{
    std::printf("=============================================================\n");
    std::printf("  Class 5 -- Stages 3 & 4: Spatial Resampling\n");
    std::printf("=============================================================\n\n");
}

// -----------------------------------------------------------------------------
//  Step 1 — The 2 spatial passes (constants hard-coded in the HLSL).
// -----------------------------------------------------------------------------
//  Simplified example of the constants in shaders/spatial_resampling.hlsl:
//
//    const uint  maxIterations = c_spatialPass == 0 ? 8 : 5;
//    const float searchRadius  = c_spatialPass == 0 ? 16.0 : 8.0;
//
//  Per neighbour, the shader does:
//    qn = clamp(pos + searchRadius * (rng.RandomFloat2()*2 - 1), 0, half)
//
//  Then the two rejection tests (world-space distance and normal dot).
//  The remaining steps are: load Rn, do the WRS Merge, possibly update
//  selected_target_p for the final W renormalisation.
// -----------------------------------------------------------------------------
static void demo_two_passes()
{
    std::printf("[1] The 2 spatial passes (shaders/spatial_resampling.hlsl, hard-coded)\n");
    std::printf("    Pass 0: 8 iterations, search radius 16   (wide initial sharing)\n");
    std::printf("    Pass 1: 5 iterations, search radius  8   (refine with close nb)\n\n");
    std::printf("    Per neighbour:\n");
    std::printf("      qn = clamp(pos + searchRadius * (rng.RandomFloat2()*2 - 1), 0, half)\n");
    std::printf("      reject if length(worldPos - worldPos_qn) > 0.05 * linearDepth\n");
    std::printf("      reject if saturate(dot(normal, normal_qn)) < 0.9\n");
    std::printf("      Rs.Merge(Rn, target_p, rng.RandomFloat())\n\n");
}

// -----------------------------------------------------------------------------
//  Step 2 — The 2 deliberate shortcuts.
//
//  These shortcuts are the reason the engine's ReSTIR-GI is ~3x faster
//  than the unbiased GRIS variant. Both biases are masked by the
//  downstream NRD ReBLUR denoiser.
// -----------------------------------------------------------------------------
//  (1) Drop the jacobian.
//
//    What it is:    the WRS merge formula divides by the absolute value
//                   of the jacobian of the surface-frame transformation
//                   between xv (current pixel) and qn (neighbour). The
//                   jacobian is 1 on flat surfaces and deviates on curves.
//
//    What we do:    `target_p = TargetFunction(Rn.sample.radiance);`
//                   -- the ` / jacobian` is omitted (see line 91 in the HLSL).
//
//    The cost:      biased slightly when neighbour surface frames differ
//                   from xv. Surfaces with the same radiance but different
//                   normal are sampled with the wrong weight.
//
//  (2) Drop the visibility ray.
//
//    What it is:    the proper merge checks if Rn's sample point is
//                   actually visible from q. The check requires tracing
//                   a shadow ray from qn to Rn's hit position.
//
//    What we do:    we don't trace the shadow ray. The merge happens
//                   regardless of whether Rn's sample is occluded from q.
//
//    The cost:      GI may leak through thin walls (e.g. a wall between
//                   qn and Rn casts a shadow that we ignore).
//
//  The HLSL even has the comments verbatim:
//
//      // just ignore jacobian for performance ...
//      // and ignore visibility for performance ...
//      // if Rn's sample point is not visible to xv at q, target_p = 0
// -----------------------------------------------------------------------------
static void demo_shortcuts()
{
    std::printf("[2] The 2 deliberate shortcuts (with the comments verbatim from the HLSL)\n");
    std::printf("    // just ignore jacobian for performance ...\n");
    std::printf("    float target_p = TargetFunction(Rn.sample.radiance);   // / jacobian omitted\n");
    std::printf("    // and ignore visibility for performance ...\n");
    std::printf("    // if Rn's sample point is not visible to xv at q, target_p = 0\n");
    std::printf("    => dropping the jacobian: biases the resampler when neighbour surface\n");
    std::printf("       frame differs from xv (the integrator's domain shift).\n");
    std::printf("    => dropping the visibility: GI may leak through thin walls.\n");
    std::printf("    => both biases are masked by the downstream NRD ReBLUR denoiser.\n");
    std::printf("    => the unbiased GRIS variant (full jacobian + shadow rays) is ~3x slower.\n\n");
}

// -----------------------------------------------------------------------------
//  Step 3 — A worked example of the neighbour-sampling pattern.
//
//  We draw 8 random 2D offsets in a 32x32 box (radius 16) and show the
//  positions relative to the centre pixel.
// -----------------------------------------------------------------------------
static void demo_neighbour_pattern()
{
    std::printf("[3] Neighbour-sampling pattern at radius=16 (Pass 0, 8 iterations)\n");
    std::printf("    For each i in [0, 8), draw a random point inside a 32x32 box centred at pos.\n\n");

    // 8x8 grid representing the 32x32 box (each cell = 4x4 pixels in the box).
    // Mark the centre and the 8 sampled positions with 'x'.
    constexpr int BOX = 8;          // 8x8 cells
    char grid[BOX * BOX];
    for (int i = 0; i < BOX * BOX; ++i) grid[i] = '.';

    // The centre cell
    int cx = BOX / 2, cy = BOX / 2;
    grid[cy * BOX + cx] = 'C';

    // Draw 8 deterministic "random" samples using a tiny LCG. This is just
    // a simplified example -- the real shader uses PRNG::Create(pos, half).
    std::mt19937 rng(0xBEEF);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    for (int k = 0; k < 8; ++k)
    {
        // Map [0,1) into [-1, 1), then scale to the box, then shift to centre.
        float fx = u01(rng) * 2.0f - 1.0f;
        float fy = u01(rng) * 2.0f - 1.0f;
        int x = cx + (int)std::round(fx * (BOX / 2 - 1));
        int y = cy + (int)std::round(fy * (BOX / 2 - 1));
        if (x < 0) x = 0; if (x >= BOX) x = BOX - 1;
        if (y < 0) y = 0; if (y >= BOX) y = BOX - 1;
        grid[y * BOX + x] = 'x';
    }
    // Make sure the centre is still visible even if a sample landed on it.
    grid[cy * BOX + cx] = 'C';

    // Print the box with a "centre C, sample x, empty ." legend.
    for (int y = 0; y < BOX; ++y)
    {
        std::printf("      ");
        for (int x = 0; x < BOX; ++x)
            std::printf("%c ", grid[y * BOX + x]);
        std::printf("\n");
    }
    std::printf("\n      (C = centre pixel, x = one of the 8 sampled neighbours)\n");
    std::printf("      (positions are illustrative; not from the real PRNG.)\n\n");
}

// -----------------------------------------------------------------------------
//  Step 4 — Expected M after each pass.
// -----------------------------------------------------------------------------
//  Simplified example with concrete numbers (static scene, 1 candidate
//  per frame, M clamp at 30, all 8+5 merges succeed):
//
//    After temporal pass:     M = 30
//    After spatial pass 0:    M = 30 + 8 = 38
//    After spatial pass 1:    M = 38 + 5 = 43
//
//  So each pixel has seen ~43 candidates from a 1-ray-per-frame budget.
//  Compare to plain path tracing: 43 frames' worth of noise.
// -----------------------------------------------------------------------------
static void demo_m_progression()
{
    std::printf("[4] Expected M after each pass\n");
    std::printf("    After temporal clamp: M = 30  (temporal pass is bounded at 30)\n");
    std::printf("    After spatial pass 0 : M = 30 + (8 valid merges)  = ~38\n");
    std::printf("    After spatial pass 1 : M = 38 + (5 valid merges)  = ~43\n");
    std::printf("    => each pixel has seen ~43 candidates from a 1-ray-per-frame budget.\n\n");
}

int main()
{
    print_banner();
    demo_two_passes();
    demo_shortcuts();
    demo_neighbour_pattern();
    demo_m_progression();
    std::printf("[done] Class 5 -- read classes/05_spatial_resampling.md to continue.\n");
    return 0;
}
