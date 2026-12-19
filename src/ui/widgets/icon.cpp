#include "ui/widgets/icon.h"

#include <cmath>

namespace vs::ui {

using namespace Gdiplus;

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

void DrawIcon(Graphics& g, Icon icon, float cx, float cy, const Color& color, bool /*primary*/) {
    SolidBrush brush(color);
    switch (icon) {
        case Icon::Play: {
            PointF pts[3] = {{cx - 4.6f, cy - 6.6f}, {cx + 6.6f, cy}, {cx - 4.6f, cy + 6.6f}};
            g.FillPolygon(&brush, pts, 3);
            break;
        }
        case Icon::Pause:
            FillRoundedRect(g, RectF(cx - 5.6f, cy - 6.6f, 4.0f, 13.2f), 1.4f, color);
            FillRoundedRect(g, RectF(cx + 1.6f, cy - 6.6f, 4.0f, 13.2f), 1.4f, color);
            break;
        case Icon::Step: {
            PointF pts[3] = {{cx - 6.5f, cy - 5.8f}, {cx + 2.2f, cy}, {cx - 6.5f, cy + 5.8f}};
            g.FillPolygon(&brush, pts, 3);
            FillRoundedRect(g, RectF(cx + 4.2f, cy - 6.2f, 2.8f, 12.4f), 1.2f, color);
            break;
        }
        case Icon::Skip: {
            PointF pts[3] = {{cx - 7.5f, cy - 5.8f}, {cx + 0.8f, cy}, {cx - 7.5f, cy + 5.8f}};
            g.FillPolygon(&brush, pts, 3);
            FillRoundedRect(g, RectF(cx + 3.4f, cy - 6.2f, 2.8f, 12.4f), 1.2f, color);
            FillRoundedRect(g, RectF(cx + 6.6f, cy - 6.2f, 2.2f, 12.4f), 1.1f, color);
            break;
        }
        case Icon::Reset:
        case Icon::Regen: {
            Pen pen(color, 1.9f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            const float r = 5.6f;
            g.DrawArc(&pen, cx - r, cy - r, r * 2.0f, r * 2.0f, -55.0f, 290.0f);
            const float ang = 235.0f * kPi / 180.0f;
            const float ex = cx + r * std::cos(ang);
            const float ey = cy + r * std::sin(ang);
            const float tx = -std::sin(ang);
            const float ty = std::cos(ang);
            const float nx = std::cos(ang);
            const float ny = std::sin(ang);
            const PointF tip(ex + 1.0f * tx, ey + 1.0f * ty);
            const PointF w1(tip.X - 4.5f * tx + 2.5f * nx, tip.Y - 4.5f * ty + 2.5f * ny);
            const PointF w2(tip.X - 4.5f * tx - 2.5f * nx, tip.Y - 4.5f * ty - 2.5f * ny);
            g.DrawLine(&pen, tip, w1);
            g.DrawLine(&pen, tip, w2);
            break;
        }
        case Icon::SpeakerOn:
        case Icon::SpeakerOff: {
            PointF pts[6] = {{cx - 8.4f, cy - 2.5f}, {cx - 4.5f, cy - 2.5f}, {cx + 0.2f, cy - 6.5f},
                             {cx + 0.2f, cy + 6.5f}, {cx - 4.5f, cy + 2.5f}, {cx - 8.4f, cy + 2.5f}};
            g.FillPolygon(&brush, pts, 6);
            Pen pen(color, 1.8f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            if (icon == Icon::SpeakerOn) {
                g.DrawArc(&pen, cx + 0.5f - 3.4f, cy - 3.6f, 6.8f, 7.2f, -50.0f, 100.0f);
                g.DrawArc(&pen, cx + 0.5f - 7.0f, cy - 7.2f, 14.0f, 14.4f, -50.0f, 100.0f);
            } else {
                g.DrawLine(&pen, cx + 3.0f, cy - 3.4f, cx + 8.2f, cy + 3.4f);
                g.DrawLine(&pen, cx + 8.2f, cy - 3.4f, cx + 3.0f, cy + 3.4f);
            }
            break;
        }
        default:
            break;
    }
}

void DrawStatIcon(Graphics& g, int index, float cx, float cy, const Color& c) {
    SolidBrush brush(c);
    switch (index) {
        case 0: {
            FillRoundedRect(g, RectF(cx - 9.0f, cy - 1.0f, 6.0f, 10.0f), 2.0f, c);
            FillRoundedRect(g, RectF(cx + 3.0f, cy - 8.0f, 6.0f, 17.0f), 2.0f, c);
            Pen pen(c, 1.8f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            g.DrawLine(&pen, cx - 8.5f, cy - 8.0f, cx - 3.0f, cy - 8.0f);
            g.DrawLine(&pen, cx - 3.0f, cy - 8.0f, cx - 5.0f, cy - 10.0f);
            g.DrawLine(&pen, cx - 3.0f, cy - 8.0f, cx - 5.0f, cy - 6.0f);
            break;
        }
        case 1: {
            Pen pen(c, 2.1f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            g.DrawEllipse(&pen, cx - 9.0f, cy - 8.0f, 12.0f, 12.0f);
            g.DrawLine(&pen, cx + 1.8f, cy + 2.0f, cx + 8.2f, cy + 8.4f);
            g.FillEllipse(&brush, cx - 5.3f, cy - 4.3f, 4.6f, 4.6f);
            break;
        }
        case 2: {
            Pen pen(c, 2.2f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            // Anchor the arrow tail inside the vertical bar; the round cap ends
            // at cx + 8.1, keeping it within the bar's right edge (cx + 8.5).
            g.DrawLine(&pen, cx + 7.0f, cy, cx - 8.0f, cy);
            g.DrawLine(&pen, cx - 8.0f, cy, cx - 2.8f, cy - 5.2f);
            g.DrawLine(&pen, cx - 8.0f, cy, cx - 2.8f, cy + 5.2f);
            FillRoundedRect(g, RectF(cx + 5.5f, cy - 7.5f, 3.0f, 15.0f), 1.5f, c);
            break;
        }
        case 3: {
            Pen pen(c, 2.2f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            g.DrawLine(&pen, cx - 8.0f, cy - 4.2f, cx + 7.5f, cy - 4.2f);
            g.DrawLine(&pen, cx + 7.5f, cy - 4.2f, cx + 2.5f, cy - 9.0f);
            g.DrawLine(&pen, cx + 7.5f, cy - 4.2f, cx + 2.5f, cy + 0.6f);
            g.DrawLine(&pen, cx + 8.0f, cy + 4.2f, cx - 7.5f, cy + 4.2f);
            g.DrawLine(&pen, cx - 7.5f, cy + 4.2f, cx - 2.5f, cy - 0.6f);
            g.DrawLine(&pen, cx - 7.5f, cy + 4.2f, cx - 2.5f, cy + 9.0f);
            break;
        }
        default:
            break;
    }
}

}  // namespace vs::ui
