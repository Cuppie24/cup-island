# 204: The countdown bar's round ends, and notes without one

Status: Accepted (amends 199). The look on Windows needs a run.

**Context.** Decision 199's bar ran the toast's full width and was cut by a
geometric clip shaped like the pill. Composition doesn't antialias a clip, so
where the bar met the pill's round ends it came out stepped ("pixelated").
And every toast counted down 5 s with a bar, even one that only said
something ("“Animations” copied as Markdown") with nothing to act on.

**Decision.**
- The bar is a shape of its own with round ends (radius half its height),
  drawn smooth like the pill. It rests on the inside of the pill's edge along
  its bottom, and is only as long as reaches the curve of the pill's ends: each
  round end's tip sits on that curve (`toastBarFrame`, toast.h; core works it
  out, `ToastScene::bar`). No clip.
- It counts down by shortening from the right (the geometry's Size), not by a
  scale, which would squash its round ends.
- A toast with no button is a note. It goes after `toastNoteDuration` (2.5 s)
  and has no bar. A toast with a button (Undo) keeps `toastDuration` (5 s) and
  its bar. Hover still holds either (decision 199), and a click still sends
  either away (decision 200).

**Consequences.** `ToastScene::bar` is empty for a note, and the platform
hides the bar then.
