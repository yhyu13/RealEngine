# Key Concept: Half-Resolution Sampling 半分辨率采样

## English Poem

```
Half the pixels, four times the speed,
Rays are cheaper, that's what we need.
A jittered spot within each block,
Keeps the image free of clock-like shock.
Resolve at full with depth-aware weights,
And global illumination never waits.
```

## 中文口诀

```
半分辨率四倍快，
抖动采样防块状。
全屏合并按深度，
间接光照不等待。
```

## Quick Reference

| 概念 | 解释 | 代码位置 |
|------|------|----------|
| 半分辨率 | 宽高各减半，像素数为 1/4 | `restir_gi.cpp` 中 `half_width = (width + 1) / 2` |
| 抖动映射 | 每帧在四种子像素中轮换 | `reservoir.hlsli` 中 `FullScreenPosition` |
| 上采样 | 全分辨率 resolve 用 4 个半分辨率邻居 | `restir_resolve.hlsl` |
| 双边权重 | 按深度/法线差异加权 | `ComputeCustomWeight` |

## One-Line Summary

> **半分辨率采样 = 在 1/4 像素上完成昂贵的光线追踪，再用深度/法线感知滤波上采样回全屏。**
>
> **Half-resolution sampling = trace expensive rays at quarter resolution, then upsample back to full screen with depth/normal-aware filtering.**

## 抖动模式

```hlsl
static const uint2 offsets[4] =
{
    uint2(1, 1),
    uint2(1, 0),
    uint2(0, 0),
    uint2(0, 1),
};
return halfScreenPos * 2 + offsets[SceneCB.frameIndex % 4];
```

```mermaid
flowchart TD
    subgraph FullRes[Full Resolution 2x2 Block]
        A[(0,0)]
        B[(1,0)]
        C[(0,1)]
        D[(1,1)]
    end

    frame0[frame 0] --> D
    frame1[frame 1] --> B
    frame2[frame 2] --> A
    frame3[frame 3] --> C
```

## 上采样示意

```
Full res pixel P
        │
        ▼
   ┌────┬────┐
   │ q0 │ q1 │   half-res neighbors
   ├────┼────┤
   │ q2 │ q3 │
   └────┴────┘

weight_i = bilinear_i × depthWeight_i × normalWeight_i
```

## 记忆要点

- 半分辨率不只是“少算点”，而是 **每帧只算一个子像素**，4 帧覆盖完整 2×2 块。
- 抖动配合时域累积，等效于全分辨率采样。
- Resolve 必须双边加权，否则几何边界会糊。
