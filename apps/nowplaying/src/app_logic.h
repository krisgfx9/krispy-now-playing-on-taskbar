#pragma once
// Now Playing's decisions that need no window: what a sync event from another Krispy app asks of it, the command
// line, and the "Start with Windows" value. Kept apart from main.cpp so tests/nowplaying_logic_test.cpp can check them.
#include <cwchar>
#include <cwctype>
#include <string>

#include "krispy_sync.h"

namespace np_logic {

// What to do for krispy::SyncMessage() (wParam: the event, lParam: the sender).
struct Reaction {
    bool quit = false;          // exit (the hub updates or removes the app)
    bool openSettings = false;  // show the menu at the cursor
    bool replace = false;       // re-place the strips now (BatteryHub's strip moved, came or went)
    bool checkMixer = false;    // look again whether Volume Mixer runs (the speaker button)
    bool reloadShared = false;  // re-read the settings BatteryHub shares ("Make room", DisplayFusion)
    bool reloadOwn = false;     // re-read this app's own settings (the hub's settings page changed them)
};

inline Reaction React(krispy::Event e, krispy::AppId from) {
    using krispy::AppId;
    using krispy::Event;
    Reaction r;
    // Quit and OpenSettings are orders to this app, whoever sends them (a second NowPlaying.exe --settings too).
    if (e == Event::Quit) r.quit = true;
    if (e == Event::OpenSettings) r.openSettings = true;
    if (from == AppId::NowPlaying) return r;  // the rest are news from the other apps
    switch (e) {
        case Event::Quit:
        case Event::OpenSettings: break;
        case Event::StripMoved: r.replace = from == AppId::BatteryHub; break;
        case Event::Started:
        case Event::Exiting:
            r.replace = from == AppId::BatteryHub;
            r.checkMixer = from == AppId::VolumeMixer;
            break;
        case Event::AppsChanged: r.checkMixer = r.replace = true; break;
        case Event::SettingsChanged:
            r.reloadShared = r.replace = from == AppId::BatteryHub || from == AppId::Hub;
            r.reloadOwn = from == AppId::Hub;
            break;
    }
    return r;
}

// True when `flag` (e.g. L"--settings") is one of the whitespace-separated words of `cmdLine` (case-insensitive).
inline bool HasFlag(const wchar_t* cmdLine, const wchar_t* flag) {
    if (!cmdLine || !flag || !*flag) return false;
    const size_t n = wcslen(flag);
    for (const wchar_t* p = cmdLine; *p;) {
        while (*p && iswspace(*p)) p++;
        const wchar_t* start = p;
        while (*p && !iswspace(*p)) p++;
        if ((size_t)(p - start) == n && _wcsnicmp(start, flag, n) == 0) return true;
    }
    return false;
}

constexpr const wchar_t* kAutostartFlag = L"--autostart";

// The HKCU Run value for `exe`: quoted, with --autostart (started with Windows: no "Nothing playing" note).
inline std::wstring RunCommand(const std::wstring& exe) { return L"\"" + exe + L"\" " + kAutostartFlag; }

// True when the Run value starts this exe (quoted path, any arguments), so an exe moved elsewhere reads as off.
inline bool RunValueIsOurs(const std::wstring& value, const std::wstring& exe) {
    const std::wstring quoted = L"\"" + exe + L"\"";
    if (value.size() < quoted.size() || _wcsnicmp(value.c_str(), quoted.c_str(), quoted.size()) != 0) return false;
    return value.size() == quoted.size() || iswspace(value[quoted.size()]);
}

}  // namespace np_logic
