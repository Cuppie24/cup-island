// Display changes are acted on once they settle (decision 187).

#include "core/display_settle.h"
#include "expect.h"

namespace cup::test {

void runDisplaySettleTests()
{
    Tokens t;
    t.displaySettle = Ms{ 500 };

    // One change: acted on once the displays have been quiet for displaySettle.
    DisplaySettle s = displaysChanged({}, Ms{ 1000 }, false, t);
    expect(s.due == Ms{ 1500 }, "a display change is due after displaySettle");
    expect(!takeSettled(s, Ms{ 1499 }).place, "not before it's due");
    expect(s.due == Ms{ 1500 }, "an early timer leaves it waiting");
    Settled done = takeSettled(s, Ms{ 1500 });
    expect(done.place && !done.redraw, "due: the island is put back, nothing redrawn");
    expect(!s.due && !s.held && !s.redraw, "and it's forgotten");
    expect(!takeSettled(s, Ms{ 9000 }).place, "nothing noted: nothing to do");

    // A burst (a game's mode changes: 380 in 106 s in a user's log, some 288 ms apart): each one puts it off, one placing at the end.
    s = {};
    Ms at{ 0 };
    for (int i = 0; i < 380; ++i) {
        at = Ms{ 288 * i };
        expect(!takeSettled(s, at).place, "nothing is placed in the middle of a burst");
        s = displaysChanged(s, at, false, t);
    }
    expect(s.due == at + Ms{ 500 }, "the burst's last change is the one that counts");
    expect(takeSettled(s, at + Ms{ 500 }).place, "one placing for the whole burst");

    // Hidden for a fullscreen app: noted, and acted on only once the island shows.
    s = displaysChanged({}, Ms{ 1000 }, true, t);
    expect(!s.due && s.held, "hidden: a change waits, with no timer");
    expect(!takeSettled(s, Ms{ 60000 }).place, "however long the game runs");
    s = hiddenChanged(s, Ms{ 60000 }, false, t);
    expect(s.due == Ms{ 60500 } && !s.held, "shown again: it settles from there");
    expect(takeSettled(s, Ms{ 60500 }).place, "and the island is put back");

    // A change just before the island hides (the game's first mode change) waits too.
    s = displaysChanged({}, Ms{ 1000 }, false, t);
    s = hiddenChanged(s, Ms{ 1100 }, true, t);
    expect(!s.due && s.held, "hiding holds what was settling");
    expect(!takeSettled(s, Ms{ 1500 }).place, "its timer does nothing while hidden");

    // Hiding and showing with nothing noted arms nothing.
    s = hiddenChanged({}, Ms{ 1000 }, true, t);
    s = hiddenChanged(s, Ms{ 2000 }, false, t);
    expect(!s.due && !s.held, "no display change: showing again places nothing");

    // The screen back on, or a wake: placed and drawn again, and a display change on top keeps the redraw.
    s = screenBack({}, Ms{ 1000 }, false, t);
    s = displaysChanged(s, Ms{ 1100 }, false, t);
    expect(s.due == Ms{ 1600 }, "a change after the wake puts it off");
    done = takeSettled(s, Ms{ 1600 });
    expect(done.place && done.redraw, "the screen back: placed and drawn again");

    // The screen back under a fullscreen app: all of it waits for the island to show.
    s = screenBack({}, Ms{ 1000 }, true, t);
    expect(!s.due && s.held && s.redraw, "woken under a game: waits");
    s = hiddenChanged(s, Ms{ 5000 }, false, t);
    done = takeSettled(s, Ms{ 5500 });
    expect(done.place && done.redraw, "shown: placed and drawn again");
}

} // namespace cup::test
