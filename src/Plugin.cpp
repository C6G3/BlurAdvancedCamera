// BlurAdvancedCamera.asi: a plugin for Blur (2010, PC) with more views on the car, looking around with the mouse, and a free
// camera. An .asi file is an ordinary DLL; the ASI loader (winmm.dll) loads it into the game and calls InitializeASI().

#include "Game.hpp"
#include "GameCheck.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "OnlineLock.hpp"
#include "resource.h"
#include "version.h"

#include <windows.h>

#include <mutex>

namespace {

HMODULE g_module = nullptr;
camera::Game* g_game = nullptr; ///< never deleted: the game calls into it until the very end

void(__fastcall* g_showCameras)(blur::Cameras*, void*, float) = nullptr;
void(__fastcall* g_changeView)(blur::Feed*, void*, float) = nullptr;
LRESULT(__fastcall* g_windowMessage)(void*, void*, HWND, UINT, WPARAM, LPARAM) = nullptr;
void(__fastcall* g_showPowerUps)(blur::PowerUpDisplay*, void*) = nullptr;
int(__stdcall* g_viewOf)(int) = nullptr;
int(__fastcall* g_soundOfView)(blur::Feed*, void*) = nullptr;
bool(__fastcall* g_moveSkin)(void*, void*, void*, void*, void*, const blur::Skin*) = nullptr;
void(__fastcall* g_everyPicture)(blur::Cameras*, void*) = nullptr;
void(__fastcall* g_beginPhotoMode)(blur::Cameras*, void*) = nullptr;
void(__fastcall* g_photoWalls)(blur::PhotoCamera*, void*) = nullptr;
void(__fastcall* g_photoGround)(blur::PhotoCamera*, void*) = nullptr;
void(__fastcall* g_pollKeyboard)(char*, void*) = nullptr;
bool(__fastcall* g_tellCar)(const blur::Vehicle*, void*, const blur::Message*) = nullptr;
void(__fastcall* g_lookAfterCar)(blur::Rescue*, void*) = nullptr;
void(__fastcall* g_moveDrivers)(void*, void*, float) = nullptr;
void*(__fastcall* g_projectionOf)(void*, void*, void*, int, void*, float) = nullptr;
void(__fastcall* g_moveMap)(blur::Map*, void*) = nullptr;
void(__fastcall* g_drawMap)(blur::Map*, void*) = nullptr;
void(__fastcall* g_netStep)(blur::NetRace*, void*, float) = nullptr;
bool(__fastcall* g_hearOnce)(blur::NetRace*, void*, const blur::NetMessage*, std::uint32_t, const void*, std::uint32_t, void*) = nullptr;

/// After a mistake the plugin does nothing more, and the game goes on with its own cameras.
template <class Callable>
void carefully(const char* what, Callable&& callable)
{
    camera::Crash crash;
    if (g_game == nullptr || camera::runGuarded(callable, crash))
        return;
    if (g_game->hidesDisplays())
        blur::showDisplays(true);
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

void __fastcall onEveryPicture(blur::Cameras* cameras, void* unused)
{
    g_everyPicture(cameras, unused);
    carefully("The picture", [&] { g_game->onEveryPicture(*cameras); });
}

void __fastcall onBeginPhotoMode(blur::Cameras* cameras, void* unused)
{
    g_beginPhotoMode(cameras, unused);
    carefully("The photo mode", [&] { g_game->onPhotoMode(*cameras); });
}

void __fastcall onPhotoWalls(blur::PhotoCamera* photo, void* unused)
{
    bool done = false;
    carefully("The photo mode", [&] { done = g_game->onPhotoStep(*photo); });
    if (!done)
        g_photoWalls(photo, unused);
}

void __fastcall onPhotoGround(blur::PhotoCamera* photo, void* unused)
{
    if (g_game == nullptr || !g_game->isFree(*photo))
        g_photoGround(photo, unused);
}

bool __fastcall onTellCar(const blur::Vehicle* vehicle, void* unused, const blur::Message* message)
{
    blur::Controls told;
    if (message->kind == blur::kPlayerSteers || message->kind == blur::kComputerSteers)
        carefully("The steering", [&] { message = g_game->onTellCar(*vehicle, message, told); });
    return g_tellCar(vehicle, unused, message);
}

void __fastcall onLookAfterCar(blur::Rescue* rescue, void* unused)
{
    bool waits = false;
    carefully("The help for cars that are stuck", [&] { waits = g_game->isWaiting(rescue->car); });
    if (waits)
        blur::forgetTrouble(*rescue);
    else
        g_lookAfterCar(rescue, unused);
}

/// A mistake of the game's that made it crash now and then, as soon as its cameras followed a car that isn't the player's.
void* __fastcall onProjectionOf(void* camera, void* unused, void* projection, int player, void* more, float last)
{
    return g_projectionOf(camera, unused, projection, player < 0 ? 0 : player, more, last);
}

void __fastcall onMoveDrivers(void* drivers, void* unused, float seconds)
{
    carefully("The picture", [&] { g_game->onDrivers(); });
    g_moveDrivers(drivers, unused, seconds);
}

void __fastcall onMoveMap(blur::Map* map, void* unused)
{
    const bool shows = map->showsMoreAtSpeed;
    map->showsMoreAtSpeed = shows && !(g_game != nullptr && g_game->isMapClose());
    g_moveMap(map, unused);
    map->showsMoreAtSpeed = shows;
}

void __fastcall onDrawMap(blur::Map* map, void* unused)
{
    g_drawMap(map, unused);
    carefully("The map", [&] { g_game->onMap(*map); });
}

void __fastcall onNetStep(blur::NetRace* race, void* unused, float seconds)
{
    g_netStep(race, unused, seconds);
    carefully("The network", [&] { g_game->onNetwork(seconds); });
}

bool __fastcall onHearOnce(blur::NetRace* race, void* unused, const blur::NetMessage* message, std::uint32_t kind, const void* from, std::uint32_t sender, void* more)
{
    bool isOurs = false;
    carefully("A message of another player", [&] { isOurs = g_game->onMessage(*message, static_cast<std::uint8_t>(kind), static_cast<std::uint8_t>(sender)); });
    return isOurs || g_hearOnce(race, unused, message, kind, from, sender, more);
}

LRESULT __fastcall onWindowMessage(void* window, void* unused, HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (g_game != nullptr && g_game->onWindowMessage(handle, message, wParam, lParam))
        return 0;
    return g_windowMessage(window, unused, handle, message, wParam, lParam);
}

/// Stands in the place of the game's keyboard (IDirectInputDevice8) while the game looks at it. It uses only two of its functions then.
struct FilteredKeyboard {
    static constexpr int kAcquire = 7, kGetDeviceState = 9; ///< their places in the table of functions

    void** functions;
    void* real;

    static void* realFunction(void* self, int index) { return (*static_cast<void***>(static_cast<FilteredKeyboard*>(self)->real))[index]; }

    static HRESULT __stdcall acquire(void* self)
    {
        return reinterpret_cast<HRESULT(__stdcall*)(void*)>(realFunction(self, kAcquire))(static_cast<FilteredKeyboard*>(self)->real);
    }

    static HRESULT __stdcall read(void* self, DWORD size, void* keys)
    {
        void* const real = static_cast<FilteredKeyboard*>(self)->real;
        const HRESULT result = reinterpret_cast<HRESULT(__stdcall*)(void*, DWORD, void*)>(realFunction(self, kGetDeviceState))(real, size, keys);
        if (SUCCEEDED(result))
            carefully("The keyboard", [&] { g_game->onKeyboard(static_cast<unsigned char*>(keys), size); });
        return result;
    }
};

void __fastcall onPollKeyboard(char* keyboard, void* unused)
{
    static void* s_functions[32] = {};
    s_functions[FilteredKeyboard::kAcquire] = reinterpret_cast<void*>(&FilteredKeyboard::acquire);
    s_functions[FilteredKeyboard::kGetDeviceState] = reinterpret_cast<void*>(&FilteredKeyboard::read);
    void*& device = *reinterpret_cast<void**>(keyboard + blur::address::kDeviceInKeyboard);
    static std::recursive_mutex s_reading; // the loading screen has a thread of its own, and mustn't find the other one's keyboard here
    const std::lock_guard lock(s_reading);
    if (g_game == nullptr || device == nullptr) {
        g_pollKeyboard(keyboard, unused);
        return;
    }
    FilteredKeyboard filtered{s_functions, device};
    device = &filtered;
    g_pollKeyboard(keyboard, unused);
    device = filtered.real;
}

bool g_powerUpsAsk = false; ///< a display of the power-ups is at work, so it is the one that asks for the view

/// While the car's tail isn't in the picture, the power-ups have to be flat on the screen. That is at the bottom in the
/// middle, where in the car the dials are; so there they go to the side.
void __fastcall onShowPowerUps(blur::PowerUpDisplay* display, void* unused)
{
    const camera::Vec3 place = display->place;
    if (!display->onCar && g_game != nullptr && g_game->isInside())
        display->place.x = g_game->sideOfPowerUps();
    g_powerUpsAsk = true;
    g_showPowerUps(display, unused);
    g_powerUpsAsk = false;
    display->place = place;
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

/// The skins of all figures. Some of them have to do something else than the game thinks, or are only partly there: see Figures.
bool __fastcall onMoveSkin(void* work, void* unused, void* steps, void* pose, void* skeleton, const blur::Skin* skin)
{
    const bool result = g_moveSkin(work, unused, steps, pose, skeleton, skin);
    if (camera::Game* const game = g_game; game != nullptr && skin != nullptr)
        game->onSkin(*skin);
    return result;
}

std::string_view firstSettings()
{
    const HRSRC place = FindResourceW(g_module, MAKEINTRESOURCEW(ID_SETTINGS), RT_RCDATA);
    const HGLOBAL data = place != nullptr ? LoadResource(g_module, place) : nullptr;
    return data != nullptr ? std::string_view(static_cast<const char*>(LockResource(data)), SizeofResource(g_module, place)) : std::string_view();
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
    const camera::SettingsFile settings(plugin);
    settings.create(firstSettings());
    g_game = new camera::Game(settings);
    if (MH_Initialize() == MH_OK && camera::hook(blur::address::kWindowMessage, &onWindowMessage, g_windowMessage)
        && camera::hook(blur::address::kChangeView, &onChangeView, g_changeView)
        && camera::hook(blur::address::kViewOf, &onViewOf, g_viewOf)
        && camera::hook(blur::address::kShowPowerUps, &onShowPowerUps, g_showPowerUps)
        && camera::hook(blur::address::kSoundOfView, &onSoundOfView, g_soundOfView)
        && camera::hook(blur::address::kMoveSkin, &onMoveSkin, g_moveSkin)
        && camera::hook(blur::address::kPollKeyboard, &onPollKeyboard, g_pollKeyboard)
        && camera::hook(blur::address::kPhotoWalls, &onPhotoWalls, g_photoWalls)
        && camera::hook(blur::address::kPhotoGround, &onPhotoGround, g_photoGround)
        && camera::hook(blur::address::kBeginPhotoMode, &onBeginPhotoMode, g_beginPhotoMode)
        && camera::hook(blur::address::kTellCar, &onTellCar, g_tellCar)
        && camera::hook(blur::address::kLookAfterCar, &onLookAfterCar, g_lookAfterCar)
        && camera::hook(blur::address::kMoveDrivers, &onMoveDrivers, g_moveDrivers)
        && camera::hook(blur::address::kProjectionOf, &onProjectionOf, g_projectionOf)
        && camera::hook(blur::address::kMoveMap, &onMoveMap, g_moveMap)
        && camera::hook(blur::address::kDrawMap, &onDrawMap, g_drawMap)
        && camera::hook(blur::address::kNetStep, &onNetStep, g_netStep)
        && camera::hook(blur::address::kHearOnce, &onHearOnce, g_hearOnce)
        && camera::hook(blur::address::kEveryPicture, &onEveryPicture, g_everyPicture)
        && camera::hook(blur::address::kShowCameras, &onShowCameras, g_showCameras)) {
        camera::info("ready");
        if (!onlinelock::install([](std::uintptr_t place, auto* detour, auto*& original) { return camera::hook(place, detour, original); },
                                 [](const std::string& line) { camera::info("{}", line); }))
            camera::warning("The menu can't say that there is no online play with plugins.");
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

/// For other plugins: whether the free camera uses this key now, a virtual key code of Windows. Then it shouldn't do anything else.
extern "C" __declspec(dllexport) int __cdecl BlurAdvancedCameraUses(int key) { return g_game != nullptr && g_game->usesInFree(key) ? 1 : 0; }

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
