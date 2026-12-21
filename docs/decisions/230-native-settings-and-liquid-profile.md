# 230. Native Settings and a single Liquid outline

**Status** Supersedes 228. Amends 229. Preserves 172 and 174.

[Decision 232](232-winui-only-settings.md) updates the Settings interface.

**Context** The interactive Settings prototype added a second UI runtime
and a separate preference representation. Opening and changing a setting
also built hidden provider pages to determine whether the gear needed a
badge. Liquid could show sharp desktop detail, especially at the rim.
Its flare mask, refraction and highlights followed different curves.

**Decision** Draw Settings on the existing Win32 provider window with the
app's Composition device, Direct2D and DirectWrite. Keep the provider as
the owner of each preference. The desktop host requests just the window
title and reads a typed page state. Its badge depends on available
preferences and seen IDs. Hosts that use generic provider rows can still
request the original window content.

The client keeps hit regions and animation state. It uses the island's
media content, layout, icon and text painters, spring curves, waveform
and cover palette. The mini player has local, isolated playback state.
The preview wallpaper is bundled with the app. The preview never
starts monitor capture. Images are decoded by WIC and retained for the
life of the page. Playback uses a local MediaPlayer on demand. A settled
playing preview updates a separate strip for the clock and progress bar
or the pill's activity bars. The timer stops at rest and on minimize.

The actual Liquid card downsamples a bounded region, then filters it
horizontally and vertically at quarter resolution. Each pair of adjacent
Gaussian taps shares one bilinear read. Reuse both existing small targets
and the cached crop. All refracted rays now read filtered pixels.
The signed depth and normal of the straight sides, rounded corners and
outward flares drive both displacement and a narrow directional reflection.
A luminance curve limits transmission over bright backgrounds. The
compositor fades its separate rim away while the shader supplies the
reflection. The collapsed pill remains frosted.

**Verification** Core tests exercise the page, motion, playback bounds,
flare normals, brightness and blur weights. The Windows workflow compiles
the desktop app and shader entry points. Perceived speed, appearance and
GPU cost still require an interactive Windows run. Compare light and dark
wallpapers, small text, a white window, both docked corners and a floating
card at 100%, 125% and 150%. Check keyboard capture, preview audio and
device loss. Minimize and close Settings during playback.
