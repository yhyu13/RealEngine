# 02 — Frame DAG (Mermaid)

> Captured Frame 442. This is the **actual execution order** taken from the GPU marker tree in `1.rdc`; it is not the conceptual model from the README.

The graph below shows every top-level GPU marker (`BeginEvent`) and the data dependencies between them. Dotted edges are **persistent history** dependencies (previous-frame textures imported via `m_pPrevSceneDepthTexture` etc., or per-system history like `m_temporalReservoir[0]`, `m_pHistoryTexture`).

## Whole-frame DAG

```mermaid
flowchart TD
    classDef preframe fill:#fde4cf,stroke:#444,color:#000
    classDef culling  fill:#cfe2ff,stroke:#444,color:#000
    classDef basepass fill:#bee3db,stroke:#444,color:#000
    classDef hzb      fill:#e8d5ff,stroke:#444,color:#000
    classDef velo     fill:#fff3b0,stroke:#444,color:#000
    classDef light    fill:#ffd6a5,stroke:#444,color:#000
    classDef gi       fill:#caffbf,stroke:#444,color:#000
    classDef post     fill:#a0c4ff,stroke:#444,color:#000
    classDef backbuf  fill:#ddd,stroke:#444,color:#000
    classDef history  stroke-dasharray: 3 3

    %% --- pre-frame ---
    DBGCLR[GpuDrivenDebugLine clear<br/>GpuDrivenDebugPrint clear<br/>GpuDrivenStats clear]:::preframe
    BTLAS[BuildTLAS<br/>1× BUILD_AS]:::preframe

    %% --- 1st phase culling ---
    subgraph G1["HZB ① (1st-phase culling HZB)"]
      direction TB
      HZB1_REPROJ[Depth Reprojection<br/>1024×512 → 128×128 dispatch<br/>hzb_reprojection.hlsl::depth_reprojection]:::hzb
      HZB1_DILATE[Depth Dilation<br/>depth_dilation]:::hzb
      HZB1_BUILD[Build HZB<br/>FFX SPD<br/>16×16 dispatch]:::hzb
      HZB1_REPROJ --> HZB1_DILATE --> HZB1_BUILD
    end

    subgraph G2["BasePass 1st phase"]
      direction TB
      BP1_CLR[Clear Counter<br/>3× ClearUAV]:::basepass
      BP1_IC[Instance Culling<br/>1× dispatch tg 1,1,1<br/>instance_culling.hlsl::instance_culling FIRST_PHASE=1]:::basepass
      BP1_BML[Build Meshlet List<br/>5× dispatch per PSO bucket<br/>instance_culling.hlsl::build_meshlet_list]:::basepass
      BP1_IND[Build Indirect Command<br/>instance_culling.hlsl::build_indirect_command]:::basepass
      BP1_DRAW[Base Pass<br/>5× ExecuteIndirect DispatchMesh<br/>→ G-buffer 5 RTs + depth]:::basepass
      BP1_CLR --> BP1_IC --> BP1_BML --> BP1_IND --> BP1_DRAW
    end

    %% --- 2nd phase culling ---
    subgraph G3["HZB ② (2nd-phase culling HZB)"]
      direction TB
      HZB2_INIT[Init HZB<br/>hzb_reprojection.hlsl::init_hzb]:::hzb
      HZB2_BUILD[Build HZB<br/>FFX SPD]:::hzb
      HZB2_INIT --> HZB2_BUILD
    end

    subgraph G4["BasePass 2nd phase"]
      direction TB
      BP2_BCC[Build Instance Culling Command<br/>1× dispatch]:::basepass
      BP2_IC[Instance Culling<br/>1× ExecuteIndirect dispatch<br/>instance_culling.hlsl::instance_culling]:::basepass
      BP2_BML[Build Meshlet List<br/>5× dispatch]:::basepass
      BP2_IND[Build Indirect Command]:::basepass
      BP2_DRAW[Base Pass<br/>5× ExecuteIndirect DispatchMesh<br/>→ writes to same G-buffer]:::basepass
      BP2_BCC --> BP2_IC --> BP2_BML --> BP2_IND --> BP2_DRAW
    end

    %% --- velocity, linearize, scene hzb ---
    subgraph G5["Velocity Pass"]
      direction TB
      V_OBJ[Object Velocity<br/>Graphics RP, 0 draws this frame<br/>(no skinned/animated geometry visible)]:::velo
      V_CAM[Camera Velocity<br/>velocity.hlsl<br/>240×135 dispatch]:::velo
      V_OBJ --> V_CAM
    end

    LD[Linearize Depth<br/>linearize_depth.hlsl<br/>240×135 dispatch]:::velo

    subgraph G6["HZB ③ (Scene HZB, RG16F min-max)"]
      direction TB
      HZB3_INIT[Init HZB<br/>init_scene_hzb]:::hzb
      HZB3_BUILD[Build HZB<br/>MIN_MAX_FILTER=1]:::hzb
      HZB3_INIT --> HZB3_BUILD
    end

    %% --- lighting ---
    subgraph G7[Lighting]
      direction TB
      EHD[Extract half depth/normal<br/>120×68 dispatch<br/>extract_half_depth_normal.hlsl]:::light

      subgraph G7A[GTAO]
        direction TB
        GA_PFD[GTAO filter depth<br/>gtao_prefilter_depth_16x16<br/>120×68 dispatch]:::light
        GA_RUN[GTAO<br/>gtao_main, 240×135 dispatch]:::light
        GA_DEN[GTAO denoise<br/>120×135 dispatch]:::light
        GA_PFD --> GA_RUN --> GA_DEN
      end

      subgraph G7B["RTShadow"]
        direction TB
        RTS_RT[RTShadow raytrace<br/>ray_traced_shadow/ray_trace.hlsl<br/>240×135 dispatch]:::light
        subgraph G7B1[ShadowDenoiser]
          direction TB
          SD_PRP[prepare<br/>denoiser_prepare.hlsl<br/>60×68 dispatch]:::light
          SD_TC[tile classification<br/>240×135 dispatch]:::light
          SD_F0[filter0]:::light
          SD_F1[filter1]:::light
          SD_F2[filter2 → R16UNORM]:::light
          SD_PRP --> SD_TC --> SD_F0 --> SD_F1 --> SD_F2
        end
        RTS_RT --> SD_PRP
      end

      DL[Direct Lighting<br/>direct_lighting.hlsl CLUSTERED_SHADING=1<br/>240×135 dispatch]:::light

      subgraph G7C["HybridStochasticReflection"]
        direction TB
        HSR_TC[tile classification<br/>classify_tiles.hlsl<br/>240×135 dispatch]:::light
        HSR_PIA1[prepare indirect args<br/>DENOISER_ARG=1]:::light
        HSR_SSR[SSR<br/>ssr.hlsl<br/>1× ExecuteIndirect]:::light
        HSR_PIA2[prepare indirect args<br/>HW-RT variant]:::light
        HSR_RT[raytrace<br/>ray_trace.hlsl<br/>1× ExecuteIndirect]:::light
        subgraph G7C1["ReflectionDenoiser"]
          direction TB
          RD_RP[Reproject  1× ExecuteIndirect]:::light
          RD_PF[Prefilter 1× ExecuteIndirect]:::light
          RD_RT[ResolveTemporal 1× ExecuteIndirect]:::light
          RD_RP --> RD_PF --> RD_RT
        end
        HSR_TC --> HSR_PIA1 --> HSR_SSR --> HSR_PIA2 --> HSR_RT --> RD_RP
      end

      subgraph G7D["ReSTIR GI"]
        direction TB
        RGI_IS[initial sampling<br/>restir_gi/initial_sampling.hlsl<br/>120×68 dispatch<br/>uniform-hemisphere RT + sky/sun + history-irradiance bounce]:::gi
        RGI_TR[temporal resampling<br/>temporal_resampling.hlsl<br/>WRS R = R⊕S, M clamped to 30]:::gi
        RGI_SR1[spatial resampling<br/>radius=16, iters=8<br/>spatial_resampling.hlsl]:::gi
        RGI_SR2[spatial resampling<br/>radius=8, iters=5]:::gi
        RGI_RES[resolve<br/>restir_resolve.hlsl<br/>240×135 dispatch<br/>2×2 bilinear with custom depth/normal weights → SH projection]:::gi
        subgraph G7D1["NRD ReBLUR (REBLUR_DIFFUSE_SH)"]
          direction TB
          NRD_PNR[pack normal/roughness<br/>3-vert PS<br/>nrd_integration.hlsl::pack_normal_roughness_ps]:::gi
          NRD_PRH[pack radiance/hitT<br/>pack_radiance_hitT]:::gi
          NRD_PV[pack velocity]:::gi
          subgraph G7D2[ReBLUR pipeline]
            direction TB
            R_CLS[Classify tiles]:::gi
            R_PP[Pre-pass]:::gi
            R_TA[Temporal accumulation]:::gi
            R_HF[History fix]:::gi
            R_BL[Blur]:::gi
            R_PB[Post-blur]:::gi
            R_CH[Copy stabilized history]:::gi
            R_TS[Temporal stabilization]:::gi
            R_CLS --> R_PP --> R_TA --> R_HF --> R_BL --> R_PB --> R_CH --> R_TS
          end
          NRD_RES[ReBLUR - resolve<br/>resolve_output<br/>combine SH → final irradiance]:::gi
          NRD_PNR --> R_CLS
          NRD_PRH --> R_CLS
          NRD_PV --> R_CLS
          R_TS --> NRD_RES
        end
        RGI_IS --> RGI_TR --> RGI_SR1 --> RGI_SR2 --> RGI_RES --> NRD_PNR
      end

      CL[CompositeLight<br/>composite_light.hlsl<br/>GTAO=1 SPECULAR_GI=1 DIFFUSE_GI=1<br/>OUTPUT_DEFAULT=1<br/>240×135 dispatch → SceneColor RGBA16F]:::light

      EHD --> GA_PFD
      EHD --> RGI_IS
      GA_DEN --> CL
      SD_F2 --> DL
      DL --> CL
      RD_RT --> CL
      NRD_RES --> CL
    end

    %% --- forward & sky ---
    FWD[Forward Pass<br/>SkySphere DrawIndexed 15606]:::light

    %% --- post-processing ---
    subgraph G8[PostProcess]
      direction TB

      subgraph G8A[AutomaticExposure]
        direction TB
        AE_BH[Build Histogram<br/>60×34 dispatch]:::post
        AE_HR[Histogram Reduction<br/>1×1 dispatch]:::post
        AE_EX[Exposure<br/>1×1 dispatch]:::post
        AE_BH --> AE_HR --> AE_EX
      end

      TAA[TAA<br/>taa.hlsl<br/>240×135 dispatch]:::post

      subgraph G8B[Motion Blur]
        direction TB
        MB_PVD[PackVelocityDepth<br/>240×135 dispatch]:::post
        MB_TVX[TileVelocity-X<br/>15×135 dispatch]:::post
        MB_TVY[TileVelocity-Y<br/>15×9 dispatch]:::post
        MB_NM[NeighborMax<br/>15×9 dispatch]:::post
        MB_RECON[Reconstruction<br/>240×135 dispatch]:::post
        MB_PVD --> MB_TVX --> MB_TVY --> MB_NM --> MB_RECON
      end

      subgraph G8C[Bloom]
        direction TB
        BL_D1[Down 960×540]:::post
        BL_D2[Down 480×270]:::post
        BL_D3[Down 240×135]:::post
        BL_D4[Down 120×68]:::post
        BL_D5[Down 60×34]:::post
        BL_D6[Down 30×17]:::post
        BL_U5[Up 60×34]:::post
        BL_U4[Up 120×68]:::post
        BL_U3[Up 240×135]:::post
        BL_U2[Up 480×270]:::post
        BL_U1[Up 960×540]:::post
        BL_D1 --> BL_D2 --> BL_D3 --> BL_D4 --> BL_D5 --> BL_D6 --> BL_U5 --> BL_U4 --> BL_U3 --> BL_U2 --> BL_U1
      end

      TM[ToneMapping<br/>tonemapping.hlsl<br/>240×135 dispatch]:::post
      CAS[CAS sharpen<br/>cas.hlsl<br/>120×68 dispatch]:::post

      AE_EX --> TAA --> MB_PVD
      MB_RECON --> BL_D1
      BL_U1 --> TM --> CAS
    end

    CHD[Copy History Depth Textures<br/>240×135 dispatch]:::velo
    CHT[Copy History Textures<br/>2× CopyTexture<br/>(normal + sceneColor)]:::velo

    %% --- backbuffer ---
    subgraph G9[Backbuffer Pass]
      direction TB
      BB_GS[GpuDrivenStats]:::backbuf
      BB_GDPB[GpuDrivenDebugPrint build cmd]:::backbuf
      BB_CTB[CopyToBackbuffer DrawInstanced 3]:::backbuf
      BB_SP[BillboardSprite]:::backbuf
      BB_GDL[GpuDrivenDebugLine ExecuteIndirect]:::backbuf
      BB_GDP[GpuDrivenDebugPrint ExecuteIndirect]:::backbuf
      BB_IM[ImGui 12 indexed draws]:::backbuf
      BB_GS --> BB_GDPB --> BB_CTB --> BB_SP --> BB_GDL --> BB_GDP --> BB_IM
    end

    PRES[Present]:::backbuf

    %% --- edges between top-level groups ---
    DBGCLR --> BTLAS --> HZB1_REPROJ
    HZB1_BUILD --> BP1_CLR
    BP1_DRAW --> HZB2_INIT
    HZB2_BUILD --> BP2_BCC
    BP2_DRAW --> V_OBJ
    V_CAM --> LD
    LD --> HZB3_INIT
    BP2_DRAW --> EHD
    HZB3_BUILD --> HSR_TC
    CL --> FWD
    FWD --> AE_BH
    CAS --> CHD --> CHT --> BB_GS
    BB_IM --> PRES

    %% --- history dependencies ---
    HIST_DEPTH(["Prev SceneDepth (persistent)"]):::history
    HIST_COLOR(["Prev SceneColor (persistent)"]):::history
    HIST_NORM(["Prev Normal (persistent)"]):::history
    HIST_RES(["ReSTIR temporal reservoirs (ping-pong 0/1)"]):::history
    HIST_REBLUR(["ReBLUR SH0/SH1 history + resolvedOutput"]):::history
    HIST_REF(["HSR ReflectionDenoiser history"]):::history
    HIST_SHA(["ShadowDenoiser moments + history"]):::history

    HIST_DEPTH -.-> HZB1_REPROJ
    HIST_DEPTH -.-> SD_TC
    HIST_DEPTH -.-> RGI_IS
    HIST_COLOR -.-> HSR_SSR
    HIST_NORM -.-> NRD_PNR
    HIST_RES -.-> RGI_TR
    HIST_REBLUR -.-> R_TS
    HIST_REF -.-> HSR_TC
    HIST_REF -.-> RD_RP
    HIST_SHA -.-> SD_TC

    CHD -.-> HIST_DEPTH
    CHT -.-> HIST_COLOR
    CHT -.-> HIST_NORM
```

