# 231. Settings frame pacing and Liquid refraction

**Status** Amends 229 and 230. Preserves 172, 174 and 191.

[Decision 232](232-winui-only-settings.md) updates the Settings interface.

**Context** A requested 16 ms Win32 timer can miss refreshes. The player
had its own 33 ms cadence. Repainting the entire client on a hover or scroll
made that worse. Sampling the same softened image everywhere in Liquid
removed the detail that makes a curved edge visible.

**Decision** Subscribe the Direct2D settings client to the interaction layer's compositor clock
during visible motion. Keep a single pending tick for the island and Settings.
Sample the latest pointer drag once per tick and finish it on release. Use
elapsed time for wheel motion. Sleep at rest and unsubscribe when hidden.
Timers handle toast expiry, device recovery and infrequent playback updates.

The WinUI client subscribes to CompositionTarget.Rendering while a preview or
thumbnail is moving. It samples the latest pointer position before XAML commits
the frame and detaches when idle or hidden. The playback strip updates separately
from the wallpaper. A thumbnail hover alone only repaints the affected sample.

Keep a clipped Composition viewport with independent surfaces for the
sidebar, page, preview, playback strip, thumb and overlay. Compare local
drawing commands before painting. Scroll by changing offsets, and apply
the same offsets to pointer targets. Interpolate time between playback
session samples.

For expanded Liquid cards, retain the existing quarter-resolution downsample
alongside the horizontal and vertical Gaussian stages. The lens samples this
clearer image near the rim, fading to the filtered centre with the slope of
the outline. This costs one quarter-width, quarter-height BGRA texture
and additional rim reads. It adds no capture or filter pass. Keep the
luminance limit and the narrow reflection. The preview caches the diffuse
wallpaper and updates its curved strip when the shape moves. A collapsed
pill stays frosted and never starts capture.

**Verification** Test frame intervals below 16 ms, scroll and hit alignment,
playback isolation, reduced motion, stripe refraction, bright backgrounds
and flared corners. Compile the shader with the Windows build. On hardware,
check high-refresh scrolling during playback, minimize and restore, and move
a patterned background behind an expanded card. A blank white surface has
no detail to refract.
