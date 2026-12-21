// UI module tests: ButtonWidget callback / pressed / hover protocol and the
// component-level button hit testing that replaced the id-based dispatch.
#include <iostream>

#include "support/test_harness.h"
#include "ui/core/ui_context.h"
#include "ui/panels/playback_panel.h"
#include "ui/widgets/button.h"
#include "ui/widgets/chip.h"
#include "ui/widgets/dropdown.h"

using namespace vs;
using namespace vs::ui;

namespace {

struct GdiplusSession {
    ULONG_PTR token = 0;
    GdiplusSession() {
        Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&token, &input, nullptr);
    }
    ~GdiplusSession() { Gdiplus::GdiplusShutdown(token); }
};

struct HostComponent : UiComponent {
    using UiComponent::AddButton;
};

void TestClickProtocol() {
    VSTEST_SECTION("Press / release inside raises OnPress, OnRelease and OnClick");
    ButtonWidget button;
    button.SetBounds(Gdiplus::RectF(10.0f, 20.0f, 100.0f, 40.0f));
    int presses = 0;
    int releases = 0;
    int clicks = 0;
    button.SetOnPress([&] { ++presses; });
    button.SetOnRelease([&] { ++releases; });
    button.SetOnClick([&] { ++clicks; });

    VSTEST_CHECK(button.HitTest(50.0f, 40.0f));
    VSTEST_CHECK(button.HitTest(10.0f, 20.0f));
    VSTEST_CHECK(!button.HitTest(9.0f, 40.0f));
    VSTEST_CHECK(!button.HitTest(50.0f, 60.0f));

    VSTEST_CHECK(button.Press());
    VSTEST_CHECK(button.IsPressedState());
    VSTEST_CHECK(presses == 1 && releases == 0 && clicks == 0);

    button.Release(true);
    VSTEST_CHECK(!button.IsPressedState());
    VSTEST_CHECK(presses == 1 && releases == 1 && clicks == 1);

    // Releasing outside cancels the click but still raises OnRelease.
    VSTEST_CHECK(button.Press());
    button.Release(false);
    VSTEST_CHECK(presses == 2 && releases == 2 && clicks == 1);

    // Release without an accepted press is ignored.
    button.Release(true);
    VSTEST_CHECK(releases == 2 && clicks == 1);

    // Click() is the programmatic activation path used by keyboard shortcuts.
    button.Click();
    VSTEST_CHECK(clicks == 2);
}

void TestDisabledAndHidden() {
    VSTEST_SECTION("Disabled and hidden buttons ignore interaction");
    ButtonWidget button;
    button.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 80.0f, 30.0f));
    int presses = 0;
    int clicks = 0;
    button.SetOnPress([&] { ++presses; });
    button.SetOnClick([&] { ++clicks; });

    button.SetEnabled(false);
    VSTEST_CHECK(!button.Press());
    VSTEST_CHECK(!button.IsPressedState());
    VSTEST_CHECK(presses == 0);
    button.Click();
    VSTEST_CHECK(clicks == 0);

    button.SetEnabled(true);
    VSTEST_CHECK(button.Press());
    VSTEST_CHECK(button.IsPressedState());
    VSTEST_CHECK(presses == 1);
    // Disabling while pressed still completes the release bookkeeping but does
    // not activate the button.
    button.SetEnabled(false);
    button.Release(true);
    VSTEST_CHECK(!button.IsPressedState());
    VSTEST_CHECK(clicks == 0);

    // A hidden button is not hit-testable and cannot be clicked.
    button.SetEnabled(true);
    button.SetVisible(false);
    VSTEST_CHECK(!button.HitTest(10.0f, 10.0f));
    VSTEST_CHECK(!button.Press());
    button.Click();
    VSTEST_CHECK(clicks == 0);
}

