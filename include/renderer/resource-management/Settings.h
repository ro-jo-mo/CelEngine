#pragma once
#include "ecs/Resource.h"
#include "ui/DebugUi.h"

#include <cstdint>
#include <unordered_map>

namespace Cel::Renderer {

// Stores basic variables used in rendering.
struct RenderSettings
{
    // Must match DebugView in shaders/debug/debug_view.slang
    enum class DebugView : uint32_t
    {
        Off,
        Albedo,
        Normals,
        Roughness,
        Metallic,
        Depth
    };

    DebugView view = DebugView::Off;
};

void
render_settings_ui(Resource<Ui::DebugUi>& ui,
                   Resource<RenderSettings>& settings);

}