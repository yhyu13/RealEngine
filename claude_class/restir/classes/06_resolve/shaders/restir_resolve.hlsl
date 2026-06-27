// =============================================================================
//  restir_resolve.hlsl  --  Class 6: Stage 5 -- Resolve + Denoiser Handoff
// -----------------------------------------------------------------------------
//  FILE EXTENSION NOTE
//  -------------------
//  The .hlsl suffix marks a shader entry point (compiled by DXC/FXC into
//  a compute shader).  The .hlsli sibling files (e.g. reservoir.hlsli,
//  recurrent_blur/sh.hlsli) are include-only headers.
//
//  COMPILE-TIME #defines
//  ---------------------
//  This shader is compiled THREE TIMES (one per denoiser mode), with
//  different #defines from C++ (see ReSTIRGI::Resolve() in restir_gi.cpp):
//
//    Mode        #define                 Outputs
//    ----------- ----------------------  ----------------------------------
//    Custom      OUTPUT_SH=1             RGBA32UI packed SH0+SH1, R8UNORM variance
//    NRD         OUTPUT_RAYDIRECTION=1   RGBA16F radiance, R32UI ray direction
//    None        (neither)               RGBA16F radiance
//
//  WHAT THIS SHADER DOES
//  ---------------------
//  For every FULL-RES pixel, gather the 2x2 half-res reservoirs that
//  cover it, weight them by depth + normal similarity, then either
//  project to SH (Custom denoiser) or write linear radiance (NRD).
//
//  THE 5 STEPS (in order)
//  ----------------------
//    1. Identify the 2x2 half-res reservoir quad (Bilinear filter).
//    2. Gather all 4 reservoirs with one 4-tap fetch (GatherRed/Green).
//    3. Compute custom depth + normal weights (exp(-|d|) * dot(N,N')).
//    4. Weight each radiance tap by its W.
//    5. Apply custom bilinear weights and write to output.
//
//  SIMPLIFIED EXAMPLE -- ONE FULL-RES PIXEL
//  ----------------------------------------
//  Full-res pixel at (1014, 526). Half-res screen 960x540.
//
//  4 taps gathered at the 2x2 quad (half-res origin (507, 263)):
//    tap 0 (TL):  depth=4.05,  nz=1.0,  radiance=0.50,  W=0.90
//    tap 1 (TR):  depth=3.95,  nz=1.0,  radiance=0.80,  W=0.80
//    tap 2 (BL):  depth=5.00,  nz=0.5,  radiance=0.30,  W=0.70
//    tap 3 (BR):  depth=4.10,  nz=0.9,  radiance=0.60,  W=0.95
//
//  Full-res pixel: depth=4.0, normal=(0,0,1), so nz=1.0.
//  Geometric bilinear weights for a centred UV: [0.36, 0.24, 0.24, 0.16].
//
//  Per-tap custom weight = exp(-|d_d|) * dot(N, N'):
//    tap 0: exp(-0.05) * 1.0 = 0.9512
//    tap 1: exp(-0.05) * 1.0 = 0.9512
//    tap 2: exp(-1.00) * 0.5 = 0.1839
//    tap 3: exp(-0.10) * 0.9 = 0.8130
//
//  Combined weight = bilinearW * customW * W, then renorm to sum to 1:
//    raw = [0.3082, 0.1826, 0.0309, 0.1236], sum = 0.6453
//    normed = [0.4776, 0.2830, 0.0479, 0.1915]
//
//  Final radiance = 0.4776*0.90*0.50 + 0.2830*0.80*0.80 + 0.0479*0.70*0.30
//                 + 0.1915*0.95*0.60
//                 = 0.5152
//
//  Tap 2 (the far + bad-normal one) is heavily de-weighted (4.8%).
// =============================================================================

// -- Includes (all resolved through foundation/shaders/ as the HLSL include path)
#include "common.hlsli"             // gives us SceneCB, GetScreenUV, DecodeNormal, DecodeNormal16x2, etc.
#include "bilinear.hlsli"           // gives us Bilinear, GetBilinearFilter, GetBilinearCustomWeights, ApplyBilinearCustomWeights, SH
#include "recurrent_blur/sh.hlsli"  // gives us SH, Project, PackSH (used in the OUTPUT_SH path)

