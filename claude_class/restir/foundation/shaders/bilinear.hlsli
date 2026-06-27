// Educational stub: minimal stand-in for the engine's `shaders/bilinear.hlsli`.
// The real header defines GetBilinearFilter, GetBilinearCustomWeights, ApplyBilinearCustomWeights, etc.
#pragma once

struct Bilinear
{
    float2 origin;   // floor(uv * halfRenderSize)
    float4 weights;  // 4 bilinear weights
};

Bilinear GetBilinearFilter(float2 uv, uint2 halfRenderSize)
{
    Bilinear b;
    b.origin = floor(uv * halfRenderSize);
    float2 f = frac(uv * halfRenderSize);
    b.weights = float4(1.0 - f.x, f.x, 1.0 - f.y, f.y); // [w00, w10, w01, w11]
    return b;
}

float4 GetBilinearCustomWeights(Bilinear b, float4 custom)
{
    return b.weights * custom;
}

float ApplyBilinearCustomWeights(float a, float b1, float c, float d, float4 w)
{
    return a * w.x + b1 * w.y + c * w.z + d * w.w;
}

float4 ApplyBilinearCustomWeights(float4 a, float4 b, float4 c, float4 d, float4 w)
{
    return a * w.x + b * w.y + c * w.z + d * w.w;
}

// SH type for the resolve pass (Custom denoiser path).
struct SH
{
    float3 sh0;
    float3 sh1_x;
    float3 sh1_y;
    float3 sh1_z;

    void Project(float3 radiance, float3 dir)
    {
        const float k = 0.28209479; // 1 / (2*sqrt(pi))
        sh0 = radiance * k;
        sh1_x = radiance * dir.x * (0.488603 * k);
        sh1_y = radiance * dir.y * (0.488603 * k);
        sh1_z = radiance * dir.z * (0.488603 * k);
    }
};

SH ApplyBilinearCustomWeights(SH a, SH b, SH c, SH d, float4 w)
{
    SH r;
    r.sh0   = a.sh0   * w.x + b.sh0   * w.y + c.sh0   * w.z + d.sh0   * w.w;
    r.sh1_x = a.sh1_x * w.x + b.sh1_x * w.y + c.sh1_x * w.z + d.sh1_x * w.w;
    r.sh1_y = a.sh1_y * w.x + b.sh1_y * w.y + c.sh1_y * w.z + d.sh1_y * w.w;
    r.sh1_z = a.sh1_z * w.x + b.sh1_z * w.y + c.sh1_z * w.z + d.sh1_z * w.w;
    return r;
}

uint4 PackSH(SH s)
{
    // Educational: pack as raw floats -> uint4. Real engine uses fixed-point packing.
    uint4 r;
    r.x = asuint(s.sh0.x);  r.y = asuint(s.sh0.y);  r.z = asuint(s.sh0.z);  r.w = asuint(s.sh1_x.x);
    return r;
}
