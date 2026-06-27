# ReSTIR GI Educational Binary — Analysis Report

> **Binary:** `ReSTIR_Edu.exe`  (171.0 KB)
> **Path:** `restir\bin\ReSTIR_Edu.exe`
> **Build:** ReSTIR_Edu, C++17, MSVC runtime `MultiThreaded$<$<CONFIG:Debug>:Debug>`
> **Generated:** 2026-06-15T02:57:27
> **Workflow:** `analyze_edu.py` + enriching agent

## 1. Curriculum Map

The package contains 7 class files, 4 key-concept poems, and 3 cross-reference docs.

| # | Title | Path | Words | Refs |
|---|-------|------|------:|-----:|
| 00 | ReSTIR GI — Beginner Guide | `classes\00_beginner_guide.md` | 583 | 6 |
| 01 | ReSTIR GI — Class 1: Why ReSTIR? The 1-Sample Miracle | `classes\01_overview.md` | 456 | 4 |
| 02 | ReSTIR GI — Class 2: The Reservoir Data Model | `classes\02_reservoir.md` | 550 | 2 |
| 03 | ReSTIR GI — Class 3: Stage 1 — Initial Sampling | `classes\03_initial_sampling.md` | 672 | 2 |
| 04 | ReSTIR GI — Class 4: Stage 2 — Temporal Resampling | `classes\04_temporal_resampling.md` | 547 | 2 |
| 05 | ReSTIR GI — Class 5: Stages 3 & 4 — Spatial Resampling | `classes\05_spatial_resampling.md` | 587 | 2 |
| 06 | ReSTIR GI — Class 6: Stage 5 — Resolve + Handoff | `classes\06_resolve.md` | 794 | 2 |

> **[agent: 1 short paragraph — how the classes ladder up, what concept each one introduces, and which class is the keystone.]**

## 2. Source Code Inventory

Total source files: **65** across 3,347 lines. By category:

| Category | Files | Lines |
|----------|------:|------:|
| Stub layer | 15 | 1,311 |
| Minimal sources (engine code) | 10 | 1,144 |
| ReSTIR GI shaders | 5 | 526 |
| Helper shaders | 6 | 307 |
| EASTL facade | 29 | 59 |

![File line counts](C:\Git-repo-my\RealEngine\claude_class\restir\analysis\charts\file_line_counts.png)
![Source categories](C:\Git-repo-my\RealEngine\claude_class\restir\analysis\charts\source_categories.png)

> **[agent: 1 paragraph — which files are the 'real' engine code vs. stubs, and what that means for a learner. Mention the `minimal_src` ↔ `source/renderer/lighting/restir_gi.cpp` mirror.]**

## 3. The 5-Stage ReSTIR Pipeline

| Stage | HLSL file | LOC | C++ dispatcher | Dispatch calls | PSO name |
|-------|-----------|----:|----------------|---------------:|----------|
| Initial Sampling | `minimal_src\shaders\initial_sampling.hlsl` | 109 | `ReSTIRGI::InitialSampling` (L346–380) | 1 | `—` |
| Temporal Resampling | `minimal_src\shaders\temporal_resampling.hlsl` | 128 | `ReSTIRGI::TemporalResampling` (L381–421) | 1 | `—` |
| Spatial Resampling | `minimal_src\shaders\spatial_resampling.hlsl` | 106 | `ReSTIRGI::SpatialResampling` (L422–453) | 1 | `—` |
| Resolve | `minimal_src\shaders\restir_resolve.hlsl` | 118 | `ReSTIRGI::Resolve` (L454–493) | 1 | `ReSTIR GI/resolve PSO` |

![Pipeline stages](C:\Git-repo-my\RealEngine\claude_class\restir\analysis\charts\pipeline_stages.png)

