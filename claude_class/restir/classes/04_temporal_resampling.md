# ReSTIR GI — Class 4: Stage 2 — Temporal Resampling

## Goal

After ~1 hour, you should be able to **trace the data flow** of `temporal_resampling.hlsl`, explain the two history-validity checks, and understand the M ≤ 30 clamp.

## Files to read (in order)

1. `minimal_src/shaders/temporal_resampling.hlsl` — the entire stage in one file.
2. `reference_10_restir_gi.md` — section "Stage 2 — temporal resampling".
3. `minimal_src/shaders/reservoir.h` (re-read) — the `Update` method.

## What this stage does

Combine the new 1-sample candidate with the reprojected previous-frame reservoir. After this stage, every half-res pixel has a reservoir with `M ≈ 2` candidates.

```mermaid
flowchart TD
    A[Load initial sample S] --> B[Create empty reservoir R]
    B --> C{Reproject via velocity}
    C -- out of bounds --> E[Use S as start]
    C -- in bounds --> D[Load history reservoir Rh]
    D --> F{History invalid?}
    F -- yes --> E
    F -- no --> G[Keep Rh as starting R]
    E --> H[R.Update with S]
    G --> H
    H --> I[Recompute R.W]
    I --> J[Clamp R.M ≤ 30]
    J --> K[Store to history slot 1]
```

## The two history-validity checks

```hlsl
bool invalid = c_bHistoryInvalid;
invalid |= length(worldPos - prevWorldPos.xyz) > 0.1 * GetLinearDepth(depth);
invalid |= saturate(dot(normal, prevNormal)) < 0.8;

if (invalid) {
    R.sample = S;     // discard the history, start fresh
    R.sumWeight = R.M = 0;
}
```

The first check is **world-space distance** scaled by depth (so far objects tolerate larger reprojection error). The second is **normal-similarity** — a 0.8 floor is the canonical ReSTIR value.

## The WRS update with the new candidate

```hlsl
float target_p_q = TargetFunction(S.radiance);
float p_q = 1.0 / (2.0 * M_PI);
float w = target_p_q /*/ p_q*/;   // engine drops p_q division per the paper

R.Update(S, w, rng.RandomFloat());
R.W = R.sumWeight / max(0.00001, R.M * TargetFunction(R.sample.radiance));
R.M = min(R.M, 30.0);

StoreTemporalReservoir(id, R, depth, normal);
```

## Why M is clamped to 30

Without the clamp, a perfectly-static frame would accumulate `M` indefinitely. The renormalised `W` would then drift toward 0 (since `W = sumWeight / (M · p̂)`), starving the resolve stage of contribution. The clamp bounds the contribution-weight variance — it is the canonical stability trick.

## The temporal ping-pong

`m_temporalReservoir[0]` and `m_temporalReservoir[1]` swap roles every frame:

```cpp
if (m_bEnableReSTIR) {
    bool initialFrame = InitTemporalBuffers(half_width, half_height);
    eastl::swap(m_temporalReservoir[0], m_temporalReservoir[1]);  // history ↔ write
    ...
}
```

This is **not** a real ping-pong texture array — both slots persist on the GPU across frames. The C++ `eastl::swap` simply flips the smart-pointers. The "history" of frame *N* is the "write" of frame *N-1*.

## 中文口诀

> 时空回看速度追，
> 远近法向各把关。
> 新老并池加权摇，
> 三十为限稳方差。

## Exercise (15 min)

1. In the shader, what is `c_bHistoryInvalid` set to on the very first frame? Why? *(hint: see `InitTemporalBuffers` in `restir_gi.cpp`)*
2. Why does the engine not divide `target_p_q` by `p_q`?
3. Walk through what happens to a pixel that has been static for 60 frames: what are its `M`, `W`, and `sample` after each temporal pass?

## Mental check

- [ ] I can list the two history-validity checks from memory.
- [ ] I can explain the role of the `M ≤ 30` clamp.
- [ ] I can describe the C++ `swap` of `m_temporalReservoir[0]` and `[1]`.
- [ ] I can write the 4-line WRS update at the heart of this stage from memory.

## Read on

→ `05_spatial_resampling.md` — sharing samples with neighbours.
