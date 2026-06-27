# Key Concept: Weighted Reservoir Sampling (WRS)

## English Poem

> Stream of candidates, each with a weight w,  
> Pick one to keep — but with weight in view.  
> The bigger its weight, the more likely it's chosen,  
> The smaller the weight, the more likely it's frozen.  
> Formula's simple: `rand < w / Σ w`,  
> And then we renormalise, and off we all go.  
> The expected value stays true, unbiased and clean,  
> The best Monte-Carlo trick you've ever seen.

## 中文口诀

> 候选随流各有重，
> 摇号比权决雌雄。
> 累计加权归一化，
> 期望无偏是真功。

## Quick Reference

| Question | Answer |
|----------|--------|
| What's the selection test? | `random < w_new / max(sumWeight, 1e-5)` |
| What's the merge test? | Same as update, but with `w_merge = target_pdf * r.W * r.M` |
| What's the unbiased weight? | `W = sumWeight / (M · p̂(sample))` |
| Why does it work? | The expected value of the selected sample's `p̂` equals the average `p̂` of all candidates |
| Common pitfall | Forgetting to divide by `p̂(sample)` when computing `W` — gives biased result |
| Common pitfall 2 | Forgetting to clamp `M` — variance explodes for static frames |

## The math, in 3 lines

Let `R` be the reservoir after seeing N candidates `s_1, ..., s_N` with weights `w_1, ..., w_N` and target function `p̂`. Then:

- `E[p̂(R.sample)] = (1/N) Σ p̂(s_i)` (the target function is unbiased)
- `E[R.W · R.sample] = (1/N) Σ s_i · p̂(s_i) / q(s_i)` (the importance-sampling estimator)
- For uniform proposal `q(s) = 1 / (2π)`, the engine drops the division and the cancellation happens in `W`.

## One-Line Summary

> WRS summarises a stream of weighted candidates with a single chosen sample and a renormalised weight `W` — biased neither by stream order nor by weight magnitude.

## Source pointers

- `minimal_src/shaders/reservoir.h` — the canonical WRS struct.
- Paper: "Spatiotemporal Reservoir Resampling for Real-Time Ray Tracing with Global Illumination" (Ouyang et al., NVIDIA 2021).
