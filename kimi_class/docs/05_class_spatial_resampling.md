# Class 4: 空域重采样 Spatial Resampling —— 向邻居借样本

> **目标**：1 小时内看懂如何在屏幕空间合并相邻像素的 reservoir。
> 
> **Goal**: Understand how neighboring reservoirs are merged in screen space.

---

## 阅读文件（按顺序）

1. `shaders/restir_gi/spatial_resampling.hlsl`
2. `source/renderer/lighting/restir_gi.cpp` 中两次 `SpatialResampling(...)` 调用
3. `kc_wrs.md`（复习 Merge）

---

## 核心概念：空域重采样

### 英文口诀

```
Look around in screen-space rings,
Pick good neighbors, let brightness sing.
Skip the ones with depth or normal wrong,
Merge their reservoirs, the image strong.
```

### 中文口诀

```
屏幕空间找邻居，
几何连续才靠近。
亮度高的请进门，
合并蓄水池更清。
```

---

## 数据流

```mermaid
flowchart LR
    A[Temporal Reservoir] --> S0[Spatial Pass 0<br/>radius=16, iter=8]
    S0 --> S1[Spatial Pass 1<br/>radius=8, iter=5]
    S1 --> Resolve
```

---

## 主函数拆解

### Step 1：读取中心像素 reservoir

```hlsl
uint2 pos = dispatchThreadID.xy;
float depth = asfloat(halfDepthNormalTexture[pos].x);
float3 normal = DecodeNormal16x2(halfDepthNormalTexture[pos].y);
float linearDepth = GetLinearDepth(depth);

if (depth == 0.0)
{
    StoreReservoir(pos, (Reservoir)0);
    return;
}

PRNG rng = PRNG::Create(pos, halfScreenSize);
Reservoir Rs = LoadReservoir(pos, depth, normal);
float3 worldPos = GetWorldPosition(FullScreenPosition(pos), depth);
```

### Step 2：两趟参数

```hlsl
const uint maxIterations = c_spatialPass == 0 ? 8 : 5;
const float searchRadius = c_spatialPass == 0 ? 16.0 : 8.0;
float selected_target_p = TargetFunction(Rs.sample.radiance);
```

| Pass | 迭代次数 | 搜索半径 | 作用 |
|------|----------|----------|------|
| 0    | 8        | 16       | 大半径，快速传播好样本 |
| 1    | 5        | 8        | 小半径，精炼局部细节 |

### Step 3：随机采样邻居并过滤

```hlsl
[unroll]
for (uint i = 0; i < maxIterations; ++i)
{
    uint2 qn = clamp(pos + searchRadius * (rng.RandomFloat2() * 2.0 - 1.0), 0, halfScreenSize);

    float depth_qn = asfloat(halfDepthNormalTexture[qn].x);
    float3 normal_qn = DecodeNormal16x2(halfDepthNormalTexture[qn].y);
    float3 worldPos_qn = GetWorldPosition(FullScreenPosition(qn), depth_qn);

    if (length(worldPos - worldPos_qn) > 0.05 * linearDepth ||
        saturate(dot(normal, normal_qn)) < 0.9)
    {
        continue;
    }

    Reservoir Rn = LoadReservoir(qn, depth_qn, normal_qn);

    // just ignore jacobian for performance ...
    float target_p = TargetFunction(Rn.sample.radiance);

    // and ignore visibility for performance ...

    if (Rs.Merge(Rn, target_p, rng.RandomFloat()))
    {
        selected_target_p = target_p;
    }
}
```

### 邻居过滤条件

| 条件 | 阈值 | 含义 |
|------|------|------|
| 世界位置差 | `> 0.05 * linearDepth` | 不在同一表面 |
| 法线点积 | `< 0.9` | 表面朝向差异大 |

### 简化为性能牺牲精度

```hlsl
// just ignore jacobian for performance ...
// and ignore visibility for performance ...
```

- **忽略 Jacobian**：邻居的样本方向是在邻居像素采样的，转换到当前像素应有 solid-angle 修正。忽略会引入偏差，但省一次重投影。
- **忽略 visibility**：不检查邻居样本对当前像素是否可见。若被遮挡，会引入光泄漏（light leaking）。

### Step 4：写回

```hlsl
Rs.W = Rs.sumWeight / max(0.00001, Rs.M * selected_target_p);
StoreReservoir(pos, Rs);
```

---

## C++ 端对应

```cpp
auto spatial_reuse_pass0 = pRenderGraph->AddPass<SpatialReusePassData>(
    "ReSTIR GI - spatial resampling", RenderPassType::Compute, ...);

auto spatial_reuse_pass1 = pRenderGraph->AddPass<SpatialReusePassData>(
    "ReSTIR GI - spatial resampling", RenderPassType::Compute, ...);
```

两次调用唯一区别是 `pass_index`（0 或 1），shader 内据此选择参数。

---

## 练习（15 分钟）

1. 画一张表格对比 Pass 0 和 Pass 1 的 `maxIterations` 和 `searchRadius`。
2. 假设 Pass 0 有 8 个邻居，其中 3 个因几何不连续被过滤，最终 `Rs.M` 大约会变成多少？
3. 解释 `selected_target_p` 为什么要在 `Merge` 成功后更新。

---

## 思考题

1. 为什么空域重采样要做两趟，而不是一次用半径 16 迭代 13 次？
2. 忽略 Jacobian 在什么场景下偏差最明显？
3. 忽略 visibility 会导致什么视觉 artifact？能想到一个具体例子吗？
4. 如果增大 `searchRadius` 但减小 `maxIterations`，会有什么权衡？

---

## 自测清单

- [ ] 能解释空域重采样的两趟参数差异。
- [ ] 能列出两个邻居过滤条件。
- [ ] 能解释为什么忽略 Jacobian 和 visibility。
- [ ] 能在 C++ 代码中找到两次 `SpatialResampling` 调用并指出 `pass_index`。
