#pragma once

#include "../../core/Running.h"
#include "RenderTypes.h"
#include "ecs/System.h"

#include <SDL3/SDL.h>
#include <vulkan/vulkan_core.h>

namespace Cel::Renderer {

struct Window
{
    static constexpr int DEFAULT_WINDOW_WIDTH = 1600;
    static constexpr int DEFAULT_WINDOW_HEIGHT = 900;

    Window();

    // The current drawable size of the window in pixels. This may differ from
    // the window size on high DPI displays. Zero while minimised on some
    // platforms
    [[nodiscard]] VkExtent2D get_pixel_extent() const;

    SDL_Window* window;

    bool resized = false;
    bool minimized = false;
    struct CursorState
    {
        enum GrabMode
        {
            Off,
            Confined,
            Locked
        };
        GrabMode grabMode = Off;
        bool isVisible = true;

        bool operator==(const CursorState&) const = default;
    };

    // Requested cursor state. Applied to the SDL window by apply_cursor_state
    CursorState cursorState;

    // The state last applied to SDL, so it's only touched on change
    CursorState appliedCursorState;
};

// Pushes Window::cursorState to SDL if it has changed. Locked uses SDL relative
// mouse mode (cursor hidden, unbounded deltas), Confined grabs the mouse to
// the window
void
apply_cursor_state(Resource<Window>& window);

void
set_render_extent(Resource<RenderExtent>& renderExtent,
                  Resource<Swapchain>& swapchain);
}
