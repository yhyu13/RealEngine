# AGENTS.md

## Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
cmake --build build --config Release
```

Binary outputs to `bin/`, not the cmake build directory.

Dependencies are git submodules in `external/`. Run `git submodule update --init --recursive` after cloning.

## Architecture

Single `RealEngine` executable (WIN32 on Windows, MACOSX_BUNDLE on macOS). No tests, no package manager scripts.

Graphics abstraction in `source/gfx/`:
- `d3d12/` — DirectX 12 (primary, Windows)
- `metal/` — Metal (macOS)
- `vulkan/` — Vulkan
- `mock/` — Mock device for headless testing

Renderer entrypoint: `source/renderer/renderer.h`. World entrypoint: `source/world/world.h`.

## Key Conventions

- Render graph uses template `RenderGraph::AddPass<Data, Setup, Exec>()` in `source/renderer/render_graph.h`
- Shader files (`.hlsl`, `.hlsli`) are header-only sources; they are compiled at runtime via `source/renderer/shader_compiler.cpp`
- External integrations (NRD, FSR2, DLSS, XeSS) are conditionally compiled based on platform and presence of headers — see `CMakeLists.txt:119-134` for oidn, `CMakeLists.txt:76-135` for NRD/FSR2
- Tracy profiling is always compiled in (`TRACY_ENABLE` define in `CMakeLists.txt:68`)

## Platform Notes

- Windows: requires DX12 Ultimate GPU and Visual Studio with Clang/LLVM toolchain
- macOS: requires Metal GPU, builds as a bundle
- No Linux support
