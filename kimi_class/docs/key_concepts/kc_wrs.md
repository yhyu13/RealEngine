# Key Concept: Weighted Reservoir Sampling 加权蓄水池采样

## English Poem

```
Weight each sample as it arrives,
Add to the sum where hope survives.
A random roll, a simple test,
Replace the old with maybe the best.
Merge two pools, combine their might,
And estimate the final light.
```

## 中文口诀

```
样本按权来排队，
累计权重慢慢堆。
随机数 roll 决定是否换，
合并两池再估算。
```

## Quick Reference

| 操作 | 公式/代码 | 作用 |
|------|-----------|------|
| Update | `sumWeight += w; M += 1; if (rand < w/sumWeight) sample = new;` | 单样本加入 |
| Merge | `Update(r.sample, target_pdf * r.W * r.M, rand); M = M0 + r.M;` | 两池合并 |
| 计算 W | `W = sumWeight / (M * targetPDF)` | 无偏归一化 |
| target PDF | `Luminance(radiance)` | 越亮越重要 |

## One-Line Summary

> **WRS = 以样本权重为概率随机替换，最终保留一个近似按权重分布的样本。**
>
> **WRS = update a reservoir by replacing the stored sample with probability proportional to its weight, yielding one sample that follows the weight distribution.**

## 算法流程图

```mermaid
flowchart TD
    A[新样本 s_new<br/>权重 w_new] --> B[sumWeight += w_new]
    B --> C[M += 1]
    C --> D{rand < w_new / sumWeight?}
    D -->|Yes| E[sample = s_new]
    D -->|No| F[保持原 sample]
    E --> G[返回]
    F --> G
```

## 纸上演算示例

| 步骤 | 输入 | sumWeight | M | 随机数 | 是否替换 | 当前 sample |
|------|------|-----------|---|--------|----------|-------------|
| 1 | w=1.0 | 1.0 | 1 | 0.2 | 是（0.2 < 1.0） | A |
| 2 | w=3.0 | 4.0 | 2 | 0.8 | 否（0.8 > 0.75） | A |
| 3 | w=2.0 | 6.0 | 3 | 0.5 | 否（0.5 > 0.333）| A |

---

## 记忆要点

- WRS 的伟大之处：**只保留一个样本，却能近似任意权重分布**。
- `w_new / sumWeight` 这个概率保证最终选中概率正比于权重。
- Merge 时把另一个 reservoir 当作一个“打包好的样本”，权重为 `target_pdf * r.W * r.M`。
