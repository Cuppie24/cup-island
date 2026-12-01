#pragma once
// When the island is put back on its monitor after Windows says the displays
// changed (decision 187). Windows says so in bursts: a game entering
// exclusive fullscreen sent 380 changes in 106 s, and a monitor waking
// reports itself in steps. Acting on each one kept the UI thread from its
// own messages for 90 s. So a change is only noted, and acted on once: when
// the displays have been quiet for displaySettle, and never while a
// fullscreen app hides the island (its windows are left alone under a game).
// Pure: the app says what happened and when, and arms a timer for `due`.

#include "core/tokens.h"

#include <optional>

namespace cup {

struct DisplaySettle {
    std::optional<Ms> due; // act at this time, unless something changes again first
    bool held = false;     // changed while the island was hidden: act once it shows
    bool redraw = false;   // the screen came back: everything is drawn again too
};

// Windows reported a display change: a mode, a monitor, an arrangement.
DisplaySettle displaysChanged(DisplaySettle settle, Ms now, bool hidden, const Tokens& tokens);

// The screen came back on, or the PC woke: taken as a change, and what's
// shown is drawn again (it was last drawn for a screen that was off).
DisplaySettle screenBack(DisplaySettle settle, Ms now, bool hidden, const Tokens& tokens);

// The island hid for a fullscreen app, or shows again: what was noted waits, or starts settling.
DisplaySettle hiddenChanged(DisplaySettle settle, Ms now, bool hidden, const Tokens& tokens);

struct Settled {
    bool place = false;  // put the island back on its monitor
    bool redraw = false; // ...and draw everything again
};

// The timer fired: what to do now. Nothing before `due` (the timer is armed
// again); what it returns is forgotten.
Settled takeSettled(DisplaySettle& settle, Ms now);

} // namespace cup
