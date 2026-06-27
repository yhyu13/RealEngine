// =============================================================================
//  Class 3 — Stage 1: Initial Sampling
// =============================================================================
//
//  GOAL OF THIS CLASS
//  ------------------
//  After ~1 hour, you should be able to *read initial_sampling.hlsl
//  top-to-bottom*, explain each of its 6 numbered steps, and predict what
//  the output textures contain.
//
//  WHAT THIS BINARY DOES
//  ---------------------
//  Walks through the 6 steps in shaders/initial_sampling.hlsl and prints
//  the math for each. The HLSL itself is the source of truth; this main
//  is the "human-readable walkthrough" you read before opening the HLSL.
//
//  THE 6 STEPS (one block per step)
//  --------------------------------
//    1. Read half-res G-buffer (depth + normal, packed in RG32UI).
//    2. Pick a uniform-hemisphere direction (STBN noise + paper's choice).
//    3. Trace the primary indirect ray (inline RayQuery).
//    4. On hit: trace a shadow ray toward the sun.
//    5. Approximate the 2nd bounce via "history irradiance" reprojection.
//    6. On miss: sample the sky cube.
//
//  SIMPLIFIED EXAMPLE — ONE PIXEL THROUGH THE 6 STEPS
//  --------------------------------------------------
//  Imagine a single half-res pixel at (32, 18) on a 64x36 G-buffer, at
//  frame 7. The G-buffer says depth=4.0, normal=(0, 1, 0) (a flat floor).
//  We feed (x, y, frame) into a blue-noise table and get back
//  random = (0.31, 0.84). Step 2 then picks a direction uniformly in the
//  hemisphere around the floor's normal. We trace that ray, find a wall
//  hit, fire a shadow ray at the sun, find the wall in shadow, and the
//  final radiance is (0, 0, 0) -- black. We write (0, 0, 0, 8.3) to
//  outputRadiance and EncodeNormal16x2(direction) to outputRayDirection.
//
// =============================================================================

#include <cstdio>
#include <cmath>

static void print_banner()
{
    std::printf("=============================================================\n");
    std::printf("  Class 3 -- Stage 1: Initial Sampling\n");
    std::printf("=============================================================\n\n");
}

// -----------------------------------------------------------------------------
//  Step 1 — Read the half-res G-buffer.
// -----------------------------------------------------------------------------
//  The G-buffer at half resolution (480x270 for a 960x540 final image) is
//  packed as RG32UI: .x = asuint(depth), .y = encoded normal.
//
//  Simplified example with concrete numbers:
//    pixel (32, 18), halfDepthNormalTexture[32,18] = uint2(0x40800000, 0x3F800000)
//    .x = 0x40800000  -> asfloat = 4.0
//    .y = 0x3F800000  -> DecodeNormal16x2 = (0, 1, 0)  (an up-pointing normal)
//    depth == 0.0  =>  dead pixel (sky), write 0 and return.
// -----------------------------------------------------------------------------
static void demo_step_1()
{
    std::printf("[1] Read half-res G-buffer (halfDepthNormal, RG32UI)\n");
    std::printf("    depth  = asfloat(packed.x)\n");
    std::printf("    normal = DecodeNormal16x2(packed.y)\n");
    std::printf("    if (depth == 0.0) write 0 and return  (skip dead pixels)\n\n");
}

// -----------------------------------------------------------------------------
//  Step 2 — Pick a uniform-hemisphere direction.
// -----------------------------------------------------------------------------
//  Why "uniform" and not "cosine-weighted"? The ReSTIR paper uses uniform
//  sampling and lets the target function (which is luminance of the radiance)
//  carry the cosine term. This keeps the proposal distribution simple: a
//  flat 1/(2*pi) over the hemisphere. The renormalisation W = sumWeight /
//  (M * p_hat) at the end of each pass cancels the missing 1/cosine.
//
//  Simplified example with concrete numbers:
//    random = (0.31, 0.84)            -- from blue-noise table at (32, 18, 7)
//    direction = SampleUniformHemisphere((0.31, 0.84), (0, 1, 0))
//              = normalize( 0.557*X + 0.882*Z + 0.0*Y )
//              = ( 0.534, 0.000, 0.846 )   (some up-and-to-the-right direction)
//    pdf = 1 / (2 * pi) = 0.159155
// -----------------------------------------------------------------------------
static void demo_step_2()
{
    constexpr float TWO_PI = 6.2831853f;
    std::printf("[2] Pick a uniform-hemisphere direction\n");
    std::printf("    worldPos  = GetWorldPosition(FullScreenPosition(id), depth)\n");
    std::printf("    random    = GetVec2STBN(id, SceneCB.frameIndex)  // blue noise\n");
    std::printf("    direction = SampleUniformHemisphere(random, N)\n");
    std::printf("    pdf       = 1.0 / (2.0 * PI) = %.6f\n", 1.0f / TWO_PI);
    std::printf("    => uniform (not cosine-weighted) matches the ReSTIR-GI paper:\n");
    std::printf("       the cosine term lives inside the target function.\n\n");
}

