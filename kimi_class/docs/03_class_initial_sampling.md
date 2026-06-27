# Class 2: 初始采样 Initial Sampling —— 发出第一束光

> **目标**：1 小时内看懂 `initial_sampling.hlsl` 如何生成第一批 GI 候选样本。
> 
> **Goal**: Understand how the first batch of GI candidate samples is generated.

---

## 阅读文件（按顺序）

1. `shaders/restir_gi/initial_sampling.hlsl`
2. `source/renderer/lighting/restir_gi.cpp` 中的 `InitialSampling(...)` 函数（约 30 行）
3. `kc_half_res.md` —— 半分辨率口诀

---

## 核心概念：初始采样

### 英文口诀

```
At half the screen each thread takes aim,
A random ray with hemisphere fame.
If it hits, read light and shade,
If it misses, sky is displayed.
```

### 中文口诀

```
半屏线程各发一条光，
半球随机方向忙。
命中材质算光照，
未中天空来补偿。
```

---

## 数据流

```mermaid
flowchart LR
    half[halfDepthNormal<br/>半分辨率深度/法线] --> IS[initial_sampling.hlsl]
    prevDepth[prevSceneDepth] --> IS
    history[historyIrradiance] --> IS
    TLAS[Scene RayTracing TLAS] --> IS
    sky[Sky Cube] --> IS
    IS --> rad[candidate radiance<br/>RGBA16F]
    IS --> ray[candidate rayDirection<br/>R32UI]
```

---

## 主函数拆解

```hlsl
[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID)
```

每个线程处理一个半分辨率像素。

### Step 1：读取半分辨率 G-Buffer

```hlsl
Texture2D<uint2> halfDepthNormalTexture = ResourceDescriptorHeap[c_halfDepthNormalTexture];
float depth = asfloat(halfDepthNormalTexture[dispatchThreadID.xy].x);
float3 N = DecodeNormal16x2(halfDepthNormalTexture[dispatchThreadID.xy].y);
```

- `x` 是深度（按 `uint` 存，用 `asfloat` 解释）。
- `y` 是编码后的法线（`EncodeNormal16x2`）。
- `depth == 0.0` 表示背景，直接写 0 并返回。

### Step 2：重建世界位置

```hlsl
float3 worldPos = GetWorldPosition(FullScreenPosition(dispatchThreadID.xy), depth);
```

用 `FullScreenPosition` 把半分辨率坐标映射到全分辨率抖动位置，再反投影。

### Step 3：半球随机采样方向

```hlsl
float2 random = GetVec2STBN(dispatchThreadID.xy, SceneCB.frameIndex);
float3 direction = SampleUniformHemisphere(random, N);
float pdf = 1.0 / (2.0 * M_PI);
```

- `GetVec2STBN`：从 spatio-temporal blue noise 纹理取随机数。
- `SampleUniformHemisphere`：在法线朝上的半球内均匀采样。
- `pdf` 恒定 = `1/(2π)`，这是与 ReSTIR GI 论文一致的最简策略。

### Step 4：发射光线

```hlsl
RayDesc ray;
ray.Origin = worldPos + N * 0.01;  // 沿法线偏移，避免自相交
ray.Direction = direction;
ray.TMin = 0.00001;
ray.TMax = 1000.0;

rt::RayCone cone = rt::RayCone::FromGBuffer(GetLinearDepth(depth));
rt::HitInfo hitInfo = (rt::HitInfo)0;
```

### Step 5：命中处理

```mermaid
flowchart TD
    A[TraceRay] --> B{命中?}
    B -->|是| C[读取材质]
    C --> D[TraceVisibilityRay 到光源]
    D --> E[BRDF × 可见性 × 光照]
    E --> F[GetIndirectDiffuseLighting 读取上一帧间接光]
    F --> G[radiance = emissive + direct + indirect]
    B -->|否| H[skyCube.Sample 天空]
```

关键代码：

