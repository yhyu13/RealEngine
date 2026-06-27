# ReSTIR GI 学习包 / ReSTIR GI Learning Pack

> **定位**：把 `RealEngine` 中完整的 **ReSTIR GI（Reservoir-based Spatio-Temporal Importance Resampling for Global Illumination）** 实现抽出来，做成 6 节课的自学材料，并附带可直接阅读、可编译验证的源码与着色器。

## 目录结构

```
kimi_class/
├── README.md                 <- 你在这里
├── docs/                     <- 学习文档
│   ├── beginner_guide.md     <- 总体学习路线（6 节课 + 集成）
│   ├── 01_architecture.md    <- 架构总览 / Mental Map
│   ├── 02_class_reservoir.md <- 第 1 课：Reservoir 与 WRS
│   ├── 03_class_initial_sampling.md
│   ├── 04_class_temporal_resampling.md
│   ├── 05_class_spatial_resampling.md
│   ├── 06_class_resolve.md
│   ├── 07_class_integration.md
│   └── key_concepts/         <- Key Concept 口诀卡片
│       ├── kc_reservoir.md
│       ├── kc_wrs.md
│       ├── kc_half_res.md
│       └── kc_target_function.md
├── scripts/                  <- 工具脚本
│   ├── compile_shaders.bat   <- 一键编译 ReSTIR 着色器
│   └── compile_shaders.md    <- 着色器编译说明
├── standalone/               <- 可独立运行的 CPU 演示
│   ├── source/
│   │   └── main.cpp          <- 无引擎依赖的 ReSTIR 采样演示
│   ├── generate_report.py    <- 自动生成运行报告
│   ├── report_guideline.md   <- 报告规范
│   └── standalone_report.md  <- 已生成的演示报告
├── source/                   <- 最小 C++ 参考源码
│   └── renderer/lighting/
│       ├── restir_gi.h/.cpp      <- ReSTIR GI 核心类
│       ├── lighting_processor.*  <- 与渲染管线对接
│       ├── gi_denoiser.*         <- 自定义降噪器（参考）
│       └── restir_di.*           <- ReSTIR DI 占位（未实现）
├── shaders/                  <- 可直接编译的 HLSL 着色器
│   ├── restir_gi/
│   │   ├── reservoir.hlsli
│   │   ├── initial_sampling.hlsl
│   │   ├── temporal_resampling.hlsl
│   │   ├── spatial_resampling.hlsl
│   │   ├── restir_resolve.hlsl
│   │   └── sample_validation.hlsl
│   ├── common.hlsli
│   ├── platform.hlsli
│   ├── global_constants.hlsli
│   ├── random.hlsli
│   ├── importance_sampling.hlsli
│   ├── ray_trace.hlsli
│   ├── gpu_scene.hlsli
│   ├── brdf.hlsli
│   ├── model.hlsli
│   ├── model_constants.hlsli
│   ├── shading_model.hlsli
│   ├── bilinear.hlsli
│   ├── debug.hlsli
│   ├── texture.hlsli
│   ├── extract_half_depth_normal.hlsl
│   ├── SphericalHarmonics.hlsl
│   └── recurrent_blur/sh.hlsli
└── .gitignore                <- 忽略编译产物
```

## 快速开始（15 分钟）

1. 读 [`docs/beginner_guide.md`](docs/beginner_guide.md)，了解 6 节课的安排。
2. 打开 [`shaders/restir_gi/reservoir.hlsli`](shaders/restir_gi/reservoir.hlsli)，理解 `Reservoir` 结构体。
3. 打开 [`source/renderer/lighting/restir_gi.h`](source/renderer/lighting/restir_gi.h)，看 C++ 类如何串联 5 个 Pass。
4. 跟着 [`docs/02_class_reservoir.md`](docs/02_class_reservoir.md) 做第一个练习。
5. （可选）运行脚本编译 ReSTIR 着色器：
   ```bash
   ./scripts/compile_shaders.bat
   ```
   或在命令行手动编译，详见 [`scripts/compile_shaders.md`](scripts/compile_shaders.md)。
6. （可选）用 CMake 编译 C++ 学习库：
   ```bash
   cd C:\Git-repo-my\RealEngine\kimi_class
   cmake -B build -S . -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Debug
   # 输出：build/Debug/ReSTIR_Kimi.lib
   ```
7. （可选）编译并运行 standalone 可执行文件：
   ```bash
   cmake --build build --config Release --target ReSTIR_Kimi_Standalone
   ./build/Release/ReSTIR_Kimi_Standalone.exe
   ```
   想生成可读报告？
   ```bash
   cd standalone
   python generate_report.py
   ```

## 什么是 ReSTIR GI？

