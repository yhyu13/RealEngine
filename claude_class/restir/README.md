# ReSTIR GI — Educational Class Package

> A self-contained, beginner-friendly study package for the **ReSTIR GI** (Reservoir-based Spatio-Temporal Importance Resampling for Global Illumination) implementation in RealEngine.
>
> **Layout rule:** the foundation is *immutable and shared*; each class subfolder introduces *one new HLSL file* (and a small `main.cpp` demo) and builds its own binary.

## What's in this directory

| Folder | Contents | When to read |
|--------|----------|--------------|
| `classes/` | 6-class curriculum (00-06, markdown) | **Start here.** Read in order. |
| `key_concepts/` | Poems + 中文口诀 for the 4 most important concepts | Recite after each class |
| `architecture.md` | One-screen mental map of the 5 stages + 4 textures | Skim once, then revisit |
| `foundation/` | Immutable shared code (C++ stubs + library HLSL) | Read once to learn the engine shim |
| `classes/0X_*/` | One subfolder per class — its own main.cpp + new HLSL | The "delta" introduced by that class |
| `reference/` | Dumps of the engine's existing deep-dive docs | Cross-reference for the why |

## The 5-second summary

ReSTIR GI casts **1 hemisphere ray per half-res pixel per frame**, then merges that candidate with last-frame's reservoir (temporal) and with neighbour pixels' reservoirs (spatial ×2). After a few frames, every pixel has effectively seen hundreds of samples from a 1-spp budget. The result is bilinear-upsampled to full resolution and handed to NRD ReBLUR for final denoising.

## The 5-stage pipeline

1. **Initial sampling** — 1 hemisphere ray + shadow + 2nd-bounce reproject.
2. **Temporal resampling** — WRS-merge with reprojected history. `M ≤ 30`.
3. **Spatial resampling (pass 0)** — 8 neighbours, radius 16.
4. **Spatial resampling (pass 1)** — 5 neighbours, radius 8.
5. **Resolve** — 2×2 bilinear + custom depth/normal weights. SH or NRD output.

## How to use this package

### If you are a beginner (no prior ReSTIR knowledge)

1. Read `classes/00_beginner_guide.md` (15 min overview).
2. Read `classes/01_overview.md` (1 hr).
3. Run `Class1_ReSTIR_Edu.exe` to see the 5-stage banner.
4. Continue through the classes, running the corresponding `.exe` after each.
5. After all 6 classes, read `reference/reference_10_restir_gi.md` for the engine's deeper notes.

### If you have read the ReSTIR paper

1. Skim `classes/00_beginner_guide.md` for the structure.
2. Jump to `classes/02_reservoir.md` to anchor the data model.
3. Run `Class2_ReSTIR_Edu.exe` — it runs WRS Update/Merge on the CPU so you
   can see "what does the shader do, in numbers".
4. Continue through each stage's class file alongside the matching shader
   in `classes/0X_*/shaders/`.
5. Use `reference/reference_10_restir_gi.md` for the engine-specific
   shortcuts (jacobian, visibility, history-rotation).

## File layout

```
claude_class/restir/
├── README.md                          ← you are here
├── architecture.md                    ← one-screen mental map
├── CMakeLists.txt                     ← thin wrapper: foundation + 6 class subdirs
├── _build.bat                         ← convenience: configure + build (MSVC)
├── _run.bat                           ← convenience: run all 6 binaries in sequence
│
├── foundation/                        ← IMMUTABLE — shared by every class
│   ├── CMakeLists.txt                 ← add_library(restir_foundation INTERFACE)
│   ├── include/                       ← C++ headers (engine stub layer)
│   │   ├── EASTL.h + EASTL/*.h
│   │   ├── core/platform.h
│   │   ├── gfx/gfx.h
│   │   ├── renderer/renderer.h
│   │   ├── renderer/render_graph.h
│   │   ├── renderer/resource/texture_2d.h
│   │   ├── renderer/lighting/restir_gi.h
│   │   ├── renderer/lighting/restir_di.h
│   │   ├── renderer/lighting/gi_denoiser.h
│   │   ├── renderer/lighting/gi_denoiser_nrd.h
│   │   └── utils/{fmt,gui_util}.h
│   ├── cpp/                           ← shared C++ .cpp
│   │   ├── restir_gi.cpp              ← full 5-stage orchestration
│   │   └── restir_di.cpp              ← stub
│   └── shaders/                       ← library HLSL (every class #includes these)
│       ├── common.hlsli
│       ├── bilinear.hlsli
│       ├── importance_sampling.hlsli
│       ├── random.hlsli
│       ├── ray_trace.hlsli
│       └── recurrent_blur/sh.hlsli
│
├── classes/                           ← PER-CLASS — only the delta
│   ├── 00_beginner_guide.md
│   ├── 01_overview/
│   │   ├── 01_overview.md             ← class material
│   │   ├── CMakeLists.txt             ← builds Class1_ReSTIR_Edu
│   │   └── main.cpp                   ← banner + 5-stage pipeline
│   │
│   ├── 02_reservoir/                  ← +1 new HLSL: shaders/reservoir.hlsli
│   │   ├── 02_reservoir.md
│   │   ├── CMakeLists.txt
│   │   ├── main.cpp                   ← runs WRS Update/Merge on the CPU
│   │   └── shaders/reservoir.hlsli
│   │
│   ├── 03_initial_sampling/           ← +1 new HLSL: shaders/initial_sampling.hlsl
│   │   ├── 03_initial_sampling.md
│   │   ├── CMakeLists.txt
│   │   ├── main.cpp                   ← walks the 6 numbered steps
│   │   └── shaders/initial_sampling.hlsl
│   │
│   ├── 04_temporal_resampling/        ← +1 new HLSL: shaders/temporal_resampling.hlsl
│   │   ├── 04_temporal_resampling.md
│   │   ├── CMakeLists.txt
│   │   ├── main.cpp                   ← validity checks + WRS merge + M<=30
│   │   └── shaders/temporal_resampling.hlsl
│   │
│   ├── 05_spatial_resampling/         ← +1 new HLSL: shaders/spatial_resampling.hlsl
│   │   ├── 05_spatial_resampling.md
│   │   ├── CMakeLists.txt
│   │   ├── main.cpp                   ← 2 passes + 2 shortcuts + neighbour pattern
│   │   └── shaders/spatial_resampling.hlsl
│   │
│   └── 06_resolve/                    ← +1 new HLSL: shaders/restir_resolve.hlsl
│       ├── 06_resolve.md
│       ├── CMakeLists.txt
│       ├── main.cpp                   ← 5 steps + 2 modes + 2x2 gather example
│       └── shaders/restir_resolve.hlsl
│
├── key_concepts/                      ← poems + 中文口诀
│   ├── kc_01_reservoir.md
│   ├── kc_02_pipeline.md
│   ├── kc_03_resolve.md
│   └── kc_04_wrs.md
└── reference/                         ← dumps of engine docs
    ├── reference_02_frame_dag.md
    ├── reference_04_source_index.md
    └── reference_10_restir_gi.md
```

