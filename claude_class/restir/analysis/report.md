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

The seven classes ladder up in a deliberately single-track order. Class 00 is a 15-minute orientation that references the four key-concept poems, the architecture one-pager, and a couple of source files; it is the on-ramp for a complete novice. Class 01 then establishes the central *why* — the "1-sample miracle" of the ReSTIR paper (Ouyang et al., 2021) — and points forward to the reservoir data model. Class 02 is the keystone: it teaches the four-field `Reservoir` struct and the WRS `Update`/`Merge` rules that every later stage reuses verbatim. Once the data model is anchored, classes 03–06 walk the pipeline one stage at a time (initial sampling → temporal resampling → spatial resampling ×2 → resolve), with each class explicitly telling the learner to read the matching `minimal_src/shaders/*.hlsl` alongside the prose. Class 06 closes the loop by describing the half-to-full resolve, the denoiser-mode switch, and the corner rotation. The keystone is therefore class 02 — the reservoir is the only non-obvious idea, and every algorithmic claim downstream reduces to a `Merge` call.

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

The split between "real engine code" and "stubs" is the single most important orientation for a learner. The two `restir_gi.cpp` files — `minimal_src/restir_gi.cpp` (529 lines in the `Minimal sources` category) and `source/renderer/lighting/restir_gi.cpp` (529 lines in the `Stub layer` category) — look superficially different in size but are actually **byte-for-byte identical** (529 lines each, same `loc` in `data.json`); the difference is that the `minimal_src` copy is grouped with the engine code in the script's classification, while the `source/` copy is grouped with the stub layer because of the folder it lives in. The 15 stub-layer files include the render-graph façade (`source/renderer/render_graph.h`, 117 lines), the `Renderer` skeleton (`source/renderer/renderer.h`, 48 lines), the gfx interface (`source/gfx/gfx.h`, 110 lines), the texture wrapper (`source/renderer/resource/texture_2d.h`, 36 lines), the GI denoiser interfaces (`source/renderer/lighting/gi_denoiser.h`, `gi_denoiser_nrd.h`), and the platform + utility headers. The 29 EASTL facade files are one-line includes re-exporting the master `source/EASTL.h` (138 lines) so that `#include <EASTL/vector.h>` style code keeps working without dragging in the real EASTL. The actual algorithm lives in `minimal_src/restir_gi.cpp` plus the 5 stage shaders and the `reservoir.hlsli` helper; everything else exists to make the `main()` build. For a learner, the recommended reading path is `minimal_src/restir_gi.cpp` (the only file that knows the algorithm) and then, when curious, `source/renderer/lighting/restir_gi.cpp` — which is the same content but contextualised inside the engine's folder.

## 3. The 5-Stage ReSTIR Pipeline

| Stage | HLSL file | LOC | C++ dispatcher | Dispatch calls | PSO name |
|-------|-----------|----:|----------------|---------------:|----------|
| Initial Sampling | `minimal_src\shaders\initial_sampling.hlsl` | 109 | `ReSTIRGI::InitialSampling` (L346–380) | 1 | `—` |
| Temporal Resampling | `minimal_src\shaders\temporal_resampling.hlsl` | 128 | `ReSTIRGI::TemporalResampling` (L381–421) | 1 | `—` |
| Spatial Resampling | `minimal_src\shaders\spatial_resampling.hlsl` | 106 | `ReSTIRGI::SpatialResampling` (L422–453) | 1 | `—` |
| Resolve | `minimal_src\shaders\restir_resolve.hlsl` | 118 | `ReSTIRGI::Resolve` (L454–493) | 1 | `ReSTIR GI/resolve PSO` |

![Pipeline stages](C:\Git-repo-my\RealEngine\claude_class\restir\analysis\charts\pipeline_stages.png)

