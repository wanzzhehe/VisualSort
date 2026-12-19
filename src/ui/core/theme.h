#pragma once

#include <algorithm>
#include <windows.h>
#include <objidl.h>

namespace Gdiplus {
using std::max;
using std::min;
}
#include <gdiplus.h>

namespace vs {

// Colour palette (0xRRGGBB).
namespace pal {
constexpr unsigned BgTop = 0x0A0F1D;
constexpr unsigned BgBottom = 0x0E162A;
constexpr unsigned HeaderLine = 0x1C2942;

constexpr unsigned CardTop = 0x131D32;
constexpr unsigned CardBottom = 0x10192B;
constexpr unsigned CardBorder = 0x22314D;
constexpr unsigned CardBorderHover = 0x2D3F61;

constexpr unsigned Panel = 0x0B1424;
constexpr unsigned PanelLight = 0x101B30;
constexpr unsigned PanelBorder = 0x1E2D49;
constexpr unsigned Field = 0x0C1527;
constexpr unsigned FieldBorder = 0x2A3A58;

constexpr unsigned Text = 0xEAF0FC;
constexpr unsigned TextSecondary = 0x96A6C5;
constexpr unsigned TextMuted = 0x667795;
constexpr unsigned TextFaint = 0x475775;

constexpr unsigned Accent = 0x6D8BFF;
constexpr unsigned AccentBright = 0x94ADFF;
constexpr unsigned AccentDeep = 0x4466F5;
constexpr unsigned Cyan = 0x4DD9FF;
constexpr unsigned Lime = 0xA3E635;
constexpr unsigned Amber = 0xFFC857;
constexpr unsigned Orange = 0xFB923C;
constexpr unsigned Violet = 0xC084FC;
constexpr unsigned Green = 0x4ADE80;
constexpr unsigned Teal = 0x2DD4BF;
constexpr unsigned Red = 0xF87171;

constexpr unsigned BtnSecondary = 0x18243C;
constexpr unsigned BtnSecondaryHover = 0x213150;
constexpr unsigned BtnSecondaryPressed = 0x131D31;
constexpr unsigned BtnSecondaryBorder = 0x2B3C5C;
constexpr unsigned BtnSecondaryBorderHover = 0x415A8A;

constexpr unsigned PopupBg = 0x111C31;
constexpr unsigned PopupBorder = 0x30456B;
constexpr unsigned PopupHover = 0x1C2C4B;
constexpr unsigned PopupSelected = 0x223763;

constexpr unsigned BarBlueTop = 0x6390FF;
constexpr unsigned BarBlueBottom = 0x3458E8;
constexpr unsigned BarDimTop = 0x30405F;
constexpr unsigned BarDimBottom = 0x202C47;
constexpr unsigned BarTealTop = 0x3FE0CC;
constexpr unsigned BarTealBottom = 0x119E92;
constexpr unsigned BarVerifyTop = 0xB8F25C;
constexpr unsigned BarVerifyBottom = 0x4F9F1C;
constexpr unsigned BarWrongTop = 0xFF7B7B;
constexpr unsigned BarWrongBottom = 0xB32636;
}  // namespace pal

// Fonts are specified in logical pixels; the app applies a DPI scale
// transform it to the GDI+ Graphics context, so every size scales cleanly.
struct Fonts {
    Gdiplus::Font brandTitle{L"Microsoft YaHei UI", 21.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font brandSub{L"Microsoft YaHei UI", 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font cardTitle{L"Microsoft YaHei UI", 15.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font chartTitle{L"Microsoft YaHei UI", 16.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font label{L"Microsoft YaHei UI", 12.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font labelBold{L"Microsoft YaHei UI", 12.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font small{L"Microsoft YaHei UI", 11.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font smallBold{L"Microsoft YaHei UI", 11.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font tiny{L"Microsoft YaHei UI", 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font tinyBold{L"Microsoft YaHei UI", 10.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font statValue{L"Microsoft YaHei UI", 25.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font statLabel{L"Microsoft YaHei UI", 11.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font button{L"Microsoft YaHei UI", 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font buttonSmall{L"Microsoft YaHei UI", 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font tab{L"Microsoft YaHei UI", 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font dropdown{L"Microsoft YaHei UI", 12.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font badge{L"Microsoft YaHei UI", 11.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font input{L"Microsoft YaHei UI", 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font op{L"Microsoft YaHei UI", 12.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font chip{L"Microsoft YaHei UI", 11.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font infoValue{L"Microsoft YaHei UI", 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font infoLabel{L"Microsoft YaHei UI", 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font summary{L"Microsoft YaHei UI", 12.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font legend{L"Microsoft YaHei UI", 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font axis{L"Microsoft YaHei UI", 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font valueLabel{L"Microsoft YaHei UI", 10.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font code{L"Consolas", 12.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font codeItalic{L"Consolas", 12.5f, Gdiplus::FontStyleItalic, Gdiplus::UnitPixel};
    Gdiplus::Font codeLineNo{L"Consolas", 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font api{L"Microsoft YaHei UI", 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font apiMono{L"Consolas", 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font errorText{L"Microsoft YaHei UI", 11.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font tooltip{L"Microsoft YaHei UI", 12.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
    Gdiplus::Font shortcut{L"Microsoft YaHei UI", 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel};
    Gdiplus::Font tag{L"Microsoft YaHei UI", 10.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel};
};

}  // namespace vs
