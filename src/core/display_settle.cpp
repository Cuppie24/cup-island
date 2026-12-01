#include "core/display_settle.h"

namespace cup {
namespace {

// Noted now: settling from here, or waiting for the island to show.
DisplaySettle noted(DisplaySettle settle, Ms now, bool hidden, const Tokens& tokens)
{
    settle.held = hidden;
    settle.due = hidden ? std::nullopt : std::optional<Ms>(now + tokens.displaySettle);
    return settle;
}

} // namespace

DisplaySettle displaysChanged(DisplaySettle settle, Ms now, bool hidden, const Tokens& tokens)
{
    return noted(settle, now, hidden, tokens);
}

DisplaySettle screenBack(DisplaySettle settle, Ms now, bool hidden, const Tokens& tokens)
{
    settle.redraw = true;
    return noted(settle, now, hidden, tokens);
}

DisplaySettle hiddenChanged(DisplaySettle settle, Ms now, bool hidden, const Tokens& tokens)
{
    bool waiting = settle.held || settle.due.has_value();
    return waiting ? noted(settle, now, hidden, tokens) : settle;
}

Settled takeSettled(DisplaySettle& settle, Ms now)
{
    if (!settle.due || now < *settle.due) return {};
    Settled what{ .place = true, .redraw = settle.redraw };
    settle = {};
    return what;
}

} // namespace cup
