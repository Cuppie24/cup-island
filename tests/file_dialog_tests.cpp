// A file dialog in front (decision 181): which window is one, which of its
// controls is the "File name" field, and where the island hangs under it.

#include "core/file_dialog.h"
#include "core/layout.h"
#include "core/tokens.h"
#include "expect.h"

namespace cup::test {

void runFileDialogTests()
{
    // Which window is one.
    expect(isFileDialog("#32770", { "WorkerW", "ReBarWindow32", "DUIViewWndClassName", "DirectUIHWND" }), "today's Open / Save dialog");
    expect(isFileDialog("#32770", { "ComboBoxEx32", "ToolbarWindow32", "SHELLDLL_DefView", "SysListView32" }), "the old-style dialog");
    expect(!isFileDialog("#32770", { "Button", "Static" }), "a message box is a dialog, not a file dialog");
    expect(!isFileDialog("#32770", { "SysTreeView32", "Button" }), "Browse for Folder has no file view");
    expect(!isFileDialog("CabinetWClass", { "DUIViewWndClassName", "SHELLDLL_DefView" }), "an Explorer window has the view but isn't a dialog");
    expect(mayBecomeFileDialog("#32770", { "ComboBoxEx32", "ToolbarWindow32" }), "an old-style dialog before its view is built: looked at again");
    expect(!mayBecomeFileDialog("#32770", { "DUIViewWndClassName" }), "one already isn't looked at again");
    expect(!mayBecomeFileDialog("Chrome_WidgetWin_1", {}), "only dialogs are");

    // Its "File name" field.
    expect(isFileNameField({ "ComboBoxEx32", "ComboBox", "Edit" }), "Open's file name box");
    expect(isFileNameField({ "DUIViewWndClassName", "DirectUIHWND", "FloatNotifySink", "ComboBox", "Edit" }), "Save's");
    expect(isFileNameField({ "Edit" }), "the oldest dialog's plain Edit");
    expect(!isFileNameField({ "WorkerW", "ReBarWindow32", "Address Band Root", "msctls_progress32", "ComboBoxEx32", "ComboBox", "Edit" }),
           "the address bar being typed in isn't it");
    expect(!isFileNameField({ "WorkerW", "ReBarWindow32", "UniversalSearchBand", "Search Box", "Edit" }), "nor search");
    expect(!isFileNameField({ "ComboBoxEx32", "ComboBox" }), "only an Edit takes the text");
    expect(!isFileNameField({}), "nothing isn't");
    const std::vector<std::string> address{ "WorkerW", "ReBarWindow32", "Address Band Root", "msctls_progress32", "ComboBoxEx32", "ComboBox", "Edit" };
    expect(isAddressField(address) && !isFileNameField(address), "the address bar being typed in is the address field");
    expect(!isAddressField({ "ComboBoxEx32", "ComboBox", "Edit" }) && !isAddressField({ "WorkerW", "ReBarWindow32", "Address Band Root", "msctls_progress32" }),
           "the File name box isn't, nor the bar while it shows its crumbs");

    // Where its island is. A 1920x1080 monitor with a 48-high taskbar; a 600x500 canvas, a 260x28 pill.
    const Rect work{ 0, 0, 1920, 1032 };
    const Vec2 canvas{ 600, 500 }, pill{ 260, 28 };
    const float card = tokens().pickerCardRoom, gap = tokens().pickerFloatGap;
    const std::optional<Rect> none; // the file list: not found
    Rect dialog{ 500, 200, 900, 600 }; // its bottom at 800: 232 under it
    const Rect list{ 700, 300, 680, 400 }; // in it, from 300 down to 700
    // Where the island's fixed edge is on the screen.
    auto edge = [](const DialogPlace& p) { return p.origin.y + p.line; };

    // With the file list found: a floating pill inside the list's bottom, clear of the scrollbar, growing upward.
    DialogPlace low = placeByDialog(dialog, list, work, canvas, pill, false);
    expect(low.floating && low.above && edge(low) == 700 - gap && low.origin.x == 650, "floating inside, standing pickerFloatGap above the list's bottom, centred on the dialog");
    expect(placeByDialog(dialog, list, work, canvas, pill, true) == low, "...its card opens upward from there");
    DialogPlace high = placeByDialog(dialog, list, work, canvas, pill, false, { .top = true });
    expect(high.floating && !high.above && edge(high) == 300 + gap, "at the top: hanging pickerFloatGap inside the list's top edge, its card opening down");
    // One layer for both places: going between them never moves a window.
    expect(high.origin == low.origin && high.height == low.height, "the layer is the same at either end");
    expect(low.origin.y <= 700 - gap - canvas.y && low.origin.y + low.height >= 300 + gap + canvas.y, "...and takes in a card's height from each");
    DialogPlace leaning = placeByDialog(dialog, list, work, canvas, pill, false, { .pull = 10 });
    expect(leaning.origin == low.origin && leaning.height == low.height && edge(leaning) == edge(low) - 10, "leaning up from the bottom: the island moves in the layer, 10 px");
    expect(edge(placeByDialog(dialog, list, work, canvas, pill, false, { .top = true, .pull = 10 })) == edge(high) + 10, "...and down from the top");
    const Rect longList{ 700, 100, 680, 800 };
    DialogPlace inTall = placeByDialog({ 500, 10, 900, 1022 }, longList, work, canvas, pill, false);
    expect(inTall.origin.y == 100 + gap && inTall.height == 800 - 2 * gap && edge(inTall) == 900 - gap, "a list taller than a card: the layer is the list's, less the gaps");
    // ...where the user put it sideways (decision 186).
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .shift = 100 }).origin.x == 750, "dragged right: that far from the middle");
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .shift = 1000 }).origin.x == 650 + (450 - 130 - gap), "...kept inside the dialog");
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .shift = -1000 }).origin.x == 650 - (450 - 130 - gap), "...on either side");

    // A drag of it. The pill's middle is at 310 + gap at the top and 690 - gap at the bottom; half way is 500.
    const float lean = tokens().pickerPullMax, slack = tokens().dragStartDistance;
    const float lowY = 700 - gap - 14, highY = 300 + gap + 14, middle = 500;
    SpotDrag d = dragSpot({}, 80, lowY, dialog, list, pill);
    expect(d.spot == DialogSpot{ .shift = 80 } && !d.moved, "sideways it follows the pointer");
    expect(dragSpot({}, 5000, lowY, dialog, list, pill).spot.shift == 450 - 130 - gap, "...as far as the dialog's edge");
    d = dragSpot({}, 0, (lowY + middle) / 2, dialog, list, pill);
    expect(!d.moved && !d.spot.top && d.spot.pull == lean / 2, "upward it only leans, the further the more");
    expect(dragSpot({}, 0, lowY + 60, dialog, list, pill).spot.pull == 0, "away from the other end: not at all");
    d = dragSpot({}, 30, middle - slack - 1, dialog, list, pill);
    expect(d.moved && d.spot.top && d.spot.shift == 30, "the pointer over the middle of the way: it's at the top, where it is sideways");
    expect(d.spot.pull > lean * 0.9f, "...leaning back toward the bottom: the pointer is still near the middle");
    // Back over the middle, it comes back: no further than it went (the first build measured the way back from where it crossed).
    d = dragSpot({ .top = true }, 0, middle + slack + 1, dialog, list, pill);
    expect(d.moved && !d.spot.top, "the pointer back under the middle: it's at the bottom again");
    expect(!dragSpot({ .top = true }, 0, middle + slack - 1, dialog, list, pill).moved && !dragSpot({}, 0, middle - slack + 1, dialog, list, pill).moved,
           "on the line itself nothing changes: it doesn't go to and fro");
    expect(dragSpot({ .top = true }, 0, highY, dialog, list, pill).spot == DialogSpot{ .top = true }, "the pointer at the top: upright there");
    expect(!dragSpot({}, 0, 0, dialog, { 700, 300, 680, 2 * gap + 28 }, pill).moved, "a list no taller than the pill: nowhere to go");

    // Kept between runs: how far sideways, and which end.
    expect(formatSpot({ .shift = -120.4f, .top = true, .pull = 9 }) == "-120 top" && formatSpot({ .shift = 30 }) == "30 bottom", "as text: whole pixels and its end, not its lean");
    expect(parseSpot("-120 top") == DialogSpot{ .shift = -120, .top = true } && parseSpot("30 bottom") == DialogSpot{ .shift = 30 }, "...and back");
    expect(parseSpot("45") == DialogSpot{ .shift = 45 }, "a number alone, as it was first kept: that far sideways, at the bottom");
    expect(parseSpot("") == DialogSpot{} && parseSpot("top") == DialogSpot{} && parseSpot("nan top") == DialogSpot{}, "unreadable: the middle of the bottom");

    // The file list not found: by the room around the dialog, in a layer the canvas's size.
    const Rect tall{ 500, 10, 900, 1022 };
    auto hung = [&](Vec2 origin) { return DialogPlace{ origin, canvas.y, 0, false }; };
    expect(placeByDialog(dialog, none, work, canvas, pill, false) == hung({ 650, 800 }), "from the dialog's bottom edge, centred on it");
    expect(placeByDialog(dialog, none, work, canvas, pill, false, { .shift = 100, .top = true }) == hung({ 650, 800 }), "...whatever the user's spot says");
    expect(placeByDialog({ 500.4f, 200, 901, 600.3f }, none, work, canvas, pill, false).origin == Vec2{ 651, 800 }, "...on whole pixels");
    expect(placeByDialog(dialog, none, work, canvas, pill, true) == hung({ 650, 1032 - card }), "a card that doesn't fit under it moves up over the dialog");
    expect(placeByDialog({ 500, 0, 900, 400 }, none, work, canvas, pill, true) == hung({ 650, 400 }), "a card that fits stays under it");
    expect(placeByDialog({ 500, 404, 900, 600 }, none, work, canvas, pill, false) == hung({ 650, 1004 }), "just room under it: under it");
    expect(placeByDialog({ 500, 405, 900, 600 }, none, work, canvas, pill, false) == DialogPlace{ { 650, 405 - 500 }, canvas.y, canvas.y, true },
           "a pixel short: standing on the dialog's top edge, the layer's bottom on it");
    expect(placeByDialog({ 500, 405, 900, 600 }, none, work, canvas, pill, true) == placeByDialog({ 500, 405, 900, 600 }, none, work, canvas, pill, false),
           "...and its card opens there too, upward: the layer doesn't move");
    expect(placeByDialog(tall, none, work, canvas, pill, false) == hung({ 650, 10 }),
           "no room above either (a dialog as tall as the screen): inside it, hung from its top edge, over the title bar");
    expect(placeByDialog({ 0, -8, 1920, 1048 }, none, work, canvas, pill, false).origin == Vec2{ 660, 0 }, "a maximized dialog, its frame past the screen: from the screen's top");
    expect(placeByDialog({ -200, 200, 900, 600 }, none, work, canvas, pill, false).origin.x == 0, "a dialog half off the left edge: kept on the screen");
    expect(placeByDialog({ 1500, 200, 900, 600 }, none, work, canvas, pill, false).origin.x == 1320, "...and off the right");
    expect(placeByDialog({ 2100, 200, 900, 600 }, none, { 1920, 0, 1920, 1032 }, canvas, pill, false).origin.x == 2250, "on whichever monitor the dialog is");
    expect(placeByDialog(dialog, none, { 0, 0, 500, 1032 }, canvas, pill, false).origin.x == 0, "a screen narrower than the canvas: from its left edge");
    expect(placeByDialog({ 500, 0, 900, 300 }, none, { 0, 0, 1920, 400 }, canvas, pill, true).origin.y == 0, "a screen shorter than the card: never above its top");

    // Standing: the scene's bottom edge on a line, whatever its size.
    Scene resting{ .size = { 260, 36 }, .offset = { 170, 0 } };
    Scene stood = standingOn(resting, 500);
    expect(stood.standing && stood.offset == Vec2{ 170, 464 } && stood.size == resting.size, "a standing pill: its bottom on the line, where it was sideways");
    Scene open{ .size = { 480, 300 }, .offset = { 60, 0 } };
    expect(standingOn(open, 500).offset == Vec2{ 60, 200 }, "...and its card grows upward from the same line");
    expect(!resting.standing, "hanging is as it was");
    expect(hangingFrom(resting, 24).offset == Vec2{ 170, 24 } && !hangingFrom(resting, 24).standing, "hanging from a line lower in the layer: its top there");
}

} // namespace cup::test
