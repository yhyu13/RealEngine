# Class 0: ReSTIR GI 架构总览 / Architecture Mental Map

> **目标**：10 分钟建立整体印象，知道 ReSTIR GI 在 `RealEngine` 中的位置和主要数据流。
> 
> **Goal**: Build a 10-minute mental map of where ReSTIR GI lives and how data flows.

---

## 1. ReSTIR GI 在渲染管线中的位置

```mermaid
flowchart TB
    subgraph BasePass
        depth[Depth RT]
        normal[Normal RT]
        diffuse[Diffuse Albedo RT]
        velocity[Velocity RT]
    end

    depth --> half[extract_half_depth_normal.hlsl]
    normal --> half

    half --> restir[ReSTIRGI::AddPass]
    depth --> restir
    normal --> restir
    velocity --> restir

    restir --> denoiser[Denoiser<br/>NRD / Custom / None]
    denoiser --> composite[CompositeLight.hlsl]
    diffuse --> composite

    composite --> sceneColor[SceneColor RT]
```

**一句话**：ReSTIR 从 G-Buffer 拿 `depth/normal/velocity`，输出 `indirect_diffuse` 给最终合成。

---

## 2. ReSTIR GI 内部五阶段

```mermaid
flowchart LR
    subgraph HalfRes[Half Resolution 半分辨率]
        A[Initial Sampling<br/>初始采样] --> B[Temporal Resampling<br/>时域重采样]
        B --> C1[Spatial Resampling 0]
        C1 --> C2[Spatial Resampling 1]
    end

    subgraph FullRes[Full Resolution 全分辨率]
        D[Resolve<br/>合并/上采样]
    end

    A --> |candidate<br/>radiance + rayDir| B
    B --> |temporal<br/>reservoir| C1
    C1 --> |spatial<br/>reservoir| C2
    C2 --> |reservoir + radiance| D

    D --> |irradiance / SH / rayDir| Denoiser
```

| Pass | 中文 | 输入 | 输出 | 关键文件 |
|------|------|------|------|----------|
| Initial Sampling | 初始采样 | halfDepthNormal, prevDepth, historyIrradiance | candidate radiance, candidate rayDir | `initial_sampling.hlsl` |
| Temporal Resampling | 时域重采样 | candidate, velocity, history reservoir | temporal reservoir | `temporal_resampling.hlsl` |
| Spatial Resampling 0 | 空域重采样 0 | temporal reservoir | spatial reservoir 0 | `spatial_resampling.hlsl` |
| Spatial Resampling 1 | 空域重采样 1 | spatial reservoir 0 | spatial reservoir 1 | `spatial_resampling.hlsl` |
| Resolve | 合并 | reservoir, radiance, rayDir, depth, normal | irradiance / SH / rayDir | `restir_resolve.hlsl` |

---

## 3. C++ 类职责

```mermaid
flowchart TB
    Renderer --> LP[LightingProcessor]
    LP --> RD[ReSTIRGI]
    LP --> DL[DirectLighting]
    LP --> HS[HybridStochasticReflection]

    RD --> DenoiserNRD[GIDenoiserNRD<br/>Windows]
    RD --> DenoiserCustom[GIDenoiser<br/>Cross-platform]
    RD --> DenoiserNone[None]

    RD -.-> |historyIrradiance| RD
```

| 类 | 职责 | 关键文件 |
|----|------|----------|
| `LightingProcessor` | 拥有并调度所有光照 Pass | `lighting_processor.h/.cpp` |
| `ReSTIRGI` | 创建 PSO、构建 render graph、分派 5 个 Pass | `restir_gi.h/.cpp` |
| `GIDenoiser` | 自定义跨平台 GI 降噪器 | `gi_denoiser.h/.cpp` |
| `GIDenoiserNRD` | NRD ReBLUR Diffuse SH 封装 | `gi_denoiser_nrd.h/.cpp` |
| `Renderer` | 提供历史深度、shader cache、pipeline cache 等 | `renderer.h/.cpp` |

---

## 4. Reservoir 数据结构

```mermaid
flowchart LR
    subgraph Reservoir
        Sample[Sample]
        sumWeight[sumWeight]
        M[M]
        W[W]
    end

    Sample --> |radiance<br/>hitT<br/>rayDirection| Resolve
    sumWeight --> W
    M --> W
```

实际在 GPU 中拆成 4 张纹理：

| 纹理 | 格式 | 内容 |
|------|------|------|
| `sampleRadiance` | `RGBA16F` | `sample.radiance` + `sample.hitT` |
| `rayDirection` | `R32UI` | `sample.rayDirection`（编码法线） |
| `depthNormal` | `RG32UI` | 像素深度 + 编码法线（仅 temporal 用） |
| `reservoir` | `RG16F` | `M` + `W` |

---

## 5. 关键设计决策

| 决策 | 说明 | 影响 |
|------|------|------|
| **Half-resolution sampling** | 光线追踪和 reservoir 操作都在半分辨率 | 性能 ×4，resolve 时做 bilateral 上采样 |
| **Ping-pong temporal buffers** | `m_temporalReservoir[0]` 和 `[1]` 每帧交换 | 读写分离，避免 hazard |
| **Ignore Jacobian / visibility** | `spatial_resampling.hlsl` 注释明确说明 | 快，但会引入一定偏差 |
| **M capped at 30** | 时域合并限制样本数 | 防止历史过老导致 ghosting |
| **Uniform hemisphere sampling** | `pdf = 1/(2π)` | 与 ReSTIR GI 论文一致，简化目标函数 |

---

## 6. 文件导航图

```mermaid
mindmap
  root((ReSTIR GI))
    Shaders
      reservoir.hlsli[reservoir.hlsli<br/>数据结构 + WRS]
      initial_sampling.hlsl[initial_sampling.hlsl<br/>射线 + 材质]
      temporal_resampling.hlsl[temporal_resampling.hlsl<br/>重投影 + 验证]
      spatial_resampling.hlsl[spatial_resampling.hlsl<br/>邻居合并]
      restir_resolve.hlsl[restir_resolve.hlsl<br/>上采样 + SH]
    C++
      restir_gi.h[restir_gi.h<br/>类接口]
      restir_gi.cpp[restir_gi.cpp<br/>render graph]
      lighting_processor.cpp[lighting_processor.cpp<br/>管线对接]
    Helpers
      common.hlsli[common.hlsli<br/>数学工具]
      ray_trace.hlsli[ray_trace.hlsli<br/>DXR 查询]
      random.hlsli[random.hlsli<br/>PRNG]
      bilinear.hlsli[bilinear.hlsli<br/>上采样权重]
```

---

## 7. 一句话总结

> **ReSTIR GI = 半分辨率采样 + 蓄水池时域/空域复用 + 深度/法线感知上采样 + 可选降噪器。**
>
> **ReSTIR GI = half-res sampling + reservoir temporal/spatial reuse + depth/normal-aware upsampling + optional denoiser.**
