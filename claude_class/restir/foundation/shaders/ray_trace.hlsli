// Educational stub: minimal stand-in for the engine's `shaders/ray_trace.hlsli`.
// The real header wraps inline RayQuery for DX12 / Metal-Vulkan ray tracing.
#pragma once

struct RayDesc
{
    float3 Origin;
    float3 Direction;
    float  TMin;
    float  TMax;
};

namespace rt
{
    struct RayCone
    {
        float width;
        static RayCone FromGBuffer(float linearDepth) { RayCone c; c.width = 0.0; return c; }
        void Propagate(float spread, float t) { width += spread * t; }
    };

    struct HitInfo
    {
        float3 position;
        float3 normal;
        float  rayT;
    };

    struct MaterialData
    {
        float3 worldNormal;
        float3 diffuse;
        float3 specular;
        float3 emissive;
        float  roughness;
    };

    bool TraceRay(RayDesc ray, out HitInfo hit)
    {
        // Educational: always miss. The per-class HLSL doesn't actually need
        // a real hit — it just needs the call site to typecheck. The sh.hlsli
        // in this directory is the visible stub.
        hit = (HitInfo)0;
        return false;
    }

    bool TraceVisibilityRay(RayDesc ray)
    {
        // Educational: pretend visible. Per-class HLSL doesn't execute.
        return true;
    }

    MaterialData GetMaterial(RayDesc ray, HitInfo hit, RayCone cone)
    {
        MaterialData m;
        m.worldNormal = float3(0, 1, 0);
        m.diffuse     = float3(0.8, 0.8, 0.8);
        m.specular    = float3(0.0, 0.0, 0.0);
        m.emissive    = float3(0.0, 0.0, 0.0);
        m.roughness   = 0.5;
        return m;
    }
}
