# Class 5: 合并 Resolve —— 从半分辨率回到全分辨率

> **目标**：1 小时内看懂 `restir_resolve.hlsl` 如何上采样并输出 irradiance / SH / ray direction。
> 
> **Goal**: Understand the resolve pass: upsampling and output formatting.

---

## 阅读文件（按顺序）

1. `shaders/restir_gi/restir_resolve.hlsl`
2. `source/renderer/lighting/restir_gi.cpp` 中 `Resolve(...)` 函数
3. `kc_target_function.md`

---

## 核心概念：Resolve

### 英文口诀

```
From half to full the pixels grow,
Bilinear weights with depth in tow.
Reservoir M and W blend bright,
Then SH or ray, the denoiser's right.
```

### 中文口诀

```
半分辨率变全屏，
双边权重按深度。
M 和 W 来加权，
输出 SH 或射线。
```

---

## 数据流

```mermaid
flowchart LR
    rad[radiance<br/>RGBA16F] --> R[restir_resolve.hlsl]
    ray[rayDirection<br/>R32UI] --> R
    res[reservoir<br/>RG16F] --> R
    depth[depth] --> R
    normal[normal] --> R
    half[halfDepthNormal] --> R
    R --> out1[irradiance<br/>RGBA16F]
    R --> out2[SH<br/>RGBA32UI]
    R --> out3[rayDirection<br/>R32UI]
    R --> var[variance<br/>R8UNORM]
```

---

## 主函数拆解

### Step 1：读取全分辨率 G-Buffer

```hlsl
uint2 pos = dispatchThreadID.xy;
float depth = depthTexture[pos];
float3 N = DecodeNormal(normalTexture[pos].xyz);

if (depth == 0.0)
{
    outputTexture[pos] = 0;
    return;
}
```

### Step 2：准备半分辨率双线性采样

```hlsl
uint2 halfRenderSize = (SceneCB.renderSize + 1) / 2;
Bilinear bilinearFilter = GetBilinearFilter(uv, halfRenderSize);
SamplerState pointSampler = SamplerDescriptorHeap[SceneCB.pointClampSampler];
float2 gatherUV = (bilinearFilter.origin + 1.0) / halfRenderSize;
```

### Step 3：读取 4 个邻居的 M 和 W

```hlsl
#if ENABLE_RESTIR
    float4 M = reservoirTexture.GatherRed(pointSampler, gatherUV);
    float4 W = reservoirTexture.GatherGreen(pointSampler, gatherUV);
#else
    float4 M = 1.0;
    float4 W = 1.0;
#endif
```

`GatherRed/Green` 一次纹理 Gather 拿到 2×2 邻域四个值。

### Step 4：计算深度/法线感知权重

```hlsl
float ComputeCustomWeight(float depth, float3 normal, float sampleDepth, float3 sampleNormal)
{
    float linearDepth = GetLinearDepth(depth);
    float linearSampleDepth = GetLinearDepth(sampleDepth);
    float depthWeight = exp(-abs(linearDepth - linearSampleDepth));
    float normalWeight = saturate(dot(normal, sampleNormal));
    return depthWeight * normalWeight;
}
```

```mermaid
flowchart LR
    depthDiff[深度差] --> dw[depthWeight<br/>exp(-|Δdepth|)]
    normalDot[法线点积] --> nw[normalWeight<br/>saturate(dot)]
    dw --> cw[customWeight]
    nw --> cw
```

### Step 5：加权合并 radiance

```hlsl
float4 radiance00 = radianceTexture[...] * W.w;
float4 radiance10 = radianceTexture[...] * W.z;
...
float4 bilinearWeights = GetBilinearCustomWeights(bilinearFilter, customWeights);

#if OUTPUT_SH
    // 投影到球谐
#else
    float4 radiance = ApplyBilinearCustomWeights(radiance00, radiance10, radiance01, radiance11, bilinearWeights);
    outputTexture[pos] = radiance;
#endif
```

---

## 输出分支

### 分支 A：`OUTPUT_SH`（自定义降噪器）

