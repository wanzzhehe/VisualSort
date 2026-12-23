#pragma once

#include <memory>
#include <vector>

#include <windows.h>

#include "ui/core/chart_primitives.h"

namespace vs::ui {

// Off-screen Vulkan renderer for the chart panel's 2D primitives.
//
// The renderer is intentionally window-system agnostic: it renders into an
// internal VkImage (transparent clear), copies the result to a CPU-readable
// staging buffer and alpha-blends the premultiplied BGRA pixels onto a GDI
// device context with AlphaBlend. This keeps the rest of the GDI+ UI intact
// while moving the animation-heavy bar drawing (rounded corners, anti-aliased
// fractional bar tops, highlight markers) onto the GPU in a single instanced
// draw call.
//
// vulkan-1.dll is loaded dynamically (no link-time dependency). When the
// loader, a suitable device or any pipeline resource is unavailable,
// Initialize() / Render() return false and the chart panel falls back to its
// GDI+ backend.
class VulkanChartRenderer {
public:
    VulkanChartRenderer();
    ~VulkanChartRenderer();
    VulkanChartRenderer(const VulkanChartRenderer&) = delete;
    VulkanChartRenderer& operator=(const VulkanChartRenderer&) = delete;

    // Idempotent: initializes the Vulkan device and static pipeline resources.
    bool Initialize();
    bool Available() const;
    bool Failed() const { return failed_; }
    const char* AdapterName() const { return adapterName_; }

    // Renders `primitives` into an off-screen target of width x height pixels
    // (card-local pixel coordinates) and alpha-blends the result onto targetDc
    // at physical pixel position (destX, destY).
    bool Render(const std::vector<ChartPrimitive>& primitives, int width, int height, HDC targetDc,
                int destX, int destY);

private:
    struct Impl;

    bool InitializeImpl();
    void ReleaseTarget();
    void ReleaseInstanceBuffer();
    void Shutdown();

    std::unique_ptr<Impl> impl_;
    bool initialized_ = false;
    bool available_ = false;
    bool failed_ = false;
    const char* adapterName_ = nullptr;
};

}  // namespace vs::ui
