// UI module tests: chart plot scene builder (shared by the Vulkan and GDI+
// render backends).
#include <algorithm>
#include <cmath>
#include <vector>

#include "support/test_harness.h"
#include "ui/panels/chart_scene.h"

using namespace vs;
using namespace vs::ui;

namespace {

ChartModel MakeModel(const std::vector<int>& data, float maxValue) {
    ChartModel model;
    model.data = &data;
    model.rangeL = 0;
    model.rangeR = std::max(0, static_cast<int>(data.size()) - 1);
    model.valueMin = 1;
    model.valueMax = static_cast<int>(maxValue);
    model.maxValue = maxValue;
    model.cornerStyle = BarCornerStyle::Rounded;
    model.easedProgress = 1.0f;
    return model;
}

bool Near(float a, float b, float epsilon = 0.01f) {
    return std::fabs(a - b) <= epsilon;
}

int CountShape(const ChartScene& scene, ChartPrimitive::Shape shape) {
    int count = 0;
    for (const ChartPrimitive& p : scene.primitives) {
        if (p.shape == shape) ++count;
    }
    return count;
}

void TestBasicSceneLayout() {
    VSTEST_SECTION("Chart scene converts geometry to card-local pixels and emits labels");
    const std::vector<int> data = {10, 20, 30, 40, 50, 60, 70, 80};
    const ChartModel model = MakeModel(data, 100.0f);
    const Gdiplus::RectF card(100.0f, 200.0f, 800.0f, 500.0f);
    const ChartScene scene = BuildChartScene(model, card, 1.5f);

    VSTEST_CHECK(scene.originX == 150);
    VSTEST_CHECK(scene.originY == 300);
    VSTEST_CHECK(scene.pixelWidth == 1200);
    VSTEST_CHECK(scene.pixelHeight == 750);
    // Range accent capsule (1) + 4 grid lines + 8 bars + baseline + 8 tick marks.
    VSTEST_CHECK(scene.primitives.size() == 1u + 4u + data.size() + 1u + 8u);
    VSTEST_CHECK(CountShape(scene, ChartPrimitive::Shape::TriangleDown) == 0);
    VSTEST_CHECK(scene.axisLabels.size() == 5u);
    VSTEST_CHECK(scene.valueLabels.size() == data.size());
    VSTEST_CHECK(scene.indexTicks.size() == 8u);
    VSTEST_CHECK(scene.indexTicks.front().index == 0);
    VSTEST_CHECK(scene.indexTicks.back().index == 7);

    // Accent capsule followed by the grid lines, then the bars: rounded-top
    // capsules with a cap band.
    const std::size_t barsStart = 1u + 4u;
    VSTEST_CHECK(scene.primitives[0].radiusTop > 0.0f);
    bool anyCap = false;
    for (std::size_t i = barsStart; i < barsStart + data.size(); ++i) {
        const ChartPrimitive& bar = scene.primitives[i];
        VSTEST_CHECK(bar.shape == ChartPrimitive::Shape::RoundedRect);
        VSTEST_CHECK(bar.radiusTop > 0.0f);
        VSTEST_CHECK(bar.radiusBottom == 0.0f);
        VSTEST_CHECK(bar.width > 0.0f);
        VSTEST_CHECK(bar.height > 0.0f);
        VSTEST_CHECK(bar.y + bar.height <= 750.0f);
        VSTEST_CHECK(Near(bar.color[3], 1.0f));
        if (bar.capHeight > 0.0f) {
            anyCap = true;
            VSTEST_CHECK(bar.capHeight <= bar.height);
            VSTEST_CHECK(bar.capColor[3] > 0.0f);
        }
    }
    VSTEST_CHECK(anyCap);

    // Bars grow monotonically with value.
    for (std::size_t i = barsStart + 1; i < barsStart + data.size(); ++i) {
        VSTEST_CHECK(scene.primitives[i].height >= scene.primitives[i - 1].height);
    }
}

void TestRangeBackdropAndMarkers() {
    VSTEST_SECTION("Partial range backdrop and active-step markers");
    const std::vector<int> data = {5, 25, 45, 65, 85, 15, 35, 55, 75, 95, 10, 30};
    ChartModel model = MakeModel(data, 100.0f);
    model.rangeL = 3;
    model.rangeR = 8;
    model.hasActiveStep = true;
    model.activeStep.type = StepType::Compare;
    model.activeStep.i = 1;
    model.activeStep.j = 4;
    const ChartScene scene = BuildChartScene(model, Gdiplus::RectF(0.0f, 0.0f, 900.0f, 520.0f), 1.0f);

    // Backdrop + top accent capsule precede the grid lines.
    VSTEST_CHECK(scene.primitives.size() > 2u);
    const ChartPrimitive& backdrop = scene.primitives[0];
    VSTEST_CHECK(backdrop.radiusTop == 0.0f);
    VSTEST_CHECK(Near(backdrop.color[0], 20.0f / 255.0f) && Near(backdrop.color[1], 32.0f / 255.0f) &&
                 Near(backdrop.color[2], 58.0f / 255.0f) && Near(backdrop.color[3], 1.0f));
    const ChartPrimitive& accent = scene.primitives[1];
    VSTEST_CHECK(accent.radiusTop > 0.0f);
    VSTEST_CHECK(Near(accent.color[3], 82.0f / 255.0f));

    // Two downward markers at the compared indices with their palette colours.
    const int triangles = CountShape(scene, ChartPrimitive::Shape::TriangleDown);
    VSTEST_CHECK(triangles == 2);
    int seen = 0;
    for (const ChartPrimitive& p : scene.primitives) {
        if (p.shape != ChartPrimitive::Shape::TriangleDown) continue;
        ++seen;
        if (seen == 1) {
            VSTEST_CHECK(Near(p.color[0], 1.0f) && Near(p.color[1], 0xD1 / 255.0f) &&
                         Near(p.color[2], 0x66 / 255.0f));
        } else {
            VSTEST_CHECK(Near(p.color[0], 1.0f) && Near(p.color[1], 0x9F / 255.0f) &&
                         Near(p.color[2], 0x5A / 255.0f));
        }
    }

    // Duplicate indices only draw one marker.
    model.activeStep.type = StepType::CompareValue;
    model.activeStep.i = 2;
    model.activeStep.j = 2;
    const ChartScene single = BuildChartScene(model, Gdiplus::RectF(0.0f, 0.0f, 900.0f, 520.0f), 1.0f);
    VSTEST_CHECK(CountShape(single, ChartPrimitive::Shape::TriangleDown) == 1);
}

void TestVerifyMarksAndSquareStyle() {
    VSTEST_SECTION("Verification colours and square corner style");
    const std::vector<int> data = {300, 900, 600, 400};
    const std::vector<unsigned char> marks = {1, 2, 0, 0};
    ChartModel model = MakeModel(data, 1000.0f);
    model.verifyMarks = &marks;
    const Gdiplus::RectF card(0.0f, 0.0f, 800.0f, 500.0f);
    const ChartScene scene = BuildChartScene(model, card, 1.0f);
    // Accent capsule + four grid lines precede the bars.
    const std::size_t barsStart = 1u + 4u;
    VSTEST_CHECK(scene.primitives.size() > barsStart + data.size());
    // Verified mark 1: body mixes BarTealTop/BarTealBottom (green dominant).
    const ChartPrimitive& verified = scene.primitives[barsStart];
    VSTEST_CHECK(verified.color[1] > verified.color[0]);
    // Wrong mark 2: body mixes BarWrongTop/BarWrongBottom (red dominant).
    const ChartPrimitive& wrong = scene.primitives[barsStart + 1];
    VSTEST_CHECK(wrong.color[0] > wrong.color[1]);
    // In-range unmarked bar stays blue (blue dominant).
    const ChartPrimitive& normal = scene.primitives[barsStart + 2];
    VSTEST_CHECK(normal.color[2] > normal.color[0]);

    model.verifyMarks = nullptr;
    model.cornerStyle = BarCornerStyle::Square;
    const ChartScene square = BuildChartScene(model, card, 1.0f);
    for (std::size_t i = barsStart; i < barsStart + data.size(); ++i) {
        VSTEST_CHECK(square.primitives[i].radiusTop == 0.0f);
        VSTEST_CHECK(square.primitives[i].radiusBottom == 0.0f);
    }
    VSTEST_CHECK(square.primitives[barsStart].capHeight > 0.0f);
}

void TestThinBarsKeepFractionalHeight() {
    VSTEST_SECTION("High-density thin bars render fractional heights without rounding");
    std::vector<int> data;
    data.reserve(400);
    for (int i = 0; i < 400; ++i) data.push_back(i + 1);
    const ChartModel model = MakeModel(data, 400.0f);
    const Gdiplus::RectF card(0.0f, 0.0f, 400.0f, 400.0f);
    const ChartScene scene = BuildChartScene(model, card, 1.0f);

    VSTEST_CHECK(scene.primitives.size() >= 1u + 4u + data.size() + 1u);
    const std::size_t barsStart = 1u + 4u;
    VSTEST_CHECK(scene.valueLabels.empty());
    bool anyFractional = false;
    for (std::size_t i = barsStart; i < barsStart + data.size(); ++i) {
        const ChartPrimitive& bar = scene.primitives[i];
        VSTEST_CHECK(bar.radiusTop == 0.0f);
        VSTEST_CHECK(bar.capHeight == 0.0f);
        VSTEST_CHECK(bar.width >= 1.0f);
        if (std::fabs(bar.height - std::round(bar.height)) > 0.01f) anyFractional = true;
    }
    VSTEST_CHECK(anyFractional);
}

void TestEmptyModel() {
    VSTEST_SECTION("Empty data produces an empty scene");
    std::vector<int> data;
    const ChartModel model = MakeModel(data, 100.0f);
    const ChartScene scene = BuildChartScene(model, Gdiplus::RectF(0.0f, 0.0f, 800.0f, 500.0f), 1.0f);
    VSTEST_CHECK(scene.primitives.empty());
    VSTEST_CHECK(scene.valueLabels.empty());
    VSTEST_CHECK(scene.axisLabels.empty());
    VSTEST_CHECK(scene.indexTicks.empty());
}

}  // namespace

VSTEST_SUITE("ui.chart_scene", TestChartScene) {
    TestBasicSceneLayout();
    TestRangeBackdropAndMarkers();
    TestVerifyMarksAndSquareStyle();
    TestThinBarsKeepFractionalHeight();
    TestEmptyModel();
}
