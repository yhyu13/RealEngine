// =============================================================================
//  initial_sampling.hlsl  --  Class 3: Stage 1 -- Initial Sampling
// -----------------------------------------------------------------------------
//  FILE EXTENSION NOTE
//  -------------------
//  The .hlsl suffix marks a shader entry point -- this file is compiled
//  by DXC/FXC into a compute shader (the [numthreads(8,8,1)] + void main()
//  at the bottom).  The sibling .hlsli files (e.g. reservoir.hlsli) are
//  include-only headers and are never compiled on their own.
//
//  WHAT THIS SHADER DOES
//  ---------------------
//  For every half-res pixel, shoot 1 hemisphere ray and return the
//  radiance you would see at the first hit. The result becomes the
//  "candidate" that the temporal stage will try to merge with last
//  frame's reservoir.
//
//  THE 6 NUMBERED STEPS
//  --------------------
//    1. Read half-res G-buffer (depth + normal, packed in RG32UI).
//    2. Pick a uniform-hemisphere direction (STBN noise + paper's choice).
//    3. Trace the primary indirect ray (inline RayQuery).
//    4. On hit: trace a shadow ray toward the sun.
//    5. Approximate the 2nd bounce via "history irradiance" reprojection.
//    6. On miss: sample the sky cube.
//
//  SIMPLIFIED EXAMPLE
//  ------------------
//  Pixel (32, 18) at half-res, frame 7. G-buffer says depth=4.0,
//  normal=(0, 1, 0) (a flat floor). Blue-noise gives random=(0.31, 0.84).
//  Step 2 picks direction = (0.534, 0, 0.846). We trace, hit a wall at
//  t=8.3, normal=(0, 0, -1). The shadow ray is occluded. Step 5
//  reprojects to (0.715, 0.550) and samples the previous frame's
//  irradiance = (0.3, 0.3, 0.3). Final radiance = (0, 0, 0) + (0.24, 0.24, 0.24)
//  = (0.24, 0.24, 0.24), written as (0.24, 0.24, 0.24, 8.3) to outputRadiance.
// =============================================================================

// -- 4 includes, all resolved through foundation/shaders/ (the educational
//    build sets that directory as the HLSL include path).
#include "reservoir.hlsli"        // gives us Sample, Reservoir, FullScreenPosition
#include "ray_trace.hlsli"        // gives us rt::TraceRay, rt::TraceVisibilityRay, rt::MaterialData, rt::RayCone
#include "random.hlsli"           // gives us PRNG, GetVec2STBN
#include "importance_sampling.hlsli"  // gives us SampleUniformHemisphere

// -----------------------------------------------------------------------------
//  Root constants -- bound by ReSTIRGI::InitialSampling() in foundation/cpp/restir_gi.cpp.
//  These are descriptor-heap indices for the 4 half-res textures this shader reads / writes.
// -----------------------------------------------------------------------------
cbuffer CB : register(b0)
{
    uint c_halfDepthNormalTexture;  // [in]  RG32UI: .x = asuint(depth), .y = encoded normal
    uint c_historyIrradiance;       // [in]  R16F denoised output from last frame (for step 5)
    uint c_outputRadianceUAV;       // [out] RGBA16F: .xyz = radiance, .w = hitT
    uint c_outputRayDirection;      // [out] R32UI: octahedral-encoded 16-bit direction
}

