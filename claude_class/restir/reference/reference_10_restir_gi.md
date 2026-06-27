# 10 — ReSTIR GI (the system the IDE opened)

> Half-resolution diffuse global illumination via reservoir-based spatio-temporal importance resampling. Initial → temporal → 2×spatial → resolve → NRD ReBLUR. Five dispatches at half-res (960×544), one resolve at full-res (1920×1080), then handed off to ReBLUR.
>
> The file the user had open — [shaders/restir_gi/restir_resolve.hlsl](../../shaders/restir_gi/restir_resolve.hlsl) — is the **resolve** stage that upsamples the half-res reservoir field to full res, applies edge-aware bilinear weighting, and optionally projects radiance into spherical harmonics for NRD.

## What ReSTIR GI is, in one sentence

**Reservoir-based Spatio-Temporal Importance Resampling for Global Illumination** (Ouyang, Liu, Pharr et al., NVIDIA, 2021) keeps a *streaming weighted-reservoir sample* per pixel and incrementally merges it with new candidates (one new ray per frame), neighbour pixels, and reprojected history — producing massively-over-sampled GI from a single 1-spp ray budget.

The Realengine implementation is the canonical paper recipe:

1. **Initial sampling** — shoot 1 hemisphere ray per half-res pixel, evaluate radiance at the hit point with direct sun visibility + a "second bounce" from the history-irradiance texture.
2. **Temporal resampling** — combine the new candidate with the previous-frame reservoir reprojected by velocity (`R.Update(S, w)`), clamp `M ≤ 30` for bounded variance.
3. **Spatial resampling × 2** — pass 0 looks 8 random neighbours within radius 16, pass 1 looks 5 neighbours within radius 8. Each merge uses Weighted Reservoir Sampling (WRS).
4. **Resolve** — for every full-res pixel, fetch the 2×2 half-res reservoirs that cover it, weight them by depth/normal similarity (`ComputeCustomWeight`), and either project to SH (for the custom denoiser) or write linear radiance + ray direction (for NRD).
5. **Hand off to NRD ReBLUR** (`REBLUR_DIFFUSE_SH`) — packed into SH₀/SH₁ then the full 8-stage ReBLUR denoiser runs.

## Anatomy in this capture

```
ReSTIR GI
  initial sampling                      tg=(120,68,1)   half-res
  temporal resampling                   tg=(120,68,1)   half-res
  spatial resampling                    tg=(120,68,1)   half-res, radius 16
  spatial resampling                    tg=(120,68,1)   half-res, radius 8
  resolve                               tg=(240,135,1)  FULL-RES
```

Resolution: half-res is `(960+1)/2 = 480` wait — `(width+1)/2` with width=1920 → 960; height (1080+1)/2 → 540. The dispatch is `(120,68,1) × 8×8 = 960×544` — minus 4 pixels of padding tolerated by the kernel's depth==0 early-out.

## Source map (very compact)

