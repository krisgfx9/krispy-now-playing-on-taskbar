// Now Playing (NowPlaying.exe): the cover art, title and media buttons of what Windows is playing, on the taskbar or
// floating (now_playing.cpp). The app running is the feature on; its settings are a menu: right-click the strip, the
// optional tray icon, NowPlaying.exe --settings, or the hub's Settings button (Event::OpenSettings).
//
// Like every Krispy app (docs/krispy-tools.md): one hidden main window of krispy::MainClass(), a single instance,
// Event::Quit exits, Started / Exiting / StripMoved go to the other apps, settings stay in Software\WirelessBattery.
#include <windows.h>
#include <shellapi.h>

#include <string>

#include "app_logic.h"
#include "app_version.h"
#include "app_volume.h"
#include "game_overlay.h"
#include "i18n.h"
#include "krispy_sync.h"
#include "media_session.h"
#include "memory_trim.h"
#include "now_playing.h"
#include "taskbar.h"

namespace {

constexpr krispy::AppId kSelf = krispy::AppId::NowPlaying;
constexpr UINT WM_STRIP_MENU = WM_APP + 1;  // from now_playing: right-click on a strip (lParam: the cursor)
constexpr UINT WM_TRAY = WM_APP + 2;        // the tray icon's notifications
constexpr UINT kTrayId = 1;

constexpr UINT ID_MAKE_ROOM = 101, ID_DISPLAYFUSION = 102, ID_AUTOSTART = 103, ID_TRAY_ICON = 104, ID_EXIT = 105;
constexpr UINT ID_POSITION_FIRST = 0x1000;  // now_playing::AddMenu: now_playing::kMenuIds ids
constexpr UINT ID_OVERLAY_FIRST = 0x1100;   // game_overlay::AddMenu: game_overlay::kMenuIds ids
constexpr UINT ID_OV_ARTIST = 0x1180, ID_OV_SOURCE = 0x1181, ID_OV_HIDE_PAUSED = 0x1182;  // what the overlay shows

const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* kRunValue = L"KrispyNowPlaying";

HINSTANCE g_inst;
HWND g_wnd;
UINT g_taskbarCreated;
bool g_light;
bool g_trayIcon;     // NowPlayingTrayIcon: off by default (right-click the strip instead)
bool g_trayAdded;
bool g_menuOpen;

// ---- settings ----------------------------------------------------------------------------------------------------

bool ReadBool(const wchar_t* name, bool fallback) {
    DWORD v = 0, size = sizeof(v);
    return RegGetValueW(HKEY_CURRENT_USER, krispy::kSettingsKey, name, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS ? v != 0
                                                                                                                             : fallback;
}
void WriteBool(const wchar_t* name, bool on) {
    DWORD v = on ? 1 : 0;
    RegSetKeyValueW(HKEY_CURRENT_USER, krispy::kSettingsKey, name, REG_DWORD, &v, sizeof(v));
}

// Shared with BatteryHub (same value names, same defaults): they decide what a strip may cover on the taskbar.
bool MakeRoomSetting() { return ReadBool(L"MakeRoomForOtherWidgets", true); }
bool DisplayFusionSetting() { return ReadBool(L"DisplayFusionTaskbars", false); }
void ApplySharedSettings() {
    taskbar::SetMakeRoom(MakeRoomSetting());
    taskbar::SetDisplayFusionTaskbars(DisplayFusionSetting());
}

std::wstring ExePath() {
    wchar_t p[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    return p;
}

bool AutostartEnabled() {
    wchar_t buf[MAX_PATH * 2] = {};
    DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS) return false;
    return np_logic::RunValueIsOurs(buf, ExePath());
}

void SetAutostart(bool on) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (on) {
        std::wstring v = np_logic::RunCommand(ExePath());
        RegSetValueExW(k, kRunValue, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(k, kRunValue);
    }
    RegCloseKey(k);
}

// HKCU\Software\KrispyTools\Apps\nowplaying: where this copy lives and its version, for the hub.
void RegisterInstall() {
    std::wstring dir = ExePath();
    size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) dir.resize(slash);
    std::wstring key = std::wstring(krispy::kInstallKey) + L"\\" + krispy::IdText(kSelf);
    const std::wstring version = appversion::wide;
    RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"InstallDir", REG_SZ, dir.c_str(), (DWORD)((dir.size() + 1) * sizeof(wchar_t)));
    RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Version", REG_SZ, version.c_str(), (DWORD)((version.size() + 1) * sizeof(wchar_t)));
}

// ---- game overlay ------------------------------------------------------------------------------------------------

