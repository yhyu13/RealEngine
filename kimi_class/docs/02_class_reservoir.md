# Class 1: 蓄水池 Reservoir —— 样本的“优胜者”

> **目标**：1 小时内理解 Weighted Reservoir Sampling（WRS）算法及其实现。
> 
> **Goal**: Understand Weighted Reservoir Sampling and its implementation in one hour.

---

## 阅读文件（按顺序）

1. `shaders/restir_gi/reservoir.hlsli` —— 数据结构 + WRS 核心
2. `kc_reservoir.md` —— 口诀卡片
3. `kc_wrs.md` —— 口诀卡片
4. `source/renderer/lighting/restir_gi.h` —— 看 `TemporalReservoirBuffer` 如何拆成 4 张纹理

---

## 核心概念：Reservoir

### 英文口诀

```
A reservoir holds one lucky light,
With M and W it keeps things right.
Add every sample, update with chance,
Then merge with neighbors, watch radiance dance.
```

### 中文口诀

```
蓄水池里存一束光，
M 记样本 W 加权。
新样本来按概率换，
合并邻居亮堂堂。
```

### 数据结构

```hlsl
struct Sample
{
    float3 radiance;   // 样本颜色（命中点的光照）
    float  hitT;       // 命中距离
    uint   rayDirection; // 编码后的射线方向
};

struct Reservoir
{
    Sample sample;     // 当前选中的“优胜样本”
    float  sumWeight;  // 累计权重和
    float  M;          // 参与采样的样本总数
    float  W;          // 平均权重 = sumWeight / (M * targetPDF)
};
```

```mermaid
flowchart LR
    subgraph Reservoir[Reservoir 蓄水池]
        S[Sample 优胜样本]
        sum[sumWeight 权重和]
        M[M 样本数]
        W[W 平均权重]
    end

    S --> W
    sum --> W
    M --> W
```

---

## Update：加入一个新样本

```hlsl
bool Update(Sample s_new, float w_new, float random)
{
    sumWeight += w_new;
    M += 1;

    if (random < w_new / max(sumWeight, 0.00001))
    {
        sample = s_new;
        return true;
    }

    return false;
}
```

### 算法步骤

1. **累加权重**：`sumWeight += w_new`
2. **计数加一**：`M += 1`
3. **按概率替换**：用随机数 `random ~ U(0,1)`，若 `random < w_new / sumWeight`，则替换当前 `sample` 为 `s_new`。

### 为什么这样能无偏？

每个样本被选中的概率正比于它的权重。经过 `M` 次更新后，最终 `sample` 的分布近似于 `p(x) ∝ w(x)`。

---

## Merge：合并两个蓄水池

```hlsl
bool Merge(Reservoir r, float target_pdf, float random)
{
    float M0 = M;
    bool updated = Update(r.sample, target_pdf * r.W * r.M, random);
    M = M0 + r.M;

    return updated;
}
```

### 算法步骤

1. 把另一个 reservoir 的“优胜样本”当作一个新样本。
2. 它的等效权重是 `target_pdf * r.W * r.M`。
3. 合并后总样本数 `M = M0 + r.M`。

> 注意：这里 `target_pdf` 是当前像素对邻居样本的目标函数值，体现了 MIS（多重重要性采样）思想。

---

## Target Function 目标函数

```hlsl
float TargetFunction(float3 radiance)
{
    return Luminance(radiance);
}
```

### 含义

- 样本越亮，越值得被选中。
- 代码中把 `brdf * NdotL` 注释掉了，只保留亮度，更稳定、更简单。

---

## FullScreenPosition：半分辨率 → 全分辨率

```hlsl
uint2 FullScreenPosition(uint2 halfScreenPos)
{
    static const uint2 offsets[4] = { uint2(1,1), uint2(1,0), uint2(0,0), uint2(0,1) };
    return halfScreenPos * 2 + offsets[SceneCB.frameIndex % 4];
}
```

### 作用

- 每个半分辨率像素对应全屏一个 2×2 块。
- 用 `frameIndex % 4` 在四种子像素之间循环抖动，避免固定网格走样。

---

## 练习（15 分钟）

### 纸上演算 WRS

给定样本和权重：

| 样本 | 权重 w |
|------|--------|
| A    | 1.0    |
| B    | 3.0    |
| C    | 2.0    |

随机数序列：0.2, 0.8, 0.5。

请按 `Update` 算法模拟，写出每一步的 `sumWeight`、`M` 和最终 `sample`。

<details>
<summary>参考答案</summary>

- 初始：`sumWeight=0`，`M=0`，`sample=null`
- 处理 A：`sumWeight=1.0`，`M=1`；`0.2 < 1.0/1.0`，选中 A。
- 处理 B：`sumWeight=4.0`，`M=2`；`0.8 < 3.0/4.0=0.75`？否，保持 A。
- 处理 C：`sumWeight=6.0`，`M=3`；`0.5 < 2.0/6.0≈0.333`？否，保持 A。
- 结果：`sample = A`。

如果第三次随机数改为 0.2，则 C 会替换 A。
</details>

---

## 思考题

1. 为什么 `Update` 中的阈值是 `w_new / sumWeight` 而不是 `w_new / maxWeight`？
2. `Merge` 时为什么用 `target_pdf * r.W * r.M` 作为等效权重？
3. 如果所有样本权重相等，WRS 退化成什么采样方式？

---

## 自测清单

- [ ] 能写出 `Reservoir` 的四个字段及含义。
- [ ] 能解释 `Update` 为什么是无偏的。
- [ ] 能解释 `Merge` 中 `M = M0 + r.M` 的物理意义。
- [ ] 能解释 `TargetFunction` 为什么选亮度。
