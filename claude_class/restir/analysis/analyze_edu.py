#!/usr/bin/env python3
"""
analyze_edu.py — data-driven analysis of the ReSTIR GI educational binary.

Pulls every fact from the source tree, the build config, and the binary's
runtime stdout. No hard-coded values for things derivable from source.

Outputs (all in the same directory as this script):
  data.json            — every derived fact, machine-readable
  report_skeleton.md   — the report with placeholders for narrative prose
  binary_stdout.txt    — captured output of the .exe
  charts/*.png         — matplotlib visualizations
"""

import json
import os
import platform
import re
import subprocess
import sys
from collections import Counter, defaultdict
from datetime import datetime
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

# ---------------------------------------------------------------------------
# Paths
# ---------------------------------------------------------------------------
SCRIPT_DIR  = Path(__file__).resolve().parent
PACKAGE_DIR = SCRIPT_DIR.parent
MINIMAL_DIR = PACKAGE_DIR / "minimal_src"
SHADERS_DIR = PACKAGE_DIR / "shaders"
SOURCE_DIR  = PACKAGE_DIR / "source"
CLASSES_DIR = PACKAGE_DIR / "classes"
KEY_DIR     = PACKAGE_DIR / "key_concepts"
REF_DIR     = PACKAGE_DIR / "reference"
BIN_DIR     = PACKAGE_DIR / "bin"
BIN_PATH    = BIN_DIR / "ReSTIR_Edu.exe"
CMAKE_PATH  = PACKAGE_DIR / "CMakeLists.txt"
README_PATH = PACKAGE_DIR / "README.md"

CHARTS_DIR  = SCRIPT_DIR / "charts"
CHARTS_DIR.mkdir(parents=True, exist_ok=True)

# ---------------------------------------------------------------------------
# Static lookup tables
# These are *part of the script* — they encode knowledge about the world
# (GfxFormat byte sizes) rather than the report. The report never hard-codes
# these either; it always displays what the script returns.
# ---------------------------------------------------------------------------
GFX_FORMAT_BYTES = {
    "Unknown":   0,
    "R8UNORM":   1,
    "R16F":      2,
    "R16UI":     2,
    "R32F":      4,
    "R32UI":     4,
    "RG16F":     4,
    "RG32UI":    8,
    "RGBA8":     4,
    "BGRA8":     4,
    "RGBA16F":   8,
    "RGBA32F":  16,
    "RGBA32UI": 16,
}

# ---------------------------------------------------------------------------
# File discovery
# ---------------------------------------------------------------------------
SOURCE_EXTS  = {".cpp", ".h", ".hlsli", ".hlsl"}
EXCLUDE_DIRS = {"build", "bin", ".git", "__pycache__"}


def list_source_files():
    """Enumerate every source file under PACKAGE_DIR, excluding build/bin."""
    out = []
    for root, dirs, files in os.walk(PACKAGE_DIR):
        dirs[:] = [d for d in dirs if d not in EXCLUDE_DIRS]
        for fn in files:
            p = Path(root) / fn
            if p.suffix in SOURCE_EXTS:
                out.append(p)
    return out


def categorize(path: Path) -> str:
    """Bucket a source file into a learning-tier category."""
    rel = path.relative_to(PACKAGE_DIR).as_posix()
    if rel.startswith("minimal_src/"):
        return "Minimal sources (engine code)"
    if rel.startswith("source/EASTL/"):
        return "EASTL facade"
    if rel.startswith("source/"):
        return "Stub layer"
    if rel.startswith("shaders/restir_gi/"):
        return "ReSTIR GI shaders"
    if rel.startswith("shaders/"):
        return "Helper shaders"
    return "Other"


# ---------------------------------------------------------------------------
# Source analysis
# ---------------------------------------------------------------------------
def count_lines(path: Path) -> int:
    try:
        return sum(1 for _ in path.open("r", encoding="utf-8", errors="replace"))
    except Exception:
        return 0


def extract_includes(path: Path) -> list[str]:
    """Pull #include directives from a source file."""
    if path.suffix not in (".cpp", ".h", ".hlsli", ".hlsl"):
        return []
    pat = re.compile(r'^\s*#\s*include\s+["<]([^">]+)[">]', re.M)
    return pat.findall(path.read_text(encoding="utf-8", errors="replace"))


def find_gfx_formats(path: Path) -> Counter:
    """Count occurrences of GfxFormat::XYZ in the file."""
    if path.suffix not in (".cpp", ".h"):
        return Counter()
    text = path.read_text(encoding="utf-8", errors="replace")
    return Counter(re.findall(r'GfxFormat::(\w+)', text))