// NowPlayingOverlayContent (REG_DWORD): bit 0 the artist (on by default), bit 1 the source app, bit 2 hide while paused.
constexpr DWORD kOvArtist = 1, kOvSource = 2, kOvHidePaused = 4;
DWORD g_ovContent = kOvArtist;

void LoadOverlayContent() {
    DWORD v = 0, size = sizeof(v);
    g_ovContent = RegGetValueW(HKEY_CURRENT_USER, krispy::kSettingsKey, L"NowPlayingOverlayContent", RRF_RT_REG_DWORD, nullptr, &v, &size) ==
                          ERROR_SUCCESS ? (v & 7) : kOvArtist;
}

// The song in the game overlay: play / pause mark and title, then the artist and the source app (as chosen).
void UpdateOverlay() {
    const media_session::Snapshot s = media_session::Get();
    std::vector<game_overlay::Line> lines;
    if (s.active && !s.title.empty() && (s.playing || !(g_ovContent & kOvHidePaused))) {
        game_overlay::Line title;
        title.glyph = s.playing ? 0xE768 : 0xE769;  // Play / Pause
        title.glyphColor = s.playing ? RGB(30, 215, 96) : RGB(160, 160, 160);
        title.text = s.title;
        lines.push_back(title);
        std::wstring sub;
        if ((g_ovContent & kOvArtist) && !s.artist.empty()) sub = s.artist;
        if ((g_ovContent & kOvSource) && !s.app.empty()) sub += (sub.empty() ? L"" : L" - ") + s.app;
        if (!sub.empty()) {
            game_overlay::Line l;
            l.text = sub;
            l.color = RGB(175, 175, 180);
            lines.push_back(l);
        }
    }
    game_overlay::SetLines(lines);
}

void OverlayContentCommand(UINT cmd) {
    const DWORD bit = cmd == ID_OV_ARTIST ? kOvArtist : cmd == ID_OV_SOURCE ? kOvSource : kOvHidePaused;
    g_ovContent ^= bit;
    RegSetKeyValueW(HKEY_CURRENT_USER, krispy::kSettingsKey, L"NowPlayingOverlayContent", REG_DWORD, &g_ovContent, sizeof(g_ovContent));
    UpdateOverlay();
}

// ---- theme -------------------------------------------------------------------------------------------------------

bool ReadLightTaskbar() {
    DWORD v = 0, size = sizeof(v);
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme",
                        RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS &&
           v != 0;
}

// Dark or light popup menus, like the taskbar (uxtheme's unnamed SetPreferredAppMode / FlushMenuThemes).
void ApplyMenuTheme(bool light) {
    using SetPreferredAppModeFn = int(WINAPI*)(int);
    using FlushMenuThemesFn = void(WINAPI*)();
    static HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static auto setMode = ux ? (SetPreferredAppModeFn)(void*)GetProcAddress(ux, MAKEINTRESOURCEA(135)) : nullptr;
    static auto flush = ux ? (FlushMenuThemesFn)(void*)GetProcAddress(ux, MAKEINTRESOURCEA(136)) : nullptr;
    if (setMode) setMode(light ? 3 : 2);  // ForceLight / ForceDark
    if (flush) flush();
}

// ---- tray icon (optional) ----------------------------------------------------------------------------------------

void UpdateTrayIcon() {
    NOTIFYICONDATAW nid{ sizeof(nid) };
    nid.hWnd = g_wnd;
    nid.uID = kTrayId;
    if (!g_trayIcon) {
        if (g_trayAdded) Shell_NotifyIconW(NIM_DELETE, &nid);
        g_trayAdded = false;
        return;
    }
    if (g_trayAdded) return;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    lstrcpynW(nid.szTip, L"Now Playing", ARRAYSIZE(nid.szTip));
    g_trayAdded = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
    if (g_trayAdded) {
        nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &nid);
    }
    if (nid.hIcon) DestroyIcon(nid.hIcon);
}

// ---- menu --------------------------------------------------------------------------------------------------------

void Command(UINT cmd);

