#pragma once
// A card's or a window's toasts, stacked (decision 208): a new one comes in at
// the bottom and pushes the others up instead of replacing them, each with its
// own clock (toast.h), held, clicked away or answered one by one. Pure.

#include "core/hit_test.h"
#include "core/island.h"
#include "core/layout.h"
#include "core/slot_layout.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cup {

// The toasts on this card, oldest first; none: its card isn't the shown one.
const std::vector<Toast>* toastsOn(const IslandState& state, const std::string& activityId);

// `toast` comes in at the bottom as `id`, started now. Past toastStackMax the
// oldest goes. An older one with the same action loses its button: the
// provider's Undo now means the new one, so the old one's would undo the wrong
// thing. It stays as a note, going no later than a note would from now.
void pushToast(std::vector<Toast>& stack, Toast toast, std::uint64_t id, Ms now);
// Each true if it changed the stack.
bool closeToast(std::vector<Toast>& stack, std::uint64_t id);
bool holdToast(std::vector<Toast>& stack, std::uint64_t id, bool held, Ms now);
bool expireToasts(std::vector<Toast>& stack, Ms now);   // those whose time is up go
std::optional<Ms> toastsEnd(const std::vector<Toast>& stack); // when the next goes by itself
// The newest with this button (its action was clicked): that one goes.
std::optional<std::uint64_t> toastWithAction(const std::vector<Toast>& stack, const std::string& actionId);

// A toast's keys: its pill's is "toast/<id>" (press feedback, kToastDismiss);
// its text's and button's start with it.
std::string toastKey(std::uint64_t id);
std::optional<std::uint64_t> toastIdOf(const std::string& key); // any toast key's id
bool isToastPill(const std::string& key);
// kToastDismiss's id (Action::text).
std::optional<std::uint64_t> dismissedToast(const Action& action);

// Laid out, newest at the bottom (`bottom`, as one toast is), the older ones
// above it, toastStackGap apart. All are as tall (decision 200). Only the
// bottom one slides (ToastScene::slide): one above it that goes fades in place.
std::vector<ToastScene> placeToasts(const std::vector<Toast>& stack, const Source& source, Vec2 cardSize, float bottom, Ms now,
                                    const MeasureText& measure, TextStyle style = TextStyle::Caption);
// The one under `point` (their coordinates), if any; and what a click there is.
const ToastScene* toastAt(const std::vector<ToastScene>& toasts, Vec2 point);
std::optional<Hit> toastsHit(const std::vector<ToastScene>& toasts, Vec2 point);

} // namespace cup
