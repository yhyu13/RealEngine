// =============================================================================
//  temporal_resampling.hlsl  --  Class 4: Stage 2 -- Temporal Resampling
// -----------------------------------------------------------------------------
//  FILE EXTENSION NOTE
//  -------------------
//  The .hlsl suffix marks a shader entry point (compiled by DXC/FXC into
//  a compute shader).  The .hlsli sibling files (e.g. reservoir.hlsli)
//  are include-only headers and are not compiled directly.
//
//  WHAT THIS SHADER DOES
//  ---------------------
//  Combine the new 1-sample candidate (from initial_sampling) with the
//  reprojected previous-frame reservoir. After this stage, every half-res
//  pixel has a reservoir with M ~= 2 candidates.
//
//  THE 4 STEPS (in order)
//  ----------------------
//    1. Decide if the history is valid (2 checks: distance + normal).
//    2. If valid, load the reprojected history reservoir.
//    3. Update the reservoir with the current-frame candidate (WRS).
//    4. Clamp M to 30 and store back to history slot 1.
//
//  SIMPLIFIED EXAMPLE -- A STATIC PIXEL FOR 3 FRAMES
//  -------------------------------------------------
//  Pixel P is a flat white wall, viewed from a static camera. The
//  candidate radiance is (0.9, 0.9, 0.9) with weight 0.5 every frame.
//
//    Frame 1 (initialFrame = true):
//      R = { sumWeight=0,  M=0,  W=0,  sample=(0,0,0) }
//      step 3: R.Update(cand, 0.5, rand=0.3)
//                acceptance = 0.5 / 0.5 = 1.0    ->  0.3 < 1.0  -> take cand
//      step 4: R.W = 0.5 / (1.0 * 0.9) = 0.556,  M = min(1.0, 30) = 1.0
//      store R to history[1]
//
//    Frame 2 (initialFrame = false, history was just stored):
//      step 1: history-validity checks:
//                |worldPos - prevWorldPos| = 0      (static camera)
//                dot(normal, prevNormal) = 1.0     (static surface)
//                invalid = c_bHistoryInvalid = false
//                => history is valid
//      step 2: load history[0] (which was last frame's output)
//      step 3: R.Update(cand, 0.5, rand=0.6)
//                acceptance = 0.5 / 1.0 = 0.5   ->  0.6 NOT < 0.5  -> keep old
//      step 4: R.W = 1.0 / (2.0 * 0.9) = 0.556,  M = 2.0
//
//    After enough frames, M saturates at 30 (the clamp).
// =============================================================================

// -- Includes (all resolved through foundation/shaders/ as the HLSL include path)
#include "reservoir.hlsli"   // gives us Sample, Reservoir, FullScreenPosition, TargetFunction
#include "random.hlsli"      // gives us PRNG

// -----------------------------------------------------------------------------
//  Root constants -- bound by ReSTIRGI::TemporalResampling() in restir_gi.cpp.
//  4 "history" textures and 4 "output" textures, plus the 2 history-validity
//  helpers (candidateRadiance/candidateRayDirection from the previous stage,
//  and bHistoryInvalid from C++ which is true on frame 0).
// -----------------------------------------------------------------------------
cbuffer CB : register(b1)
{
    uint c_halfDepthNormal;                  // [in]  half-res depth/normal
    uint c_velocity;                         // [in]  per-pixel motion vector
    uint c_candidateRadiance;                // [in]  from initial_sampling
    uint c_candidateRayDirection;            // [in]  from initial_sampling
    uint c_historyReservoirDepthNormal;      // [in]  history slot 0
    uint c_historyReservoirSampleRadiance;   // [in]  history slot 0
    uint c_historyReservoirRayDirection;     // [in]  history slot 0
    uint c_historyReservoir;                 // [in]  history slot 0 (RG16F: M, W)
    uint c_outputReservoirDepthNormal;       // [out] history slot 1
    uint c_outputReservoirSampleRadiance;    // [out] history slot 1
    uint c_outputReservoirRayDirection;      // [out] history slot 1
    uint c_outputReservoir;                  // [out] history slot 1
    uint c_bHistoryInvalid;                  // [in]  true on the first frame
};

