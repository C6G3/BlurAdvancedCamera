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

/// The car behind the number that a feed keeps (pointer to the number, cdecl), or null.
inline constexpr std::uintptr_t kVehicle = 0x00410080;

/// How far the way is free from one point to another, 0 to 1 (a car's ray in ECX, from, to, thickness, side of the wall or
/// null, 0, what counts as a wall or null). The game's cameras look for walls with it.
inline constexpr std::uintptr_t kFreeWay = 0x0040FB20;

/// Shows the power-ups the player has collected (display in ECX). There are two displays: one on the car's tail, and one
/// flat on the screen for the camera on the bonnet. Each asks kViewOf (player) whether it is its turn.
inline constexpr std::uintptr_t kShowPowerUps = 0x00C58130;
inline constexpr std::uintptr_t kViewOf = 0x00434E00;

/// How the engine shall sound for a feed's view (feed in ECX): 0 as from outside, 4 as from the camera on the bonnet.
inline constexpr std::uintptr_t kSoundOfView = 0x004127E0;

/// Works out how the skin of a figure is moved for the next picture (four things, the last is what comes out: Skin or null).
/// The game does this for all figures at the same time, on several threads. Here stands the list of the cars' drivers.
inline constexpr std::uintptr_t kMoveSkin = 0x00833050;
inline constexpr std::uintptr_t kDrivers = 0x01132CD4;

/// The list of all cars, and a function that finds one by its number (list in ECX), or null.
inline constexpr std::uintptr_t kCarList = 0x01222130;
inline constexpr std::uintptr_t kFindCar = 0x004809E0;

/// What Windows tells the game's window (window in ECX, handle, message, two numbers).
inline constexpr std::uintptr_t kWindowMessage = 0x0084AE70;

} // namespace blur::address