> **[agent: per stage, 2–3 sentences explaining its algorithmic role — what WRS-merge does, why half-res, what the M-cap is, what the resolve's bilinear weights compute. Reference `classes/03`–`06` as the deep-dives.]**

## 4. Resource & Format Ledger

| Resource | Format | Size | Bytes/pixel |
|----------|--------|------|------------:|
| `ReSTIR GI/initial sampling PSO` | ? | unknown | 0 |
| `ReSTIR GI/temporal resampling PSO` | ? | unknown | 0 |
| `ReSTIR GI/spatial resampling PSO` | ? | unknown | 0 |
| `ReSTIR GI - initial sampling` | ? | unknown | 0 |
| `ReSTIR GI/candidate radiance` | RGBA16F | half | 8 |
| `ReSTIR GI/candidate ray direction` | R32UI | half | 4 |
| `ReSTIR GI - temporal resampling` | ? | unknown | 0 |
| `ReSTIR GI - spatial resampling` | ? | unknown | 0 |
| `ReSTIR GI/spatial reservoir radiance` | RGBA16F | half | 8 |
| `ReSTIR GI/spatial reservoir rayDireciton` | R32UI | half | 4 |
| `ReSTIR GI/spatial reservoir` | RG16F | unknown | 4 |
| `ReSTIR GI - spatial resampling` | RG16F | unknown | 4 |
| `ReSTIR GI/spatial reservoir radiance` | RGBA16F | half | 8 |
| `ReSTIR GI/spatial reservoir rayDireciton` | R32UI | half | 4 |
| `ReSTIR GI/spatial reservoir` | RG16F | unknown | 4 |
| `ReSTIR GI - resolve` | RG16F | unknown | 4 |
| `ReSTIR GI/resolve output SH` | RGBA32UI | full | 16 |
| `ReSTIR GI/resolve output variance` | R8UNORM | full | 1 |
| `ReSTIR GI/resolve output` | RGBA16F | unknown | 8 |
| `ReSTIR GI/resolve output rayDirection` | R32UI | unknown | 4 |
| `ReSTIR GI/resolve PSO` | ? | unknown | 0 |
| `ReSTIR GI/temporal reservoir sampleRadiance {}` | RGBA16F | half | 8 |
| `ReSTIR GI/temporal reservoir rayDirection {}` | R32UI | half | 4 |
| `ReSTIR GI/temporal reservoir depthNormal {}` | RG32UI | half | 8 |
| `ReSTIR GI/temporal reservoir {}` | RG16F | half | 4 |

![VRAM by resource](C:\Git-repo-my\RealEngine\claude_class\restir\analysis\charts\vram_by_resource.png)

> **[agent: explain why resolve output is full-res and the rest is half-res; why ray direction is `R32UI`; what the depthNormal format encodes. Cross-ref `shaders/restir_gi/reservoir.hlsli` for the reservoir layout.]**

## 5. Debug Markers (GPU Event Tree)

```text
ReSTIR GI   ← outer RENDER_GRAPH_EVENT macro
├── ReSTIR GI - initial sampling
├── ReSTIR GI - temporal resampling
├── ReSTIR GI - spatial resampling
└── ReSTIR GI - resolve
```

> **[agent: explain the render-graph marker convention — outer marker per subsystem, nested per pass, why a single ReSTIR toggle is the design intent. Mention the `RENDER_GRAPH_EVENT` macro.]**

## 6. Binary Runtime

- Exit code: **0**
- stdout lines: **25**
- Captured output: [`binary_stdout.txt`](binary_stdout.txt)

> **[agent: 1 paragraph — what does it mean that the binary runs cleanly to exit 0 while issuing zero real GPU dispatches? Tie back to the stub layer; the educational package proves the algorithm wiring is correct without any hardware.]**

## 7. Build Configuration

- **CMake:** 3.16
- **Project:** ReSTIR_Edu
- **C++ standard:** C++17
- **MSVC runtime:** `MultiThreaded$<$<CONFIG:Debug>:Debug>`
- **Targets:** ReSTIR_Edu, ReSTIR_Edu, ReSTIR_Edu
- **MSVC defines:** 2 (`/DUNICODE`, `/EHsc`, `/arch:AVX2`, …)
- **Default `RE_EDU_COMPILE_SHADERS`:** OFF

> **[agent: 1 paragraph — why static runtime was chosen for an educational package, and what `RE_EDU_COMPILE_SHADERS=ON` actually invokes (the DXC block at the bottom of the CMake file).]**

## 8. Curriculum Coverage Matrix

![Concept coverage](C:\Git-repo-my\RealEngine\claude_class\restir\analysis\charts\concept_coverage.png)

> **[agent: read the matrix; call out which concepts appear early vs late, which are referenced but not deeply explained, and which ones a learner should follow up on in the upstream ReSTIR paper.]**

## 9. Recommended Reading Order

> **[agent: 5-step numbered list. Inputs available: the curriculum map above, the file line counts in §2, the concept coverage in §8. Optimize for: don't waste the learner's time, build intuition before complexity.]**

## 10. Appendix — Raw Data

Full machine-readable payload in [`data.json`](data.json).

<details><summary>Click to expand data.json</summary>

```json
{
  "generated_at": "2026-06-15T02:57:27",
  "files": [
    {
      "path": "minimal_src/restir_di.cpp",
      "name": "restir_di.cpp",
      "category": "Minimal sources (engine code)",
      "loc": 9,
      "includes": [
        "restir_di.h"
      ]
    },
    {
      "path": "minimal_src/restir_di.h",
      "name": "restir_di.h",
      "category": "Minimal sources (engine code)",
      "loc": 12,
      "includes": [
        "../render_graph.h"
      ]
    },
    {
      "path": "minimal_src/restir_gi.cpp",
      "name": "restir_gi.cpp",
      "category": "Minimal sources (engine code)",
      "loc": 529,
      "includes": [
        "restir_gi.h",
        "gi_denoiser.h",
        "gi_denoiser_nrd.h",
        "../renderer.h",
        "utils/gui_util.h",
        "utils/fmt.h"
      ]
    },
    {
      "path": "minimal_src/restir_gi.h",
      "name": "restir_gi.h",
      "category": "Minimal sources (engine code)",
      "loc": 68,
      "includes": [
        "core/platform.h",
        "../render_graph.h",
        "../resource/texture_2d.h"
      ]
    },
    {
      "path": "minimal_src/shaders/initial_sampling.hlsl",
      "name": "initial_sampling.hlsl",
      "category": "Minimal sources (engine code)",
      "loc": 109,
      "includes": [
        "reservoir.hlsli",
        "../ray_trace.hlsli",
        "../random.hlsli",
        "../importance_sampling.hlsli"
      ]
    },
    {
      "path": "minimal_src/shaders/reservoir.hlsli",
      "name": "reservoir.hlsli",
      "category": "Minimal sources (engine code)",
      "loc": 65,
      "includes": [
        "../common.hlsli"
      ]
    },
    {
      "path": "minimal_src/shaders/restir_resolve.hlsl",
      "name": "restir_resolve.hlsl",
      "category": "Minimal sources (engine code)",
      "loc": 118,
      "includes": [
        "../common.hlsli",
        "../bilinear.hlsli",
        "../recurrent_blur/sh.hlsli"
      ]
    },
    {
      "path": "minimal_src/shaders/sample_validation.hlsl",
      "name": "sample_validation.hlsl",
      "category": "Minimal sources (engine code)",
      "loc": 0,
      "includes": []
    },
    {
      "path": "minimal_src/shaders/spatial_resampling.hlsl",
      "name": "spatial_resampling.hlsl",
      "category": "Minimal sources (engine code)",
      "loc": 106,
      "includes": [
        "reservoir.hlsli",
        "../random.hlsli",
        "../importance_sampling.hlsli"
      ]
    },
    {
      "path": "minimal_src/shaders/temporal_resampling.hlsl",
      "name": "temporal_resampling.hlsl",
      "category": "Minimal sources (engine code)",
      "loc": 128,
      "includes": [
        "reservoir.hlsli",
        "../random.hlsli"
      ]
    },
    {
      "path": "shaders/bilinear.hlsli",
      "name": "bilinear.hlsli",
      "category": "Helper shaders",
      "loc": 73,
      "includes": []
    },
    {
      "path": "shaders/common.hlsli",
      "name": "common.hlsli",
      "category": "Helper shaders",
      "loc": 113,
      "includes": []
    },
    {
      "path": "shaders/importance_sampling.hlsli",
      "name": "importance_sampling.hlsli",
      "category": "Helper shaders",
      "loc": 19,
      "includes": []
    },
    {
      "path": "shaders/random.hlsli",
      "name": "random.hlsli",
      "category": "Helper shaders",
      "loc": 40,
      "includes": []
    },
    {
      "path": "shaders/ray_trace.hlsli",
      "name": "ray_trace.hlsli",
      "category": "Helper shaders",
      "loc": 59,
      "includes": []
    },
    {
      "path": "shaders/recurrent_blur/sh.hlsli",
      "name": "sh.hlsli",
      "category": "Helper shaders",
      "loc": 3,
      "includes": [
        "../bilinear.hlsli"
      ]
    },
    {
      "path": "shaders/restir_gi/initial_sampling.hlsl",
      "name": "initial_sampling.hlsl",
      "category": "ReSTIR GI shaders",
      "loc": 109,
      "includes": [
        "reservoir.hlsli",
        "../ray_trace.hlsli",
        "../random.hlsli",
        "../importance_sampling.hlsli"
      ]
    },
    {
      "path": "shaders/restir_gi/reservoir.hlsli",
      "name": "reservoir.hlsli",
      "category": "ReSTIR GI shaders",
      "loc": 65,
      "includes": [
        "../common.hlsli"
      ]
    },
    {
      "path": "shaders/restir_gi/restir_resolve.hlsl",
      "name": "restir_resolve.hlsl",
      "category": "ReSTIR GI shaders",
      "loc": 118,
      "includes": [
        "../common.hlsli",
        "../bilinear.hlsli",
        "../recurrent_blur/sh.hlsli"
      ]
    },
    {
      "path": "shaders/restir_gi/spatial_resampling.hlsl",
      "name": "spatial_resampling.hlsl",
      "category": "ReSTIR GI shaders",
      "loc": 106,
      "includes": [
        "reservoir.hlsli",
        "../random.hlsli",
        "../importance_sampling.hlsli"
      ]
    },
    {
      "path": "shaders/restir_gi/temporal_resampling.hlsl",
      "name": "temporal_resampling.hlsl",
      "category": "ReSTIR GI shaders",
      "loc": 128,
      "includes": [
        "reservoir.hlsli",
        "../random.hlsli"
      ]
    },
    {
      "path": "source/EASTL.h",
      "name": "EASTL.h",
      "category": "Stub layer",
      "loc": 138,
      "includes": [
        "memory",
        "vector",
        "string",
        "utility",
        "algorithm",
        "cassert",
        "cstdint",
        "cstring",
        "cstddef",
        "initializer_list",
        "array",
        "type_traits",
        "functional",
        "unordered_map",
        "unordered_set",
        "map",
        "set",
        "atomic",
        "mutex",
        "optional",
        "variant",
        "tuple",
        "bitset",
        "numeric",
        "iterator",
        "random",
        "chrono",
        "iomanip",
        "sstream",
        "fstream",
        "cassert"
      ]
    },
    {
      "path": "source/main.cpp",
      "name": "main.cpp",
      "category": "Stub layer",
      "loc": 74,
      "includes": [
        "renderer/lighting/restir_gi.h",
        "renderer/lighting/restir_di.h",
        "renderer/renderer.h",
        "renderer/render_graph.h",
        "EASTL/string.h",
        "cstdio",
        "cstdint"
      ]
    },
    {
      "path": "source/core/platform.h",
      "name": "platform.h",
      "category": "Stub layer",
      "loc": 13,
      "includes": [
        "TargetConditionals.h"
      ]
    },
    {
      "path": "source/EASTL/algorithm.h",
      "name": "algorithm.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/array.h",
      "name": "array.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/assert.h",
      "name": "assert.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/atomic.h",
      "name": "atomic.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/bitset.h",
      "name": "bitset.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/chrono.h",
      "name": "chrono.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/compare.h",
      "name": "compare.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/functional.h",
      "name": "functional.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/initializer_list.h",
      "name": "initializer_list.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/iterator.h",
      "name": "iterator.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/limits.h",
      "name": "limits.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/map.h",
      "name": "map.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/memory.h",
      "name": "memory.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/numeric.h",
      "name": "numeric.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/numeric_limits.h",
      "name": "numeric_limits.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/optional.h",
      "name": "optional.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/pair.h",
      "name": "pair.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/random.h",
      "name": "random.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/set.h",
      "name": "set.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/span.h",
      "name": "span.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/string.h",
      "name": "string.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/tuple.h",
      "name": "tuple.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/type_traits.h",
      "name": "type_traits.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/unique_ptr.h",
      "name": "unique_ptr.h",
      "category": "EASTL facade",
      "loc": 3,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/unordered_map.h",
      "name": "unordered_map.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/unordered_set.h",
      "name": "unordered_set.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/utility.h",
      "name": "utility.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/variant.h",
      "name": "variant.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/EASTL/vector.h",
      "name": "vector.h",
      "category": "EASTL facade",
      "loc": 2,
      "includes": [
        "../EASTL.h"
      ]
    },
    {
      "path": "source/gfx/gfx.h",
      "name": "gfx.h",
      "category": "Stub layer",
      "loc": 110,
      "includes": [
        "cstdint",
        "EASTL/string.h"
      ]
    },
    {
      "path": "source/renderer/renderer.h",
      "name": "renderer.h",
      "category": "Stub layer",
      "loc": 48,
      "includes": [
        "gfx/gfx.h",
        "EASTL/string.h",
        "EASTL/vector.h",
        "EASTL/unique_ptr.h"
      ]
    },
    {
      "path": "source/renderer/render_graph.h",
      "name": "render_graph.h",
      "category": "Stub layer",
      "loc": 117,
      "includes": [
        "cstdint",
        "gfx/gfx.h",
        "EASTL/vector.h",
        "EASTL/string.h"
      ]
    },
    {
      "path": "source/renderer/lighting/gi_denoiser.h",
      "name": "gi_denoiser.h",
      "category": "Stub layer",
      "loc": 29,
      "includes": [
        "../render_graph.h",
        "../resource/texture_2d.h",
        "EASTL/unique_ptr.h"
      ]
    },
    {
      "path": "source/renderer/lighting/gi_denoiser_nrd.h",
      "name": "gi_denoiser_nrd.h",
      "category": "Stub layer",
      "loc": 30,
      "includes": [
        "core/platform.h",
        "../render_graph.h",
        "../resource/texture_2d.h",
        "EASTL/unique_ptr.h"
      ]
    },
    {
      "path": "source/renderer/lighting/restir_di.cpp",
      "name": "restir_di.cpp",
      "category": "Stub layer",
      "loc": 9,
      "includes": [
        "restir_di.h"
      ]
    },
    {
      "path": "source/renderer/lighting/restir_di.h",
      "name": "restir_di.h",
      "category": "Stub layer",
      "loc": 12,
      "includes": [
        "../render_graph.h"
      ]
    },
    {
      "path": "source/renderer/lighting/restir_gi.cpp",
      "name": "restir_gi.cpp",
      "category": "Stub layer",
      "loc": 529,
      "includes": [
        "restir_gi.h",
        "gi_denoiser.h",
        "gi_denoiser_nrd.h",
        "../renderer.h",
        "utils/gui_util.h",
        "utils/fmt.h"
      ]
    },
    {
      "path": "source/renderer/lighting/restir_gi.h",
      "name": "restir_gi.h",
      "category": "Stub layer",
      "loc": 68,
      "includes": [
        "core/platform.h",
        "../render_graph.h",
        "../resource/texture_2d.h"
      ]
    },
    {
      "path": "source/renderer/resource/texture_2d.h",
      "name": "texture_2d.h",
      "category": "Stub layer",
      "loc": 36,
      "includes": [
        "gfx/gfx.h",
        "EASTL/string.h",
        "EASTL/vector.h",
        "EASTL/unique_ptr.h"
      ]
    },
    {
      "path": "source/utils/fmt.h",
      "name": "fmt.h",
      "category": "Stub layer",
      "loc": 80,
      "includes": [
        "string",
        "string_view",
        "vector",
        "stdexcept",
        "utility",
        "../EASTL/string.h"
      ]
    },
    {
      "path": "source/utils/gui_util.h",
      "name": "gui_util.h",
      "category": "Stub layer",
      "loc": 18,
      "includes": [
        "cstdint"
      ]
    }
  ],
  "totals": {
    "files": 65,
    "loc": 3347
  },
  "source_by_category": [
    [
      "Stub layer",
      15,
      1311
    ],
    [
      "Minimal sources (engine code)",
      10,
      1144
    ],
    [
      "ReSTIR GI shaders",
      5,
      526
    ],
    [
      "Helper shaders",
      6,
      307
    ],
    [
      "EASTL facade",
      29,
      59
    ]
  ],
  "curriculum": {
    "classes": [
      {
        "num": "00",
        "title": "ReSTIR GI \u2014 Beginner Guide",
        "path": "classes\\00_beginner_guide.md",
        "words": 583,
        "ref_count": 6,
        "refs": [
          "classes/01_overview.md",
          "key_concepts/kc_01_reservoir.md",
          "key_concepts/kc_02_pipeline.md",
          "key_concepts/kc_03_resolve.md",
          "minimal_src/restir_gi.h",
          "minimal_src/shaders/reservoir.h"
        ]
      },
      {
        "num": "01",
        "title": "ReSTIR GI \u2014 Class 1: Why ReSTIR? The 1-Sample Miracle",
        "path": "classes\\01_overview.md",
        "words": 456,
        "ref_count": 4,
        "refs": [
          "classes/02_reservoir.md",
          "minimal_src/restir_gi.h",
          "source/renderer/lighting/restir_gi.cpp"
        ]
      },
      {
        "num": "02",
        "title": "ReSTIR GI \u2014 Class 2: The Reservoir Data Model",
        "path": "classes\\02_reservoir.md",
        "words": 550,
        "ref_count": 2,
        "refs": [
          "key_concepts/kc_01_reservoir.md",
          "minimal_src/shaders/reservoir.h"
        ]
      },
      {
        "num": "03",
        "title": "ReSTIR GI \u2014 Class 3: Stage 1 \u2014 Initial Sampling",
        "path": "classes\\03_initial_sampling.md",
        "words": 672,
        "ref_count": 2,
        "refs": [
          "minimal_src/restir_gi.h",
          "minimal_src/shaders/initial_sampling.hlsl"
        ]
      },
      {
        "num": "04",
        "title": "ReSTIR GI \u2014 Class 4: Stage 2 \u2014 Temporal Resampling",
        "path": "classes\\04_temporal_resampling.md",
        "words": 547,
        "ref_count": 2,
        "refs": [
          "minimal_src/shaders/reservoir.h",
          "minimal_src/shaders/temporal_resampling.hlsl"
        ]
      },
      {
        "num": "05",
        "title": "ReSTIR GI \u2014 Class 5: Stages 3 & 4 \u2014 Spatial Resampling",
        "path": "classes\\05_spatial_resampling.md",
        "words": 587,
        "ref_count": 2,
        "refs": [
          "classes/04_temporal_resampling.md",
          "minimal_src/shaders/spatial_resampling.hlsl"
        ]
      },
      {
        "num": "06",
        "title": "ReSTIR GI \u2014 Class 6: Stage 5 \u2014 Resolve + Handoff",
        "path": "classes\\06_resolve.md",
        "words": 794,
        "ref_count": 2,
        "refs": [
          "minimal_src/README.md",
          "minimal_src/shaders/restir_resolve.hlsl"
        ]
      }
    ],
    "key_concepts": [
      {
        "path": "key_concepts\\kc_01_reservoir.md",
        "title": "Key Concept: The Reservoir (Weighted Reservoir Sampling)",
        "words": 224
      },
      {
        "path": "key_concepts\\kc_02_pipeline.md",
        "title": "Key Concept: The 5-Stage ReSTIR GI Pipeline",
        "words": 232
      },
      {
        "path": "key_concepts\\kc_03_resolve.md",
        "title": "Key Concept: The Resolve Stage (Half \u2192 Full)",
        "words": 261
      },
      {
        "path": "key_concepts\\kc_04_wrs.md",
        "title": "Key Concept: Weighted Reservoir Sampling (WRS)",
        "words": 300
      }
    ],
    "references": [
      {
        "path": "reference\\reference_02_frame_dag.md",
        "title": "02 \u2014 Frame DAG (Mermaid)",
        "words": 1702
      },
      {
        "path": "reference\\reference_04_source_index.md",
        "title": "04 \u2014 Source Index",
        "words": 1365
      },
      {
        "path": "reference\\reference_10_restir_gi.md",
        "title": "10 \u2014 ReSTIR GI (the system the IDE opened)",
        "words": 2378
      }
    ]
  },
  "concept_matrix": {
    "00": {
      "Reservoir struct": 1,
      "WRS merge": 1,
      "1 ray / 1 spp": 1,
      "Temporal reuse": 1,
      "Spatial reuse": 1,
      "Half-resolution": 1,
      "Bilinear resolve": 1,
      "Denoiser (NRD)": 1,
      "Denoiser (Custom)": 0,
      "Shadow / visibility": 0,
      "Jacobian": 0,
      "M-cap / bias": 0
    },
    "01": {
      "Reservoir struct": 1,
      "WRS merge": 1,
      "1 ray / 1 spp": 1,
      "Temporal reuse": 1,
      "Spatial reuse": 1,
      "Half-resolution": 1,
      "Bilinear resolve": 1,
      "Denoiser (NRD)": 1,
      "Denoiser (Custom)": 0,
      "Shadow / visibility": 0,
      "Jacobian": 0,
      "M-cap / bias": 0
    },
    "02": {
      "Reservoir struct": 1,
      "WRS merge": 1,
      "1 ray / 1 spp": 0,
      "Temporal reuse": 1,
      "Spatial reuse": 1,
      "Half-resolution": 0,
      "Bilinear resolve": 0,
      "Denoiser (NRD)": 0,
      "Denoiser (Custom)": 0,
      "Shadow / visibility": 0,
      "Jacobian": 0,
      "M-cap / bias": 1
    },
    "03": {
      "Reservoir struct": 1,
      "WRS merge": 0,
      "1 ray / 1 spp": 1,
      "Temporal reuse": 1,
      "Spatial reuse": 0,
      "Half-resolution": 1,
      "Bilinear resolve": 0,
      "Denoiser (NRD)": 1,
      "Denoiser (Custom)": 0,
      "Shadow / visibility": 1,
      "Jacobian": 0,
      "M-cap / bias": 0
    },
    "04": {
      "Reservoir struct": 1,
      "WRS merge": 1,
      "1 ray / 1 spp": 0,
      "Temporal reuse": 1,
      "Spatial reuse": 1,
      "Half-resolution": 1,
      "Bilinear resolve": 0,
      "Denoiser (NRD)": 0,
      "Denoiser (Custom)": 0,
      "Shadow / visibility": 0,
      "Jacobian": 0,
      "M-cap / bias": 0
    },
    "05": {
      "Reservoir struct": 1,
      "WRS merge": 0,
      "1 ray / 1 spp": 0,
      "Temporal reuse": 1,
      "Spatial reuse": 1,
      "Half-resolution": 1,
      "Bilinear resolve": 0,
      "Denoiser (NRD)": 1,
      "Denoiser (Custom)": 0,
      "Shadow / visibility": 1,
      "Jacobian": 1,
      "M-cap / bias": 1
    },
    "06": {
      "Reservoir struct": 1,
      "WRS merge": 0,
      "1 ray / 1 spp": 0,
      "Temporal reuse": 1,
      "Spatial reuse": 0,
      "Half-resolution": 1,
      "Bilinear resolve": 1,
      "Denoiser (NRD)": 1,
      "Denoiser (Custom)": 1,
      "Shadow / visibility": 0,
      "Jacobian": 0,
      "M-cap / bias": 1
    }
  },
  "stages": [
    {
      "stem": "initial_sampling",
      "label": "Initial Sampling",
      "path": "minimal_src\\shaders\\initial_sampling.hlsl",
      "loc": 109,
      "includes": [
        "reservoir.hlsli",
        "../ray_trace.hlsli",
        "../random.hlsli",
        "../importance_sampling.hlsli"
      ],
      "cpp_name": "InitialSampling"
    },
    {
      "stem": "temporal_resampling",
      "label": "Temporal Resampling",
      "path": "minimal_src\\shaders\\temporal_resampling.hlsl",
      "loc": 128,
      "includes": [
        "reservoir.hlsli",
        "../random.hlsli"
      ],
      "cpp_name": "TemporalResampling"
    },
    {
      "stem": "spatial_resampling",
      "label": "Spatial Resampling",
      "path": "minimal_src\\shaders\\spatial_resampling.hlsl",
      "loc": 106,
      "includes": [
        "reservoir.hlsli",
        "../random.hlsli",
        "../importance_sampling.hlsli"
      ],
      "cpp_name": "SpatialResampling"
    },
    {
      "stem": "restir_resolve",
      "label": "Resolve",
      "path": "minimal_src\\shaders\\restir_resolve.hlsl",
      "loc": 118,
      "includes": [
        "../common.hlsli",
        "../bilinear.hlsli",
        "../recurrent_blur/sh.hlsli"
      ],
      "cpp_name": "Resolve"
    },
    {
      "stem": "reservoir",
      "label": "Reservoir helper",
      "path": "minimal_src\\shaders\\reservoir.hlsli",
      "loc": 65,
      "includes": [
        "../common.hlsli"
      ],
      "cpp_name": ""
    }
  ],
  "dispatchers": {
    "OnGui": {
      "start_line": 30,
      "end_line": 51,
      "loc": 22,
      "dispatch_calls": 0,
      "pso_names": [],
      "pass_names": [],
      "rg_events": [],
      "gfx_formats": []
    },
    "AddPass": {
      "start_line": 52,
      "end_line": 345,
      "loc": 294,
      "dispatch_calls": 0,
      "pso_names": [],
      "pass_names": [
        "ReSTIR GI - initial sampling",
        "ReSTIR GI - temporal resampling",
        "ReSTIR GI - spatial resampling",
        "ReSTIR GI - spatial resampling",
        "ReSTIR GI - resolve"
      ],
      "rg_events": [
        "ReSTIR GI"
      ],
      "gfx_formats": [
        [
          "RGBA16F",
          4
        ],
        [
          "R32UI",
          4
        ],
        [
          "RG16F",
          2
        ],
        [
          "RGBA32UI",
          1
        ],
        [
          "R8UNORM",
          1
        ]
      ]
    },
    "InitialSampling": {
      "start_line": 346,
      "end_line": 380,
      "loc": 35,
      "dispatch_calls": 1,
      "pso_names": [],
      "pass_names": [],
      "rg_events": [],
      "gfx_formats": []
    },
    "TemporalResampling": {
      "start_line": 381,
      "end_line": 421,
      "loc": 41,
      "dispatch_calls": 1,
      "pso_names": [],
      "pass_names": [],
      "rg_events": [],
      "gfx_formats": []
    },
    "SpatialResampling": {
      "start_line": 422,
      "end_line": 453,
      "loc": 32,
      "dispatch_calls": 1,
      "pso_names": [],
      "pass_names": [],
      "rg_events": [],
      "gfx_formats": []
    },
    "Resolve": {
      "start_line": 454,
      "end_line": 493,
      "loc": 40,
      "dispatch_calls": 1,
      "pso_names": [
        "ReSTIR GI/resolve PSO"
      ],
      "pass_names": [],
      "rg_events": [],
      "gfx_formats": []
    },
    "InitTemporalBuffers": {
      "start_line": 494,
      "end_line": 519,
      "loc": 26,
      "dispatch_calls": 0,
      "pso_names": [],
      "pass_names": [],
      "rg_events": [],
      "gfx_formats": [
        [
          "RGBA16F",
          1
        ],
        [
          "R32UI",
          1
        ],
        [
          "RG32UI",
          1
        ],
        [
          "RG16F",
          1
        ]
      ]
    },
    "ResetTemporalBuffers": {
      "start_line": 520,
      "end_line": 529,
      "loc": 10,
      "dispatch_calls": 0,
      "pso_names": [],
      "pass_names": [],
      "rg_events": [],
      "gfx_formats": []
    }
  },
  "all_rg_events": [
    "ReSTIR GI"
  ],
  "all_pass_names": [
    "ReSTIR GI - initial sampling",
    "ReSTIR GI - temporal resampling",
    "ReSTIR GI - spatial resampling",
    "ReSTIR GI - spatial resampling",
    "ReSTIR GI - resolve"
  ],
  "resources": [
    {
      "name": "ReSTIR GI/initial sampling PSO",
      "format": "?",
      "size": "unknown",
      "bpp": 0
    },
    {
      "name": "ReSTIR GI/temporal resampling PSO",
      "format": "?",
      "size": "unknown",
      "bpp": 0
    },
    {
      "name": "ReSTIR GI/spatial resampling PSO",
      "format": "?",
      "size": "unknown",
      "bpp": 0
    },
    {
      "name": "ReSTIR GI - initial sampling",
      "format": "?",
      "size": "unknown",
      "bpp": 0
    },
    {
      "name": "ReSTIR GI/candidate radiance",
      "format": "RGBA16F",
      "size": "half",
      "bpp": 8
    },
    {
      "name": "ReSTIR GI/candidate ray direction",
      "format": "R32UI",
      "size": "half",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI - temporal resampling",
      "format": "?",
      "size": "unknown",
      "bpp": 0
    },
    {
      "name": "ReSTIR GI - spatial resampling",
      "format": "?",
      "size": "unknown",
      "bpp": 0
    },
    {
      "name": "ReSTIR GI/spatial reservoir radiance",
      "format": "RGBA16F",
      "size": "half",
      "bpp": 8
    },
    {
      "name": "ReSTIR GI/spatial reservoir rayDireciton",
      "format": "R32UI",
      "size": "half",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI/spatial reservoir",
      "format": "RG16F",
      "size": "unknown",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI - spatial resampling",
      "format": "RG16F",
      "size": "unknown",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI/spatial reservoir radiance",
      "format": "RGBA16F",
      "size": "half",
      "bpp": 8
    },
    {
      "name": "ReSTIR GI/spatial reservoir rayDireciton",
      "format": "R32UI",
      "size": "half",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI/spatial reservoir",
      "format": "RG16F",
      "size": "unknown",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI - resolve",
      "format": "RG16F",
      "size": "unknown",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI/resolve output SH",
      "format": "RGBA32UI",
      "size": "full",
      "bpp": 16
    },
    {
      "name": "ReSTIR GI/resolve output variance",
      "format": "R8UNORM",
      "size": "full",
      "bpp": 1
    },
    {
      "name": "ReSTIR GI/resolve output",
      "format": "RGBA16F",
      "size": "unknown",
      "bpp": 8
    },
    {
      "name": "ReSTIR GI/resolve output rayDirection",
      "format": "R32UI",
      "size": "unknown",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI/resolve PSO",
      "format": "?",
      "size": "unknown",
      "bpp": 0
    },
    {
      "name": "ReSTIR GI/temporal reservoir sampleRadiance {}",
      "format": "RGBA16F",
      "size": "half",
      "bpp": 8
    },
    {
      "name": "ReSTIR GI/temporal reservoir rayDirection {}",
      "format": "R32UI",
      "size": "half",
      "bpp": 4
    },
    {
      "name": "ReSTIR GI/temporal reservoir depthNormal {}",
      "format": "RG32UI",
      "size": "half",
      "bpp": 8
    },
    {
      "name": "ReSTIR GI/temporal reservoir {}",
      "format": "RG16F",
      "size": "half",
      "bpp": 4
    }
  ],
  "binary": {
    "name": "ReSTIR_Edu.exe",
    "path": "restir\\bin\\ReSTIR_Edu.exe",
    "size_kb": 171.0,
    "exit_code": 0,
    "stdout_lines": 25
  },
  "build": {
    "cmake_minimum": "3.16",
    "project": "ReSTIR_Edu",
    "cxx_standard": "17",
    "msvc_runtime": "MultiThreaded$<$<CONFIG:Debug>:Debug>",
    "defines": [
      "/DUNICODE",
      "/D_UNICODE"
    ],
    "compile_defs": [
      "NOMINMAX\n    _CRT_SECURE_NO_WARNINGS\n    EASTL_EASTDC_VSNPRINTF=0\n"
    ],
    "edc_compile_shaders_default": "OFF",
    "binary_outputs": [
      "${RE_EDU_ROOT}/bin)",
      "${RE_EDU_ROOT}/bin)"
    ],
    "targets": [
      "ReSTIR_Edu",
      "ReSTIR_Edu",
      "ReSTIR_Edu"
    ]
  }
}
```

</details>