def find_pso_names(path: Path) -> list[str]:
    """Pull the 2nd arg of GetPipelineState(...) — the human-readable PSO label."""
    if path.suffix != ".cpp":
        return []
    text = path.read_text(encoding="utf-8", errors="replace")
    return re.findall(r'GetPipelineState\s*\([^,]+,\s*"([^"]+)"', text)


def find_pass_names(path: Path) -> list[str]:
    """Pull the 1st arg of AddPass<Template>(...) — the pass name."""
    if path.suffix != ".cpp":
        return []
    text = path.read_text(encoding="utf-8", errors="replace")
    return re.findall(r'AddPass<[^>]+>\s*\(\s*"([^"]+)"', text)


def find_render_graph_events(path: Path) -> list[str]:
    """Pull RENDER_GRAPH_EVENT(graph, "name") labels."""
    if path.suffix != ".cpp":
        return []
    text = path.read_text(encoding="utf-8", errors="replace")
    return re.findall(r'RENDER_GRAPH_EVENT\s*\(\s*\w+\s*,\s*"([^"]+)"\s*\)', text)


def find_dispatch_calls(path: Path) -> int:
    """Count pCommandList->Dispatch(...) sites."""
    if path.suffix != ".cpp":
        return 0
    text = path.read_text(encoding="utf-8", errors="replace")
    return len(re.findall(r'pCommandList->Dispatch\s*\(', text))


def find_function_names(path: Path) -> list[str]:
    """Best-effort: collect ClassName::Function and free functions."""
    if path.suffix not in (".cpp", ".h"):
        return []
    text = path.read_text(encoding="utf-8", errors="replace")
    out = []
    # Class::Method definitions
    for m in re.finditer(r'^\s*(?:void|bool|int|uint32_t|uint|float|IGfx\w+\*|RGHandle|RGHandle\s+\w+|ReSTIR\w+)\s+(\w+::\w+)\s*\(', text, re.M):
        out.append(m.group(1))
    return out


def is_empty_body_cpp(cpp_path: Path) -> bool:
    """A .cpp whose body is essentially empty (e.g., a stub)."""
    if not cpp_path.exists() or cpp_path.suffix != ".cpp":
        return False
    text = cpp_path.read_text(encoding="utf-8", errors="replace")
    # Strip comments + blank lines, then count non-trivial code
    body = re.sub(r'//.*', '', text)
    body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
    body = re.sub(r'\s+', ' ', body).strip()
    # If < 80 non-blank chars, treat as empty/stub
    return len(body) < 80


# ---------------------------------------------------------------------------
# HLSL stage discovery (ReSTIR GI = 4 stages + 1 shared header)
# ---------------------------------------------------------------------------
def discover_restir_stages():
    """For each of the 5 ReSTIR GI shaders, pull:
      - path, LOC
      - includes
      - public functions (free-function definitions)
    """
    stages = []
    # The 4 compute stages + 1 resolve
    stage_files = [
        ("initial_sampling",    "Initial Sampling"),
        ("temporal_resampling", "Temporal Resampling"),
        ("spatial_resampling",  "Spatial Resampling"),
        ("restir_resolve",      "Resolve"),
    ]
    for stem, label in stage_files:
        # Both minimal_src/shaders/ and shaders/restir_gi/ contain a copy
        for base in (MINIMAL_DIR / "shaders", SHADERS_DIR / "restir_gi"):
            p = base / f"{stem}.hlsl"
            if p.exists():
                stages.append({
                    "stem": stem,
                    "label": label,
                    "path": str(p.relative_to(PACKAGE_DIR)),
                    "loc": count_lines(p),
                    "includes": extract_includes(p),
                })
                break
    # The shared reservoir.hlsli
    for base in (MINIMAL_DIR / "shaders", SHADERS_DIR / "restir_gi"):
        p = base / "reservoir.hlsli"
        if p.exists():
            stages.append({
                "stem": "reservoir",
                "label": "Reservoir helper",
                "path": str(p.relative_to(PACKAGE_DIR)),
                "loc": count_lines(p),
                "includes": extract_includes(p),
            })
            break
    return stages


