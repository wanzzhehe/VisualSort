// UI module tests: DropdownWidget owns its item list, popup geometry, hover /
// keyboard navigation and selection callback.
#include <string>
#include <vector>

#include "support/test_harness.h"
#include "ui/widgets/dropdown.h"

using namespace vs;
using namespace vs::ui;

namespace {

void TestItemsAndDisplayText() {
    VSTEST_SECTION("DropdownWidget owns its items, selection and display text");
    DropdownWidget dropdown;
    dropdown.SetBounds(Gdiplus::RectF(100.0f, 100.0f, 200.0f, 34.0f));
    dropdown.SetItems({L"随机分布", L"近乎有序", L"完全逆序"});
    VSTEST_CHECK(dropdown.ItemCount() == 3);

    dropdown.SetSelectedIndex(1);
    VSTEST_CHECK(dropdown.SelectedIndex() == 1);
    VSTEST_CHECK(dropdown.DisplayText() == L"近乎有序");

    // Out-of-range selection has no item text.
    dropdown.SetSelectedIndex(7);
    VSTEST_CHECK(dropdown.SelectedIndex() == -1);
    VSTEST_CHECK(dropdown.DisplayText().empty());

    // A display override (custom / external script) wins over the item text.
    dropdown.SetSelectedIndex(2);
    dropdown.SetDisplayText(L"外部脚本：foo.js");
    VSTEST_CHECK(dropdown.DisplayText() == L"外部脚本：foo.js");
    dropdown.SetDisplayText(L"");
    VSTEST_CHECK(dropdown.DisplayText() == L"完全逆序");

    // Shrinking the list drops a selection that no longer exists.
    dropdown.SetItems({L"A", L"B"});
    VSTEST_CHECK(dropdown.SelectedIndex() == -1);
    VSTEST_CHECK(!dropdown.IsOpen());
}

void TestPopupGeometry() {
    VSTEST_SECTION("Popup list geometry follows the trigger and flips above near the bottom");
    DropdownWidget dropdown;
    dropdown.SetItems({L"one", L"two", L"three"});
    dropdown.SetBounds(Gdiplus::RectF(100.0f, 100.0f, 200.0f, 34.0f));
    dropdown.SetViewHeight(900.0f);
    dropdown.Open();
    VSTEST_CHECK(dropdown.IsOpen());

    const Gdiplus::RectF box = dropdown.PopupRect();
    VSTEST_CHECK(box.X == 100.0f && box.Width == 200.0f);
    VSTEST_CHECK(box.Y == 139.0f);
    VSTEST_CHECK(box.Height == 3.0f * 34.0f + 8.0f);
    VSTEST_CHECK(dropdown.PopupContains(150.0f, 200.0f));
    VSTEST_CHECK(!dropdown.PopupContains(50.0f, 200.0f));

    VSTEST_CHECK(dropdown.ItemAt(150.0f, box.Y + 4.0f + 5.0f) == 0);
    VSTEST_CHECK(dropdown.ItemAt(150.0f, box.Y + 4.0f + 34.0f + 15.0f) == 1);
    VSTEST_CHECK(dropdown.ItemAt(150.0f, box.Y + 4.0f + 68.0f + 15.0f) == 2);
    VSTEST_CHECK(dropdown.ItemAt(150.0f, box.Y + 2.0f) == -1);              // top padding
    VSTEST_CHECK(dropdown.ItemAt(150.0f, box.GetBottom() - 1.0f) == -1);    // bottom padding
    VSTEST_CHECK(dropdown.ItemAt(50.0f, box.Y + 20.0f) == -1);              // left of box

    // Trigger close to the bottom edge: the list opens above the trigger.
    dropdown.SetBounds(Gdiplus::RectF(100.0f, 820.0f, 200.0f, 34.0f));
    const Gdiplus::RectF flipped = dropdown.PopupRect();
    VSTEST_CHECK(flipped.Y == 820.0f - 5.0f - flipped.Height);
    VSTEST_CHECK(flipped.GetBottom() < 820.0f);
}

void TestHoverAndPick() {
    VSTEST_SECTION("Popup hover highlight, mouse pick and keyboard navigation");
    DropdownWidget dropdown;
    dropdown.SetItems({L"zero", L"one", L"two"});
    dropdown.SetSelectedIndex(1);
    dropdown.SetBounds(Gdiplus::RectF(10.0f, 10.0f, 120.0f, 34.0f));
    dropdown.SetViewHeight(600.0f);

    int picked = -1;
    int picks = 0;
    dropdown.SetOnSelect([&](int index) {
        picked = index;
        ++picks;
    });

    // Closed dropdown ignores keyboard handling and has no popup hit.
    VSTEST_CHECK(!dropdown.HandleKeyDown(VK_DOWN));
    VSTEST_CHECK(!dropdown.PopupContains(20.0f, 60.0f));

    dropdown.Open();
    VSTEST_CHECK(dropdown.IsOpen());
    const Gdiplus::RectF box = dropdown.PopupRect();
    const float cy0 = box.Y + 4.0f + 15.0f;

    // Opening highlights the selected item; moving reports changes only once.
    VSTEST_CHECK(dropdown.ItemAt(30.0f, cy0) == 0);
    VSTEST_CHECK(dropdown.UpdatePopupHover(30.0f, cy0));            // 1 -> 0
    VSTEST_CHECK(!dropdown.UpdatePopupHover(30.0f, cy0));           // unchanged
    VSTEST_CHECK(dropdown.UpdatePopupHover(30.0f, box.Y + 1.0f));   // outside: 0 -> -1
    VSTEST_CHECK(!dropdown.UpdatePopupHover(30.0f, box.Y + 1.0f));

    // Mouse pick: the clicked item is selected, closes the list, fires OnSelect.
    dropdown.Open();
    dropdown.Pick(dropdown.ItemAt(30.0f, cy0 + 2.0f * 34.0f));
    VSTEST_CHECK(!dropdown.IsOpen());
    VSTEST_CHECK(picked == 2 && picks == 1);
    VSTEST_CHECK(dropdown.SelectedIndex() == 2);
    VSTEST_CHECK(dropdown.DisplayText() == L"two");

    // Picking outside the list (index -1) only closes it.
    dropdown.Open();
    dropdown.Pick(dropdown.ItemAt(30.0f, box.Y + 1.0f));
    VSTEST_CHECK(!dropdown.IsOpen());
    VSTEST_CHECK(picks == 1);

    // Keyboard: Down/Up wrap, Enter commits the highlighted item.
    dropdown.Open();
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_DOWN));   // 2 -> 0 (wrap)
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_DOWN));   // 0 -> 1
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_UP));     // 1 -> 0
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_UP));     // 0 -> 2 (wrap)
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_RETURN));
    VSTEST_CHECK(!dropdown.IsOpen());
    VSTEST_CHECK(picked == 2 && picks == 2);

    // Space commits as well; Esc closes without picking.
    dropdown.Open();
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_DOWN));   // 2 -> 0
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_SPACE));
    VSTEST_CHECK(picked == 0 && picks == 3);

    dropdown.Open();
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_ESCAPE));
    VSTEST_CHECK(!dropdown.IsOpen());
    VSTEST_CHECK(picks == 3);
    VSTEST_CHECK(dropdown.SelectedIndex() == 0);

    // An open dropdown with its highlight hovered outside picks nothing.
    dropdown.Open();
    dropdown.UpdatePopupHover(30.0f, box.Y + 1.0f);
    VSTEST_CHECK(dropdown.HandleKeyDown(VK_RETURN));
    VSTEST_CHECK(!dropdown.IsOpen());
    VSTEST_CHECK(picks == 3);

    // Unrelated keys are not consumed while open.
    dropdown.Open();
    VSTEST_CHECK(!dropdown.HandleKeyDown('A'));
    VSTEST_CHECK(dropdown.IsOpen());
}

void TestTriggerClickOpens() {
    VSTEST_SECTION("Dropdown trigger inherits ButtonWidget press / click callback");
    DropdownWidget dropdown;
    dropdown.SetItems({L"a", L"b"});
    dropdown.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 100.0f, 34.0f));
    int opened = 0;
    dropdown.SetOnClick([&] {
        dropdown.Open();
        ++opened;
    });

    VSTEST_CHECK(dropdown.Press());
    dropdown.Release(true);
    VSTEST_CHECK(opened == 1);
    VSTEST_CHECK(dropdown.IsOpen());

    // Empty dropdown stays closed even if the trigger is clicked.
    DropdownWidget empty;
    empty.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 100.0f, 34.0f));
    empty.SetOnClick([&] { empty.Open(); });
    empty.Press();
    empty.Release(true);
    VSTEST_CHECK(!empty.IsOpen());
}

}  // namespace

VSTEST_SUITE("ui.dropdown_widget", RunUiDropdownWidgetSuite) {
    TestItemsAndDisplayText();
    TestPopupGeometry();
    TestHoverAndPick();
    TestTriggerClickOpens();
}