**一句话**：在 **半分辨率** 下用光线追踪生成少量间接光照样本，通过 **蓄水池（Reservoir）** 把上一帧和周围像素的样本合并，最后上采样到全屏并降噪。

```
BasePass G-Buffer
    │
    ▼
HalfDepthNormal (半分辨率深度/法线)
    │
    ├── 初始采样 initial_sampling.hlsl  ──► candidate radiance + ray direction
    │
    ├── 时域重采样 temporal_resampling.hlsl ──► temporal reservoir
    │
    ├── 空域重采样 spatial_resampling.hlsl ×2 ──► spatial reservoir
    │
    └── 上采样/合并 restir_resolve.hlsl ──► irradiance
                │
                ▼
       Denoiser (NRD / Custom / None)
                │
                ▼
       CompositeLight.hlsl ──► 最终场景颜色
```

## 最小复现说明

`source/` 和 `shaders/` 里的文件已经尽可能精简：

- **C++ 文件**：用于阅读 ReSTIR 与渲染管线的对接方式，**不能独立编译**（依赖 `gfx`、`render_graph`、`shader_compiler` 等引擎模块）。
- **HLSL 文件**：保留了完整 include 链（`common.hlsli`、`ray_trace.hlsli` 等），可以作为学习 DXR 计算着色器的完整示例阅读；若配合引擎常量缓冲区绑定，也可以单独用 `dxc` 编译验证语法。
- **standalone/**：不依赖引擎的 CPU 演示，可直接编译运行，适合验证 Reservoir 采样逻辑。

运行 [`scripts/compile_shaders.bat`](scripts/compile_shaders.bat) 会自动调用 `../bin/dxc.exe` 编译全部 ReSTIR 着色器（含 `ENABLE_RESTIR`、`OUTPUT_SH`、`OUTPUT_RAYDIRECTION` 等变体）。

## 文档导航

| 文档 | 说明 |
|------|------|
| [docs/beginner_guide.md](docs/beginner_guide.md) | 总体学习路线与自测清单 |
| [docs/01_architecture.md](docs/01_architecture.md) | 架构总览与 Mental Map |
| [docs/02_class_reservoir.md](docs/02_class_reservoir.md) | 第 1 课：Reservoir 与 WRS |
| [docs/03_class_initial_sampling.md](docs/03_class_initial_sampling.md) | 第 2 课：初始采样 |
| [docs/04_class_temporal_resampling.md](docs/04_class_temporal_resampling.md) | 第 3 课：时域重采样 |
| [docs/05_class_spatial_resampling.md](docs/05_class_spatial_resampling.md) | 第 4 课：空域重采样 |
| [docs/06_class_resolve.md](docs/06_class_resolve.md) | 第 5 课：Resolve 与上采样 |
| [docs/07_class_integration.md](docs/07_class_integration.md) | 第 6 课：引擎集成与降噪器 |
| [docs/key_concepts/kc_reservoir.md](docs/key_concepts/kc_reservoir.md) | 口诀卡：Reservoir |
| [docs/key_concepts/kc_wrs.md](docs/key_concepts/kc_wrs.md) | 口诀卡：加权蓄水池采样 |
| [docs/key_concepts/kc_half_res.md](docs/key_concepts/kc_half_res.md) | 口诀卡：半分辨率采样 |
| [docs/key_concepts/kc_target_function.md](docs/key_concepts/kc_target_function.md) | 口诀卡：目标函数 |
| [scripts/compile_shaders.md](scripts/compile_shaders.md) | 着色器编译说明 |
| [standalone/standalone_report.md](standalone/standalone_report.md) | Standalone 演示报告 |

## 中英关键词对照

| 英文 | 中文 | 所在文件 |
|------|------|----------|
| Reservoir | 蓄水池 | `shaders/restir_gi/reservoir.hlsli` |
| Weighted Reservoir Sampling (WRS) | 加权蓄水池采样 | `shaders/restir_gi/reservoir.hlsli` |
| Initial Sampling | 初始采样 | `shaders/restir_gi/initial_sampling.hlsl` |
| Temporal Resampling | 时域重采样 | `shaders/restir_gi/temporal_resampling.hlsl` |
| Spatial Resampling | 空域重采样 | `shaders/restir_gi/spatial_resampling.hlsl` |
| Resolve | 合并/上采样 | `shaders/restir_gi/restir_resolve.hlsl` |
| Target Function | 目标函数 | `shaders/restir_gi/reservoir.hlsli` |
| M / W | 样本数 / 平均权重 | `shaders/restir_gi/reservoir.hlsli` |
| Half-resolution | 半分辨率 | `docs/key_concepts/kc_half_res.md` |
| Denoiser | 降噪器 | `docs/07_class_integration.md` |
