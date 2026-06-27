# ReSTIR_Kimi Educational Binary Report

> **Generated:** 2026-06-15T03:14:31.036931
> **Executable:** `C:\Git-repo-my\RealEngine\kimi_class\build\Release\ReSTIR_Kimi_Standalone.exe`
> **Exit code:** 0

## Overview

`ReSTIR_Kimi_Standalone.exe` is a tiny, engine-free CPU demo of the core ideas behind ReSTIR GI. Think of it as a "minimum viable ReSTIR": no D3D12 device, no render graph, no megakernel — just one `.cpp` file that shows how a single pixel can pick, keep, and reuse light samples.

The source lives at [`source/main.cpp`](source/main.cpp). It is designed to be read side-by-side with the real HLSL shaders in [`../shaders/restir_gi/`](../shaders/restir_gi/).

What it demonstrates:

- **Weighted Reservoir Sampling (WRS):** how to select one representative sample from a stream of candidates.
- **Temporal reuse:** reusing last frame's chosen sample at the same pixel.
- **Spatial reuse:** borrowing chosen samples from neighbor pixels.

The scene is deliberately synthetic: 64 colored emissive triangles scattered on a hemisphere around the origin. That keeps the math small and the console output reproducible.

## Build & Run

From the repo root:

```bash
cd C:\Git-repo-my\RealEngine\kimi_class
cmake --build build --config Release --target ReSTIR_Kimi_Standalone
.\build\Release\ReSTIR_Kimi_Standalone.exe
```

The binary builds as a normal CMake target and prints everything to `stdout`.

## Runtime Behavior

When you run the executable you see three mini-demos, one after another. Here is the actual console output (captured from the run that produced this report):

```text
ReSTIR_Kimi standalone runner
Demonstrates reservoir sampling without the RealEngine runtime.

=== Demo 1: Weighted Reservoir Sampling ===
Stream length   : 1024
Selected sample : 36
w_sum           : 20.7971
M               : 1024
W (unbiased)    : 0.5413
p_hat(y)        : 0.0375
Estimated radiance contribution = W * p_hat(y) = 0.0203

=== Demo 2: Temporal Reuse ===
Current M=32, W=0.2854, selected=39
Prev    M=512, W=1.0340, selected=15
After temporal combine M=544, W=0.3571, selected=39

=== Demo 3: Spatial Reuse ===
Center before spatial: M=32, W=0.5296, selected=2
Center after spatial : M=288, W=0.2329, selected=49

Done.
```

### What the three demos mean

**Demo 1 — Weighted Reservoir Sampling.** Imagine you are at a buffet with 1024 dishes, but you are only allowed to put one on your plate. You want the "best" dish, but you cannot taste them all first. WRS lets you walk down the line once, giving each dish a chance proportional to how delicious it looks, and end up holding one plate that is a statistically fair representative of the whole buffet. The "deliciousness" here is the target function `p_hat`, which favors bright, nearby, front-facing lights.

**Demo 2 — Temporal Reuse.** You already have a pretty good plate from last frame (512 samples). This frame you only have time to try 32 new dishes. Temporal reuse mixes the two plates using the same WRS machinery, so you effectively keep the statistical strength of `32 + 512 = 544` samples while still only storing one chosen sample.

**Demo 3 — Spatial Reuse.** Your neighbor pixels also did some tasting. Spatial reuse lets the center pixel borrow their chosen samples. In the demo, the center pixel combines its own 32 samples with four neighbors that each sampled 64 lights, ending up with an effective sample count of `32 + 4 * 64 = 288`.

## Code Walk-through

### File structure

[`source/main.cpp`](source/main.cpp) is a single self-contained file. It defines:

- `float3` — a tiny 3-vector type.
- `EmissiveTriangle` — synthetic light source with position, normal, area, and radiance.
- `Reservoir` — the data structure that does all the work.
- Three demo functions: `demo_wrs`, `demo_temporal_reuse`, `demo_spatial_reuse`.
- `evaluate_target` — the unnormalized importance function `p_hat`.

### Key data structures

```cpp
struct Reservoir
{
    uint32_t y = 0;       // selected sample index
    float    w_sum = 0.0f;// sum of target weights seen so far
    uint32_t M = 0;       // number of samples processed
    float    W = 0.0f;    // unbiased contribution weight
};
```

`Reservoir` is intentionally small. It holds *one* sample plus bookkeeping, which is exactly why ReSTIR is so memory-friendly: no matter how many candidates you stream through, you only store the winner.

### Algorithms

**`Reservoir::update`** — streaming WRS.