// -----------------------------------------------------------------------------
//  GetIndirectDiffuseLighting -- step 5 helper.
//
//  Reprojects the 1st-bounce hit point into the previous frame, samples
//  the denoised output, and multiplies by the hit material's diffuse
//  albedo. This is the engine's "infinite bounces for free" trick.
//
//  Simplified example:
//    pos = (4.5, 1.5, 7.0)
//    prevClipPos = mtxPrevViewProjection * float4(pos, 1) = (0.43, 0.10, 1.05, 1.0)
//    prevUV      = (0.43, 0.10) * 0.5 + 0.5 = (0.715, 0.550)
//    prevDepth   = sample(prevDepth, (0.715, 0.550)).x = 8.27
//    currentZ    = 8.3
//    |8.27 - 8.3| = 0.03 < 0.05  =>  reprojection OK
//    irradiance  = sample(historyIrradiance, (0.715, 0.550)) = (0.3, 0.3, 0.3)
//    return (0.3, 0.3, 0.3) * material.diffuse = (0.24, 0.24, 0.24)
// -----------------------------------------------------------------------------
float3 GetIndirectDiffuseLighting(float3 position, rt::MaterialData material)
{
    // -- If the engine is not using a denoiser at all, historyIrradiance is invalid
    if (c_historyIrradiance == INVALID_RESOURCE_INDEX)
    {
        return 0.0;
    }

    // -- Bind the textures / samplers from the descriptor heaps
    Texture2D historyIrradianceTexture = ResourceDescriptorHeap[c_historyIrradiance];
    SamplerState linearSampler = SamplerDescriptorHeap[SceneCB.bilinearClampSampler];

    Texture2D prevDepthTexture = ResourceDescriptorHeap[SceneCB.prevSceneDepthSRV];
    SamplerState pointSampler = SamplerDescriptorHeap[SceneCB.pointClampSampler];

    // -- Project the world position into the previous frame's clip space
    float4 prevClipPos = mul(GetCameraCB().mtxPrevViewProjection, float4(position, 1.0));
    float3 prevNdcPos = GetNdcPosition(prevClipPos);
    float2 prevUV = GetScreenUV(prevNdcPos.xy);

    // -- Sample the previous depth at that UV; the "0.05" is the canonical
    //    ReSTIR depth-tolerance for reprojection success.
    float prevLinearDepth = GetLinearDepth(prevDepthTexture.SampleLevel(pointSampler, prevUV, 0.0).x);

    // -- Reject if the reprojection went off-screen or hit a different surface
    if (any(prevUV < 0.0) || any(prevUV > 1.0) ||
        abs(GetLinearDepth(prevNdcPos.z) - prevLinearDepth) > 0.05)
    {
        return 0.0; //todo : maybe some kind of world radiance cache
    }

    // -- Reprojection succeeded -- sample the denoised output and modulate by albedo
    float3 irradiance = historyIrradianceTexture.SampleLevel(linearSampler, prevUV, 0).xyz;
    return irradiance * material.diffuse;
}

