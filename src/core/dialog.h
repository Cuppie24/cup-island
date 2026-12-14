#pragma once
// The host's dialog (decision 020): what it shows in place of a card's
// content while a provider's question is open. Pure.

#include "core/island.h"

namespace cup {

// The dialog's own buttons. Reserved action names: the app answers the
// dialog instead of routing them to the card's provider.
inline constexpr const char* kDialogConfirm = "dialog.confirm";
inline constexpr const char* kDialogCancel = "dialog.cancel";
inline constexpr const char* kDialogSecond = "dialog.second"; // a window question's second answer (Dialog::secondLabel)
inline constexpr const char* kDialogChoice = "dialog.choice."; // + an index: one of a window question's choices picked (Dialog::choices)
inline constexpr const char* kDialogField = "dialog.field"; // a window question's field (Dialog::field): never sent, its text rides on the confirm

// Title, message, then Cancel and the confirm button, centred.
Content dialogContent(const Dialog& dialog);

// The dialog over this card, if one is open.
const Dialog* dialogOver(const IslandState& state, const std::string& activityId);

} // namespace cup
