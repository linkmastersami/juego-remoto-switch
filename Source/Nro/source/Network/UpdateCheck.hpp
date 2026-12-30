// Modified by OH! QUÉ BACÁN (https://github.com/ohquebacan) in December 2026 for OQB Remote Play; see CAMBIOS-OQB.md.
// Modified by Link Master Games (https://github.com/linkmastersami) on 29 December 2026; see CAMBIOS-LMG.md.
#pragma once
#include <string>

// Looks for a newer version of this app, downloads it, checks it and leaves it ready: the app takes its new file when it closes.
namespace Network::UpdateCheck
{
constexpr const char *ReleasesPage = "https://github.com/linkmastersami/juego-remoto-switch";
// The original project, by ElectroTamp. Its QR code is in SceneHost.cpp (CodigoOriginal).
constexpr const char *OriginalPage = "https://github.com/ElectroTamp/NX-Remote-Play";
std::string FullVersion();

enum class State
{
    NotChecked,
    Checking,
    Downloading,
    UpToDate,
    Ready, // downloaded and checked: Aplicar() puts it in place when the app closes
    Failed
};

// The running app's path (argv[0]); without a valid one the app itself is never replaced.
void SetApp(const char *path);
// Starts one background check; a call while a check is running does nothing.
void Start();
State Current();
// The newer version while Current() is Downloading or Ready.
std::string Latest();
int Percent();
// A file other than the app changed and works after restarting the console.
bool NeedsConsoleRestart();
void ModuleIsOld(); // the one running is from before this app: the restart is still missing
// Cancels a running check and waits for its thread (the app is exiting).
void Join();
// After Join() and with the RomFS closed: the new app takes the place of this one. False when there was nothing to do or it failed.
bool Aplicar();
std::string AppPath();
} // namespace Network::UpdateCheck
