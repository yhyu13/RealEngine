#!/usr/bin/env python3
"""
Generate an initial report for the ReSTIR_Kimi educational binary.

The script:
  1. Locates and runs ReSTIR_Kimi_Standalone.exe
  2. Captures console output
  3. Extracts key source-code facts from standalone/source/main.cpp
  4. Writes a draft markdown report following report_guideline.md

After this script runs, a reviewer/agent should read the draft and add
narrative flavor, analogies, and learning-focused explanations.
"""

import json
import os
import re
import subprocess
import sys
from collections import defaultdict
from datetime import datetime
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
ROOT = SCRIPT_DIR.parent  # kimi_class root
SOURCE_FILE = ROOT / "standalone" / "source" / "main.cpp"
EXECUTABLE_CANDIDATES = [
    ROOT / "build" / "Release" / "ReSTIR_Kimi_Standalone.exe",
    ROOT / "build" / "Debug" / "ReSTIR_Kimi_Standalone.exe",
]
GUIDELINE_FILE = SCRIPT_DIR / "report_guideline.md"
OUTPUT_FILE = SCRIPT_DIR / "standalone_report.md"


def find_executable():
    for cand in EXECUTABLE_CANDIDATES:
        if cand.exists():
            return cand
    return None


def run_binary(exe_path):
    try:
        result = subprocess.run(
            [str(exe_path)],
            capture_output=True,
            text=True,
            timeout=30,
            encoding="utf-8",
            errors="replace",
        )
        return result.stdout + result.stderr, result.returncode
    except Exception as e:
        return f"Failed to run executable: {e}", -1


def extract_source_facts():
    facts = {
        "demo_count": 0,
        "structs": [],
        "functions": [],
        "keywords": defaultdict(int),
    }
    if not SOURCE_FILE.exists():
        return facts

    text = SOURCE_FILE.read_text(encoding="utf-8")

    # Count demo_* functions
    facts["demo_count"] = len(re.findall(r"^void demo_\w+\(", text, re.MULTILINE))

    # Structs
    facts["structs"] = re.findall(r"^struct (\w+)", text, re.MULTILINE)

    # Function names (simple heuristic)
    facts["functions"] = re.findall(r"^(?:inline )?\w+\s+(\w+)\(", text, re.MULTILINE)

    # Keyword frequencies
    for kw in ["Reservoir", "reservoir", "update", "combine", "finalize", "target"]:
        facts["keywords"][kw] = text.lower().count(kw.lower())

    return facts


def parse_demo_output(output):
    """Pull numeric results out of the console output."""
    results = {}
    current_demo = None

    for line in output.splitlines():
        demo_match = re.search(r"=== Demo (\d+): (.+?) ===", line)
        if demo_match:
            current_demo = f"demo_{demo_match.group(1)}_{demo_match.group(2).lower().replace(' ', '_')}"
            results[current_demo] = {}
            continue

        kv = re.match(r"^(\w[\w\s()/]+?)\s*:\s*([\d.eE+-]+|\w+)\s*$", line)
        if kv and current_demo:
            key = kv.group(1).strip().replace(" ", "_").replace("/", "_").lower()
            val = kv.group(2).strip()
            try:
                val = float(val) if "." in val or "e" in val.lower() else int(val)
            except ValueError:
                pass
            results[current_demo][key] = val

    return results


