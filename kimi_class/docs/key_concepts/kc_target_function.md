# Key Concept: Target Function 目标函数

## English Poem

```
The target tells us what is bright,
A measure of the sample's light.
Luminance alone is simple and fast,
No BRDF terms from the past.
It weights the merge, it guides the pick,
The brighter sample is the trick.
```

## 中文口诀

```
目标函数定亮暗，
亮度越高越值得换。
BRDF 暂时放一边，
合并权重它来担。
```

## Quick Reference

| 项目 | 内容 |
|------|------|
| 函数 | `float TargetFunction(float3 radiance) { return Luminance(radiance); }` |
| 位置 | `shaders/restir_gi/reservoir.hlsli` |
| 使用处 | `temporal_resampling.hlsl` 计算 `w`；`spatial_resampling.hlsl` 计算 `target_p` |
| 可选形式 | 注释掉的 `Luminance(radiance * brdf * NdotL)` |

## One-Line Summary

> **目标函数 = 衡量一个样本有多“值得被选中”，这里用亮度近似。**
>
> **Target function = a measure of how desirable a sample is; here approximated by luminance.**

## 为什么用亮度？

```hlsl
//Luminance(radiance * brdf * NdotL);
return Luminance(radiance);
```

| 方案 | 优点 | 缺点 |
|------|------|------|
| `Luminance(radiance)` | 简单、稳定、无需当前像素 BRDF | 可能选中对当前像素实际贡献不大的亮样本 |
| `Luminance(radiance * brdf * NdotL)` | 更符合最终积分 | 需要知道当前像素视角和材质，且 `radiance` 来自邻居时方向不同 |

在 ReSTIR GI 的半分辨率空域合并中，使用亮度作为目标函数是工程上的折中。

## 在算法中的作用

```mermaid
flowchart LR
    A[样本 radiance] --> B[TargetFunction]
    B --> w[w = target_p_q]
    B --> target_p[target_p for Merge]
    w --> Update
    target_p --> Merge
    Update --> R
    Merge --> R
```

## 记忆要点

- 目标函数不一定要精确，**稳定的近似**往往比精确的噪声更好。
- 亮度忽略了颜色和方向，但保留了“能量大小”这一最核心信息。
- 在空域合并时，邻居样本的方向可能不适合当前像素，亮度因此成为安全选择。
