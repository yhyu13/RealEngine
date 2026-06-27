// =============================================================================
//  Class 6 — Stage 5: Resolve + Denoiser Handoff
// =============================================================================
//
//  GOAL OF THIS CLASS
//  ------------------
//  After ~1 hour, you should be able to *describe the 5-step resolve pass*,
//  name both denoiser modes (NRD / Custom), and explain the role of the
//  FullScreenPosition rotation.
//
//  WHAT THIS BINARY DOES
//  ---------------------
//  Walks through the 5 resolve steps and the 2 denoiser modes. The CPU
//  demo at the bottom computes a 2x2 bilinear gather with custom
//  depth/normal weights on a tiny synthetic input, so you can see the
//  weighting math in numbers (the shader does it on every full-res pixel
//  at 1920x1080).
//
//  THE 5 RESOLVE STEPS
//  -------------------
//    1. Identify the 2x2 half-res reservoir quad (Bilinear filter).
//    2. Gather all 4 reservoirs with one 4-tap fetch (GatherRed/Green).
//    3. Compute custom depth + normal weights (exp(-|d|) * dot(N,N')).
//    4. Weight each radiance tap by its W.
//    5. Apply custom bilinear weights and write to output.
//
//  SIMPLIFIED EXAMPLE — ONE FULL-RES PIXEL
//  ----------------------------------------
//  Full-res pixel at (1014, 526). At half-res, the 2x2 quad is at
//  half-res (506, 262) and (507, 263). We gather the 4 reservoirs there:
//
//    tap 0 (TL):  depth=4.05,  nz=1.0,  radiance=0.50,  W=0.90
//    tap 1 (TR):  depth=3.95,  nz=1.0,  radiance=0.80,  W=0.80
//    tap 2 (BL):  depth=5.00,  nz=0.5,  radiance=0.30,  W=0.70
//    tap 3 (BR):  depth=4.10,  nz=0.9,  radiance=0.60,  W=0.95
//
//  Full-res pixel: depth=4.0, normal=(0,0,1), so nz=1.0.
//  Geometric bilinear weights for a centred UV: [0.36, 0.24, 0.24, 0.16].
//
//  Per-tap custom weight = exp(-|d_d|) * dot(N, N'):
//    tap 0: exp(-|4.0-4.05|)*1.0   = exp(-0.05) * 1.0 = 0.9512
//    tap 1: exp(-|4.0-3.95|)*1.0   = exp(-0.05) * 1.0 = 0.9512
//    tap 2: exp(-|4.0-5.00|)*0.5   = exp(-1.00) * 0.5 = 0.1839
//    tap 3: exp(-|4.0-4.10|)*0.9   = exp(-0.10) * 0.9 = 0.8130
//
//  Combined weight = bilinearW * customW * W, then renorm to sum to 1:
//    raw = [0.36*0.9512*0.90, 0.24*0.9512*0.80, 0.24*0.1839*0.70, 0.16*0.8130*0.95]
//        = [0.3082, 0.1826, 0.0309, 0.1236]
//    sum = 0.6453
//    normed = [0.4776, 0.2830, 0.0479, 0.1915]
//
//  Final radiance = sum(normed * W * radiance):
//    = 0.4776*0.90*0.50 + 0.2830*0.80*0.80 + 0.0479*0.70*0.30 + 0.1915*0.95*0.60
//    = 0.2149 + 0.1811 + 0.0101 + 0.1091
//    = 0.5152
//
//  Tap 2 (the far + bad-normal one) is heavily de-weighted (4.8%) and
//  contributes almost nothing to the final pixel. That's the whole point
//  of the custom weights.
// =============================================================================

#include <cstdio>
#include <cmath>
#include <vector>

static void print_banner()
{
    std::printf("=============================================================\n");
    std::printf("  Class 6 -- Stage 5: Resolve + Denoiser Handoff\n");
    std::printf("=============================================================\n\n");
}