def discover_cpp_dispatchers():
    """Map each .hlsl stage to the C++ dispatcher block in restir_gi.cpp."""
    cpp = SOURCE_DIR / "renderer" / "lighting" / "restir_gi.cpp"
    if not cpp.exists():
        return {}
    text = cpp.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines()
    # Find method definitions
    method_pat = re.compile(r'^\s*(?:void|bool|int|uint32_t|RGHandle)\s+ReSTIRGI::(\w+)\s*\(')
    methods = []
    for i, line in enumerate(lines):
        m = method_pat.match(line)
        if m:
            methods.append((i, m.group(1)))
    # Pair them up by line ranges
    result = {}
    for idx, (lineno, name) in enumerate(methods):
        next_lineno = methods[idx + 1][0] if idx + 1 < len(methods) else len(lines)
        body = "\n".join(lines[lineno:next_lineno])
        result[name] = {
            "start_line": lineno + 1,
            "end_line":   next_lineno,
            "loc":        next_lineno - lineno,
            "dispatch_calls": len(re.findall(r'pCommandList->Dispatch\s*\(', body)),
            "pso_names":      re.findall(r'GetPipelineState\s*\([^,]+,\s*"([^"]+)"', body),
            "pass_names":     re.findall(r'AddPass<[^>]+>\s*\(\s*"([^"]+)"', body),
            "rg_events":      re.findall(r'RENDER_GRAPH_EVENT\s*\(\s*\w+\s*,\s*"([^"]+)"\s*\)', body),
            "gfx_formats":    list(Counter(re.findall(r'GfxFormat::(\w+)', body)).items()),
        }
    return result


# ---------------------------------------------------------------------------
# Resource extraction
# ---------------------------------------------------------------------------
# Match a "ReSTIR GI/..." string in source. Returns list of (name, format, half/full).
RESOURCE_NAME_RE = re.compile(r'"((?:ReSTIR GI|RGTexture ReSTIR GI)[^"]+)"')
FORMAT_RE        = re.compile(r'GfxFormat::(\w+)')


def discover_resources(cpp_path: Path):
    """Walk restir_gi.cpp::AddPass and collect every resource the framework
    creates or imports. The format is read from the nearest preceding
    `desc.format = GfxFormat::X;` in the same lexical block; the size
    (half/full) from the desc.width/height arithmetic."""
    text = cpp_path.read_text(encoding="utf-8", errors="replace")

    # Find every RGTexture::Desc initialization in AddPass
    resources = []
    # Split on resource name strings
    name_iter = list(RESOURCE_NAME_RE.finditer(text))
    fmt_iter  = list(FORMAT_RE.finditer(text))

    for n in name_iter:
        name = n.group(1)
        # Search backwards in fmt_iter for the closest format whose pos
        # is before the name and within ~500 chars
        before = [f for f in fmt_iter if f.start() < n.start() and n.start() - f.start() < 1500]
        fmt = before[-1].group(1) if before else "?"

        # Look for the desc.width/height assignment in the surrounding 500 chars
        ctx = text[max(0, n.start() - 500): n.start()]
        size = "unknown"
        if re.search(r'desc\.width\s*=\s*half_width', ctx) or re.search(r'desc\.width\s*=\s*\(\s*width\s*\+\s*1\s*\)\s*/\s*2', ctx):
            size = "half"
        elif re.search(r'desc\.width\s*=\s*width', ctx):
            size = "full"
        # For imported (historical) textures used by temporal resampling,
        # they are also half-res
        if "temporal reservoir" in name and size == "unknown":
            size = "half"

        resources.append({
            "name":   name.replace("RGTexture ", ""),
            "format": fmt,
            "size":   size,
            "bpp":    GFX_FORMAT_BYTES.get(fmt, 0),
        })
    return resources


# ---------------------------------------------------------------------------
# Binary runtime
# ---------------------------------------------------------------------------
def run_binary():
    """Run the educational binary, capture stdout. Returns (returncode, text)."""
    if not BIN_PATH.exists():
        return -1, f"binary not found: {BIN_PATH}\n"
    try:
        proc = subprocess.run(
            [str(BIN_PATH)],
            capture_output=True, text=True, timeout=15,
            encoding="utf-8", errors="replace",
            cwd=str(BIN_PATH.parent),
        )
        return proc.returncode, proc.stdout
    except Exception as e:
        return -1, f"failed to run binary: {e}\n"


