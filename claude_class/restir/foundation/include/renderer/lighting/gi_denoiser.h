// Educational stub: minimal GIDenoiser (Custom path).
#pragma once

#include "../render_graph.h"
#include "../resource/texture_2d.h"
#include "EASTL/unique_ptr.h"

class Renderer;

class GIDenoiser
{
public:
    GIDenoiser(Renderer* pRenderer) : m_pRenderer(pRenderer) {}

    void ImportHistoryTextures(RenderGraph* /*rg*/, uint32_t /*w*/, uint32_t /*h*/) {}
    RGHandle AddPass(RenderGraph* /*rg*/, RGHandle /*radianceSH*/, RGHandle /*variance*/,
                     RGHandle /*depth*/, RGHandle /*linearDepth*/, RGHandle /*normal*/,
                     RGHandle /*velocity*/, uint32_t /*w*/, uint32_t /*h*/)
    { return RGHandle{0}; }

    RGHandle GetHistoryIrradiance() const { return RGHandle{0}; }
    IGfxDescriptor* GetHistoryIrradianceSRV() const { return nullptr; }
    void InvalidateHistory() {}

private:
    Renderer* m_pRenderer;
    RGHandle m_historyIrradiance;
    eastl::unique_ptr<Texture2D> m_pHistoryIrradiance;
};
