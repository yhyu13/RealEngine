// =============================================================================
//  spatial_resampling.hlsl  --  Class 5: Stages 3 & 4 -- Spatial Resampling
// -----------------------------------------------------------------------------
//  FILE EXTENSION NOTE
//  -------------------
//  The .hlsl suffix marks a shader entry point (compiled by DXC/FXC into
//  a compute shader).  The .hlsli sibling files (e.g. reservoir.hlsli)
//  are include-only headers and are not compiled directly.
//
//  WHAT THIS SHADER DOES
//  ---------------------
//  For every half-res pixel, share its reservoir with random neighbours
//  within a search radius.  After 2 passes, the reservoir has seen
//  M ~= 30 (temporal clamp) * 2 (temporal) * 8 + 5 ~= 43 candidates.
//
//  THE 2 PASSES (constants hard-coded below)
//  ----------------------------------------
//    Pass 0: 8 iterations, search radius 16   (wide initial sharing)
//    Pass 1: 5 iterations, search radius  8   (refine with close neighbours)
//
//  THE 2 DELIBERATE SHORTCUTS
//  --------------------------
//    (1) Drop the jacobian.  The full WRS merge has w = target_pdf / jacobian
//        where the jacobian is the absolute value of the surface-frame
//        transformation between xv (current pixel) and qn (neighbour).
//        The engine omits this divisor (line 91 below).
//    (2) Drop the visibility ray.  The full WRS merge would trace a shadow
//        ray from qn to Rn's sample point to check if it's visible from
//        qn. The engine skips the ray entirely -- the merge happens
//        regardless of occlusion.
//  Both biases are masked by the downstream NRD ReBLUR denoiser; the
//  unbiased GRIS variant is ~3x slower.
//
//  SIMPLIFIED EXAMPLE -- A 4x4 GRID OF FLAT WALLS
//  ----------------------------------------------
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
// =============================================================================

// -- Includes (all resolved through foundation/shaders/ as the HLSL include path)
#include "reservoir.hlsli"             // gives us Sample, Reservoir, FullScreenPosition, TargetFunction
#include "random.hlsli"                // gives us PRNG
#include "importance_sampling.hlsli"   // (unused in this file, but kept for symmetry)

// -----------------------------------------------------------------------------
//  Root constants -- bound by ReSTIRGI::SpatialResampling() in restir_gi.cpp.
//  This shader is dispatched TWICE per frame (once per pass); the pass index
//  is c_spatialPass (0 for pass 0, 1 for pass 1).
// -----------------------------------------------------------------------------
cbuffer CB : register(b1)
{
    uint c_halfDepthNormal;                  // [in]  half-res depth/normal
    uint c_inputReservoirSampleRadiance;     // [in]  previous stage's reservoir
    uint c_inputReservoirRayDirection;       // [in]
    uint c_inputReservoir;                   // [in]  RG16F: M, W
    uint c_outputReservoirSampleRadiance;    // [out] this pass's reservoir
    uint c_outputReservoirRayDirection;      // [out]
    uint c_outputReservoir;                  // [out] RG16F: M, W
    uint c_spatialPass;                      // [in]  0 or 1
};

