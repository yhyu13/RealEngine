# Key Concept: The 5-Stage ReSTIR GI Pipeline

## English Poem

> First, initial — one ray per pixel,  
> Temporal — last frame, reprojected, mixed.  
> Spatial — neighbours, eight and then five,  
> Resolve — half-to-full, depth-weights give.  
> Hand off to ReBLUR, the denoiser of choice,  
> That's the five stages that make ReSTIR's voice.

## 中文口诀

> 初始采样一束光，
> 时间回看来时仓。
> 空间邻舍八与五，
> 解析二分满画幅。
> 降噪雷布拉最后上，
> 五步归一为真光。

## Quick Reference

| # | Stage | Resolution | Key work |
|---|-------|------------|----------|
| 1 | Initial sampling | half-res (960×544) | 1 hemisphere ray + shadow + 2nd bounce |
| 2 | Temporal resampling | half-res | WRS merge with reprojected history |
| 3 | Spatial resampling (pass 0) | half-res | 8 neighbours, radius 16 |
| 4 | Spatial resampling (pass 1) | half-res | 5 neighbours, radius 8 |
| 5 | Resolve | full-res (1920×1080) | 2×2 bilinear + custom weights, optional SH projection |

## One-Line Summary

> The 5 stages are: **Initial → Temporal → Spatial ×2 → Resolve**, with the first four at half resolution and the last upsampling to full res for handoff to NRD ReBLUR.

## The 4 reservoir textures

| Texture | Format | Holds |
|---|---|---|
| `sampleRadiance` | `RGBA16F` | `S.radiance` (xyz) + `S.hitT` (w) |
| `rayDirection` | `R32UI` | `S.rayDirection` (octahedral 16×16) |
| `depthNormal` | `RG32UI` | `asuint(depth)` + encoded normal |
| `reservoir` | `RG16F` | `M, W` |

These are **ping-ponged** between `m_temporalReservoir[0]` (history) and `m_temporalReservoir[1]` (write) at the start of every frame.

## Source pointers

- `classes/01_overview.md` — the 1-sample miracle context.
- `classes/03_initial_sampling.md` through `classes/06_resolve.md` — each stage in detail.
- `reference_10_restir_gi.md` — the full engine writeup.
