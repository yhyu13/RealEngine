// Educational stub: minimal render_graph.h.
// The real one is ~100+ lines with templates, builders, DAG, and resources.
// We collapse it to what restir_gi.cpp actually uses.
#pragma once

#include <cstdint>
#include "gfx/gfx.h"
#include "EASTL/vector.h"
#include "EASTL/string.h"

class RenderGraph;
class RenderGraphPassBase;
class Renderer;
class RGTexture;
class RGBuffer;
template <typename T> class RenderGraphPass;

// ----- Handle (opaque resource ref inside the graph) -----
struct RGHandle
{
    uint32_t index = 0xFFFFFFFFu;
    bool IsValid() const { return index != 0xFFFFFFFFu; }
    bool operator==(const RGHandle& o) const { return index == o.index; }
    bool operator==(const RGHandle* p) const { return p != nullptr && index == p->index; }
    bool operator!=(const RGHandle& o) const { return index != o.index; }
};

// ----- Render-graph resource (texture / buffer) -----
class RGTexture
{
public:
    struct Desc
    {
        uint32_t  width  = 0;
        uint32_t  height = 0;
        GfxFormat format = GfxFormat::Unknown;
    };
    IGfxDescriptor* GetSRV() const { return m_pSRV; }
    IGfxDescriptor* GetUAV(uint32_t /*mip*/ = 0) const { return m_pUAV; }
    Desc& GetDesc() { return m_desc; }
    const Desc& GetDesc() const { return m_desc; }
    void SetSRV(IGfxDescriptor* p) { m_pSRV = p; }
    void SetUAV(IGfxDescriptor* p) { m_pUAV = p; }
private:
    Desc m_desc;
    IGfxDescriptor* m_pSRV = nullptr;
    IGfxDescriptor* m_pUAV = nullptr;
};

class RGBuffer
{
public:
    struct Desc { uint64_t size = 0; };
    IGfxDescriptor* GetSRV() const { return nullptr; }
    IGfxDescriptor* GetUAV() const { return nullptr; }
};

// ----- Builder passed to Setup lambdas -----
class RGBuilder
{
public:
    RGHandle Read(const RGHandle& h) { return h; }
    RGHandle Write(const RGHandle& h) { return h; }
    RGHandle Write(IGfxTexture*, GfxAccessFlags = 0) { return RGHandle{0}; }
    RGHandle Write(IGfxBuffer*,  GfxAccessFlags = 0) { return RGHandle{0}; }
    RGHandle Import(IGfxTexture* pTex, GfxAccessFlags) { return RGHandle{reinterpret_cast<uintptr_t>(pTex) & 0xFFFFFFFFu}; }
    RGHandle Import(IGfxBuffer*  pBuf, GfxAccessFlags) { return RGHandle{reinterpret_cast<uintptr_t>(pBuf) & 0xFFFFFFFFu}; }

    // Engine signature: Create<RGTexture>(desc, "name") — desc is by value/ref.
    template <typename T>
    RGHandle Create(const typename T::Desc& /*desc*/, const eastl::string& /*name*/ = eastl::string())
    {
        return RGHandle{1};
    }
};

// ----- Render-graph pass (what AddPass returns) -----
// Inherits publicly from Data so the engine's `pass->output` syntax works.
template <typename Data>
class RenderGraphPass : public Data
{
public:
    // The real class stores a back-pointer; we just need layout.
};

// ----- Render-graph facade -----
class RenderGraph
{
public:
    RenderGraph(Renderer* pRenderer) : m_pRenderer(pRenderer) {}

    template <typename Data, typename Setup, typename Exec>
    RenderGraphPass<Data>* AddPass(const eastl::string& /*name*/, RenderPassType /*type*/,
                                   const Setup& /*setup*/, const Exec& /*exec*/)
    {
        auto* p = new RenderGraphPass<Data>();
        return p;
    }

    RGTexture* GetTexture(const RGHandle& /*h*/) { static RGTexture t; return &t; }
    RGBuffer*  GetBuffer (const RGHandle& /*h*/) { return nullptr; }

    void BeginEvent(const eastl::string& /*name*/) {}
    void EndEvent() {}
    void Clear() {}
    void Compile() {}
    void Execute(Renderer*, IGfxCommandList*, IGfxCommandList*) {}

    void Present(const RGHandle&, GfxAccessFlags) {}

private:
    Renderer* m_pRenderer;
};

// ----- Macros and helpers used by restir_gi.cpp -----
#define RENDER_GRAPH_EVENT(graph, name) do { (graph)->BeginEvent(name); } while(0)

inline uint32_t DivideRoudingUp(uint32_t a, uint32_t b) { return (a + b - 1) / b; }