// -----------------------------------------------------------------------------
//  Step 1 — Identify the 2x2 half-res reservoir quad.
// -----------------------------------------------------------------------------
//  Simplified example: full-res pixel (1014, 526), half-res screen 960x540.
//    halfRenderSize = (960, 540)
//    uv            = (1014, 526) / 1920, 1080 + 0.5 -> (0.5286, 0.4861)
//    b             = GetBilinearFilter(uv, halfRenderSize)
//                     -> b.origin = (507, 263),  b.weights = (whatever, ...)
//    gatherUV      = (b.origin + 1) / halfRenderSize = (508/960, 264/540)
//                     = (0.5292, 0.4889)
//    => the 4 taps in the half-res reservoir texture are at
//       (507, 263), (508, 263), (507, 264), (508, 264).
// -----------------------------------------------------------------------------
static void demo_step_1()
{
    std::printf("[1] Identify the 2x2 half-res reservoir quad\n");
    std::printf("    Bilinear b = GetBilinearFilter(uv, halfRenderSize);\n");
    std::printf("    float2 gatherUV = (b.origin + 1.0) / halfRenderSize;\n\n");
}

// -----------------------------------------------------------------------------
//  Step 2 — Gather all 4 reservoirs with one 4-tap fetch.
// -----------------------------------------------------------------------------
//  Simplified example with concrete numbers:
//
//    M = reservoir.GatherRed(pointSampler, gatherUV)   = (0.5, 0.3, 0.7, 0.4)
//    W = reservoir.GatherGreen(pointSampler, gatherUV) = (0.9, 0.8, 0.7, 0.95)
//    sampleDepth  = halfDepthNormal.GatherRed(pointSampler, gatherUV)
//                  = (4.10, 3.95, 5.00, 4.05)  (asuint-packed)
//    sampleNormal = halfDepthNormal.GatherGreen(pointSampler, gatherUV)
//                  = (0.9, 1.0, 0.5, 1.0)     (encoded normal .z)
//
//  `GatherRed`/`GatherGreen` are BW-optimal -- one fetch instead of four.
// -----------------------------------------------------------------------------
static void demo_step_2()
{
    std::printf("[2] Gather all 4 reservoirs with one 4-tap fetch\n");
    std::printf("    float4 M = reservoir.GatherRed(pointSampler, gatherUV);\n");
    std::printf("    float4 W = reservoir.GatherGreen(pointSampler, gatherUV);\n");
    std::printf("    uint4  sampleDepth   = halfDepthNormal.GatherRed(...);\n");
    std::printf("    uint4  sampleNormal  = halfDepthNormal.GatherGreen(...);\n\n");
}

// -----------------------------------------------------------------------------
//  Step 3 — Compute custom depth + normal weights.
// -----------------------------------------------------------------------------
//  Simplified example with concrete numbers (one full-res pixel depth=4.0,
//  nz=1.0, against the 4 tap depths and normal-zs from step 2):
//
//    customW.x = exp(-|4.0 - 4.10|) * dot(N=(0,0,1), N'=(0,0,0.9)) = 0.9048 * 0.9 = 0.8143
//    customW.y = exp(-|4.0 - 3.95|) * 1.0                            = 0.9512 * 1.0 = 0.9512
//    customW.z = exp(-|4.0 - 5.00|) * 0.5                            = 0.3679 * 0.5 = 0.1839
//    customW.w = exp(-|4.0 - 4.05|) * 1.0                            = 0.9512 * 1.0 = 0.9512
//
//  The exponential sharply penalises surfaces at different depths; the
//  dot product penalises surfaces facing different ways.
// -----------------------------------------------------------------------------
static void demo_step_3()
{
    std::printf("[3] Compute custom depth + normal weights\n");
    std::printf("    float depthWeight  = exp(-|linearDepth - linearSampleDepth|);\n");
    std::printf("    float normalWeight = saturate(dot(N, N'));\n");
    std::printf("    customWeight = depthWeight * normalWeight\n\n");
}