## Reading guide

- **Yellow** = velocity/depth work.
- **Cyan** = base pass / G-buffer.
- **Lavender** = HZB (note there are *three independent HZBs* per frame).
- **Orange** = lighting integrators.
- **Green** = global-illumination subtree (ReSTIR GI + NRD ReBLUR).
- **Blue** = post-processing.
- **Grey** = backbuffer / debug / UI / present.
- **Dotted edges** = persistent history (previous-frame import). These are the edges that make the renderer temporal.

## Two-phase culling — why it's the spine of the frame

Looking at the DAG, notice the loop **HZB① → BP1 → HZB② → BP2**. This is the *Ubisoft two-phase pattern* that is the centrepiece of the modern GPU-driven pipeline:

1. **HZB①** — last frame's depth is *reprojected into this frame's camera* (`hzb_reprojection.hlsl::depth_reprojection`), then dilated (`depth_dilation`), then a full mip chain is built. This gives us a *conservative* HZB based on previous-frame visibility.
2. **BP1** — instance-cull and meshlet-cull every renderable against HZB①. Anything that *was visible last frame* is drawn. False positives are now visible in this frame's depth. This is most of the geometry.
3. **HZB②** — build a fresh HZB from the depth BP1 produced. Now we have an *accurate* HZB for this frame.
4. **BP2** — re-cull the *instances that BP1 rejected* against HZB②. Anything that's actually visible now but wasn't last frame (camera/object motion, disocclusions) gets drawn into the *same* G-buffer (the RPs are LOAD/LOAD, no clear).

