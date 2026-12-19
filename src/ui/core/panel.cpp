#include "ui/core/panel.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace vs::ui {

using namespace Gdiplus;

namespace {
constexpr float kShadowPad = 8.0f;  // logical px reserved around the card for its soft shadow
}  // namespace

Panel::~Panel() {
    ReleaseCache();
}

void Panel::ReleaseCache() const {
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

void Panel::EnsureCache(const UiRenderContext& ctx) const {
    const float scale = std::max(0.5f, ctx.dpiScale);
    const int pixelW = std::max(1, static_cast<int>(std::lround((bounds_.Width + 2.0f * kShadowPad) * scale)));
    const int pixelH = std::max(1, static_cast<int>(std::lround((bounds_.Height + 2.0f * kShadowPad) * scale)));
    if (cacheDc_ && cacheWidth_ == pixelW && cacheHeight_ == pixelH && std::fabs(cacheScale_ - scale) < 0.001f) {
        return;
    }
    ReleaseCache();

    // Render the card chrome with GDI+ into a PARGB bitmap so translucent
    // shadows and antialiased corners keep proper alpha.
    Bitmap chrome(pixelW, pixelH, PixelFormat32bppPARGB);
    {
        Graphics cg(&chrome);
        cg.Clear(Color(0, 0, 0, 0));
        cg.SetSmoothingMode(SmoothingModeAntiAlias);
        cg.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        cg.SetPageUnit(UnitPixel);
        cg.ScaleTransform(scale, scale);

        const RectF r(kShadowPad, kShadowPad, bounds_.Width, bounds_.Height);
        FillRoundedRect(cg, RectF(r.X + 1.0f, r.Y + 5.0f, r.Width - 2.0f, r.Height), 15.0f, Color(20, 0, 0, 0));
        FillRoundedRect(cg, RectF(r.X + 0.5f, r.Y + 2.0f, r.Width - 1.0f, r.Height), 15.0f, Color(18, 0, 0, 0));
        LinearGradientBrush body(PointF(r.X, r.Y), PointF(r.X, r.Y + r.Height), Rgb(pal::CardTop),
                                 Rgb(pal::CardBottom));
        FillRoundedRect(cg, r, 14.0f, body);
        DrawRoundedRect(cg, r, 14.0f, Rgb(pal::CardBorder), 1.0f);
    }

    // Copy the premultiplied pixels into a top-down DIB that GDI AlphaBlend can use.
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = pixelW;
    info.bmiHeader.biHeight = -pixelH;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(nullptr);
    cacheDc_ = CreateCompatibleDC(screen);
    void* bits = nullptr;
    cacheBitmap_ = CreateDIBSection(cacheDc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    cacheOldBitmap_ = SelectObject(cacheDc_, cacheBitmap_);
    cacheWidth_ = pixelW;
    cacheHeight_ = pixelH;
    cacheScale_ = scale;

    if (bits) {
        BitmapData data{};
        Rect lockRect(0, 0, pixelW, pixelH);
        if (chrome.LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppPARGB, &data) == Ok) {
            const int dstStride = pixelW * 4;
            for (int y = 0; y < pixelH; ++y) {
                std::memcpy(static_cast<unsigned char*>(bits) + static_cast<std::size_t>(y) * dstStride,
                            static_cast<const unsigned char*>(data.Scan0) +
                                static_cast<std::size_t>(y) * static_cast<std::size_t>(data.Stride),
                            static_cast<std::size_t>(dstStride));
            }
            chrome.UnlockBits(&data);
        } else {
            std::memset(bits, 0, static_cast<std::size_t>(pixelW) * static_cast<std::size_t>(pixelH) * 4);
        }
    }
}

void Panel::Render(const UiRenderContext& ctx) const {
    const float scale = std::max(0.5f, ctx.dpiScale);

    if (ctx.liveResizing) {
        // Keep window resizing fluid: use a plain GDI rectangle for the card
        // while the user is dragging; the full rounded cache is rebuilt at the
        // final size once the drag ends.
        HDC target = ctx.g.GetHDC();
        if (target) {
            RECT r{static_cast<LONG>(std::lround(bounds_.X * scale)),
                   static_cast<LONG>(std::lround(bounds_.Y * scale)),
                   static_cast<LONG>(std::lround(bounds_.GetRight() * scale)),
                   static_cast<LONG>(std::lround(bounds_.GetBottom() * scale))};
            HBRUSH fill = CreateSolidBrush(RGB(17, 27, 46));
            FillRect(target, &r, fill);
            DeleteObject(fill);
            HBRUSH border = CreateSolidBrush(RGB(34, 49, 77));
            FrameRect(target, &r, border);
            DeleteObject(border);
            ctx.g.ReleaseHDC(target);
        }
        RenderContent(ctx);
        return;
    }

    EnsureCache(ctx);
    if (cacheDc_) {
        HDC target = ctx.g.GetHDC();
        if (target) {
            const int dx = static_cast<int>(std::lround((bounds_.X - kShadowPad) * scale));
            const int dy = static_cast<int>(std::lround((bounds_.Y - kShadowPad) * scale));
            BLENDFUNCTION blend{};
            blend.BlendOp = AC_SRC_OVER;
            blend.SourceConstantAlpha = 255;
            blend.AlphaFormat = AC_SRC_ALPHA;
            AlphaBlend(target, dx, dy, cacheWidth_, cacheHeight_, cacheDc_, 0, 0, cacheWidth_, cacheHeight_, blend);
            ctx.g.ReleaseHDC(target);
        }
    }
    RenderContent(ctx);
}

}  // namespace vs::ui