// -----------------------------------------------------------------------------
//  Root constants -- bound by ReSTIRGI::Resolve() in restir_gi.cpp.
//  This shader writes to ONE of 3 different output layouts depending on
//  the #defines; see the C++ side for the conditional texture creation.
// -----------------------------------------------------------------------------
cbuffer CB : register(b1)
{
    uint c_reservoirTexture;          // [in]  RG16F: M, W (only used when ENABLE_RESTIR=1)
    uint c_radianceTexture;           // [in]  RGBA16F: from the last spatial pass
    uint c_rayDirectionTexture;       // [in]  R32UI: octahedral-encoded direction
    uint c_halfDepthNormal;           // [in]  RG32UI: .x = asuint(depth), .y = encoded normal
    uint c_depthTexture;              // [in]  R32F: full-res linear depth
    uint c_normalTexture;             // [in]  full-res world normal
    uint c_outputTexture;             // [out] RGBA32UI (SH) or RGBA16F (radiance)
    uint c_outputVarianceTexture;     // [out] R8UNORM (only when OUTPUT_SH=1)
    uint c_outputRayDirectionTexture; // [out] R32UI (only when OUTPUT_RAYDIRECTION=1)
};

// -----------------------------------------------------------------------------
//  ComputeCustomWeight -- the custom depth + normal weight.
//
//  Simplified example (one full-res pixel, depth=4.0, nz=1.0):
//    customW.x = exp(-|4.0 - 4.10|) * dot(N=(0,0,1), N'=(0,0,0.9)) = 0.9048 * 0.9 = 0.8143
//    customW.y = exp(-|4.0 - 3.95|) * 1.0                            = 0.9512
//    customW.z = exp(-|4.0 - 5.00|) * 0.5                            = 0.3679 * 0.5 = 0.1839
//    customW.w = exp(-|4.0 - 4.05|) * 1.0                            = 0.9512
//
//  The exponential sharply penalises surfaces at different depths; the
//  dot product penalises surfaces facing different ways.  Without this
//  weight, the bilinear gather would smear radiance across depth/normal
//  discontinuities (e.g. a wall in front of the camera would bleed onto
//  a far wall behind it).
// -----------------------------------------------------------------------------
float ComputeCustomWeight(float depth, float3 normal, float sampleDepth, float3 sampleNormal)
{
    float linearDepth      = GetLinearDepth(depth);
    float linearSampleDepth = GetLinearDepth(sampleDepth);
    float depthWeight      = exp(-abs(linearDepth - linearSampleDepth));

    float normalWeight     = saturate(dot(normal, sampleNormal));

    return depthWeight * normalWeight;
}