# ---------------------------------------------------------------------------
# Curriculum (the 7 classes + 4 key concepts + 3 references)
# ---------------------------------------------------------------------------
def parse_curriculum():
    classes = []
    for p in sorted(CLASSES_DIR.glob("*.md")):
        text = p.read_text(encoding="utf-8", errors="replace")
        m = re.match(r'(\d{2})_(.+)\.md', p.name)
        if m:
            num, title_slug = m.group(1), m.group(2)
            title = title_slug.replace('_', ' ').title()
        else:
            num, title = "??", p.stem
        # First H1 if present
        h1 = re.search(r'^#\s+(.+)', text, re.M)
        if h1:
            title = h1.group(1).strip()
        words = len(re.findall(r'\b\w+\b', text))
        # Look for code-fence contents naming source files
        refs = re.findall(r'`((?:source|shaders|minimal_src|classes|key_concepts|reference)/[^`]+)`', text)
        classes.append({
            "num": num,
            "title": title,
            "path": str(p.relative_to(PACKAGE_DIR)),
            "words": words,
            "ref_count": len(refs),
            "refs": sorted(set(refs)),
        })
    key_concepts = []
    for p in sorted(KEY_DIR.glob("*.md")):
        text = p.read_text(encoding="utf-8", errors="replace")
        h1 = re.search(r'^#\s+(.+)', text, re.M)
        title = h1.group(1).strip() if h1 else p.stem
        words = len(re.findall(r'\b\w+\b', text))
        key_concepts.append({"path": str(p.relative_to(PACKAGE_DIR)), "title": title, "words": words})
    references = []
    for p in sorted(REF_DIR.glob("*.md")):
        text = p.read_text(encoding="utf-8", errors="replace")
        h1 = re.search(r'^#\s+(.+)', text, re.M)
        title = h1.group(1).strip() if h1 else p.stem
        words = len(re.findall(r'\b\w+\b', text))
        references.append({"path": str(p.relative_to(PACKAGE_DIR)), "title": title, "words": words})
    return classes, key_concepts, references


# ---------------------------------------------------------------------------
# Concept coverage matrix
# ---------------------------------------------------------------------------
CONCEPT_KEYWORDS = {
    "Reservoir struct":  ["reservoir", "reservoir.update", "reservoir.merge"],
    "WRS merge":         ["wrs", "weighted reservoir", "weighted-reservoir"],
    "1 ray / 1 spp":     ["1 ray", "1 hemisphere", "1 sample", "1 spp", "one ray", "one sample per pixel"],
    "Temporal reuse":    ["temporal", "m-cap", "m ≤ 30", "m<=30", "history"],
    "Spatial reuse":     ["spatial", "8 neighbour", "5 neighbour", "neighbors", "neighbours"],
    "Half-resolution":   ["half-res", "half resolution", "half_resolution", "half-width", "half-height", "/ 2"],
    "Bilinear resolve":  ["bilinear", "2x2", "2×2", "four-tap", "4-tap"],
    "Denoiser (NRD)":    ["nrd", "reblur"],
    "Denoiser (Custom)": ["custom denoiser", "spherical harmonic", "sh coefficients"],
    "Shadow / visibility": ["shadow", "visibility"],
    "Jacobian":          ["jacobian"],
    "M-cap / bias":      ["m-cap", "bias", "weighted samples"],
}


def concept_coverage(classes):
    """For each class, check which concepts are mentioned (case-insensitive)."""
    matrix = {}
    for cls in classes:
        text = (CLASSES_DIR / Path(cls["path"]).name).read_text(
            encoding="utf-8", errors="replace").lower()
        matrix[cls["num"]] = {
            concept: int(any(kw.lower() in text for kw in kws))
            for concept, kws in CONCEPT_KEYWORDS.items()
        }
    return matrix


# ---------------------------------------------------------------------------
# Build configuration
# ---------------------------------------------------------------------------
def parse_cmake():
    if not CMAKE_PATH.exists():
        return {}
    text = CMAKE_PATH.read_text(encoding="utf-8", errors="replace")
    out = {
        "cmake_minimum": (re.search(r'cmake_minimum_required\(VERSION\s*([\d.]+)\)', text) or [None, "?"])[1],
        "project":       (re.search(r'project\((\w+)', text) or [None, "?"])[1],
        "cxx_standard":  (re.search(r'set\(CMAKE_CXX_STANDARD\s+(\d+)\)', text) or [None, "?"])[1],
        "msvc_runtime":  None,
        "defines":       re.findall(r'add_definitions\((/D\w+)\)', text),
        "compile_defs":  re.findall(r'target_compile_definitions\([^)]*PUBLIC\s+([^)]+)\)', text, re.S),
        "edc_compile_shaders_default": None,
        "binary_outputs":  re.findall(r'CMAKE_RUNTIME_OUTPUT_DIRECTORY_\w+\s+([^\s]+)', text),
    }
    rt = re.search(r'set\(CMAKE_MSVC_RUNTIME_LIBRARY\s+"([^"]+)"\)', text)
    if rt:
        out["msvc_runtime"] = rt.group(1)
    # Targets
    out["targets"] = re.findall(r'add_executable\(\s*(\w+)', text)
    # option(...) — find RE_EDU_COMPILE_SHADERS and read its default
    opt = re.search(r'option\(\s*RE_EDU_COMPILE_SHADERS\s+"[^"]+"\s+(ON|OFF)\s*\)', text)
    if opt:
        out["edc_compile_shaders_default"] = opt.group(1)
    return out