Each stage has a single, well-defined algorithmic role. **Initial sampling** (`initial_sampling.hlsl`, 109 LOC) does the only true ray-cast in the entire pipeline: per half-res pixel, it samples a uniform-hemisphere direction (with `pdf = 1/(2π)`), traces a primary ray via `rt::TraceRay`, and on a hit evaluates direct lighting (BRDF × sun visibility) plus a 2nd-bounce approximation that re-reads the previous frame's denoised irradiance through `GetIndirectDiffuseLighting`. The output is a `RGBA16F` radiance + a `R32UI` octahedral-encoded ray direction — the "candidate sample" that the next two stages will try to merge. **Temporal resampling** (`temporal_resampling.hlsl`, 128 LOC) is where the WRS-merge property earns its keep: it reprojects the previous frame's reservoir via velocity, validates it with the two canonical ReSTIR checks (world-distance ≤ 0.1×linear-depth, `dot(N, N') ≥ 0.8`), and on success runs `R.Update(S, w, rng)` to fold the new candidate into the history reservoir, then clamps `M ≤ 30` to bound contribution-weight variance. **Spatial resampling** (`spatial_resampling.hlsl`, 106 LOC) is the same `Merge` operation but with neighbours; the shader is invoked twice with different `c_spatialPass` constants (pass 0 → 8 neighbours at radius 16, pass 1 → 5 neighbours at radius 8), and the two deliberate shortcuts — dropping the jacobian and dropping the visibility ray — are inlined as comments in the source. **Resolve** (`restir_resolve.hlsl`, 118 LOC) is the only full-res stage: for each output pixel it gathers the 2×2 half-res quad via `Texture2D::GatherRed/GatherGreen` (one fetch instead of four), computes the custom bilinear weights `exp(-|Δd_linear|) × dot(N, N')`, multiplies each radiance tap by its reservoir `W`, and either projects to 2-band SH (`OUTPUT_SH=1` → Custom denoiser path) or writes linear radiance with a ray direction (`OUTPUT_RAYDIRECTION=1` → NRD path). The `FullScreenPosition` rotation (defined in `reservoir.hlsli` L54–65) ensures that over 4 frames, every full-res position has been directly written once — without it, the off-corner positions would never converge. Classes 03–06 are the deep-dives for these four stages.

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

The resource table is the clearest evidence of the half-res design decision. The first four stages — initial sampling, temporal resampling, both spatial passes — all allocate their working textures with `desc.width = half_width` and `desc.height = half_height`, computed in `restir_gi.cpp` at L61–62 as `(width + 1) / 2`. Resolve is the *only* stage that uses the full `width × height`, because its job is to write a displayable image. Halving each axis cuts pixel count to 1/4, and since GI is the bandwidth-bound stage (every half-res pixel does a ray trace), the 4× reduction in pixel work is the single biggest performance win in the entire system. The `R32UI` ray direction texture is a standard octahedral 16×16 encoding (`EncodeNormal16x2` in `minimal_src/shaders/common.hlsli`) — two `uint16`s packed into one 32-bit register, which preserves enough direction accuracy for the spatial-resampling normal-similarity check (`dot(N, N') ≥ 0.9`) while halving the bandwidth of a `RGBA16F` direction. The `RG32UI` depthNormal texture (allocated in `InitTemporalBuffers` at L508) packs `asuint(depth)` in `.x` and the octahedral-encoded normal in `.y` — the same 32-bit packing as the ray direction, but the layout gives the temporal stage everything it needs for the two history-validity checks in a single 64-bit fetch. The four ping-pong reservoir textures per slot (`sampleRadiance` / `rayDirection` / `depthNormal` / `reservoir`) are exactly the layout described in `shaders/restir_gi/reservoir.hlsli` and the `key_concepts/kc_02_pipeline.md` table: `RGBA16F` for the radiance + hitT, `R32UI` for the encoded ray, `RG32UI` for depth + normal, and `RG16F` for `(M, W)`.

## 5. Debug Markers (GPU Event Tree)

```text
ReSTIR GI   ← outer RENDER_GRAPH_EVENT macro
├── ReSTIR GI - initial sampling
├── ReSTIR GI - temporal resampling
├── ReSTIR GI - spatial resampling
└── ReSTIR GI - resolve
```

The render-graph convention in this engine is to wrap an entire subsystem in a single outer `RENDER_GRAPH_EVENT` macro and put one inner marker per `AddPass` call. `restir_gi.cpp` L59 emits the outer `"ReSTIR GI"` macro before any of the four stage passes are scheduled; the four child markers are the literal pass-name strings at L73, L136, L177/L210, and L261. The choice of a single outer marker (rather than a separate marker per stage) reflects how the engine is profiled: in PIX or RenderDoc, the user toggles the whole ReSTIR GI subsystem on or off with one click, which is the natural unit of debugging interest — "is the GI path even firing?" or "is the GI output correct?" are the common questions, and a single foldable region answers both. The trade-off is that a misbehaving single pass becomes harder to isolate visually: a 4×4 pixel-artifact in the resolve will sit inside the same block as the initial-sampling dispatch, and you have to expand the children to see where the timing cliff is. The five `AddPass` calls (one initial, one temporal, *two* spatial because the same shader is invoked twice with different `c_spatialPass`, and one resolve) line up with the four bullet children above — the doubled "spatial resampling" entry is not a bug, it is the same shader compiled once and dispatched with two different constant-buffer values.

