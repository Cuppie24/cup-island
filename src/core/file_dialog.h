#pragma once
// A file dialog (Windows' Open or Save) in front of the user, and the island
// of its own that hangs from it (decision 181): a second island, with one
// card, Search picking a file for the dialog. Pure: the platform gathers
// window facts (class names, rectangles) and moves the windows; this decides.

#include "core/geometry.h"

#include <optional>
#include <string>
#include <vector>

namespace cup {

// --- Which window is one ----------------------------------------------------
// `windowClass`: the foreground window's own; `inside`: its descendants'.
// Windows has no event for "a file dialog opened", but both kinds are a
// dialog ("#32770") with Explorer's file view in it.
bool isFileDialog(const std::string& windowClass, const std::vector<std::string>& inside);
// A dialog that isn't one yet: old-style dialogs build their file view after
// they're shown, so the platform looks once more, pickerRecheck later.
bool mayBecomeFileDialog(const std::string& windowClass, const std::vector<std::string>& inside);
// `chain`: the classes from the dialog's child down to a control. True for
// its "File name" field: an Edit that isn't the address bar's or search's.
bool isFileNameField(const std::vector<std::string>& chain);
// ...and for its address bar while it's being typed in (an Edit only then):
// where a folder's path, entered, takes the dialog without confirming it.
bool isAddressField(const std::vector<std::string>& chain);

// --- Where its island hangs --------------------------------------------------
// The island's render layer there: `canvas` big, the island centred along its
// top edge, as on a screen.
struct DialogPlace {
    Vec2 origin;        // the layer's top left corner, screen pixels, on whole ones
    // Standing on the dialog's top edge instead of hanging from its bottom
    // one: the layer's bottom edge is the dialog's top, and the island is
    // laid out standing on it (layout.h: standingOn), growing upward.
    bool above = false;
    // Inside the dialog, touching none of its edges: a pill round all over,
    // with no flares (Scene::floating). Standing too: it grows upward.
    bool floating = false;
    bool operator==(const DialogPlace&) const = default;
};
// `dialog`: its frame; `listBottom`: the bottom edge of its file list (screen
// pixels), if the platform found it; `workArea`: its monitor less the
// taskbar; `pillHeight`: the resting island's.
//   - Centred on the dialog, and kept on the screen sideways.
//   - With the file list found it floats inside the dialog, always: a round
//     pill pickerFloatGap above the bottom of the list (clear of the list's
//     scrollbar), standing, so its card opens upward over the list. The rest
//     is for a dialog whose list wasn't found:
//   - It hangs from the dialog's bottom edge. With no room for the pill
//     between there and the bottom of the work area, it stands on the
//     dialog's top edge instead, and its card opens upward from there, as
//     far as the screen goes.
//   - With no room above either (a dialog as tall as the screen), it hangs
//     inside, from the dialog's top edge, over the title bar, opening down.
//   - Hanging under the dialog, an open card needs pickerCardRoom above the
//     bottom of the work area: it moves up over the dialog's lower part to have it.
DialogPlace placeByDialog(Rect dialog, std::optional<float> listBottom, Rect workArea, Vec2 canvas, float pillHeight, bool cardOpen);

} // namespace cup
