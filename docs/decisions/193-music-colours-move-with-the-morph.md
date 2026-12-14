# 193: Opening and closing recolour with the morph

Status: Accepted (amends 192)

**Context.** With "In the small island" off (decision 192), opening the island
brings the music's colours in and closing it takes them away. That recolour
went through the usual colour fade (decision 053): 2 s at the default speed,
4 s at Slow. The card had finished opening long before its colour arrived,
and a closed pill kept fading out of the music's colours after it landed.

**Decision.** That one recolour takes the **morph's time**
(`SceneMotion::morph.duration`, the same spring the island's size follows), so
the colour arrives as the card does and leaves as the pill lands.
- `recolourWithMorph(before, after, inSmallIsland)` (core/island_tint) says
  when: the small island off, and the island going between small (Compact,
  Split) and not. A new track while it's open, or Compact to Split, keep the
  usual fade.
- `Tokens::recolorFor`, set by the app for that one commit
  (`app::setTint(tint, over)`), is what `recolorDuration` returns while set.
  `app::settleRecolor()` clears it straight after the visuals are recoloured,
  so the next cover or theme change fades at the picked speed again.
- Shorter than the recolour speeds, it isn't on `recolorEase` (decision 171):
  `recolorCurve` leaves short fades on the compositor's own curve.

**Consequences.** `tests/cover_tests.cpp` covers when it applies and the
duration. The look, and whether the colour and the size land together,
needs a Windows run.
