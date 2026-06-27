# ReSTIR GI — Class 3: Stage 1 — Initial Sampling

## Goal

After ~1 hour, you should be able to **read `initial_sampling.hlsl` top-to-bottom**, explain each of its 6 numbered steps, and predict what the output textures contain.

## Files to read (in order)

1. `minimal_src/shaders/initial_sampling.hlsl` — the entire stage in one file.
2. `reference_10_restir_gi.md` — section "Stage 1 — initial sampling".
3. `minimal_src/restir_gi.h` — the C++ wrapper that dispatches this stage.

## What this stage does

For every half-res pixel, **shoot 1 hemisphere ray** and return the radiance you would see at the first hit. The result becomes the "candidate" that the temporal stage will try to merge with last frame's reservoir.

```mermaid
flowchart TD
    A[Read half-res depth/normal] --> B{Dead pixel?}
    B -- yes --> Z[Write 0 and return]
    B -- no --> C[Pick uniform-hemisphere dir<br/>via STBN noise]
    C --> D[Trace primary ray via rt::TraceRay]
    D -- miss --> S[Sample sky cube]
    D -- hit --> E[Trace shadow ray toward sun]
    E --> F[Compute direct + 2nd-bounce]
    F --> G[Write radiance + ray dir]
    S --> G
```

## The 6 numbered steps

```hlsl
// 1) Read half-res G-buffer
float  depth = asfloat(halfDepthNormalTexture[id].x);
float3 N     = DecodeNormal16x2(halfDepthNormalTexture[id].y);
if (depth == 0.0) { ...zero; return; }

// 2) Pick a uniform-hemisphere direction
float3 worldPos  = GetWorldPosition(FullScreenPosition(id), depth);
float2 random    = GetVec2STBN(id, SceneCB.frameIndex);   // STBN = spatio-temporal blue noise
float3 direction = SampleUniformHemisphere(random, N);
float  pdf       = 1.0 / (2.0 * M_PI);

// 3) Trace primary indirect ray (inline RayQuery via rt::TraceRay)
rt::RayCone cone = rt::RayCone::FromGBuffer(GetLinearDepth(depth));
if (rt::TraceRay(ray, hitInfo)) {
    cone.Propagate(0.03, hitInfo.rayT);
    rt::MaterialData material = rt::GetMaterial(ray, hitInfo, cone);

    // 4) Shadow ray toward the sun
    float visibility = rt::TraceVisibilityRay(sunRay) ? 1.0 : 0.0;
    float roughness  = lerp(material.roughness, 1.0, 0.5);   // reduce fireflies
    float3 brdf = DefaultBRDF(SceneCB.lightDir, -direction,
                               material.worldNormal,
                               material.diffuse, material.specular, roughness);
    float3 direct = brdf * visibility * SceneCB.lightColor
                    * saturate(dot(material.worldNormal, SceneCB.lightDir));

    // 5) Approximate the second bounce via "history irradiance"
    float3 indirect = GetIndirectDiffuseLighting(hitInfo.position, material);

    radiance = material.emissive + direct + indirect;
} else {
    // 6) Sky on miss
    radiance = skyCube.SampleLevel(linearSampler, direction, 0).xyz;
}

outputRadianceUAV[id] = float4(radiance, hitInfo.rayT);
outputRayDirectionUAV[id] = EncodeNormal16x2(direction);
```

## 中文口诀

> 一束半球随机光，
> 蓝噪稳定时空强。
> 一击见光加二跳，
> 出射成仓待时空。

## Notable design choices

- **STBN noise** keyed by `(pixel, frameIndex)` — the standard way to make 1-spp results denoiseable.
- **Uniform-hemisphere sampling** rather than cosine-weighted — matches the original ReSTIR-GI paper's formulation; the target function then carries the cosine.
- **Reduce-fireflies roughness clamp** `lerp(roughness, 1.0, 0.5)` — common trick when only one sample per pixel can hit a near-mirror.
- **Second-bounce approximation** via the previous-frame irradiance texture. `GetIndirectDiffuseLighting` reprojects the hit point into the previous frame's camera, samples the *denoised resolved output* from ReBLUR, and multiplies by the hit material's diffuse albedo. This is the engine's "infinite bounces for free" trick. If reprojection fails (disocclusion, off-screen, depth mismatch), it falls back to zero with a `//todo: maybe some kind of world radiance cache` comment.
- The pass can opt into **async compute** when `IsAsyncComputeEnabled()` returns true. In normal captures it runs on the direct queue.

## Outputs

Two half-res textures:

| Output | Format | Contents |
|---|---|---|
| `outputRadiance` | `RGBA16F` | `xyz = radiance`, `w = hitT` |
| `outputRayDirection` | `R32UI` | octahedral-encoded 16-bit direction |

## Exercise (15 min)

1. In the shader, find where the `pdf` is set. Why is the engine allowed to *not divide by `pdf`* in the temporal stage?
2. What does `GetIndirectDiffuseLighting` return when the reproject lands off-screen? Why is that OK for a real-time denoiser pipeline?
3. Why does the engine halve the resolution of this stage? *(hint: bandwidth + ray count)*

## Mental check

- [ ] I can list the 6 numbered steps from memory.
- [ ] I can explain why uniform hemisphere (not cosine-weighted) is used.
- [ ] I can name the two output textures and their formats.
- [ ] I know what `GetIndirectDiffuseLighting` is approximating and why it is OK to fail.

## Read on

→ `04_temporal_resampling.md` — merging the candidate with last frame's reservoir.
