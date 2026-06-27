// Educational stub: minimal stand-in for the engine's `shaders/importance_sampling.hlsli`.
#pragma once

float3 SampleUniformHemisphere(float2 u, float3 N)
{
    float r   = sqrt(u.x);
    float phi = 6.2831853 * u.y;
    float x = r * cos(phi);
    float y = r * sin(phi);
    float z = sqrt(max(0.0, 1.0 - u.x));
    return normalize(x * float3(1, 0, 0) + y * float3(0, 1, 0) + z * N);
}
