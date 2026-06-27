# ReSTIR GI — Class 1: Why ReSTIR? The 1-Sample Miracle

## Goal

After ~1 hour of study, you should be able to **explain in one sentence** what ReSTIR GI does, name the paper it comes from, and describe *why* one ray per pixel can converge.

## Files to read (in order)

1. `minimal_src/restir_gi.h` — the public class interface.
2. `reference_10_restir_gi.md` (the first ~50 lines) — the high-level description.
3. `classes/02_reservoir.md` (skim) — what a "reservoir" means.

## Key concept: 1-spp can converge

Real-time GI is *expensive*. Path tracing converges as `O(sqrt(spp))`. So if you want a smooth image at 1080p, you need hundreds of rays per pixel. Real-time budgets give you **1**.

**ReSTIR's trick** (Ouyang et al., NVIDIA 2021): instead of keeping all the samples, keep a **streaming weighted-reservoir sample** per pixel. Each frame:

1. Cast **1 new ray** (a "candidate").
2. **Merge** the candidate with **last frame's reservoir** (temporal).
3. **Merge** again with **neighbouring pixels' reservoirs** (spatial, ×2 passes).
4. After a few frames, each pixel has seen hundreds of effective samples, all from the same single-ray-per-frame budget.

```mermaid
flowchart LR
    A[1 new ray<br/>per pixel per frame] --> B[Temporal merge<br/>with last frame]
    B --> C[Spatial merge<br/>with neighbours ×2]
    C --> D[Per-pixel reservoir<br/>≈ hundreds of samples]
    D --> E[Smooth GI<br/>at 1 spp]
```

## 中文口诀

> 一次采样一颗光，
> 时空复用百倍强，
> 一池一像素，
> 万光归一仓。

## Quick reference

| Question | Answer |
|----------|--------|
| Paper | "Spatiotemporal Reservoir Resampling for Real-Time Ray Tracing with Global Illumination" (NVIDIA, 2021) |
| spp per frame | 1 (at half-resolution) |
| Effective samples after 1 second | ~hundreds (reservoir history) |
| Output | Half-res reservoir field → full-res radiance → NRD ReBLUR denoiser |
| Where in engine | `source/renderer/lighting/restir_gi.cpp` + matching HLSL files |

## What the implementation does in one line

> Cast 1 hemisphere ray per half-res pixel per frame, accumulate it into a per-pixel reservoir via temporal + 2×spatial Weighted Reservoir Sampling (WRS), then bilinear-upsample to full res and feed into NRD ReBLUR.

## Exercise (15 min)

1. Open `minimal_src/restir_gi.h` and locate the `AddPass` method. What 7 inputs does it require? *(hint: `halfDepthNormal, depth, linear_depth, normal, velocity, width, height`)*
2. In `reference_10_restir_gi.md`, identify the 5 passes and their dispatch resolutions.
3. Without looking, recite the 中文口诀 above.

## Mental check

- [ ] I can name the year and authors of the ReSTIR paper.
- [ ] I can explain why temporal + spatial reuse converts 1 spp into hundreds of effective samples.
- [ ] I know that the implementation runs at half resolution for the GI stage and full resolution only for the final resolve + denoiser.
- [ ] I can list the 5 stage names in order from memory.

## Read on

→ `02_reservoir.md` — the data model that makes it all work.
