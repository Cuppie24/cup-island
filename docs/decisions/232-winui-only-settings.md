# 232. Use WinUI 3 as the only Settings interface

**Status** Accepted. Amends the Settings portions of [230](230-native-settings-and-liquid-profile.md) and [231](231-settings-frame-pacing.md).

**Context**

The app shipped two Settings interfaces. WinUI 3 was the default, and a
hand-drawn Direct2D client could take over if WinUI failed. A build switch
also let developers select the old client. Each interface implemented its
own layout, input handling and animation. A change to a segmented control,
for example, needed separate work in the WinUI button resources and the
Direct2D drawing and hit-testing code. The two paths could give users
different feedback for the same action.

**Decision**

Use the WinUI 3 XAML Island for Settings in every Windows build. Remove
the alternate client and the build switch. Keep preferences and actions
in SettingsProvider. Keep Direct2D for the island, live preview, style
thumbnails and other custom graphics. WinUI and Direct2D work together
in the same window.

**Consequences**

There is one place to implement and verify control behaviour. The installer
must include the Windows App SDK runtime and resources. If WinUI startup or
layout fails, the host logs the error, closes Settings and queues a recovery
message. The island keeps running, but Settings is unavailable until the
problem is resolved. The Windows test opens the actual WinUI client and
visits all six tabs in both colour schemes.

See [WinUI Settings](../winui-settings.md) for packaging and verification.