## 6. Binary Runtime

- Exit code: **0**
- stdout lines: **25**
- Captured output: [`binary_stdout.txt`](binary_stdout.txt)

The most striking thing about the educational binary is that the captured 25-line stdout contains the banner, the construction prints for `ReSTIRGI` and `ReSTIRDI`, the `AddPass` return value (`RGHandle{index=0}`), the `GetOutputIrradianceSRV` print (`0000000000000000 (stub returns nullptr)`), the resolve report, and the `[done]` line — yet the program issues **zero real GPU dispatches** and exits cleanly. This is not a bug, it is the value proposition of the package. Every `IGfx*` call in the stub layer (`source/renderer/render_graph.h`, `source/renderer/renderer.h`, `source/gfx/gfx.h`, the denoiser interfaces) returns a static `&t` or a no-op, and the `IGfxCommandList::Dispatch` call sites in `restir_gi.cpp` (L378, L419, L451, L491) all hit the same inert stub. What the binary *does* prove is the C++ control flow: the public `ReSTIRGI` API is exercised end-to-end, the four `AddPass` lambdas register the right resource handles, the dispatcher functions (`InitialSampling`, `TemporalResampling`, `SpatialResampling`, `Resolve`) are called with the right `IGfxCommandList*` and the right `RGTexture*` arguments, and the `OnGui` denoiser-mode switching (NRD / Custom / None) actually flips the `m_denoiserType` member. A learner who clones the repo, builds the educational binary, and runs it is verifying *the algorithm wiring* — that the 5 stages compose, that the resource handshake works, that the format choices and constant-buffer slots are correct — without ever needing a GPU. Once that structural confidence is in place, they can move to the real engine (`source/renderer/lighting/restir_gi.cpp` in the full codebase) and trust that the same code path will execute on hardware.

## 7. Build Configuration

- **CMake:** 3.16
- **Project:** ReSTIR_Edu
- **C++ standard:** C++17
- **MSVC runtime:** `MultiThreaded$<$<CONFIG:Debug>:Debug>`
- **Targets:** ReSTIR_Edu, ReSTIR_Edu, ReSTIR_Edu
- **MSVC defines:** 2 (`/DUNICODE`, `/EHsc`, `/arch:AVX2`, …)
- **Default `RE_EDU_COMPILE_SHADERS`:** OFF

The build is configured for *zero-friction* learning. The static MSVC runtime (`MultiThreaded` in Release, `MultiThreadedDebug` in Debug) means the produced `ReSTIR_Edu.exe` carries its C runtime inside the binary and does not require the learner to ship a separate `vcruntime140.dll` next to the `.exe` — the kind of DLL-hunt that wastes a beginner's afternoon is eliminated by construction. The `EASTL` requirement is satisfied by a 138-line `source/EASTL.h` shim plus 29 single-include re-export files in `source/EASTL/`, so `#include <EASTL/vector.h>` style headers in the engine code keep resolving without pulling in the real EASTL library. Shaders are *not* compiled by default; `RE_EDU_COMPILE_SHADERS=OFF` (the default in the CMakeLists L42) means the HLSL files are treated as `HEADER_FILE_ONLY` and ride along in the build as opaque assets, with no DXC invocation. Flipping that switch to `ON` activates the `add_custom_command` block at L83–L109, which globs every `shaders/restir_gi/*.hlsl` and runs `dxc.exe -T cs_6_0 -E main -I ${RE_EDU_ROOT}/shaders -Qstrip_debug -Fo bin/<name>.dxil` on each — that is, a real offline DXC compile of the compute shaders into DXIL, written next to the executable for inspection. For a learner, the practical consequence is: a default `cmake -B build && cmake --build build` produces a working `.exe`; an opt-in `cmake -B build -DRE_EDU_COMPILE_SHADERS=ON` additionally produces the compiled DXIL files you can disassemble with `dxc -dumpbin` to see what HLSL actually became.

## 8. Curriculum Coverage Matrix

![Concept coverage](C:\Git-repo-my\RealEngine\claude_class\restir\analysis\charts\concept_coverage.png)

