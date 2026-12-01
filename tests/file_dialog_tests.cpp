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

    // With the file list found: a floating pill inside the list's bottom, clear of the scrollbar, growing upward.
    expect(placeByDialog(dialog, list, work, canvas, pill, false) == DialogPlace{ { 650, 700 - gap - 500 }, true, true },
           "floating inside, its bottom pickerFloatGap above the list's, centred on the dialog");
    expect(placeByDialog(dialog, list, work, canvas, pill, true) == placeByDialog(dialog, list, work, canvas, pill, false), "...its card opens upward from there");
    const Rect tall{ 500, 10, 900, 1022 };
    expect(placeByDialog(tall, Rect{ 700, 100, 680, 800 }, work, canvas, pill, false) == DialogPlace{ { 650, 900 - gap - 500 }, true, true },
           "in a dialog as tall as the screen too");
    // ...where the user put it (decision 186).
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .shift = 100 }).origin == Vec2{ 750, 700 - gap - 500 }, "dragged right: that far from the middle");
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .shift = 1000 }).origin.x == 650 + (450 - 130 - gap), "...kept inside the dialog");
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .shift = -1000 }).origin.x == 650 - (450 - 130 - gap), "...on either side");
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .top = true }) == DialogPlace{ { 650, 300 + gap }, false, true },
           "at the top: hanging inside the list's top edge, its card opening down");
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .pull = 10 }).origin.y == 700 - gap - 500 - 10 &&
               placeByDialog(dialog, list, work, canvas, pill, false, { .top = true, .pull = 10 }).origin.y == 300 + gap + 10,
           "leaning toward the other end while dragged");

    // A drag of it.
    const float halfway = (400 - 2 * gap - 28) / 2, lean = tokens().pickerPullMax;
    SpotDrag d = dragSpot({}, { 80, 0 }, dialog, list, pill);
    expect(d.spot == DialogSpot{ .shift = 80 } && !d.moved, "sideways it follows the pointer");
    expect(dragSpot({ .shift = 80 }, { 5000, 0 }, dialog, list, pill).spot.shift == 450 - 130 - gap, "...as far as the dialog's edge");
    d = dragSpot({}, { 0, -halfway / 2 }, dialog, list, pill);
    expect(!d.moved && !d.spot.top && d.spot.pull == lean / 2, "upward it only leans, the further the more");
    expect(dragSpot({}, { 0, 60 }, dialog, list, pill).spot.pull == 0, "away from the other end: not at all");
    d = dragSpot({}, { 30, -halfway }, dialog, list, pill);
    expect(d.moved && d.spot == DialogSpot{ .shift = 30, .top = true }, "carried half the way up: it's at the top, where it is sideways");
    // ...and glides there: pulled back by `travel`, it's exactly where it was, leaning.
    float before = placeByDialog(dialog, list, work, canvas, pill, false, { .pull = lean }).origin.y + (canvas.y - pill.y); // its top, standing
    expect(placeByDialog(dialog, list, work, canvas, pill, false, { .top = true, .pull = d.travel }).origin.y == before,
           "its travel is the way from where it leaned to its new place");
    d = dragSpot({ .top = true }, { 0, halfway - 1 }, dialog, list, pill);
    expect(!d.moved && d.spot.top && d.spot.pull > lean * 0.9f, "from the top, down: a pixel short it still only leans");
    expect(dragSpot({ .top = true }, { 0, halfway }, dialog, list, pill).moved, "...and at half the way it's back at the bottom");

    // Let go while leaning: back upright over pickerSettle, most of the way early.
    const Ms settle{ 320 };
    expect(easedOut(40, Ms{ 0 }, settle) == 40 && easedOut(40, settle, settle) == 0 && easedOut(40, settle * 3, settle) == 0,
           "from all of the way to none, and none after");
    expect(easedOut(40, settle / 2, settle) == 5 && easedOut(40, settle / 4, settle) < 20, "eased out: half the time, an eighth of the way left");
    expect(easedOut(40, Ms{ 100 }, Ms{ 0 }) == 0, "over no time: there at once");

    // The file list not found: by the room around the dialog.
    expect(placeByDialog(dialog, none, work, canvas, pill, false) == DialogPlace{ { 650, 800 }, false }, "from the dialog's bottom edge, centred on it");
    expect(placeByDialog(dialog, none, work, canvas, pill, false, { .shift = 100, .top = true }) == DialogPlace{ { 650, 800 }, false }, "...whatever the user's spot says");
    expect(placeByDialog({ 500.4f, 200, 901, 600.3f }, none, work, canvas, pill, false).origin == Vec2{ 651, 800 }, "...on whole pixels");
    expect(placeByDialog(dialog, none, work, canvas, pill, true) == DialogPlace{ { 650, 1032 - card }, false },
           "a card that doesn't fit under it moves up over the dialog");
    expect(placeByDialog({ 500, 0, 900, 400 }, none, work, canvas, pill, true) == DialogPlace{ { 650, 400 }, false }, "a card that fits stays under it");
    expect(placeByDialog({ 500, 404, 900, 600 }, none, work, canvas, pill, false) == DialogPlace{ { 650, 1004 }, false }, "just room under it: under it");
    expect(placeByDialog({ 500, 405, 900, 600 }, none, work, canvas, pill, false) == DialogPlace{ { 650, 405 - 500 }, true },
           "a pixel short: standing on the dialog's top edge, the layer's bottom on it");
    expect(placeByDialog({ 500, 405, 900, 600 }, none, work, canvas, pill, true) == placeByDialog({ 500, 405, 900, 600 }, none, work, canvas, pill, false),
           "...and its card opens there too, upward: the layer doesn't move");
    expect(placeByDialog(tall, none, work, canvas, pill, false) == DialogPlace{ { 650, 10 }, false },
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
}

} // namespace cup::test
