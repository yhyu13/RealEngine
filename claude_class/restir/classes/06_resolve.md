# ReSTIR GI — Class 6: Stage 5 — Resolve + Handoff

## Goal

After ~1 hour, you should be able to **describe the 5-step resolve pass**, name both denoiser modes (NRD / Custom), and explain the role of the `FullScreenPosition` rotation.

## Files to read (in order)

1. `minimal_src/shaders/restir_resolve.hlsl` — the entire stage in one file.
2. `reference_10_restir_gi.md` — section "Stage 5 — resolve".
3. `reference_10_restir_gi.md` — section "What the code admits as //todo".

## What this stage does

For every **full-res** pixel, gather the 2×2 half-res reservoirs that cover it, weight them by depth + normal similarity, then **either project to SH (custom denoiser) or write linear radiance (NRD)**.

```mermaid
flowchart TD
    A[Compute 2×2 half-res quad<br/>via Bilinear filter] --> B[Gather M, W, depth, normal, ray dir]
    B --> C[Compute custom weights<br/>exp(-Δd) × dot(N, N')]
    C --> D[Scale each radiance by W]
    D --> E{Denoiser mode?}
    E -- Custom SH --> F[Project radiance to SH₀ + SH₁<br/>Pack to RGBA32UI<br/>Write R8 variance]
    E -- NRD --> G[Write linear radiance RGBA16F<br/>+ ray dir R32UI]
    E -- None --> H[Write linear radiance RGBA16F]
```

## The 5 steps

### 1. Identify the 2×2 half-res reservoir quad

```hlsl
Bilinear bilinearFilter = GetBilinearFilter(uv, halfRenderSize);
float2 gatherUV = (bilinearFilter.origin + 1.0) / halfRenderSize;
```

`GetBilinearFilter` returns the half-res pixel that is the "top-left" of the 2×2 quad plus the bilinear weights. The `(origin + 1)` shift puts the gather UV on the centre of the quad.

### 2. Gather all four reservoirs with one 4-tap fetch

```hlsl
float4 M = reservoirTexture.GatherRed(pointSampler, gatherUV);
float4 W = reservoirTexture.GatherGreen(pointSampler, gatherUV);
uint4 sampleDepth = halfDepthNormal.GatherRed(pointSampler, gatherUV);
uint4 sampleNormal = halfDepthNormal.GatherGreen(pointSampler, gatherUV);
```

`GatherRed` / `GatherGreen` is BW-optimal — one fetch instead of four.

### 3. Compute custom depth + normal weights

```hlsl
float ComputeCustomWeight(float depth, float3 normal,
                          float sampleDepth, float3 sampleNormal) {
    float depthWeight  = exp(-abs(GetLinearDepth(depth)
                                - GetLinearDepth(sampleDepth)));
    float normalWeight = saturate(dot(normal, sampleNormal));
    return depthWeight * normalWeight;
}
```

The exponential `exp(-|Δd|)` sharply penalises surfaces at different depths; the `dot(N,N')` penalises surfaces facing different ways.

### 4. Weight each radiance tap by its W

```hlsl
float4 radiance00 = radianceTexture[int2(origin) + int2(0,0)] * W.w;
float4 radiance10 = radianceTexture[int2(origin) + int2(1,0)] * W.z;
float4 radiance01 = radianceTexture[int2(origin) + int2(0,1)] * W.x;
float4 radiance11 = radianceTexture[int2(origin) + int2(1,1)] * W.y;
```

The reservoir `W` is the unbiased contribution weight — unconverged reservoirs are automatically de-emphasised.

### 5. Apply custom bilinear weights

```hlsl
float4 bilinearWeights = GetBilinearCustomWeights(bilinearFilter, customWeights);
float4 radiance = ApplyBilinearCustomWeights(radiance00, radiance10, radiance01, radiance11, bilinearWeights);
```

This combines the geometric bilinear weights (from `GetBilinearFilter`) with the custom depth/normal weights.

## The two denoiser modes

The shader is compiled with different `#define`s depending on the GUI selection:

| Mode | Defines | Outputs |
|---|---|---|
| **Custom** | `OUTPUT_SH=1` | `RGBA32UI` (packed SH₀ + SH₁), `R8UNORM` variance |
| **NRD** | `OUTPUT_RAYDIRECTION=1` | `RGBA16F` radiance, `R32UI` ray direction |
| **None** | *(neither)* | `RGBA16F` radiance |

In the **Custom** path, each radiance / direction pair is projected to a 2-band SH (`SH sh; sh.Project(radiance, dir)`), the four SH samples are bilinear-blended, and the result is packed to RGBA32UI. The variance estimate `square(1 - saturate(M/500))` tells the custom denoiser how much to trust the radiance.

In the **NRD** path, the linear radiance and ray direction are written directly so NRD ReBLUR can consume them.

## The FullScreenPosition rotation

```hlsl
uint2 FullScreenPosition(uint2 halfScreenPos) {
    static const uint2 offsets[4] = {(1,1),(1,0),(0,0),(0,1)};
    return halfScreenPos * 2 + offsets[SceneCB.frameIndex % 4];
}
```

This is **critical**. The half-res pixel "owns" only **one corner** of the 2×2 quad every frame, rotating which corner each frame. After 4 frames, every full-res position has been directly written once. Without this rotation, ReBLUR would never converge the off-corner positions.

## 中文口诀

> 二乘二方块四采，
> 远近法向各自乖。
> 加权内插满分辨率，
> 旋转四角百帧回。

## Exercise (15 min)

1. Why does the variance estimate use `1 - saturate(M/500)` and not `1 - M/500`?
2. Why is `OUTPUT_RAYDIRECTION` needed for the NRD path but not the Custom path? *(hint: NRD reprojects history by ray direction; the Custom SH denoiser does not need it.)*
3. If you removed the `FullScreenPosition` rotation, what would the final image look like?

## Mental check

- [ ] I can list the 5 resolve steps from memory.
- [ ] I can name the two denoiser modes and the `#define`s that switch between them.
- [ ] I can explain the `FullScreenPosition` rotation and why it is necessary.
- [ ] I can recite the 中文口诀.

## Done!

You have completed the 6-class ReSTIR GI curriculum. You should now be able to read `restir_gi.cpp` and trace every line to the high-level concept it implements.

Next steps:
- Read the deeper notes in `reference_10_restir_gi.md`.
- Skim `reference_11_reblur_integration.md` to see what NRD does with the resolve output.
- Try the rebuild exercise in `minimal_src/README.md`.