// -----------------------------------------------------------------------------
//  Step 3 — Trace the primary indirect ray.
// -----------------------------------------------------------------------------
//  The engine uses inline RayQuery (DX12 / Metal / Vulkan). We don't have a
//  GPU here, so this is just a printout of the parameters and the two
//  control-flow paths (hit vs miss).
//
//  Simplified example with concrete numbers:
//    ray.Origin    = (0.0, 0.0, 0.0) + (0, 1, 0)*0.01 = (0.0, 0.01, 0.0)
//    ray.Direction = (0.534, 0.000, 0.846)
//    ray.TMin      = 1e-5
//    ray.TMax      = 1000.0
//    cone          = rt::RayCone::FromGBuffer(GetLinearDepth(4.0)) -- width 0
//    hit?          -> (let's say) ray hits a wall at t=8.3, normal (0, 0, -1)
// -----------------------------------------------------------------------------
static void demo_step_3()
{
    std::printf("[3] Trace the primary indirect ray (inline RayQuery via rt::TraceRay)\n");
    std::printf("    ray.Origin    = worldPos + N * 0.01   // push off the surface\n");
    std::printf("    ray.Direction = direction\n");
    std::printf("    cone = rt::RayCone::FromGBuffer(GetLinearDepth(depth))\n\n");
}

// -----------------------------------------------------------------------------
//  Step 4 — On hit: trace a shadow ray toward the sun.
// -----------------------------------------------------------------------------
//  Simplified example with concrete numbers:
//    material.diffuse    = (0.8, 0.8, 0.8)   (the wall is white)
//    material.specular   = (0.0, 0.0, 0.0)   (no specular)
//    material.emissive   = (0.0, 0.0, 0.0)
//    material.roughness  = 0.5
//    material.worldNormal = (0, 0, -1)
//
//    sunRay.Direction   = SceneCB.lightDir  -- e.g. (0.4, 0.8, 0.3) normalized
//    sunRay.Origin      = hitInfo.position + material.worldNormal * 0.01
//                       = (4.5, 1.5, 7.0) + (0, 0, -0.01) = (4.5, 1.5, 6.99)
//    visibility         = rt::TraceVisibilityRay(sunRay) -> 1.0 (lit) or 0.0 (shadowed)
//
//    roughness           = lerp(0.5, 1.0, 0.5) = 0.75   -- reduce fireflies
//    brdf                = DefaultBRDF(L, -V, N, diffuse, specular, roughness)
//    direct_lighting     = brdf * visibility * sunColor * saturate(dot(N, L))
// -----------------------------------------------------------------------------
static void demo_step_4()
{
    std::printf("[4] On a hit: trace a shadow ray toward the sun\n");
    std::printf("    visibility = rt::TraceVisibilityRay(sunRay) ? 1.0 : 0.0\n");
    std::printf("    roughness  = lerp(material.roughness, 1.0, 0.5)   // reduce fireflies\n");
    std::printf("    brdf       = DefaultBRDF(L, -V, N, diffuse, specular, roughness)\n");
    std::printf("    direct     = brdf * visibility * sunColor * saturate(dot(N, L))\n\n");
}

