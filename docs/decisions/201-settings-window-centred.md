# 201: Settings in a bigger window, its pages in the middle

Status: Accepted (amends 104). The [WinUI settings window](../winui-settings.md)
now uses this size class for its initial placement and remembers user resizes.

**Context.** At `windowLargeSize` (880 × 620) Settings felt small and
withdrawn on today's screens: a dark sidebar column on the left and the rows,
600 wide, beside it. Simply making the window bigger would leave the rows off
to the left with empty space on the right.

**Decision.**
- A new size class, `WindowSize::ExtraLarge` (`windowExtraLargeSize`, 1180 ×
  760). Settings opens at it, still not resizable.
- `WindowContent::centred`: the sidebar (`windowCentredSidebarWidth`, 220) and
  the page (rows up to `windowCentredPageMaxWidth`, 720) sit side by side, a
  page's padding between them, as one block centred across the window. There is
  no separate sidebar column: the whole window, title bar too, is one surface
  in `windowPaneColor` (`WindowScene::paneFill`, `sidebar` is none). The pane is the
  page's width plus its padding, so a toast centres under the rows. Page
  padding and text styles don't change. Settings is the only window that asks
  for it; a rail ignores it.
- Narrower than that block, it starts at the left and the page gives way, as
  any window's page does.
- Every window's first or remembered size is now no bigger than its screen's
  work area (never under its minimum): a 1180 × 760 window at 150 % is 1770 ×
  1140 px, taller than a 1080p work area, and on a 1366 × 768 laptop the
  taskbar leaves about 728 px. Before, the window kept its size and only its
  top-left was kept on the screen.

**Consequences.** The platform paints the pane's colour at `paneFill` instead
of the pane's own rect. A saved size bigger than its screen (a monitor that
changed) now opens shrunk to fit rather than hanging off the edge.
