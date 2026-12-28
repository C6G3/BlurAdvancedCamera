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

/// The cameras of a feed go to its car at once, instead of flying there (feed in ECX).
inline constexpr std::uintptr_t kResetFeed = 0x00412940;

/// How the picture of a player is projected, for the camera behind a car (camera in ECX, what comes out, which player, two more things). The
/// camera asks for the player here whose car it follows. For any other car that is -1, and then the game reads what happens to stand in front
/// of its list, and at times that is nothing it may read.
inline constexpr std::uintptr_t kProjectionOf = 0x00CA3EB0;

/// A car is told something (car in ECX, message). It says whether it understood that. Every car gets its throttle, brake and steering
/// like this, from the player or from the computer.
inline constexpr std::uintptr_t kTellCar = 0x0045C360;

/// Looks once per picture whether a car is stuck or lies on its roof (its Rescue in ECX), and then puts it back on the track, already
/// rolling. The makers call it the hand of God.
inline constexpr std::uintptr_t kLookAfterCar = 0x004419B0;

/// Tells it all who want to hear it (post office in ECX, message, -1).
inline constexpr std::uintptr_t kTellAll = 0x00523BB0;

/// Moves the figures of all drivers for the next picture (drivers in ECX, seconds): after the cars have moved, and before the cameras do.
inline constexpr std::uintptr_t kMoveDrivers = 0x00492FC0;

/// Something is drawn in these pictures, too (Drawable in ECX, see Drawable::pictures).
inline constexpr std::uintptr_t kShowInPictures = 0x00841BF0;

/// The cameras of the race: what kShowCameras gets in ECX.
inline constexpr std::uintptr_t kCamerasOfRace = 0x0040AAD0;

/// The list of all cars, and a function that finds one by its number (list in ECX), or null.
inline constexpr std::uintptr_t kCarList = 0x01222130;
inline constexpr std::uintptr_t kFindCar = 0x004809E0;

/// What Windows tells the game's window (window in ECX, handle, message, two numbers).
inline constexpr std::uintptr_t kWindowMessage = 0x0084AE70;

/// Reads the keyboard (keyboard in ECX), and where in there its IDirectInputDevice8 is.
inline constexpr std::uintptr_t kPollKeyboard = 0x00845360;
inline constexpr std::uintptr_t kDeviceInKeyboard = 0x444;

/// The cameras once per picture, also while the race stands still: here the photo mode moves its own one (cameras in ECX).
inline constexpr std::uintptr_t kEveryPicture = 0x0040A4D0;

/// The photo mode begins, with a new camera that stands behind the car (cameras in ECX).
inline constexpr std::uintptr_t kBeginPhotoMode = 0x0040A580;

/// One step of the photo mode's camera (camera in ECX): what walls and cars leave of its movement, and how high above the ground it
/// may be. They happen a few times per picture, and there stands how many.
inline constexpr std::uintptr_t kPhotoWalls = 0x00410D40;
inline constexpr std::uintptr_t kPhotoGround = 0x00410ED0;
inline constexpr std::uintptr_t kPhotoSteps = 0x0111BB34;

/// A switch of the makers (switch in ECX, on), and their one for all that is written and drawn on the picture: "UI.Render".
inline constexpr std::uintptr_t kSetSwitch = 0x004F4720;
inline constexpr std::uintptr_t kDisplaysOn = 0x01160F10;

/// The screens: how many layers, and then the list of them. The first is the race's display or the menu, the second is for messages.
inline constexpr std::uintptr_t kScreens = 0x010C34A8;

/// Here stands the address of the object that knows whether the race stands still, and in there its number of reasons for that.
inline constexpr std::uintptr_t kClock = 0x011AA04C;
inline constexpr std::uintptr_t kPausesInClock = 0xB54;

/// The round map on the race's display, once per picture (map in ECX): it goes along with the camera, and it is drawn, which it isn't while
/// the displays are off. The camera that looks at all displays; what they draw in this picture; and a function that turns the last thing of
/// that around its middle (what is drawn in ECX, degrees around each axis).
inline constexpr std::uintptr_t kMoveMap = 0x00C73090;
inline constexpr std::uintptr_t kDrawMap = 0x00C74F10;
inline constexpr std::uintptr_t kDisplayCamera = 0x01166A30;
inline constexpr std::uintptr_t kShapes = 0x01160F38;
inline constexpr std::uintptr_t kTurnShape = 0x0077E560;

/// The functions of a car's soft shadow, see Shadow. What begins with this address is one.
inline constexpr std::uintptr_t kFunctionsOfShadow = 0x00EA0C68;

/// The rules of a race, with its grid; and the network: whether it runs, and where the objects of it are: all of it, its session, and its halves
/// for races and for parties.
inline constexpr std::uintptr_t kRules = 0x0111EDBC;
inline constexpr std::uintptr_t kNetRunning = 0x011B4528;
inline constexpr std::uintptr_t kNetwork = 0x011B452C;
inline constexpr std::uintptr_t kNetSession = 0x011B4530;
inline constexpr std::uintptr_t kNetRace = 0x011B4550;
inline constexpr std::uintptr_t kNetParty = 0x011B4554;

/// Once per picture, between receiving and sending (the network's half for races in ECX, seconds).
inline constexpr std::uintptr_t kNetStep = 0x00B3EAF0;

/// Sends a message once to a player (player in ECX, message, for the party or for the race, network). It says whether he is connected.
inline constexpr std::uintptr_t kSendOnce = 0x00B42320;

/// Such a message has come from another PC (the network's half for races in ECX, message, its kind, from where, the sender's number, another
/// thing). It says whether anybody knew what to do with it. The game's kinds are below 0x22, and with others it does nothing.
inline constexpr std::uintptr_t kHearOnce = 0x00B33E00;

/// Here stands the address of the object that shows the pictures, null until the game has started. It keeps the game's
/// IDirect3DDevice9.
inline constexpr std::uintptr_t kDisplay = 0x01143798;
inline constexpr std::uintptr_t kDeviceInDisplay = 0xC60;

} // namespace blur::address
