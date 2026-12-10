#pragma once
// "Now playing" (menu option, off by default): the cover art, the title and the artist (or the source app) of
// whatever Windows says is playing, with previous / play-pause / next buttons. A button the source does not
// offer is greyed out, and the strip hides when nothing is playing.
//
// Where it goes ("Now Playing position" submenu, saved in Software\WirelessBattery):
//  * on a taskbar: next to the battery levels (default), at the left end, right after the taskbar apps, or
//    centred in the free space; on the main taskbar, one other monitor's taskbar, or every taskbar. On a left /
//    right taskbar it becomes a narrow column (art and buttons). It never covers the battery strip, the task
//    buttons or other widgets: with no room at its spot it hides until there is;
//  * floating on the desktop: a small always-on-top window, dragged by its art or empty area to any monitor,
//    with "Lock position" and "Reset position".
#include <windows.h>

namespace now_playing {

// `announce`: turned on from the menu, so show "Nothing playing" for a moment when nothing is.
void Enable(HINSTANCE inst, bool lightTheme, bool announce);
void Disable();
bool Enabled();
void SetLightTheme(bool light);

// NowPlaying.exe: a right-click on a strip posts `menuMsg` to `owner` (lParam: the cursor, screen coordinates), and
// a taskbar strip that moves, resizes or hides posts krispy::Event::StripMoved to the other Krispy apps.
void SetOwner(HWND owner, UINT menuMsg);
// Whether Volume Mixer runs: the speaker button sends it krispy::OpenAppVolume, so it shows only then.
void SetVolumeMixer(bool running);
// Reads the taskbars again and re-places the strips now (another app's strip moved); `repaint` redraws them too.
void Refresh(bool repaint);
// Called on the UI thread whenever what is playing changes (media_session::Get() has the new snapshot); the game
// overlay follows it.
void SetMediaListener(void (*listener)());

// The "Now Playing position" submenu, added to `parent` (after "Show what is playing on the taskbar"). Its
// commands are firstId .. firstId + kMenuIds - 1; pass them to Command().
constexpr UINT kMenuIds = 64;
void AddMenu(HMENU parent, UINT firstId);
// Handles a command from that submenu (true), or returns false for any other command.
bool Command(UINT cmd);
// Reads the position settings again (the hub's settings page changed them) and re-places the strips.
void ReloadSettings();

}  // namespace now_playing
