// BlurAdvancedCamera.asi: a plugin for Blur (2010, PC) with more views on the car, and looking around with the mouse. An
// .asi file is an ordinary DLL; the ASI loader (dinput8.dll) loads it into the game and calls InitializeASI().

#include "Game.hpp"
#include "GameCheck.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "version.h"

#include <windows.h>

#include <mutex>

namespace {

HMODULE g_module = nullptr;
camera::Game* g_game = nullptr; ///< never deleted: the game calls into it until the very end

void(__fastcall* g_showCameras)(blur::Cameras*, void*, float) = nullptr;
void(__fastcall* g_changeView)(blur::Feed*, void*, float) = nullptr;
LRESULT(__fastcall* g_windowMessage)(void*, void*, HWND, UINT, WPARAM, LPARAM) = nullptr;
void(__fastcall* g_showPowerUps)(void*, void*) = nullptr;
int(__stdcall* g_viewOf)(int) = nullptr;
int(__fastcall* g_soundOfView)(blur::Feed*, void*) = nullptr;

/// After a mistake the plugin does nothing more, and the game goes on with its own cameras.
template <class Callable>
void carefully(const char* what, Callable&& callable)
{
    camera::Crash crash;
    if (g_game == nullptr || camera::runGuarded(callable, crash))
        return;
    g_game = nullptr;
    camera::failure("{} went wrong ({}). The plugin is switched off until the next start.", what, crash.describe());
}

void __fastcall onShowCameras(blur::Cameras* cameras, void* unused, float seconds)
{
    g_showCameras(cameras, unused, seconds);
    carefully("The picture", [&] { g_game->onCameras(*cameras, seconds); });
}

void __fastcall onChangeView(blur::Feed* feed, void* unused, float seconds)
{
    bool done = false;
    carefully("The button for the camera", [&] { done = g_game->onCameraButton(*feed); });
    if (!done)
        g_changeView(feed, unused, seconds);
}

LRESULT __fastcall onWindowMessage(void* window, void* unused, HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (g_game != nullptr)
        g_game->onWindowMessage(message, wParam, lParam);
    return g_windowMessage(window, unused, handle, message, wParam, lParam);
}

bool g_powerUpsAsk = false; ///< a display of the power-ups is at work, so it is the one that asks for the view

/// While the car's tail isn't in the picture, the power-ups have to be flat on the screen.
void __fastcall onShowPowerUps(void* display, void* unused)
{
    g_powerUpsAsk = true;
    g_showPowerUps(display, unused);
    g_powerUpsAsk = false;
}

int __stdcall onViewOf(int player)
{
    const bool flat = g_powerUpsAsk && player == 0 && g_game != nullptr && g_game->isTailHidden();
    return flat ? blur::kViewOnBonnet : g_viewOf(player);
}

int __fastcall onSoundOfView(blur::Feed* feed, void* unused)
{
    return g_game != nullptr && g_game->isInside() ? blur::kSoundOnBonnet : g_soundOfView(feed, unused);
}

void start()
{
    wchar_t file[MAX_PATH];
    GetModuleFileNameW(g_module, file, MAX_PATH);
    const std::filesystem::path plugin(file);
    camera::openLog(std::filesystem::path(plugin).replace_extension(L".log"));
    camera::info("BlurAdvancedCamera {}", CAMERA_VERSION);
    if (!camera::isKnownGame())
        return;
    g_game = new camera::Game(camera::SettingsFile(plugin));
    if (MH_Initialize() == MH_OK && camera::hook(blur::address::kWindowMessage, &onWindowMessage, g_windowMessage)
        && camera::hook(blur::address::kChangeView, &onChangeView, g_changeView)
        && camera::hook(blur::address::kViewOf, &onViewOf, g_viewOf)
        && camera::hook(blur::address::kShowPowerUps, &onShowPowerUps, g_showPowerUps)
        && camera::hook(blur::address::kSoundOfView, &onSoundOfView, g_soundOfView)
        && camera::hook(blur::address::kShowCameras, &onShowCameras, g_showCameras)) {
        camera::info("ready");
        return;
    }
    g_game = nullptr;
    camera::failure("The plugin can't step into the game's functions. The game's cameras stay as they are.");
}

void startOnce()
{
    static std::once_flag once;
    std::call_once(once, start);
}

DWORD WINAPI startLater(void*)
{
    startOnce();
    return 0;
}

} // namespace

/// Ultimate ASI Loader calls this right after loading the file.
extern "C" __declspec(dllexport) void InitializeASI() { startOnce(); }

BOOL WINAPI DllMain(HMODULE module, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        // Nothing big may happen in here. Other loaders only load the file, so a thread starts the
        // plugin if InitializeASI() isn't called.
        if (const HANDLE thread = CreateThread(nullptr, 0, &startLater, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
