# 219: A window's text at its own weights again

Status: Accepted (reverts 214's weights and 217's button labels; supersedes 212's sizes).

**Context.** 195, 212, 214 and 217 changed a window's weights and sizes to
cure text that read pixelated. None did: the cause was the island's edge
contrast (`textContrast` 1.5) on window text. 218 gave window text its own,
softer `windowTextContrast`, and the user confirmed 0.16.30 looks right.
Then: "now return all removed weight from text in windows".

**Decision.** Window weights back to before this work: title 700, body 600,
caption 600; text buttons' labels (Cancel, Delete) in the Body style's
semibold again. The sizes changed alongside the weights go back too: body 16
(was 16.5, 214) and caption 14 (was 15, 212, "bigger, not bolder"). Window
toasts stay in the WindowCaption style (212); `windowTextContrast` stays.

**Consequences.** Windows look as they did before, with 218's softer edges.
If a weight reads blocky again, lower `windowTextContrast` first.
