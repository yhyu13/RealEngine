// Educational stub: minimal stand-in for the engine's `shaders/random.hlsli`.
#pragma once

struct PRNG
{
    uint  state;
    static PRNG Create(uint2 pixel, uint2 halfScreenSize)
    {
        PRNG p;
        p.state = pixel.x * 1973u + pixel.y * 9277u + halfScreenSize.x * 26699u;
        return p;
    }
    float RandomFloat()
    {
        state = state * 1664525u + 1013904223u;
        return float(state & 0x00FFFFFFu) / float(0x01000000u);
    }
    float2 RandomFloat2()
    {
        return float2(RandomFloat(), RandomFloat());
    }
};
