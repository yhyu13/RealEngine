# Class 6: 引擎集成与降噪器 —— ReSTIR 不是孤岛

> **目标**：1 小时内看懂 C++ 端如何串联 5 个 Pass，以及与 `LightingProcessor`、降噪器的交互。
> 
> **Goal**: Understand how the C++ side wires up the 5 passes and integrates with the denoiser.

---

## 阅读文件（按顺序）

1. `source/renderer/lighting/restir_gi.h`
2. `source/renderer/lighting/restir_gi.cpp` 完整读一遍
3. `source/renderer/lighting/lighting_processor.cpp` 中 `AddPass` 与 `CompositeLight`

---

## ReSTIRGI 类总览

```mermaid
flowchart TB
    subgraph ReSTIRGI
        A[Constructor<br/>创建 3 个 PSO]
        B[AddPass<br/>构建 render graph]
        C[InitialSampling]
        D[TemporalResampling]
        E[SpatialResampling ×2]
        F[Resolve]
        G[OnGui]
    end

    A --> B
    B --> C --> D --> E --> F
```

### 类接口

```cpp
class ReSTIRGI
{
public:
    ReSTIRGI(Renderer* pRenderer);
    ~ReSTIRGI();

    void OnGui();
    RGHandle AddPass(RenderGraph* pRenderGraph, RGHandle halfDepthNormal,
                     RGHandle depth, RGHandle linear_depth, RGHandle normal,
                     RGHandle velocity, uint32_t width, uint32_t height);

    IGfxDescriptor* GetOutputIrradianceSRV() const;

private:
    void InitialSampling(...);
    void TemporalResampling(...);
    void SpatialResampling(...);
    void Resolve(...);

    bool InitTemporalBuffers(uint32_t width, uint32_t height);
    void ResetTemporalBuffers();

    Renderer* m_pRenderer;
    IGfxPipelineState* m_pInitialSamplingPSO = nullptr;
    IGfxPipelineState* m_pTemporalResamplingPSO = nullptr;
    IGfxPipelineState* m_pSpatialResamplingPSO = nullptr;

    struct TemporalReservoirBuffer { ... } m_temporalReservoir[2];

    eastl::unique_ptr<class GIDenoiser> m_pDenoiser;
#if RE_PLATFORM_WINDOWS
    eastl::unique_ptr<class GIDenoiserNRD> m_pDenoiserNRD;
#endif

    bool m_bEnable = true;
    bool m_bEnableReSTIR = true;
    enum class DenoiserType { NRD, Custom, None };
    DenoiserType m_denoiserType = ...;
};
```

---

## AddPass 的完整流程

```mermaid
flowchart TD
    Start[AddPass] --> Check{m_bEnable?}
    Check -->|No| ReturnNull[return RGHandle]
    Check -->|Yes| Half[计算 half_width/height]
    Half --> Initial[Pass 1: Initial Sampling]
    Initial --> Enable{m_bEnableReSTIR?}
    Enable -->|No| Resolve[Pass 5: Resolve]
    Enable -->|Yes| Init[InitTemporalBuffers]
    Init --> Temporal[Pass 2: Temporal Resampling]
    Temporal --> Spatial0[Pass 3: Spatial Resampling 0]
    Spatial0 --> Spatial1[Pass 4: Spatial Resampling 1]
    Spatial1 --> Resolve
    Resolve --> Denoiser{denoiserType}
    Denoiser -->|NRD| NRD[GIDenoiserNRD::AddPass]
    Denoiser -->|Custom| Custom[GIDenoiser::AddPass]
    Denoiser -->|None| Output[return resolve output]
    NRD --> OutputHandle
    Custom --> OutputHandle
    Output --> OutputHandle[return indirect_diffuse]
```

---

## Ping-Pong 时域缓冲

```cpp
bool initialFrame = InitTemporalBuffers(half_width, half_height);
eastl::swap(m_temporalReservoir[0], m_temporalReservoir[1]);
```

