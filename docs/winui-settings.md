# Graphite settings on Windows

The Settings client uses an unpackaged WinUI 3 XAML Island in the provider window. Build with `./build.ps1 -Test -Run` in a Windows x64 checkout. The first Windows configure downloads the versions and SHA-256 hashes listed in [WinUI.cmake](../cmake/WinUI.cmake) from NuGet. C++/WinRT generates the projection from Windows and Windows App SDK metadata. The WebView2 metadata resolves a type dependency of Microsoft.UI.Xaml. Graphite uses native controls and loads no HTML.

CMake stages the x64 framework files, resources and Visual C++ runtime beside CupIsland.exe. Inno Setup uses the same files. Keep these files together when running an unpackaged build. All Windows builds use WinUI 3 for Settings ([decision 232](decisions/232-winui-only-settings.md)). Direct2D still draws the live island preview and style thumbnails.

## Implementation

* [host.cpp](../src/platform/winui/host.cpp) attaches the XAML source, passes shortcut keys to the host recorder and routes settings through the existing provider. The native title bar takes the Settings page's Graphite color. Copy logs and other notices use the provider window's toast stack above the XAML surface. Check, download and install use the app updater. Installation restarts Cup Island.
* [shell.cpp](../src/platform/winui/shell.cpp) keeps the preview in place while the right pane scrolls. The icon beside Cup Island opens a choice of Light, Dark or System. System follows the Windows app colour preference. The sun or moon in the music card switches island palettes independently.
* [motion.cpp](../src/platform/winui/motion.cpp) animates the three island style samples and schedules preview work together with WinUI rendering. The native host keeps a six-DIP strip along the sides and bottom available for resizing. Maximizing gives this space back to XAML.
* [pages.cpp](../src/platform/winui/pages.cpp) and [controls.cpp](../src/platform/winui/controls.cpp) implement the six tabs, style samples, theme pills, switches, segments and actions. The provider supplies unseen setting IDs. A hidden child stays unseen until it becomes visible.
* Settings icons use the app's stroked glyph outlines fitted to physical pixels, as in decisions 211, 222 and 223. The theme dropdown uses the shared window text contrast and paints labels in their actual ink color.
* [preview.cpp](../src/platform/winui/preview.cpp) uses the app's graphics device, SettingsPaint and SettingsMedia. The preview builds its own island state from nowPlayingContent or nothingPlayingContent, the wall clock and the same layout, movement and hover rules as the desktop island. The editor cannot drag the desktop island. During playback the preview mirrors the island’s selected track, artwork and progress. Its transport controls are read-only. Pausing or ending playback brings back the bundled samples silently.
* The sample starts at zero volume. Its playhead runs silently until you raise the volume and start the audio decoder. Hover the speaker to reveal the volume slider with the desktop player's timing and motion. The eye toggles the preview's hidden-at-rest state. Search, Timer, Tasks and Settings show hover feedback.
* The preview has a separate drawing target for playback updates. Its wallpaper and glass come from the bundled image.
* **General → Preview → Reset** resets sample playback and the preview motion preference. Live settings and global hotkeys are retained. **Shortcuts → Reset shortcuts** resets the global bindings and offers Undo.

## Startup and recovery

The Win32 host has no generated App.xaml. Its application forwards XAML type queries to WinUI's metadata provider before loading the control resources. The resources live for the UI thread's lifetime, across Settings windows. If WinUI startup or layout throws, the host logs the error, requests that the Settings window close and queues a recovery message. The island keeps running.

The Windows test suite runs `CupIsland.exe --test-settings` from the build output. It opens the WinUI client directly, visits all six tabs, checks the preview and reopens the window in the opposite theme. This runs before the single-instance lock, user settings, hotkeys and updater are started. The test fails if WinUI cannot open.

## Windows checks

1. Open Settings from the gear. Resize to the minimum from each edge and corner, then maximize and restore. The expanded preview should match the desktop Music card's width at every size. Close and reopen to check the saved size. Check the Cup Island name, keyboard navigation and all six tabs at 100%, 125% and 150% display scaling.
2. With audio stopped, collapse the card. Turn on Hide when idle. Choose Floating, set the offset to 48 px and collapse again. Hover above the line for 350 ms, then move down through the gap. The clock stays visible until the pointer leaves. Check Notch and Hybrid too.
3. Open Settings and confirm that the sample plays silently. Hover its speaker and increase the volume. Drag the progress thumb and watch the ripples pass it while the remaining track starts beyond it. Switch tabs with album colouring enabled. Click Search and check that the card stays expanded. Click the eye, collapse the card from the top band and check that the sample shows the hidden line. Stop music and reopen the card to check the empty state.
4. Switch dark palettes without moving the glass indicators. Change Frosted to Off. Check Liquid confirmation on supported devices. Change to a light palette and back. Check that transparency is restored.
5. Set the island to Dark. Switch the title-bar theme between Light and Dark during playback. The circular reveal should start at the centre of the button. Pick System while Windows matches the current colour. The checkmark should change immediately. Change the Windows app colour and verify that Settings follows it while the island palette stays put. With Reduce motion enabled the changes should be instant.
6. Sweep over all three island style cards, then reverse direction halfway through expansion. Check that the shapes and backgrounds return smoothly. Switch tabs rapidly and verify that only one highlight moves across the row.
7. Check the Hide shortcut jump, capture, Escape, conflicts, reset and undo. Check logs and autostart. Test the update offer and failure recovery with a test release on a disposable Windows installation.
8. In Appearance, select a light and a dark theme. Use the island button to alternate between them. Select System for the island and change the Windows app colour externally. Confirm the island follows. Set the button to System colour theme and press it. Windows should change while the island keeps its current colour. Restart to verify both choices and the button action persist.
