# Cup Island

An iPhone-style Dynamic Island for Windows. It's a standalone app with no
shell injection, and it's designed as a platform that any data source can
publish to.

- What it does: [docs/technical-requirements.md](docs/technical-requirements.md),
  [docs/provider-platform-spec.md](docs/provider-platform-spec.md)
- How the code works: [ARCHITECTURE.md](ARCHITECTURE.md)

Runs on Windows 10 (version 1809 or later) and Windows 11. Both are supported
platforms; see [decision 015](docs/decisions/015-windows-10-support.md).
Only one island runs at a time: launching it again opens the running one.
Drag the pill sideways to move it along the top edge or onto another monitor.
Pull down to detach it. Bring it near the top to stick it back, or release it
anywhere to glide straight up at its new horizontal position.

## Build

```powershell
.\build.ps1 -Run          # Windows: full app, Release (needs Visual Studio "Desktop development with C++")
.\build.ps1 -Debug -Run   # Windows: Debug build, with a console window for the log
.\build.ps1 -Installer    # Windows: Release + dist\CupIsland-Setup-<version>.exe (needs Inno Setup 6.3+)
```
All Windows builds include [Graphite settings in WinUI 3](docs/winui-settings.md).
The first configure needs NuGet access. The installer includes the Windows App SDK files.

In Visual Studio: **File → Open → Folder**, pick the *Windows x64 Debug* or
*Release* configure preset in the toolbar, select `CupIsland.exe` as startup item, F5.
```sh
cmake --preset core && cmake --build --preset core && ctest --preset core   # Linux/macOS: core + tests
```

**Release:** on GitHub, **Actions → Release → Run workflow**, type the version
(`0.4.0`: X.Y.Z, higher than the last release) and run it. It builds and tests
`main`, makes the installer, tags the commit `v0.4.0` and publishes the release
with the installer attached. Tick *Dry run* to build and test without
publishing; the installer is then in the run's artifacts. No file holds the
version: it's the tag. Installed islands see the release at their next daily
check and offer it in Settings. See [decision 036](docs/decisions/036-releases-and-updates.md).

The exe has the C++ runtime built in, so users need nothing else. The Release
build has no console: quit from the tray icon (right-click → Exit). See
[decision 011](docs/decisions/011-installer-before-msix.md).

**Something wrong?** Click the idle pill, open **Settings** (the gear, top right) and
click **Copy logs**: the recent log is copied to the clipboard as a `.txt` file, ready to paste into a bug report
or a chat as an attachment. The
log, plus a `.dmp` file if the island froze or crashed, is in
`%LOCALAPPDATA%\CupIsland\logs`.

**Tuning:** while the app runs, edit [`assets/tokens.json`](assets/tokens.json)
(sizes, durations, easing curves, colours) and save. Changes apply instantly. See
ARCHITECTURE.md → Tuning.

**Island style:** In Settings → Appearance, choose **Notch** (default) to keep the island attached to the top edge, or **Floating** to leave a gap above the pill, expanded cards and notifications. In Floating mode, clicks above the collapsed island pass through to the window underneath. When the island is expanded, clicking the gap still collapses it.

**Themes** — In **Settings → Appearance**, select Light, Dark or System.
Pick one colour scheme for each mode. System follows external changes to
the Windows app theme. The sun or moon button on the island switches
between your two choices and selects Light or Dark. To have the button
change Windows instead, set **Theme switch button** to **System colour
theme**. The island keeps its colour when you use that button.

They're colour sets under `"themes"` in tokens.json: edit one or add your own
([decision 022](docs/decisions/022-settings-and-app-themes.md)).

The island shows whatever Windows is playing (Spotify, browser tabs, VLC,
Media Player…): album art and a live waveform in the compact pill, and title,
artist, progress and ⏮ ⏯ ⏭ when you click it. Clicking the progress bar
seeks. With several players, ⇄ switches between them. Paused music stays
as long as the app keeps its media session in Windows.

The island hides itself over fullscreen apps (games, F11 browsers, fullscreen
video) on its monitor, and comes back when they leave fullscreen. Normal
maximized windows don't hide it.

Demo keys (Debug builds only, once the pill has focus): **M** fake music
player on/off, **T** second activity, **C** critical alert, **D** simulated
drag, **H** hide.

## License

MIT. See [LICENSE](LICENSE).
