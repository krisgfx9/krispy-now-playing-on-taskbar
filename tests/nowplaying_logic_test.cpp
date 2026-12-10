// Now Playing's window-free decisions: reactions to sync events, the command line, the "Start with Windows" value.
#include "../apps/nowplaying/src/app_logic.h"

#undef NDEBUG
#include <cassert>
#include <cstdio>

int main() {
    using namespace np_logic;
    using krispy::AppId;
    using krispy::Event;

    // Orders: from anyone, a second NowPlaying.exe --settings included.
    assert(React(Event::Quit, AppId::Hub).quit);
    assert(React(Event::OpenSettings, AppId::Hub).openSettings);
    assert(React(Event::OpenSettings, AppId::NowPlaying).openSettings);
    assert(!React(Event::OpenSettings, AppId::Hub).quit);

    // BatteryHub's strip: re-place now.
    assert(React(Event::StripMoved, AppId::BatteryHub).replace);
    assert(React(Event::Started, AppId::BatteryHub).replace);
    assert(React(Event::Exiting, AppId::BatteryHub).replace);
    assert(!React(Event::Started, AppId::BatteryHub).checkMixer);
    // Our own broadcasts never bounce back.
    Reaction own = React(Event::StripMoved, AppId::NowPlaying);
    assert(!own.replace && !own.quit && !own.checkMixer && !own.openSettings);
    assert(!React(Event::Started, AppId::NowPlaying).replace);

    // Volume Mixer coming or going: the speaker button.
    assert(React(Event::Started, AppId::VolumeMixer).checkMixer);
    assert(React(Event::Exiting, AppId::VolumeMixer).checkMixer);
    assert(!React(Event::Started, AppId::VolumeMixer).replace);
    Reaction apps = React(Event::AppsChanged, AppId::Hub);
    assert(apps.checkMixer && apps.replace);

    // Shared settings come from BatteryHub.
    assert(React(Event::SettingsChanged, AppId::BatteryHub).reloadShared);
    assert(!React(Event::SettingsChanged, AppId::VolumeMixer).reloadShared);
    assert(!React(Event::SettingsChanged, AppId::BatteryHub).reloadOwn);
    assert(React(Event::SettingsChanged, AppId::Hub).reloadOwn && React(Event::SettingsChanged, AppId::Hub).reloadShared);

    // Command line.
    assert(HasFlag(L"--settings", L"--settings"));
    assert(HasFlag(L"  --autostart   --SETTINGS ", L"--settings"));
    assert(!HasFlag(L"--settingsx", L"--settings"));
    assert(!HasFlag(L"x--settings", L"--settings"));
    assert(!HasFlag(L"", L"--settings"));
    assert(!HasFlag(nullptr, L"--settings"));

    // Run value.
    const std::wstring exe = L"C:\\Apps\\Krispy\\NowPlaying.exe";
    assert(RunCommand(exe) == L"\"C:\\Apps\\Krispy\\NowPlaying.exe\" --autostart");
    assert(RunValueIsOurs(RunCommand(exe), exe));
    assert(RunValueIsOurs(L"\"c:\\apps\\krispy\\nowplaying.exe\"", exe));
    assert(!RunValueIsOurs(L"\"C:\\Old\\NowPlaying.exe\" --autostart", exe));
    assert(!RunValueIsOurs(L"\"C:\\Apps\\Krispy\\NowPlaying.exe2\"", exe));
    assert(!RunValueIsOurs(L"C:\\Apps\\Krispy\\NowPlaying.exe", exe));
    assert(!RunValueIsOurs(L"", exe));

    std::puts("nowplaying_logic_test: ok");
    return 0;
}