// The settings menu at screen point `pt` (the strip, the tray icon, --settings or the hub).
void ShowMenu(POINT pt) {
    if (g_menuOpen) return;
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | MF_DISABLED, 0, L"Now Playing");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    now_playing::AddMenu(m, ID_POSITION_FIRST);
    AppendMenuW(m, MF_STRING | (taskbar::MakeRoom() ? MF_CHECKED : 0), ID_MAKE_ROOM, T(L"Make room for other taskbar widgets"));
    const bool displayFusion = taskbar::DisplayFusionTaskbarsOn();
    if (displayFusion || taskbar::DisplayFusionRunning())  // as in BatteryHub: offered once DisplayFusion shows taskbars
        AppendMenuW(m, MF_STRING | (displayFusion ? MF_CHECKED : 0), ID_DISPLAYFUSION, T(L"Also on DisplayFusion taskbars"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    {
        HMENU ov = game_overlay::AddMenu(m, ID_OVERLAY_FIRST);
        AppendMenuW(ov, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(ov, MF_STRING | MF_DISABLED, 0, T(L"Show:"));
        AppendMenuW(ov, MF_STRING | (g_ovContent & kOvArtist ? MF_CHECKED : 0), ID_OV_ARTIST, T(L"The artist"));
        AppendMenuW(ov, MF_STRING | (g_ovContent & kOvSource ? MF_CHECKED : 0), ID_OV_SOURCE, T(L"The app that plays it"));
        AppendMenuW(ov, MF_STRING | (g_ovContent & kOvHidePaused ? MF_CHECKED : 0), ID_OV_HIDE_PAUSED, T(L"Hide while paused"));
    }
    AppendMenuW(m, MF_STRING | (AutostartEnabled() ? MF_CHECKED : 0), ID_AUTOSTART, T(L"Start with Windows"));
    AppendMenuW(m, MF_STRING | (g_trayIcon ? MF_CHECKED : 0), ID_TRAY_ICON, T(L"Show a tray icon"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_EXIT, T(L"Exit"));

    // Opened over a taskbar: keep the menu off it, beside a vertical one.
    TPMPARAMS tpm{ sizeof(tpm) };
    HWND under = GetAncestor(WindowFromPoint(pt), GA_ROOT);
    wchar_t cls[32] = {};
    if (under) GetClassNameW(under, cls, ARRAYSIZE(cls));
    const bool fromTaskbar = !wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd");
    if (fromTaskbar) GetWindowRect(under, &tpm.rcExclude);
    const bool sideBar = fromTaskbar && tpm.rcExclude.bottom - tpm.rcExclude.top > tpm.rcExclude.right - tpm.rcExclude.left;
    g_menuOpen = true;
    SetForegroundWindow(g_wnd);  // so the menu closes when clicked away
    UINT cmd = TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON | (sideBar ? TPM_HORIZONTAL : TPM_VERTICAL) |
                                       (i18n::Rtl() ? TPM_LAYOUTRTL : 0),
                                pt.x, pt.y, g_wnd, fromTaskbar ? &tpm : nullptr);
    PostMessageW(g_wnd, WM_NULL, 0, 0);
    g_menuOpen = false;
    DestroyMenu(m);
    if (cmd) Command(cmd);
    memory_trim::Soon();
}

void ShowMenuAtCursor() {
    POINT pt;
    GetCursorPos(&pt);
    ShowMenu(pt);
}

void Command(UINT cmd) {
    if (now_playing::Command(cmd)) return;
    if (game_overlay::Command(cmd)) return;
    if (cmd == ID_OV_ARTIST || cmd == ID_OV_SOURCE || cmd == ID_OV_HIDE_PAUSED) { OverlayContentCommand(cmd); return; }
    switch (cmd) {
        case ID_MAKE_ROOM:
            WriteBool(L"MakeRoomForOtherWidgets", !taskbar::MakeRoom());
            ApplySharedSettings();
            krispy::PostAll(krispy::Event::SettingsChanged, kSelf);
            now_playing::Refresh(false);
            break;
        case ID_DISPLAYFUSION:
            WriteBool(L"DisplayFusionTaskbars", !taskbar::DisplayFusionTaskbarsOn());
            ApplySharedSettings();
            krispy::PostAll(krispy::Event::SettingsChanged, kSelf);
            now_playing::Refresh(false);
            break;
        case ID_AUTOSTART: SetAutostart(!AutostartEnabled()); break;
        case ID_TRAY_ICON:
            g_trayIcon = !g_trayIcon;
            WriteBool(L"NowPlayingTrayIcon", g_trayIcon);
            UpdateTrayIcon();
            break;
        case ID_EXIT: DestroyWindow(g_wnd); break;
    }
}

// ---- main window -------------------------------------------------------------------------------------------------

void CheckVolumeMixer() { now_playing::SetVolumeMixer(krispy::Running(krispy::AppId::VolumeMixer)); }

LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == krispy::SyncMessage()) {
        const auto from = static_cast<krispy::AppId>(lp);
        const np_logic::Reaction r = np_logic::React(static_cast<krispy::Event>(wp), from);
        if (r.quit) { DestroyWindow(h); return 0; }
        if (r.reloadShared) ApplySharedSettings();
        if (r.reloadOwn) {  // the hub's settings page: the tray icon and the position settings
            g_trayIcon = ReadBool(L"NowPlayingTrayIcon", false);
            UpdateTrayIcon();
            now_playing::ReloadSettings();
            game_overlay::Reload();
            LoadOverlayContent();
            UpdateOverlay();
        }
        if (r.checkMixer) {
            // Volume Mixer posts Exiting while its window may still be there: take its word for it.
            if (static_cast<krispy::Event>(wp) == krispy::Event::Exiting && from == krispy::AppId::VolumeMixer) now_playing::SetVolumeMixer(false);
            else CheckVolumeMixer();
        }
        if (r.replace) now_playing::Refresh(false);
        if (r.openSettings) ShowMenuAtCursor();
        return 0;
    }
    if (g_taskbarCreated && msg == g_taskbarCreated) {  // Explorer restarted: new taskbars, the tray icon is gone
        g_trayAdded = false;
        UpdateTrayIcon();
        now_playing::Refresh(true);  // re-creates the strips on the new taskbars
        return 0;
    }
    switch (msg) {
        case WM_STRIP_MENU:
            ShowMenu(POINT{ (short)LOWORD(lp), (short)HIWORD(lp) });
            return 0;
        case WM_TRAY:
            switch (LOWORD(lp)) {
                case WM_CONTEXTMENU:
                case NIN_SELECT:
                case NIN_KEYSELECT:
                    ShowMenu(POINT{ (short)LOWORD(wp), (short)HIWORD(wp) });
                    break;
            }
            return 0;
        case WM_SETTINGCHANGE:
            if (lp && !lstrcmpW((LPCWSTR)lp, L"ImmersiveColorSet")) {
                bool light = ReadLightTaskbar();
                if (light != g_light) {
                    g_light = light;
                    ApplyMenuTheme(light);
                    now_playing::SetLightTheme(light);
                } else {
                    now_playing::Refresh(true);  // the accent colour, or accent on the taskbar turned on / off
                }
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            now_playing::Disable();
            game_overlay::Shutdown();
            app_volume::Shutdown();
            g_trayIcon = false;
            UpdateTrayIcon();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdLine, int) {
    const bool settings = np_logic::HasFlag(cmdLine, L"--settings");
    // One instance: a second start leaves the running one alone (and with --settings asks it for its menu).
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\KrispyTools.NowPlaying");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS || krispy::Running(kSelf)) {
        if (settings) {
            DWORD pid = 0;
            if (HWND w = krispy::FindApp(kSelf)) GetWindowThreadProcessId(w, &pid);
            if (pid) AllowSetForegroundWindow(pid);
            krispy::Post(kSelf, krispy::Event::OpenSettings, kSelf);
        }
        if (mutex) CloseHandle(mutex);
        return 0;
    }
    g_inst = inst;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // the manifest says so too
    i18n::Init();
    RegisterInstall();
    g_light = ReadLightTaskbar();
    ApplyMenuTheme(g_light);
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    // Let the hub's sync messages and Explorer's TaskbarCreated through to a process at a higher integrity level.
    ChangeWindowMessageFilter(krispy::SyncMessage(), MSGFLT_ADD);
    ChangeWindowMessageFilter(g_taskbarCreated, MSGFLT_ADD);

    WNDCLASSW wc{};
    wc.lpfnWndProc = MainProc;
    wc.hInstance = inst;
    wc.lpszClassName = krispy::MainClass(kSelf);
    if (!RegisterClassW(&wc)) return 1;
    // A hidden top-level window (not HWND_MESSAGE): FindWindowW, TaskbarCreated and broadcasts must reach it.
    g_wnd = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Now Playing", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    if (!g_wnd) return 1;

    ApplySharedSettings();
    g_trayIcon = ReadBool(L"NowPlayingTrayIcon", false);
    UpdateTrayIcon();
    now_playing::SetOwner(g_wnd, WM_STRIP_MENU);
    CheckVolumeMixer();
    // Running is the feature on. Started by hand (not with Windows), show "Nothing playing" for a moment.
    LoadOverlayContent();
    game_overlay::Init(inst, (int)kSelf, L"NowPlayingOverlay");
    now_playing::SetMediaListener(UpdateOverlay);
    now_playing::Enable(inst, g_light, !np_logic::HasFlag(cmdLine, np_logic::kAutostartFlag));
    krispy::PostAll(krispy::Event::Started, kSelf);
    if (settings) ShowMenuAtCursor();
    memory_trim::Soon();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    krispy::PostAll(krispy::Event::Exiting, kSelf);
    CloseHandle(mutex);
    return 0;
}
