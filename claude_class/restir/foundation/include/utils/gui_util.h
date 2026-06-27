// Educational stub: minimal ImGui + im3d facade.
// Only the three functions restir_gi.cpp::OnGui() actually calls.
#pragma once

#include <cstdint>

namespace ImGui
{
    inline bool CollapsingHeader(const char* /*label*/, bool* /*p_open*/ = nullptr,
                                 int /*flags*/ = 0)
    { return false; }
    inline bool Checkbox(const char* /*label*/, bool* /*v*/) { return false; }
    inline bool Combo(const char* /*label*/, int* /*current_item*/,
                      const char* /*items_separated_by_zeros*/, int /*popup_max_height_in_items*/ = -1)
    { return false; }
}

namespace im3d {}
