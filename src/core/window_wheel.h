#pragma once
// A chip's wheel in a window (Button::wheel, decision 213), pure. A click on a chip with a wheel
// opens it over the chip instead of sending the chip's action; the app keeps which one is open
// (the chip's action) and asks these where it goes, what a scroll, a key or a click on it means.
// Each step sends the chip's action at once, the option's index in Action::value, so the chip and
// what it sets change as it turns; the provider republishes, and the wheel follows its `picked`.

#include "core/window_layout.h"

#include <optional>
#include <string>

namespace cup {

// The chip a click on `hit` would open a wheel for: its action. None: not a chip with a wheel, or dim.
std::optional<std::string> wheelChipOf(const WindowScene& scene, const std::string& actionId);

// Laid out over its chip, centred on it, wheelGap above it (below it where the pane has no room
// above), kept in the pane. None: its chip is gone, dim, or has no wheel any more: it closes.
std::optional<WheelScene> placeWheel(const WindowScene& scene, const std::string& chipAction);

// What turning it `steps` options on (negative: back) sends: the chip's action with the new
// index, kept within the options. None: already at that end.
std::optional<Action> wheelStep(const WindowScene& scene, const WheelScene& wheel, int steps);
// ...and picking option `index` outright (a click on it).
std::optional<Action> wheelPick(const WindowScene& scene, const WheelScene& wheel, std::size_t index);

// The option drawn under `point` (window coordinates), resting at `picked`. None: not on one.
std::optional<std::size_t> wheelOptionAt(const WheelScene& wheel, Vec2 point);

// A mouse wheel's or touchpad's turn, in notches (positive: away from the user), carried over
// between calls in `rest`: whole options to step, towards the user being on (later, longer
// options), as a list scrolls. A touchpad's fine turns add up to a step.
int wheelSteps(float notches, float& rest);

} // namespace cup