| Marker | C++ | HLSL |
|---|---|---|
| initial sampling | [restir_gi.cpp:73](../../source/renderer/lighting/restir_gi.cpp#L73) | [initial_sampling.hlsl](../../shaders/restir_gi/initial_sampling.hlsl) |
| temporal resampling | [restir_gi.cpp:136](../../source/renderer/lighting/restir_gi.cpp#L136) | [temporal_resampling.hlsl](../../shaders/restir_gi/temporal_resampling.hlsl) |
| spatial resampling (×2) | [restir_gi.cpp:177](../../source/renderer/lighting/restir_gi.cpp#L177), [:210](../../source/renderer/lighting/restir_gi.cpp#L210) | [spatial_resampling.hlsl](../../shaders/restir_gi/spatial_resampling.hlsl) |
| resolve | [restir_gi.cpp:261](../../source/renderer/lighting/restir_gi.cpp#L261) | [restir_resolve.hlsl](../../shaders/restir_gi/restir_resolve.hlsl) |
| reservoir / sample structs | n/a | [reservoir.hlsli](../../shaders/restir_gi/reservoir.hlsli) |

## The data model

[reservoir.hlsli](../../shaders/restir_gi/reservoir.hlsli):

```hlsl
struct Sample {
    float3 radiance;
    float  hitT;
    uint   rayDirection;   // EncodeNormal16x2 packed
};

struct Reservoir {
    Sample sample;
    float  sumWeight;   // Σ w_i across all candidates seen
    float  M;           // sample count (clamped to 30 for stability)
    float  W;           // current unbiased average = sumWeight / (M * target_p(s))

    bool Update(Sample s_new, float w_new, float random);
    bool Merge(Reservoir r, float target_pdf, float random);
};

float TargetFunction(float3 radiance) {
    return Luminance(radiance);   // p̂(s) = scalar luminance
}
```

`Update` is the canonical WRS streaming update:

```hlsl
bool Update(Sample s_new, float w_new, float random) {
    sumWeight += w_new;
    M += 1;
    if (random < w_new / max(sumWeight, 0.00001)) {
        sample = s_new;
        return true;
    }
    return false;
}
```

The reservoir lives across 4 half-res textures (so each component can use its optimal format):

| Texture | Format | Holds |
|---|---|---|
| `sampleRadiance` | `RGBA16F` | `S.radiance` (xyz) + `S.hitT` (w) |
| `rayDirection` | `R32UI` | `S.rayDirection` (octahedral 16×16) |
| `depthNormal` | `RG32UI` | `asuint(depth)` + encoded normal |
| `reservoir` | `RG16F` | `M, W` |

These are **ping-ponged** between `m_temporalReservoir[0]` (history) and `m_temporalReservoir[1]` (write) at the start of every frame:

```cpp
if (m_bEnableReSTIR) {
    bool initialFrame = InitTemporalBuffers(half_width, half_height);
    eastl::swap(m_temporalReservoir[0], m_temporalReservoir[1]);  // ping-pong
    ...
}
```

The full-screen `FullScreenPosition` mapping (defined in [reservoir.hlsli:54](../../shaders/restir_gi/reservoir.hlsli#L54)) rotates which corner of the 2×2 quad the half-res pixel represents every frame:

```hlsl
uint2 FullScreenPosition(uint2 halfScreenPos) {
    static const uint2 offsets[4] = {(1,1),(1,0),(0,0),(0,1)};
    return halfScreenPos * 2 + offsets[SceneCB.frameIndex % 4];
}
```

This is what makes the temporal accumulation cover *all four* full-res positions over 4 frames; without it, ReBLUR would never converge the off-corner pixels.

## Stage 1 — `initial sampling` ([initial_sampling.hlsl](../../shaders/restir_gi/initial_sampling.hlsl))

```hlsl
[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID) {
    // 1) Read half-res G-buffer
    float  depth = asfloat(halfDepthNormalTexture[id].x);
    float3 N     = DecodeNormal16x2(halfDepthNormalTexture[id].y);
    if (depth == 0.0) { ...zero; return; }

    // 2) Pick a uniform-hemisphere direction
    float3 worldPos  = GetWorldPosition(FullScreenPosition(id), depth);
    float2 random    = GetVec2STBN(id, SceneCB.frameIndex);    // STBN = Spatial-Temporal Blue Noise
    float3 direction = SampleUniformHemisphere(random, N);     // paper: uniform hemisphere
    float  pdf       = 1.0 / (2.0 * PI);

    // 3) Trace primary indirect ray (inline RayQuery via rt::TraceRay)
    rt::RayCone cone = rt::RayCone::FromGBuffer(GetLinearDepth(depth));
    if (rt::TraceRay(ray, hitInfo)) {
        cone.Propagate(0.03, hitInfo.rayT);
        rt::MaterialData material = rt::GetMaterial(ray, hitInfo, cone);

        // 4) Shadow ray toward the sun
        float visibility = rt::TraceVisibilityRay(sunRay) ? 1.0 : 0.0;
        float roughness  = lerp(material.roughness, 1.0, 0.5);   // reduce fireflies
        float3 brdf = DefaultBRDF(SceneCB.lightDir, -direction,
                                   material.worldNormal,
                                   material.diffuse, material.specular, roughness);
        float3 direct   = brdf * visibility * SceneCB.lightColor
                          * saturate(dot(material.worldNormal, SceneCB.lightDir));

        // 5) Approximate the second bounce via "history irradiance"
        float3 indirect = GetIndirectDiffuseLighting(hitInfo.position, material);

        radiance = material.emissive + direct + indirect;
    } else {
        // 6) Sky on miss
        radiance = skyCube.SampleLevel(linearSampler, direction, 0).xyz;
    }

    outputRadianceUAV[id] = float4(radiance, hitInfo.rayT);
    outputRayDirectionUAV[id] = EncodeNormal16x2(direction);
}
```

Notable design choices the code makes explicit:

- **STBN noise** (spatial-temporal blue noise) keyed by `(pixel, frameIndex)` — the standard way to make 1-spp results denoiseable.
- **Uniform-hemisphere sampling** rather than cosine-weighted — this matches the original ReSTIR-GI paper's formulation; the target function then carries the cosine.
- **Reduce-fireflies roughness clamp** `lerp(roughness, 1.0, 0.5)` — common trick when only one sample per pixel can hit a near-mirror.
- **Second-bounce approximation via the previous-frame irradiance texture** — `GetIndirectDiffuseLighting` reprojects the hit point into the previous frame's camera, samples the *denoised resolved output* from ReBLUR, and multiplies by the hit material's diffuse albedo. This is the engine's "infinite bounces for free" trick. If the reproject lands outside the screen or fails the depth-mismatch test, it falls back to zero (with a `//todo: maybe some kind of world radiance cache` comment).
- The pass can opt into **async compute** (`RenderPassType::AsyncCompute`) when `IsAsyncComputeEnabled()` returns true. In this capture it ran on the direct queue.

Output is two half-res textures: `outputRadiance` (RGBA16F: rgb=radiance, a=hitT) and `outputRayDirection` (R32UI).

## Stage 2 — `temporal resampling` ([temporal_resampling.hlsl](../../shaders/restir_gi/temporal_resampling.hlsl))

The whole point: combine the new 1-sample candidate with the reprojected previous-frame reservoir.

```hlsl
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
    Sample S = LoadInitialSample(id);
    Reservoir R = (Reservoir)0;

    // Reproject by velocity
    float2 velocity = velocityTexture[fullscreenPos].xy;
    float2 prevUV   = currentUV - velocity * float2(0.5, -0.5);

    if (!outOfBound) {
        uint2 prevHalfPos = (uint2)floor(prevUV * halfScreenSize);
        R = LoadTemporalReservoir(prevHalfPos);

        // History validity checks
        float prevDepth  = ...;
        float3 prevN     = ...;
        bool invalid = c_bHistoryInvalid
                     | (length(worldPos - prevWorldPos) > 0.1 * GetLinearDepth(depth))
                     | (saturate(dot(N, prevN)) < 0.8);
        if (invalid) { R.sample = S; R.sumWeight = R.M = 0; }
    }

    // Standard WRS update for the new candidate
    float target_p_q = TargetFunction(S.radiance);
    float w = target_p_q;   // pdf cancels out per ReSTIR-GI paper convention
    R.Update(S, w, rng.RandomFloat());

    // Recompute the unbiased contribution weight, clamp M for variance bound
    R.W = R.sumWeight / max(0.00001, R.M * TargetFunction(R.sample.radiance));
    R.M = min(R.M, 30.0);

    StoreTemporalReservoir(id, R, depth, normal);
}
```

The **M ≤ 30 clamp** is what bounds the contribution-weight variance — without it a perfectly-static frame would accumulate `M` indefinitely and the renormalised `W` could drift to 0.

The history check is the canonical pair: world-space distance threshold (`> 0.1 × linearDepth`) plus normal-similarity floor (`dot(N, prevN) < 0.8` → reject).

## Stages 3 & 4 — `spatial resampling` ([spatial_resampling.hlsl](../../shaders/restir_gi/spatial_resampling.hlsl))

Two passes with hard-coded radii — the *first* pass goes wider/more iterations, the *second* refines:

```hlsl
const uint  maxIterations = c_spatialPass == 0 ? 8 : 5;
const float searchRadius  = c_spatialPass == 0 ? 16.0 : 8.0;
```

For each pixel:

```hlsl
[unroll]
for (uint i = 0; i < maxIterations; ++i) {
    uint2 qn = clamp(pos + searchRadius * (rng.RandomFloat2()*2.0 - 1.0),
                     0, halfScreenSize);

    // Reject neighbour if too far away in world space or wrong-facing normal
    if (length(worldPos - worldPos_qn) > 0.05 * linearDepth
     || saturate(dot(normal, normal_qn)) < 0.9) continue;

    Reservoir Rn = LoadReservoir(qn, depth_qn, normal_qn);

    // Just ignore the jacobian for performance
    float target_p = TargetFunction(Rn.sample.radiance);

    // and ignore visibility for performance
    // (the paper does a visibility ray here)
    if (Rs.Merge(Rn, target_p, rng.RandomFloat())) {
        selected_target_p = target_p;
    }
}

Rs.W = Rs.sumWeight / max(0.00001, Rs.M * selected_target_p);
```

**Both shortcuts are deliberate, and the source even comments them:**

```hlsl
// just ignore jacobian for performance ...
// and ignore visibility for performance ...
// if Rn's sample point is not visible to xv at q , target_p = 0
```

Dropping the jacobian biases the resampler slightly when the neighbour pixel's surface frame differs from `xv` (the integrator's domain shift); the visibility shortcut means GI may leak through thin walls. Both are the standard real-time pragmatics from the ReSTIR-GI follow-up literature. (NB: the unbiased version, "GRIS" with full Jacobian + shadow rays, is roughly 3× more expensive.)

Output goes into a *fresh* set of reservoir textures per pass (not ping-pong) — `spatial_reuse_pass0->outputReservoirSampleRadiance` feeds pass 1.

## Stage 5 — `resolve` ([restir_resolve.hlsl](../../shaders/restir_gi/restir_resolve.hlsl))

This is what the user has open in the IDE.

For each *full-res* pixel:

1. **Identify the 2×2 half-res reservoir quad** via the `Bilinear` helper:

   ```hlsl
   Bilinear bilinearFilter = GetBilinearFilter(uv, halfRenderSize);
   float2 gatherUV = (bilinearFilter.origin + 1.0) / halfRenderSize;
   ```

2. **Gather** all four reservoir M and W via 4-tap `GatherRed` / `GatherGreen`. Same for the half-res depth/normal and ray directions.

3. **Apply ReSTIR contribution weights** *and* compute a *custom* bilinear weight that respects depth and normal similarity:

   ```hlsl
   float ComputeCustomWeight(float depth, float3 normal,
                             float sampleDepth, float3 sampleNormal) {
       float depthWeight  = exp(-abs(GetLinearDepth(depth)
                                   - GetLinearDepth(sampleDepth)));
       float normalWeight = saturate(dot(normal, sampleNormal));
       return depthWeight * normalWeight;
   }
   float4 customWeights;
   customWeights.x = ComputeCustomWeight(depth, N, sampleDepth.w, sampleNormal.w);
   // ...gather component order .w .z .x .y matches GatherRed convention
   float4 bilinearWeights = GetBilinearCustomWeights(bilinearFilter, customWeights);
   ```

4. **Weight each tap by its reservoir W** (so unconverged reservoirs are de-emphasised) then bilinear-blend:

   ```hlsl
   float4 radiance00 = radianceTexture[int2(origin) + int2(0,0)] * W.w;
   float4 radiance10 = radianceTexture[int2(origin) + int2(1,0)] * W.z;
   ...
   float4 radiance = ApplyBilinearCustomWeights(radiance00, radiance10, radiance01, radiance11, bilinearWeights);
   ```

5. **Optional outputs by denoiser mode** (selected via shader defines):

   - `OUTPUT_SH` (the `Custom` GI denoiser path) — projects each radiance/rayDir pair into spherical harmonics, blends in SH, packs into `RGBA32UI`, also writes a `R8UNORM` *variance estimate* from `M`:

     ```hlsl
     float sampleCount = ApplyBilinearCustomWeights(M.w, M.z, M.x, M.y, bilinearWeights);
     outputVarianceTexture[pos] = square(1.0 - saturate(sampleCount / 500.0));
     ```

     500 is the "fully converged" threshold for variance=0.

   - default (NRD path) — write the linear radiance into `RGBA16F`.

   - `OUTPUT_RAYDIRECTION` (the NRD path also wants the ray direction at full res for hit-distance reprojection) — bilinear-blend the four ray directions, normalise, write as `R32UI` octahedral.

In this capture the shader was compiled with `ENABLE_RESTIR=1 OUTPUT_RAYDIRECTION=1` (NRD denoiser is selected, `m_bEnableReSTIR=true`). The output goes straight into NRD ReBLUR — see [11_reblur_integration.md](11_reblur_integration.md).

## All together — what one ReSTIR-GI frame looks like

```mermaid
flowchart TB
    classDef hr fill:#ddd,stroke:#444,color:#000
    classDef sd fill:#caffbf,stroke:#444,color:#000

    EHDN[Extract half depth/normal<br/>RG32UI 960×544]:::hr --> IS

    HIST[(Prev resolved irradiance<br/>m_pResolvedOutput RGBA16F)]:::sd -.history.-> IS
    PDP[(Prev SceneDepth)]:::sd -.history.-> IS
    SKY([Sky cube]) --> IS
    TLAS[(TLAS)] --> IS

    IS[initial sampling<br/>1 hemisphere ray<br/>+ sun visibility ray<br/>+ 2nd-bounce reproject<br/>STBN noise]:::sd

    IS -->|candidate radiance RGBA16F<br/>+ ray dir R32UI| TR
    HIST_R[(temporal reservoir 0<br/>4 textures, ping-pong)]:::sd -.history.-> TR
    VEL[Velocity] --> TR
    TR[temporal resampling<br/>reproject + WRS Update<br/>M ← min(M, 30)]:::sd

    TR --> SR0
    SR0[spatial pass 0<br/>radius 16, 8 iters<br/>Merge w/ neighbour reservoirs]:::sd --> SR1
    SR1[spatial pass 1<br/>radius 8, 5 iters]:::sd --> RES

    RES[resolve<br/>2×2 bilinear w/ depth+normal weights<br/>scale by W<br/>SH or linear radiance]:::sd

    RES --> NRD[NRD ReBLUR DIFFUSE_SH]
    NRD --> CL[CompositeLight<br/>DIFFUSE_GI=1]

    TR -.swap pointers each frame.-> HIST_R
```

## Why the implementation is GPU-cheap

- **Half resolution** everywhere except the final resolve and ReBLUR. That's a 4× pixel reduction on the most expensive ray-tracing step.
- **Single shadow ray + single indirect ray** per pixel per frame. That's *2 rays per half-res pixel = 2 rays per 4 full-res pixels = 0.5 rays per pixel per frame*. Convergence comes from reservoirs, not samples.
- **All resampling kernels are 8×8 thread groups doing simple per-thread work** with rectangular reservoir storage. No groupshared memory ping-pong, no reductions.
- **Reservoir storage is split across 4 textures** so each component can use its narrowest format (`RG16F` for `M,W` saves the most bandwidth).
- **Resolve uses `Gather`** — one 4-tap fetch instead of four single-fetches, so the half→full upsample is BW-optimal.
- **Spatial resampling drops jacobian + visibility** on purpose — the bias is masked by ReBLUR.

## What the code admits as `//todo`

- `GetIndirectDiffuseLighting`: history-based 2nd bounce fails on disocclusions or off-screen; comment `//todo : maybe some kind of world radiance cache`. The `HashGridRadianceCache` class exists in the source ([hash_grid_radiance_cache.h](../../source/renderer/lighting/hash_grid_radiance_cache.h)) and is meant to fill exactly that gap — not active in this capture but plumbed.
- Spatial resampling: jacobian + shadow shortcuts are documented inline (`// just ignore jacobian for performance ...`).

## Read on

- ReBLUR pipeline (the denoiser this feeds) → [11_reblur_integration.md](11_reblur_integration.md)
- Composite step (where the irradiance gets multiplied by albedo) → [06_lighting_pipeline.md](06_lighting_pipeline.md)