# ---------------------------------------------------------------------------
# Charts
# ---------------------------------------------------------------------------
def save_fig(name):
    path = CHARTS_DIR / name
    plt.tight_layout()
    plt.savefig(path, dpi=140)
    plt.close()
    return str(path)


def chart_file_line_counts(files):
    top = sorted(files, key=lambda f: -f["loc"])[:15]
    labels = [Path(f["path"]).name for f in top]
    values = [f["loc"] for f in top]
    colors_map = {
        "Minimal sources (engine code)": "#e67e22",
        "Stub layer":                    "#95a5a6",
        "ReSTIR GI shaders":             "#e74c3c",
        "Helper shaders":                "#3498db",
        "EASTL facade":                  "#bdc3c7",
    }
    colors = [colors_map.get(f["category"], "#7f8c8d") for f in top]
    plt.figure(figsize=(9, 6))
    bars = plt.barh(labels[::-1], values[::-1], color=colors[::-1])
    plt.xlabel("Lines of code")
    plt.title("Top 15 Source Files by Line Count")
    for bar, v in zip(bars, values):
        plt.text(bar.get_width() + 5, bar.get_y() + bar.get_height() / 2,
                 str(v), va="center", fontsize=8)
    return save_fig("file_line_counts.png")


def chart_source_categories(files):
    by_cat = Counter(f["category"] for f in files)
    labels = list(by_cat.keys())
    values = [by_cat[k] for k in labels]
    plt.figure(figsize=(8, 5))
    plt.pie(values, labels=labels, autopct="%1.0f%%", startangle=90)
    plt.title("Files by Source Category")
    return save_fig("source_categories.png")


def chart_pipeline_stages(stages, dispatchers):
    """Bar chart: HLSL LOC per stage + Dispatch count per C++ dispatcher."""
    compute_stages = [s for s in stages if s["stem"] != "reservoir"]
    labels = [s["label"] for s in compute_stages]
    hlsl_loc = [s["loc"] for s in compute_stages]
    dispatches = []
    for s in compute_stages:
        # Find matching C++ dispatcher
        # C++ names like InitialSampling, TemporalResampling, SpatialResampling, Resolve
        cpp_name = {
            "initial_sampling":    "InitialSampling",
            "temporal_resampling": "TemporalResampling",
            "spatial_resampling":  "SpatialResampling",
            "restir_resolve":      "Resolve",
        }[s["stem"]]
        dispatches.append(dispatchers.get(cpp_name, {}).get("dispatch_calls", 0))

    fig, ax1 = plt.subplots(figsize=(9, 4))
    x = range(len(labels))
    bars = ax1.bar(x, hlsl_loc, color="#e67e22", alpha=0.85, label="HLSL LOC")
    ax1.set_xticks(list(x))
    ax1.set_xticklabels(labels, rotation=15, ha="right")
    ax1.set_ylabel("HLSL LOC", color="#e67e22")
    ax1.tick_params(axis="y", labelcolor="#e67e22")
    for bar, v in zip(bars, hlsl_loc):
        ax1.text(bar.get_x() + bar.get_width() / 2, bar.get_height() + 3,
                 str(v), ha="center", fontsize=9)
    ax2 = ax1.twinx()
    ax2.plot(x, dispatches, "o-", color="#2c3e50", linewidth=2, markersize=8, label="Dispatch calls")
    ax2.set_ylabel("Dispatch calls in C++", color="#2c3e50")
    ax2.tick_params(axis="y", labelcolor="#2c3e50")
    ax2.set_ylim(0, max(dispatches) * 1.6 if dispatches else 1)
    for xi, d in zip(x, dispatches):
        ax2.annotate(str(d), (xi, d), textcoords="offset points", xytext=(8, 6), fontsize=9)
    plt.title("ReSTIR GI Pipeline Stages — HLSL size vs GPU dispatch count")
    return save_fig("pipeline_stages.png")


def chart_vram_by_resource(resources):
    res = sorted(resources, key=lambda r: -r["bpp"])
    if not res:
        return None
    top = res[:12]
    labels = [r["name"][:40] + ("…" if len(r["name"]) > 40 else "") for r in top]
    values = [r["bpp"] for r in top]
    plt.figure(figsize=(9, 5))
    bars = plt.barh(labels[::-1], values[::-1], color="#9b59b6")
    plt.xlabel("Bytes per pixel")
    plt.title("ReSTIR Resource Byte Width (top 12)")
    for bar, v in zip(bars, values):
        plt.text(bar.get_width() + 0.1, bar.get_y() + bar.get_height() / 2,
                 str(v), va="center", fontsize=8)
    return save_fig("vram_by_resource.png")


