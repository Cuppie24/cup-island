#pragma once
// Only one Cup Island per Windows session (decision 021): a second launch
// asks the running island to show itself, or to open the app of its own it
// was launched as (decision 198), then exits.

#include "platform/win.h"

namespace cup::platform {

// Call first thing in main(), before the log is opened. true: this process
// is the island. false: one is already running; it has been asked to show
// itself (`ownApp` -1) or to open app number `ownApp` (providers/own_apps.h),
// and this process should exit without touching anything shared.
bool becomeTheOnlyInstance(int ownApp = -1);

// The message the running island's interaction window receives when another
// launch asks it to show itself.
UINT showYourselfMessage();
// ...or to open an app of its own: wParam is its number.
UINT openOwnAppMessage();

} // namespace cup::platform
