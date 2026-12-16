# 223: The countdown bar's ends follow the pill's curve

Status: Accepted (amends 204). The look on Windows needs a run.

**Context.** Decision 204 made the bar a round-ended shape of its own, only as
long as fitted between the curves of the pill's ends. Its ends then stopped
short of the pill's edge, straight-looking stubs floating in the curve, most
of all at the left once the bar had shortened.

**Decision.**
- The bar is the pill's own bottom strip: `toastBarFrame` (toast.h) is the
  strip inside the pill's edge, `toastBarHeight` tall, end to end.
- The platform draws the pill's shape (inside its edge) again, in a
  ShapeVisual the size of that strip. A ShapeVisual shows nothing outside its
  size, so what's seen is the pill cut along a straight line: the bar runs out
  to the pill's curve and thins along it. The curve is the shape's own, drawn
  smooth; the cut is a straight edge, which has nothing to step. (Decision
  199's geometric clip cut the curve itself, which came out stepped.)
- It counts down by the visual narrowing from the right. Its right end, part
  way, is a straight cut; at `toastBarHeight` (2) that can't be seen.

**Consequences.** Any pill radius works, since the shape is the pill's. A
taller bar would show the straight right end part way through the count.
