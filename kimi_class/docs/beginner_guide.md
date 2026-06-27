# ReSTIR GI 初学者指南 / Beginner's Guide

> **目标**：6 节课，每节课约 1 小时，从零开始读懂 `RealEngine` 的 ReSTIR GI 实现。
> 
> **Goal**: 6 classes, ~1 hour each, to understand the ReSTIR GI implementation in `RealEngine`.

---

## 课前准备

### 需要的前置知识

| 主题 | 掌握程度 | 学习资源提示 |
|------|----------|--------------|
| HLSL / Compute Shader 基础 | 会写 `RWTexture2D`、`numthreads(8,8,1)` | 官方 DirectX HLSL 文档 |
| 蒙特卡洛路径追踪 | 知道 `pdf`、`brdf`、`NdotL` | PBRT / Ray Tracing Gems |
| 延迟渲染 G-Buffer | 知道 depth / normal / velocity | LearnOpenGL Deferred Shading |
| 数据结构基础 | 知道 struct、stack、ping-pong buffer | 任意 C/C++ 教材 |

### 环境准备

- 一个能看代码的编辑器（VS Code、Visual Studio、Rider 均可）。
- 可选：`dxc.exe`（DirectX Shader Compiler）验证 HLSL 语法。
- 不需要编译整个 `RealEngine` 也能学习本课程。

---

## 课程安排

```mermaid
mindmap
  root((ReSTIR GI))
    Class1[Class 1: 蓄水池 Reservoir]
    Class2[Class 2: 初始采样 Initial Sampling]
    Class3[Class 3: 时域重采样 Temporal]
    Class4[Class 4: 空域重采样 Spatial]
    Class5[Class 5: 合并 Resolve]
    Class6[Class 6: 降噪器与引擎集成]
```

### Class 1：蓄水池 Reservoir —— 样本的“优胜者”

**目标**：理解 Weighted Reservoir Sampling（WRS）算法。

- **阅读文件**：
  1. `shaders/restir_gi/reservoir.hlsli`
  2. `kc_reservoir.md`
  3. `kc_wrs.md`

- **核心概念**：
  - `Sample`：一个样本 = radiance + hitT + rayDirection。
  - `Reservoir`：保存当前“优胜样本”以及 `sumWeight`、`M`、`W`。
  - `Update`：以概率 `w / sumWeight` 替换当前样本。
  - `Merge`：合并两个蓄水池，更新 `M` 并重新估计 `W`。

- **15 分钟练习**：在纸上模拟 3 个样本权重 `[1.0, 3.0, 2.0]`，走一遍 WRS，看最终选中哪个样本。

- **自测**：
  - [ ] `M` 和 `W` 分别代表什么？
  - [ ] 为什么 `W = sumWeight / (M * targetPDF)`？
  - [ ] 为什么 `TargetFunction` 用亮度 `Luminance(radiance)`？

---

### Class 2：初始采样 Initial Sampling —— 发出第一束光

**目标**：看懂 `initial_sampling.hlsl` 如何生成第一批 GI 候选样本。

- **阅读文件**：
  1. `shaders/restir_gi/initial_sampling.hlsl`
  2. `source/renderer/lighting/restir_gi.cpp` 中 `InitialSampling` 函数
  3. `kc_half_res.md`

- **核心概念**：
  - 半分辨率（half-res）线程组，每个线程对应全屏 2×2 像素块中的一个。
  - 从半球均匀采样方向 `SampleUniformHemisphere`。
  - 用 `rt::TraceRay` 求交，读取材质、直接光、自发光、上一帧间接光。
  - 输出 `radiance`（RGBA16F，alpha 存 hitT）和 `rayDirection`（R32UI 编码法线）。

- **15 分钟练习**：在 `initial_sampling.hlsl` 中找到 `GetIndirectDiffuseLighting` 函数，解释它如何利用上一帧的 irradiance 做 1-bounce 近似。

- **自测**：
  - [ ] `FullScreenPosition` 为什么要根据 `frameIndex % 4` 抖动？
  - [ ] 为什么 ray origin 要沿法线偏移 `N * 0.01`？
  - [ ] `pdf = 1 / (2π)` 的含义是什么？

---

### Class 3：时域重采样 Temporal Resampling —— 向上一帧借样本

**目标**：理解如何把上一帧的 reservoir 复用到当前帧。

- **阅读文件**：
  1. `shaders/restir_gi/temporal_resampling.hlsl`
  2. `source/renderer/lighting/restir_gi.cpp` 中 `TemporalResampling` 函数

- **核心概念**：
  - 用 `velocity` 重投影到上一帧像素。
  - 校验历史 reservoir：深度差、法线夹角、世界位置差。
  - 若历史无效，回退到当前候选样本。
  - `R.Update(S, w, rng)` 合并新样本；`M` 上限为 30。

