#include "ui/panels/background_panel.h"

#include <algorithm>
#include <cmath>

namespace vs::ui {

using namespace Gdiplus;

BackgroundPanel::~BackgroundPanel() {
    ReleaseCache();
}

void BackgroundPanel::ReleaseCache() const {
    if (cacheDc_) {
        if (cacheOldBitmap_) SelectObject(cacheDc_, cacheOldBitmap_);
        if (cacheBitmap_) DeleteObject(cacheBitmap_);
        DeleteDC(cacheDc_);
    }
    cacheDc_ = nullptr;
    cacheBitmap_ = nullptr;
    cacheOldBitmap_ = nullptr;
    cacheWidth_ = 0;
    cacheHeight_ = 0;
    cacheScale_ = 0.0f;
}

void BackgroundPanel::BuildCache(const UiRenderContext& ctx) const {
    ReleaseCache();

    const float scale = std::max(0.5f, ctx.dpiScale);
    const int width = std::max(1, static_cast<int>(std::ceil(ctx.viewWidth * scale)));
    const int height = std::max(1, static_cast<int>(std::ceil(ctx.viewHeight * scale)));

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;  // top-down DIB
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(nullptr);
    cacheDc_ = CreateCompatibleDC(screen);
    void* bits = nullptr;
    cacheBitmap_ = CreateDIBSection(cacheDc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    cacheOldBitmap_ = SelectObject(cacheDc_, cacheBitmap_);
    cacheWidth_ = width;
    cacheHeight_ = height;
    cacheScale_ = scale;

    {
        Graphics bg(cacheDc_);
        bg.SetSmoothingMode(SmoothingModeAntiAlias);
        bg.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        bg.SetPageUnit(UnitPixel);
        bg.ScaleTransform(scale, scale);

        const float w = ctx.viewWidth;
        const float h = ctx.viewHeight;
        LinearGradientBrush base(PointF(0.0f, 0.0f), PointF(w * 0.25f, h), Rgb(pal::BgTop), Rgb(pal::BgBottom));
        bg.FillRectangle(&base, RectF(0.0f, 0.0f, w, h));

        auto glow = [&bg](float cx, float cy, float rx, float ry, const Color& center) {
            GraphicsPath path;
            path.AddEllipse(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
            PathGradientBrush brush(&path);
            brush.SetCenterColor(center);
            Color surround[1] = {WithAlpha(center, 0)};
            int count = 1;
            brush.SetSurroundColors(surround, &count);
            bg.FillPath(&brush, &path);
        };
        glow(w * 0.18f, -70.0f, w * 0.42f, 290.0f, Color(46, 86, 128, 255));
        glow(w * 0.88f, 40.0f, 420.0f, 300.0f, Color(30, 133, 98, 235));
        glow(w * 0.52f, h + 120.0f, 560.0f, 280.0f, Color(26, 66, 132, 255));
    }
}

void BackgroundPanel::Render(const UiRenderContext& ctx) const {
    const float scale = std::max(0.5f, ctx.dpiScale);
    const int physW = std::max(1, static_cast<int>(std::ceil(ctx.viewWidth * scale)));
    const int physH = std::max(1, static_cast<int>(std::ceil(ctx.viewHeight * scale)));

    const bool sizeMatches = cacheDc_ && cacheWidth_ == physW && cacheHeight_ == physH &&
                             std::fabs(cacheScale_ - scale) < 0.001f;
    if (!sizeMatches && !ctx.liveResizing) {
        BuildCache(ctx);
    }

    HDC target = ctx.g.GetHDC();
    if (target) {
        if (cacheDc_ && cacheWidth_ == physW && cacheHeight_ == physH) {
            // 1:1 BitBlt: no resampling, no alpha blending.
            BitBlt(target, 0, 0, physW, physH, cacheDc_, 0, 0, SRCCOPY);
        } else if (cacheDc_) {
            // During live resizing stretch the previous cache; it is rebuilt at
            // the exact size once the drag ends.
            SetStretchBltMode(target, COLORONCOLOR);
            StretchBlt(target, 0, 0, physW, physH, cacheDc_, 0, 0, cacheWidth_, cacheHeight_, SRCCOPY);
        } else {
            RECT all{0, 0, physW, physH};
            HBRUSH brush = CreateSolidBrush(RGB(10, 15, 29));
            FillRect(target, &all, brush);
            DeleteObject(brush);
        }
        ctx.g.ReleaseHDC(target);
    }
}

}  // namespace vs::ui
