# 04 — Source Index

> Every GPU marker in the capture mapped to the file and line that issued it. Click a link to jump.

Format: **`MARKER`** → `cpp file:line` → `shader file::entry point`.

## Pre-frame and frame-level setup

| Marker | C++ source | Notes |
|---|---|---|
| `Render Frame 442` | [renderer.cpp / Render](../../source/renderer/renderer.cpp) | Top-level frame marker |
| `GpuDrivenDebugLine clear` | [gpu_driven_debug_line.cpp](../../source/renderer/gpu_driven_debug_line.cpp) | |
| `GpuDrivenDebugPrint clear` | [gpu_driven_debug_print.cpp](../../source/renderer/gpu_driven_debug_print.cpp) | |
| `GpuDrivenStats clear` | [gpu_driven_stats.cpp](../../source/renderer/gpu_driven_stats.cpp) | |
| `BuildRayTracingAS` / `BuildTLAS` | (TLAS build path, GPU scene) | One `BuildRaytracingAccelerationStructure` per frame |
| `RenderGraph` | [renderer_frame.cpp:9](../../source/renderer/renderer_frame.cpp#L9) `Renderer::BuildRenderGraph` | Compiled+executed render graph |

## HZB (×3 per frame)

| Marker | C++ source | Shader |
|---|---|---|
| `HZB` (1st-phase) | [hierarchical_depth_buffer.cpp:33](../../source/renderer/hierarchical_depth_buffer.cpp#L33) | |
| ↳ `Depth Reprojection` | [hierarchical_depth_buffer.cpp:43](../../source/renderer/hierarchical_depth_buffer.cpp#L43) | `hzb_reprojection.hlsl::depth_reprojection` |
| ↳ `Depth Dilation` | [hierarchical_depth_buffer.cpp:69](../../source/renderer/hierarchical_depth_buffer.cpp#L69) | `hzb_reprojection.hlsl::depth_dilation` |
| ↳ `Build HZB` | [hierarchical_depth_buffer.cpp:95](../../source/renderer/hierarchical_depth_buffer.cpp#L95) | `hzb.hlsl::build_hzb` (FFX SPD) |
| `HZB` (2nd-phase) | [hierarchical_depth_buffer.cpp:115](../../source/renderer/hierarchical_depth_buffer.cpp#L115) | |
| ↳ `Init HZB` | [hierarchical_depth_buffer.cpp:125](../../source/renderer/hierarchical_depth_buffer.cpp#L125) | `hzb_reprojection.hlsl::init_hzb` |
| ↳ `Build HZB` | [hierarchical_depth_buffer.cpp:149](../../source/renderer/hierarchical_depth_buffer.cpp#L149) | `hzb.hlsl::build_hzb` |
| `HZB` (Scene min-max) | [hierarchical_depth_buffer.cpp:169](../../source/renderer/hierarchical_depth_buffer.cpp#L169) | |
| ↳ `Init HZB` | [hierarchical_depth_buffer.cpp:179](../../source/renderer/hierarchical_depth_buffer.cpp#L179) | `hzb_reprojection.hlsl::init_scene_hzb` |
| ↳ `Build HZB` | [hierarchical_depth_buffer.cpp:203](../../source/renderer/hierarchical_depth_buffer.cpp#L203) | `hzb.hlsl::build_hzb` with `MIN_MAX_FILTER=1` |

## BasePass — 1st phase

| Marker | C++ source | Shader |
|---|---|---|
| `BasePass 1st phase` | [base_pass.cpp:72](../../source/renderer/base_pass.cpp#L72) | |
| ↳ `Clear Counter` | [base_pass.cpp:88](../../source/renderer/base_pass.cpp#L88) | 3× `ClearUAV` |
| ↳ `Instance Culling` | [base_pass.cpp:121](../../source/renderer/base_pass.cpp#L121) | `instance_culling.hlsl::instance_culling` (`FIRST_PHASE=1`) |
| ↳ `Build Meshlet List` | [base_pass.cpp:160](../../source/renderer/base_pass.cpp#L160) | `instance_culling.hlsl::build_meshlet_list` |
| ↳ `Build Indirect Command` | [base_pass.cpp:187](../../source/renderer/base_pass.cpp#L187) | `instance_culling.hlsl::build_indirect_command` |
| ↳ `Base Pass` | [base_pass.cpp:206](../../source/renderer/base_pass.cpp#L206) | per-PSO mesh shader pipelines; 5 `DispatchMeshIndirect` |

## BasePass — 2nd phase

| Marker | C++ source | Shader |
|---|---|---|
| `BasePass 2nd phase` | [base_pass.cpp:275](../../source/renderer/base_pass.cpp#L275) | |
| ↳ `Build Instance Culling Command` | [base_pass.cpp:288](../../source/renderer/base_pass.cpp#L288) | `instance_culling.hlsl::build_instance_culling_command` |
| ↳ `Instance Culling` | [base_pass.cpp:321](../../source/renderer/base_pass.cpp#L321) | `instance_culling.hlsl::instance_culling` (indirect) |
| ↳ `Build Meshlet List` | [base_pass.cpp:357](../../source/renderer/base_pass.cpp#L357) | `instance_culling.hlsl::build_meshlet_list` |
| ↳ `Build Indirect Command` | [base_pass.cpp:378](../../source/renderer/base_pass.cpp#L378) | `instance_culling.hlsl::build_indirect_command` |
| ↳ `Base Pass` | [base_pass.cpp:397](../../source/renderer/base_pass.cpp#L397) | same 5 PSOs; 5 `DispatchMeshIndirect` |

## Velocity, Linearize, Scene HZB

| Marker | C++ source | Shader |
|---|---|---|
| `Velocity Pass` | [renderer_frame.cpp:133](../../source/renderer/renderer_frame.cpp#L133) | |
| ↳ `Object Velocity` | [renderer_frame.cpp:141](../../source/renderer/renderer_frame.cpp#L141) | graphics RP, batches |
| ↳ `Camera Velocity` | [renderer_frame.cpp:167](../../source/renderer/renderer_frame.cpp#L167) | `velocity.hlsl::main` |
| `Linearize Depth` | [renderer_frame.cpp:201](../../source/renderer/renderer_frame.cpp#L201) | `linearize_depth.hlsl::main` |

## Lighting

| Marker | C++ source | Shader |
|---|---|---|
| `Lighting` | [lighting_processor.cpp:36](../../source/renderer/lighting/lighting_processor.cpp#L36) | |
| ↳ `Extract half depth/normal` | [lighting_processor.cpp:264](../../source/renderer/lighting/lighting_processor.cpp#L264) | `extract_half_depth_normal.hlsl::main` |
| ↳ `GTAO` | [gtao.cpp:84](../../source/renderer/lighting/gtao.cpp#L84) | |
| ↳↳ `GTAO filter depth` | [gtao.cpp:96](../../source/renderer/lighting/gtao.cpp#L96) | `gtao.hlsl::gtao_prefilter_depth_16x16` |
| ↳↳ `GTAO` | [gtao.cpp:130](../../source/renderer/lighting/gtao.cpp#L130) | `gtao.hlsl::gtao_main` (QUALITY_LEVEL selects PSO) |
| ↳↳ `GTAO denoise` | [gtao.cpp:169](../../source/renderer/lighting/gtao.cpp#L169) | `gtao.hlsl::gtao_denoise` |
| ↳ `RTShadow` | [ray_traced_shadow.cpp:28](../../source/renderer/lighting/ray_traced_shadow.cpp#L28) | |
| ↳↳ `RTShadow raytrace` | [ray_traced_shadow.cpp:37](../../source/renderer/lighting/ray_traced_shadow.cpp#L37) | `ray_traced_shadow/ray_trace.hlsl::main` |
| ↳↳ `ShadowDenoiser` | [shadow_denoiser.cpp:26](../../source/renderer/lighting/shadow_denoiser.cpp#L26) | |
| ↳↳↳ `ShadowDenoiser prepare` | [shadow_denoiser.cpp:46](../../source/renderer/lighting/shadow_denoiser.cpp#L46) | `ray_traced_shadow/denoiser_prepare.hlsl` |
| ↳↳↳ `ShadowDenoiser tile classification` | [shadow_denoiser.cpp:83](../../source/renderer/lighting/shadow_denoiser.cpp#L83) | `ray_traced_shadow/denoiser_tileclassification.hlsl` (`INVERTED_DEPTH_RANGE=1`) |
| ↳↳↳ `ShadowDenoiser filter0` | [shadow_denoiser.cpp:138](../../source/renderer/lighting/shadow_denoiser.cpp#L138) | `ray_traced_shadow/denoiser_filter.hlsl` (`FILTER_PASS=0`) |
| ↳↳↳ `ShadowDenoiser filter1` | [shadow_denoiser.cpp:158](../../source/renderer/lighting/shadow_denoiser.cpp#L158) | `ray_traced_shadow/denoiser_filter.hlsl` (`FILTER_PASS=1`) |
| ↳↳↳ `ShadowDenoiser filter2` | [shadow_denoiser.cpp:184](../../source/renderer/lighting/shadow_denoiser.cpp#L184) | `ray_traced_shadow/denoiser_filter.hlsl` (`FILTER_PASS=2`) |
| ↳ `Direct Lighting` | [direct_lighting.cpp:60](../../source/renderer/lighting/direct_lighting.cpp#L60) | `direct_lighting.hlsl::main` (`CLUSTERED_SHADING=1`) |
| ↳ `HybridStochasticReflection` | [hybrid_stochastic_reflection.cpp:63](../../source/renderer/lighting/hybrid_stochastic_reflection.cpp#L63) | |
| ↳↳ `HSR - tile classification` | [hybrid_stochastic_reflection.cpp:79](../../source/renderer/lighting/hybrid_stochastic_reflection.cpp#L79) | `hybrid_stochastic_reflection/classify_tiles.hlsl::main` |
| ↳↳ `HSR - prepare indirect args` | [hybrid_stochastic_reflection.cpp:126](../../source/renderer/lighting/hybrid_stochastic_reflection.cpp#L126) | `prepare_indirect_args.hlsl::main` (`DENOISER_ARG=1`) |
| ↳↳ `HSR - SSR` | [hybrid_stochastic_reflection.cpp:167](../../source/renderer/lighting/hybrid_stochastic_reflection.cpp#L167) | `ssr.hlsl::main` (DispatchIndirect) |
| ↳↳ `HSR - prepare indirect args` | [hybrid_stochastic_reflection.cpp:224](../../source/renderer/lighting/hybrid_stochastic_reflection.cpp#L224) | `prepare_indirect_args.hlsl::main` (no define) |
| ↳↳ `HSR - raytrace` | [hybrid_stochastic_reflection.cpp:257](../../source/renderer/lighting/hybrid_stochastic_reflection.cpp#L257) | `hybrid_stochastic_reflection/ray_trace.hlsl::main` (DispatchIndirect; sync-compute on AMD due to driver crash) |
| ↳↳ `ReflectionDenoiser` | [reflection_denoiser.cpp:62](../../source/renderer/lighting/reflection_denoiser.cpp#L62) | |
| ↳↳↳ `ReflectionDenoiser - Reproject` | [reflection_denoiser.cpp:125](../../source/renderer/lighting/reflection_denoiser.cpp#L125) | (FFX HSR-denoiser reprojection) |
| ↳↳↳ `ReflectionDenoiser - Prefilter` | [reflection_denoiser.cpp:196](../../source/renderer/lighting/reflection_denoiser.cpp#L196) | |
| ↳↳↳ `ReflectionDenoiser - ResovleTemporal` | [reflection_denoiser.cpp:249](../../source/renderer/lighting/reflection_denoiser.cpp#L249) | |
| ↳ `ReSTIR GI` | [restir_gi.cpp:59](../../source/renderer/lighting/restir_gi.cpp#L59) | |
| ↳↳ `ReSTIR GI - initial sampling` | [restir_gi.cpp:73](../../source/renderer/lighting/restir_gi.cpp#L73) | [`restir_gi/initial_sampling.hlsl::main`](../../shaders/restir_gi/initial_sampling.hlsl) |
| ↳↳ `ReSTIR GI - temporal resampling` | [restir_gi.cpp:136](../../source/renderer/lighting/restir_gi.cpp#L136) | [`restir_gi/temporal_resampling.hlsl::main`](../../shaders/restir_gi/temporal_resampling.hlsl) |
| ↳↳ `ReSTIR GI - spatial resampling` (×2) | [restir_gi.cpp:177](../../source/renderer/lighting/restir_gi.cpp#L177), [restir_gi.cpp:210](../../source/renderer/lighting/restir_gi.cpp#L210) | [`restir_gi/spatial_resampling.hlsl::main`](../../shaders/restir_gi/spatial_resampling.hlsl) |
| ↳↳ `ReSTIR GI - resolve` | [restir_gi.cpp:261](../../source/renderer/lighting/restir_gi.cpp#L261) | [`restir_gi/restir_resolve.hlsl::main`](../../shaders/restir_gi/restir_resolve.hlsl) (`ENABLE_RESTIR=1 OUTPUT_RAYDIRECTION=1`) |
| ↳↳ `ReBLUR - pack normal/roughness` | [gi_denoiser_nrd.cpp:67](../../source/renderer/lighting/gi_denoiser_nrd.cpp#L67) | `nrd_integration.hlsl::pack_normal_roughness_ps` (PS path because no NV RGB10A2 UAV) |
| ↳↳ `ReBLUR - pack radiance/hitT` | [gi_denoiser_nrd.cpp:97](../../source/renderer/lighting/gi_denoiser_nrd.cpp#L97) | `nrd_integration.hlsl::pack_radiance_hitT` |
| ↳↳ (un-named velocity pack) | [gi_denoiser_nrd.cpp:128](../../source/renderer/lighting/gi_denoiser_nrd.cpp#L128) | `nrd_integration.hlsl::pack_velocity` |
| ↳↳ `ReBLUR` (8 sub-stages) | [gi_denoiser_nrd.cpp:158](../../source/renderer/lighting/gi_denoiser_nrd.cpp#L158) | NRD library — `REBLUR_DIFFUSE_SH` instance |
| ↳↳ `ReBLUR - resolve` | [gi_denoiser_nrd.cpp:221](../../source/renderer/lighting/gi_denoiser_nrd.cpp#L221) | `nrd_integration.hlsl::resolve_output` |
| ↳ `CompositeLight` | [lighting_processor.cpp:81](../../source/renderer/lighting/lighting_processor.cpp#L81) | `composite_light.hlsl::main` (defines per options) |

## Forward / sky

| Marker | C++ source | Shader |
|---|---|---|
| `Forward Pass` | [renderer_frame.cpp:113](../../source/renderer/renderer_frame.cpp#L113) | graphics RP |
| ↳ `SkySphere` | (forward batch) | `sky_sphere.hlsl` (15 606-index draw) |

## PostProcess

| Marker | C++ source | Shader |
|---|---|---|
| `PostProcess` | [post_processor.cpp:68](../../source/renderer/post_processing/post_processor.cpp#L68) | |
| ↳ `AutomaticExposure` | [automatic_exposure.cpp:43](../../source/renderer/post_processing/automatic_exposure.cpp#L43) | |
| ↳↳ `Build Histogram` | [automatic_exposure.cpp:110](../../source/renderer/post_processing/automatic_exposure.cpp#L110) | `automatic_exposure.hlsl` (histogram path) |
| ↳↳ `Histogram Reduction` | [automatic_exposure.cpp:137](../../source/renderer/post_processing/automatic_exposure.cpp#L137) | |
| ↳↳ `Exposure` | [automatic_exposure.cpp:164](../../source/renderer/post_processing/automatic_exposure.cpp#L164) | |
| ↳ `TAA` | [taa.cpp:58](../../source/renderer/post_processing/taa.cpp#L58) | `taa.hlsl::main` |
| ↳ `Motion Blur` | [motion_blur.cpp:51](../../source/renderer/post_processing/motion_blur.cpp#L51) | |
| ↳↳ `PackVelocityDepth` | [motion_blur.cpp:60](../../source/renderer/post_processing/motion_blur.cpp#L60) | |
| ↳↳ `TileVelocity - X` | [motion_blur.cpp:86](../../source/renderer/post_processing/motion_blur.cpp#L86) | |
| ↳↳ `TileVelocity - Y` | [motion_blur.cpp:102](../../source/renderer/post_processing/motion_blur.cpp#L102) | |
| ↳↳ `NeighborMax` | [motion_blur.cpp:118](../../source/renderer/post_processing/motion_blur.cpp#L118) | |
| ↳↳ `Reconstruction` | [motion_blur.cpp:142](../../source/renderer/post_processing/motion_blur.cpp#L142) | |
| ↳ `Bloom` (6 down + 5 up mips) | [bloom.cpp:38](../../source/renderer/post_processing/bloom.cpp#L38) | `bloom.hlsl` |
| ↳ `ToneMapping` | [tonemapper.cpp:30](../../source/renderer/post_processing/tonemapper.cpp#L30) | `tonemapping.hlsl::main` |
| ↳ `CAS` | [cas.cpp:41](../../source/renderer/post_processing/cas.cpp#L41) | `cas.hlsl::main` (AMD CAS) |

## History writeback

| Marker | C++ source | Shader |
|---|---|---|
| `Copy History Depth Textures` | [renderer_frame.cpp:305](../../source/renderer/renderer_frame.cpp#L305) | compute copy |
| `Copy History Textures` | [renderer_frame.cpp:333](../../source/renderer/renderer_frame.cpp#L333) | 2 × `CopyTexture` |

## Backbuffer

| Marker | C++ source | Shader |
|---|---|---|
| `GpuDrivenStats` | [gpu_driven_stats.cpp](../../source/renderer/gpu_driven_stats.cpp) | |
| `GpuDrivenDebugPrint build command` | [gpu_driven_debug_print.cpp](../../source/renderer/gpu_driven_debug_print.cpp) | |
| `CopyToBackbuffer` | (renderer.cpp Present path) | 3-vertex full-screen tri |
| `BillboardSprite` | editor billboards | |
| `GpuDrivenDebugLine` | [gpu_driven_debug_line.cpp](../../source/renderer/gpu_driven_debug_line.cpp) | `ExecuteIndirect` |
| `GpuDrivenDebugPrint` | [gpu_driven_debug_print.cpp](../../source/renderer/gpu_driven_debug_print.cpp) | `ExecuteIndirect` |
| `Im3d` | editor immediate mode | |
| `ImGui` | editor UI | 12 indexed draws |

(`Present` is `IDXGISwapChain::Present` at the very end.)