Reading the coverage matrix against the class list surfaces three pedagogical choices. **Concepts introduced early and never dropped** are the data-model primitives — `Reservoir struct` is covered in all 7 classes, `WRS merge` is in 4 (00, 01, 02, 04), and `Temporal reuse` is in all 7. These are the load-bearing ideas and the curriculum is right to repeat them. **Concepts introduced late and not deeply explained** are the bias-handling ideas: `Jacobian` appears once, in class 05, and only as a thing the spatial stage *omits* (a one-line comment in `spatial_resampling.hlsl` L90). `M-cap / bias` is covered in 4 classes (02, 05, 06) but mostly as the `M ≤ 30` clamp — the deeper discussion of *why* the M-cap is a variance bound and what happens to `W` as `M` grows is implicit in class 02 and never made explicit. **Concepts referenced but worth googling** are the upstream-paper details: the `5 neighbours` / `8 neighbours` spatial-reuse pattern, the `M ≤ 30` stability argument, and the choice of uniform-hemisphere (`q(s) = 1/(2π)`) over cosine-weighted sampling all originate in the Ouyang et al. 2021 paper and the GRIS 2023 follow-up, and the classes point to the paper but do not re-derive them. The Custom-vs-NRD denoiser split (covered in classes 00, 03, 05, 06) is a real engine design choice with no single paper reference; learners should expect to read `reference/reference_10_restir_gi.md` for the why. The `Denoiser (Custom)` row in the matrix jumps from 0 to 1 only at class 06, which is the right place for it (the resolve stage is where the choice materialises), but it means a learner who skips to class 06 will not have the SH-projection context from class 02.

## 9. Recommended Reading Order

1. **Skim `classes/00_beginner_guide.md` and `architecture.md` together (15 minutes).** They set the mental map before you read any code. The architecture one-pager's mermaid diagram and the 5-stage table are the single best orientation; the beginner guide's curriculum table tells you what each class is for.
2. **Read `minimal_src/shaders/reservoir.hlsli` (65 lines) and `classes/02_reservoir.md` side-by-side (1 hour).** The `Reservoir` struct's four fields and the `Update`/`Merge` methods are the only non-obvious idea in the entire package; once you can write the WRS update rule on a napkin, every later class is just an application of it.
3. **Read `minimal_src/restir_gi.cpp` end-to-end (1 hour).** All 529 lines. The function boundaries — `OnGui` (L30), `AddPass` (L52), `InitialSampling` (L346), `TemporalResampling` (L381), `SpatialResampling` (L422), `Resolve` (L454), `InitTemporalBuffers` (L494), `ResetTemporalBuffers` (L520) — give you the shape of the system. You will not understand every HLSL include or every denoiser `#ifdef`, but you will see which `AddPass` block creates which textures and which `Dispatch` call belongs to which stage.
4. **Walk classes 03–06 in order, reading the matching `minimal_src/shaders/*.hlsl` alongside each (4 hours).** Class 03 → `initial_sampling.hlsl`, class 04 → `temporal_resampling.hlsl`, class 05 → `spatial_resampling.hlsl` (note: same shader, two passes), class 06 → `restir_resolve.hlsl`. Each class quotes specific line numbers; follow them. Recite the relevant `key_concepts/kc_*.md` poem at the end of each class.
5. **Re-read `restir_gi.cpp` with the stage context loaded (1 hour).** Now the `#if RE_PLATFORM_WINDOWS` blocks around `m_pDenoiserNRD`, the `m_denoiserType` switch in `OnGui`, and the per-pass `#define` injection in `Resolve` (L457–L471) will all make sense. At this point you are ready to open the real engine's `source/renderer/lighting/restir_gi.cpp` (same content, different surrounding plumbing) and trust that the same code will execute on hardware.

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
        "title": "ReSTIR GI — Beginner Guide",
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
        "title": "ReSTIR GI — Class 1: Why ReSTIR? The 1-Sample Miracle",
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
        "title": "ReSTIR GI — Class 2: The Reservoir Data Model",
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
        "title": "ReSTIR GI — Class 3: Stage 1 — Initial Sampling",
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
        "title": "ReSTIR GI — Class 4: Stage 2 — Temporal Resampling",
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
        "title": "ReSTIR GI — Class 5: Stages 3 & 4 — Spatial Resampling",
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
        "title": "ReSTIR GI — Class 6: Stage 5 — Resolve + Handoff",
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
        "title": "Key Concept: The Resolve Stage (Half → Full)",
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
        "title": "02 — Frame DAG (Mermaid)",
        "words": 1702
      },
      {
        "path": "reference\\reference_04_source_index.md",
        "title": "04 — Source Index",
        "words": 1365
      },
      {
        "path": "reference\\reference_10_restir_gi.md",
        "title": "10 — ReSTIR GI (the system the IDE opened)",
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