```hlsl
SH sh00, sh10, sh01, sh11;
sh00.Project(radiance00.xyz, rayDirection00);
...
SH sh = ApplyBilinearCustomWeights(sh00, sh10, sh01, sh11, bilinearWeights);
outputTexture[pos] = PackSH(sh);

float sampleCount = ApplyBilinearCustomWeights(M.w, M.z, M.x, M.y, bilinearWeights);
outputVarianceTexture[pos] = square(1.0 - saturate(sampleCount / 500.0));
```

- 把 radiance 按方向投影到 2 阶球谐（SH）。
- 用 `M` 估计方差：样本越多，方差越小。
- 自定义降噪器后续做时域/空域累积。

### 分支 B：`OUTPUT_RAYDIRECTION`（NRD）

```hlsl
float3 direction = ApplyBilinearCustomWeights(rayDirection00, rayDirection10, rayDirection01, rayDirection11, bilinearWeights);
RWTexture2D<uint> outputRayDirectionTexture = ResourceDescriptorHeap[c_outputRayDirectionTexture];
outputRayDirectionTexture[pos] = EncodeNormal16x2(normalize(direction));
```

- 输出混合后的射线方向给 NRD ReBLUR Diffuse SH 降噪器。

### 分支 C：None

直接输出 `radiance`（无降噪）。

---

## C++ 端对应

```cpp
void ReSTIRGI::Resolve(...)
{
    eastl::vector<eastl::string> defines;
    if (m_bEnableReSTIR) defines.push_back("ENABLE_RESTIR=1");
    if (m_denoiserType == DenoiserType::Custom) defines.push_back("OUTPUT_SH=1");
    else if (m_denoiserType == DenoiserType::NRD) defines.push_back("OUTPUT_RAYDIRECTION=1");

    GfxComputePipelineDesc desc;
    desc.cs = m_pRenderer->GetShader("restir_gi/restir_resolve.hlsl", "main", GfxShaderType::CS, defines);
    IGfxPipelineState* pso = m_pRenderer->GetPipelineState(desc, "ReSTIR GI/resolve PSO");

    pCommandList->SetPipelineState(pso);
    // ... constants
    pCommandList->Dispatch(DivideRoudingUp(width, 8), DivideRoudingUp(height, 8), 1);
}
```

Resolve PSO 是运行时根据 denoiser 类型创建的，因为分支太多不适合预创建。

---

## 三种 Denoiser 路径

```mermaid
flowchart TD
    Resolve --> NRD{denoiserType}
    NRD -->|NRD| N[GIDenoiserNRD<br/>ReBLUR Diffuse SH]
    NRD -->|Custom| C[GIDenoiser<br/>recurrent blur]
    NRD -->|None| O[直接输出]
```

| Denoiser | 平台 | Resolve 输出 | 说明 |
|----------|------|--------------|------|
| NRD      | Windows | radiance + rayDirection | NVIDIA Real-Time Denoiser |
| Custom   | 跨平台 | SH + variance | 自研 recurrent blur |
| None     | 任意 | radiance | 无降噪，噪点明显 |

---

## 练习（15 分钟）

1. 解释 `ComputeCustomWeight` 中为什么用 `exp(-abs(linearDepth - linearSampleDepth))`。
2. 在 `OUTPUT_SH` 分支中，方差为什么与 `sampleCount / 500.0` 成反比？
3. 如果关闭 `ENABLE_RESTIR`，每个像素的 `M` 和 `W` 是多少？最终效果与普通 path tracing 单样本有何异同？

---

## 思考题

1. 为什么 Resolve 在全分辨率而不是半分辨率？
2. `GatherRed` 的返回值 `M.w, M.z, M.x, M.y` 的 swizzle 顺序为什么不是 `x, y, z, w`？
3. 自定义降噪器和 NRD 都需要“方向”信息，为什么前者用 SH 后者用 rayDirection？

---

## 自测清单

- [ ] 能解释 `customWeight` 与 `bilinearWeights` 的区别。
- [ ] 能列出三种 denoiser 路径的输出格式。
- [ ] 能解释 `ENABLE_RESTIR` 关闭时退化成什么行为。
- [ ] 能找到 C++ 中 `defines` 与 HLSL 中 `#if` 的对应关系。