def build_report(output, returncode, facts, demo_results):
    exe = find_executable()
    exe_str = str(exe) if exe else "(not found)"

    lines = []
    lines.append("# ReSTIR_Kimi Educational Binary Report")
    lines.append("")
    lines.append(f"> **Generated:** {datetime.now().isoformat()}")
    lines.append(f"> **Executable:** `{exe_str}`")
    lines.append(f"> **Exit code:** {returncode}")
    lines.append("")

    lines.append("## Overview")
    lines.append("")
    lines.append(
        "`ReSTIR_Kimi_Standalone.exe` is an engine-free CPU demonstration of the "
        "core ReSTIR GI sampling algorithm. It lives in `kimi_class/standalone/source/main.cpp` "
        "and is meant to be read alongside the HLSL shaders in `kimi_class/shaders/restir_gi/`."
    )
    lines.append("")
    lines.append(
        "The binary runs three mini-demos: Weighted Reservoir Sampling, temporal reuse, and "
        "spatial reuse. All numbers come from a synthetic hemisphere of emissive triangles "
        "viewed from the origin."
    )
    lines.append("")

    lines.append("## Build & Run")
    lines.append("")
    lines.append("```bash")
    lines.append("cd C:\\Git-repo-my\\RealEngine\\kimi_class")
    lines.append("cmake --build build --config Release --target ReSTIR_Kimi_Standalone")
    lines.append(".\\build\\Release\\ReSTIR_Kimi_Standalone.exe")
    lines.append("```")
    lines.append("")

    lines.append("## Runtime Output")
    lines.append("")
    lines.append("```text")
    lines.append(output.rstrip())
    lines.append("```")
    lines.append("")

    lines.append("## Code Snapshot")
    lines.append("")
    lines.append(f"- **Structs defined:** {', '.join(f'`{s}`' for s in facts['structs'])}")
    lines.append(f"- **Demo functions:** {facts['demo_count']}")
    lines.append(f"- **Source keywords:** {dict(facts['keywords'])}")
    lines.append("")

    lines.append("## Demo Results")
    lines.append("")
    for demo_name, values in demo_results.items():
        pretty = demo_name.replace("demo_", "").replace("_", " ").title()
        lines.append(f"### {pretty}")
        lines.append("")
        lines.append("| Metric | Value |")
        lines.append("|--------|-------|")
        for k, v in values.items():
            lines.append(f"| `{k}` | {v} |")
        lines.append("")

    lines.append("## Educational Takeaways")
    lines.append("")
    lines.append("1. `Reservoir::update` implements streaming Weighted Reservoir Sampling — one pass over candidate samples.")
    lines.append("2. `Reservoir::combine` is the same operation used for temporal and spatial reuse in the real ReSTIR GI shaders.")
    lines.append("3. `W` (unbiased contribution weight) lets a single selected sample represent many candidates.")
    lines.append("4. Spatial reuse raises the effective sample count `M` by merging neighbor reservoirs.")
    lines.append("5. The CPU math mirrors `shaders/restir_gi/reservoir.hlsli`; compare the two to bridge C++ and HLSL thinking.")
    lines.append("")

    lines.append("## Appendix: File Manifest")
    lines.append("")
    lines.append("```text")
    lines.append("kimi_class/")
    lines.append("├── standalone/source/main.cpp")
    lines.append("├── shaders/restir_gi/reservoir.hlsli")
    lines.append("├── shaders/restir_gi/initial_sampling.hlsl")
    lines.append("├── shaders/restir_gi/temporal_resampling.hlsl")
    lines.append("├── shaders/restir_gi/spatial_resampling.hlsl")
    lines.append("├── shaders/restir_gi/restir_resolve.hlsl")
    lines.append("└── build/*/ReSTIR_Kimi_Standalone.exe")
    lines.append("```")
    lines.append("")

    return "\n".join(lines)


def main():
    print("[1/4] Finding executable...")
    exe = find_executable()
    if not exe:
        print("ERROR: ReSTIR_Kimi_Standalone.exe not found. Build it first.")
        sys.exit(1)
    print(f"      {exe}")

    print("[2/4] Running binary...")
    output, rc = run_binary(exe)
    print(f"      exit code {rc}")

    print("[3/4] Extracting source facts...")
    facts = extract_source_facts()
    demo_results = parse_demo_output(output)
    print(f"      demos={facts['demo_count']} structs={facts['structs']}")

    print("[4/4] Writing draft report...")
    report = build_report(output, rc, facts, demo_results)
    OUTPUT_FILE.write_text(report, encoding="utf-8")
    print(f"      {OUTPUT_FILE}")
    print("\nDone. A reviewer/agent should now read the draft and add narrative flavor.")


if __name__ == "__main__":
    main()
