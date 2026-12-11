# 192: Music colours can stay off the small island

Status: Accepted

**Context.** With "Colours from music" on (decision 052), the whole island
takes the playing cover's colours, the small pill included. Some people want
the small pill, which sits on screen all the time, to keep their theme's
colours, and the music's only when they open the island.

**Decision.**
- **A switch on the Music colours page**, under "Colours from music": "In the
  small island". **On by default**, so nothing changes for anyone who doesn't
  touch it. Kept in the store (`compactcolours`: "on"/"off"; nothing saved =
  on). Shown only while Colours from music is on: off, there's nothing for it
  to do. An announced setting (decision 048).
- **"The small island" is Compact and Split** (`mode(state)`), the resting
  pill and its bubble. Off, `wantedTint` asks for nothing there, so it's in
  the theme's colours; opened (Expanded, an alert), the music's, as before.
- **Closing back to the small pill, the theme comes back at once**, like
  pausing (decision 058): `nextTint` gets nothing asked for and nothing
  coming. The colour fade (decision 053) smooths it.
- The provider hands the choice to the app (`SettingsHooks::setCompactColours`),
  which passes it to `wantedTint`. `reduce()` doesn't change, so no scenario
  line: `tests/cover_tests.cpp` covers the rule.

**Consequences.** `tests/settings_new_tests.cpp` covers the default, the
row's visibility, the toggle, its save and the restart. The look of the
fade on opening and closing needs a Windows run.
