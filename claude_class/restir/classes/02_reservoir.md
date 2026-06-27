# ReSTIR GI — Class 2: The Reservoir Data Model

## Goal

After ~1 hour, you should be able to **write the `Reservoir` struct from memory**, recite the WRS update rule, and explain what `M` and `W` represent mathematically.

## Files to read (in order)

1. `minimal_src/shaders/reservoir.h` — the entire data model in one file.
2. `key_concepts/kc_01_reservoir.md` — the poem form.

## Key concept: 4 fields = 1 streaming estimator

A `Reservoir` is a tiny struct that summarizes a stream of weighted samples with just **4 fields**:

```cpp
struct Sample {
    float3 radiance;   // the chosen sample's value
    float  hitT;       // hit distance (for variance / reprojection)
    uint   rayDir;     // octahedral-encoded direction
};

struct Reservoir {
    Sample sample;     // the sample currently "selected" by WRS
    float  sumWeight;  // Σ w_i over all candidates seen so far
    float  M;          // count of candidates seen
    float  W;          // unbiased contribution weight
};
```

The two operations you will use everywhere are:

```cpp
// Streaming update — keep one sample out of N candidates
bool Update(Sample s_new, float w_new, float random) {
    sumWeight += w_new;
    M += 1;
    if (random < w_new / max(sumWeight, 1e-5)) {
        sample = s_new;
        return true;        // we just overwrote the reservoir
    }
    return false;
}

// Merge with another reservoir — the heart of temporal + spatial reuse
bool Merge(Reservoir r, float target_pdf, float random) {
    float M0 = M;
    bool updated = Update(r.sample, target_pdf * r.W * r.M, random);
    M = M0 + r.M;           // M accumulates across merges
    return updated;
}
```

`M` is clamped to 30 in the engine to bound the contribution-weight variance — a static frame would otherwise accumulate `M` indefinitely and the renormalised `W` would drift to 0.

## 中文口诀

> 候选入池有重权，
> 摇号选中存心间。
> 汇流合池加权并，
> 缩尺三十稳方差。

## Quick reference

| Field | Meaning | Updated when? |
|---|---|---|
| `sample` | The currently-selected sample | When random < w_new / sumWeight |
| `sumWeight` | Σ w_i of all candidates ever merged | `+= w_new` on every Update |
| `M` | Total candidates ever merged | `+= 1` on Update, `+= r.M` on Merge |
| `W` | Unbiased average weight = sumWeight / (M · p̂(s)) | Recomputed at end of each pass |

## The math, briefly

If `p̂(s)` is your target function (here, the luminance of the radiance), and the new candidate's proposal pdf is `q(s)`, then `w_new = p̂(s) / q(s)`. The reservoir estimator's expectation is `E[W · s] ≈ (1/N) Σ s_i · p̂(s_i) / q(s_i)`, which is the standard importance-sampling integral.

For ReSTIR GI, the paper sets `q(s) = 1 / (2π)` (uniform hemisphere), and the engine omits the division by `q` (so the effective `w` is just `p̂(s)`). The renormalisation `W = sumWeight / (M · p̂(sample))` cancels the missing `q` at the end.

## Exercise (15 min)

1. On paper, write the `Reservoir` struct, the `Update` method, and the `Merge` method.
2. Trace through a 2-iteration temporal merge: candidate A has `w=0.5`, candidate B has `w=0.2`, both random numbers are 0.3. What does the reservoir hold after each Update?
3. Why is the merge formula `target_pdf * r.W * r.M` and not just `target_pdf`?

## Mental check

- [ ] I can write the `Update` method from memory.
- [ ] I can write the `Merge` method from memory.
- [ ] I can explain why `W` is recomputed at the end of the pass, not stored per-merge.
- [ ] I know that `M` is clamped to 30 to bound variance.
- [ ] I understand that the "target function" `p̂` is just the luminance of the radiance.

## Read on

→ `03_initial_sampling.md` — how a new candidate sample is generated.