// -----------------------------------------------------------------------------
//  Step 4 — Weight each radiance tap by its W.
// -----------------------------------------------------------------------------
//  Simplified example with concrete numbers (4 radiance values from the
//  4 taps, scaled by their W):
//
//    radiance00 = radiance[origin+(0,0)] * W.w = radiance_TL * 0.95
//    radiance10 = radiance[origin+(1,0)] * W.z = radiance_BL * 0.70
//    radiance01 = radiance[origin+(0,1)] * W.x = radiance_TR * 0.90
//    radiance11 = radiance[origin+(1,1)] * W.y = radiance_BR * 0.80
//
//  The reservoir W is the unbiased contribution weight -- unconverged
//  reservoirs are automatically de-emphasised.
// -----------------------------------------------------------------------------
static void demo_step_4()
{
    std::printf("[4] Weight each radiance tap by its W\n");
    std::printf("    radiance00 = radiance[origin + (0,0)] * W.w;  // bilinear ordering\n");
    std::printf("    radiance10 = radiance[origin + (1,0)] * W.z;\n");
    std::printf("    radiance01 = radiance[origin + (0,1)] * W.x;\n");
    std::printf("    radiance11 = radiance[origin + (1,1)] * W.y;\n\n");
}

// -----------------------------------------------------------------------------
//  Step 5 — Apply custom bilinear weights.
// -----------------------------------------------------------------------------
//  Simplified example:
//
//    bilinearWeights = GetBilinearCustomWeights(b, customWeights)
//                    = [0.36*0.8143, 0.24*0.9512, 0.24*0.1839, 0.16*0.9512]
//                    = [0.2931, 0.2283, 0.0441, 0.1522]
//    radiance = ApplyBilinearCustomWeights(r00, r10, r01, r11, w)
//             = w.x*r00 + w.y*r10 + w.z*r01 + w.w*r11
// -----------------------------------------------------------------------------
static void demo_step_5()
{
    std::printf("[5] Apply custom bilinear weights\n");
    std::printf("    float4 bilinearWeights = GetBilinearCustomWeights(b, customWeights);\n");
    std::printf("    float4 radiance = ApplyBilinearCustomWeights(r00, r10, r01, r11, w);\n\n");
}

// -----------------------------------------------------------------------------
//  The 2 denoiser modes
// -----------------------------------------------------------------------------
static void demo_2_modes()
{
    std::printf("[2-modes] The 2 denoiser modes (selected by `#define` at compile time)\n");
    std::printf("    Mode        |  #define                 |  outputs\n");
    std::printf("    ------------|--------------------------|------------------------------\n");
    std::printf("    Custom      |  OUTPUT_SH=1             |  RGBA32UI packed SH0+SH1,\n");
    std::printf("               |                          |    R8UNORM variance\n");
    std::printf("    NRD         |  OUTPUT_RAYDIRECTION=1   |  RGBA16F radiance,\n");
    std::printf("               |                          |    R32UI ray dir\n");
    std::printf("    None        |  (neither)               |  RGBA16F radiance\n\n");
    std::printf("    Custom: project radiance*dir to 2-band SH, blend the 4 SH samples,\n");
    std::printf("            pack to RGBA32UI, write variance = square(1 - saturate(M/500)).\n");
    std::printf("    NRD: write linear radiance + ray dir so NRD ReBLUR can reproject.\n\n");
}

// -----------------------------------------------------------------------------
//  The FullScreenPosition rotation
// -----------------------------------------------------------------------------
static void demo_fullscreen_position()
{
    std::printf("[3-rotation] The FullScreenPosition rotation (lives in reservoir.hlsli, used here)\n");
    std::printf("    uint2 FullScreenPosition(uint2 halfScreenPos) {\n");
    std::printf("      static const uint2 offsets[4] = {(1,1),(1,0),(0,0),(0,1)};\n");
    std::printf("      return halfScreenPos * 2 + offsets[SceneCB.frameIndex % 4];\n");
    std::printf("    }\n");
    std::printf("    => each half-res pixel \"owns\" only ONE corner of the 2x2 quad per frame,\n");
    std::printf("       rotating which corner each frame.\n");
    std::printf("    => after 4 frames, every full-res position has been directly written once.\n");
    std::printf("    => without this rotation, ReBLUR would never converge the off-corner positions.\n\n");
}

