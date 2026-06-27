// Educational stub: minimal GFX types used by restir_gi.{h,cpp}.
// The full engine has ~30 files defining these; we collapse them all into
// one header. All types live in the global namespace to match the engine
// (the engine uses unqualified GfxFormat, IGfxCommandList, etc.).
#pragma once

#include <cstdint>
#include "EASTL/string.h"

// ----- Formats -----
enum class GfxFormat : uint32_t
{
    Unknown,
    RGBA16F,
    RGBA32F,
    RGBA32UI,
    R32F,
    R32UI,
    R8UNORM,
    RG16F,
    RG32UI,
    R16F,
    R16UI,
    RGBA8,
    BGRA8,
};

// ----- Texture flags -----
using GfxTextureUsageFlags = uint32_t;
constexpr GfxTextureUsageFlags GfxTextureUsageUnorderedAccess = 1u << 0;
constexpr GfxTextureUsageFlags GfxTextureUsageShaderResource  = 1u << 1;

// ----- Access flags (state-machine flags) -----
using GfxAccessFlags = uint32_t;
constexpr GfxAccessFlags GfxAccessComputeUAV = 1u << 0;
constexpr GfxAccessFlags GfxAccessComputeSRV = 1u << 1;

// ----- Heap index sentinel -----
constexpr uint32_t GFX_INVALID_RESOURCE = 0xFFFFFFFFu;

// ----- Shader type -----
enum class GfxShaderType : uint32_t
{
    VS, PS, CS, GS, HS, DS, MS, AS,
    Lib,
};

// ----- Render pass type -----
enum class RenderPassType : uint32_t
{
    Graphics,
    Compute,
    AsyncCompute,
    Copy,
};

// ----- Texture desc -----
struct GfxTextureDesc
{
    uint32_t         width  = 0;
    uint32_t         height = 0;
    GfxFormat        format = GfxFormat::Unknown;
    uint32_t         mipLevels = 1;
};

// ----- Compute pipeline desc -----
struct GfxComputePipelineDesc
{
    // The real struct has cs, rootSignature, etc. — we just need the layout.
    const void* cs = nullptr;
};

// ----- HLSL-style vector types (engine uses these unqualified) -----
using uint  = std::uint32_t;
using int32 = std::int32_t;
struct uint2  { uint  x, y;        uint2() = default; uint2(uint X, uint Y) : x(X), y(Y) {} };
struct uint3  { uint  x, y, z;     uint3() = default; uint3(uint X, uint Y, uint Z) : x(X), y(Y), z(Z) {} };
struct uint4  { uint  x, y, z, w;  uint4() = default; };
struct float2 { float x, y;        float2() = default; float2(float X, float Y) : x(X), y(Y) {} float2 operator+(const float2& o) const { return {x+o.x,y+o.y}; } float2 operator-(const float2& o) const { return {x-o.x,y-o.y}; } float2 operator*(float s) const { return {x*s,y*s}; } float2 operator/(float s) const { return {x/s,y/s}; } };
struct float3 { float x, y, z;     float3() = default; float3(float X, float Y, float Z) : x(X), y(Y), z(Z) {} float3 operator+(const float3& o) const { return {x+o.x,y+o.y,z+o.z}; } float3 operator-(const float3& o) const { return {x-o.x,y-o.y,z-o.z}; } float3 operator*(float s) const { return {x*s,y*s,z*s}; } float3 operator*(const float3& o) const { return {x*o.x,y*o.y,z*o.z}; } };
struct float4 { float x, y, z, w;  float4() = default; float4(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {} };
struct int2   { int x, y;          int2() = default; int2(int X, int Y) : x(X), y(Y) {} };
struct int3   { int x, y, z;       int3() = default; };
struct int4   { int x, y, z, w;    int4() = default; };

// ----- Forward decls of all the IGfx* types restir_gi.cpp touches -----
struct IGfxResource         { virtual ~IGfxResource() = default; };
struct IGfxBuffer           : public IGfxResource {};
struct IGfxTexture          : public IGfxResource
{
    virtual GfxTextureDesc&       GetDesc()       { static GfxTextureDesc d; return d; }
    virtual const GfxTextureDesc& GetDesc() const { static GfxTextureDesc d; return d; }
};
struct IGfxShader           : public IGfxResource {};
struct IGfxPipelineState    : public IGfxResource {};
struct IGfxDescriptor       : public IGfxResource
{
    virtual uint32_t GetHeapIndex() const { return 0; }
};
struct IGfxCommandList      : public IGfxResource
{
    virtual void SetPipelineState(IGfxPipelineState*) {}
    virtual void SetComputeConstants(uint32_t /*rootIndex*/, const void* /*data*/, uint32_t /*size*/) {}
    virtual void Dispatch(uint32_t, uint32_t, uint32_t) {}
};
struct IGfxFence            : public IGfxResource {};
struct IGfxHeap             : public IGfxResource {};
struct IGfxSwapchain        : public IGfxResource {};
struct IGfxRayTracingBLAS   : public IGfxResource {};
struct IGfxRayTracingTLAS   : public IGfxResource {};
