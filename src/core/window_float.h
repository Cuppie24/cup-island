#pragma once
// A window's floating pill (WindowContent::floating, decision 202): a running
// timer kept in sight over the pane's bottom-right corner while another page
// is open. Part of windowLayout; pure. Drawn like a window's toast, which
// is a pill over the page too (decision 121).

#include "core/layout.h"
#include "core/slot_layout.h"
#include "core/window_content.h"

#include <optional>

namespace cup {

// Its items in a pill windowFloatHeight tall, windowFloatInset in from the
// pane's bottom-right corner (pane coordinates, unscrolled): the leading ones
// (a ring windowFloatRingSize square), a thin line, then the buttons. As wide
// as they are. Keys start "float.". It slides up from the pane's bottom edge.
ToastScene placeWindowFloat(const WindowFloat& pill, Vec2 pane, const Source& source, Ms now, const MeasureText& measure);

// Whether a key is one of the pill's items: its hover and press are drawn there.
bool isFloatKey(const std::string& key);

} // namespace cup