- **15 分钟练习**：在 `temporal_resampling.hlsl` 中找到校验条件，列出三个判定历史无效的阈值。

- **自测**：
  - [ ] 为什么历史无效时要把 `R.sample = S; R.sumWeight = R.M = 0`？
  - [ ] `w = target_p_q / p_q` 中代码把 `p_q` 注释掉了，为什么？
  - [ ] `M` 为什么要上限 30？

---

### Class 4：空域重采样 Spatial Resampling —— 向邻居借样本

**目标**：理解如何在屏幕空间内合并相邻像素的 reservoir。

- **阅读文件**：
  1. `shaders/restir_gi/spatial_resampling.hlsl`
  2. `source/renderer/lighting/restir_gi.cpp` 中两次 `SpatialResampling` 调用

- **核心概念**：
  - 两趟空域重采样：Pass 0 半径 16，迭代 8；Pass 1 半径 8，迭代 5。
  - 拒绝几何不连续的邻居（深度、法线差异）。
  - 代码注释明确说明 **忽略 Jacobian 与 visibility**，以性能换简洁。
  - `Rs.Merge(Rn, target_p, random)`。

- **15 分钟练习**：把 Pass 0 和 Pass 1 的参数做成一张对比表，说明为什么先大半径后小半径。

- **自测**：
  - [ ] 为什么空域重采样要做两趟？
  - [ ] 忽略 Jacobian 会带来什么偏差？
  - [ ] 邻居拒绝的几何条件是什么？

---

### Class 5：合并 Resolve —— 从半分辨率回到全分辨率

**目标**：看懂 `restir_resolve.hlsl` 如何把 reservoir 上采样为全屏 irradiance。

- **阅读文件**：
  1. `shaders/restir_gi/restir_resolve.hlsl`
  2. `source/renderer/lighting/restir_gi.cpp` 中 `Resolve` 函数
  3. `kc_target_function.md`

- **核心概念**：
  - 全分辨率线程，每个全屏像素采样 4 个半分辨率邻居。
  - 用深度/法线计算 bilateral 权重。
  - 若启用 ReSTIR，则用 `M`、`W` 加权；否则视为 1。
  - 输出分支：`OUTPUT_SH`（自定义降噪器）、`OUTPUT_RAYDIRECTION`（NRD）、原始 radiance。

- **15 分钟练习**：解释 `ComputeCustomWeight` 中 `depthWeight` 和 `normalWeight` 分别起什么作用。

- **自测**：
  - [ ] `ENABLE_RESTIR` 关闭时 `M` 和 `W` 为什么设为 1？
  - [ ] `OUTPUT_SH` 分支为什么要投影到球谐函数？
  - [ ] `OUTPUT_RAYDIRECTION` 分支为谁服务？

---

### Class 6：降噪器与引擎集成 —— 把 ReSTIR 放进渲染管线

**目标**：理解 C++ 端如何串联所有 Pass 以及与 LightingProcessor 的交互。

- **阅读文件**：
  1. `source/renderer/lighting/restir_gi.h`
  2. `source/renderer/lighting/restir_gi.cpp` 完整读一遍
  3. `source/renderer/lighting/lighting_processor.cpp` 中 `AddPass`

- **核心概念**：
  - `ReSTIRGI` 类的 5 个私有方法对应 5 个着色器 Pass。
  - `TemporalReservoirBuffer` ping-pong 双缓冲。
  - 三种降噪器：`NRD`（Windows）、`Custom`（跨平台）、`None`。
  - `LightingProcessor` 负责把 ReSTIR 的输出喂给 `CompositeLight`。

- **15 分钟练习**：画出 `ReSTIRGI::AddPass` 的 render graph 节点图，标出每个节点的输入/输出。

- **自测**：
  - [ ] `InitTemporalBuffers` 什么时候返回 `initialFrame = true`？
  - [ ] 为什么 Resolve 的 PSO 是“运行时创建”而不是构造函数里创建？
  - [ ] `GetOutputIrradianceSRV()` 在哪些 Pass 中被使用？

---

## 学习路径图

```mermaid
flowchart LR
    A[Class 1: Reservoir] --> B[Class 2: Initial Sampling]
    B --> C[Class 3: Temporal]
    C --> D[Class 4: Spatial]
    D --> E[Class 5: Resolve]
    E --> F[Class 6: Integration]
    F --> G[完整阅读 restir_gi.cpp]
```

## 完成检查表

- [ ] 能不看源码背诵出 5 个 Pass 的顺序。
- [ ] 能在纸上推导 WRS 的 `Update` 过程。
- [ ] 能解释半分辨率采样到全分辨率 resolve 的数据流。
- [ ] 能说出三种降噪器的差异。
- [ ] 能独立阅读 `restir_gi.cpp` 并指出每次 `AddPass` 的输入输出 handle。
