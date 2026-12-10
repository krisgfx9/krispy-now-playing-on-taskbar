# Now Playing

`NowPlaying.exe`, part of [Krispy Tools](../../docs/krispy-tools.md): the cover art, title and artist of whatever
Windows is playing, with previous / play-pause / next buttons, on the taskbar or floating on the desktop. The strip
hides while nothing plays. Plain Win32, no runtime; about 420 KB.

<!-- Screenshot: save it as docs/nowplaying.png and uncomment:
![Now Playing](../../docs/nowplaying.png)
-->

## Download

- **[Latest release](https://github.com/krisgfx9/krispy-now-playing-on-taskbar/releases/latest)**: `NowPlaying-<version>-portable.zip`.
  Unzip it anywhere and run `NowPlaying.exe`; no installer, no administrator rights. The release's `SHA256SUMS.txt`
  lists the zip's SHA-256.
- Or install it with the [Krispy Tools](https://github.com/krisgfx9/krispy-tools) hub, next to the other apps.

## Using it

- **Running = on.** Start the app and the strip appears; exit it from its menu to turn it off.
- **Menu:** right-click the strip. While nothing plays (no strip), use the hub's Settings button,
  `NowPlaying.exe --settings`, or turn on **Show a tray icon** (off by default).
- **Menu items:** Now Playing position (spot, monitor, Lock / Reset position), Make room for other taskbar widgets,
  Also on DisplayFusion taskbars (once DisplayFusion shows taskbars), Start with Windows, Show a tray icon, Exit.
- **Drag** the strip by its art or empty area: along a taskbar, to another monitor's taskbar, or onto the desktop.
- **Mouse wheel** over the strip changes the playing app's volume. The **speaker button** opens Volume Mixer's
  one-app slider; it shows only while Volume Mixer runs.

## Settings

`HKCU\Software\WirelessBattery`, the names BatteryHub used, so an update keeps everything: `NowPlayingSpot`,
`NowPlayingMonitor`, `NowPlayingFloat`, `NowPlayingLocked`, `NowPlayingAlong`; shared with BatteryHub:
`MakeRoomForOtherWidgets`, `DisplayFusionTaskbars`; new: `NowPlayingTrayIcon`. Start with Windows is the HKCU Run
value `KrispyNowPlaying` (`"...\NowPlaying.exe" --autostart`). The app records itself under
`HKCU\Software\KrispyTools\Apps\nowplaying` (`InstallDir`, `Version`).

## With the other apps (`shared/krispy_sync.h`)

| Receives | Does |
|---|---|
| `Quit` | exits |
| `OpenSettings` | shows its menu at the cursor |
| `StripMoved` / `Started` / `Exiting` from BatteryHub | re-places its strip at once |
| `Started` / `Exiting` from Volume Mixer, `AppsChanged` | shows or hides the speaker button |
| `SettingsChanged` from BatteryHub | re-reads "Make room" and DisplayFusion |

It posts `Started`, `Exiting`, `StripMoved` (its taskbar strip moved, resized or hid) and `SettingsChanged` (after
changing a shared setting), and sends `OpenAppVolume` to Volume Mixer from the speaker button.

## Code

`src/main.cpp` (the app: window, menu, tray icon, sync), `src/now_playing.*` (the strips), `src/media_session.*`
(what Windows plays), `src/app_logic.h` (pure decisions, tested in `tests/nowplaying_logic_test.cpp`).
`res/make_icon.py` draws `res/app.ico`. The build embeds only the translations of phrases the app uses
(`scripts/filter-languages.ps1`). Build: `build.bat nowplaying` or `make NowPlaying.exe`.

## Build from source

MinGW-w64 (`g++`, `windres`, `ar` on `PATH`; MSYS2's `mingw-w64-x86_64-gcc` works) and Windows PowerShell, from the
repository root:

```powershell
build.bat nowplaying
```

or `make NowPlaying.exe` from an MSYS2 shell. `build.bat nowplaying 1.2.3 stable` stamps a version. The shared code
(`shared/`) and the translations (`lang/`) come with the repository.

## Issues and contributions

Found a bug in Now Playing or have an idea? [Open an issue](https://github.com/krisgfx9/krispy-now-playing-on-taskbar/issues) here.
[Pull requests](https://github.com/krisgfx9/krispy-now-playing-on-taskbar/pulls) are welcome here too.

How a pull request gets in: every Krispy app is developed in [Wireless-Device-Battery-Monitor](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor), and this
repository is updated from it automatically. A pull request here is reviewed here, then applied to the main
repository with you as the author. The PR closes with a link to that commit, and your change shows up here at the
next sync.

Changes to `shared/` (code several apps use) or to more than one app: please open them on the
[main repository](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor) instead, so their effect on every app can be seen. BatteryHub's issues live there too.

## Part of Krispy Tools

Now Playing is one of the [Krispy Tools](https://github.com/krisgfx9/krispy-tools): small Windows taskbar apps that work
alone and together.

| | App | Repository |
|---|---|---|
| | Krispy Tools (hub) | [krispy-tools](https://github.com/krisgfx9/krispy-tools) |
| | BatteryHub | [Wireless-Device-Battery-Monitor](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor) |
| **▶** | **Now Playing** | **[krispy-now-playing-on-taskbar](https://github.com/krisgfx9/krispy-now-playing-on-taskbar)** |
| | Volume Mixer | [krispy-taskbar-volume-mixer](https://github.com/krisgfx9/krispy-taskbar-volume-mixer) |
| | Pomodoro | [krispy-taskbar-pomodoro](https://github.com/krisgfx9/krispy-taskbar-pomodoro) |
| | To-do | [krispy-taskbar-todo](https://github.com/krisgfx9/krispy-taskbar-todo) |

All of them: [topic `krispy-tools`](https://github.com/topics/krispy-tools) · GPL-3.0
