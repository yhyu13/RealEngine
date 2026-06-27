// Educational stub: minimal Renderer class — only the methods restir_gi.cpp calls.
#pragma once

#include "gfx/gfx.h"
#include "EASTL/string.h"
#include "EASTL/vector.h"
#include "EASTL/unique_ptr.h"

class Texture2D;
class RenderGraph;
class ShaderMacro;

class Renderer
{
public:
    // Shaders / PSOs
    IGfxShader* GetShader(const eastl::string& /*path*/,
                          const eastl::string& /*entry*/,
                          GfxShaderType /*type*/,
                          const eastl::vector<eastl::string>& /*defines*/ = {})
    {
        static IGfxShader s; return &s;
    }

    IGfxPipelineState* GetPipelineState(const GfxComputePipelineDesc& /*desc*/,
                                         const eastl::string& /*name*/)
    {
        static IGfxPipelineState p; return &p;
    }

    // Textures
    Texture2D* CreateTexture2D(uint32_t /*w*/, uint32_t /*h*/, uint32_t /*levels*/,
                              GfxFormat /*fmt*/, GfxTextureUsageFlags /*flags*/,
                              const char* /*name*/)
    {
        // Educational: return a fresh allocation so that restir_gi.cpp's
        // 8 unique_ptr resets are independent. A static 't' would alias
        // all 8 .reset()s to the same address and trigger a double-free
        // heap corruption when the unique_ptrs destruct at exit.
        return new Texture2D("edu");
    }

    // Render graph
    RGHandle GetPrevSceneDepthHandle() const { return RGHandle{0}; }

    // Async compute toggle
    bool IsAsyncComputeEnabled() const { return false; }
};
