// Educational stub: minimal stand-in for the engine's `shaders/common.hlsli`.
// The real header pulls in SceneCB, GetWorldPosition, DecodeNormal16x2, Luminance, etc.
// We only declare what the per-class HLSL files reference.
#pragma once

// ----- Scene constant buffer (subset of the engine's SceneCB) -----
cbuffer SceneCB : register(b2)
{
    float4x4 mtxViewProjection;
    float4x4 mtxPrevViewProjection;
    float4x4 mtxPrevViewProjectionInverse;
    uint     frameIndex;
    uint     halfRenderSize_xy_packed;
    uint     bilinearClampSampler;
    uint     pointClampSampler;
    uint     prevSceneDepthSRV;
    uint     skyCubeTexture;
    float2   rcpRenderSize;
    uint2    renderSize;
    float3   lightDir;
    float3   lightColor;
};

#define INVALID_RESOURCE_INDEX 0xFFFFFFFFu

// ----- Math / utility stubs (what the per-class HLSL actually uses) -----
float Luminance(float3 c)            { return dot(c, float3(0.2126, 0.7152, 0.0722)); }
float square(float x)                { return x * x; }
float3 DefaultBRDF(float3, float3, float3, float3, float3, float r) { return float3(1, 1, 1) * (1.0 - r) / 3.14159; }

float3 GetWorldPosition(uint2 pixel, float depth)
{
    // NDC -> world. Real engine uses mtxViewProjectionInverse.
    return float3(pixel, depth);
}

float GetLinearDepth(float d)       { return d; }
float GetLinearDepth(float3 v)       { return v.z; }

float2 GetScreenUV(uint2 pixel, float2 rcpSize) { return (float2(pixel) + 0.5) * rcpSize; }
float2 GetScreenUV(float3 ndc)                   { return ndc.xy * 0.5 + 0.5; }
float3 GetNdcPosition(float4 clip)               { return clip.xyz / clip.w; }

float3 DecodeNormal16x2(uint packed)              { return float3(0, 0, 1); }
float3 DecodeNormal(uint3 packed)                { return float3(0, 0, 1); }
uint   EncodeNormal16x2(float3 n)                 { return 0u; }

float2 GetVec2STBN(uint2 pixel, uint frame)      { return frac(float2(pixel) * 0.7548776 + float2(frame) * 0.5693); }
