# 229. Refraction for open cards

**Status** Accepted. Amends 165 and preserves 172 and 174.

**Context** The preview bends the scene most strongly at the outer edge.
An evenly blurred background loses that effect. Monitor capture and the
amount of work for each changed frame determine its cost.

**Decision** Start the hardware renderer on first expansion with Liquid
enabled. Use the analytic normal of the card for the edge and three slightly
separated colour samples there. Mirror at capture boundaries. Keep the
centre soft with two four-tap passes at quarter width and height. Composition
clips the final picture. Controls get subtle reflections.

Keep the last crop and blur while the shape animates within the same
captured area. Where supported, request 33 ms between monitor updates and
skip rendering for reported changes entirely outside that area. Keep the
full incoming frame for a subsequent drag. Missing damage information,
skipped frames and resizes trigger ordinary refreshes. Motion still follows
the compositor. Capture and the drawing loop stop on collapse. The pill,
line and split bubble never start them.

**Consequences** Windows still captures the whole monitor for an open
Liquid card. The setting needs explicit confirmation. Check the visual
result on hardware with contrasting backgrounds, a second display, window
dragging and repeated open and close cycles. Windows tests compile all
three shader entry points without starting a capture.