void TestHoverCallbacks() {
    VSTEST_SECTION("OnHover fires on enter / leave transitions only");
    GdiplusSession gdi;
    Gdiplus::Bitmap surface(8, 8, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(&surface);
    const Fonts fonts;

    ButtonWidget button;
    button.SetBounds(Gdiplus::RectF(10.0f, 10.0f, 100.0f, 30.0f));
    int enterCount = 0;
    int leaveCount = 0;
    button.SetOnHover([&](bool hovered) {
        if (hovered) ++enterCount;
        else ++leaveCount;
    });

    UiRenderContext ctx{g, fonts};
    ctx.mouseX = 50.0f;
    ctx.mouseY = 20.0f;
    ctx.mouseInside = true;

    button.TrackHover(ctx);
    VSTEST_CHECK(button.IsHovered());
    VSTEST_CHECK(enterCount == 1 && leaveCount == 0);
    button.TrackHover(ctx);
    VSTEST_CHECK(enterCount == 1 && leaveCount == 0);

    // An open popup suppresses hover feedback.
    ctx.popupOpen = true;
    button.TrackHover(ctx);
    VSTEST_CHECK(!button.IsHovered());
    VSTEST_CHECK(enterCount == 1 && leaveCount == 1);
    ctx.popupOpen = false;
    button.TrackHover(ctx);
    VSTEST_CHECK(button.IsHovered());

    // Pointer leaving the window also reports hover(false).
    ctx.mouseInside = false;
    button.TrackHover(ctx);
    VSTEST_CHECK(!button.IsHovered());
    VSTEST_CHECK(enterCount == 2 && leaveCount == 2);

    // A hidden button never reports hover.
    button.SetHovered(true);
    VSTEST_CHECK(enterCount == 3);
    button.SetVisible(false);
    ctx.mouseInside = true;
    button.TrackHover(ctx);
    VSTEST_CHECK(!button.IsHovered());
    VSTEST_CHECK(leaveCount == 3);
}

void TestComponentHitOrder() {
    VSTEST_SECTION("UiComponent resolves hits to the topmost registered button");
    HostComponent host;
    ButtonWidget back;
    ButtonWidget front;
    DropdownWidget dropdown;
    ChipWidget chip(ChipWidget::Style::Tab);
    back.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 100.0f, 100.0f));
    front.SetBounds(Gdiplus::RectF(50.0f, 50.0f, 100.0f, 100.0f));
    dropdown.SetBounds(Gdiplus::RectF(200.0f, 0.0f, 100.0f, 34.0f));
    chip.SetBounds(Gdiplus::RectF(300.0f, 0.0f, 80.0f, 34.0f));
    // Registration order is front-to-back: front is tested before back.
    host.AddButton(front);
    host.AddButton(back);
    host.AddButton(dropdown);
    host.AddButton(chip);

    VSTEST_CHECK(host.HitButton(60.0f, 60.0f) == &front);
    VSTEST_CHECK(host.HitButton(10.0f, 10.0f) == &back);
    VSTEST_CHECK(host.HitButton(210.0f, 10.0f) == &dropdown);
    VSTEST_CHECK(host.HitButton(310.0f, 10.0f) == &chip);
    VSTEST_CHECK(host.HitButton(500.0f, 500.0f) == nullptr);

    // Hiding a top button lets the click fall through to the one below.
    front.SetVisible(false);
    VSTEST_CHECK(host.HitButton(60.0f, 60.0f) == &back);
    chip.SetVisible(false);
    VSTEST_CHECK(host.HitButton(310.0f, 10.0f) == nullptr);
}

void TestPlaybackPanelWiring() {
    VSTEST_SECTION("PlaybackPanel owns persistent buttons wired to their callbacks");
    GdiplusSession gdi;
    Gdiplus::Bitmap surface(8, 8, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(&surface);
    const Fonts fonts;

    PlaybackPanel panel;
    int starts = 0;
    int steps = 0;
    panel.StartButton().SetOnClick([&] { ++starts; });
    panel.StepButton().SetOnClick([&] { ++steps; });

    UiLayout layout;
    layout.btnStart = Gdiplus::RectF(10.0f, 10.0f, 132.0f, 44.0f);
    layout.btnStep = Gdiplus::RectF(150.0f, 10.0f, 86.0f, 44.0f);
    layout.btnSkip = Gdiplus::RectF(244.0f, 10.0f, 98.0f, 44.0f);
    layout.btnReset = Gdiplus::RectF(350.0f, 10.0f, 84.0f, 44.0f);

    UiModel model;
    model.playback.startLabel = L"开始排序";
    model.playback.startIcon = static_cast<int>(Icon::Play);
    model.playback.canStep = false;
    model.playback.canSkip = true;

    UiRenderContext ctx{g, fonts};
    ctx.layout = &layout;
    ctx.model = &model;
    panel.Update(ctx);

    // Clicking the centre of the start button hits its widget, not an id.
    ButtonWidget* hit = panel.HitButton(50.0f, 30.0f);
    VSTEST_CHECK(hit == &panel.StartButton());
    if (hit) {
        VSTEST_CHECK(hit->Press());
        hit->Release(true);
    }
    VSTEST_CHECK(starts == 1 && steps == 0);
    VSTEST_CHECK(panel.StartButton().Label() == L"开始排序");

    // Step is disabled while canStep is false: pressing is rejected, and the
    // keyboard path (Click) is a no-op as well.
    VSTEST_CHECK(panel.HitButton(160.0f, 30.0f) == &panel.StepButton());
    VSTEST_CHECK(panel.StepButton().Press() == false);
    panel.StepButton().Click();
    VSTEST_CHECK(steps == 0);

    model.playback.canStep = true;
    panel.Update(ctx);
    VSTEST_CHECK(panel.StepButton().Press());
    panel.StepButton().Release(true);
    VSTEST_CHECK(steps == 1);

    // Buttons outside the playback geometry are not registered with the panel.
    VSTEST_CHECK(panel.HitButton(500.0f, 500.0f) == nullptr);
}

}  // namespace

VSTEST_SUITE("ui.button_widget", RunUiButtonWidgetSuite) {
    TestClickProtocol();
    TestDisabledAndHidden();
    TestHoverCallbacks();
    TestComponentHitOrder();
    TestPlaybackPanelWiring();
}