```hlsl
float3 brdf = DefaultBRDF(SceneCB.lightDir, -direction, material.worldNormal,
                          material.diffuse, material.specular, roughness);
float3 direct_lighting = brdf * visibility * SceneCB.lightColor *
                         saturate(dot(material.worldNormal, SceneCB.lightDir));
float3 indirect_lighting = GetIndirectDiffuseLighting(hitInfo.position, material);
radiance = material.emissive + direct_lighting + indirect_lighting;
```

---

## GetIndirectDiffuseLighting：向上一帧借光

```hlsl
float3 GetIndirectDiffuseLighting(float3 position, rt::MaterialData material)
{
    if (c_historyIrradiance == INVALID_RESOURCE_INDEX) return 0.0;

    // 1. 把命中点投影到上一帧屏幕空间
    float4 prevClipPos = mul(GetCameraCB().mtxPrevViewProjection, float4(position, 1.0));
    float3 prevNdcPos = GetNdcPosition(prevClipPos);
    float2 prevUV = GetScreenUV(prevNdcPos.xy);

    // 2. 读取上一帧深度，做深度校验
    float prevLinearDepth = GetLinearDepth(prevDepthTexture.SampleLevel(pointSampler, prevUV, 0.0).x);
    if (any(prevUV < 0.0) || any(prevUV > 1.0) ||
        abs(GetLinearDepth(prevNdcPos.z) - prevLinearDepth) > 0.05)
    {
        return 0.0;
    }

    // 3. 返回上一帧 irradiance × 当前材质 diffuse
    float3 irradiance = historyIrradianceTexture.SampleLevel(linearSampler, prevUV, 0).xyz;
    return irradiance * material.diffuse;
}
```

### 意义

- 用上一帧的 denoised irradiance 近似 1-bounce 间接光。
- 这本质上是一个免费的 low-frequency GI cache。
- 若投影失败，则 fallback 为 0（TODO：未来可用 world radiance cache）。

---

## 输出格式

```hlsl
outputRadianceUAV[dispatchThreadID.xy] = float4(radiance, hitInfo.rayT);
outputRayDirectionUAV[dispatchThreadID.xy] = EncodeNormal16x2(direction);
```

| UAV | 格式 | 通道含义 |
|-----|------|----------|
| `outputRadianceUAV` | `RGBA16F` | rgb=radiance, a=hitT |
| `outputRayDirectionUAV` | `R32UI` | 编码后的射线方向 |

---

## C++ 端对应

```cpp
void ReSTIRGI::InitialSampling(IGfxCommandList* pCommandList, RGTexture* halfDepthNormal,
    RGTexture* outputRadiance, RGTexture* outputRayDirection, uint32_t width, uint32_t height)
{
    pCommandList->SetPipelineState(m_pInitialSamplingPSO);

    struct CB { uint halfDepthNormalTexture; uint historyIrradiance;
                uint outputRadianceUAV; uint outputRayDirectionUAV; };
    // ... 填常量缓冲区

    pCommandList->Dispatch(DivideRoudingUp(width, 8), DivideRoudingUp(height, 8), 1);
}
```

注意：线程组分派是 `ceil(width/8), ceil(height/8)`，与 `numthreads(8,8,1)` 对应。

---

## 练习（15 分钟）

1. 在 `initial_sampling.hlsl` 中找到 `ray.Origin = worldPos + N * 0.01;`，解释为什么需要沿法线偏移。
2. 如果把 `SampleUniformHemisphere` 换成余弦加权采样，`pdf` 和 `w` 的计算应如何调整？
3. 解释 `hitInfo.rayT` 为什么保存在 radiance 的 alpha 通道。

---

## 思考题

1. 为什么 `FullScreenPosition` 要做抖动，而不是固定取 2×2 块的左上角？
2. `GetIndirectDiffuseLighting` 做了哪些校验来防止使用错误的历史值？
3. 初始采样阶段的 `radiance` 包含自发光、直接光、间接光，这对后续 reservoir 的 `TargetFunction` 有什么影响？

---

## 自测清单

- [ ] 能画出 initial sampling 的输入输出。
- [ ] 能解释 `pdf = 1/(2π)` 的来源。
- [ ] 能说明 `GetIndirectDiffuseLighting` 的作用和限制。
- [ ] 能找到 C++ 中 constants buffer 的字段与 HLSL cbuffer 的对应关系。