// -----------------------------------------------------------------------------
//  LoadInitialSample -- read the candidate from initial_sampling's output.
// -----------------------------------------------------------------------------
Sample LoadInitialSample(uint2 pos)
{
    Texture2D     candidateRadianceTexture    = ResourceDescriptorHeap[c_candidateRadiance];
    Texture2D<uint> candidateRayDirectionTexture = ResourceDescriptorHeap[c_candidateRayDirection];

    Sample S;
    S.radiance     = candidateRadianceTexture[pos].xyz;   // from outputRadianceUAV
    S.hitT         = candidateRadianceTexture[pos].w;     // also from outputRadianceUAV
    S.rayDirection = candidateRayDirectionTexture[pos];  // from outputRayDirectionUAV

    return S;
}

// -----------------------------------------------------------------------------
//  LoadTemporalReservoir -- read a 4-texture history reservoir.
//  Reconstructs sumWeight from M * W * TargetFunction(sample.radiance).
// -----------------------------------------------------------------------------
Reservoir LoadTemporalReservoir(uint2 pos)
{
    Texture2D     reservoirSampleRadianceTexture = ResourceDescriptorHeap[c_historyReservoirSampleRadiance];
    Texture2D<uint> reservoirRayDirectionTexture = ResourceDescriptorHeap[c_historyReservoirRayDirection];
    Texture2D     reservoirTexture             = ResourceDescriptorHeap[c_historyReservoir];

    Reservoir R;
    R.sample.radiance     = reservoirSampleRadianceTexture[pos].xyz;
    R.sample.hitT         = reservoirSampleRadianceTexture[pos].w;
    R.sample.rayDirection = reservoirRayDirectionTexture[pos];

    R.M         = reservoirTexture[pos].x;
    R.W         = reservoirTexture[pos].y;
    R.sumWeight = R.W * R.M * TargetFunction(R.sample.radiance);

    return R;
}

// -----------------------------------------------------------------------------
//  StoreTemporalReservoir -- write a 4-texture history reservoir.
// -----------------------------------------------------------------------------
void StoreTemporalReservoir(uint2 pos, Reservoir R, float depth, float3 normal)
{
    RWTexture2D<uint2>  reservoirDepthNormalTexture    = ResourceDescriptorHeap[c_outputReservoirDepthNormal];
    RWTexture2D<float4> reservoirSampleRadianceTexture = ResourceDescriptorHeap[c_outputReservoirSampleRadiance];
    RWTexture2D<uint>   reservoirRayDirectionTexture   = ResourceDescriptorHeap[c_outputReservoirRayDirection];
    RWTexture2D<float2> reservoirTexture               = ResourceDescriptorHeap[c_outputReservoir];

    reservoirDepthNormalTexture[pos]    = uint2(asuint(depth), EncodeNormal16x2(normal));
    reservoirSampleRadianceTexture[pos] = float4(R.sample.radiance, R.sample.hitT);
    reservoirRayDirectionTexture[pos]   = R.sample.rayDirection;
    reservoirTexture[pos]               = float2(R.M, R.W);
}