// -----------------------------------------------------------------------------
//  main -- the compute kernel.
//
//  Dispatched with [numthreads(8, 8, 1)] per group, so each thread is
//  responsible for one half-res pixel.
// -----------------------------------------------------------------------------
[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    // -- Bind the inputs / outputs from the descriptor heap
    Texture2D<uint2> halfDepthNormalTexture = ResourceDescriptorHeap[c_halfDepthNormalTexture];
    RWTexture2D<float4> outputRadianceUAV = ResourceDescriptorHeap[c_outputRadianceUAV];
    RWTexture2D<uint>   outputRayDirectionUAV = ResourceDescriptorHeap[c_outputRayDirection];

    // =========================================================================
    //  STEP 1 -- Read the half-res G-buffer.
    // =========================================================================
    //  halfDepthNormalTexture[id] returns a uint2: .x = asuint(depth), .y = encoded normal.
    //  Simplified example: packed = uint2(0x40800000, 0x3F800000)
    //    .x = 0x40800000 -> asfloat = 4.0
    //    .y = 0x3F800000 -> DecodeNormal16x2 = (0, 1, 0)
    // =========================================================================
    float depth = asfloat(halfDepthNormalTexture[dispatchThreadID.xy].x);
    float3 N    = DecodeNormal16x2(halfDepthNormalTexture[dispatchThreadID.y].y);

    if (depth == 0.0)
    {
        // -- Dead pixel (sky / no draw). Write 0 and exit; the temporal stage
        //    will see an empty reservoir.
        outputRadianceUAV[dispatchThreadID.xy] = 0.xxxx;
        outputRayDirectionUAV[dispatchThreadID.xy] = 0;
        return;
    }

    // =========================================================================
    //  STEP 2 -- Pick a uniform-hemisphere direction.
    // =========================================================================
    //  worldPos -- the half-res pixel's world position (via the rotating offset
    //              trick in FullScreenPosition; see reservoir.hlsli).
    //  random   -- 2D blue noise from the spatio-temporal blue noise (STBN)
    //              table, keyed by (pixel, frameIndex). STBN makes the per-pixel
    //              noise pattern "stable" across frames, so a denoiser can
    //              reconstruct a signal from the noisy history.
    //  direction-- a uniform sample over the hemisphere around the surface
    //              normal. We do NOT cosine-weight here -- the cosine term
    //              lives inside the target function (luminance of the radiance).
    //  pdf      -- the proposal PDF: 1 / (2 * pi). The temporal stage
    //              effectively drops this factor (see comments there).
    // =========================================================================
    float3 worldPos  = GetWorldPosition(FullScreenPosition(dispatchThreadID.xy), depth);
    float2 random    = GetVec2STBN(dispatchThreadID.xy, SceneCB.frameIndex);
    float3 direction = SampleUniformHemisphere(random, N);  // uniform, per the ReSTIR GI paper
    float  pdf       = 1.0 / (2.0 * M_PI);

    // =========================================================================
    //  STEP 3 -- Trace the primary indirect ray (inline RayQuery).
    // =========================================================================
    //  ray.Origin    = worldPos + N * 0.01  (push off the surface to avoid
    //                                          self-intersection).
    //  ray.Direction = the uniform-hemisphere direction from step 2.
    //  cone          = rt::RayCone::FromGBuffer(GetLinearDepth(depth)).
    //                  The cone widens with distance; the material sampler
    //                  uses the cone width to pick mip levels (textures look
    //                  blurrier from far away).
    // =========================================================================
    RayDesc ray;
    ray.Origin    = worldPos + N * 0.01;
    ray.Direction = direction;
    ray.TMin      = 0.00001;
    ray.TMax      = 1000.0;

    rt::RayCone cone = rt::RayCone::FromGBuffer(GetLinearDepth(depth));
    rt::HitInfo hitInfo = (rt::HitInfo)0;

    float3 radiance  = 0.0;
    float3 hitNormal = 0.0;

    if (rt::TraceRay(ray, hitInfo))
    {
        // =============================================================
        //  STEP 4 (hit) -- Trace a shadow ray toward the sun.
        // =============================================================
        //  The shadow ray origin is the hit position pushed along the
        //  hit normal by 0.01 (avoid self-intersection with the surface
        //  we just hit).
        // =============================================================
        cone.Propagate(0.03, hitInfo.rayT);
        rt::MaterialData material = rt::GetMaterial(ray, hitInfo, cone);

        RayDesc sunRay;
        sunRay.Origin    = hitInfo.position + material.worldNormal * 0.01;
        sunRay.Direction = SceneCB.lightDir;
        sunRay.TMin      = 0.00001;
        sunRay.TMax      = 1000.0;
        float visibility = rt::TraceVisibilityRay(sunRay) ? 1.0 : 0.0;

        // -- The "lerp(roughness, 1.0, 0.5)" trick reduces fireflies --
        //    with only 1 sample per pixel, near-mirror surfaces would
        //    contribute huge spikes when they happen to catch a light.
        //    Blurring the BRDF by 0.5 trades a bit of energy accuracy
        //    for dramatically lower variance.
        float roughness = lerp(material.roughness, 1.0, 0.5); //reduce fireflies

        // -- Standard direct-lighting BRDF * visibility * light contribution
        float3 brdf = DefaultBRDF(SceneCB.lightDir, -direction,
                                   material.worldNormal,
                                   material.diffuse, material.specular, roughness);
        float3 direct_lighting = brdf * visibility * SceneCB.lightColor
                                 * saturate(dot(material.worldNormal, SceneCB.lightDir));

        // =============================================================
        //  STEP 5 (hit) -- Approximate the 2nd bounce via history
        //                  irradiance (the "infinite bounces for free"
        //                  trick -- see GetIndirectDiffuseLighting above).
        // =============================================================
        float3 indirect_lighting = GetIndirectDiffuseLighting(hitInfo.position, material);

        // -- Combine: emissive + direct + indirect.
        //    Simplified example: emissive=(0,0,0), direct=(0,0,0) (occluded),
        //    indirect=(0.24, 0.24, 0.24) => radiance = (0.24, 0.24, 0.24)
        radiance  = material.emissive + direct_lighting + indirect_lighting;
        hitNormal = material.worldNormal;
    }
    else
    {
        // =============================================================
        //  STEP 6 (miss) -- Sample the sky cube.
        // =============================================================
        //  The miss means the ray went off into the sky. We sample the
        //  sky cube in the ray's direction to get the environment colour.
        // =============================================================
        TextureCube skyTexture = ResourceDescriptorHeap[SceneCB.skyCubeTexture];
        SamplerState linearSampler = SamplerDescriptorHeap[SceneCB.bilinearClampSampler];
        radiance  = skyTexture.SampleLevel(linearSampler, direction, 0).xyz;
        hitNormal = -direction;
    }

    // =========================================================================
    //  OUTPUTS -- write the candidate radiance and the ray direction.
    // =========================================================================
    //  outputRadiance[threadID] = (radiance, hitT)
    //    .xyz = the radiance at the 1st-bounce hit (or sky on miss)
    //    .w   = hitInfo.rayT (or 0 on miss) -- the temporal stage uses this
    //           for reprojection testing and history comparison.
    //
    //  outputRayDirection[threadID] = EncodeNormal16x2(direction)
    //    The temporal stage's WRS update needs the candidate's direction to
    //    compute the target function; we pass it explicitly instead of
    //    re-deriving it from the (already-stored) hit point.
    // =========================================================================
    outputRadianceUAV[dispatchThreadID.xy]      = float4(radiance, hitInfo.rayT);
    outputRayDirectionUAV[dispatchThreadID.xy] = EncodeNormal16x2(direction);
}
