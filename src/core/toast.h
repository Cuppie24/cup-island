#pragma once
// The host's toast (decision 071): a short note with one action floating over
// the bottom of its card, above its content, gone by itself after a while. Pure.

#include "core/island.h"
#include "core/layout.h"
#include "core/slot_layout.h"

#include <optional>

namespace cup {

// The toast on this card, if one is up.
const Toast* toastOn(const IslandState& state, const std::string& activityId);

// The pointer on it holds it (decision 198): its clock stops with the time it
// has left and runs on from there once the pointer leaves. Started: its
// duration from now.
void startToast(Toast& toast, Ms now);
void holdToast(Toast& toast, bool held, Ms now);
// When it goes by itself; none while it's held.
std::optional<Ms> toastEnd(const Toast& toast);
bool toastDone(const Toast& toast, Ms now);

// Where it floats: a pill as wide as its text and button (at most the card's
// width less its padding), centred, its bottom `bottom` (the content's
// bottom edge); its text quiet and its action a button in it. It slides up
// into place from just below the card's bottom edge (ToastScene::slide).
ToastScene placeToast(const Toast& toast, const Source& source, Vec2 cardSize, float bottom, Ms now, const MeasureText& measure);

} // namespace cup
