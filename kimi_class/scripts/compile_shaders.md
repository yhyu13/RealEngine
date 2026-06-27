# 着色器编译说明 / Shader Compile Notes

> 本目录下的 HLSL 文件保留了完整 include 链，可以直接用 `dxc` 做语法验证。
> 
> 注意：这些着色器依赖引擎的常量缓冲区（`SceneCB`、`GetCameraCB()` 等），**不能脱离 RealEngine 运行**，但可以作为 DXR 计算着色器的学习示例。

---

## 前置需求

- `dxc.exe`：DirectX Shader Compiler
- 在 `RealEngine` 仓库中已有：
  - `bin/dxc.exe`
  - `bin/dxcompiler.dll`
  - `bin/dxil.dll`

---

## 编译命令示例

```bash
# 进入本目录
cd C:\Git-repo-my\RealEngine\kimi_class\shaders

# 设置 dxc 路径
set DXC=C:\Git-repo-my\RealEngine\bin\dxc.exe

# 初始采样
%DXC% -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo restir_gi\initial_sampling.cso restir_gi\initial_sampling.hlsl

# 时域重采样
%DXC% -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo restir_gi\temporal_resampling.cso restir_gi\temporal_resampling.hlsl

# 空域重采样
%DXC% -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo restir_gi\spatial_resampling.cso restir_gi\spatial_resampling.hlsl

# Resolve（无 denoiser 分支）
%DXC% -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo restir_gi\restir_resolve.cso restir_gi\restir_resolve.hlsl

# Resolve（自定义 denoiser 分支：输出 SH）
%DXC% -T cs_6_6 -E main -HV 2021 -enable-16bit-types -D OUTPUT_SH=1 -Fo restir_gi\restir_resolve_sh.cso restir_gi\restir_resolve.hlsl

# Resolve（NRD 分支：输出 rayDirection）
%DXC% -T cs_6_6 -E main -HV 2021 -enable-16bit-types -D OUTPUT_RAYDIRECTION=1 -Fo restir_gi\restir_resolve_ray.cso restir_gi\restir_resolve.hlsl
```

---

## 编译参数说明

| 参数 | 含义 |
|------|------|
| `-T cs_6_6` | 目标 profile：Compute Shader 6.6 |
| `-E main` | 入口函数名 |
| `-HV 2021` | HLSL 版本 2021 |
| `-enable-16bit-types` | 启用 16-bit 类型（`float16_t` 等） |
| `-D ENABLE_RESTIR=1` | 启用 ReSTIR 分支 |
| `-D OUTPUT_SH=1` | 启用球谐输出分支 |
| `-D OUTPUT_RAYDIRECTION=1` | 启用射线方向输出分支 |
| `-Fo` | 输出 CSO 文件 |

---

## 常见错误

### 1. 找不到 include 文件

确保命令中的路径正确；`#include "../common.hlsli"` 等相对路径以被编译的 `.hlsl` 文件所在目录为基准。

### 2. 缺少 `-enable-16bit-types`

`common.hlsli` 中可能使用 `float16_t`/`uint16_t`，不加此参数会报错。

### 3. 缺少 `SceneCB` 定义

某些 include 链依赖 `global_constants.hlsli` 中的 `SceneCB` 等常量。本目录已复制该文件，可正常解析。

---

## 批量脚本

见 [`scripts/compile_shaders.bat`](compile_shaders.bat)。
