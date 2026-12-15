#pragma once
// The host's toast (decision 071): a short note with one action floating over
// the bottom of its card, above its content, gone by itself after a while. Pure.

#include "core/hit_test.h"
#include "core/island.h"
#include "core/layout.h"
#include "core/slot_layout.h"

#include <optional>

namespace cup {

// A click on the toast's pill, off its button, sends it away (decision 200).
// The host's: it never reaches the provider. Action::text is the toast's id;
// the hit's key its pill's (toastKey, toast_stack.h), for its press feedback.
inline constexpr const char* kToastDismiss = "toast.dismiss";

// The pointer on it holds it (decision 199): its clock stops with the time it
// has left and runs on from there once the pointer leaves. Started: its
// duration from now: toastDuration with a button, toastNoteDuration for a
// note alone (decision 204).
void startToast(Toast& toast, Ms now);
void holdToast(Toast& toast, bool held, Ms now);
// When it goes by itself; none while it's held.
std::optional<Ms> toastEnd(const Toast& toast);
bool toastDone(const Toast& toast, Ms now);

// What a click at `point` (the toast's coordinates) on it is: its button's,
// else the pill's own (kToastDismiss, key toastKey(id)). None off it.
std::optional<Hit> toastHit(const ToastScene& toast, Vec2 point);

// Its countdown bar's frame, full (decision 204), in a pill `size` with corners
// `radius`: on the inside of its edge (dividerThickness) along its bottom, and
// no longer than reaches the curve of its ends, so its own round ends sit in
// them, drawn smooth, never cut by them.
Rect toastBarFrame(Vec2 size, float radius);

// Where it floats: a pill as wide as its icon (ToastKind, decision 208), text and button (at most the card's
// width less its padding), centred, its bottom `bottom` (the content's
// bottom edge); its text quiet and its action a button in it. Always a
// button's height, button or not: every toast is as tall (decision 200). It slides up
// into place from just below the card's bottom edge (ToastScene::slide).
// `style`: its text's, Caption on the island, WindowCaption in a window (decision 212).
ToastScene placeToast(const Toast& toast, const Source& source, Vec2 cardSize, float bottom, Ms now, const MeasureText& measure,
                      TextStyle style = TextStyle::Caption);

} // namespace cup
