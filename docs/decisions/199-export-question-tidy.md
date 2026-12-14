# 199: The export question, tidied: a Format label, Copy and Save file as pills, ✕ in the corner

Status: Accepted (amends 197).

**Context.** The export question as shipped in 0.16.12 (decision 197) read as
three text buttons of one weight ("Cancel", "Copy to clipboard", "Export")
under an unlabelled picker, the count as a sentence. Nothing said which
answer was the main one. Of four redesigns on the design canvas ("Export a
group"), the owner picked "1 · Tidy".

**Decision.** The same parts, arranged:
- The title, its count under it as a caption ("4 tasks, 1 done"), and a
  quiet ✕ at the title's end, which is Cancel (Esc still cancels too).
- "Format", a caption, over the formats; the Segments as wide as the panel's
  content (`Segments::wide` in a `Row::even`).
- Then two pills sharing the row equally: **Copy** (quiet, `tileColor`, the
  copy glyph) and **Save file** (filled in `buttonColor`, its glyph and label
  in `islandColor`, the download glyph). Save file is last and Enter's.
- A pill is a new `Button` kind (`Button::pill`, `filled`): its glyph then
  its label, centred together on a rounded fill `pillButtonHeight` (36)
  tall, at least `pillButtonPadding` in from each end. In a `Row::even` it
  takes its whole share. Its fill shows the hover (a quiet one brightens to
  `tabSelectedColor`, a filled one softens as a primary does), so it has no
  hover shape of its own.
- Any window question can ask for this with `Dialog::pills` (plus
  `confirmGlyph`, `secondGlyph` and `choicesLabel`).

**Consequences.** The island's own dialog (decision 020) is unchanged: pills
are for window questions. Tokens: `pillButtonHeight`, `pillButtonPadding`,
`pillGlyphSize`, `pillGlyphGap`.