## Build and run

The package builds **6 binaries, one per class**. All share the same foundation.

```bat
:: from claude_class/restir/
_build.bat
```

This produces in `bin/`:

```
Class1_ReSTIR_Edu.exe    — Why ReSTIR? (banner + 5-stage pipeline)
Class2_ReSTIR_Edu.exe    — Reservoir data model (CPU WRS Update/Merge)
Class3_ReSTIR_Edu.exe    — Initial sampling (6-step walkthrough)
Class4_ReSTIR_Edu.exe    — Temporal resampling (validity + WRS)
Class5_ReSTIR_Edu.exe    — Spatial resampling (2 passes + 2 shortcuts)
Class6_ReSTIR_Edu.exe    — Resolve + denoiser handoff (2x2 gather)
```

To run them in sequence:

```bat
_run.bat
```

## Cross-references (foundation ↔ engine)

| Educational path | Engine path |
|---|---|
| `foundation/include/renderer/lighting/restir_gi.h` | `source/renderer/lighting/restir_gi.h` |
| `foundation/cpp/restir_gi.cpp` | `source/renderer/lighting/restir_gi.cpp` |
| `classes/02_reservoir/shaders/reservoir.hlsli` | `shaders/restir_gi/reservoir.hlsli` |
| `classes/03_initial_sampling/shaders/initial_sampling.hlsl` | `shaders/restir_gi/initial_sampling.hlsl` |
| `classes/04_temporal_resampling/shaders/temporal_resampling.hlsl` | `shaders/restir_gi/temporal_resampling.hlsl` |
| `classes/05_spatial_resampling/shaders/spatial_resampling.hlsl` | `shaders/restir_gi/spatial_resampling.hlsl` |
| `classes/06_resolve/shaders/restir_resolve.hlsl` | `shaders/restir_gi/restir_resolve.hlsl` |

The educational files are byte-for-byte copies of the engine's algorithm
code, with the only edit being `#include "../common.hlsli"` rewritten as
`#include "common.hlsli"` (etc.) so the educational build can find them
through the foundation's HLSL include path. The algorithm is identical.

## What "immutable foundation" means

The `foundation/` directory is **referenced, not copied** by each class:

- Every per-class `CMakeLists.txt` does
  `target_link_libraries(<class_target> PRIVATE restir_foundation)`.
- The foundation is an `INTERFACE` library, so it produces no `.lib`/`.a` —
  it just propagates include paths and source files to the 6 executables.
- A single edit to the foundation is visible to all 6 binaries after rebuild.
- Each class's **only** code change is: 1 new HLSL file in its `shaders/`
  subfolder, plus a small `main.cpp` that demonstrates the concept.

## Bilingual

All key concepts appear in **English + 中文** (mnemonic verses called 中文口诀). The Chinese verses are short, rhythmic, and designed for oral recitation.

## Source papers

- **ReSTIR**: "Spatiotemporal Reservoir Resampling for Real-Time Ray Tracing with Global Illumination" — Ouyang, Liu, Pharr et al., NVIDIA, 2021.
- **GRIS** (the unbiased variant the engine approximates): "A Generalization of Bounded ReSTIR for Robust and Efficient Spatial Resampling" — 2023.

## What you should know after this course

You should be able to:
1. **Write the `Reservoir` struct from memory** (the 4 fields, `Update`, `Merge`).
2. **Trace a single ReSTIR GI frame** from `initial → temporal → spatial ×2 → resolve`.
3. **Read `foundation/cpp/restir_gi.cpp` and identify each stage by line range.**
4. **Predict the cost** — 1 ray/pixel, 5 dispatches, 4 texture formats, half-res GI.
5. **Explain every "deliberate shortcut"** — half-res, drop jacobian, drop visibility, M ≤ 30, corner rotation.

## What this package does NOT cover

- The render-graph system (see `CLAUDE.md` and `source/renderer/render_graph.h`).
- The NRD ReBLUR denoiser (see `reference/reference_11_reblur_integration.md` in the engine's `RenderDoc/1_rdc/`).
- ReSTIR **DI** (the direct-illumination sibling) — the engine file `restir_di.{h,cpp}` is a stub. The paper "ReSTIR: Path Resampling for Real-Time Path Tracing" (Bitterli et al., 2020) covers it.
- The path tracer (`source/renderer/path_tracer.h`) — a separate algorithm.
- The hybrid stochastic reflections (`source/renderer/lighting/` — a separate, screen-space-only algorithm).