// -----------------------------------------------------------------------------
//  main -- the compute kernel.
//  Each thread handles one FULL-RES pixel. Dispatched with [numthreads(8,8,1)].
// -----------------------------------------------------------------------------
[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    // -- Bind the inputs / outputs from the descriptor heap
    Texture2D        radianceTexture      = ResourceDescriptorHeap[c_radianceTexture];
    Texture2D<uint>  rayDirectionTexture  = ResourceDescriptorHeap[c_rayDirectionTexture];
#if ENABLE_RESTIR
    Texture2D        reservoirTexture     = ResourceDescriptorHeap[c_reservoirTexture];
#endif
    Texture2D<uint2> halfDepthNormal      = ResourceDescriptorHeap[c_halfDepthNormal];
    Texture2D<float> depthTexture         = ResourceDescriptorHeap[c_depthTexture];
    Texture2D        normalTexture        = ResourceDescriptorHeap[c_normalTexture];
#if OUTPUT_SH
    RWTexture2D<uint4> outputTexture        = ResourceDescriptorHeap[c_outputTexture];
    RWTexture2D<float> outputVarianceTexture = ResourceDescriptorHeap[c_outputVarianceTexture];
#else
    RWTexture2D<float4> outputTexture      = ResourceDescriptorHeap[c_outputTexture];
#endif

    uint2 pos = dispatchThreadID.xy;
    float2 uv = GetScreenUV(pos, SceneCB.rcpRenderSize);

    float  depth = depthTexture[pos];
    float3 N     = DecodeNormal(normalTexture[pos].xyz);

    if (depth == 0.0)
    {
        // -- Dead pixel; write 0 and exit.
        outputTexture[pos] = 0;
        return;
    }

    // =========================================================================
    //  STEP 1 -- Identify the 2x2 half-res reservoir quad.
    // =========================================================================
    //  GetBilinearFilter returns the half-res pixel that is the "top-left"
    //  of the 2x2 quad, plus the 4 bilinear weights. The (origin + 1) shift
    //  puts the gatherUV on the centre of the quad.
    //
    //  Simplified example: full-res (1014, 526), half-res screen (960, 540).
    //    uv              = (0.5286, 0.4861)
    //    b.origin        = (507, 263)
    //    b.weights       = (0.25, 0.50, 0.10, 0.15)  (just an example)
    //    gatherUV        = (508/960, 264/540) = (0.5292, 0.4889)
    //    => the 4 taps in the half-res reservoir texture are at
    //       (507, 263), (508, 263), (507, 264), (508, 264).
    // =========================================================================
    uint2 halfRenderSize = (SceneCB.renderSize + 1) / 2;
    Bilinear bilinearFilter = GetBilinearFilter(uv, halfRenderSize);
    SamplerState pointSampler = SamplerDescriptorHeap[SceneCB.pointClampSampler];

    float2 gatherUV = (bilinearFilter.origin + 1.0) / halfRenderSize;

    // =========================================================================
    //  STEP 2 -- Gather all 4 reservoirs with one 4-tap fetch.
    // =========================================================================
    //  GatherRed / GatherGreen are BW-optimal -- one fetch instead of four.
    //  Simplified example with concrete numbers:
    //    M = reservoir.GatherRed(pointSampler, gatherUV)   = (0.5, 0.3, 0.7, 0.4)
    //    W = reservoir.GatherGreen(pointSampler, gatherUV) = (0.9, 0.8, 0.7, 0.95)
    //    sampleDepth  = halfDepthNormal.GatherRed(pointSampler, gatherUV)
    //                  = (4.10, 3.95, 5.00, 4.05)  (asuint-packed)
    //    sampleNormal = halfDepthNormal.GatherGreen(pointSampler, gatherUV)
    //                  = (0.9, 1.0, 0.5, 1.0)     (encoded normal .z)
    // =========================================================================
#if ENABLE_RESTIR
    float4 M = reservoirTexture.GatherRed(pointSampler, gatherUV);
    float4 W = reservoirTexture.GatherGreen(pointSampler, gatherUV);
#else
    // -- Plain path tracing (no ReSTIR): all weights are 1.0.
    float4 M = 1.0;
    float4 W = 1.0;
#endif

    uint4 sampleDepth  = halfDepthNormal.GatherRed(pointSampler, gatherUV);
    uint4 sampleNormal = halfDepthNormal.GatherGreen(pointSampler, gatherUV);

    // =========================================================================
    //  STEP 3 -- Compute custom depth + normal weights.
    // =========================================================================
    //  The .w, .z, .x, .y ordering below is the standard GatherRed/Green
    //  swizzle order (a 2x2 quad's swizzle pattern is platform-defined
    //  but consistent within a single Gather). The same order is used in
    //  steps 4 and 5 below so the indices line up.
    // =========================================================================
    float4 customWeights;
    customWeights.x = ComputeCustomWeight(depth, N, asfloat(sampleDepth.w), DecodeNormal16x2(sampleNormal.w));
    customWeights.y = ComputeCustomWeight(depth, N, asfloat(sampleDepth.z), DecodeNormal16x2(sampleNormal.z));
    customWeights.z = ComputeCustomWeight(depth, N, asfloat(sampleDepth.x), DecodeNormal16x2(sampleNormal.x));
    customWeights.w = ComputeCustomWeight(depth, N, asfloat(sampleDepth.y), DecodeNormal16x2(sampleNormal.y));

    // =========================================================================
    //  STEP 4 -- Weight each radiance tap by its W.
    // =========================================================================
    //  The reservoir W is the unbiased contribution weight -- unconverged
    //  reservoirs are automatically de-emphasised. The swizzle order
    //  (origin + offset) matches the Gather order from step 2.
    //
    //  Simplified example with concrete numbers (4 radiance values, scaled):
    //    radiance00 = radiance_TL * 0.95
    //    radiance10 = radiance_BL * 0.70
    //    radiance01 = radiance_TR * 0.90
    //    radiance11 = radiance_BR * 0.80
    // =========================================================================
    float4 radiance00 = radianceTexture[int2(bilinearFilter.origin) + int2(0, 0)] * W.w;
    float4 radiance10 = radianceTexture[int2(bilinearFilter.origin) + int2(1, 0)] * W.z;
    float4 radiance01 = radianceTexture[int2(bilinearFilter.origin) + int2(0, 1)] * W.x;
    float4 radiance11 = radianceTexture[int2(bilinearFilter.origin) + int2(1, 1)] * W.y;

    // =========================================================================
    //  STEP 5 -- Apply custom bilinear weights.
    // =========================================================================
    //  GetBilinearCustomWeights combines the geometric bilinear weights
    //  (from GetBilinearFilter) with the custom depth/normal weights
    //  (from step 3). ApplyBilinearCustomWeights does the 4-tap blend.
    //
    //  Simplified example:
    //    bilinearWeights = GetBilinearCustomWeights(b, customWeights)
    //                    = [0.36*0.8143, 0.24*0.9512, 0.24*0.1839, 0.16*0.9512]
    //                    = [0.2931, 0.2283, 0.0441, 0.1522]
    //    radiance = ApplyBilinearCustomWeights(r00, r10, r01, r11, w)
    //             = w.x*r00 + w.y*r10 + w.z*r01 + w.w*r11
    // =========================================================================
    float4 bilinearWeights = GetBilinearCustomWeights(bilinearFilter, customWeights);

    uint4 rayDirection = rayDirectionTexture.GatherRed(pointSampler, gatherUV);
    float3 rayDirection00 = DecodeNormal16x2(rayDirection.w);
    float3 rayDirection10 = DecodeNormal16x2(rayDirection.z);
    float3 rayDirection01 = DecodeNormal16x2(rayDirection.x);
    float3 rayDirection11 = DecodeNormal16x2(rayDirection.y);

    // =========================================================================
    //  DENOISER HANDOFF -- two code paths via #defines.
    // =========================================================================
    //  Custom path: project each radiance/direction pair to 2-band SH, blend
    //               the 4 SH samples, pack to RGBA32UI. Write a variance
    //               estimate = square(1 - saturate(M/500)) for the denoiser.
    //
    //  NRD path:    write the linear radiance as RGBA16F and the ray direction
    //               as R32UI so NRD ReBLUR can reproject them.
    //
    //  None path:   write the linear radiance as RGBA16F only.
    // =========================================================================
#if OUTPUT_SH
    // -- Custom denoiser (2-band SH + variance)
    SH sh00, sh10, sh01, sh11;
    sh00.Project(radiance00.xyz, rayDirection00);
    sh10.Project(radiance10.xyz, rayDirection10);
    sh01.Project(radiance01.xyz, rayDirection01);
    sh11.Project(radiance11.xyz, rayDirection11);

    SH sh = ApplyBilinearCustomWeights(sh00, sh10, sh01, sh11, bilinearWeights);
    outputTexture[pos] = PackSH(sh);

    // -- Variance estimate. M~500 is the "fully converged" reference; the
    //    closer M is to 0, the less we trust the radiance, so the
    //    variance is closer to 1.
    float sampleCount = ApplyBilinearCustomWeights(M.w, M.z, M.x, M.y, bilinearWeights);
    outputVarianceTexture[pos] = square(1.0 - saturate(sampleCount / 500.0));
#else
    // -- NRD or None path: write linear radiance
    float4 radiance = ApplyBilinearCustomWeights(radiance00, radiance10, radiance01, radiance11, bilinearWeights);
    outputTexture[pos] = radiance;
#endif

#if OUTPUT_RAYDIRECTION
    // -- NRD path only: write the (normalised) ray direction so ReBLUR can
    //    reproject history by direction.
    float3 direction = ApplyBilinearCustomWeights(rayDirection00, rayDirection10, rayDirection01, rayDirection11, bilinearWeights);

    RWTexture2D<uint> outputRayDirectionTexture = ResourceDescriptorHeap[c_outputRayDirectionTexture];
    outputRayDirectionTexture[pos] = EncodeNormal16x2(normalize(direction));
#endif
}
