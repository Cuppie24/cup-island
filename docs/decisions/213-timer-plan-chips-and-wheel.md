# 213: The timer's plan is two chips, each with a wheel

Status: Accepted. Needs a run on Windows to see.

**Context.** Focus and break lengths lived on a Settings page of their own,
with Less/More buttons, next to the days off. Setting up a session meant
leaving the timer. Of the mockups (boards A–N on the design canvas), the
user picked board M: two chips under the ring, each opening a wheel. The
days off went to Statistics, where the week they shape is shown.

**Decision.**
- The timer page's stage gets a fourth row: a "Focus" and a "Break" chip
  (`Button::dot`, `value`, `wheel`; drawn by `paintChip`, sized by
  `chipParts`). A chip's value column is as wide as its widest option, so
  it doesn't change width as the wheel turns. Chips are dim while a session
  runs.
- Pressing a chip opens its wheel (`Shown::wheel`, placed by `placeWheel`
  the way a card's menu is placed by decision 142). The wheel is above the
  chip, or below if there's no room. The mouse wheel, arrows, Home/End and
  PgUp/PgDn turn it, and clicking a row picks it. Every step commits at
  once (`plan.focus.pick` / `plan.break.pick`, value = option index), and
  the provider republishes. Esc, Enter, Space, Tab, a click on the picked
  row or a click outside closes it.
- `WheelLayer` draws it. Each option has two surfaces: WheelValue and
  WheelPicked. Expressions on the column's Offset cross-fade them, so the
  picked row is sharp at full size and no bitmap is scaled. The column
  glides on an implicit Offset animation (`wheelScrollDuration`), and a
  quick turn carries on from mid-glide. It grows from the chip and shrinks
  back into it (`wheelOpenDuration`, `wheelCloseDuration`).
- Big screens (decision 209): `scaled()` sets `Button::scale`, so chips and
  their wheel grow with the stage.
- The Settings page is gone. "Days off" is a section of Statistics.
- Steps (bars and dots) and chips cross-fade when they change
  (`fadeInSurface`, `stepFadeDuration`). A large Dial's ring fades to
  `stepDoneColor` on pause and back when it resumes.

**Consequences.** Core tests cover the chips, the wheel's placement, steps
and picks. The drawing (WheelLayer, the fades) can only be checked by a
run on Windows.
