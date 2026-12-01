#include "core/file_dialog.h"

#include "core/tokens.h"

#include <algorithm>

namespace cup {
namespace {

bool has(const std::vector<std::string>& classes, const char* name)
{
    return std::find(classes.begin(), classes.end(), name) != classes.end();
}

constexpr const char* kDialogClass = "#32770";

} // namespace

bool isFileDialog(const std::string& windowClass, const std::vector<std::string>& inside)
{
    if (windowClass != kDialogClass) return false; // message boxes, Print and Font are dialogs too: the view tells
    // Explorer's view: in today's dialog (Vista on), and in the old-style one.
    return has(inside, "DUIViewWndClassName") || has(inside, "SHELLDLL_DefView");
}

bool mayBecomeFileDialog(const std::string& windowClass, const std::vector<std::string>& inside)
{
    return windowClass == kDialogClass && !isFileDialog(windowClass, inside);
}

bool isFileNameField(const std::vector<std::string>& chain)
{
    if (chain.empty() || chain.back() != "Edit") return false;
    // The address bar turns into an Edit when clicked, and search has one on
    // some builds: a path typed there isn't a file's name.
    for (const char* other : { "Address Band Root", "Breadcrumb Parent", "UniversalSearchBand", "Search Box" })
        if (has(chain, other)) return false;
    return true;
}

bool isAddressField(const std::vector<std::string>& chain)
{
    return !chain.empty() && chain.back() == "Edit" && has(chain, "Address Band Root");
}

namespace {

// How far from the dialog's middle the pill may be: inside the dialog, a gap from its edge.
float reach(Rect dialog, Vec2 pill)
{
    return std::max(dialog.width / 2 - pill.x / 2 - tokens().pickerFloatGap, 0.0f);
}

} // namespace

DialogPlace placeByDialog(Rect dialog, std::optional<Rect> list, Rect workArea, Vec2 canvas, Vec2 pill, bool cardOpen, DialogSpot spot)
{
    float bottom = dialog.y + dialog.height, floor = workArea.y + workArea.height;
    float shift = list ? std::clamp(spot.shift, -reach(dialog, pill), reach(dialog, pill)) : 0;
    float left = dialog.x + dialog.width / 2 + shift - canvas.x / 2;
    float room = workArea.x + workArea.width - canvas.x; // the rightmost it may start
    left = room < workArea.x ? workArea.x : std::clamp(left, workArea.x, room);
    if (list && spot.top) return { { snapEdge(left), snapEdge(list->y + tokens().pickerFloatGap + spot.pull) }, false, true };
    if (list) return { { snapEdge(left), snapEdge(list->y + list->height - tokens().pickerFloatGap - canvas.y - spot.pull) }, true, true };
    // The list not found. Which side, by the resting pill alone: a card opens where its pill is.
    bool fitsUnder = bottom + pill.y <= floor;
    bool fitsAbove = dialog.y - pill.y >= workArea.y;
    if (!fitsUnder && fitsAbove) return { { snapEdge(left), snapEdge(dialog.y - canvas.y) }, true };
    if (!fitsUnder) return { { snapEdge(left), snapEdge(std::max(dialog.y, workArea.y)) }, false };
    float top = cardOpen ? std::max(std::min(bottom, floor - tokens().pickerCardRoom), workArea.y) : bottom;
    return { { snapEdge(left), snapEdge(top) }, false };
}

SpotDrag dragSpot(DialogSpot from, Vec2 drag, Rect dialog, Rect list, Vec2 pill)
{
    DialogSpot spot = from;
    spot.shift = std::clamp(from.shift + drag.x, -reach(dialog, pill), reach(dialog, pill));
    // Toward the list's other end: up from its bottom, down from its top.
    float toward = from.top ? drag.y : -drag.y;
    float halfway = std::max(list.height - 2 * tokens().pickerFloatGap - pill.y, 2.0f) / 2;
    if (toward >= halfway) {
        spot.top = !from.top;
        spot.pull = 0;
        return { spot, true, 2 * halfway - tokens().pickerPullMax }; // between the two places, less the lean it had
    }
    spot.pull = tokens().pickerPullMax * std::clamp(toward / halfway, 0.0f, 1.0f);
    return { spot, false };
}

float easedOut(float distance, Ms since, Ms over)
{
    float whole = static_cast<float>(std::max<long long>(over.count(), 1));
    float t = std::clamp(static_cast<float>(since.count()) / whole, 0.0f, 1.0f);
    float left = (1 - t) * (1 - t) * (1 - t); // ease-out, cubic
    return distance * left;
}

} // namespace cup
