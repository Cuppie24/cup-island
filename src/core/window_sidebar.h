#pragma once
// The sidebar of a window with pages (decisions 117, 202, 206): its title,
// the toggle when it collapses, an entry per page. Part of windowLayout; pure.

#include "core/layout.h"
#include "core/window_content.h"
#include "core/window_layout.h"

namespace cup {

// The sidebar: the window's title over an entry per page, each its glyph
// and name; or, as a rail, the glyphs alone (decision 117). Pages atFoot
// stack up from its bottom. Collapsible (decision 202): the title a heading
// lifted into the title bar's bottom, the toggle at its right; collapsed, the
// toggle alone at the rail's top, at the same height.
// `x`, `width`: where it is (centred, decision 201: in the window's middle, not its own column).
// Returns its right edge.
float placeSidebar(WindowScene& s, const OpenWindow& w, float bar, float x, float width, Ms now, const MeasureText& measure);

} // namespace cup
