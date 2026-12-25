#pragma once
// Every place in Blur.exe that the plugin touches. Blur.exe is always loaded at 0x00400000, so these addresses never move.
// They belong to one build of the game: GameCheck.cpp compares the code at each of them before the plugin changes anything.

#include <cstdint>

namespace blur::address {

/// The cameras, once per picture: every feed has moved its cameras, and now shows one of them or a mixture (cameras in
/// ECX, seconds). After that the plugin puts its own picture in place.
inline constexpr std::uintptr_t kShowCameras = 0x00409710;

/// Does the player press the game's own button for the camera? Then the feed shows its next one (feed in ECX, seconds).
inline constexpr std::uintptr_t kChangeView = 0x004129A0;

/// Lets a feed show one of its cameras: 0 is the one behind the car, 1 the one on the bonnet (feed in ECX, which, seconds
/// for the change).
inline constexpr std::uintptr_t kSetView = 0x00412780;

/// The controller or the keys of the player whose feed it is (feed in ECX), or null; and whether one of his buttons was
/// just pressed (input in ECX, which).
inline constexpr std::uintptr_t kInputOf = 0x00412800;
inline constexpr std::uintptr_t kPressed = 0x00843460;
inline constexpr int kButtonCamera = 0x25;
inline constexpr int kButtonMenu = 0x17; ///< the game ignores the other one while this is down

/// A camera's picture before the last one becomes the same as the last (camera in ECX): there was a cut, so nothing blurs.
inline constexpr std::uintptr_t kForgetMovement = 0x00589060;

/// The car behind the number that a feed keeps (pointer to the number, cdecl), or null.
inline constexpr std::uintptr_t kVehicle = 0x00410080;

/// How far the way is free from one point to another, 0 to 1 (ray in ECX, from, to, thickness, side of the wall or null, 0,
/// what counts as a wall or null). The game's cameras look for walls with it.
inline constexpr std::uintptr_t kFreeWay = 0x0040FB20;
inline constexpr std::uintptr_t kRayMethods = 0x00E64644;

/// Here stands the address of the game object, null until the game has started. From there it goes to the race, to the
/// track in it (kTrack: race in ECX), and to what one can bump into on the track.
inline constexpr std::uintptr_t kGame = 0x011AA04C;
inline constexpr std::uintptr_t kRaceOffset = 0xC90;
inline constexpr std::uintptr_t kRacePartOffset = 0x30;
inline constexpr std::uintptr_t kTrack = 0x00B82490;
inline constexpr std::uintptr_t kWallsOffset = 0x3B4;

/// The list of all cars, and a function that finds one by its number (list in ECX), or null.
inline constexpr std::uintptr_t kCarList = 0x01222130;
inline constexpr std::uintptr_t kFindCar = 0x004809E0;

/// What Windows tells the game's window (window in ECX, handle, message, two numbers).
inline constexpr std::uintptr_t kWindowMessage = 0x0084AE70;

} // namespace blur::address
