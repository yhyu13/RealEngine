# ReSTIR GI — Class 5: Stages 3 & 4 — Spatial Resampling

## Goal

After ~1 hour, you should be able to **explain why two spatial passes are needed**, what the "ignore jacobian" and "ignore visibility" shortcuts buy you, and what `M ≈ 30 × 2 × 13` means in practice.

## Files to read (in order)

1. `minimal_src/shaders/spatial_resampling.hlsl` — the entire stage in one file.
2. `reference_10_restir_gi.md` — section "Stages 3 & 4 — spatial resampling".
3. `classes/04_temporal_resampling.md` (re-read) — the temporal `Merge` is the same op.

## What this stage does

For every half-res pixel, **share its reservoir with random neighbours** within a search radius. After 2 passes, the reservoir has seen `M ≈ 30 (temporal clamp) × 2 (temporal) × 8 + 5 ≈ 500` candidates.

```mermaid
flowchart LR
    A[Temporal reservoir] --> B[Pass 0: 8 iters<br/>radius 16]
    B --> C[Pass 1: 5 iters<br/>radius 8]
    C --> D[Spatial reservoir]
```

## The two passes

The radii and iteration counts are hard-coded in the shader:

```hlsl
const uint  maxIterations = c_spatialPass == 0 ? 8 : 5;
const float searchRadius  = c_spatialPass == 0 ? 16.0 : 8.0;
```

Pass 0 goes **wider and more** — it picks up samples from distant pixels that share the same material. Pass 1 goes **narrower and fewer** — it refines the consensus with close neighbours. The pair is the canonical ReSTIR-GI recipe.

## The merge loop

```hlsl
[unroll]
for (uint i = 0; i < maxIterations; ++i) {
    uint2 qn = clamp(pos + searchRadius * (rng.RandomFloat2() * 2.0 - 1.0),
                     0, halfScreenSize);

    // Reject neighbour if too far in world space or wrong-facing normal
    if (length(worldPos - worldPos_qn) > 0.05 * linearDepth
     || saturate(dot(normal, normal_qn)) < 0.9) continue;

    Reservoir Rn = LoadReservoir(qn, depth_qn, normal_qn);

    // Just ignore the jacobian for performance
    float target_p = TargetFunction(Rn.sample.radiance);   // / jacobian omitted

    // And ignore visibility for performance
    // (the paper does a visibility ray here)

    if (Rs.Merge(Rn, target_p, rng.RandomFloat())) {
        selected_target_p = target_p;
    }
}

Rs.W = Rs.sumWeight / max(0.00001, Rs.M * selected_target_p);
```

## The two deliberate shortcuts

The shader even comments them inline:

```hlsl
// just ignore jacobian for performance ...
// and ignore visibility for performance ...
// if Rn's sample point is not visible to xv at q, target_p = 0
```

- **Dropping the jacobian** biases the resampler slightly when the neighbour pixel's surface frame differs from `xv` (the integrator's domain shift). It's the standard real-time pragmatic.
- **Dropping the visibility** means GI may leak through thin walls (e.g. a sample from a neighbour that is occluded by a wall from the current pixel's viewpoint is still accepted). Both biases are masked by the downstream NRD ReBLUR denoiser.

The unbiased version ("GRIS" with full Jacobian + shadow rays) is roughly 3× more expensive. The engine opts for speed.

## 中文口诀

> 八邻五邻两轮扫，
> 远亲近邻各取道。
> 忽略雅可比与影，
> 噪点交由降噪消。

## Exercise (15 min)

1. What is the total expected `M` after 1 temporal + 2 spatial passes with the default parameters? *(answer: ~30 × 2 + 8 + 5 ≈ 73 candidates per pixel)*.
2. Why does the engine use a 0.05×linearDepth rejection (more permissive than temporal's 0.1×)? *(hint: spatial samples are within a small screen-space radius; we want to admit more neighbours.)*
3. If you were to add a 3rd spatial pass, would you use radius 16, 8, or 4? Why?

## Mental check

- [ ] I can list the two spatial passes and their radii / iteration counts.
- [ ] I can explain the two shortcuts (jacobian, visibility) and why they are safe.
- [ ] I can predict the order of magnitude of `M` after 1 temporal + 2 spatial passes.
- [ ] I can recite the 中文口诀.

## Read on

→ `06_resolve.md` — the final upsample + handoff to the denoiser.
