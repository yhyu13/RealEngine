# Class 3: 时域重采样 Temporal Resampling —— 向上一帧借样本

> **目标**：1 小时内看懂如何把上一帧的 reservoir 复用到当前帧，并做历史有效性校验。
> 
> **Goal**: Understand temporal reservoir reuse and history validation.

---

## 阅读文件（按顺序）

1. `shaders/restir_gi/temporal_resampling.hlsl`
2. `source/renderer/lighting/restir_gi.cpp` 中 `TemporalResampling(...)` 函数
3. `kc_reservoir.md`（复习 Merge）

---

## 核心概念：时域重采样

### 英文口诀

```
Look back in time with velocity's guide,
Load old reservoir, check side by side.
If depth and normal still agree,
Merge their light, and brighter see.
```

### 中文口诀

```
速度矢量追上一帧，
老蓄水池请进门。
深度法线都匹配，
合并样本光更真。
```

---

## 数据流

```mermaid
flowchart LR
    A[Candidate Radiance<br/>当前候选] --> T[temporal_resampling.hlsl]
    B[History Reservoir<br/>上一帧蓄水池] --> T
    V[Velocity RT] --> T
    half[halfDepthNormal] --> T
    T --> C[Temporal Reservoir<br/>当前帧时域蓄水池]
```

---

## 主函数拆解

### Step 1：读取当前像素信息

```hlsl
uint2 pos = dispatchThreadID.xy;
uint2 fullscreenPos = FullScreenPosition(pos);

float depth = asfloat(halfDepthNormalTexture[pos].x);
float3 normal = DecodeNormal16x2(halfDepthNormalTexture[pos].y);

if (depth == 0.0)
{
    StoreTemporalReservoir(pos, (Reservoir)0, depth, normal);
    return;
}
```

背景像素直接写空 reservoir。

### Step 2：加载当前候选样本

```hlsl
Sample S = LoadInitialSample(pos);
float3 worldPos = GetWorldPosition(fullscreenPos, depth);
```

### Step 3：重投影到上一帧

```hlsl
Texture2D velocityTexture = ResourceDescriptorHeap[c_velocity];
float2 velocity = velocityTexture[fullscreenPos].xy;
float2 prevUV = GetScreenUV(fullscreenPos, SceneCB.rcpRenderSize) - velocity * float2(0.5, -0.5);
bool outOfBound = any(prevUV < 0.0) || any(prevUV > 1.0);
```

- `velocity` 通常以 UV 空间存储。
- 注意 `velocity.y` 的符号处理 `float2(0.5, -0.5)`，与引擎坐标系约定有关。

### Step 4：加载并校验历史 reservoir

```hlsl
uint2 prevPos = (uint2)floor(prevUV * SceneCB.renderSize);
uint2 prevHalfPos = (uint2)floor(prevUV * halfScreenSize);
R = LoadTemporalReservoir(prevHalfPos);

float prevDepth = asfloat(historyReservoirDepthNormal[prevHalfPos].x);
float3 prevNormal = DecodeNormal16x2(historyReservoirDepthNormal[prevHalfPos].y);

float4 clipPos = float4((prevUV * 2.0 - 1.0) * float2(1.0, -1.0), prevDepth, 1.0);
float4 prevWorldPos = mul(GetCameraCB().mtxPrevViewProjectionInverse, clipPos);
prevWorldPos.xyz /= prevWorldPos.w;

bool invalid = c_bHistoryInvalid;
invalid |= length(worldPos - prevWorldPos.xyz) > 0.1 * GetLinearDepth(depth);
invalid |= saturate(dot(normal, prevNormal)) < 0.8;

if (invalid)
{
    R.sample = S;
    R.sumWeight = R.M = 0;
}
```

### 校验条件解释

| 条件 | 阈值 | 含义 |
|------|------|------|
| `c_bHistoryInvalid` | true/false | 显式重置历史（分辨率变化/切换开关） |
| 世界位置差 | `> 0.1 * linearDepth` | 防止物体移动或遮挡变化 |
| 法线点积 | `< 0.8` | 法线夹角大于约 37°，视为不同表面 |

---

## Step 5：合并当前候选样本

```hlsl
float target_p_q = TargetFunction(S.radiance);
float p_q = 1.0 / (2.0 * M_PI);
float w = target_p_q /*/ p_q*/;

R.Update(S, w, rng.RandomFloat());
R.W = R.sumWeight / max(0.00001, R.M * TargetFunction(R.sample.radiance));
R.M = min(R.M, 30.0);
```

### 注意点

- `w` 中 `p_q` 被注释掉：因为 uniform hemisphere 的 `pdf` 是常数，合并时会约掉，所以只保留 `target_p_q`。
- `R.W` 用当前选中样本的 target PDF 重新归一化。
- `R.M` 上限 30，避免历史过老导致 ghosting。

---

## Step 6：写回当前帧时域 reservoir

```hlsl
void StoreTemporalReservoir(uint2 pos, Reservoir R, float depth, float3 normal)
{
    reservoirDepthNormalTexture[pos] = uint2(asuint(depth), EncodeNormal16x2(normal));
    reservoirSampleRadianceTexture[pos] = float4(R.sample.radiance, R.sample.hitT);
    reservoirRayDirectionTexture[pos] = R.sample.rayDirection;
    reservoirTexture[pos] = float2(R.M, R.W);
}
```

把当前帧的 depth/normal 也写进 `depthNormalTexture`，用于下一帧校验。

---

## C++ 端对应

```cpp
auto temporal_reuse_pass = pRenderGraph->AddPass<TemporalReusePassData>(
    "ReSTIR GI - temporal resampling", RenderPassType::Compute,
    [&](TemporalReusePassData& data, RGBuilder& builder)
    {
        // 读 candidate / velocity / history reservoir
        // 写 current reservoir (ping-pong 到 m_temporalReservoir[1])
    },
    [=](const TemporalReusePassData& data, IGfxCommandList* pCommandList)
    {
        TemporalResampling(..., initialFrame);
    });
```

注意 `eastl::swap(m_temporalReservoir[0], m_temporalReservoir[1])` 在每帧开始时交换读写缓冲。

---

## 练习（15 分钟）

1. 在 `temporal_resampling.hlsl` 中圈出所有历史无效化条件。
2. 假设当前候选非常亮但历史 reservoir `M=30`，`Update` 选中当前候选的概率大约是多少？写出公式。
3. 为什么 `StoreTemporalReservoir` 要把当前 depth/normal 也写进去？

---

## 思考题

1. `velocity` 的 `y` 分量为什么要取 `-0.5`？这与 DirectX 的 UV 坐标系有什么关系？
2. 如果去掉 `R.M = min(R.M, 30.0)`，在动态场景中会出现什么问题？
3. 校验失败时把 `R.sumWeight = R.M = 0`，但 `R.sample = S`，这样 `R.W` 在下一步计算会得到什么值？这是否合理？

---

## 自测清单

- [ ] 能解释重投影公式 `prevUV = currentUV - velocity * ...`。
- [ ] 能列出三个历史无效化条件。
- [ ] 能解释 `w` 为什么只保留 `target_p_q`。
- [ ] 能画出 ping-pong buffer 的交换时序。
