# Key Concept: The Resolve Stage (Half → Full)

## English Poem

> Four half-res taps into one full-res fate,  
> Gather, weight, blend — the custom weights navigate.  
> exp(-Δd) for depth, dot for the face,  
> W is the trust we apply to each place.  
> SH if you want the custom denoiser's embrace,  
> Linear radiance if NRD's your saving grace.  
> And the corner rotates each frame, four-frame pace,  
> So the off-corners don't stay a noisy disgrace.

## 中文口诀

> 二乘二方块四采，
> 远近法向各自乖。
> 加权内插满分辨率，
> 旋转四角百帧回。

## Quick Reference

| Question | Answer |
|----------|--------|
| Resolution? | half-res input → full-res output |
| How to gather 2×2? | `texture.GatherRed/Green` at `gatherUV` |
| Custom weight formula | `exp(-|Δd_linear|) × saturate(dot(N, N'))` |
| Why weight by W? | Unconverged reservoirs should contribute less |
| What does SH projection do? | Encodes radiance + direction as 2-band spherical harmonics |
| Variance estimate | `square(1 - saturate(M/500))` — 0 means fully converged |
| Why the corner rotation? | Over 4 frames, every full-res pixel is directly written once |

## The denoiser mode matrix

| Mode | `#define` | Output texture(s) | Consumes |
|---|---|---|---|
| Custom | `OUTPUT_SH=1` | `RGBA32UI` (packed SH) + `R8UNORM` (variance) | Custom GI denoiser |
| NRD | `OUTPUT_RAYDIRECTION=1` | `RGBA16F` (radiance) + `R32UI` (ray dir) | NRD ReBLUR DIFFUSE_SH |
| None | *(neither)* | `RGBA16F` (radiance) | — |

## One-Line Summary

> Resolve gathers the 2×2 half-res reservoirs that cover each full-res pixel, blends them with depth + normal + W weights, and either projects to SH (Custom denoiser) or writes linear radiance (NRD) — with a 4-frame corner rotation so all positions are directly written over time.

## Source pointers

- `minimal_src/shaders/restir_resolve.hlsl` — the entire stage.
- `classes/06_resolve.md` — full lesson.
