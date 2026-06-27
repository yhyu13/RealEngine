# Educational Binary Analysis — Report Guideline

This guideline describes the shape and content of the markdown report produced by `analyze_edu.py` + an enriching agent. The report explains the ReSTIR GI educational binary at `claude_class/restir/bin/ReSTIR_Edu.exe`.

> **Strict rule: no hard-coded values.** Every number, every name, every path in the report is derived at runtime by `analyze_edu.py` from the source files, build configuration, and the binary's stdout. The script outputs a `report_skeleton.md` and a `data.json`. An enriching agent reads those and adds narrative prose. If a fact cannot be derived, do not invent it.

## 1. Document header

A short header block. Pulled at runtime:

- **Binary name + path + size** — from `bin/`
- **Build type + compiler + runtime** — from `CMakeLists.txt`
- **Report date** — at script start
- **Workflow** — "analyze_edu.py + enriching agent"

## 2. Curriculum map

What the package teaches, in the order of the `classes/` files. For each class file `NN_*.md`:
- The class number and title (parsed from the filename and first H1).
- The list of source files the class references (parsed from the `## Files to read` or similar section if present, else inferred from the file name + body links).
- Estimated word count (from the MD body).

Show a table with: `Class | Title | Source files | Word count`.

Below the table, a one-paragraph synthesis (agent-enriched): how the classes ladder up — what concept each one introduces and what it depends on.

## 3. Source code inventory

Pulled from the source tree (`minimal_src/`, `source/`, `shaders/`), excluding the `build/` and `bin/` artifacts and the EASTL stub headers.

Three slices of data:

- **File-by-file line count** (`.cpp`, `.h`, `.hlsli`, `.hlsl`), sorted descending.
- **Aggregate by category** — `Minimal sources (byte-for-byte from engine)`, `Stub layer (source/)`, `Educational shaders (shaders/restir_gi/, minimal_src/shaders/)`, `Helper shaders (shaders/*.hlsli)`, `EASTL facade (source/EASTL/)`.
- **Header vs implementation split** — for each `.h` find its matching `.cpp` (same stem) and report whether the `.cpp` is non-empty (real implementation) or has an empty body (stub).

A horizontal bar chart of the top 15 files by line count, color-coded by category.

