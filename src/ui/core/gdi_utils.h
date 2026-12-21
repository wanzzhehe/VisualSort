#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include <windows.h>
#include <objidl.h>

namespace Gdiplus {
using std::max;
using std::min;
}
#include <gdiplus.h>

#include "common/text_util.h"

namespace vs {

std::wstring FormatCount(long long value);

inline Gdiplus::Color Rgb(unsigned rgb, unsigned char alpha = 255) {
    return Gdiplus::Color(alpha, static_cast<unsigned char>((rgb >> 16) & 0xFF),
                          static_cast<unsigned char>((rgb >> 8) & 0xFF),
                          static_cast<unsigned char>(rgb & 0xFF));
}
inline Gdiplus::Color WithAlpha(const Gdiplus::Color& c, unsigned char alpha) {
    return Gdiplus::Color(alpha, c.GetR(), c.GetG(), c.GetB());
}
Gdiplus::Color Mix(const Gdiplus::Color& a, const Gdiplus::Color& b, float t);
Gdiplus::Color Lighten(const Gdiplus::Color& c, float amount);
Gdiplus::Color Darken(const Gdiplus::Color& c, float amount);

void BuildRoundedRectPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rect, float radius);
void FillRoundedRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                     const Gdiplus::Color& color);
void FillRoundedRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                     Gdiplus::Brush& brush);
void DrawRoundedRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                     const Gdiplus::Color& color, float width = 1.0f);
void FillCircle(Gdiplus::Graphics& g, float cx, float cy, float radius, const Gdiplus::Color& color);
void DrawLine(Gdiplus::Graphics& g, float x1, float y1, float x2, float y2,
              const Gdiplus::Color& color, float width = 1.0f);

// Copies a 32-bit PARGB bitmap of the given pixel size into a top-down DIB
// section selected into a memory DC (ready for BitBlt / AlphaBlend with
// premultiplied alpha). Returns false when the GDI objects could not be
// created; the output handles stay null in that case.
bool CreatePremultipliedDib(Gdiplus::Bitmap& source, int width, int height, HDC& outDc,
                            HBITMAP& outBitmap, HGDIOBJ& outOldBitmap);

Gdiplus::SizeF MeasureText(Gdiplus::Graphics& g, const std::wstring& text,
                           const Gdiplus::Font& font);
float MeasureTextWidth(Gdiplus::Graphics& g, const std::wstring& text,
                       const Gdiplus::Font& font);

// Draws text inside `rect` with optional horizontal / vertical alignment.
void DrawTextInRect(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
              const Gdiplus::RectF& rect, const Gdiplus::Color& color,
              Gdiplus::StringAlignment hAlign = Gdiplus::StringAlignmentNear,
              Gdiplus::StringAlignment vAlign = Gdiplus::StringAlignmentCenter,
              bool ellipsis = false);

// Exact, padding-free drawing at a top-left position (used for code editor & measurements).
void DrawTextExact(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
                   float x, float y, const Gdiplus::Color& color);

// Pixel-exact centering around (centerX, centerY), avoiding the hidden padding /
// line-leading offsets of DrawString's centered StringAlignment modes. Use this
// for button labels, tabs and other controls that need true optical centering.
void DrawTextCentered(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
                      float centerX, float centerY, const Gdiplus::Color& color);

// Word/character wrapping that handles mixed CJK + ASCII text. Returns at most maxLines;
// the last line receives an ellipsis when content is truncated.
std::vector<std::wstring> WrapText(Gdiplus::Graphics& g, const std::wstring& text,
                                   const Gdiplus::Font& font, float maxWidth, int maxLines);

}  // namespace vs
