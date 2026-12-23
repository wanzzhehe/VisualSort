#pragma once

#include <cstdint>

namespace vs::ui {

// 2D chart primitive consumed by both render backends (Vulkan offscreen
// renderer and the GDI+ fallback). Coordinates are card-local physical pixels
// with the origin at the card's top-left corner and y pointing down.
struct ChartPrimitive {
    enum class Shape : std::uint32_t {
        RoundedRect = 0,
        TriangleDown = 1,
    };

    Shape shape = Shape::RoundedRect;
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    // Top / bottom corner radius in pixels (RoundedRect only).
    float radiusTop = 0.0f;
    float radiusBottom = 0.0f;
    // Optional highlight band measured from the top edge, in pixels (0 = none).
    float capHeight = 0.0f;
    // Straight (non-premultiplied) RGBA in 0..1.
    float color[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float capColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};

}  // namespace vs::ui
