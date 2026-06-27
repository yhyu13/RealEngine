# ReSTIR GI — Architecture Mental Map

> One-screen overview of the data flow, textures, and 5 stages. Designed to be memorised.

## Data flow — one frame

```mermaid
flowchart TB
    classDef hr fill:#ddd,stroke:#444,color:#000
    classDef sd fill:#caffbf,stroke:#444,color:#000
    classDef fr fill:#ffd6a5,stroke:#444,color:#000

    subgraph inputs["G-buffer inputs (from previous frame)"]
        EHDN["halfDepthNormal<br/>RG32UI, 960×544"]:::hr
        VEL["velocity<br/>RG16F, 1920×1080"]:::hr
        PDP["prevSceneDepth<br/>R32F, 1920×1080"]:::hr
        HIST["historyIrradiance<br/>(NRD or Custom)"]:::hr
    end

    subgraph pass1["Stage 1 — initial sampling (half-res, 1 ray)"]
        IS["initial_sampling.hlsl<br/>outputRadiance RGBA16F<br/>outputRayDirection R32UI"]:::sd
    end

    subgraph pass2["Stage 2 — temporal resampling (half-res)"]
        HIST_R0["history reservoir 0<br/>4 textures (read)"]:::hr
        HIST_R1["history reservoir 1<br/>4 textures (write)"]:::sd
        TR["temporal_resampling.hlsl<br/>WRS-merge, M ≤ 30"]:::sd
    end

    subgraph pass3["Stages 3 & 4 — spatial resampling (half-res)"]
        SR0["spatial_resampling.hlsl<br/>8 neighbours, radius 16"]:::sd
        SR1["spatial_resampling.hlsl<br/>5 neighbours, radius 8"]:::sd
    end

    subgraph pass4["Stage 5 — resolve (full-res)"]
        RES["restir_resolve.hlsl<br/>2×2 bilinear + custom weights"]:::fr
        SH["RGBA32UI packed SH₀+SH₁"]:::fr
        RAY["R32UI ray dir"]:::fr
        RAD["RGBA16F radiance"]:::fr
    end

    subgraph hand["Denoiser handoff"]
        NRD["NRD ReBLUR DIFFUSE_SH"]:::fr
        CUS["Custom GI denoiser"]:::fr
    end

    EHDN --> IS
    PDP --> IS
    HIST --> IS
    IS --> TR
    HIST_R0 --> TR
    TR --> HIST_R1
    HIST_R1 --> SR0
    SR0 --> SR1
    VEL --> TR
    SR1 --> RES
    EHDN --> RES
    RES -- Custom --> SH
    RES -- NRD --> RAY
    RES -- either --> RAD
    SH --> CUS
    RAY --> NRD
    RAD --> NRD
    RAD --> CUS
    NRD --> OUT["CompositeLight<br/>(DIFFUSE_GI=1)"]
    CUS --> OUT
```

## 5 stages in one row

| # | Stage | Shader | Res | Iters | Output |
|---|-------|--------|-----|-------|--------|
| 1 | Initial | `initial_sampling.hlsl` | half | 1 ray/pixel | candidate radiance + ray dir |
| 2 | Temporal | `temporal_resampling.hlsl` | half | merge with history | reservoir (M, W) + sample |
| 3 | Spatial pass 0 | `spatial_resampling.hlsl` | half | 8 nb, r=16 | refreshed reservoir |
| 4 | Spatial pass 1 | `spatial_resampling.hlsl` | half | 5 nb, r=8 | refreshed reservoir |
| 5 | Resolve | `restir_resolve.hlsl` | full | 2×2 gather | packed SH or radiance |

## Reservoir storage (the 4 ping-pong textures)

| Texture | Format | Holds |
|---|---|---|
| `sampleRadiance` | `RGBA16F` | `xyz = radiance`, `w = hitT` |
| `rayDirection` | `R32UI` | octahedral-encoded 16-bit direction |
| `depthNormal` | `RG32UI` | `asuint(depth)` + encoded normal |
| `reservoir` | `RG16F` | `x = M`, `y = W` |

Two slots — `m_temporalReservoir[0]` (history) and `[1]` (write) — swap pointers every frame.

## Key algorithmic choices

| Choice | Value | Why |
|---|---|---|
| GI resolution | half-res | 4× pixel reduction on the most expensive step |
| Rays per frame | 1 hemisphere + 1 shadow | 0.5 rays / full-res pixel / frame |
| `M` clamp | 30 | bound contribution-weight variance |
| Spatial pass 0 | 8 nb, r=16 | wide initial sample sharing |
| Spatial pass 1 | 5 nb, r=8 | refine with close neighbours |
| Spatial shortcuts | drop jacobian + visibility | 3× speedup, biases masked by ReBLUR |
| Resolve denoiser | NRD (default) / Custom / None | GUI-selectable per-frame |

## File map (this directory)

```
claude_class/restir/
├── README.md                        ← start here
├── architecture.md                  ← you are here
├── classes/                         ← 6-class curriculum
│   ├── 00_beginner_guide.md
│   ├── 01_overview.md
│   ├── 02_reservoir.md
│   ├── 03_initial_sampling.md
│   ├── 04_temporal_resampling.md
│   ├── 05_spatial_resampling.md
│   └── 06_resolve.md
├── key_concepts/                    ← poems + 中文口诀
│   ├── kc_01_reservoir.md
│   ├── kc_02_pipeline.md
│   ├── kc_03_resolve.md
│   └── kc_04_wrs.md
├── minimal_src/                     ← stripped-down source to study & rebuild
│   ├── README.md
│   ├── restir_gi.h
│   ├── restir_gi.cpp
│   └── shaders/
│       ├── reservoir.h
│       ├── initial_sampling.hlsl
│       ├── temporal_resampling.hlsl
│       ├── spatial_resampling.hlsl
│       └── restir_resolve.hlsl
└── reference/                       ← dumps of engine docs (cross-reference)
    ├── reference_02_frame_dag.md
    ├── reference_04_source_index.md
    └── reference_10_restir_gi.md
```

## Cross-reference to the engine

| Educational version | Engine version |
|---|---|
| `minimal_src/restir_gi.h` | `source/renderer/lighting/restir_gi.h` |
| `minimal_src/restir_gi.cpp` | `source/renderer/lighting/restir_gi.cpp` |
| `minimal_src/shaders/reservoir.h` | `shaders/restir_gi/reservoir.hlsli` |
| `minimal_src/shaders/initial_sampling.hlsl` | `shaders/restir_gi/initial_sampling.hlsl` |
| `minimal_src/shaders/temporal_resampling.hlsl` | `shaders/restir_gi/temporal_resampling.hlsl` |
| `minimal_src/shaders/spatial_resampling.hlsl` | `shaders/restir_gi/spatial_resampling.hlsl` |
| `minimal_src/shaders/restir_resolve.hlsl` | `shaders/restir_gi/restir_resolve.hlsl` |

The educational version is stripped of: render-graph wiring, ImGui GUI, async-compute selection, NRD/Custom denoiser integration, and platform-specific types. The algorithm and data flow are identical.