// -----------------------------------------------------------------------------
//  Worked example on the CPU -- 2x2 gather with custom weights
// -----------------------------------------------------------------------------
//  We use a scalar `nz` field for the normal z-component (instead of a
//  full float3) because the demo only needs dot(N, N') when both normals
//  are of the form (0, 0, nz). The HLSL handles the full 3-component case.
struct Tap { float depth; float nz; float radiance; };

static float CustomWeight(float fullDepth, float fullNz, const Tap& t)
{
    // depth term:  exp(-|d_full - d_sample|)
    float dw = std::exp(-std::fabs(fullDepth - t.depth));
    // normal term: dot(N=(0,0,fullNz), N'=(0,0,t.nz)) when both have only a z component
    float nw = std::fmax(0.0f, std::fmin(1.0f, fullNz * t.nz));
    return dw * nw;
}

static void print_2x2_example()
{
    std::printf("[4] Worked example -- 2x2 gather with custom weights\n");
    Tap taps[4] = {
        /*tap 0 (TL)*/ { 4.05f, /*nz=*/1.0f, 0.50f },
        /*tap 1 (TR)*/ { 3.95f, /*nz=*/1.0f, 0.80f },
        /*tap 2 (BL)*/ { 5.00f, /*nz=*/0.5f, 0.30f },  // far + bad normal
        /*tap 3 (BR)*/ { 4.10f, /*nz=*/0.9f, 0.60f },
    };
    float W[4] = { 0.9f, 0.8f, 0.7f, 0.95f };            // per-reservoir W
    float bilinearW[4] = { 0.36f, 0.24f, 0.24f, 0.16f }; // geometric bilinear (just an example)

    float fullDepth = 4.0f, fullNz = 1.0f;

    std::printf("    Full-res pixel: depth=%.2f, normal=(0,0,1)  =>  fullNz=1.0\n", fullDepth);
    std::printf("    Bilinear weights (geometric):     [%.2f, %.2f, %.2f, %.2f]\n",
                bilinearW[0], bilinearW[1], bilinearW[2], bilinearW[3]);
    std::printf("    Per-reservoir W:                  [%.2f, %.2f, %.2f, %.2f]\n",
                W[0], W[1], W[2], W[3]);
    std::printf("\n    Per-tap custom weight (depth exp + normal dot):\n");
    float custom[4];
    for (int i = 0; i < 4; ++i) {
        custom[i] = CustomWeight(fullDepth, fullNz, taps[i]);
        std::printf("      tap %d: depth=%.2f nz=%.2f  =>  custom=%.4f\n",
                    i, taps[i].depth, taps[i].nz, custom[i]);
    }

    // Combined weight = bilinearW[i] * custom[i] * W[i], then renorm.
    float weights[4];
    float sum = 0.0f;
    for (int i = 0; i < 4; ++i) {
        weights[i] = bilinearW[i] * custom[i] * W[i];
        sum += weights[i];
    }
    for (int i = 0; i < 4; ++i) weights[i] /= sum;

    std::printf("\n    Combined weights (renormalised):  [%.4f, %.4f, %.4f, %.4f]\n",
                weights[0], weights[1], weights[2], weights[3]);

    float blendedR = 0.0f;
    for (int i = 0; i < 4; ++i) blendedR += weights[i] * W[i] * taps[i].radiance;
    std::printf("    Blended radiance = %.4f\n", blendedR);
    std::printf("    => tap 2 (the far + bad-normal one) is heavily de-weighted by custom weight.\n\n");
}

int main()
{
    print_banner();
    demo_step_1();
    demo_step_2();
    demo_step_3();
    demo_step_4();
    demo_step_5();
    demo_2_modes();
    demo_fullscreen_position();
    print_2x2_example();
    std::printf("[done] Class 6 -- curriculum complete! See classes/06_resolve.md and reference/.\n");
    return 0;
}
