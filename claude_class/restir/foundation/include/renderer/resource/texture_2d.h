// Educational stub: minimal Texture2D.
#pragma once

#include "gfx/gfx.h"
#include "EASTL/string.h"
#include "EASTL/vector.h"
#include "EASTL/unique_ptr.h"

class Renderer;

class Texture2D
{
public:
    Texture2D() = default;
    Texture2D(const eastl::string& /*name*/) {}

    bool Create(uint32_t /*w*/, uint32_t /*h*/, uint32_t /*levels*/,
                GfxFormat /*fmt*/, GfxTextureUsageFlags /*flags*/)
    {
        return true;
    }

    IGfxTexture*    GetTexture() const { return m_pTexture.get(); }
    IGfxDescriptor* GetSRV()     const { return m_pSRV.get(); }
    IGfxDescriptor* GetUAV(uint32_t /*mip*/ = 0) const
    {
        if (m_UAVs.empty()) return nullptr;
        return m_UAVs[0].get();
    }

private:
    eastl::string m_name;
    eastl::unique_ptr<IGfxTexture>    m_pTexture;
    eastl::unique_ptr<IGfxDescriptor> m_pSRV;
    eastl::vector<eastl::unique_ptr<IGfxDescriptor>> m_UAVs;
};