Agent-enriched: which files are the *real* engine code vs. stubs, and what that means for a learner (read minimal_src first, then read source/renderer/lighting/restir_gi.cpp alongside it to see what's hidden behind the stubs).

## 4. The 5-stage ReSTIR pipeline

For each of the 5 stages (`initial_sampling`, `temporal_resampling`, `spatial_resampling`, `restir_resolve`):

- The HLSL file path and LOC.
- The C++ dispatcher function in `restir_gi.cpp` and its line range.
- The PSO name string (parsed from `pRenderer->GetPipelineState(..., "...")` in the .cpp).
- The set of texture formats the stage produces or consumes (parsed from `GfxFormat::XYZ` in the stage's `AddPass` body).
- The number of `Dispatch()` calls the stage issues (parsed from `pCommandList->Dispatch(`).
- The HLSL includes it pulls in.

A table with one row per stage. Below the table, a stacked bar chart of "GPU work by stage" computed as `number_of_Dispatch_calls_in_this_stage × HLSL_LOC × format_byte_cost` (or just `HLSL_LOC` as a cheap proxy if the formats are uniform — clearly label the metric).

Agent-enriched: explain the algorithmic role of each stage in 2-3 sentences, citing the WRS-merge property, the half-res decision, or the M-cap, and call out the deliberate shortcuts in the engine's implementation (the README's "5-second summary" should be the source of truth).

## 5. Resource & format ledger

For every `GfxFormat::XYZ` enum value used in the source, list:
- The format name.
- The byte size (from a static lookup in the script, but **the lookup table itself is part of the script, not the report** — the report just renders what the script returns).
- Every resource (name string) that uses this format (parsed from the same `AddPass` block that contains the format literal).
- Whether the resource is half-res or full-res (parsed from the `width`/`height` arithmetic in the same block — `(width+1)/2` ⇒ half).

A table sorted by total VRAM cost at 1920×1080, half-res when applicable, full-res otherwise. Sum at the bottom.

A bar chart of "VRAM by resource" for the top 10.

Agent-enriched: explain why the resolve output is full-res and the rest is half-res, why the ray direction is `R32UI` (encoding scheme), and what the depthNormal storage format means.

## 6. Debug markers (the GPU event tree)

Every literal string passed to `RENDER_GRAPH_EVENT` or to a `Pass` name argument. Each marker becomes a tree node:

```
ReSTIR GI
├── ReSTIR GI - initial sampling
│   └── (Dispatch × 1, full-res out)
├── ReSTIR GI - temporal resampling
│   └── (Dispatch × 1, half-res in/out)
├── ReSTIR GI - spatial resampling
│   └── (Dispatch × 2 passes, half-res)
└── ReSTIR GI - resolve
    └── (Dispatch × 1, full-res out)
```

The depth and dispatch count for each node come from the AST of the C++ `AddPass` block; the visual is a generated ASCII tree, not a hand-drawn one.

Agent-enriched: explain why the parent marker is named "ReSTIR GI" and not "ReSTIR GI - passes" (the render-graph convention is one outer marker per subsystem, nested child markers for each pass). Mention the trade-off: a parent marker that wraps everything lets the user toggle ReSTIR on/off in PIX/RenderDoc with one click, but also makes it harder to spot a single misbehaving pass.

## 7. Binary runtime output

Run the binary once with stdout captured. Verify the output contains the banner, the construction prints, the `AddPass` return value, the `GetOutputIrradianceSRV` print, the resolve report, and the `[done]` line. Tabulate presence/absence for each expected section (don't include the actual text in the report — just confirm it ran cleanly).

Agent-enriched: the educational point — what does it mean that the binary runs to completion with exit code 0 even though it issued **zero real GPU dispatches**? Tie back to the stub layer: every `IGfx*` call returns a static `&t` or a no-op, so the algorithm wiring is proven correct without any hardware. This is the value proposition of the educational package — verify the code structure, then go run the real engine.

## 8. Build configuration

Pulled from `CMakeLists.txt`:
- Project name, C++ standard, MSVC runtime library, build types.
- Source file glob, shader file glob, how the HLSL files are flagged `HEADER_FILE_ONLY` by default.
- Whether the optional `RE_EDU_COMPILE_SHADERS` flag is on (default off).
- The list of compile definitions.

A short table, plus one paragraph of agent-enriched commentary on why the static runtime was chosen (educational: no DLL hunting on a learner machine) and what `RE_EDU_COMPILE_SHADERS=ON` actually invokes.

## 9. Curriculum coverage matrix

A matrix where rows are class files and columns are concepts. Each cell is ✓ (covered) / – (not covered), derived from the class MD's body. Concepts to check (parsed from the class text, not hand-listed):

- "Reservoir" / "Update" / "Merge" / "WRS"
- "1 ray" / "1 spp" / "hemisphere"
- "temporal" / "M-cap" / "M ≤ 30"
- "spatial" / "8 neighbours" / "5 neighbours"
- "half-res" / "bilinear" / "2×2"
- "denoiser" / "NRD" / "Custom" / "SH"
- "jacobian" / "visibility" / "shadow"

Agent-enriched: which concepts are introduced late, which are referenced but not deeply explained, and which ones a learner should google.

## 10. Reading-order recommendation

A short numbered list generated by the agent, not the script. Inputs available to the agent: the curriculum map, the file line counts, the concept coverage matrix. Output: a 5-step reading order for a beginner that doesn't waste time.

## 11. Appendix — raw data

A collapsible `<details>` block (or just a fenced code block if rendering is plain) with the full `data.json` payload that the script emitted. Anyone who wants to re-derive the report can run the script and compare.

---

## What the script emits (no prose)

```text
claude_class/restir/analysis/
├── guideline.md            # this file
├── analyze_edu.py          # the data-driven script
├── data.json               # every fact the report needs, machine-readable
├── report_skeleton.md      # the report with placeholders for the agent's prose
├── charts/                 # matplotlib PNGs
│   ├── file_line_counts.png
│   ├── source_categories.png
│   ├── pipeline_stages.png
│   ├── vram_by_resource.png
│   └── concept_coverage.png
├── binary_stdout.txt       # captured output of the .exe
└── report.md               # FINAL: skeleton + agent's prose, written by the agent
```
