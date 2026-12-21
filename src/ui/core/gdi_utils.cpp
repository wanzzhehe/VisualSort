#include "ui/core/gdi_utils.h"

#include <cmath>
#include <cstring>
#include <cwctype>

namespace vs {

std::wstring FormatCount(long long value) {
    const bool negative = value < 0;
    unsigned long long magnitude = negative ? static_cast<unsigned long long>(-(value + 1)) + 1ULL
                                            : static_cast<unsigned long long>(value);
    std::wstring digits = std::to_wstring(magnitude);
    std::wstring grouped;
    const int n = static_cast<int>(digits.size());
    for (int i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) grouped.push_back(L',');
        grouped.push_back(digits[static_cast<std::size_t>(i)]);
    }
    return negative ? L"-" + grouped : grouped;
}

Gdiplus::Color Mix(const Gdiplus::Color& a, const Gdiplus::Color& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto mixChannel = [t](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(std::lround(x + (y - x) * t));
    };
    return Gdiplus::Color(mixChannel(a.GetA(), b.GetA()), mixChannel(a.GetR(), b.GetR()),
                          mixChannel(a.GetG(), b.GetG()), mixChannel(a.GetB(), b.GetB()));
}

Gdiplus::Color Lighten(const Gdiplus::Color& c, float amount) {
    return Mix(c, Gdiplus::Color(c.GetA(), 255, 255, 255), amount);
}

Gdiplus::Color Darken(const Gdiplus::Color& c, float amount) {
    return Mix(c, Gdiplus::Color(c.GetA(), 0, 0, 0), amount);
}

void BuildRoundedRectPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rect, float radius) {
    path.Reset();
    if (rect.Width <= 0.0f || rect.Height <= 0.0f) return;
    const float r = std::max(0.0f, std::min(radius, std::min(rect.Width, rect.Height) * 0.5f));
    if (r <= 0.01f) {
        path.AddRectangle(rect);
        path.CloseFigure();
        return;
    }
    const float d = r * 2.0f;
    const float x = rect.X;
    const float y = rect.Y;
    const float w = rect.Width;
    const float h = rect.Height;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void FillRoundedRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                     const Gdiplus::Color& color) {
    if (rect.Width <= 0.0f || rect.Height <= 0.0f) return;
    Gdiplus::SolidBrush brush(color);
    FillRoundedRect(g, rect, radius, brush);
}

void FillRoundedRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                     Gdiplus::Brush& brush) {
    if (rect.Width <= 0.0f || rect.Height <= 0.0f) return;
    Gdiplus::GraphicsPath path;
    BuildRoundedRectPath(path, rect, radius);
    g.FillPath(&brush, &path);
}

void DrawRoundedRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                     const Gdiplus::Color& color, float width) {
    if (rect.Width <= 0.0f || rect.Height <= 0.0f) return;
    Gdiplus::GraphicsPath path;
    const float inset = width * 0.5f;
    Gdiplus::RectF r(rect.X + inset, rect.Y + inset, rect.Width - width, rect.Height - width);
    BuildRoundedRectPath(path, r, std::max(0.0f, radius - inset));
    Gdiplus::Pen pen(color, width);
    g.DrawPath(&pen, &path);
}