// -----------------------------------------------------------------------------
//  LoadReservoir -- read a 4-texture reservoir from the previous stage.
//  Reconstructs sumWeight from M * W * TargetFunction(sample.radiance).
// -----------------------------------------------------------------------------
Reservoir LoadReservoir(uint2 pos, float depth, float3 normal)
{
    Texture2D     reservoirSampleRadianceTexture = ResourceDescriptorHeap[c_inputReservoirSampleRadiance];
    Texture2D<uint> reservoirRayDirectionTexture = ResourceDescriptorHeap[c_inputReservoirRayDirection];
    Texture2D     reservoirTexture             = ResourceDescriptorHeap[c_inputReservoir];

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
//  StoreReservoir -- write a 4-texture reservoir. Note: no depth/normal here;
//  the spatial pass doesn't need to update the depth/normal (they only matter
//  for the temporal pass's reprojection check).
// -----------------------------------------------------------------------------
void StoreReservoir(uint2 pos, Reservoir R)
{
    RWTexture2D<float4> reservoirSampleRadianceTexture = ResourceDescriptorHeap[c_outputReservoirSampleRadiance];
    RWTexture2D<uint>   reservoirRayDirectionTexture   = ResourceDescriptorHeap[c_outputReservoirRayDirection];
    RWTexture2D<float2> reservoirTexture               = ResourceDescriptorHeap[c_outputReservoir];

    reservoirSampleRadianceTexture[pos] = float4(R.sample.radiance, R.sample.hitT);
    reservoirRayDirectionTexture[pos]   = R.sample.rayDirection;
    reservoirTexture[pos]               = float2(R.M, R.W);
}

// -----------------------------------------------------------------------------
//  main -- the compute kernel.
//  Each thread handles one half-res pixel. Dispatched with [numthreads(8,8,1)]
//  TWICE per frame (pass 0 and pass 1).
// -----------------------------------------------------------------------------
[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    uint2 pos = dispatchThreadID.xy;

    Texture2D<uint2> halfDepthNormalTexture = ResourceDescriptorHeap[c_halfDepthNormal];

    float  depth       = asfloat(halfDepthNormalTexture[pos].x);
    float3 normal      = DecodeNormal16x2(halfDepthNormalTexture[pos].y);
    float  linearDepth = GetLinearDepth(depth);

    if (depth == 0.0)
    {
        // -- Dead pixel; write a zeroed reservoir and exit.
        StoreReservoir(pos, (Reservoir)0);
        return;
    }

    uint2 halfScreenSize = (SceneCB.renderSize + 1) / 2;
    PRNG  rng = PRNG::Create(pos, halfScreenSize);

    // -- Load the input reservoir (this is Rs -- the "self" reservoir).
    Reservoir Rs = LoadReservoir(pos, depth, normal);
    float3 worldPos = GetWorldPosition(FullScreenPosition(pos), depth);

    // -- Pass constants. Pass 0 is wider and more iterations; pass 1 refines.
    const uint  maxIterations = c_spatialPass == 0 ? 8 : 5;
    const float searchRadius  = c_spatialPass == 0 ? 16.0 : 8.0;

    // -- selected_target_p tracks the target function of the LAST sample
    //    that was accepted. We need it at the end to renormalise W.
    float selected_target_p = TargetFunction(Rs.sample.radiance);

    // =========================================================================
    //  THE NEIGHBOUR-MERGE LOOP
    // =========================================================================
    //  For each of maxIterations neighbours:
    //    1. Sample a random offset in [-searchRadius, +searchRadius]^2.
    //    2. Clamp the result to the half-res screen bounds.
    //    3. Read the neighbour's depth and normal.
    //    4. Reject if too far in world space OR wrong-facing.
    //    5. Load the neighbour's reservoir Rn.
    //    6. Compute the WRS target_pdf -- the engine drops the jacobian here.
    //    7. Merge Rn into Rs via WRS.
    //    8. If accepted, remember the target_pdf for the final W renormalisation.
    //
    //  Simplified example (pass 0, iteration k=2):
    //    rng.RandomFloat2() = (0.41, 0.78)            -- 2D blue noise
    //    offset              = 16 * (0.41, 0.78) * 2 - 16 = (-2.88, 8.96)
    //    qn                  = clamp(pos + (-2.88, 8.96), 0, halfScreenSize)
    //    worldPos_qn         = some position, possibly rejected by the tests
    //    target_p            = TargetFunction(Rn.sample.radiance) -- / jacobian omitted
    //    Rs.Merge(Rn, target_p, rng.RandomFloat())
    // =========================================================================
    [unroll]
    for (uint i = 0; i < maxIterations; ++i)
    {
        // -- 1+2: random neighbour position, clamped to screen
        uint2 qn = clamp(pos + searchRadius * (rng.RandomFloat2() * 2.0 - 1.0), 0, halfScreenSize);

        // -- 3: read the neighbour's depth + normal for the rejection tests
        float  depth_qn   = asfloat(halfDepthNormalTexture[qn].x);
        float3 normal_qn  = DecodeNormal16x2(halfDepthNormalTexture[qn].y);
        float3 worldPos_qn = GetWorldPosition(FullScreenPosition(qn), depth_qn);

        // -- 4: REJECT if too far in world space OR wrong-facing.
        //   The 0.05*linearDepth threshold is more permissive than the
        //   temporal pass's 0.1*linearDepth, because we want to admit
        //   more neighbours (the spatial pass is cheap; over-admission
        //   is OK because the custom-weight math will de-weight the
        //   bad ones).
        if (length(worldPos - worldPos_qn) > 0.05 * linearDepth ||
            saturate(dot(normal, normal_qn)) < 0.9)
        {
            continue;   // try the next neighbour
        }

        // -- 5: load the neighbour's reservoir
        Reservoir Rn = LoadReservoir(qn, depth_qn, normal_qn);

        // -- 6: compute the WRS target function for the merge.
        //   >>> SHORTCUT (1): we do NOT divide by the jacobian. <<<
        //   The full WRS formula is w = target_pdf / jacobian; the
        //   engine omits the /jacobian here (see the comment in the
        //   original HLSL). This biases the resampler slightly when
        //   neighbour surface frames differ from xv.
        float target_p = TargetFunction(Rn.sample.radiance);// / jacobian;

        // -- >>> SHORTCUT (2): we do NOT trace a shadow ray. <<<
        //   The full WRS formula would check if Rn's sample point is
        //   visible from qn. We skip that -- the merge happens regardless
        //   of occlusion. This means GI can leak through thin walls,
        //   which the downstream NRD ReBLUR denoiser masks.
        //if Rn's sample point is not visible to xv at q , target_p = 0

        // -- 7: do the WRS merge (the 4-line Update under the hood)
        if (Rs.Merge(Rn, target_p, rng.RandomFloat()))
        {
            // -- 8: the merge accepted Rn's sample; remember the
            //   target_pdf so we can renormalise W at the end.
            selected_target_p = target_p;
        }
    }

    // -- Final W renormalisation, using the LAST accepted target_pdf.
    //   (If no neighbour was accepted, selected_target_p stays as
    //   TargetFunction(Rs.sample.radiance) from the initialiser above.)
    Rs.W = Rs.sumWeight / max(0.00001, Rs.M * selected_target_p);
    //Rs.W = min(Rs.W, 10.0);   // (optional) clamp to prevent blow-ups

    StoreReservoir(pos, Rs);
}