// -----------------------------------------------------------------------------
//  main -- the compute kernel.
//  Each thread handles one half-res pixel. Dispatched with [numthreads(8,8,1)].
// -----------------------------------------------------------------------------
[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    uint2 pos           = dispatchThreadID.xy;
    uint2 fullscreenPos = FullScreenPosition(pos);   // the rotating-corner offset

    Texture2D<uint2> halfDepthNormalTexture = ResourceDescriptorHeap[c_halfDepthNormal];

    float  depth  = asfloat(halfDepthNormalTexture[pos].x);
    float3 normal = DecodeNormal16x2(halfDepthNormalTexture[pos].y);

    // -- Dead pixel? Write a zeroed reservoir and exit.
    if (depth == 0.0)
    {
        StoreTemporalReservoir(pos, (Reservoir)0, depth, normal);
        return;
    }

    uint2 halfScreenSize = (SceneCB.renderSize + 1) / 2;
    PRNG  rng = PRNG::Create(pos, halfScreenSize);

    // -- Load the candidate produced by initial_sampling.
    Sample S = LoadInitialSample(pos);

    float3 worldPos = GetWorldPosition(fullscreenPos, depth);

    // -- Start with an empty reservoir; we'll fill it from the history below.
    Reservoir R = (Reservoir)0;

    // =========================================================================
    //  STEP 1+2 -- Reproject the current pixel into the previous frame, then
    //              apply the 2 history-validity checks. If valid, load the
    //              history reservoir; otherwise start fresh with S.
    // =========================================================================
    Texture2D velocityTexture = ResourceDescriptorHeap[c_velocity];
    float2 velocity = velocityTexture[fullscreenPos].xy;

    // -- Reproject: prevUV = currentUV - velocity * (0.5, -0.5)
    //   The y-flip is because screen-space UVs are y-up but render targets
    //   are y-down. The 0.5 is the half-pixel offset from bilinear sampling.
    float2 prevUV     = GetScreenUV(fullscreenPos, SceneCB.rcpRenderSize) - velocity * float2(0.5, -0.5);
    bool   outOfBound = any(prevUV < 0.0) || any(prevUV > 1.0);

    if (!outOfBound)
    {
        // -- Reprojection is in-bounds; load the history reservoir
        uint2 prevPos     = (uint2)floor(prevUV * SceneCB.renderSize);
        uint2 prevHalfPos = (uint2)floor(prevUV * halfScreenSize);
        R = LoadTemporalReservoir(prevHalfPos);

        // -- And read the history pixel's depth + normal for the validity checks
        Texture2D<uint2> historyReservoirDepthNormal = ResourceDescriptorHeap[c_historyReservoirDepthNormal];
        float  prevDepth  = asfloat(historyReservoirDepthNormal[prevHalfPos].x);
        float3 prevNormal = DecodeNormal16x2(historyReservoirDepthNormal[prevHalfPos].y);

        // -- Unproject the history NDC back to world space, for the distance check
        float4 clipPos     = float4((prevUV * 2.0 - 1.0) * float2(1.0, -1.0), prevDepth, 1.0);
        float4 prevWorldPos = mul(GetCameraCB().mtxPrevViewProjectionInverse, clipPos);
        prevWorldPos.xyz  /= prevWorldPos.w;

        // -- The 2 history-validity checks.
        //   Simplified example: a moving car drives past.
        //     worldPos    = (1.0, 0.0, 0.0)
        //     prevWorldPos= (0.0, 0.0, 0.0)
        //     length(...) = 1.0, GetLinearDepth(depth) = 5.0
        //     threshold   = 0.1 * 5.0 = 0.5
        //     1.0 > 0.5  ->  invalid = true
        bool invalid = c_bHistoryInvalid;
        invalid |= length(worldPos - prevWorldPos.xyz) > 0.1 * GetLinearDepth(depth);
        invalid |= saturate(dot(normal, prevNormal)) < 0.8;

        if (invalid)
        {
            // -- History is not valid for THIS pixel. Discard it and start
            //    fresh with the current candidate. We do NOT call Update here;
            //    the WRS Update happens in step 3 below.
            R.sample = S;
            R.sumWeight = R.M = 0;
        }
    }

    // =========================================================================
    //  STEP 3 -- The 4-line WRS update with the current candidate.
    // =========================================================================
    //  target_p_q  = TargetFunction(S.radiance)         // luminance
    //  p_q         = 1 / (2 * pi)                        // hemisphere uniform
    //  w           = target_p_q / p_q                    // paper says divide,
    //                                                   // engine drops p_q
    //  R.Update(S, w, rng.RandomFloat())
    //  R.W = R.sumWeight / max(eps, R.M * TargetFunction(R.sample.radiance))
    //
    //  Simplified example: M=2, sumWeight=1.0, S.radiance=(0.9,0.9,0.9), rand=0.3
    //    target_p_q  = Luminance((0.9,0.9,0.9)) = 0.9
    //    p_q         = 1/(2*pi) = 0.159
    //    w           = 0.9  (engine drops p_q)
    //    R.Update(S, 0.9, 0.3):
    //      sumWeight  = 1.0 + 0.9 = 1.9
    //      M          = 2.0 + 1.0 = 3.0
    //      acceptance = 0.9 / 1.9 = 0.474
    //      0.3 < 0.474  ->  take S
    //    R.W = 1.9 / (3.0 * 0.9) = 0.704
    // =========================================================================
    float target_p_q = TargetFunction(S.radiance);
    float p_q        = 1.0 / (2.0 * M_PI);
    float w          = target_p_q /*/ p_q*/;   // engine drops p_q division per the paper

    R.Update(S, w, rng.RandomFloat());
    R.W = R.sumWeight / max(0.00001, R.M * TargetFunction(R.sample.radiance));

    // =========================================================================
    //  STEP 4 -- Clamp M to 30, then store.
    // =========================================================================
    //  Why 30?  Without the clamp, a static pixel would accumulate M
    //  without bound, and the renormalised W = sumWeight / (M * target)
    //  would drift to 0. The clamp bounds the contribution-weight variance
    //  and keeps the math stable.  See classes/04_temporal_resampling.md
    //  for the 60-frame worked example.
    // =========================================================================
    R.M = min(R.M, 30.0);

    StoreTemporalReservoir(pos, R, depth, normal);
}