void FillCircle(Gdiplus::Graphics& g, float cx, float cy, float radius, const Gdiplus::Color& color) {
    Gdiplus::SolidBrush brush(color);
    g.FillEllipse(&brush, cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
}

void DrawLine(Gdiplus::Graphics& g, float x1, float y1, float x2, float y2,
              const Gdiplus::Color& color, float width) {
    Gdiplus::Pen pen(color, width);
    g.DrawLine(&pen, x1, y1, x2, y2);
}

bool CreatePremultipliedDib(Gdiplus::Bitmap& source, int width, int height, HDC& outDc,
                            HBITMAP& outBitmap, HGDIOBJ& outOldBitmap) {
    outDc = nullptr;
    outBitmap = nullptr;
    outOldBitmap = nullptr;
    if (width <= 0 || height <= 0) return false;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    void* bits = nullptr;
    HBITMAP bitmap = dc ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    ReleaseDC(nullptr, screen);
    if (!dc || !bitmap) {
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
        return false;
    }
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    if (bits) {
        Gdiplus::BitmapData data{};
        Gdiplus::Rect lockRect(0, 0, width, height);
        if (source.LockBits(&lockRect, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &data) == Gdiplus::Ok) {
            const int dstStride = width * 4;
            for (int y = 0; y < height; ++y) {
                std::memcpy(static_cast<unsigned char*>(bits) + static_cast<std::size_t>(y) * dstStride,
                            static_cast<const unsigned char*>(data.Scan0) +
                                static_cast<std::size_t>(y) * static_cast<std::size_t>(data.Stride),
                            static_cast<std::size_t>(dstStride));
            }
            source.UnlockBits(&data);
        } else {
            std::memset(bits, 0, static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
        }
    }
    outDc = dc;
    outBitmap = bitmap;
    outOldBitmap = oldBitmap;
    return true;
}

Gdiplus::SizeF MeasureText(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font) {
    if (text.empty()) return Gdiplus::SizeF(0.0f, 0.0f);
    Gdiplus::RectF bounds;
    const Gdiplus::StringFormat* fmt = Gdiplus::StringFormat::GenericTypographic();
    g.MeasureString(text.c_str(), static_cast<INT>(text.size()), &font,
                    Gdiplus::PointF(0.0f, 0.0f), fmt, &bounds);
    return Gdiplus::SizeF(bounds.Width, bounds.Height);
}

float MeasureTextWidth(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font) {
    return MeasureText(g, text, font).Width;
}

void DrawTextInRect(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
                    const Gdiplus::RectF& rect, const Gdiplus::Color& color,
                    Gdiplus::StringAlignment hAlign, Gdiplus::StringAlignment vAlign, bool ellipsis) {
    if (text.empty() || rect.Width <= 0.0f || rect.Height <= 0.0f) return;

    // GDI+ DrawString's built-in near/center/far alignment adds hidden side
    // padding and line-leading, which makes labels look shifted up (and right
    // when centered). Measure with GenericTypographic and place the tight text
    // box ourselves so every label is truly aligned inside its rectangle.
    std::wstring draw = text;
    if (ellipsis && MeasureTextWidth(g, draw, font) > rect.Width) {
        const std::wstring dots = L"…";
        std::size_t lo = 0;
        std::size_t hi = text.size();
        while (lo < hi) {
            const std::size_t mid = lo + (hi - lo + 1) / 2;
            if (MeasureTextWidth(g, text.substr(0, mid) + dots, font) <= rect.Width) {
                lo = mid;
            } else {
                hi = mid - 1;
            }
        }
        draw = text.substr(0, lo);
        while (!draw.empty() && draw.back() == L' ') draw.pop_back();
        draw += dots;
    }

    const Gdiplus::SizeF size = MeasureText(g, draw, font);
    float x = rect.X;
    if (hAlign == Gdiplus::StringAlignmentCenter) {
        x = rect.X + (rect.Width - size.Width) * 0.5f;
    } else if (hAlign == Gdiplus::StringAlignmentFar) {
        x = rect.X + rect.Width - size.Width;
    }
    float y = rect.Y;
    if (vAlign == Gdiplus::StringAlignmentCenter) {
        y = rect.Y + (rect.Height - size.Height) * 0.5f;
    } else if (vAlign == Gdiplus::StringAlignmentFar) {
        y = rect.Y + rect.Height - size.Height;
    }
    DrawTextExact(g, draw, font, x, y, color);
}

void DrawTextExact(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
                   float x, float y, const Gdiplus::Color& color) {
    if (text.empty()) return;
    Gdiplus::SolidBrush brush(color);
    g.DrawString(text.c_str(), static_cast<INT>(text.size()), &font, Gdiplus::PointF(x, y),
                 Gdiplus::StringFormat::GenericTypographic(), &brush);
}

void DrawTextCentered(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
                      float centerX, float centerY, const Gdiplus::Color& color) {
    if (text.empty()) return;
    const Gdiplus::SizeF size = MeasureText(g, text, font);
    DrawTextExact(g, text, font, centerX - size.Width * 0.5f, centerY - size.Height * 0.5f, color);
}

namespace {

bool IsAsciiWordChar(wchar_t ch) {
    return ch < 128 && (std::iswalnum(ch) || ch == L'_' || ch == L'$');
}

std::wstring AddEllipsis(Gdiplus::Graphics& g, std::wstring line, const Gdiplus::Font& font,
                         float maxWidth) {
    const std::wstring ellipsis = L"…";
    while (!line.empty() && MeasureTextWidth(g, line + ellipsis, font) > maxWidth) {
        line.pop_back();
    }
    return line + ellipsis;
}

}  // namespace

std::vector<std::wstring> WrapText(Gdiplus::Graphics& g, const std::wstring& text,
                                   const Gdiplus::Font& font, float maxWidth, int maxLines) {
    std::vector<std::wstring> lines;
    if (maxLines <= 0 || maxWidth <= 1.0f) return lines;

    // Split on '\n' first, then greedily wrap each paragraph. CJK characters and single
    // symbols can break anywhere; contiguous ASCII identifier-like words stay together.
    std::size_t paraStart = 0;
    while (paraStart <= text.size() && static_cast<int>(lines.size()) < maxLines) {
        const std::size_t nl = text.find(L'\n', paraStart);
        const std::wstring para = text.substr(paraStart, nl == std::wstring::npos ? std::wstring::npos
                                                                                 : nl - paraStart);
        if (para.empty()) {
            lines.emplace_back();
        } else {
            std::wstring line;
            std::size_t i = 0;
            bool truncated = false;
            while (i < para.size()) {
                if (para[i] == L' ' && line.empty()) {
                    ++i;
                    continue;
                }
                std::size_t j = i + 1;
                if (IsAsciiWordChar(para[i])) {
                    while (j < para.size() && IsAsciiWordChar(para[j])) ++j;
                }
                std::wstring cluster = para.substr(i, j - i);
                if (line.empty() && MeasureTextWidth(g, cluster, font) > maxWidth && cluster.size() > 1) {
                    j = i + 1;
                    cluster = para.substr(i, 1);
                }
                const std::wstring candidate = line + cluster;
                if (MeasureTextWidth(g, candidate, font) <= maxWidth) {
                    line = candidate;
                    i = j;
                    continue;
                }
                if (line.empty()) {
                    // Even one glyph is wider than the box: force progress.
                    line = cluster;
                    i = j;
                }
                // Current line is full. Emit it unless this is the last allowed line.
                if (static_cast<int>(lines.size()) == maxLines - 1) {
                    lines.push_back(AddEllipsis(g, line, font, maxWidth));
                    truncated = true;
                    break;
                }
                while (!line.empty() && line.back() == L' ') line.pop_back();
                lines.push_back(line);
                line.clear();
                if (i < para.size() && para[i] == L' ') ++i;
                if (static_cast<int>(lines.size()) >= maxLines) {
                    truncated = true;
                    break;
                }
            }
            if (!truncated && !line.empty()) {
                if (static_cast<int>(lines.size()) == maxLines - 1 && nl != std::wstring::npos) {
                    lines.push_back(AddEllipsis(g, line, font, maxWidth));
                } else {
                    while (!line.empty() && line.back() == L' ') line.pop_back();
                    lines.push_back(line);
                }
            }
        }

        if (nl == std::wstring::npos) break;
        paraStart = nl + 1;
        if (paraStart >= text.size()) break;
        if (static_cast<int>(lines.size()) >= maxLines) {
            // Remaining paragraphs are truncated; mark the last visible line.
            if (!lines.empty() && (lines.back().empty() || lines.back().back() != L'…')) {
                lines.back() = AddEllipsis(g, lines.back(), font, maxWidth);
            }
            break;
        }
    }
    return lines;
}

}  // namespace vs
