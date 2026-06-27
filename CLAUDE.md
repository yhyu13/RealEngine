# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build Commands

CMake-based Windows DX12 (primary) and macOS Metal engine.

```bash
# Build Debug
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug

# Build Release
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Binary outputs to bin/ directory
```

Requirements:
- Windows: DX12 Ultimate GPU, Visual Studio with Clang/LLVM for MSVC compatibility
- macOS: Metal-supported GPU, Xcode
- All third-party dependencies are git submodules in `external/`

## Architecture Overview

### Render Graph System
The rendering uses a **render graph architecture** (`source/renderer/render_graph.h`):
- Passes are added via `RenderGraph::AddPass<Data, Setup, Exec>()` template where `Data` holds pass-specific data, `Setup` configures inputs/outputs, and `Exec` performs the actual work
- Automatic barrier insertion and resource aliasing via `RGHandle`
- Transient resource management through `RenderGraphResourceAllocator`
- Async compute support via separate compute command list (see `m_pComputeCommandLists`)
- DAG-based execution ordering via `DirectedAcyclicGraph`
- Use `RENDER_GRAPH_EVENT(graph, name)` macro for GPU events

Frame rendering flow: `BeginFrame()` → `UploadResources()` → `Render()` → `EndFrame()`
- `Render()` builds the render graph via `BuildRenderGraph()`, then compiles and executes it
- The graph handles passes like depth prepass, base pass, lighting, post-processing, and path tracing

### GPU-Driven Rendering
- Two-phase occlusion culling inspired by Ubi's GPU-driven pipeline
- Always two drawcalls (indirect `DispatchMesh`) per PSO regardless of mesh/texture count
- Hierarchical Z-Buffer (HZB) for frustum and occlusion culling (`source/renderer/hierarchical_depth_buffer.h`)
- Meshlet-based rendering with meshlet culling shader (`shaders/meshlet_culling.hlsl`)

### Graphics Abstraction
Multiple backends in `source/gfx/`:
- **d3d12/** - DirectX 12 (primary, Windows), includes AGS (AMD GPU Services) integration
- **metal/** - Metal (macOS)
- **vulkan/** - Vulkan (alternative)
- **mock/** - Mock device for testing

Backend interface defined in header files (`gfx_*.h`). Device created via `CreateGfxDevice()`.

### Renderer Components
- `Renderer` (`source/renderer/renderer.h`) - Main orchestrator; owns render graph, GPU scene, HZB, samplers
- `BasePass` - Geometry rendering with meshlet support
- `LightingProcessor` (`source/renderer/lighting/lighting_processor.h`) - Clustered shading, direct/indirect lighting, shadows, reflections
- `PostProcessor` - TAA, Bloom, DOF, MotionBlur, upscaling (FSR2/DLSS/XeSS/MetalFX)
- `PathTracer` - Reference pathtracer for comparisons
- `HZB` - Hierarchical Z-Buffer for occlusion culling
- `GpuScene` (`source/renderer/gpu_scene.h`) - GPU-resident scene data (instances, lights, animations)

Render batches: `RenderBatch` for graphics, `ComputeBatch` for compute work (e.g., animations).
Use `Renderer::AddBasePassBatch()`, `AddForwardPassBatch()`, `AddAnimationBatch()`, etc.

### GpuScene Structure
GPU-resident scene data in `shaders/gpu_scene.hlsli`:
- `InstanceData` - Mesh buffers, meshlet data, world matrices, material data
- `LocalLightData` - Point, Spot, Rect lights with position, color, falloff
- Three buffer types: static (persistent), animation (per-frame updated), constant (frame data)
- Instance/light data addresses passed via `SceneCB` constant buffer to shaders

### World/Scene System
- `World` manages entities; `Camera`, `StaticMesh`, `SkeletalMesh`, `Light` types
- GLTF loader (`source/world/gltf_loader.h`) for asset import
- Resource cache (`source/world/resource_cache.h`) for reusing loaded assets
- `Animation` system with skeleton support for skeletal meshes

### Physics
- Jolt Physics integration in `source/physics/jolt/`
- `JoltSystem`, `JoltBody`, `JoltShape`, `JoltConstraint` wrappers
- Body activation listeners and contact listeners for callbacks

### Shader System
- Shader compilation: DXC for Windows (DXIL), Metal Shader Converter for macOS
- Shader cache (`source/renderer/shader_cache.h`) for persistent compiled shader storage
- Pipeline state cache (`source/renderer/pipeline_cache.h`) for PSO caching
- Key shader files:
  - `shaders/common.hlsli` - Shared types, constants, utility functions
  - `shaders/model.hlsl` / `model.hlsli` - Mesh rendering
  - `shaders/meshlet.hlsli` - Meshlet structure and utilities
  - `shaders/gpu_scene.hlsli` - Scene data structures (InstanceData, LocalLightData)
  - `shaders/hzb.hlsl` - HZB generation
  - `shaders/clustered_shading.hlsli` - Light culling and shading
  - `shaders/taa.hlsl`, `bloom.hlsl`, `tonemapping.hlsl` - Post-processing
  - `shaders/path_tracer.hlsl` - Reference path tracer
  - `shaders/hybrid_stochastic_reflection/` - Screen-space reflections with FFX denoiser
  - `shaders/ray_traced_shadow/` - Ray-traced shadows with FFX denoiser

### External Integrations
- **NRD** (NVIDIA Ray Tracing Denoiser) - GI and shadow denoising (`source/renderer/lighting/gi_denoiser_nrd.h`)
- **FSR2**, **DLSS**, **XeSS**, **MetalFX** - Temporal upscaling
- **Jolt Physics** - Physics simulation
- **EASTL** - Custom allocator support (`source/core/eastl_allocator.cpp`)
- **ImGui** - Editor UI
- **Tracy** - GPU/CPU profiling (`TRACY_ENABLE` define)
- **OIDN** - Optional Intel Open Image Denoise for path tracing (`WITH_OIDN` define)
- **meshoptimizer** - Mesh simplification, clustering, vertex cache optimization