| 索引 | 含义 |
|------|------|
| `[0]` | 上一帧（读） |
| `[1]` | 当前帧（写） |

每帧交换一次，避免读写冲突。

### TemporalReservoirBuffer 的 4 张纹理

```cpp
struct TemporalReservoirBuffer
{
    eastl::unique_ptr<Texture2D> sampleRadiance; // rgba16f, a: hitT
    eastl::unique_ptr<Texture2D> rayDirection;   // r32ui
    eastl::unique_ptr<Texture2D> depthNormal;    // rg32ui
    eastl::unique_ptr<Texture2D> reservoir;      // rg16f - M/W
};
```

---

## 与 LightingProcessor 的集成

```cpp
RGHandle LightingProcessor::AddPass(...)
{
    RGHandle half_normal_depth = ExtractHalfDepthNormal(pRenderGraph, depth, normal, width, height);

    RGHandle indirect_diffuse = m_pReSTIRGI->AddPass(
        pRenderGraph, half_normal_depth, depth, linear_depth, normal, velocity, width, height);

    return CompositeLight(pRenderGraph, depth, gtao, direct_lighting,
                          indirect_specular, indirect_diffuse, width, height);
}
```

`CompositeLight.hlsl` 中：

```hlsl
#if DIFFUSE_GI
    float3 indirect_diffuse = indirectDiffuseTexture.Sample(...).xyz;
    lighting += diffuse_albedo * ao * indirect_diffuse;
#endif
```

---

## 三种降噪器

| 类型 | 创建平台 | Resolve 需要 | 输出 |
|------|----------|--------------|------|
| `NRD` | Windows | radiance + rayDirection | denoised irradiance |
| `Custom` | 全平台 | SH + variance | denoised SH irradiance |
| `None` | 全平台 | radiance | raw irradiance |

```cpp
#if RE_PLATFORM_WINDOWS
    DenoiserType m_denoiserType = DenoiserType::NRD;
#else
    DenoiserType m_denoiserType = DenoiserType::Custom;
#endif
```

---

## 调试 GUI

```cpp
void ReSTIRGI::OnGui()
{
    if (ImGui::CollapsingHeader("ReSTIR GI"))
    {
        ImGui::Checkbox("Enable##ReSTIR GI", &m_bEnable);
        ImGui::Checkbox("Enable ReSTIR##ReSTIR GI", &m_bEnableReSTIR);
        ImGui::Combo("Denoiser##ReSTIR GI", (int*)&m_denoiserType, "NRD\0Custom\0None\0\0", 3);
    }
}
```

- 切换 `Enable` 或 `Enable ReSTIR` 会 `ResetTemporalBuffers()`。
- 切换 Denoiser 会 `InvalidateHistory()`。

---

## 练习（15 分钟）

1. 在 `restir_gi.cpp` 中数出 `AddPass` 里调用了几次 `pRenderGraph->AddPass`，分别叫什么名字。
2. 为什么 `m_pInitialSamplingPSO`、`m_pTemporalResamplingPSO`、`m_pSpatialResamplingPSO` 可以在构造函数创建，而 Resolve PSO 不行？
3. `GetOutputIrradianceSRV()` 返回的是哪一帧的 irradiance？为什么 initial sampling 需要读它？

---

## 思考题

1. 如果 `m_bEnableReSTIR` 为 false，`AddPass` 会少创建哪些 render graph 节点？
2. `ResetTemporalBuffers()` 只是把 unique_ptr reset 掉，为什么下一帧还能正常工作？
3. 自定义降噪器和 NRD 降噪器在 `Resolve` 阶段分别需要什么额外输出？为什么要这样设计？

---

## 自测清单

- [ ] 能画出 `AddPass` 的完整 render graph 节点图。
- [ ] 能解释 ping-pong buffer 的交换机制。
- [ ] 能说明三种 denoiser 的触发条件与平台限制。
- [ ] 能在 `LightingProcessor` 中找到 ReSTIR 输出被使用的位置。
