# Key Concept: Reservoir 蓄水池

## English Poem

```
A reservoir is a tiny cup,
That holds one sample, standing up.
It counts them all in M so tall,
And W keeps the average small.
When new lights come, it tries its luck,
With weighted chance it picks or ducks.
```

## 中文口诀

```
蓄水池小只存一束光，
M 记总数 W 记均量。
新样本来按权重抢，
优胜者留下继续唱。
```

## Quick Reference

| 字段 | 类型 | 含义 | 在哪里用 |
|------|------|------|----------|
| `sample` | `Sample` | 当前选中的优胜样本 | 被 resolve 输出 |
| `sample.radiance` | `float3` | 样本颜色 | Resolve 加权 |
| `sample.hitT` | `float` | 命中距离 | NRD / 可视化 |
| `sample.rayDirection` | `uint` | 编码方向 | Resolve / NRD |
| `sumWeight` | `float` | 累计权重 | 计算 W |
| `M` | `float` | 参与过的样本总数 | 历史置信度 |
| `W` | `float` | 平均权重 | Merge 时归一化 |

## One-Line Summary

> **Reservoir = 一个保存当前最优样本及其统计量（M/W）的数据结构。**
>
> **A reservoir is a data structure that keeps the current best sample plus its statistics (M/W).**

## 最小代码片段

```hlsl
struct Reservoir
{
    Sample sample;
    float  sumWeight;
    float  M;
    float  W;
};
```

## 记忆要点

- 一个 reservoir 最终只存 **一个** 样本。
- `M` 表示“我见过多少样本”。
- `W` 表示“这些样本的平均权重”。
- `M × W` 在 Merge 时作为等效样本数使用。
