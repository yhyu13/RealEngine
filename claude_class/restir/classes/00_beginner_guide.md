# ReSTIR GI — Beginner Guide

> A 6-class curriculum for understanding the ReSTIR GI implementation in RealEngine.
> Goal: rebuild a working mental model of **Reservoir-based Spatio-Temporal Importance Resampling for Global Illumination** so you can read the source with confidence.

## What you will be able to do after this course

After ~6 hours of study you will be able to:

1. **Explain** what a "reservoir" is and why one is enough per pixel.
2. **Trace** a single ReSTIR GI frame from `initial sampling → temporal → spatial → resolve`.
3. **Read** `restir_gi.cpp` and identify each stage by line range.
4. **Predict** why the implementation runs at half-resolution and what each format choice saves.
5. **Reconstruct** the data model from `reservoir.hlsli`.

## Prerequisites

You should already know:

- Basic HLSL / compute shaders (`[numthreads]`, UAV, SRV)
- Render graph concepts (read/write, imports, async compute)
- Half-resolution G-buffer (RG32UI half depth/normal)
- The idea of Monte-Carlo integration and importance sampling

If any of those are shaky, skim the engine `CLAUDE.md` and `RenderDoc/1_rdc/00_index.md` first.

## Curriculum (6 classes, ~1 hour each)

| # | Title | File | Key Idea |
|---|-------|------|----------|
| 1 | Why ReSTIR? The 1-sample miracle | `01_overview.md` | One ray per pixel can look like thousands with reservoirs. |
| 2 | The Reservoir data model | `02_reservoir.md` | `Sample + sumWeight + M + W` = a streaming estimator. |
| 3 | Stage 1 — Initial sampling | `03_initial_sampling.md` | Shoot 1 hemisphere ray, evaluate direct + 2nd-bounce. |
| 4 | Stage 2 — Temporal resampling | `04_temporal_resampling.md` | WRS-merge with last frame's reprojected reservoir. |
| 5 | Stages 3 & 4 — Spatial resampling | `05_spatial_resampling.md` | WRS-merge with random neighbours (×2 passes). |
| 6 | Stage 5 — Resolve + handoff | `06_resolve.md` | Bilinear upsample half→full, project to SH, hand to NRD ReBLUR. |

## Supporting material

- `key_concepts/kc_01_reservoir.md` — Poem + 中文口诀 to memorize the WRS update.
- `key_concepts/kc_02_pipeline.md` — Poem + 中文口诀 to memorize the 5-stage pipeline.
- `key_concepts/kc_03_resolve.md` — Poem + 中文口诀 to memorize the resolve stage.
- `architecture.md` — One-screen mental map of the data flow + textures.
- `minimal_src/` — Minimal C++ + HLSL source files needed to study (no engine dependencies).
- `reference_*.md` — Dumps of the existing engine documentation for cross-reference.

## How to study this course

1. **Read `classes/01_overview.md`** first — it sets the mental context.
2. **For each class**: read the linked source lines *while* you read the class file. The class file will quote the relevant code with line numbers.
3. **Recite the key concept poem** at the end of each class — it is designed to be memorized.
4. **Do the 15-minute exercise** before moving to the next class.
5. **Check your mental model** with the quiz at the end of each class.

## Bilingual note

Throughout this course, key concepts appear in **English + 中文** for dual-language recall. The 中文口诀 (mnemonic verses) are intentionally short and rhythmic — recite them aloud.

## Rebuild it yourself

This directory is a self-contained "minimal" version of the ReSTIR GI code. The files in `minimal_src/` are the only ones you need to read to understand the algorithm. They are **deliberately stripped of engine plumbing** (no `Renderer`, no `RenderGraph`, no platform-specific types) so you can re-implement each stage on your own.

Suggested rebuild order (one weekend):
1. Start with `minimal_src/shaders/reservoir.h` — implement the WRS `Update` / `Merge`.
2. Implement `initial_sampling` with a hard-coded light, no velocity.
3. Add `temporal_resampling` with a single ray, no spatial.
4. Add `spatial_resampling` with radius 4 and 2 iterations.
5. Add `resolve` and a naive full-res display.

Then compare with `minimal_src/restir_gi.h` / `.cpp` to see the engine wiring.