The cost is one extra HZB pass; the benefit is that you can do GPU-driven culling against perfect occlusion with no late jobs from the CPU and no over-draw. The capture shows this round-trip taking only ~14 compute dispatches plus 10 indirect draws end-to-end.

See **[05_gpu_driven_culling.md](05_gpu_driven_culling.md)** for the implementation walkthrough.

## Three HZBs?

Yes. They differ in *purpose and format*:

| HZB | Source | Format | Purpose |
|---|---|---|---|
| 1st-phase culling | reprojected prev-frame depth | R16F | feed `Instance Culling` (FIRST_PHASE=1) |
| 2nd-phase culling | this frame's depth post-BP1 | R16F | feed `Instance Culling` again |
| Scene HZB | this frame's final depth | **RG16F (min-max)** | feed HSR's screen-space ray march; the min-max packing is what lets the SSR step over occluders robustly |

The HZB pipeline is centralised in [hierarchical_depth_buffer.cpp](../../source/renderer/hierarchical_depth_buffer.cpp); the mip chain itself is generated by FFX SPD (`external/AMD-FidelityFX-SDK/ffx_spd.h`), confirmed by the `varAU2/varAU4` / `SpdSetup` calls in the source.

Continue with **[03_mental_map.md](03_mental_map.md)** for the architecture mental map, or jump to **[10_restir_gi.md](10_restir_gi.md)** for the ReSTIR-GI deep dive (the IDE-focused system).
