# 198: Productivity, the Pomodoro window as an app of its own

Status: Accepted. Built; the taskbar, pin and Start menu need a run on
Windows to judge (nothing here can be tested from Linux).

**Context.** The Pomodoro window (decisions 106, 117) is where people plan
and track their focus, and they want to reach it like any other app: its own
icon, its own entry in the Start menu, a taskbar button they can pin. It was
an ordinary window already, but it shared Cup Island's taskbar identity: one
group with Settings, the island's icon, and pinning it pinned `CupIsland.exe`,
which only showed the island.

Windows groups, labels and pins taskbar buttons by **AppUserModelID**, not by
process or exe. Three ways were weighed:
- **The same process, an identity of its own** (chosen).
- **A launcher exe** (`Productivity.exe`) that starts or signals the island:
  still needs everything above for its window to match its pin, and adds a
  second binary to build, install and update, for a name in Task Manager.
- **A separate app** with its own window and state: the only way to run
  without the island, but windows are drawn by the island's platform code
  (decision 104 turned a separate app down), and the timer's state lives in
  the island's process; two processes would share one store.

**Decision.** Productivity is the Pomodoro window, given an identity of its
own; it still needs the island, which it starts when it isn't running.
- **Which windows** (`providers/own_apps.h`, tested): a table of apps of their
  own, each a name, an AppUserModelID (`CupIsland.Productivity`), an icon in
  the exe (ICON 2, `assets/productivity.ico`), the provider's window, and the
  action that opens it (the card's own expand button). Its window is titled
  "Productivity": the taskbar's and Alt+Tab's name.
- **The window** (`platform/app_identity`): before it's first shown, its
  property store gets the ID, a relaunch command (`"<exe>" --app
  productivity`), its name and icon, so pinning it pins Productivity; its
  title bar and button get the icon (`WM_SETICON`). They're cleared before
  it's destroyed, as Windows asks.
- **The process** sets its own explicit ID, `CupIsland`, first thing: a
  launch from Productivity's shortcut lends the process that shortcut's ID,
  which would put Settings' window in Productivity's group. Every other
  window stays in Cup Island's group.
- **A launch with `--app productivity`** (its shortcut, its pin):
  - The island running: the new copy posts `CupIsland.OpenOwnApp` with the
    app's number to it (decision 021's way) and exits; the island opens the
    window, or brings it to the front.
  - Not running: that launch *is* the island. It starts as always, then
    opens the window. Closing the window leaves the island running.
  - The island still starting: the new copy exits and nothing opens, as a
    second plain launch shows nothing then (decision 021).
  - An app this version doesn't know: the island alone.
- **The installer** adds a Start menu shortcut, "Productivity", to the same
  exe with that argument, icon and ID, and gives Cup Island's own shortcuts
  `CupIsland`. Nothing new to ship or update: the updater replaces the one
  exe, and the shortcut's path stays, so pins survive updates.

**Consequences.**
- All of it is Windows 7 API (decision 015).
- Search lists Productivity among the apps, from its shortcut.
- A pin of "Cup Island" made before this had no ID; it may show as a
  separate button until it's pinned again. It's rare: the island has no
  window of its own on the taskbar.
- More windows can become apps the same way: a row in `ownApps()`, an icon,
  a shortcut in the installer. The IDs never change: pins hold them.