```cpp
void update(uint32_t sample_index, float weight, float rng)
{
    w_sum += weight;
    M += 1;
    if (rng * w_sum < weight)
        y = sample_index;
}
```

Each incoming candidate gets a chance to dethrone the current winner. The acceptance probability is `weight / w_sum`, so more important candidates are more likely to survive, but rare dim candidates still have a chance.

**`Reservoir::combine`** — temporal or spatial reuse.

```cpp
void combine(const Reservoir& other, float p_hat_y, float rng)
{
    if (other.M == 0) return;
    uint32_t sample_index = other.y;
    float weight = p_hat_y * other.W * static_cast<float>(other.M);
    uint32_t M0 = M;
    update(sample_index, weight, rng);
    M = M0 + other.M;
}
```

This treats another reservoir's selected sample as a single candidate, but weighted by that reservoir's unbiased weight `W` and its sample count `M`. After the WRS coin flip, `M` is set to the sum of both reservoirs' sample counts so the bookkeeping stays correct.

**`Reservoir::finalize`** — compute the unbiased weight.

```cpp
void finalize(float p_hat_y)
{
    if (M > 0 && p_hat_y > 0.0f)
        W = w_sum / (static_cast<float>(M) * p_hat_y);
    else
        W = 0.0f;
}
```

`finalize` converts the raw `w_sum` into the unbiased contribution weight `W` that lets a single sample represent the whole stream.

**`evaluate_target`** — the target PDF `p_hat`.

```cpp
float evaluate_target(const float3& shading_point, const float3& shading_normal,
                      const EmissiveTriangle& light)
{
    // Luminance * cos(theta_shading) * cos(theta_light) / distance^2
}
```

This is an unnormalized importance: bright lights, front-facing lights, and nearby lights score higher. It is *not* a normalized PDF, which is fine — WRS only needs relative weights.

## Results & Interpretation

### What the numbers mean

| Symbol | Meaning in the demo |
|--------|--------------------|
| `M` | Number of samples the reservoir statistically represents. For plain WRS it equals the stream length; after reuse it is the sum of merged reservoirs. |
| `w_sum` | Sum of target weights `p_hat(candidate)` over every candidate seen. It is the raw "importance mass" collected during streaming. |
| `p_hat(y)` | The target function evaluated at the *selected* sample `y`. This is how good the winner itself is. |
| `W` | Unbiased contribution weight: `W = w_sum / (M * p_hat(y))`. It rescales the selected sample so that `W * p_hat(y)` is an unbiased estimate of the integral we are sampling. |
| `W * p_hat(y)` | Estimated radiance contribution from the light sample. With unbiased weights, averaging many of these estimates converges to the correct pixel color. |

### Demo 1 numbers in plain language

- Stream length `M = 1024`: the reservoir saw 1024 random light candidates.
- `w_sum = 20.7971`: the total importance mass accumulated across all 1024 candidates.
- Selected sample `y = 36`: light #36 won the WRS tournament.
- `p_hat(y) = 0.0375`: the winning light itself has target weight 0.0375.
- `W = 0.5413`: each "copy" of sample 36 needs to count as about 0.54 of a sample to keep the estimator unbiased.
- Estimated contribution `W * p_hat(y) = 0.0203`: the unbiased estimate of this pixel's direct illumination from the sampled lights.

### How reuse grows `M`

```
Demo 1 WRS:           M = 1024
Demo 2 temporal:      M = 32 + 512 = 544
Demo 3 spatial:       M = 32 + 4 * 64 = 288
```

The magic of ReSTIR is that the pixel only stores *one* sample index, but `M` records how many candidates that sample effectively represents. Temporal reuse borrows history; spatial reuse borrows neighbors. Both are implemented by the same `combine` operation.

### Caveats

- The scene is entirely synthetic: 64 procedurally generated triangles on a hemisphere.
- The demo is CPU-only, single-threaded, and uses a fixed RNG seed (`42`).
- There are no visibility checks, BRDF evaluation, or MIS weights in the target function. The real engine adds those.
- Console numbers are deterministic for this seed; do not read them as artistically meaningful light values.

## ReSTIR GI Pipeline Diagram

Here is how the standalone demo maps onto the full ReSTIR GI pipeline in the engine:

```
                         CPU demo (source/main.cpp)     GPU shaders (../shaders/restir_gi/)
                         --------------------------     ---------------------------------

    [Synthetic lights]       build_scene()                    engine G-buffer + light list
         |                           |                                    |
         v                           v                                    v
   +------------+            +-----------------+              +----------------------+
   | candidates |  ------->  | Reservoir::update|              | initial_sampling.hlsl |
   |  p_hat(l)  |            |  (Demo 1: WRS)   |              |   WRS per pixel       |
   +------------+            +-----------------+              +----------------------+
         |                           |                                    |
         |                           v                                    v
         |                   +----------------+                  +----------------------+
         |                   |    finalize    |                  | temporal_resampling. |
         |                   |   compute W    |                  |        hlsl          |
         |                   +----------------+                  |   Reservoir::Merge   |
         |                           |                           |  with prev frame     |
         v                           v                           +----------------------+
   +------------+            +-----------------+                         |
   |  one y, M  |  ------>   | Reservoir::combine|                       v
   |  per pixel |            | Demo 2: temporal |              +----------------------+
   +------------+            | Demo 3: spatial  |              | spatial_resampling.  |
                             +-----------------+              |        hlsl          |
                                       |                      |   Reservoir::Merge   |
                                       v                      |  with neighbor pix   |
                                +-------------+               +----------------------+
                                | W * p_hat(y)|                         |
                                |  estimate   |                         v
                                +-------------+               +----------------------+
                                                              |  restir_resolve.hlsl  |
                                                              | sum weighted samples  |
                                                              +----------------------+
```

The CPU demo is the left column: it does the same `update` / `combine` / `finalize` loop, just on one synthetic shading point instead of every pixel in a frame.

## Educational Takeaways

- **One sample, many candidates.** `Reservoir::update` is the classic streaming WRS algorithm. Reading it in [`source/main.cpp`](source/main.cpp) is the fastest way to see why ReSTIR can store one sample while representing thousands.
- **The same operation does both temporal and spatial reuse.** `Reservoir::combine` is the canonical ReSTIR merge. In the engine it appears as `Reservoir::Merge` in [`../shaders/restir_gi/reservoir.hlsli`](../shaders/restir_gi/reservoir.hlsli).
- **Unbiased weights make the trick valid.** `W = w_sum / (M * p_hat(y))` is not just a normalization factor; it is what lets a single selected sample stand in for all the candidates you threw away.
- **Reuse multiplies effective sample count without multiplying storage.** Temporal reuse merges history; spatial reuse merges neighbors. Both only increase the scalar `M` and keep the payload tiny.
- **The C++ maps almost line-for-line to HLSL.** Compare [`source/main.cpp`](source/main.cpp) with [`../shaders/restir_gi/reservoir.hlsli`](../shaders/restir_gi/reservoir.hlsli), [`../shaders/restir_gi/initial_sampling.hlsl`](../shaders/restir_gi/initial_sampling.hlsl), [`../shaders/restir_gi/temporal_resampling.hlsl`](../shaders/restir_gi/temporal_resampling.hlsl), and [`../shaders/restir_gi/spatial_resampling.hlsl`](../shaders/restir_gi/spatial_resampling.hlsl). The math is the same; only the data source changes from synthetic triangles to a G-buffer and ray-traced hits.

## Appendix

### Build command

```bash
cd C:\Git-repo-my\RealEngine\kimi_class
cmake --build build --config Release --target ReSTIR_Kimi_Standalone
.\build\Release\ReSTIR_Kimi_Standalone.exe
```

### File manifest

```text
kimi_class/standalone/
├── source/main.cpp                 # this demo
├── standalone_report.md            # this report
└── report_guideline.md             # authoring guidelines

kimi_class/shaders/restir_gi/
├── reservoir.hlsli                 # Reservoir::Update / Merge
├── initial_sampling.hlsl           # first WRS pass
├── temporal_resampling.hlsl        # temporal reuse pass
├── spatial_resampling.hlsl         # spatial reuse pass
├── restir_resolve.hlsl             # final weighted sum
└── sample_validation.hlsl          # visibility / validation helpers
```

### Raw console output

```text
ReSTIR_Kimi standalone runner
Demonstrates reservoir sampling without the RealEngine runtime.

=== Demo 1: Weighted Reservoir Sampling ===
Stream length   : 1024
Selected sample : 36
w_sum           : 20.7971
M               : 1024
W (unbiased)    : 0.5413
p_hat(y)        : 0.0375
Estimated radiance contribution = W * p_hat(y) = 0.0203

=== Demo 2: Temporal Reuse ===
Current M=32, W=0.2854, selected=39
Prev    M=512, W=1.0340, selected=15
After temporal combine M=544, W=0.3571, selected=39

=== Demo 3: Spatial Reuse ===
Center before spatial: M=32, W=0.5296, selected=2
Center after spatial : M=288, W=0.2329, selected=49

Done.
```
