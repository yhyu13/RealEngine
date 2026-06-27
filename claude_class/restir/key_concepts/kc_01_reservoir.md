# Key Concept: The Reservoir (Weighted Reservoir Sampling)

## English Poem

> A reservoir keeps a single chosen sample,  
> with a sum of weights, an M that's a sample.  
> Random < w / sumWeight — that's the test,  
> pick the new one, or keep the rest.  
> Merge with another, with weights re-mixed,  
> M grows by r.M, the sum accumulates, fixed.  
> Then renormalise: W = sum / (M · p̂),  
> Clamp M at 30 so the variance is fair.

## 中文口诀

> 候选入池有重权，
> 摇号选中存心间。
> 汇流合池加权并，
> 缩尺三十稳方差。

## Quick Reference

| Question | Answer |
|----------|--------|
| What are the 4 fields? | `sample`, `sumWeight`, `M`, `W` |
| What is `M`? | Count of candidates ever merged into this reservoir |
| What is `W`? | Unbiased contribution weight = `sumWeight / (M · p̂(s))` |
| What is the WRS update test? | `random < w_new / max(sumWeight, 1e-5)` |
| Why clamp M ≤ 30? | Bound the contribution-weight variance for stable convergence |
| Merge formula | `Update(r.sample, target_pdf * r.W * r.M, random)`, then `M += r.M` |
| Target function `p̂(s)` for GI | The luminance of the radiance at the hit point |

## One-Line Summary

> A reservoir is a 4-field streaming estimator: every Update adds `w_new` to `sumWeight`, increments `M`, and probabilistically overwrites the selected sample — letting N independent candidates be summarised by one entry with unbiased expectation.

## Source pointers

- `minimal_src/shaders/reservoir.h` — the canonical struct + `Update` + `Merge` (engine: `shaders/restir_gi/reservoir.hlsli`).
- `classes/02_reservoir.md` — full lesson.