def chart_concept_coverage(classes, matrix):
    concepts = list(CONCEPT_KEYWORDS.keys())
    nums = [c["num"] for c in classes]
    # Heatmap-style: rows = concepts, cols = class numbers, cell = 1/0
    grid = [[matrix[n].get(con, 0) for n in nums] for con in concepts]
    fig, ax = plt.subplots(figsize=(max(8, len(nums) * 0.9), max(5, len(concepts) * 0.4)))
    im = ax.imshow(grid, aspect="auto", cmap="Greens", vmin=0, vmax=1)
    ax.set_xticks(range(len(nums)))
    ax.set_xticklabels(nums)
    ax.set_yticks(range(len(concepts)))
    ax.set_yticklabels(concepts, fontsize=8)
    for i in range(len(concepts)):
        for j in range(len(nums)):
            ax.text(j, i, "✓" if grid[i][j] else "·", ha="center", va="center", fontsize=9,
                    color="white" if grid[i][j] else "#aaaaaa")
    plt.title("Concept Coverage Matrix (class × concept)")
    return save_fig("concept_coverage.png")


# ---------------------------------------------------------------------------
# Skeleton report (placeholders for the agent to fill in)
# ---------------------------------------------------------------------------
def write_skeleton(data, chart_paths, stdout_text):
    lines = []
    P = lambda s: lines.append(s)
    P(f"# ReSTIR GI Educational Binary — Analysis Report")
    P("")
    P(f"> **Binary:** `{data['binary']['name']}`  ({data['binary']['size_kb']} KB)")
    P(f"> **Path:** `{data['binary']['path']}`")
    P(f"> **Build:** {data['build']['project']}, C++{data['build']['cxx_standard']}, MSVC runtime `{data['build']['msvc_runtime']}`")
    P(f"> **Generated:** {data['generated_at']}")
    P(f"> **Workflow:** `analyze_edu.py` + enriching agent")
    P("")

    # 1. Curriculum
    P("## 1. Curriculum Map")
    P("")
    P("The package contains " + str(len(data['curriculum']['classes'])) + " class files, "
      + str(len(data['curriculum']['key_concepts'])) + " key-concept poems, and "
      + str(len(data['curriculum']['references'])) + " cross-reference docs.")
    P("")
    P("| # | Title | Path | Words | Refs |")
    P("|---|-------|------|------:|-----:|")
    for c in data['curriculum']['classes']:
        P(f"| {c['num']} | {c['title']} | `{c['path']}` | {c['words']:,} | {c['ref_count']} |")
    P("")
    P("> **[agent: 1 short paragraph — how the classes ladder up, what concept each one introduces, and which class is the keystone.]**")
    P("")

    # 2. Source inventory
    P("## 2. Source Code Inventory")
    P("")
    P(f"Total source files: **{data['totals']['files']}** across "
      f"{data['totals']['loc']:,} lines. By category:")
    P("")
    P("| Category | Files | Lines |")
    P("|----------|------:|------:|")
    for cat, n, loc in data['source_by_category']:
        P(f"| {cat} | {n} | {loc:,} |")
    P("")
    P(f"![File line counts]({chart_paths['file_line_counts']})")
    P(f"![Source categories]({chart_paths['source_categories']})")
    P("")
    P("> **[agent: 1 paragraph — which files are the 'real' engine code vs. stubs, and what that means for a learner. Mention the `minimal_src` ↔ `source/renderer/lighting/restir_gi.cpp` mirror.]**")
    P("")

    # 3. Pipeline stages
    P("## 3. The 5-Stage ReSTIR Pipeline")
    P("")
    P("| Stage | HLSL file | LOC | C++ dispatcher | Dispatch calls | PSO name |")
    P("|-------|-----------|----:|----------------|---------------:|----------|")
    for s in data['stages']:
        if s['stem'] == 'reservoir':
            continue
        d = data['dispatchers'].get(s['cpp_name'], {})
        pso = ", ".join(d.get('pso_names', [])[:1]) or "—"
        P(f"| {s['label']} | `{s['path']}` | {s['loc']} | `ReSTIRGI::{s['cpp_name']}` "
          f"(L{d.get('start_line','?')}–{d.get('end_line','?')}) | "
          f"{d.get('dispatch_calls', 0)} | `{pso}` |")
    P("")
    P(f"![Pipeline stages]({chart_paths['pipeline_stages']})")
    P("")
    P("> **[agent: per stage, 2–3 sentences explaining its algorithmic role — what WRS-merge does, why half-res, what the M-cap is, what the resolve's bilinear weights compute. Reference `classes/03`–`06` as the deep-dives.]**")
    P("")

    # 4. Resource ledger
    P("## 4. Resource & Format Ledger")
    P("")
    P("| Resource | Format | Size | Bytes/pixel |")
    P("|----------|--------|------|------------:|")
    for r in data['resources']:
        P(f"| `{r['name']}` | {r['format']} | {r['size']} | {r['bpp']} |")
    P("")
    P(f"![VRAM by resource]({chart_paths['vram_by_resource']})")
    P("")
    P("> **[agent: explain why resolve output is full-res and the rest is half-res; why ray direction is `R32UI`; what the depthNormal format encodes. Cross-ref `shaders/restir_gi/reservoir.hlsli` for the reservoir layout.]**")
    P("")

    # 5. Debug markers
    P("## 5. Debug Markers (GPU Event Tree)")
    P("")
    rg_events = data.get('all_rg_events', [])
    rg_dedup = []
    for e in rg_events:
        if e not in rg_dedup:
            rg_dedup.append(e)
    pass_names = data.get('all_pass_names', [])
    pn_dedup = []
    for e in pass_names:
        if e not in pn_dedup:
            pn_dedup.append(e)
    P("```text")
    P("ReSTIR GI   ← outer RENDER_GRAPH_EVENT macro")
    for i, name in enumerate(pn_dedup):
        # Count dispatches associated with this pass
        branch = "├──" if i < len(pn_dedup) - 1 else "└──"
        # Look up which C++ dispatcher this pass name is inside
        owning = next((n for n, d in data['dispatchers'].items() if name in d.get('pass_names', [])), None)
        disp = data['dispatchers'].get(owning, {}).get('dispatch_calls', 0) if owning else 0
        suffix = f"  (1 dispatch, {owning})" if disp else ""
        P(f"{branch} {name}{suffix}")
    P("```")
    P("")
    P("> **[agent: explain the render-graph marker convention — outer marker per subsystem, nested per pass, why a single ReSTIR toggle is the design intent. Mention the `RENDER_GRAPH_EVENT` macro.]**")
    P("")

    # 6. Binary runtime
    P("## 6. Binary Runtime")
    P("")
    P(f"- Exit code: **{data['binary']['exit_code']}**")
    P(f"- stdout lines: **{data['binary']['stdout_lines']}**")
    P(f"- Captured output: [`binary_stdout.txt`](binary_stdout.txt)")
    P("")
    P("> **[agent: 1 paragraph — what does it mean that the binary runs cleanly to exit 0 while issuing zero real GPU dispatches? Tie back to the stub layer; the educational package proves the algorithm wiring is correct without any hardware.]**")
    P("")

    # 7. Build config
    P("## 7. Build Configuration")
    P("")
    P(f"- **CMake:** {data['build']['cmake_minimum']}")
    P(f"- **Project:** {data['build']['project']}")
    P(f"- **C++ standard:** C++{data['build']['cxx_standard']}")
    P(f"- **MSVC runtime:** `{data['build']['msvc_runtime']}`")
    P(f"- **Targets:** {', '.join(data['build']['targets'])}")
    P(f"- **MSVC defines:** {len(data['build']['defines'])} (`/DUNICODE`, `/EHsc`, `/arch:AVX2`, …)")
    P(f"- **Default `RE_EDU_COMPILE_SHADERS`:** {data['build']['edc_compile_shaders_default']}")
    P("")
    P("> **[agent: 1 paragraph — why static runtime was chosen for an educational package, and what `RE_EDU_COMPILE_SHADERS=ON` actually invokes (the DXC block at the bottom of the CMake file).]**")
    P("")

    # 8. Concept coverage
    P("## 8. Curriculum Coverage Matrix")
    P("")
    P(f"![Concept coverage]({chart_paths['concept_coverage']})")
    P("")
    P("> **[agent: read the matrix; call out which concepts appear early vs late, which are referenced but not deeply explained, and which ones a learner should follow up on in the upstream ReSTIR paper.]**")
    P("")

    # 9. Reading order
    P("## 9. Recommended Reading Order")
    P("")
    P("> **[agent: 5-step numbered list. Inputs available: the curriculum map above, the file line counts in §2, the concept coverage in §8. Optimize for: don't waste the learner's time, build intuition before complexity.]**")
    P("")

    # 10. Appendix
    P("## 10. Appendix — Raw Data")
    P("")
    P("Full machine-readable payload in [`data.json`](data.json).")
    P("")
    P("<details><summary>Click to expand data.json</summary>")
    P("")
    P("```json")
    P(json.dumps(data, indent=2, default=str))
    P("```")
    P("")
    P("</details>")
    P("")

    skeleton_path = SCRIPT_DIR / "report_skeleton.md"
    skeleton_path.write_text("\n".join(lines), encoding="utf-8")
    return skeleton_path


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------
def main():
    print("=" * 70)
    print("ReSTIR GI Educational Binary — Data-Driven Analysis")
    print("=" * 70)

    data = {"generated_at": datetime.now().isoformat(timespec="seconds")}

    # Source enumeration
    print("\n[1/7] Enumerating source files...")
    files = []
    for p in list_source_files():
        rel = p.relative_to(PACKAGE_DIR).as_posix()
        files.append({
            "path":     rel,
            "name":     p.name,
            "category": categorize(p),
            "loc":      count_lines(p),
            "includes": extract_includes(p),
        })
    data["files"] = files
    data["totals"] = {
        "files": len(files),
        "loc":   sum(f["loc"] for f in files),
    }
    # Category rollup
    by_cat = defaultdict(lambda: [0, 0])
    for f in files:
        n, loc = by_cat[f["category"]]
        by_cat[f["category"]] = [n + 1, loc + f["loc"]]
    data["source_by_category"] = sorted(
        [(k, n, loc) for k, (n, loc) in by_cat.items()],
        key=lambda x: -x[2]
    )

    # Curriculum
    print("\n[2/7] Parsing curriculum...")
    classes, key_concepts, references = parse_curriculum()
    data["curriculum"] = {
        "classes":      classes,
        "key_concepts": key_concepts,
        "references":   references,
    }
    data["concept_matrix"] = concept_coverage(classes)

    # Stages + dispatchers
    print("\n[3/7] Discovering ReSTIR stages + C++ dispatchers...")
    stages = discover_restir_stages()
    # Map stage stem → expected C++ method name
    stage_to_cpp = {
        "initial_sampling":    "InitialSampling",
        "temporal_resampling": "TemporalResampling",
        "spatial_resampling":  "SpatialResampling",
        "restir_resolve":      "Resolve",
    }
    for s in stages:
        s["cpp_name"] = stage_to_cpp.get(s["stem"], "")
    data["stages"] = stages
    data["dispatchers"] = discover_cpp_dispatchers()

    # All RG events (outer marker + nested pass names)
    cpp_path = SOURCE_DIR / "renderer" / "lighting" / "restir_gi.cpp"
    all_events = []
    # Outer marker (RENDER_GRAPH_EVENT macro)
    for s in data["dispatchers"].values():
        all_events.extend(s.get("rg_events", []))
    # Inner pass names (AddPass<T>("...", ...)) — these nest inside the outer
    nested = []
    for s in data["dispatchers"].values():
        nested.extend(s.get("pass_names", []))
    data["all_rg_events"] = all_events
    data["all_pass_names"] = nested

    # Resources
    print("\n[4/7] Extracting resources from restir_gi.cpp...")
    data["resources"] = discover_resources(cpp_path)

    # Binary
    print("\n[5/7] Running the binary...")
    rc, text = run_binary()
    (SCRIPT_DIR / "binary_stdout.txt").write_text(text, encoding="utf-8")
    bin_meta = BIN_PATH.stat() if BIN_PATH.exists() else None
    data["binary"] = {
        "name":         BIN_PATH.name,
        "path":         str(BIN_PATH.relative_to(PACKAGE_DIR.parent)),
        "size_kb":      round(bin_meta.st_size / 1024, 1) if bin_meta else 0,
        "exit_code":    rc,
        "stdout_lines": text.count("\n"),
    }

    # Build
    print("\n[6/7] Parsing CMake...")
    data["build"] = parse_cmake()

    # Charts + skeleton
    print("\n[7/7] Generating charts and skeleton...")
    chart_paths = {
        "file_line_counts":   chart_file_line_counts(files),
        "source_categories":  chart_source_categories(files),
        "pipeline_stages":    chart_pipeline_stages(stages, data["dispatchers"]),
        "vram_by_resource":   chart_vram_by_resource(data["resources"]),
        "concept_coverage":   chart_concept_coverage(classes, data["concept_matrix"]),
    }
    # data.json
    data_json = json.dumps(data, indent=2, default=str)
    (SCRIPT_DIR / "data.json").write_text(data_json, encoding="utf-8")

    skeleton = write_skeleton(data, chart_paths, text)
    print(f"\n      data.json:        {SCRIPT_DIR / 'data.json'}")
    print(f"      skeleton:         {skeleton}")
    print(f"      binary_stdout:    {SCRIPT_DIR / 'binary_stdout.txt'}")
    for n, p in chart_paths.items():
        print(f"      chart {n}: {p}")

    print("\nNext: an enriching agent should read data.json + report_skeleton.md")
    print("and write the narrative prose into report.md.")


if __name__ == "__main__":
    main()
