# ReSTIR_Kimi Educational Binary — Report Guideline

## Purpose

Produce a readable, technical-yet-approachable report about the standalone educational ReSTIR binary (`ReSTIR_Kimi_Standalone.exe`). The report should explain what the binary demonstrates, how it behaves at runtime, and what a reader can learn from it.

## Target audience

A graphics programmer who has heard of ReSTIR GI but wants a gentle, code-level introduction without booting the full RealEngine runtime.

## Required sections

1. **Overview**
   - What the binary is (engine-free CPU demo of reservoir sampling / ReSTIR GI concepts).
   - Where the source lives (`standalone/source/main.cpp`).
   - How to build and run it.

2. **Runtime behavior**
   - Show the actual console output of the executable.
   - Explain each demo section in plain language:
     - Weighted Reservoir Sampling (WRS)
     - Temporal reuse
     - Spatial reuse

3. **Code walk-through**
   - High-level file structure.
   - Key data structures (`Reservoir`, `EmissiveTriangle`, `float3`).
   - Algorithms implemented:
     - `Reservoir::update`
     - `Reservoir::combine`
     - `Reservoir::finalize`
     - target function `evaluate_target`

4. **Results & interpretation**
   - What the numbers mean (M, W, w_sum, p_hat(y), estimated contribution).
   - How temporal/spatial reuse increases effective sample count (M).
   - Any sanity checks or caveats (synthetic scene, CPU-only, no GPU counters).

5. **Educational takeaways**
   - 3–5 bullet points connecting the demo to the real ReSTIR GI shader passes in `shaders/restir_gi/`.

6. **Appendix**
   - Build command.
   - File manifest.
   - Raw console output.

## Tone

- Clear, concise, slightly conversational.
- Avoid hard-selling; focus on learning.
- Use inline code formatting for filenames, functions, and numeric identifiers.

## Images / charts

- Optional but encouraged if useful.
- A simple ASCII or matplotlib chart of the demo stages is fine.
- No need for GPU frame captures.

## Output

Write the final report to:

```
kimi_class/standalone_report.md
```

Do not hard-code future-looking claims (e.g., "we will add X"). Stick to what the binary and source currently do.