// -----------------------------------------------------------------------------
//  Step 5 — Approximate the 2nd bounce via "history irradiance".
// -----------------------------------------------------------------------------
//  This is the engine's "infinite bounces for free" trick: instead of
//  tracing a 2nd indirect ray (expensive), we reproject the 1st-bounce hit
//  point into the previous frame, sample the *denoised* resolved output,
//  and multiply by the hit material's albedo.
//
//  Simplified example with concrete numbers:
//    prevClipPos     = mtxPrevViewProjection * (4.5, 1.5, 7.0, 1.0)
//                    = ( 0.43, 0.10, 1.05, 1.0)   (post-projection)
//    prevUV          = (0.43, 0.10) * 0.5 + 0.5 = (0.715, 0.550)
//    prevLinearDepth = sample(prevDepth, (0.715, 0.550)).x
//    linearDepthHit  = 8.3
//    if |prevLinearDepth - 8.3| < 0.05  -> OK, reprojection succeeded
//    else                                  -> return 0  (//todo: world radiance cache)
//
//    irradiance      = sample(historyIrradiance, prevUV) = (0.3, 0.3, 0.3)
//    indirect        = irradiance * material.diffuse
//                    = (0.3, 0.3, 0.3) * (0.8, 0.8, 0.8)
//                    = (0.24, 0.24, 0.24)
//
//    radiance        = material.emissive + direct_lighting + indirect_lighting
//                    = (0, 0, 0) + (0, 0, 0) + (0.24, 0.24, 0.24)   (if shadowed)
//                    = (0.24, 0.24, 0.24)
// -----------------------------------------------------------------------------
static void demo_step_5()
{
    std::printf("[5] Approximate the 2nd bounce via \"history irradiance\"\n");
    std::printf("    GetIndirectDiffuseLighting(hitInfo.position, material)\n");
    std::printf("    => reprojects the hit point into the PREVIOUS frame, samples the\n");
    std::printf("       denoised resolved output (NRD or Custom), multiplies by albedo.\n");
    std::printf("    => this is the engine's \"infinite bounces for free\" trick.\n");
    std::printf("    => if reprojection fails (off-screen / depth mismatch) returns 0.\n");
    std::printf("    radiance = emissive + direct + indirect\n\n");
}

// -----------------------------------------------------------------------------
//  Step 6 — On a miss: sample the sky cube.
// -----------------------------------------------------------------------------
//  Simplified example with concrete numbers:
//    direction = (0.534, 0.000, 0.846)   (from step 2)
//    skyColour = skyCube.SampleLevel(linearSampler, direction, 0).xyz
//               = (0.50, 0.70, 1.00)    (a blue sky in that direction)
//    radiance  = (0.50, 0.70, 1.00)
//    hitNormal = -direction = (-0.534, 0.000, -0.846)
// -----------------------------------------------------------------------------
static void demo_step_6()
{
    std::printf("[6] On a miss: sample the sky cube\n");
    std::printf("    radiance = skyCube.SampleLevel(linearSampler, direction, 0).xyz\n");
    std::printf("    hitNormal = -direction\n\n");
}

// -----------------------------------------------------------------------------
//  Outputs — what the stage produces.
// -----------------------------------------------------------------------------
//  Simplified example with concrete numbers (a real write of one half-res
//  pixel after the 6 steps):
//
//    outputRadiance[32, 18]     = float4(0.24, 0.24, 0.24, 8.3)
//       .xyz = radiance = (0.24, 0.24, 0.24)   (the 2nd-bounce indirect)
//       .w   = hitT      = 8.3                  (for the next stage)
//
//    outputRayDirection[32, 18] = EncodeNormal16x2((0.534, 0.000, 0.846))
//                                = some 32-bit packed value
//                                  (the temporal stage unpacks this)
//
//  These two textures are the INPUTS to the temporal resampling pass.
// -----------------------------------------------------------------------------
static void demo_outputs()
{
    std::printf("[outputs] two half-res textures\n");
    std::printf("    outputRadiance      RGBA16F  xyz=radiance, w=hitT\n");
    std::printf("    outputRayDirection  R32UI    octahedral-encoded 16-bit direction\n\n");
}

int main()
{
    print_banner();
    demo_step_1();
    demo_step_2();
    demo_step_3();
    demo_step_4();
    demo_step_5();
    demo_step_6();
    demo_outputs();
    std::printf("[done] Class 3 -- read classes/03_initial_sampling.md to continue.\n");
    return 0;
}
